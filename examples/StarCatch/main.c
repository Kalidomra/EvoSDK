#include "evo.h"

/* Each bit is one pixel. The top left pixel is bit 15 of row zero. */
static const uint16_t star[16] = {
    0x0180,0x0180,0x03c0,0x03c0,0x07e0,0xffff,0x7ffe,0x3ffc,
    0x1ff8,0x0ff0,0x0ff0,0x1ff8,0x1e78,0x383c,0x300c,0x2004
};
static const uint16_t net[16] = {
    0xc003,0xc003,0xe007,0x6006,0x7ffe,0x3ffc,0x1554,0x0aa8,
    0x07e0,0x03c0,0x0180,0x0180,0x0180,0x0180,0x03c0,0x03c0
};

static int player, sx, sy;
static unsigned score, lives, best, seed = 137;
static bool playing, saved = true;

static void drop(void) {
    seed = seed * 1664525u + 1013904223u;
    sx = 8 + (int)((seed >> 16) % 225);
    sy = 26;
}

static void save_best(void) {
    if (score <= best) return;
    best = score;
    /* FA_WRITE | FA_CREATE_ALWAYS. Only this game's score is replaced. */
    void *file = evo->file_open("best.dat", 0x02 | 0x08);
    saved = false;
    if (file) {
        unsigned count = evo->file_write(file, &best, sizeof best);
        saved = evo->file_close(file) && count == sizeof best;
    }
}

void game_start(void) {
    evo_pattern(0, star);
    evo_pattern(1, net);
    void *file = evo->file_open("best.dat", 0x01);
    if (file) {
        if (evo->file_read(file, &best, sizeof best) != sizeof best || best > 9999)
            best = 0;
        evo->file_close(file);
    }
}

bool game_frame(void) {
    if (evo_quit()) return false;
    evo_clear();
    if (!playing && evo_pressed(JOY_FIRE)) {
        score = 0;
        lives = 3;
        player = 120;
        playing = true;
        drop();
    }
    if (playing) {
        if (evo_held(JOY_WEST)) player -= 4;
        if (evo_held(JOY_EAST)) player += 4;
        if (player < 0) player = 0;
        if (player > 240) player = 240;
        sy += 1 + (score >= 4) + (score >= 10);
        if (evo_overlap(player, 166, 16, 7, sx + 2, sy + 2, 12, 12)) {
            if (score < 9999) ++score;
            evo_tone(160, 6);
            drop();
        } else if (sy >= 174) {
            evo_tone(760, 10);
            drop();
            if (--lives == 0) {
                playing = false;
                save_best();
            }
        }
    }

    evo_text(2, 1, "SCORE");
    evo_number(8, 1, score, 4);
    evo_text(20, 1, "BEST");
    evo_number(25, 1, best, 4);
    if (playing) {
        evo_text(2, 22, "LIVES");
        evo_number(8, 22, lives, 1);
        evo_sprite(0, sx, sy, 11);
        evo_sprite(1, player, 166, 7);
    } else {
        evo_sprite(0, 120, 38, 11);
        evo_text(10, 8, "STAR  CATCH");
        evo_text(5, 11, "CATCH THE GOLDEN STARS");
        evo_text(6, 13, "LEFT / RIGHT TO MOVE");
        evo_text(9, 16, "FIRE TO START");
        evo_text(10, 18, "ARM TO EXIT");
        if (!saved) evo_text(5, 21, "BEST IN MEMORY ONLY");
    }
    return true;
}
