#include "evo.h"

static const uint16_t bulb[16] = {
    0,0,0x07e0,0x0ff0,0x1ff8,0x1ff8,0x1ff8,0x1ff8,
    0x1ff8,0x0ff0,0x07e0,0x03c0,0x03c0,0x03c0,0,0
};
static const uint16_t unlit[16] = {
    0,0,0x07e0,0x0810,0x1008,0x1008,0x1008,0x1008,
    0x1008,0x0810,0x0420,0x0240,0x03c0,0x03c0,0,0
};
static const uint16_t cursor[16] = {
    0xf00f,0x8001,0x8001,0x8001,0,0,0,0,0,0,0,0,0x8001,0x8001,0x8001,0xf00f
};

/* Each set bit is a press, so every starting board has a solution. */
static const unsigned puzzles[] = {0x010, 0x101, 0x054, 0x145, 0x0ba, 0x1ef};
static int x, y;
static unsigned board, moves, level;

static void flip(int cell) {
    unsigned mask = 1u << cell;
    if (cell % 3 != 0) mask |= 1u << (cell - 1);
    if (cell % 3 != 2) mask |= 1u << (cell + 1);
    if (cell >= 3) mask |= 1u << (cell - 3);
    if (cell < 6) mask |= 1u << (cell + 3);
    board ^= mask;
}

static void load_level(void) {
    x = y = 1;
    board = moves = 0;
    for (int i = 0; i < 9; ++i)
        if (puzzles[level] & (1u << i)) flip(i);
}

void game_start(void) {
    evo_pattern(0, bulb);
    evo_pattern(1, unlit);
    evo_pattern(2, cursor);
    load_level();
}

bool game_frame(void) {
    if (evo_quit()) return false;
    if (!board) {
        if (evo_pressed(JOY_FIRE)) {
            level = (level + 1) % (sizeof puzzles / sizeof puzzles[0]);
            load_level();
        }
    } else {
        if (evo_pressed(JOY_WEST) && x > 0) --x;
        if (evo_pressed(JOY_EAST) && x < 2) ++x;
        if (evo_pressed(JOY_NORTH) && y > 0) --y;
        if (evo_pressed(JOY_SOUTH) && y < 2) ++y;
        if (evo_pressed(JOY_FIRE)) {
            flip(3 * y + x);
            ++moves;
            evo_tone(board ? 320 : 120, board ? 4 : 14);
        }
    }

    evo_clear();
    evo_text(11, 1, "GLOW GRID");
    evo_text(5, 3, "LEVEL");
    evo_number(11, 3, level + 1, 1);
    evo_text(17, 3, "MOVES");
    evo_number(23, 3, moves, 4);
    if (board) evo_sprite(2, 88 + 32 * x, 48 + 32 * y, 7);
    for (int i = 0; i < 9; ++i) {
        bool on = (board & (1u << i)) != 0;
        evo_sprite(on ? 0 : 1, 88 + 32 * (i % 3), 48 + 32 * (i / 3), on ? 11 : 14);
    }
    if (board) {
        evo_text(5, 18, "TURN OFF EVERY LIGHT");
        evo_text(3, 20, "FIRE FLIPS A LIGHT AND ITS");
        evo_text(5, 21, "FOUR DIRECT NEIGHBORS");
    } else {
        evo_text(10, 18, "LIGHTS OUT!");
        evo_text(6, 20, "FIRE FOR NEXT PUZZLE");
    }
    return true;
}
