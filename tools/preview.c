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
typedef struct {
    EvoGamepad_t state;
    uint8_t stick, right, joy, key, joy_taps, key_taps, shifted_buttons, shifted_dir;
} PreviewPad;
enum { PAD_SLOTS = 2 * EVO_GAMEPAD_COUNT };
static PreviewPad pads[PAD_SLOTS];
/* One simulated USB identity per protocol, saved until the preview closes. */
static EvoGamepadMap_t maps[PAD_SLOTS][EVO_PAD_BT_SWITCH + 1];
static bool fail_save;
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

/* The default USB mapping enters a direction at 40% of stick travel and
 * leaves it at 30%. The hat has priority over the stick while in use. */
static uint8_t stick_direction(int value, uint8_t old, uint8_t negative, uint8_t positive, int dz) {
    int gap = dz / 2 < 3277 ? dz / 2 : 3277;
    if (value < -dz + ((old & negative) ? gap : 0)) return negative;
    if (value >  dz - ((old & positive) ? gap : 0)) return positive;
    return 0;
}

static EvoGamepadMap_t factory(unsigned protocol) {
    EvoGamepadMap_t m = {.vendor=0xfffe, .product=0x1000 + protocol, .protocol=protocol,
                         .deadzone=40, .bind={47,48,49,50,1,2,3,4,5,6,7,8}};
    if (protocol == EVO_PAD_PS4 || protocol == EVO_PAD_PS5 ||
        protocol == EVO_PAD_BT_PS || protocol == EVO_PAD_LOGITECH_D)
        memcpy(m.bind+4, (uint8_t[]){2,3,1,4,5,6,9,10}, 8);
    if (protocol == EVO_PAD_8BITDO)
        memcpy(m.bind+4, (uint8_t[]){2,1,5,4,7,8,11,12}, 8);
    if (protocol == EVO_PAD_BT_XBOX)
        memcpy(m.bind+4, (uint8_t[]){1,2,4,5,7,8,11,12}, 8);
    if (protocol == EVO_PAD_BT_SWITCH)
        memcpy(m.bind+4, (uint8_t[]){1,2,3,4,5,6,9,10}, 8);
    return m;
}

static bool bound(const PreviewPad *p, unsigned src) {
    const EvoGamepad_t *s = &p->state;
    if (!src) return false;
    if (src <= 32) return s->buttons & (1u << (src - 1));
    if (src <= 36) return s->dpad & (1u << (src - 33));
    if (src <= 40) return p->stick & (1u << (src - 37));
    if (src <= 44) return p->right & (1u << (src - 41));
    if (src == 45) return s->left_trigger >= 128;
    if (src == 46) return s->right_trigger >= 128;
    return (s->dpad ? s->dpad : p->stick) & (1u << (src - 47));
}

static void map_gamepad(PreviewPad *p, const EvoGamepadMap_t *map) {
    const EvoGamepad_t *s = &p->state;
    int dz = 32768 * map->deadzone / 100;
    p->stick = stick_direction(s->left_x, p->stick, JOY_WEST, JOY_EAST, dz) |
               stick_direction(s->left_y, p->stick, JOY_NORTH, JOY_SOUTH, dz);
    p->right = stick_direction(s->right_x, p->right, JOY_WEST, JOY_EAST, dz) |
               stick_direction(s->right_y, p->right, JOY_NORTH, JOY_SOUTH, dz);
    unsigned actions = 0;
    for (unsigned i = 0; i < EVO_PAD_BIND_COUNT; ++i)
        if (bound(p, map->bind[i])) actions |= 1u << i;
    uint8_t directions = actions & 15u;
    uint8_t buttons = actions >> 4, joy = 0, key = 0;
    if (buttons & EVO_PAD_SELECT) {
        /* Buttons 1..6 and Up/Right/Down/Left select keypad 1..9,0. */
        static const uint8_t digits[] = {2, 8, 3, 13, 12, 1, 10, 14, 4, 5};
        unsigned choices = (buttons & 63u) | ((unsigned)directions << 6);
        if (choices) key = digits[__builtin_ctz(choices)];
        p->shifted_buttons = buttons & 63u;
        p->shifted_dir = directions;
    } else {
        /* Releasing Select first must not turn a digit into a Fire press. */
        p->shifted_buttons &= buttons;
        p->shifted_dir &= directions;
        buttons &= ~p->shifted_buttons;
        joy = directions & ~p->shifted_dir;
        static const uint8_t codes[] = {2, 8, 6, 9}; /* 1, 2, *, # */
        unsigned choices = (buttons >> 2) & 15u;
        if (choices) key = codes[__builtin_ctz(choices)];
        if (buttons & EVO_PAD_A) joy |= JOY_FIRE;
        if (buttons & EVO_PAD_B) key |= KEY_ARM;
    }
    p->joy_taps |= joy & ~p->joy;
    p->key_taps |= key & ~p->key & KEY_ARM;
    if ((key & 15u) && (key & 15u) != (p->key & 15u))
        p->key_taps = (p->key_taps & KEY_ARM) | (key & 15u);
    p->joy = joy;
    p->key = key;
}

EXPORT void fail_gamepad_save(int fail) { fail_save = fail != 0; }

static unsigned slot(unsigned player) {
    unsigned i = player & ~EVO_PAD_FORCE_BT;
    if (i >= EVO_GAMEPAD_COUNT) return PAD_SLOTS;
    const EvoGamepad_t *bt = &pads[i + EVO_GAMEPAD_COUNT].state;
    bool radio = bt->connected || bt->pressed || bt->released || bt->dpad_pressed || bt->dpad_released;
    return (player & EVO_PAD_FORCE_BT) || (!pads[i].state.connected && radio) ? i + EVO_GAMEPAD_COUNT : i;
}

static bool gamepad_map(uint8_t player, uint8_t op, EvoGamepadMap_t *map) {
    player = slot(player);
    if (player >= PAD_SLOTS || !map || !pads[player].state.connected) return false;
    PreviewPad *p = pads + player;
    EvoGamepadMap_t *current = &maps[player][p->state.protocol];
    if (op == EVO_PAD_MAP_GET) *map = *current;
    else if (op == EVO_PAD_MAP_DEFAULTS) *map = factory(p->state.protocol);
    else if (op == EVO_PAD_MAP_SAVE) {
        if (fail_save || map->protocol != current->protocol || map->vendor != current->vendor ||
            map->product != current->product || map->deadzone < 10 || map->deadzone > 90) return false;
        for (unsigned i = 0; i < EVO_PAD_BIND_COUNT; ++i)
            if (map->bind[i] > EVO_PAD_SOURCE_MAX) return false;
        *current = *map;
        *p = (PreviewPad){.state=p->state};
        map_gamepad(p, current);
        p->joy_taps = p->key_taps = 0;
    } else return false;
    return true;
}

/* A report replaces the levels. Accumulate transitions until that player's
 * next read, independently of the ordinary controller input poll. */
EXPORT void post_gamepad(unsigned player, int online, uint32_t buttons, int hat,
                         int lx, int ly, int rx, int ry, int lt, int rt, int axes,
                         int protocol) {
    if (player >= EVO_GAMEPAD_COUNT || (unsigned)protocol > EVO_PAD_BT_SWITCH) return;
    if ((unsigned)protocol >= EVO_PAD_BT_GENERIC) player += EVO_GAMEPAD_COUNT;
    PreviewPad *pad = pads + player;
    EvoGamepad_t *p = &pad->state;
    if (online && (!p->connected || protocol != p->protocol)) *pad = (PreviewPad){0};
    EvoGamepad_t next = {0};
    if (online) {
        next.connected = 1;
        next.protocol = protocol;
        next.source = player >= EVO_GAMEPAD_COUNT ? EVO_HID_BLUETOOTH : EVO_HID_USB;
        next.buttons = buttons;
        next.dpad = hat;
        next.left_x = lx;
        next.left_y = ly;
        next.right_x = rx;
        next.right_y = ry;
        next.left_trigger = lt;
        next.right_trigger = rt;
        next.axes = axes;
    }
    next.pressed = p->pressed | (next.buttons & ~p->buttons);
    next.released = p->released | (p->buttons & ~next.buttons);
    next.dpad_pressed = p->dpad_pressed | (next.dpad & ~p->dpad);
    next.dpad_released = p->dpad_released | (p->dpad & ~next.dpad);
    if (!online) *pad = (PreviewPad){0};
    *p = next;
    if (online) {
        EvoGamepadMap_t *map = &maps[player][protocol];
        if (!map->deadzone) *map = factory(protocol);
        map_gamepad(pad, map);
    }
}

static void clear_pad_edges(EvoGamepad_t *p) {
    p->pressed = p->released = p->dpad_pressed = p->dpad_released = 0;
}

static bool read_gamepad(uint8_t player, EvoGamepad_t *out) {
    player = slot(player);
    if (player >= PAD_SLOTS || !out) return false;
    *out = pads[player].state;
    clear_pad_edges(&pads[player].state);
    return true;
}

static void clear_input(void) {
    mouse_count = key_count = text_count = 0;
    for (unsigned i = 0; i < PAD_SLOTS; ++i) {
        clear_pad_edges(&pads[i].state);
        pads[i].joy_taps = pads[i].key_taps = 0;
    }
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

/* Deterministic SD fixture. No access to the host filesystem. */
static const uint8_t demo_rom[] = {42, 0, 1, 2};
static uint32_t demo_offset;
static int demo_folder;
static unsigned demo_index;
static const char *const folders[] = {
    "/", "/Evo Emulators", "/Evo Emulators/RomLaunch", "/Evo Emulators/RomLaunch/Games"
};

static bool dir_open(const char *path) {
    if (!path || demo_folder) return false;
    for (unsigned i = 0; i < sizeof folders / sizeof *folders; ++i) {
        if (!strcmp(path, folders[i])) {
            demo_folder = (int)i + 1;
            demo_index = 0;
            return true;
        }
    }
    return false;
}
static int32_t dir_read(EvoDirEntry_t *entry) {
    static const char *const names[] = {"Evo Emulators", "RomLaunch", "Games", "Test.rom"};
    if (!demo_folder || !entry) return EVO_DIR_ERROR;
    if (demo_index >= (demo_folder == 3 ? 2u : 1u)) return EVO_DIR_END;
    strcpy(entry->name, demo_index ? "Root.bin" : names[demo_folder - 1]);
    entry->is_dir = demo_folder != 4 && demo_index == 0;
    entry->size = entry->is_dir ? 0 : sizeof demo_rom;
    ++demo_index;
    return EVO_DIR_ENTRY;
}
static bool dir_close(void) {
    bool open = demo_folder != 0;
    demo_folder = 0;
    return open;
}
static void *open_demo(const char *name, uint8_t mode) {
    static const char prefix[] = "/Evo Emulators/RomLaunch/";
    if (!strncmp(name, prefix, sizeof prefix - 1)) name += sizeof prefix - 1;
    if (mode != 1 || (strcmp(name, "Games/Test.rom") && strcmp(name, "Root.bin"))) return NULL;
    demo_offset = 0;
    return &demo_offset;
}
static uint32_t read_demo(void *file, void *dst, uint32_t n) {
    if (file != &demo_offset) return 0;
    if (n > sizeof demo_rom - demo_offset) n = sizeof demo_rom - demo_offset;
    memcpy(dst, demo_rom + demo_offset, n);
    demo_offset += n;
    return n;
}
static uint32_t size_demo(void *file) { return file == &demo_offset ? sizeof demo_rom : 0; }
static bool close_demo(void *file) { return file == &demo_offset; }

static EvoAPI_t api = {
    .magic = EVO_API_MAGIC, .version = EVO_API_VERSION, .struct_size = EVO_API_V2_BASE_SIZE,
    .launch_settings = EVO_NATIVE_HID | EVO_NATIVE_KEYBOARD | EVO_NATIVE_GAMEPAD | EVO_NATIVE_GAMEPAD_MAP,
    .read_gamepad = read_gamepad, .gamepad_map = gamepad_map,
    .read_mouse = read_mouse, .read_key_event = read_key_event, .read_keyboard = read_keyboard,
    .keyboard_snapshot = keyboard_snapshot, .read_text = read_text, .clear_input = clear_input,
    .input = input, .prev_input = prev, .poll_input = poll_input,
    .vdp_stream = stream, .vdp_stream_size = sizeof stream,
    .vdp_init_text = nothing, .vdp_write = write_vram, .commit_frame = commit,
    .psg_tone = tone, .psg_silence = silence, .get_tick = ticks,
    .lcd_is_enabled = lcd_enabled, .lcd_fill_screen = lcd_fill,
    .lcd_fill_rect = lcd_rect, .lcd_draw_string = lcd_text,
    .file_open = open_score, .file_read = read_score,
    .file_write = write_score, .file_close = close_score,
    .dir_open = dir_open, .dir_read = dir_read, .dir_close = dir_close
};

/* Simulate firmware that only offers the older raw snapshot. */
EXPORT void set_keyboard_api(int enabled) {
    if (enabled) api.launch_settings |= EVO_NATIVE_KEYBOARD;
    else api.launch_settings &= ~EVO_NATIVE_KEYBOARD;
    api.read_keyboard = enabled ? read_keyboard : NULL;
}

EXPORT void set_gamepad_api(int enabled) {
    if (enabled) api.launch_settings |= EVO_NATIVE_GAMEPAD;
    else api.launch_settings &= ~EVO_NATIVE_GAMEPAD;
    api.read_gamepad = enabled ? read_gamepad : NULL;
}

EXPORT void start_game(int enabled, int stripes, int rom_launch) {
    assert(evo_api_is_compatible(&api));
    lcd_on = enabled != 0;
    api.flags = EVO_API_FLAG_LAUNCH_SETTINGS | EVO_API_FLAG_RAW_KEYBOARD |
                (stripes ? EVO_API_FLAG_LCD_STRIPE : 0);
    demo_folder = 0;
    if (rom_launch == 1 || rom_launch == 2) {
        api.flags |= EVO_API_FLAG_LAUNCH_MEDIA;
        api.launch_settings = (365u << 16) | EVO_PACK_MEDIA;
        api.launch_media = "Games/Test.rom";
        if (rom_launch == 2) {
            api.flags |= EVO_API_FLAG_LAUNCH_ROM;
            api.launch_rom = demo_rom;
            api.launch_rom_size = sizeof demo_rom;
        }
    } else if (rom_launch == 3) {
        api.launch_settings |= EVO_NATIVE_SD_PATHS;
    }
    if (rom_launch) {
        api.file_open = open_demo;
        api.file_read = read_demo;
        api.file_close = close_demo;
        api.file_size = size_demo;
    }
    keyboard = (EvoKeyboard_t){.locks = EVO_LOCK_NUM};
    memset(pads, 0, sizeof pads);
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
    memset(input, 0, sizeof input);
    input[0] = (uint8_t)keys;
    input[2] = arm ? KEY_ARM : 0;
    for (unsigned j = 0; j < PAD_SLOTS; ++j) {
        unsigned i = j % EVO_GAMEPAD_COUNT;
        PreviewPad *p = pads + j;
        input[i] |= p->joy | (p->joy_taps & ((p->joy & 15u) ? JOY_FIRE : 0xffu));
        input[i + 2] |= (p->key | p->key_taps) & KEY_ARM;
        if (!(input[i + 2] & 15u))
            input[i + 2] |= ((p->key & 15u) ? p->key : p->key_taps) & 15u;
        p->joy_taps = p->key_taps = 0;
    }
    return evo_step();
}
EXPORT const uint8_t *video(void) { return vram; }
EXPORT unsigned controller_byte(unsigned index) { return index < 4 ? input[index] : 0; }
EXPORT unsigned divider(void) { return note; }
EXPORT unsigned saved_score(void) { return score; }
