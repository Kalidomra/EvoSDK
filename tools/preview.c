/* Host adapter for the examples. Intentionally only models their API subset. */
#include <assert.h>
#include <string.h>
#include "evo.h"

#ifdef _WIN32
#define EXPORT __declspec(dllexport)
#else
#define EXPORT
#endif

#include "preview_lcd.h"

void evo_begin(const EvoAPI_t *api);
bool evo_step(void);

static uint8_t vram[16384], stream[1024], input[4], prev[4];
static unsigned note, frame, score, score_size;
static bool writing;

static void nothing(void) {}
static void write_vram(uint16_t addr, const uint8_t *data, uint16_t len) {
    assert(addr + len <= sizeof vram);
    memcpy(vram + addr, data, len);
}

static void commit(uint16_t size, uint16_t audio) {
    assert(size <= sizeof stream && audio == 0);
    for (unsigned pos = 0; pos < size;) {
        const uint8_t *p = stream + pos;
        assert(pos + 5 <= size && p[0] == 2 && (p[2] & 0xc0) == 0x40);
        unsigned count = p[3] * 256 + p[4];
        assert(count && pos + 5 + count <= size);
        write_vram(p[1] + (p[2] & 63) * 256, p + 5, count);
        pos += count + 5;
    }
    ++frame;
}

static void tone(uint8_t ch, uint16_t divider, uint8_t volume) {
    assert(ch < 3 && volume <= 15);
    note = divider;
}
static void silence(uint8_t ch) { (void)ch; note = 0; }
static uint32_t ticks(void) { return frame * 1000u / 60; }

/* In-memory demo save slot. No writes to the player's filesystem. */
static void *open_score(const char *path, uint8_t mode) {
    if (strcmp(path, "best.dat") != 0) return NULL;
    writing = mode == 10;
    if (writing) score_size = 0;
    return writing || (mode == 1 && score_size) ? &score : NULL;
}
static bool close_score(void *file) { return file == &score; }
static uint32_t write_score(void *file, const void *src, uint32_t size) {
    if (!writing || file != &score || size != sizeof score) return 0;
    memcpy(&score, src, size);
    return score_size = size;
}
static uint32_t read_score(void *file, void *dst, uint32_t size) {
    if (writing || file != &score || size != score_size) return 0;
    memcpy(dst, &score, size);
    return size;
}

static EvoAPI_t api = {
    .magic = EVO_API_MAGIC, .version = EVO_API_VERSION, .struct_size = EVO_API_V2_BASE_SIZE,
    .input = input, .prev_input = prev, .poll_input = nothing,
    .vdp_stream = stream, .vdp_stream_size = sizeof stream,
    .vdp_init_text = nothing, .vdp_write = write_vram, .commit_frame = commit,
    .psg_tone = tone, .psg_silence = silence, .get_tick = ticks,
    .lcd_is_enabled = lcd_enabled, .lcd_fill_screen = lcd_fill,
    .lcd_fill_rect = lcd_rect, .lcd_draw_string = lcd_text,
    .file_open = open_score, .file_read = read_score,
    .file_write = write_score, .file_close = close_score
};

EXPORT void start_game(int enabled, int stripes) {
    assert(evo_api_is_compatible(&api));
    lcd_on = enabled != 0;
    api.flags = stripes ? EVO_API_FLAG_LCD_STRIPE : 0;
    api.lcd_write_stripe = stripes ? lcd_stripe : NULL;
    vram[0x3b00] = 0xd0;
    evo_begin(&api);
}
EXPORT int step_game(unsigned keys, unsigned arm) {
    memcpy(prev, input, sizeof input);
    input[0] = (uint8_t)keys;
    input[2] = arm ? KEY_ARM : 0;
    return evo_step();
}
EXPORT const uint8_t *video(void) { return vram; }
EXPORT unsigned divider(void) { return note; }
EXPORT unsigned saved_score(void) { return score; }
