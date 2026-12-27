#include "evo.h"

/* Refresh slowly by default. The controller and menu remain responsive. */
static bool live;
static uint32_t last_read;
static int32_t x, y, wheel;
static unsigned presses, releases, key_down, key_up, repeats;
static bool mouse_overflow, key_overflow;
static EvoKeyEvent_t recent[4];

static void hex_byte(int col, int row, uint8_t value)
{
    const char digits[] = "0123456789ABCDEF";
    char text[] = { digits[value >> 4], digits[value & 15], 0 };
    evo_text(col, row, text);
}

static void motion(int row, int32_t *total, int64_t delta)
{
    int64_t next = (int64_t)*total + delta;
    *total = next > INT32_MAX ? INT32_MAX : next < INT32_MIN ? INT32_MIN : (int32_t)next;
    unsigned magnitude = *total < 0 ? 0u - (unsigned)*total : (unsigned)*total;
    char text[] = "           ";
    unsigned pos = 11;
    do {
        text[--pos] = (char)('0' + magnitude % 10);
        magnitude /= 10;
    } while (magnitude);
    text[--pos] = *total < 0 ? '-' : '+';
    evo_text(8, row, text);
}

static void counts(int row, unsigned down, unsigned up, bool overflow)
{
    evo_text(2, row, "DOWN           UP");
    evo_number(8, row, down, 6);
    evo_number(21, row, up, 6);
    evo_text(2, row + 1, overflow ? "OVERFLOW YES" : "OVERFLOW NO ");
}

static void read_mouse(void)
{
    EvoMouse_t m;
    uint8_t pressed = 0, released = 0;
    int64_t dx = 0, dy = 0, scroll = 0;
    /* Bound work even if reports keep arriving during this update. */
    for (unsigned i = 0; i < 64; i++) {
        bool event = evo_read_mouse(evo, &m);
        mouse_overflow |= m.overflow;
        if (!event) break; /* Connection and held state are still valid. */
        dx += m.dx;
        dy += m.dy;
        scroll += m.wheel;
        pressed |= m.pressed;
        released |= m.released;
        for (unsigned bit = 1; bit <= 128; bit <<= 1) {
            if (m.pressed & bit) presses++;
            if (m.released & bit) releases++;
        }
        if (!m.more) break;
    }
    motion(4, &x, dx);
    motion(5, &y, dy);
    motion(6, &wheel, scroll);
    evo_text(14, 3, m.sources & EVO_HID_USB ? "ON " : "OFF");
    evo_text(24, 3, m.sources & EVO_HID_BLUETOOTH ? "ON " : "OFF");
    hex_byte(27, 4, m.buttons);
    hex_byte(27, 5, pressed);
    hex_byte(27, 6, released);
    counts(7, presses, releases, mouse_overflow);
}

static void show_text(void)
{
    static char line[23];
    static unsigned used;
    if (!evo->read_text) return;
    char c;
    for (unsigned i = 0; i < 32 && evo->read_text(&c); ++i) {
        if (c == '\n') used = 0;
        else if (c == '\b' && used) --used;
        else if (c >= ' ' && c <= '~') {
            if (used == sizeof line - 1) {
                --used;
                for (unsigned j = 0; j < used; ++j) line[j] = line[j + 1];
            }
            line[used++] = c;
        }
    }
    for (unsigned i = used; i < sizeof line - 1; ++i) line[i] = ' ';
    evo_text(2, 16, "TEXT");
    evo_text(8, 16, line);
}

static void show_keyboard_state(void)
{
    EvoKeyboard_t state;
    if (evo_read_keyboard(evo, &state)) {
        evo_text(2, 20, "NUM      CAPS      SCROLL ");
        evo_text(6, 20, state.locks & EVO_LOCK_NUM ? "ON " : "OFF");
        evo_text(16, 20, state.locks & EVO_LOCK_CAPS ? "ON " : "OFF");
        evo_text(28, 20, state.locks & EVO_LOCK_SCROLL ? "ON " : "OFF");
        repeats += state.repeat_count;
        evo_text(2, 21, "REPEAT       TOTAL");
        hex_byte(10, 21, state.repeat_usage);
        evo_number(21, 21, repeats, 6);
    } else {
        evo_text(2, 20, "LOCKS AND REPEAT UNAVAILABLE");
        if (!(evo->flags & EVO_API_FLAG_RAW_KEYBOARD) || !evo->keyboard_snapshot) return;
        evo->keyboard_snapshot(state.keys, &state.modifiers);
    }
    unsigned held = 0;
    for (unsigned usage = 0; usage < 256; ++usage)
        if (evo_key_held(&state, usage)) ++held;
    evo_text(2, 19, "HELD           MOD");
    evo_number(8, 19, held, 3);
    hex_byte(21, 19, state.modifiers);
}

static void read_keyboard(void)
{
    EvoKeyEvent_t key;
    for (unsigned i = 0; i < 64 && evo_read_key_event(evo, &key); i++) {
        key_overflow |= key.overflow;
        if (key.pressed) key_down++;
        else key_up++;
        for (unsigned j = 3; j; j--) recent[j] = recent[j - 1];
        recent[0] = key;
        if (!key.more) break;
    }
    for (int i = 0; i < 4 && recent[i].source; i++) {
        int row = 12 + i;
        evo_text(2, row, recent[i].source == EVO_HID_USB ? "USB" : "BT ");
        hex_byte(10, row, recent[i].usage);
        hex_byte(17, row, recent[i].modifiers);
        evo_text(23, row, recent[i].pressed ? "DOWN" : "UP  ");
    }
    show_text();
    counts(17, key_down, key_up, key_overflow);
    show_keyboard_state();
}

void game_start(void)
{
    evo_text(2, 1, "INPUT MONITOR");
    evo_text(2, 22, "FIRE SPEED       ARM EXIT");
    if (!evo_has_hid(evo)) {
        evo_text(2, 10, "HID API UNAVAILABLE");
        return;
    }
    evo_text(2, 3, "MOUSE   USB       BT");
    evo_text(2, 4, "X                  HELD");
    evo_text(2, 5, "Y                  DOWN");
    evo_text(2, 6, "WHEEL              UP");
    evo_text(2, 10, "KEYBOARD       LATEST FIRST");
    evo_text(2, 11, "FROM    USAGE  MOD   ACTION");
    last_read = evo->get_tick() - 500u;
}

bool game_frame(void)
{
    if (evo_quit()) return false;
    if (!evo_has_hid(evo)) return true;
    uint32_t now = evo->get_tick();
    if (evo_pressed(JOY_FIRE)) live = !live;
    else if (!live && now - last_read < 500u) return true;
    last_read = now;
    evo_text(21, 1, live ? "LIVE  " : "500 MS");
    read_mouse();
    read_keyboard();
    return true;
}
