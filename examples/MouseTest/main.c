#include "evo.h"

/* Four layers at most, even with the pointer and click flash on the bullseye. */
static const uint16_t sight[16] = {
    0x0180,0x0180,0x0180,0x0180,0x0180,0,0,0xf81f,
    0xf81f,0,0,0x0180,0x0180,0x0180,0x0180,0x0180
};
static const uint16_t ring[16] = {
    0x07e0,0x1ff8,0x3c3c,0x700e,0x6006,0xc003,0xc003,0xc003,
    0xc003,0xc003,0xc003,0x6006,0x700e,0x3c3c,0x1ff8,0x07e0
};
static const uint16_t dot[16] = {
    0,0,0,0,0,0x03c0,0x07e0,0x07e0,0x07e0,0x07e0,0x03c0,0,0,0,0,0
};
static const uint16_t spark[16] = {
    0x8001,0x4002,0x2004,0x1008,0,0,0,0,0,0,0,0,0x1008,0x2004,0x4002,0x8001
};

enum { GOAL = 10 };
static const uint8_t target[GOAL][2] = {
    {128,88}, {202,56}, {55,116}, {36,62}, {156,124},
    {218,98}, {102,50}, {80,98}, {169,74}, {128,115}
};

static unsigned hits, downs, ups, speed = 2;
static int x, y, flash_x, flash_y;
static unsigned flash, flash_color;
static uint32_t last_read, start, elapsed, best;
static uint8_t sources, buttons;
static bool slow, overflow, have_best;

static void reset_round(void)
{
    hits = downs = ups = elapsed = flash = 0;
    overflow = false;
    x = 2 * target[0][0];
    y = 2 * target[0][1];
}

/* Keep half pixels at low speed. A saturated 32-bit delta must still clamp
 * against the correct edge, even if the app hasn't read input in a while. */
static int limit(int64_t value, int low, int high)
{
    return value < low ? low : value > high ? high : (int)value;
}

static void shoot(uint32_t now)
{
    if (hits == GOAL) {
        reset_round();
        return;
    }
    ++downs;
    flash_x = x / 2;
    flash_y = y / 2;
    flash = 9;
    int dx = flash_x - target[hits][0], dy = flash_y - target[hits][1];
    if (dx*dx + dy*dy <= 64) {
        flash_color = 3;
        if (!hits) start = now;
        if (++hits == GOAL) {
            elapsed = now - start;
            if (!have_best || elapsed < best) best = elapsed;
            have_best = true;
        }
        evo_tone(hits == GOAL ? 118 : 195, 4);
    } else {
        flash_color = 8;
        evo_tone(710, 3);
    }
}

static void read_batch(uint32_t now)
{
    for (unsigned i = 0; i < 32; ++i) {
        EvoMouse_t m;
        bool event = evo_read_mouse(evo, &m);
        sources = m.sources;
        buttons = m.buttons;
        if (!event) break;
        x = limit(x + (int64_t)m.dx * speed, 32, 480);
        y = limit(y + (int64_t)m.dy * speed, 80, 272);
        speed = limit(speed + (int64_t)m.wheel, 1, 6);
        if (m.pressed & EVO_MOUSE_MIDDLE) reset_round();
        if (m.pressed & EVO_MOUSE_RIGHT) slow = !slow;
        if (m.pressed & EVO_MOUSE_LEFT) shoot(now);
        if ((m.released & EVO_MOUSE_LEFT) && ups < downs) ++ups;
        overflow |= m.overflow;
        if (!m.more) break;
    }
    last_read = now;
}

void game_start(void)
{
    evo_pattern(0, sight);
    evo_pattern(1, ring);
    evo_pattern(2, dot);
    evo_pattern(3, spark);
    reset_round();
    last_read = evo->get_tick() - 500u;
}

static void show_time(unsigned col, unsigned row, uint32_t ms)
{
    unsigned tenths = ms / 100;
    if (tenths > 9999) tenths = 9999;
    evo_number(col, row, tenths / 10, 3);
    evo_text(col + 3, row, ".");
    evo_number(col + 4, row, tenths % 10, 1);
}

bool game_frame(void)
{
    if (evo_quit()) return false;
    evo_clear();
    evo_text(1, 1, "MOUSE TEST");
    if (!evo_has_hid(evo)) {
        evo_text(5, 10, "HID API UNAVAILABLE");
        evo_text(4, 12, "UPDATE EVOSD FIRMWARE");
        evo_text(11, 21, "ARM EXIT");
        return true;
    }
    uint32_t now = evo->get_tick();
    bool fire = evo_pressed(JOY_FIRE);
    if (fire) slow = !slow;
    if (fire || !slow || now - last_read >= 500u) read_batch(now);
    if (hits && hits < GOAL) elapsed = now - start;

    if (sources & EVO_HID_USB) evo_text(14, 1, "USB");
    if (sources & EVO_HID_BLUETOOTH) evo_text(18, 1, "BT");
    evo_text(25, 1, slow ? "500 MS" : "LIVE");
    evo_text(1, 3, "HITS   /10    SEC");
    evo_number(6, 3, hits, 2);
    show_time(19, 3, elapsed);
    char held[] = { buttons & EVO_MOUSE_LEFT ? 'L' : '-',
                    buttons & EVO_MOUSE_MIDDLE ? 'M' : '-',
                    buttons & EVO_MOUSE_RIGHT ? 'R' : '-', 0 };
    evo_text(27, 3, held);
    if (!sources) {
        evo_text(6, 10, "CONNECT A USB OR");
        evo_text(6, 12, "BLUETOOTH MOUSE");
    } else if (hits == GOAL) {
        evo_text(8, 9, "ROUND COMPLETE");
        evo_text(8, 11, "BEST");
        show_time(17, 11, best);
        evo_text(5, 14, "LEFT CLICK TO PLAY AGAIN");
    } else {
        evo_sprite(0, x/2 - 8, y/2 - 8, buttons & EVO_MOUSE_LEFT ? 15 : 7);
        evo_sprite(1, target[hits][0] - 8, target[hits][1] - 8, 11);
        evo_sprite(2, target[hits][0] - 8, target[hits][1] - 8, 8);
        if (flash) evo_sprite(3, flash_x - 8, flash_y - 8, flash_color);
    }
    if (flash) --flash;
    evo_text(1, 18, "DOWN       UP       SPEED");
    evo_number(6, 18, downs, 4);
    evo_number(15, 18, ups, 4);
    evo_number(27, 18, speed, 1);
    evo_text(1, 20, overflow ? "OVERFLOW - MIDDLE TO RESET" :
                              "LEFT HIT   RIGHT OR FIRE SLOW");
    evo_text(1, 21, "WHEEL SPEED      MIDDLE RESET");
    evo_text(1, 22, "ARM EXIT");
    return true;
}
