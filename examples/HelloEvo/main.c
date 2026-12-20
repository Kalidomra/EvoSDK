#include "evo.h"

static int x = 12;
static unsigned taps;

void game_start(void) {
    evo_text(5, 4, "WELCOME TO THE EVO SDK");
    evo_text(6, 16, "LEFT / RIGHT TO MOVE");
    evo_text(6, 18, "FIRE TO PLAY A NOTE");
    evo_text(6, 20, "ARM TO EXIT");
}

bool game_frame(void) {
    if (evo_quit()) return false;

    /* A held direction repeats. A press triggers only once. */
    evo_text(x, 10, "       ");
    if (evo_held(JOY_WEST) && x > 0) --x;
    if (evo_held(JOY_EAST) && x < 25) ++x;
    if (evo_pressed(JOY_FIRE)) {
        ++taps;
        evo_tone(254, 6);
    }
    evo_text(x, 10, "< EVO >");
    evo_text(10, 13, "NOTES");
    evo_number(16, 13, taps, 4);
    return true;
}
