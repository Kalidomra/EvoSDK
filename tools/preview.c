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

/* Tk posts events and steps the game on one thread. Keep the same queue
 * limits and idle mouse state as the native API, even for slow game loops. */
static EvoMouse_t mouse[32];
static EvoKeyEvent_t key[64];
static EvoKeyboard_t keyboard;
static uint32_t repeat_due;
static char text[31];
static unsigned mouse_count, key_count, text_count;
static uint8_t delivered, mouse_buttons;
static bool sealed, mouse_online, repeat_text;

static int32_t accumulate(int32_t total, int32_t delta, uint8_t *overflow) {
    int64_t sum = (int64_t)total + delta;
    if (sum >= INT32_MIN && sum <= INT32_MAX) return (int32_t)sum;
    *overflow = 1;
    return sum < 0 ? INT32_MIN : INT32_MAX;
}

static void queue_mouse(int dx, int dy, int wheel, int buttons, bool online) {
    if (!mouse_count || sealed || online != mouse_online) {
        if (mouse_count == 32) mouse[31].overflow = 1;
        else mouse[mouse_count++] = (EvoMouse_t){0};
    }
    EvoMouse_t *m = &mouse[mouse_count - 1];
    m->connected = mouse_online = online;
    sealed = mouse_buttons != buttons;
    m->buttons = mouse_buttons = (uint8_t)buttons;
    m->dx = accumulate(m->dx, dx, &m->overflow);
    m->dy = accumulate(m->dy, dy, &m->overflow);
    m->wheel = accumulate(m->wheel, wheel, &m->overflow);
}

EXPORT void post_mouse(int dx, int dy, int wheel, int buttons) {
    if (mouse_online) queue_mouse(dx, dy, wheel, buttons, true);
}

EXPORT void set_mouse_connected(int connected) {
    if (!!connected != mouse_online) queue_mouse(0, 0, 0, 0, connected != 0);
}

static bool read_mouse(EvoMouse_t *out) {
    bool event = mouse_count != 0;
    *out = event ? mouse[0] : (EvoMouse_t){.buttons = delivered, .connected = mouse_online};
    if (event) memmove(mouse, mouse + 1, --mouse_count * sizeof *mouse);
    out->pressed = out->buttons & ~delivered;
    out->released = delivered & ~out->buttons;
    delivered = out->buttons;
    out->more = mouse_count != 0;
    out->sources = out->connected ? EVO_HID_USB : 0;
    return event;
}

/* US text layout. Navigation bytes follow the SDK read_text() contract. */
static char key_text(uint8_t usage) {
    bool shift = (keyboard.modifiers & 0x22) != 0;
    if (keyboard.modifiers & 0xdd) return 0;
    if (usage >= 4 && usage <= 0x1d)
        return (shift != !!(keyboard.locks & EVO_LOCK_CAPS) ? 'A' : 'a') + usage - 4;
    if (usage >= 0x1e && usage <= 0x27)
        return (shift ? "!@#$%^&*()" : "1234567890")[usage - 0x1e];
    if (usage >= 0x28 && usage <= 0x38)
        return (shift ? "\n\x1b\b\t _+{}|~:\"~<>?" : "\n\x1b\b\t -=[]\\#;'`,./")[usage - 0x28];
    if (usage >= 0x49 && usage <= 0x52)
        return "\x03\x13\x01\x7f\x14\x02\x12\x11\x0f\x0e"[usage - 0x49];
    if (usage >= 0x54 && usage <= 0x58) return "/*-+\n"[usage - 0x54];
    if (usage >= 0x59 && usage <= 0x63)
        return (keyboard.locks & EVO_LOCK_NUM ? "1234567890." :
                "\x14\x0f\x02\x11\0\x12\x13\x0e\x01\x03\x7f")[usage - 0x59];
    return usage == 0x67 ? '=' : 0;
}

static void queue_text(char c) {
    if (!c) return;
    if (text_count == sizeof text) memmove(text, text + 1, --text_count);
    text[text_count++] = c;
}

static bool read_text(char *out) {
    if (!text_count) return false;
    *out = text[0];
    memmove(text, text + 1, --text_count);
    return true;
}

/* Drive repeat from the preview clock, independent of Tk auto-repeat.
 * A repeated character never produces another physical key edge. */
static void poll_input(void) {
    if (!keyboard.repeat_usage || (int32_t)(ticks() - repeat_due) < 0) return;
    repeat_due += EVO_KEY_REPEAT_RATE_MS;
    if (keyboard.repeat_count < UINT8_MAX) ++keyboard.repeat_count;
    if (repeat_text && text_count < sizeof text) queue_text(key_text(keyboard.repeat_usage));
}

EXPORT void post_key(int usage, int mods, int down) {
    if (usage < 0 || usage > 255 || evo_key_held(&keyboard, usage) == !!down) return;
    uint8_t bit = 1u << (usage & 7);
    keyboard.modifiers = mods;
    if (down) {
        keyboard.keys[usage >> 3] |= bit;
        if (usage == 0x53) keyboard.locks ^= EVO_LOCK_NUM;
        if (usage == 0x39) keyboard.locks ^= EVO_LOCK_CAPS;
        if (usage == 0x47) keyboard.locks ^= EVO_LOCK_SCROLL;
        char c = key_text(usage);
        if (evo_key_repeatable(usage)) {
            keyboard.repeat_usage = usage;
            keyboard.repeat_count = 0;
            repeat_due = ticks() + EVO_KEY_REPEAT_DELAY_MS;
            repeat_text = c != 0;
        } else if (c) repeat_text = false;
        queue_text(c);
    } else {
        keyboard.keys[usage >> 3] &= (uint8_t)~bit;
    }
    if ((mods & 0xdd) || (!down && keyboard.repeat_usage == usage))
        keyboard.repeat_usage = keyboard.repeat_count = 0;
    if (key_count == 64) {
        memmove(key, key + 1, --key_count * sizeof *key);
        key[0].overflow = 1;
    }
    key[key_count++] = (EvoKeyEvent_t){.usage = usage, .modifiers = mods,
                                        .pressed = down, .source = EVO_HID_USB};
}

static void keyboard_snapshot(uint8_t *keys, uint8_t *mods) {
    memcpy(keys, keyboard.keys, sizeof keyboard.keys);
    *mods = keyboard.modifiers;
}

static bool read_keyboard(EvoKeyboard_t *out) {
    *out = keyboard;
    keyboard.repeat_count = 0;
    return true;
}

static void clear_input(void) {
    mouse_count = key_count = text_count = 0;
    keyboard.repeat_usage = keyboard.repeat_count = 0;
    delivered = mouse_buttons;
}

static bool read_key_event(EvoKeyEvent_t *out) {
    if (!key_count) return false;
    *out = key[0];
    memmove(key, key + 1, --key_count * sizeof *key);
    out->more = key_count != 0;
    return true;
}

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
    .launch_settings = EVO_NATIVE_HID | EVO_NATIVE_KEYBOARD,
    .read_mouse = read_mouse, .read_key_event = read_key_event, .read_keyboard = read_keyboard,
    .keyboard_snapshot = keyboard_snapshot, .read_text = read_text, .clear_input = clear_input,
    .input = input, .prev_input = prev, .poll_input = poll_input,
    .vdp_stream = stream, .vdp_stream_size = sizeof stream,
    .vdp_init_text = nothing, .vdp_write = write_vram, .commit_frame = commit,
    .psg_tone = tone, .psg_silence = silence, .get_tick = ticks,
    .lcd_is_enabled = lcd_enabled, .lcd_fill_screen = lcd_fill,
    .lcd_fill_rect = lcd_rect, .lcd_draw_string = lcd_text,
    .file_open = open_score, .file_read = read_score,
    .file_write = write_score, .file_close = close_score
};

/* Simulate firmware that only offers the older raw snapshot. */
EXPORT void set_keyboard_api(int enabled) {
    api.launch_settings = EVO_NATIVE_HID | (enabled ? EVO_NATIVE_KEYBOARD : 0);
    api.read_keyboard = enabled ? read_keyboard : NULL;
}

EXPORT void start_game(int enabled, int stripes) {
    assert(evo_api_is_compatible(&api));
    lcd_on = enabled != 0;
    api.flags = EVO_API_FLAG_LAUNCH_SETTINGS | EVO_API_FLAG_RAW_KEYBOARD |
                (stripes ? EVO_API_FLAG_LCD_STRIPE : 0);
    keyboard = (EvoKeyboard_t){.locks = EVO_LOCK_NUM};
    mouse_buttons = 0;
    mouse_online = true;
    sealed = false;
    clear_input();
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
