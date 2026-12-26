/* Native Evo API v2. One owner of the physical VDP at a time. */
#ifndef EVO_PICO9918_H
#define EVO_PICO9918_H
#include "evo_api.h"

typedef struct {
    const EvoAPI_t *api;
    bool v9938, f18a;
} EvoPico;

static inline bool evo_pico_open(EvoPico *p, const EvoAPI_t *api)
{
    if (!p) return false;
    p->api = NULL;
    p->v9938 = p->f18a = false;
    if (!evo_api_has_expansion_io(api) || !(api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) ||
        !(api->launch_settings & EVO_NATIVE_PICO_IO) || !api->vdp_write_checked) return false;
    p->api = api;
    p->v9938 = (api->launch_settings & EVO_NATIVE_V9938) != 0;
    return true;
}

static inline bool evo_pico_pair(const EvoPico *p, uint8_t lo, uint8_t hi)
{
    return p && p->api && p->api->port_out(EVO_PORT_PICO9918_CTRL, lo) &&
           p->api->port_out(EVO_PORT_PICO9918_CTRL, hi);
}

static inline bool evo_pico_reg(const EvoPico *p, unsigned r, uint8_t value)
{
    if (!p || !p->api || r >= 54 || (r == 50 && (value & 0xe0))) return false;
    if (!p->f18a && r >= 8 && (!p->v9938 || r > 46 || (r > 23 && r < 32))) return false;
    return evo_pico_pair(p, value, (uint8_t)(0x80 | r));
}

static inline bool evo_pico_regs(const EvoPico *p, unsigned first, const uint8_t *data, unsigned n)
{
    if (!data || first >= 54 || n > 54 - first) return false;
    for (unsigned i = 0; i < n; ++i)
        if (!evo_pico_reg(p, first+i, data[i])) return false;
    return true;
}

static inline int evo_pico_status(const EvoPico *p, unsigned s)
{
    if (!p || !p->api || s > (p->f18a ? 15u : p->v9938 ? 9u : 0u)) return -1;
    if (!s) return p->api->port_in(EVO_PORT_PICO9918_CTRL);
    if (!evo_pico_reg(p, 15, (uint8_t)s)) return -1;
    int value = p->api->port_in(EVO_PORT_PICO9918_CTRL);
    return evo_pico_reg(p, 15, 0) ? value : -1;
}

static inline bool evo_pico_f18a(EvoPico *p, bool enable)
{
    if (!p || !p->api || !(p->api->flags & EVO_API_FLAG_PICO9918)) return false;
    if (enable == p->f18a) return true;
    if (enable) {
        if (evo_pico_pair(p, 0x1c, 0xb9) && evo_pico_pair(p, 0x1c, 0xb9)) {
            p->f18a = true;
            int id = evo_pico_status(p, 1);
            if (id >= 0 && (id & 0xfc) == 0xe8) return true;
        }
    } else if (!evo_pico_reg(p, 47, 0) || !evo_pico_reg(p, 48, 1) ||
               !evo_pico_reg(p, 15, 0)) return false;
    if (!evo_pico_pair(p, 0, 0xb9)) return false;
    p->f18a = false;
    return !enable;
}

static inline bool evo_pico_v9938(const EvoPico *p)
{
    return p && p->api && p->v9938 && !p->f18a;
}

typedef struct { uint32_t address, size; const uint8_t *data; } EvoPicoSpan;

static inline bool evo_pico_range(const EvoPico *p, uint32_t a, uint32_t n)
{
    uint32_t limit = evo_pico_v9938(p) ? 0x20000u : 0x4000u;
    return p && p->api && a < limit && n <= limit - a;
}

/* Validate the whole list first. Preserve order, select each bank once per
   group and use the resident Z80 writer for every contiguous segment. */
static inline bool evo_pico_spans(const EvoPico *p, const EvoPicoSpan *list, unsigned count)
{
    if (!p || !p->api || (!list && count)) return false;
    for (unsigned i = 0; i < count; ++i)
        if (!evo_pico_range(p,list[i].address,list[i].size) ||
            (list[i].size && !list[i].data)) return false;
    int bank = -1;
    bool ok = true;
    for (unsigned i = 0; ok && i < count; ++i) {
        uint32_t a = list[i].address, n = list[i].size;
        const uint8_t *src = list[i].data;
        while (ok && n) {
            uint16_t off = a & 0x3fff, len = 0x4000 - off;
            if (len > n) len = (uint16_t)n;
            if (evo_pico_v9938(p) && bank != (int)(a >> 14)) {
                bank = (int)(a >> 14);
                ok = evo_pico_reg(p,14,(uint8_t)bank);
            }
            if (ok) ok = p->api->vdp_write_checked(off,src,len);
            src += len;
            a += len;
            n -= len;
        }
    }
    if (bank > 0 && !evo_pico_reg(p,14,0)) return false;
    return ok;
}

static inline bool evo_pico_write(const EvoPico *p, uint32_t a, const uint8_t *src, uint32_t n)
{
    EvoPicoSpan span = {a,n,src};
    return evo_pico_spans(p,&span,1);
}

static inline bool evo_pico_read(const EvoPico *p, uint32_t a, uint8_t *dst, uint32_t n)
{
    if (!evo_pico_range(p,a,n) || (n && !dst)) return false;
    bool ok = true;
    while (ok && n) {
        if (evo_pico_v9938(p)) ok = evo_pico_reg(p,14,(uint8_t)(a >> 14));
        if (ok) ok = evo_pico_pair(p,(uint8_t)a,(uint8_t)((a >> 8) & 63));
        while (ok && n) {
            int v = p->api->port_in(EVO_PORT_PICO9918_DATA);
            if (v < 0) { ok = false; break; }
            *dst++ = (uint8_t)v;
            --n;
            if (!(++a & 0x3fff)) break;
        }
    }
    return (!evo_pico_v9938(p) || evo_pico_reg(p,14,0)) && ok;
}

/* F18A layer. RGB444 entries are 0x0RGB. */
static inline bool evo_pico_palette(const EvoPico *p, unsigned first, const uint16_t *rgb, unsigned n)
{
    if (!p || !p->f18a || !rgb || first >= 64 || !n || n > 64-first) return false;
    if (!evo_pico_reg(p,47,(uint8_t)(0xc0 | first))) return false;
    bool ok = true;
    for (unsigned i = 0; ok && i < n; ++i)
        ok = p->api->port_out(EVO_PORT_PICO9918_DATA,(rgb[i] >> 8) & 15) &&
             p->api->port_out(EVO_PORT_PICO9918_DATA,(uint8_t)rgb[i]);
    return evo_pico_reg(p,47,0) && ok;
}

static inline bool evo_pico_scroll(const EvoPico *p, unsigned layer, uint8_t x, uint8_t y)
{
    unsigned r = layer == 1 ? 27 : 25;
    return p && p->f18a && (layer == 1 || layer == 2) &&
           evo_pico_reg(p,r,x) && evo_pico_reg(p,r+1,y);
}

static inline bool evo_pico_bitmap(const EvoPico *p, uint16_t base, uint8_t x, uint8_t y,
                                   uint8_t width, uint8_t height, uint8_t control)
{
    uint8_t regs[] = {(uint8_t)(base >> 6),x,y,width,height};
    return p && p->f18a && base < 0x4000 && !(base & 63) &&
           evo_pico_regs(p,32,regs,5) && evo_pico_reg(p,31,control);
}

static inline bool evo_pico_layers(const EvoPico *p, uint8_t enhanced1, uint8_t enhanced2,
                                   uint8_t palettes, uint8_t pages)
{
    return p && p->f18a && !(enhanced2 & 0xe0) && evo_pico_reg(p,24,palettes) &&
           evo_pico_reg(p,29,pages) && evo_pico_reg(p,49,enhanced1) &&
           evo_pico_reg(p,50,enhanced2);
}

/* Mode bits only. Caller supplies table locations, page, sprite and timing bits. */
typedef enum {
    EVO_V99_G1=0, EVO_V99_G2=2, EVO_V99_G3=4, EVO_V99_G4=6, EVO_V99_G5=8,
    EVO_V99_G6=10, EVO_V99_G7=14, EVO_V99_TEXT1=0x1000, EVO_V99_TEXT2=0x1004,
    EVO_V99_MULTI=0x0800
} EvoV99Mode;

static inline bool evo_pico_mode(const EvoPico *p, EvoV99Mode mode, uint8_t r1, uint8_t r9)
{
    if (!evo_pico_v9938(p)) return false;
    return evo_pico_reg(p,1,0x80) && evo_pico_reg(p,0,(uint8_t)mode) &&
           evo_pico_reg(p,8,8) && evo_pico_reg(p,9,r9) &&
           evo_pico_reg(p,1,(uint8_t)((r1 & 0xc3) | (mode >> 8)));
}

static inline bool evo_pico_page(const EvoPico *p, EvoV99Mode mode, unsigned page)
{
    bool wide = mode == EVO_V99_G6 || mode == EVO_V99_G7;
    if (!evo_pico_v9938(p) || (!wide && mode != EVO_V99_G4 && mode != EVO_V99_G5) ||
        page >= (wide ? 2u : 4u)) return false;
    return evo_pico_reg(p,2,(uint8_t)(0x1f | (page << 5)));
}

typedef enum {
    EVO_V99_STOP=0, EVO_V99_POINT=0x40, EVO_V99_PSET=0x50, EVO_V99_SRCH=0x60,
    EVO_V99_LINE=0x70, EVO_V99_LMMV=0x80, EVO_V99_LMMM=0x90, EVO_V99_LMCM=0xa0,
    EVO_V99_LMMC=0xb0, EVO_V99_HMMV=0xc0, EVO_V99_HMMM=0xd0, EVO_V99_YMMM=0xe0,
    EVO_V99_HMMC=0xf0
} EvoV99Op;

typedef struct {
    uint16_t sx, sy, dx, dy, nx, ny;
    uint8_t color, argument, opcode; /* R44, R45, R46 including logical operation */
} EvoV99Command;

static inline bool evo_pico_wait(const EvoPico *p, unsigned polls, bool transfer)
{
    if (!evo_pico_v9938(p)) return false;
    while (polls--) {
        int s = evo_pico_status(p,2);
        if (s < 0) return false;
        if (transfer ? (s & 128) : !(s & 1)) return true;
        if (!(s & 1)) break;
    }
    return false;
}

static inline bool evo_pico_command(const EvoPico *p, const EvoV99Command *c, unsigned polls)
{
    if (!c || !evo_pico_v9938(p)) return false;
    if (!c->opcode) return evo_pico_reg(p,46,0);
    if (c->opcode < 0x40 || !evo_pico_wait(p,polls,false)) return false;
    const uint16_t words[] = {c->sx,c->sy,c->dx,c->dy,c->nx,c->ny};
    for (unsigned i = 0; i < 6; ++i)
        if (!evo_pico_reg(p,32+2*i,(uint8_t)words[i]) ||
            !evo_pico_reg(p,33+2*i,(uint8_t)(words[i] >> 8))) return false;
    return evo_pico_reg(p,44,c->color) && evo_pico_reg(p,45,c->argument) &&
           evo_pico_reg(p,46,c->opcode);
}

/* High speed commands use pixel coordinates and a packed byte color.
   The caller must align X and width to whole bytes for the current mode. */
static inline bool evo_pico_fill(const EvoPico *p, uint16_t x, uint16_t y,
                                 uint16_t w, uint16_t h, uint8_t color, unsigned polls)
{
    EvoV99Command c = {0,0,x,y,w,h,color,0,EVO_V99_HMMV};
    return w && h && evo_pico_command(p,&c,polls) && evo_pico_wait(p,polls,false);
}

static inline bool evo_pico_copy(const EvoPico *p, uint16_t sx, uint16_t sy,
                                 uint16_t dx, uint16_t dy, uint16_t w, uint16_t h,
                                 unsigned polls)
{
    EvoV99Command c = {sx,sy,dx,dy,w,h,0,0,EVO_V99_HMMM};
    return w && h && evo_pico_command(p,&c,polls) && evo_pico_wait(p,polls,false);
}

/* For LMMC/HMMC the first byte travels in R44 before R46 starts the command. */
static inline bool evo_pico_cpu(const EvoPico *p, EvoV99Command c, uint8_t *data,
                                uint32_t n, unsigned polls)
{
    unsigned op = c.opcode & 0xf0;
    bool read = op == EVO_V99_LMCM;
    if (!data || !n || (!read && op != EVO_V99_LMMC && op != EVO_V99_HMMC)) return false;
    if (!read) c.color = data[0];
    if (!evo_pico_command(p,&c,polls)) return false;
    for (uint32_t i = read ? 0u : 1u; i < n; ++i) {
        if (!evo_pico_wait(p,polls,true)) goto abort_transfer;
        if (read) {
            int value = evo_pico_status(p,7);
            if (value < 0) goto abort_transfer;
            data[i] = (uint8_t)value;
        } else if (!evo_pico_reg(p,44,data[i])) goto abort_transfer;
    }
    if (evo_pico_wait(p,polls,false)) return true;
abort_transfer:
    (void)evo_pico_reg(p,46,0);
    return false;
}

static inline bool evo_pico_sprites(const EvoPico *p, uint32_t attributes, uint32_t patterns)
{
    if (!p || !p->api || (attributes & 127) || (patterns & 2047) ||
        !evo_pico_range(p,attributes,128) || !evo_pico_range(p,patterns,2048)) return false;
    if (evo_pico_v9938(p) && !evo_pico_reg(p,11,(uint8_t)(attributes >> 15))) return false;
    return evo_pico_reg(p,5,(uint8_t)(attributes >> 7)) &&
           evo_pico_reg(p,6,(uint8_t)(patterns >> 11));
}

static inline bool evo_pico_close(EvoPico *p)
{
    if (!p || !p->api || (p->f18a && !evo_pico_f18a(p,false))) return false;
    if (p->v9938 && (!evo_pico_reg(p,46,0) || !evo_pico_reg(p,45,0) || !evo_pico_reg(p,15,0) ||
                     !evo_pico_reg(p,14,0))) return false;
    p->api = NULL;
    return true;
}
#endif
