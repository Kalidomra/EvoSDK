#include "evo.h"

const EvoAPI_t *evo;
static uint8_t screen[24][32], shown[24][32];
static uint8_t sprites[32 * 4 + 1];
static unsigned sprite_bytes, previous_bytes, sound_frames;

void evo_clear(void) {
    for (unsigned y = 0; y < 24; ++y)
        for (unsigned x = 0; x < 32; ++x)
            screen[y][x] = ' ';
}

void evo_text(int x, int y, const char *text) {
    if (y < 0 || y >= 24) return;
    for (; *text && x < 32; ++text, ++x)
        if (x >= 0) screen[y][x] = (uint8_t)*text;
}

void evo_number(int x, int y, unsigned value, unsigned digits) {
    if (digits > 10) digits = 10;
    char s[11];
    s[digits] = 0;
    while (digits) {
        s[--digits] = (char)('0' + value % 10);
        value /= 10;
    }
    evo_text(x, y, s);
}

void evo_pattern(unsigned id, const uint16_t rows[16]) {
    if (id >= 24) return;  /* Attributes start at 0x3b00. */
    uint8_t bytes[32];
    for (unsigned i = 0; i < 16; ++i) {
        bytes[i] = (uint8_t)(rows[i] >> 8);
        bytes[i + 16] = (uint8_t)rows[i];
    }
    evo->vdp_write((uint16_t)(0x3800 + id * 32), bytes, sizeof bytes);
}

void evo_sprite(unsigned id, int x, int y, unsigned color) {
    if (sprite_bytes >= 128 || id >= 24 || x < 0 || x > 255 || y < 0 || y > 191)
        return;
    sprites[sprite_bytes++] = (uint8_t)(y - 1);
    sprites[sprite_bytes++] = (uint8_t)x;
    sprites[sprite_bytes++] = (uint8_t)(id * 4);
    sprites[sprite_bytes++] = (uint8_t)(color & 15);
}

void evo_tone(unsigned divider, unsigned frames) {
    if (!frames || !divider || divider > 1023) return;
    evo->psg_tone(0, (uint16_t)divider, 5);
    sound_frames = frames;
}

static unsigned run(unsigned pos, unsigned addr, const uint8_t *data, unsigned len) {
    uint8_t *s = evo->vdp_stream;
    s[pos++] = 2;
    s[pos++] = (uint8_t)addr;
    s[pos++] = (uint8_t)(0x40 | (addr >> 8));
    s[pos++] = (uint8_t)(len >> 8);
    s[pos++] = (uint8_t)len;
    for (unsigned i = 0; i < len; ++i) s[pos++] = data[i];
    return pos;
}

static void present(void) {
    /* At most one run per row. Fall back to one contiguous name table
       when the row headers plus sprite list would exceed 1024 bytes. */
    unsigned used = 0;
    for (unsigned y = 0; y < 24; ++y) {
        unsigned left = 0, end = 32;
        while (left < end && screen[y][left] == shown[y][left]) ++left;
        if (left == end) continue;
        while (screen[y][end - 1] == shown[y][end - 1]) --end;
        used = run(used, 0x1800 + 32 * y + left, &screen[y][left], end - left);
        for (unsigned x = left; x < end; ++x) shown[y][x] = screen[y][x];
    }
    if (sprite_bytes || previous_bytes) {
        if (sprite_bytes < 128) sprites[sprite_bytes] = 0xd0;
        unsigned len = sprite_bytes + (sprite_bytes < 128);
        if (used + 5 + len > VDP_STREAM_MAX)
            used = run(0, 0x1800, (const uint8_t *)screen, sizeof screen);
        used = run(used, 0x3b00, sprites, len);
    }
    previous_bytes = sprite_bytes;
    sprite_bytes = 0;
    evo->commit_frame((uint16_t)used, 0);
}

void evo_begin(const EvoAPI_t *api) {
    evo = api;
    evo->vdp_init_text();
    evo_clear();
    game_start();
}

bool evo_step(void) {
    evo->poll_input();
    if (sound_frames && --sound_frames == 0) evo->psg_silence(0);
    if (!game_frame()) return false;
    present();
    return true;
}
