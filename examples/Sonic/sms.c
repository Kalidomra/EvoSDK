/* SMS export/NTSC, Sega mapper, 192-line Mode 4. No ROM-specific behavior. */
#include "sms.h"
#include <string.h>

uint8_t sms_read(void *ctx, uint16_t a)
{
    Sms *s = ctx;
    if (a >= 0xc000) return s->ram[a & 8191];
    unsigned offset = a < 1024 ? a :
        (unsigned)s->bank[1 + (a >> 14)] * 16384 + (a & 16383);
    return s->rom[offset % s->rom_size];
}

void sms_write(void *ctx, uint16_t a, uint8_t value)
{
    Sms *s = ctx;
    if (a < 0xc000) return;
    s->ram[a & 8191] = value;
    if (a >= 0xfffc) {
        unsigned bank = a & 3;
        s->bank[bank] = value;
        /* Cartridge RAM and alternate ROM bank offsets are not yet supported.
           Reject their use rather than silently mapping the wrong memory. */
        if (a == 0xfffc && (value & 0x1b)) s->unsupported = true;
    }
}

static uint8_t th_level(uint8_t ctrl)
{
    return (uint8_t)(((ctrl & 2) || (ctrl & 0x20) ? 0x40 : 0) |
                     ((ctrl & 8) || (ctrl & 0x80) ? 0x80 : 0));
}

/* Upstream ZOT reports instruction clocks. Some cores also timestamp
 * the I/O strobe within each instruction. Prefer that timestamp when present. */
static inline uint64_t sms_io_clock(const Sms *s)
{
#ifdef SMS_HAS_IO_CLOCK
    return s->cpu.io_clock;
#else
    return s->cpu.clocks;
#endif
}

uint8_t sms_in(void *ctx, uint16_t port)
{
    Sms *s = ctx;
    switch (port & 0xc1) {
    case 0x40: {
        unsigned line = (unsigned)(sms_io_clock(s) / 228) % 262;
        return (uint8_t)(line > 218 ? line - 6 : line);
    }
    case 0x41: return s->h_latch;
    case 0x80: {
        uint8_t value = s->buffered;
        s->buffered = s->vram[s->address];
        s->address = (s->address + 1) & 0x3fff;
        s->pending = false;
        return value;
    }
    case 0x81: {
        uint8_t value = s->status;
        s->pending = s->line_irq = s->frame_irq = false;
        s->status = 0;
        return value;
    }
    case 0xc0: {
        ++s->pad_reads;
        uint8_t value = (uint8_t)~((s->pad[0] & 63) | ((s->pad[1] & 3) << 6));
        if (!(s->io_control & 1))
            value = (value & ~0x20) | ((s->io_control & 0x10) << 1);
        return s->mem_control & 4 ? 0xff : value;
    }
    case 0xc1: {
        ++s->pad_reads;
        uint8_t value = (uint8_t)(0x30 | th_level(s->io_control) |
                                 ((~s->pad[1] >> 2) & 15));
        if (!(s->io_control & 4))
            value = (value & ~8) | ((s->io_control & 0x40) >> 3);
        return s->mem_control & 4 ? 0xff : value;
    }
    default: return 0xff;
    }
}

void sms_out(void *ctx, uint16_t port, uint8_t value)
{
    Sms *s = ctx;
    switch (port & 0xc1) {
    case 0x00: s->mem_control = value; break;
    case 0x01: {
        uint8_t old = th_level(s->io_control), next = th_level(value);
        if ((next & ~old) & 0xc0) {
            unsigned h = (unsigned)(sms_io_clock(s) % 228) * 3 / 4;
            s->h_latch = (uint8_t)(h > 0x93 ? h + 0x55 : h);
        }
        s->io_control = value;
        break;
    }
    case 0x40: case 0x41:
        ++s->psg_writes;
        if (s->sound) s->sound(value);
        break;
    case 0x80:
        ++s->vdp_writes;
        s->pending = false;
        if (s->code == 3) {
            unsigned color=s->address&31;
            uint8_t previous=s->cram[color];
            s->cram[color]=value&63;
            s->palette_dirty|=previous!=s->cram[color];
        } else {
            s->vram[s->address] = value;
        }
        s->buffered = value;
        s->address = (s->address + 1) & 0x3fff;
        break;
    case 0x81:
        if (!s->pending) {
            s->latch = value;
            s->address = (s->address & 0x3f00) | value;
            s->pending = true;
        } else {
            s->pending = false;
            s->code = value >> 6;
            s->address = (((unsigned)value << 8) | s->latch) & 0x3fff;
            if (s->code == 2) {
                unsigned r = value & 15;
                s->reg[r] = s->latch;
                if (r == 8 || r == 9) ++s->scroll_writes;
                if ((s->reg[0] & 2) && (s->reg[1] & 0x18)) s->unsupported = true;
            } else if (s->code == 0) {
                s->buffered = s->vram[s->address];
                s->address = (s->address + 1) & 0x3fff;
            }
        }
        break;
    }
}

static unsigned pattern_pixel(const Sms *s, unsigned tile, unsigned x, unsigned y)
{
    unsigned a = (tile * 32 + y * 4) & 0x3fff, bit = 7 - x;
    return ((s->vram[a] >> bit) & 1) | (((s->vram[a+1] >> bit) & 1) << 1) |
           (((s->vram[a+2] >> bit) & 1) << 2) | (((s->vram[a+3] >> bit) & 1) << 3);
}

static const SmsBackgroundRow *background_row(Sms *s,unsigned address,unsigned entry)
{
    const uint8_t *vram=s->vram+address;
    uint32_t planes;
    memcpy(&planes,vram,sizeof(planes));
    unsigned tag=1|((entry>>8)&2)|((entry>>9)&4);
    uint32_t hash=(planes^(planes>>16))*0x9e3779b9u;
    unsigned slot=((hash>>26)^tag)&(SMS_BG_ROW_CACHE_SIZE-1);
    SmsBackgroundRow *row=&s->background_rows[slot];
    if(row->tag==tag && row->planes==planes) return row;

    const uint32_t *plane=s->plane_nibbles;
    uint32_t colors=plane[vram[0]]|(plane[vram[1]]<<1)|
                    (plane[vram[2]]<<2)|(plane[vram[3]]<<3);
    if(entry&0x200)
        colors=__builtin_bswap32(((colors&0x0f0f0f0fu)<<4)|((colors&0xf0f0f0f0u)>>4));
    unsigned palette=(entry&0x800)?16:0;
    unsigned opacity=0;
    for(unsigned x=0;x<8;++x) {
        unsigned color=colors>>28;
        row->pixels[x]=s->cram[palette+color];
        opacity|=(color!=0)<<x;
        colors<<=4;
    }
    row->opacity=(uint8_t)opacity;
    row->planes=planes;
    row->tag=(uint8_t)tag;
    return row;
}

static void render_line(Sms *s, unsigned y)
{
    uint8_t *dest = s->pixels + y * 256;
    uint8_t *sprite_mask = s->sprite_pixels + y * 32;
    memset(sprite_mask,0,32);
    uint8_t priority[256] = {0}, occupied[256] = {0};
    unsigned backdrop = s->cram[16 + (s->reg[7] & 15)];
    if (!(s->reg[1] & 0x40) || !(s->reg[0] & 4)) {
        memset(dest, backdrop, 256);
        if(s->reg[1]&0x40) s->unsupported=true;
        return;
    }
    if(s->palette_dirty) {
        memset(s->background_rows,0,sizeof(s->background_rows));
        memcpy(s->decoded_palette,s->cram,sizeof(s->cram));
        s->palette_dirty=false;
    }
    unsigned name = (s->reg[2] & 14) << 10;
    unsigned scroll = y < 16 && (s->reg[0] & 0x40) ? 0 : s->reg[8];
    for (unsigned x = 0; x < 256;) {
        unsigned sx = (x - scroll) & 255;
        unsigned sy = (y + (x >= 192 && (s->reg[0] & 0x80) ? 0 : s->scroll_y)) % 224;
        unsigned a = (name + (sy / 8 * 32 + sx / 8) * 2) & 0x3fff;
        unsigned entry = s->vram[a] | ((unsigned)s->vram[a+1] << 8);
        unsigned py = sy & 7;
        if (entry & 0x400) py = 7 - py;
        unsigned pattern=(entry&511)*32+py*4;
        const SmsBackgroundRow *row=background_row(s,pattern,entry);
        ++s->background_row_decodes;
        unsigned count=8-(sx&7);
        if(count>256-x) count=256-x;
        /* The right-hand scroll-lock boundary can cut a scrolled tile. */
        if(x<192 && x+count>192) count=192-x;
        if(count==8) memcpy(dest+x,row->pixels,8);
        else memcpy(dest+x,row->pixels+(sx&7),count);
        if(entry&0x1000) {
            unsigned opacity=row->opacity>>(sx&7);
            for(unsigned i=0;i<count;++i) priority[x+i]=(opacity>>i)&1;
        }
        x+=count;
    }
    unsigned sat = (s->reg[5] & 0x7e) << 7, count = 0;
    unsigned zoom = (s->reg[1] & 1) ? 2 : 1;
    unsigned height = (s->reg[1] & 2) ? 16 : 8;
    for (unsigned i = 0; i < 64; ++i) {
        unsigned raw_y = s->vram[sat + i];
        if (raw_y == 0xd0) break;
        int top = raw_y + 1;
        if (top >= 241) top -= 256;
        int row = (int)y - top;
        if (row < 0 || (unsigned)row >= height * zoom) continue;
        if (++count > 8) { s->status |= 0x40; break; }
        int left = s->vram[sat + 128 + 2*i] - ((s->reg[0] & 8) ? 8 : 0);
        unsigned tile = s->vram[sat + 129 + 2*i] | ((s->reg[6] & 4) << 6);
        if (height == 16) tile &= ~1u;
        unsigned py = (unsigned)row / zoom;
        for (unsigned dx = 0; dx < 8 * zoom; ++dx) {
            int x = left + (int)dx;
            if (x < 0 || x >= 256) continue;
            unsigned c = pattern_pixel(s, tile + py / 8, dx / zoom, py & 7);
            if (!c) continue;
            if (occupied[x]) s->status |= 0x20;
            else if (!priority[x]) {
                dest[x] = s->cram[16 + c];
                sprite_mask[x/8] |= (uint8_t)(0x80u >> (x&7));
            }
            occupied[x] = 1;
        }
    }
    if (s->reg[0] & 0x20) {memset(dest, backdrop, 8);sprite_mask[0]=0;}
}

bool sms_init(Sms *s, const uint8_t *rom, unsigned size)
{
    if (!rom || size < 16384 || size > SMS_ROM_CAPACITY || size % 16384) return false;
    memset(s, 0, sizeof(*s));
    for (unsigned i = 1; i < 256; ++i)
        s->plane_nibbles[i] = (s->plane_nibbles[i >> 1] << 4) | (i & 1);
    s->rom = rom; s->rom_size = size;
    s->bank[1] = 0; s->bank[2] = 1; s->bank[3] = 2;
    s->io_control = 0xff;
    s->next_line = 228;
    z80_init(&s->cpu);
    s->cpu.mem_read = sms_read; s->cpu.mem_write = sms_write;
    s->cpu.io_read = sms_in; s->cpu.io_write = sms_out; s->cpu.ctx = s;
    return true;
}

void sms_frame(Sms *s, uint8_t pad1, uint8_t pad2, bool pause)
{
    if(memcmp(s->decoded_palette,s->cram,sizeof(s->cram))) s->palette_dirty=true;
    s->pad[0] = pad1; s->pad[1] = pad2;
    if (pause && !s->pause_down) s->cpu.clocks += z80_nmi(&s->cpu);
    s->pause_down = pause;
    unsigned end_frame = s->frames + 1;
    while (s->frames != end_frame && !s->unsupported) {
        bool irq = (s->frame_irq && (s->reg[1] & 0x20)) ||
                   (s->line_irq && (s->reg[0] & 0x10));
        if (irq) {
            int elapsed = z80_interrupt(&s->cpu, 0xff);
            s->cpu.clocks += elapsed;
            if (elapsed) ++s->interrupts;
        }
        z80_step(&s->cpu);
        while (s->cpu.clocks >= s->next_line) {
            unsigned y = s->line;
            if (y < 192) render_line(s, y);
            if (y <= 192) {
                if (!s->line_count) {
                    s->line_count = s->reg[10];
                    s->line_irq = true;
                } else --s->line_count;
            } else s->line_count = s->reg[10];
            ++s->line;
            if (s->line == 193) { s->status |= 0x80; s->frame_irq = true; }
            if (s->line == 262) {
                s->line = 0; ++s->frames;
                s->scroll_y = s->reg[9];
            }
            s->next_line += 228;
        }
    }
}
