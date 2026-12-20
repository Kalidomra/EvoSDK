/* Graphics II conversion and tile transport adapted from the local NES Evo app. */
#include <string.h>
#include "video.h"
#define SMS_ROW_CACHE_BITS 11
enum {
    BAND_TILES = 256, TILE_COUNT = 3 * BAND_TILES, TILE_ROWS = 8,
    MAX_RUN = 32, ROW_CACHE_BITS = SMS_ROW_CACHE_BITS, TILE_HASH_SIZE = 512, IO_BYTES = SMS_VIDEO_IO_BYTES,
    DEADLINE_CHECK_BYTES = 144
};
typedef struct {
    uint8_t pattern[TILE_ROWS];
    uint8_t color[TILE_ROWS];
} Tile;

static Tile current[TILE_COUNT], sent[TILE_COUNT];
static uint8_t changes[TILE_COUNT];
static bool valid[TILE_COUNT];
static uint8_t names[2][TILE_COUNT], next_names[TILE_COUNT];
static bool name_valid[2];
static unsigned active_names;
static uint8_t nearest[64];
static uint8_t mapped_pairs[64][64];
static uint16_t distance[16][16];
static bool initialized;
static const bool protect_visible_tiles = true;
/* Exact mapped source rows: no hash-only dirty decisions. */
static uint32_t source_rows[TILE_COUNT][8];
static uint8_t previous_sprite_mask[256*192/8];
static bool previous_has_mask;
static bool previous_limit_scenery;
static SmsVideoStats stats;
SmsVideoStats sms_video_stats(void) { return stats; }
static SmsVideoPerf perf;
static unsigned io_kind;
SmsVideoPerf sms_video_perf(void) {return perf;}
static void (*realtime_service)(void);
static void (*before_transfer)(void);
void sms_video_set_service(void (*service)(void)) {realtime_service=service;}
void sms_video_set_before_transfer(void (*service)(void)) {before_transfer=service;}
static void service_checkpoint(void)
{
    if(realtime_service) {++perf.service_calls;realtime_service();}
}
static void note_io(const EvoAPI_t *api,uint32_t started,unsigned payload)
{
    ++perf.io_calls;
    perf.bytes_by_kind[io_kind]+=payload;
    ++perf.calls_by_kind[io_kind];
    if(api->get_cycle_count) {
        uint32_t completed=api->get_cycle_count();
        uint32_t elapsed=completed-started;
        perf.io_cycles+=elapsed;
        if(elapsed>perf.io_max_cycles) perf.io_max_cycles=elapsed;
    }
    service_checkpoint();
}
static void video_commit(const EvoAPI_t *api,uint16_t length)
{
    unsigned payload=api->vdp_stream[0]==2?
        ((unsigned)api->vdp_stream[3]<<8)|api->vdp_stream[4]:
        length-2u-3u*api->vdp_stream[1];
    if(before_transfer && payload>=DEADLINE_CHECK_BYTES) before_transfer();
    uint32_t started=api->get_cycle_count?api->get_cycle_count():0;
    api->commit_vdp_nowait(length);
    note_io(api,started,payload);
}
static void video_write(const EvoAPI_t *api,uint16_t address,const uint8_t *data,unsigned length)
{
    while(length) {
        unsigned n=length>IO_BYTES?IO_BYTES:length;
        if(before_transfer && n>=DEADLINE_CHECK_BYTES) before_transfer();
        uint32_t started=api->get_cycle_count?api->get_cycle_count():0;
        api->vdp_write(address,data,(uint16_t)n);note_io(api,started,n);
        address=(uint16_t)(address+n);data+=n;length-=n;
    }
}
static uint32_t measure(const EvoAPI_t *api,unsigned phase,uint32_t started)
{
    if(!api->get_cycle_count) return 0;
    uint32_t now=api->get_cycle_count(),elapsed=now-started;
    perf.cycles[phase]+=elapsed;
    if(elapsed>perf.maximum[phase]) perf.maximum[phase]=elapsed;
    return now;
}
enum { SPRITE_COUNT=32, SPRITE_BYTES=32, DETAIL_BANDS=12, PLANES_PER_LINE=4 };
typedef struct {
    uint8_t patterns[SPRITE_COUNT][SPRITE_BYTES], attributes[SPRITE_COUNT*4];
    unsigned count;
} SpriteFrame;
static SpriteFrame sprite_next,sprite_banks[2];
static bool sprite_valid[2];
static bool sprite_pattern_known[2*SPRITE_COUNT];
static unsigned active_sprites;
static uint32_t row_keys[1u << ROW_CACHE_BITS];
static uint16_t row_encodings[1u << ROW_CACHE_BITS];

/* RGB approximations for the ColecoVision Graphics II palette. */
static const uint8_t tms[16][3] = {
    {0,0,0}, {0,0,0}, {33,200,66}, {94,220,120},
    {84,85,237}, {125,118,252}, {212,82,77}, {66,235,245},
    {252,85,84}, {255,121,120}, {212,193,84}, {230,206,128},
    {33,176,59}, {201,91,186}, {204,204,204}, {255,255,255}
};

static unsigned rgb_error(const uint8_t *a, const uint8_t *b)
{
    int r = a[0] - b[0], g = a[1] - b[1], bdiff = a[2] - b[2];
    return (unsigned)(2 * r * r + 4 * g * g + bdiff * bdiff);
}

void sms_video_setup(const EvoAPI_t *api)
{
    realtime_service=NULL;
    before_transfer=NULL;
    for (unsigned i=0; i<64; ++i) {
        uint8_t rgb[3] = {(i & 3)*85, ((i >> 2)&3)*85, ((i >> 4)&3)*85};
        unsigned best=UINT32_MAX;
        for (unsigned c=1; c<16; ++c) {
            unsigned error=rgb_error(rgb,tms[c]);
            if (error<best) {best=error; nearest[i]=c;}
        }
    }
    /* User-selected blue presentation for SMS #00AAFF, applied to all ROMs. */
    nearest[0x38] = 5; /* TMS light blue */
    for (unsigned left=0;left<64;++left)
        for (unsigned right=0;right<64;++right)
            mapped_pairs[left][right]=(uint8_t)((nearest[left]<<4)|nearest[right]);
    for (unsigned a=1;a<16;++a) for(unsigned b=1;b<16;++b)
        distance[a][b]=rgb_error(tms[a],tms[b])>>4;
    memset(valid,0,sizeof(valid)); memset(name_valid,0,sizeof(name_valid));
    memset(row_keys,0,sizeof(row_keys)); memset(row_encodings,0,sizeof(row_encodings));
    active_names=0; initialized=false;
    memset(&stats,0,sizeof(stats));
    memset(&perf,0,sizeof(perf));
    memset(sprite_valid,0,sizeof(sprite_valid));
    memset(sprite_pattern_known,0,sizeof(sprite_pattern_known));
    memset(&sprite_next,0,sizeof(sprite_next));active_sprites=0;
    previous_has_mask=false;
    api->vdp_write_reg(1,0x82); api->vdp_write_reg(0,2);
    api->vdp_write_reg(2,6); api->vdp_write_reg(3,255);
    api->vdp_write_reg(4,3); api->vdp_write_reg(5,0x36);
    api->vdp_write_reg(6,7); api->vdp_write_reg(7,1);
    const uint8_t end=0xd0;
    api->vdp_write(0x1b00,&end,1);
}
static void encode_row(uint32_t key,
                       uint8_t *pattern, uint8_t *color)
{
    unsigned slot = (key * 0x9e3779b9u) >> (32 - ROW_CACHE_BITS);
    if (row_keys[slot] == key) {
        *pattern = (uint8_t)row_encodings[slot];
        *color = (uint8_t)(row_encodings[slot]>>8);
        return;
    }
    uint8_t mapped[8];
    uint8_t count[16] = {0};
    for (unsigned x = 0; x < 8; ++x) {
        mapped[x]=(uint8_t)((key>>(28-4*x))&15);
        ++count[mapped[x]];
    }
    /* Doom's pair-search principle: minimize error over the complete run,
       rather than anchoring the pair to its most frequent color. Restrict
       candidates to colors actually present to preserve flat pixel art. */
    unsigned background=mapped[0],foreground=mapped[0],best=UINT32_MAX;
    for(unsigned a=1;a<16;++a) if(count[a])
        for(unsigned b=a;b<16;++b) if(count[b]) {
            unsigned error=0;
            for(unsigned c=1;c<16;++c) if(count[c]) {
                unsigned da=distance[c][a],db=distance[c][b];
                error+=count[c]*(da<db?da:db);
            }
            if(error<best) {best=error;background=a;foreground=b;}
        }
    unsigned bits = 0;
    for (unsigned x = 0; x < 8; ++x) {
        unsigned c = mapped[x];
        bits = (bits << 1) | (distance[c][foreground] < distance[c][background]);
    }
    *pattern = (uint8_t)bits;
    *color = (uint8_t)((foreground << 4) | background);
    row_keys[slot] = key;
    row_encodings[slot] = (uint16_t)((unsigned)*pattern|((unsigned)*color<<8));
}

static void convert_frame(const uint8_t *pixels)
{
    for(unsigned cell=0;cell<TILE_COUNT;++cell) {
        unsigned x=(cell%32)*8,y=(cell/32)*8;
        uint32_t keys[8];
        for(unsigned row=0;row<8;++row) {
            const uint8_t *source=pixels+(y+row)*256+x;
            keys[row]=((uint32_t)mapped_pairs[source[0]&63][source[1]&63]<<24) |
                      ((uint32_t)mapped_pairs[source[2]&63][source[3]&63]<<16) |
                      ((uint32_t)mapped_pairs[source[4]&63][source[5]&63]<<8) |
                      mapped_pairs[source[6]&63][source[7]&63];
        }
        if(initialized && memcmp(keys,source_rows[cell],sizeof(keys))==0) {
            ++stats.reused_tiles; continue;
        }
        ++stats.converted_tiles;
        for(unsigned row=0;row<8;++row)
            if(!initialized || keys[row]!=source_rows[cell][row])
                encode_row(keys[row],&current[cell].pattern[row],&current[cell].color[row]);
        memcpy(source_rows[cell],keys,sizeof(keys));
    }
}

static unsigned tile_index(const Tile *tiles, const uint16_t *buckets, const Tile *tile)
{
    uint32_t hash = 2166136261u;
    const uint8_t *bytes = (const uint8_t *)tile;
    for (unsigned i = 0; i < sizeof(*tile); ++i)
        hash = (hash ^ bytes[i]) * 16777619u;
    unsigned bucket = (hash ^ (hash >> 16)) & (TILE_HASH_SIZE - 1);
    while (buckets[bucket] != 0 &&
           memcmp(&tiles[buckets[bucket] - 1], tile, sizeof(*tile)) != 0)
        bucket = (bucket + 1) & (TILE_HASH_SIZE - 1);
    return bucket;
}

/* A Graphics II name refers to a pattern/color pair within its own 64-line
   band. Pin every reusable slot before assigning new content. */
static void assign_band(unsigned base)
{
    const Tile *tiles = current + base;
    uint16_t buckets[TILE_HASH_SIZE] = {0};
    uint16_t source[BAND_TILES], assigned[BAND_TILES];
    bool pinned[BAND_TILES] = {0}, visible[BAND_TILES] = {0};
    /* One-based target representative, or UINT16_MAX for mixed viewers. */
    uint16_t visible_target[BAND_TILES] = {0};
    for (unsigned cell = 0; cell < BAND_TILES; ++cell) {
        unsigned bucket = tile_index(tiles, buckets, &tiles[cell]);
        if (buckets[bucket] == 0)
            buckets[bucket] = (uint16_t)(cell + 1);
        source[cell] = (uint16_t)(buckets[bucket] - 1);
        assigned[cell] = BAND_TILES;
        if (initialized) {
            unsigned slot = names[active_names][base + cell];
            visible[slot] = true;
            if (visible_target[slot] == 0)
                visible_target[slot] = (uint16_t)(source[cell] + 1);
            else if (visible_target[slot] != source[cell] + 1)
                visible_target[slot] = UINT16_MAX;
        }
    }
    for (unsigned slot = 0; slot < BAND_TILES; ++slot) {
        if (!valid[base + slot])
            continue;
        unsigned bucket = tile_index(tiles, buckets, &sent[base + slot]);
        unsigned representative = buckets[bucket];
        if (representative != 0 && assigned[representative - 1] == BAND_TILES) {
            assigned[representative - 1] = (uint16_t)slot;
            pinned[slot] = true;
        }
    }
    unsigned empty = 0, hidden = 0, any = 0;
    for (unsigned cell = 0; cell < BAND_TILES; ++cell) {
        unsigned representative = source[cell];
        if (assigned[representative] == BAND_TILES) {
            while (empty < BAND_TILES && valid[base + empty])
                ++empty;
            unsigned slot = empty;
            if (slot == BAND_TILES) {
                while (hidden < BAND_TILES && (visible[hidden] || pinned[hidden]))
                    ++hidden;
                slot = hidden;
            }
            if (slot == BAND_TILES) {
                if (protect_visible_tiles) {
                    unsigned current_slot = names[active_names][base + cell];
                    /* Only update an active slot when all its viewers want the replacement. */
                    if (pinned[current_slot] ||
                        visible_target[current_slot] != representative + 1) {
                        next_names[base + cell] = (uint8_t)current_slot;
                        continue;
                    }
                    slot = current_slot;
                } else
                {
                    while (pinned[any])
                        ++any;
                    slot = any;
                }
            }
            unsigned address = base + slot;
            const Tile *tile = &tiles[representative];
            changes[address] = !valid[address] ? 3 :
                (memcmp(tile->pattern, sent[address].pattern, TILE_ROWS) != 0) |
                ((memcmp(tile->color, sent[address].color, TILE_ROWS) != 0) << 1);
            sent[address] = *tile;
            valid[address] = true;
            assigned[representative] = (uint16_t)slot;
            pinned[slot] = true;
        }
        next_names[base + cell] = (uint8_t)assigned[representative];
    }
}

static bool upload_tiles(const EvoAPI_t *api)
{
    io_kind=0;
    uint8_t *stream = api->vdp_stream;
    unsigned tile_limit=SMS_TILE_PACKET_BYTES;
    unsigned capacity=api->vdp_stream_size<tile_limit?api->vdp_stream_size:tile_limit;
    unsigned length = 2;
    stream[0] = 0x03;
    stream[1] = 0;

    for (unsigned tile = 0; tile < TILE_COUNT;) {
        unsigned mask = changes[tile];
        if (mask == 0) {
            ++tile;
            continue;
        }
        unsigned count = 1;
        unsigned bytes_per_tile = mask == 3 ? 16 : 8;
        unsigned run_limit = (capacity - 5) / bytes_per_tile;
        while (count < MAX_RUN && count < run_limit && tile + count < TILE_COUNT &&
               changes[tile + count] == mask)
            ++count;
        unsigned record_size = 3 + bytes_per_tile * count;
        if (length + record_size > capacity || stream[1] == 255) {
            video_commit(api,(uint16_t)length);
            length = 2;
            stream[0] = 0x03;
            stream[1] = 0;
        }
        unsigned address = 8 * tile;
        stream[length++] = (uint8_t)address;
        stream[length++] = (uint8_t)((address >> 8) | 0x40);
        stream[length++] = (uint8_t)(mask | ((count - 1) << 3));
        if (mask & 1)
            for (unsigned i = 0; i < count; ++i, length += 8)
                memcpy(stream + length, sent[tile + i].pattern, 8);
        if (mask & 2)
            for (unsigned i = 0; i < count; ++i, length += 8)
                memcpy(stream + length, sent[tile + i].color, 8);
        ++stream[1];
        tile += count;
    }
    if (stream[1] != 0) {
        stream[0] = 0x04;
        video_commit(api,(uint16_t)length);
    }
    return true;
}

static int upload_names(const EvoAPI_t *api)
{
    io_kind=1;
    if (initialized && memcmp(names[active_names], next_names, TILE_COUNT) == 0)
        return -1;

    unsigned target = active_names ^ 1;
    uint8_t *stream = api->vdp_stream;
    unsigned capacity = api->vdp_stream_size - 5;
    if(capacity>IO_BYTES) capacity=IO_BYTES;
#ifdef SMS_HOST_APP
    extern void sms_test_name_spans(const uint8_t *old, const uint8_t *next,
                                    unsigned count, unsigned capacity);
    sms_test_name_spans(name_valid[target] ? names[target] : NULL,
                        next_names, TILE_COUNT, capacity);
#endif
    for (unsigned first = 0; first < TILE_COUNT;) {
        if (name_valid[target] && names[target][first] == next_names[first]) {
            ++first;
            continue;
        }
        unsigned limit = first + capacity;
        if (limit > TILE_COUNT)
            limit = TILE_COUNT;
        unsigned end = limit;
        if (name_valid[target]) {
            end = first + 1;
            /* A small clean gap costs less than another Z80 transfer. */
            for (unsigned i = end; i < limit && i - end <= 24; ++i)
                if (names[target][i] != next_names[i])
                    end = i + 1;
        }
        unsigned address = (0x1800u + target * 0x400u) + first;
        unsigned count = end - first;
        stream[0] = 0x02;
        stream[1] = (uint8_t)address;
        stream[2] = (uint8_t)((address >> 8) | 0x40);
        stream[3] = (uint8_t)(count >> 8);
        stream[4] = (uint8_t)count;
        memcpy(stream + 5, next_names + first, count);
        video_commit(api,(uint16_t)(count + 5));
        first = end;
    }
    memcpy(names[target], next_names, TILE_COUNT);
    name_valid[target] = true;
    active_names = target;
    return (int)(6 + target);
}

/* Like SMB's layered VDP sprites, these monochrome planes restore colors
   that Graphics II cannot represent. Selection is based on visible SMS
   sprite pixels and conversion error, never object identities or game RAM.
   Aligned 16-line bands make the four-sprite scanline bound unconditional. */
static void prepare_detail(const uint8_t *sprite_mask,bool limit_scenery)
{
    /* Expand four pattern bits into four color-nibble masks. */
    static const uint16_t nibble_mask[16]={
        0x0000,0x000f,0x00f0,0x00ff,0x0f00,0x0f0f,0x0ff0,0x0fff,
        0xf000,0xf00f,0xf0f0,0xf0ff,0xff00,0xff0f,0xfff0,0xffff
    };
    const uint32_t actor_priority = 1u << 31;
    typedef struct {uint32_t score;uint8_t block,color;} Candidate;
    Candidate candidates[DETAIL_BANDS*PLANES_PER_LINE]={0};
    for(unsigned band=0;band<DETAIL_BANDS;++band) {
        Candidate *best=candidates+band*PLANES_PER_LINE;
        for(unsigned block=0;block<16;++block) {
            uint32_t scores[16]={0};
            unsigned actor_colors=0;
            for(unsigned row=0;row<16;++row) for(unsigned half=0;half<2;++half) {
                unsigned y=band*16+row,tile_x=block*2+half;
                unsigned cell=(y/8)*32+tile_x;
                unsigned pair=current[cell].color[y&7];
                unsigned pattern=current[cell].pattern[y&7];
                unsigned background=pair&15,foreground=pair>>4;
                uint32_t mask=((uint32_t)nibble_mask[pattern>>4]<<16)|nibble_mask[pattern&15];
                uint32_t displayed=(background*0x11111111u)^
                    (((background^foreground)*0x11111111u)&mask);
                uint32_t source=source_rows[cell][y&7];
                uint32_t diff=source^displayed;
                uint32_t mismatches=(diff|(diff>>1)|(diff>>2)|(diff>>3))&0x11111111u;
                unsigned visible=sprite_mask?sprite_mask[y*32+tile_x]:0;
                /* Walk only the pixels that could use a correction plane. */
                while(mismatches) {
                    unsigned shift=(unsigned)__builtin_ctz(mismatches);
                    mismatches&=mismatches-1;
                    unsigned desired=(source>>shift)&15;
                    unsigned actual=(displayed>>shift)&15;
                    bool sprite=(visible&(1u<<(shift/4)))!=0;
                    if(sprite) actor_colors |= 1u << desired;
                    scores[desired]+=sprite?1000000u:1u+distance[desired][actual];
                }
            }
            for(unsigned c=1;c<16;++c) {
                Candidate item={scores[c],(uint8_t)block,(uint8_t)c};
                if(limit_scenery && (actor_colors & (1u << c))) item.score |= actor_priority;
                for(unsigned i=0;i<PLANES_PER_LINE;++i) if(item.score>best[i].score) {
                    for(unsigned j=PLANES_PER_LINE-1;j>i;--j) best[j]=best[j-1];
                    best[i]=item;break;
                }
            }
        }
    }
    memset(&sprite_next,0,sizeof(sprite_next));
    unsigned scenery_planes=0;
    for(unsigned plane=0;plane<SPRITE_COUNT;++plane) {
        unsigned selected=0;
        for(unsigned i=1;i<DETAIL_BANDS*PLANES_PER_LINE;++i)
            if(candidates[i].score>candidates[selected].score) selected=i;
        Candidate *item=&candidates[selected];
        if(!item->score) break;
        if(limit_scenery && !(item->score & actor_priority) && scenery_planes++ >= 2) break;
        unsigned top=(selected/PLANES_PER_LINE)*16,left=item->block*16;
        uint8_t *attribute=sprite_next.attributes+plane*4;
        attribute[0]=(uint8_t)(top-1);attribute[1]=(uint8_t)left;
        attribute[3]=item->color;
        for(unsigned row=0;row<16;++row) for(unsigned col=0;col<16;++col) {
            unsigned y=top+row,x=left+col;
            const Tile *tile=&current[(y/8)*32+x/8];
            unsigned pair=tile->color[y&7];
            unsigned actual=(tile->pattern[y&7]&(0x80u>>(x&7)))?pair>>4:pair&15;
            unsigned desired=(source_rows[(y/8)*32+x/8][y&7]>>(28-4*(x&7)))&15;
            if(desired==item->color && actual!=desired)
                sprite_next.patterns[plane][row+(col/8)*16]|=(uint8_t)(0x80u>>(col&7));
        }
        ++sprite_next.count;item->score=0;
    }
    /* Selection scores decide which disjoint correction planes survive, not
       their VDP slot identities. Keep spatial/color order stable so a score
       fluctuation does not upload every later pattern into a different slot. */
    for(unsigned i=1;i<sprite_next.count;++i) {
        uint8_t attribute[4],pattern[SPRITE_BYTES];
        memcpy(attribute,sprite_next.attributes+i*4,4);
        memcpy(pattern,sprite_next.patterns[i],SPRITE_BYTES);
        unsigned key=((unsigned)(uint8_t)(attribute[0]+1)<<12) |
                     ((unsigned)attribute[1]<<4) | attribute[3];
        unsigned j=i;
        while(j) {
            const uint8_t *previous=sprite_next.attributes+(j-1)*4;
            unsigned old_key=((unsigned)(uint8_t)(previous[0]+1)<<12) |
                             ((unsigned)previous[1]<<4) | previous[3];
            if(old_key<=key) break;
            memcpy(sprite_next.attributes+j*4,previous,4);
            memcpy(sprite_next.patterns[j],sprite_next.patterns[j-1],SPRITE_BYTES);
            --j;
        }
        memcpy(sprite_next.attributes+j*4,attribute,4);
        memcpy(sprite_next.patterns[j],pattern,SPRITE_BYTES);
    }
}

static uint8_t *sprite_pattern_at(unsigned slot)
{
    return sprite_banks[slot/SPRITE_COUNT].patterns[slot%SPRITE_COUNT];
}

static int upload_detail(const EvoAPI_t *api)
{
    io_kind=2;
    /* Attribute pattern indices depend on the target bank. Compare semantic
       attributes before assigning those indices to avoid spurious updates. */
    SpriteFrame *active=&sprite_banks[active_sprites];
    bool same=sprite_valid[active_sprites] && active->count==sprite_next.count;
    for(unsigned i=0;same && i<sprite_next.count;++i)
        same=active->attributes[i*4]==sprite_next.attributes[i*4] &&
             active->attributes[i*4+1]==sprite_next.attributes[i*4+1] &&
             active->attributes[i*4+3]==sprite_next.attributes[i*4+3] &&
             !memcmp(sprite_pattern_at(active->attributes[i*4+2]/4),
                     sprite_next.patterns[i],SPRITE_BYTES);
    if(same) return -1;
    unsigned target=active_sprites^1;
    SpriteFrame *old=&sprite_banks[target];
    enum { SLOTS=2*SPRITE_COUNT };
    bool reserved[SLOTS]={0},dirty[SLOTS]={0};
    uint8_t assigned[SPRITE_COUNT];
    if(sprite_valid[active_sprites])
        for(unsigned i=0;i<active->count;++i)
            reserved[active->attributes[i*4+2]/4]=true;

    /* The attribute index can address either half of the pattern pool. */
    for(unsigned i=0;i<sprite_next.count;++i) {
        unsigned preferred=sprite_valid[target] && i<old->count ?
                           old->attributes[i*4+2]/4 : SLOTS;
        unsigned slot=preferred;
        if(slot==SLOTS || memcmp(sprite_pattern_at(slot),sprite_next.patterns[i],SPRITE_BYTES)) {
            for(slot=0;slot<SLOTS;++slot)
                if(sprite_pattern_known[slot] &&
                   !memcmp(sprite_pattern_at(slot),sprite_next.patterns[i],SPRITE_BYTES))
                    break;
        }
        assigned[i]=(uint8_t)slot;
        if(slot<SLOTS) reserved[slot]=true;
    }

    unsigned free_slot=0,free_count=0;
    for(unsigned i=0;i<sprite_next.count;++i) {
        unsigned slot=assigned[i];
        if(slot==SLOTS) {
            if(!free_count) {
                /* Allocate a contiguous free run so pattern writes can share one call. */
                for(unsigned pass=0;pass<2;++pass) {
                    unsigned base=(target^pass)*SPRITE_COUNT;
                    for(unsigned first=base;first<base+SPRITE_COUNT;) {
                        if(reserved[first]) {++first;continue;}
                        unsigned end=first+1;
                        while(end<base+SPRITE_COUNT && !reserved[end]) ++end;
                        if(end-first>free_count) {
                            free_slot=first;
                            free_count=end-first;
                        }
                        first=end;
                    }
                }
            }
            slot=free_slot++;
            --free_count;
            reserved[slot]=true;
            sprite_pattern_known[slot]=true;
            dirty[slot]=true;
            memcpy(sprite_pattern_at(slot),sprite_next.patterns[i],SPRITE_BYTES);
        }
        sprite_next.attributes[i*4+2]=(uint8_t)(slot*4);
    }
    for(unsigned slot=0;slot<SLOTS;) {
        if(!dirty[slot]) {++slot;continue;}
        unsigned first=slot++;
        unsigned bank_end=(first/SPRITE_COUNT+1)*SPRITE_COUNT;
        while(slot<bank_end && dirty[slot]) ++slot;
        const uint8_t *patterns=(const uint8_t *)&sprite_banks[first/SPRITE_COUNT].patterns;
        video_write(api,(uint16_t)(0x3800+first*SPRITE_BYTES),
                    patterns+(first%SPRITE_COUNT)*SPRITE_BYTES,(slot-first)*SPRITE_BYTES);
    }
    if(!sprite_valid[target] || old->count!=sprite_next.count ||
       memcmp(old->attributes,sprite_next.attributes,sprite_next.count*4)) {
        unsigned n=sprite_next.count*4;
        video_write(api,(uint16_t)(0x1b00+target*128),sprite_next.attributes,n);
        if(sprite_next.count<32) {
            const uint8_t end=0xd0;
            video_write(api,(uint16_t)(0x1b00+target*128+n),&end,1);
        }
    }
    memcpy(old->attributes,sprite_next.attributes,sprite_next.count*4);
    old->count=sprite_next.count;
    sprite_valid[target]=true;active_sprites=target;
    return 0x36+(int)target;
}

bool sms_video_present(const EvoAPI_t *api, const uint8_t *pixels,
                       const uint8_t *sprite_mask, bool limit_scenery)
{
    uint32_t timer=api->get_cycle_count?api->get_cycle_count():0;
    ++perf.samples;
    uint32_t before=stats.converted_tiles;
    convert_frame(pixels);
    timer=measure(api,SMS_PERF_CONVERT,timer);
    bool same_mask=previous_has_mask==(sprite_mask!=NULL) &&
        (!sprite_mask || !memcmp(previous_sprite_mask,sprite_mask,sizeof(previous_sprite_mask)));
    if(initialized && before==stats.converted_tiles && same_mask && previous_limit_scenery==limit_scenery) {
        ++stats.reused_detail_frames;
    } else {
        ++stats.detail_rebuilds;
        prepare_detail(sprite_mask,limit_scenery);
        if(sprite_mask) memcpy(previous_sprite_mask,sprite_mask,sizeof(previous_sprite_mask));
        previous_limit_scenery=limit_scenery;
        previous_has_mask=sprite_mask!=NULL;
    }
    timer=measure(api,SMS_PERF_DETAIL,timer);
    memset(changes,0,sizeof(changes));
    for(unsigned base=0;base<TILE_COUNT;base+=BAND_TILES) assign_band(base);
    timer=measure(api,SMS_PERF_ASSIGN,timer);
    /* All source-dependent conversion is complete. Services may now advance
       the guest framebuffer while these immutable tiles/sprites are sent. */
    service_checkpoint();
    if(!upload_tiles(api)) return false;
    int name_reg=upload_names(api);
    timer=measure(api,SMS_PERF_TILES,timer);
    int sprite_reg=upload_detail(api);
    if(name_reg>=0) api->vdp_write_reg(2,(uint8_t)name_reg);
    if(sprite_reg>=0) api->vdp_write_reg(5,(uint8_t)sprite_reg);
    if(!initialized) api->vdp_write_reg(1,0xc2);
    measure(api,SMS_PERF_SPRITES,timer);
    initialized=true;
#ifdef SMS_HOST_TEST
    extern void sms_test_tile(unsigned cell,const uint8_t *pattern,const uint8_t *color);
    for(unsigned cell=0;cell<TILE_COUNT;++cell) {
        const Tile *tile = &sent[(cell / BAND_TILES) * BAND_TILES + next_names[cell]];
        sms_test_tile(cell,tile->pattern,tile->color);
    }
    extern void sms_test_frame(const uint8_t *pixels,const uint8_t *palette);
    sms_test_frame(pixels,nearest);
#endif
    return true;
}
