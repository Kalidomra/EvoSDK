/* Ordinary child app. Arm returns normally, Fire uses explicit exit. */
#include "evo.h"

static bool ready;
static unsigned frames;

void game_start(void)
{
    evo_text(5, 3, "CHILD APP RUNNING");
    evo_text(4, 8, "FRAME");
    evo_text(4, 13, "ARM   NORMAL RETURN");
    evo_text(4, 15, "FIRE  EXIT APP");
    evo_text(4, 19, "HOLD MENU FOR BROWSER");
}

bool game_frame(void)
{
    evo_number(12, 8, ++frames, 6);
    if (!ready) ready = !evo_quit() && !evo_held(JOY_FIRE);
    if (ready && evo_quit()) return false;
    if (ready && evo_pressed(JOY_FIRE)) {
        if (evo->exit_app) evo->exit_app();
        return false;
    }
    return true;
}
