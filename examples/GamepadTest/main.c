#include "evo.h"

/* Two independent snapshots, each with its own last press and release.
 * Keep a quick tap visible even when it began and ended between frames. */
typedef struct {
    EvoGamepad_t pad;
    uint32_t down, up, exit_start, hold_start, tested;
    uint8_t pad_down, pad_up, tested_hat, peak[2], swept[2], chord;
    bool online, exiting, dual, hidden_right;
} History;
static History history[EVO_GAMEPAD_COUNT];
static bool show_radio[EVO_GAMEPAD_COUNT];
static bool checklist;
static uint32_t notice_until;
static const char *notice;

static const char *family(unsigned protocol)
{
    static const char names[][12] = {
        "GENERIC HID", "XBOX 360", "XBOX ONE", "XBOX SERIES", "XBOX ORIG",
        "360 RADIO", "SWITCH PRO", "PS4", "PS5", "8BITDO", "LOGITECH D",
        "GENERIC BT", "XBOX", "PLAYSTATION", "SWITCH"
    };
    return names[protocol <= EVO_PAD_BT_SWITCH ? protocol : 0];
}

static uint8_t direction(int x, int y)
{
    return (x < -18000 ? EVO_PAD_LEFT : x > 18000 ? EVO_PAD_RIGHT : 0) |
           (y < -18000 ? EVO_PAD_UP : y > 18000 ? EVO_PAD_DOWN : 0);
}

static uint8_t navigation(const EvoGamepad_t *p)
{
    if (p->dpad) return p->dpad;
    uint8_t left = direction(p->left_x, p->left_y);
    return left ? left : direction(p->right_x, p->right_y);
}

static void sample(unsigned player)
{
    History *h = history + player;
    EvoGamepad_t p = {0}, radio = {0};
    evo_read_gamepad(evo, player, &p);
    /* When auto already chose BT, a second read would consume its edges. */
    if (p.connected && p.source == EVO_HID_USB)
        evo_read_gamepad(evo, player | EVO_PAD_FORCE_BT, &radio);
    bool dual = radio.connected;
    bool hidden_right = false;
    if (!dual) show_radio[player] = false;
    else {
        EvoGamepad_t *hidden = show_radio[player] ? &p : &radio;
        hidden_right = hidden->buttons && navigation(hidden) == EVO_PAD_RIGHT;
        if (show_radio[player]) p = radio;
    }
    if (p.connected && (!h->online || p.protocol != h->pad.protocol))
        *h = (History){.chord = h->chord == 255 ? 255 : 0};
    h->dual = dual;
    h->hidden_right = hidden_right;
    h->pad = p;
    h->online = p.connected;
    if (p.pressed) h->down = p.pressed;
    if (p.released) h->up = p.released;
    if (p.dpad_pressed) h->pad_down = p.dpad_pressed;
    if (p.dpad_released) h->pad_up = p.dpad_released;
    h->tested |= p.pressed | p.buttons;
    h->tested_hat |= p.dpad_pressed | p.dpad;
    h->swept[0] |= direction(p.left_x, p.left_y);
    h->swept[1] |= direction(p.right_x, p.right_y);
    if (p.left_trigger > h->peak[0]) h->peak[0] = p.left_trigger;
    if (p.right_trigger > h->peak[1]) h->peak[1] = p.right_trigger;
}

static const uint16_t controller[16] = {
    0,0,0x1c38,0x3ffc,0x7ffe,0x63e6,0xe3ff,0x80cf,
    0xe3ff,0xe3ff,0xfff7,0xf00f,0xe007,0xc003,0x4002,0
};
static const uint16_t cursor[16] = {
    0,0,0,0,0,0x03c0,0x07e0,0x07e0,0x07e0,0x07e0,0x03c0,0,0,0,0,0
};

static void axis(int x, int y, int value, bool available)
{
    if (!available) {
        evo_text(x, y, "  --  ");
        return;
    }
    evo_text(x, y, value < 0 ? "-" : "+");
    evo_number(x + 1, y, value < 0 ? -value : value, 5);
}

static void stick(int x, int row, int sx, int sy, unsigned axes, unsigned color)
{
    /* The two panels use four cursor sprites at most on any one scanline. */
    int box = x + (row == 9 ? 1 : 8);
    evo_text(box, 4, row == 9 ? "+-L-+" : "+-R-+");
    evo_text(box, 5, "|   |");
    evo_text(box, 6, axes ? "| + |" : "| - |");
    evo_text(box, 7, "|   |");
    evo_text(box, 8, "+---+");
    if (axes) evo_sprite(1, box * 8 + 12 + sx * 9 / 32767, 44 + sy * 9 / 32767, color);
    evo_text(x, row, row == 9 ? "L" : "R");
    axis(x + 1, row, sx, axes & 1u);
    axis(x + 8, row, sy, axes & 2u);
}

static void trigger(int x, uint8_t value, bool available)
{
    if (!available) {
        evo_text(x + 3, 11, "---");
        return;
    }
    evo_number(x + 3, 11, value, 3);
    char gauge[] = "......";
    for (unsigned i = 0; i < (value * 6u + 254u) / 255u; i++) gauge[i] = '=';
    evo_text(x, 12, gauge);
}

static void hat(int x, int y, uint8_t bits)
{
    char directions[] = "URDL";
    for (int i = 0; i < 4; ++i)
        if (!(bits & (1u << i))) directions[i] = '-';
    evo_text(x, y, directions);
}

static void edges(int x, int row, uint32_t mask, uint8_t directions)
{
    char hex[9] = {0};
    for (int i = 7; i >= 0; --i, mask >>= 4) hex[i] = "0123456789ABCDEF"[mask & 15];
    evo_text(x, row, row == 19 ? "+" : "-");
    evo_text(x + 1, row, hex);
    hat(x + 10, row, directions);
}

static void named_buttons(int x, const EvoGamepad_t *p)
{
    const uint32_t b = p->buttons;
    bool sw = p->protocol == EVO_PAD_SWITCH_PRO;
    bool og = p->protocol == EVO_PAD_XBOX_ORIGINAL;
    evo_text(x + 6, 13, b & EVO_PAD_SELECT ? "<" : ".");
    evo_text(x + 7, 13, b & EVO_PAD_START ? ">" : ".");
    char face[] = "ABXY";
    if (sw) {
        face[0] = 'B'; face[1] = 'A'; face[2] = 'Y'; face[3] = 'X';
    }
    for (unsigned i = 0; i < 4; ++i)
        if (!(b & (EVO_PAD_A << i))) face[i] = '.';
    evo_text(x, 18, face);
    evo_text(x + 5, 18, b & EVO_PAD_LB ? (og ? "WH" : sw ? "L " : "LB") : "..");
    evo_text(x + 7, 18, b & EVO_PAD_RB ? (og ? "BK" : sw ? " R" : "RB") : "..");
    evo_text(x + 10, 18, b & EVO_PAD_LS ? "LS" : "..");
    evo_text(x + 12, 18, b & EVO_PAD_RS ? "RS" : "..");
    if (p->protocol == EVO_PAD_SWITCH_PRO) {
        evo_text(x, 21, b & EVO_PAD_GUIDE ? "HOME#" : "HOME.");
        evo_text(x + 6, 21, b & EVO_PAD_SHARE ? "CAPTURE#" : "CAPTURE.");
    } else if (p->protocol != EVO_PAD_XBOX_ORIGINAL) {
        evo_text(x, 21, b & EVO_PAD_GUIDE ? "GUIDE#" : "GUIDE.");
        if (p->protocol == EVO_PAD_XBOX_SERIES)
            evo_text(x + 8, 21, b & EVO_PAD_SHARE ? "SHARE#" : "SHARE.");
    }
}

static void grid(int x, uint32_t buttons)
{
    for (int row = 0; row < 4; ++row) {
        char lights[] = ".... ....";
        for (int i = 0; i < 8; ++i)
            if (buttons & (1u << (row * 8 + i))) lights[i + i / 4] = '#';
        evo_number(x, 14 + row, 1 + row * 8, 2);
        evo_text(x + 3, 14 + row, ">");
        evo_text(x + 5, 14 + row, lights);
    }
}

static void progress(int x, const History *h, unsigned player)
{
    const uint8_t axes = h->pad.axes;
    evo_text(x, 5, "STICK SWEEPS");
    for (int i = 0; i < 2; ++i) {
        unsigned stick = (axes >> (i * 2)) & 3u;
        evo_text(x, 6 + i, i ? "RIGHT" : "LEFT");
        if (stick) hat(x + 10, 6 + i, h->swept[i]);
        else evo_text(x + 10, 6 + i, " N/A");
        evo_text(x, 10 + i, i ? "RT PEAK" : "LT PEAK");
        if (axes & (EVO_PAD_AXIS_LT << i)) evo_number(x + 11, 10 + i, h->peak[i], 3);
        else evo_text(x + 11, 10 + i, "N/A");
    }
    evo_text(x, 8, "D-PAD");
    if (axes & EVO_PAD_HAT) hat(x + 10, 8, h->tested_hat);
    else evo_text(x + 10, 8, " N/A");
    evo_text(x, 13, "BUTTONS SEEN");
    grid(x, h->tested);
    unsigned count = 0;
    for (uint32_t b = h->tested; b; b &= b - 1u) ++count;
    evo_number(x, 19, count, 2);
    evo_text(x + 3, 19, "DIFFERENT");
    /* Display the same combined controller bytes a digital game reads. */
    uint8_t joy = evo->input[player], key = evo->input[player + 2];
    char actions[] = "- -  -";
    if (joy & JOY_FIRE) actions[0] = 'F';
    if (key & KEY_ARM) actions[2] = 'A';
    actions[5] = "-61390*-2#7-548-"[key & 15];
    evo_text(x, 20, "GAME  F A  KEY");
    hat(x, 21, joy);
    evo_text(x + 6, 21, actions);
}

static void panel(uint8_t player)
{
    const int x = player ? 17 : 1;
    const unsigned color = player ? 11 : 7;
    History *h = &history[player];
    EvoGamepad_t p = h->pad;
    evo_sprite(0, x * 8, 16, p.connected ? color : 14);
    evo_text(x + 3, 2, player ? "P2" : "P1");
    evo_text(x + 6, 2, !p.connected ? "OFFLINE" :
             p.source == EVO_HID_BLUETOOTH ? (h->dual ? "BT +USB" : "BT ON") :
             (h->dual ? "USB +BT" : "USB ON"));
    if (p.connected) {
        evo_text(x + 3, 3, family(p.protocol));
        if (checklist) {
            progress(x, h, player);
            return;
        }
        stick(x, 9, p.left_x, p.left_y, p.axes & (EVO_PAD_AXIS_LX | EVO_PAD_AXIS_LY), color);
        stick(x, 10, p.right_x, p.right_y, (p.axes & (EVO_PAD_AXIS_RX | EVO_PAD_AXIS_RY)) >> 2, color);
        evo_text(x, 11, "LT      RT");
        trigger(x, p.left_trigger, p.axes & EVO_PAD_AXIS_LT);
        trigger(x + 8, p.right_trigger, p.axes & EVO_PAD_AXIS_RT);
        evo_text(x, 13, "D-PAD");
        if (p.axes & EVO_PAD_HAT) hat(x + 10, 13, p.dpad);
        else evo_text(x + 10, 13, " N/A");
        grid(x, p.buttons);
    } else {
        evo_text(x + 3, 8, "CONNECT");
        evo_text(x + 1, 10, "USB OR BT PAD");
    }
    if (p.connected && p.protocol >= EVO_PAD_XBOX360 && p.protocol <= EVO_PAD_SWITCH_PRO) {
        named_buttons(x, &p);
    } else {
        evo_text(x + 1, 18, "BUTTONS  PAD");
    }
    edges(x, 19, h->down, h->pad_down);
    edges(x, 20, h->up, h->pad_up);
}

/* Navigation always comes from raw controls. Even an empty map is editable.
 * Keyboard arrows, Enter and F1/F2 work with button-only adapters. */
enum { ENTER = 16, BACK = 32, CLEAR = 64, P1 = 128, P2 = 256, CHECK = 512, SWAP = 1024 };
static unsigned keyboard(void)
{
    static const uint8_t usage[] = {0x52,0x4f,0x51,0x50,0x28,0x2a,0x4c,0x3a,0x3b,0x3c,0x3d,0x3e};
    static unsigned previous;
    EvoKeyboard_t k;
    unsigned held = 0;
    if (evo_read_keyboard(evo, &k))
        for (unsigned i = 0; i < sizeof usage; ++i)
            if (evo_key_held(&k, usage[i])) held |= 1u << i;
    unsigned keys = held & (~previous | 15u);
    previous = held;
    return keys;
}

enum { DEADZONE = EVO_PAD_BIND_COUNT, SAVE, DEFAULTS, CANCEL, ROWS };
static struct {
    EvoGamepadMap_t draft;
    uint32_t repeat_at, deadline;
    unsigned player, slot, row, last;
    bool open, learning, neutral;
} edit;

static void message(const char *text)
{
    notice = text;
    notice_until = evo->get_tick() + 2100u;
}

static void open_map(unsigned i)
{
    edit.player = i;
    edit.slot = i | (history[i].pad.source == EVO_HID_BLUETOOTH ? EVO_PAD_FORCE_BT : 0);
    edit.open = evo_gamepad_map(evo, edit.slot, EVO_PAD_MAP_GET, &edit.draft);
    if (!edit.open) {
        message("CONNECT PAD OR CHECK MAP API");
        return;
    }
    edit.learning = false;
    edit.row = 0;
    edit.last = navigation(&history[i].pad);
    edit.repeat_at = evo->get_tick() + 750u;
    notice = NULL;
    for (unsigned j = 0; j < EVO_GAMEPAD_COUNT; ++j) history[j].exiting = false;
}

static uint8_t learn_source(const EvoGamepad_t *p, bool edges)
{
    uint32_t b = p->buttons | (edges ? p->pressed : 0u);
    if (b) return 1 + __builtin_ctz(b);
    uint8_t d = p->dpad | (edges ? p->dpad_pressed : 0u);
    if (d) return 33 + __builtin_ctz(d);
    d = direction(p->left_x, p->left_y);
    if (d) return 37 + __builtin_ctz(d);
    d = direction(p->right_x, p->right_y);
    if (d) return 41 + __builtin_ctz(d);
    if (p->left_trigger >= 128) return 45;
    if (p->right_trigger >= 128) return 46;
    return 0;
}

static void source_label(int y, unsigned id)
{
    static const char dirs[][6] = {"UP", "RIGHT", "DOWN", "LEFT"};
    static const char xbox[][7] = {
        "A","B","X","Y","LB","RB","BACK","START","LS","RS","GUIDE","SHARE"
    };
    static const char sw[][8] = {
        "B","A","Y","X","L","R","MINUS","PLUS","LS","RS","HOME","CAPTURE","ZL","ZR"
    };
    static const char logitech[][6] = {
        "X","A","B","Y","LB","RB","LT","RT","BACK","START","LS","RS"
    };
    static const char ps[][8] = {
        "SQUARE","CROSS","CIRCLE","TRI","L1","R1","L2","R2","SHARE","OPTIONS",
        "L3","R3","PS","TOUCH","MUTE"
    };
    if (!id) evo_text(16, y, "UNBOUND");
    else if (id <= 32) {
        evo_text(16, y, "BTN");
        evo_number(20, y, id, 2);
        unsigned protocol = edit.draft.protocol;
        const char *name = NULL;
        if (protocol == EVO_PAD_SWITCH_PRO && id <= 14) name = sw[id - 1];
        if (protocol == EVO_PAD_LOGITECH_D && id <= 12) name = logitech[id - 1];
        if (protocol == EVO_PAD_PS4 && id <= 14) name = ps[id - 1];
        if (protocol == EVO_PAD_PS5 && id <= 15) name = id == 9 ? "CREATE" : ps[id - 1];
        if (protocol >= EVO_PAD_XBOX360 && protocol <= EVO_PAD_XBOX360_WIRELESS &&
            id <= (protocol == EVO_PAD_XBOX_ORIGINAL ? 10u : protocol == EVO_PAD_XBOX_SERIES ? 12u : 11u)) {
            name = xbox[id - 1];
            if (protocol == EVO_PAD_XBOX_ORIGINAL && (id == 5 || id == 6))
                name = id == 5 ? "WHITE" : "BLACK";
        }
        if (name) evo_text(23, y, name);
    } else if (id == 45 || id == 46) {
        evo_text(16, y, id == 45 ? "LT TRIGGER" : "RT TRIGGER");
    } else {
        evo_text(16, y, id <= 36 ? "D-PAD" : id <= 40 ? "L STICK" :
                        id <= 44 ? "R STICK" : "AUTO");
        evo_text(24, y, dirs[(id - (id >= 47 ? 47 : 33)) & 3u]);
    }
}

static void draw_map(uint32_t now)
{
    static const char names[][15] = {"UP","RIGHT","DOWN","LEFT","FIRE","ARM",
        "KEYPAD 1","KEYPAD 2","KEYPAD *","KEYPAD #","SELECT","MENU",
        "DEADZONE","SAVE AND APPLY","LOAD DEFAULTS","CANCEL"};
    const EvoGamepadMap_t *m = &edit.draft;
    unsigned color = edit.player ? 11 : 7;
    evo_sprite(0, 8, 8, color);
    evo_text(4, 1, edit.player ? "P2 CONTROLS" : "P1 CONTROLS");
    evo_text(18, 1, family(m->protocol));
    evo_text(4, 2, edit.slot & EVO_PAD_FORCE_BT ? "BT" : "USB");
    char id[] = "0000:0000";
    for (unsigned i = 0; i < 4; ++i) {
        id[3 - i] = "0123456789ABCDEF"[(m->vendor >> (4*i)) & 15u];
        id[8 - i] = "0123456789ABCDEF"[(m->product >> (4*i)) & 15u];
    }
    evo_text(8, 2, id);
    for (unsigned i = 0; i < ROWS; ++i) {
        int y = i + 4;
        evo_text(3, y, names[i]);
        if (i == edit.row) {
            evo_sprite(2, 8, 8 * y, edit.learning ? 10 : color);
            evo_text(30, y, "<");
        }
        if (i < DEADZONE) source_label(y, m->bind[i]);
    }
    evo_number(16, 16, m->deadzone, 2);
    evo_text(18, 16, "%");
    for (unsigned i = 0; i < 9; ++i)
        evo_text(20 + i, 16, i < m->deadzone / 10u ? "=" : ".");
    if (edit.learning) {
        evo_text(1, 21, edit.neutral ? "PRESS OR MOVE ONE CONTROL" : "RELEASE ALL CONTROLS");
        evo_number(28, 21, (edit.deadline - now + 999u) / 1000u, 1);
        evo_text(29, 21, "S");
        evo_text(1, 22, "WAIT TO CANCEL THIS CHANGE");
    } else {
        evo_text(1, 21, notice ? notice : "UP/DOWN MOVE   LEFT/RIGHT EDIT");
        evo_text(1, 22, edit.row < DEADZONE ? "ANY BUTTON LEARNS THIS INPUT" :
                       edit.row == DEADZONE ? "LEFT/RIGHT SET STICK THRESHOLD" :
                       "PRESS ANY BUTTON TO CONFIRM");
    }
}

static void edit_map(unsigned keys, uint32_t now)
{
    const EvoGamepad_t *p = &history[edit.player].pad;
    EvoGamepadMap_t *m = &edit.draft;
    if (!p->connected || m->protocol != p->protocol || (keys & BACK)) {
        edit.open = false;
        message(keys & BACK ? "CHANGES DISCARDED" : "PAD CHANGED - EDIT CANCELED");
        return;
    }
    unsigned nav = (keys & 15u) | navigation(p);
    if (edit.learning) {
        if ((int32_t)(now - edit.deadline) >= 0) {
            edit.learning = false;
            message("TIMED OUT - NO CHANGE");
        } else if (!edit.neutral) {
            edit.neutral = learn_source(p, false) == 0;
        } else {
            uint8_t src = learn_source(p, true);
            if (src) {
                /* Swap an existing assignment rather than binding two actions. */
                bool swapped = false;
                for (unsigned i = 0; i < DEADZONE; ++i)
                    if (i != edit.row && m->bind[i] == src) {
                        m->bind[i] = m->bind[edit.row];
                        swapped = true;
                        break;
                    }
                m->bind[edit.row] = src;
                edit.learning = false;
                message(swapped ? "SWAPPED - SAVE TO APPLY" : "LEARNED - SAVE TO APPLY");
            }
        }
        edit.last = nav;
        edit.repeat_at = now + 750u;
        return;
    }
    if (nav && (nav != edit.last || (int32_t)(now - edit.repeat_at) >= 0)) {
        edit.repeat_at = now + (nav != edit.last ? 425u : 125u);
        notice = NULL;
        int step = nav & (EVO_PAD_UP | EVO_PAD_LEFT) ? -1 : 1;
        if (nav & (EVO_PAD_UP | EVO_PAD_DOWN))
            edit.row = (edit.row + ROWS + step) % ROWS;
        else if (edit.row < DEADZONE) {
            unsigned count = EVO_PAD_SOURCE_MAX + 1u;
            m->bind[edit.row] = (m->bind[edit.row] + count + step) % count;
        } else if (edit.row == DEADZONE) {
            int dz = m->deadzone + step * 5;
            m->deadzone = dz < 10 ? 10 : dz > 90 ? 90 : dz;
        }
    }
    edit.last = nav;
    if ((keys & CLEAR) && edit.row < DEADZONE) m->bind[edit.row] = 0;
    if (!p->pressed && !(keys & ENTER)) return;
    if (edit.row < DEADZONE) {
        edit.learning = true;
        edit.neutral = !learn_source(p, false);
        edit.deadline = now + 6000u;
    } else if (edit.row == SAVE) {
        if (evo_gamepad_map(evo, edit.slot, EVO_PAD_MAP_SAVE, m)) {
            edit.open = false;
            message(edit.player ? "P2 SAVED AND ACTIVE" : "P1 SAVED AND ACTIVE");
        } else message("SAVE FAILED - CHECK PAD OR SD");
    } else if (edit.row == DEFAULTS) {
        if (evo_gamepad_map(evo, edit.slot, EVO_PAD_MAP_DEFAULTS, m))
            message("DEFAULTS READY - SAVE TO APPLY");
        else message("CANNOT READ DEFAULTS");
    } else if (edit.row == CANCEL) {
        edit.open = false;
        message("CHANGES DISCARDED");
    }
}

void game_start(void)
{
    static const uint16_t arrow[16] = {0,0x2000,0x3000,0x3800,0x3c00,0x3800,0x3000,0x2000};
    evo_pattern(0, controller);
    evo_pattern(1, cursor);
    evo_pattern(2, arrow);
}

bool game_frame(void)
{
    evo_clear();
    if (!evo_has_gamepad(evo)) {
        evo_text(4, 10, "GAMEPAD API UNAVAILABLE");
        evo_text(5, 12, "UPDATE EVOSD FIRMWARE");
        return !evo_quit();
    }
    uint32_t now = evo->get_tick();
    if (notice && (int32_t)(now - notice_until) >= 0) notice = NULL;
    unsigned keys = keyboard();
    for (unsigned i = 0; i < EVO_GAMEPAD_COUNT; ++i) sample(i);
    if (edit.open) edit_map(keys, now);
    else if (keys & (P1 | P2)) open_map((keys & P2) != 0);
    else if (keys & CHECK) checklist = !checklist;
    bool exiting = false, holding = false;
    for (unsigned i = 0; i < EVO_GAMEPAD_COUNT; ++i) {
        History *h = &history[i];
        uint8_t d = navigation(&h->pad);
        uint8_t chord = h->dual && (h->hidden_right ||
                       (h->pad.buttons && d == EVO_PAD_RIGHT)) ? EVO_PAD_RIGHT :
                       h->pad.buttons && (d == EVO_PAD_UP || d == EVO_PAD_DOWN) ? d : 0;
        if (!edit.open && (keys & (SWAP << i)) && h->dual)
            show_radio[i] = !show_radio[i];
        if (edit.open || !chord) h->chord = 0;
        else if (h->chord != 255) {
            if (chord != h->chord) h->hold_start = now;
            h->chord = chord;
            if (now - h->hold_start >= 1000u) {
                h->chord = 255;
                if (chord == EVO_PAD_UP) open_map(i);
                else if (chord == EVO_PAD_RIGHT) show_radio[i] = !show_radio[i];
                else checklist = !checklist;
            } else holding = true;
        }
        /* The exit chord remains independent of an edited Fire/Arm map. */
        bool both = !edit.open && !chord && ((h->pad.buttons & 3u) == 3u ||
                    (!h->online && (evo->input[i] & JOY_FIRE) && (evo->input[2 + i] & KEY_ARM)));
        if (both && !h->exiting) h->exit_start = now;
        h->exiting = both;
        if (both && now - h->exit_start >= 2000u) return false;
        exiting |= both;
    }
    if (edit.open) {
        draw_map(now);
        return true;
    }
    evo_text(10, 1, checklist ? "INPUT CHECK" : "GAMEPAD TEST");
    panel(0);
    panel(1);
    if (exiting) evo_text(4, 22, "KEEP HOLDING TO EXIT...");
    else if (holding) evo_text(3, 22, "KEEP HOLDING FOR ONE SECOND");
    else if (notice) evo_text(1, 22, notice);
    else evo_text(1, 22, checklist ? "UP MAP  DOWN LIVE RIGHT USB/BT" :
                                     "UP MAP DOWN CHECK RIGHT USB/BT");
    evo_text(1, 23, "HOLD DIR+BTN 1S    1+2 EXIT 2S");
    return true;
}
