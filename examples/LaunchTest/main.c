/* Example front end. The child needs no launcher-specific code. */
#include "evo.h"

#define CHILD "/Evo Games/LaunchChild/LaunchChild.evo"
#define SELF  "/Evo Games/LaunchTest/LaunchTest.evo"

static unsigned choice;
static bool ready;

void game_start(void)
{
    evo_text(4, 2, "EVO APP LAUNCH TEST");
    evo_text(2, 4, "AFTER THE CHILD EXITS");
    evo_text(5, 6, "RETURN TO THIS LAUNCHER");
    evo_text(5, 8, "RETURN TO EVO MENU");
    evo_text(5, 10, "EXPLICIT LAUNCHER PATH");
    evo_text(5, 12, "TEST MISSING FILE");
    evo_text(2, 18, "UP / DOWN   SELECT");
    evo_text(2, 19, "FIRE        RUN TEST");
    evo_text(2, 20, "ARM         EXIT LAUNCHER");
    if (!evo_api_has_launch_evo(evo))
        evo_text(2, 15, "LAUNCH API UNAVAILABLE");
}

bool game_frame(void)
{
    /* Ignore the button that opened this app until it is released. */
    if (!ready) ready = !evo_quit() && !evo_held(JOY_FIRE);
    if (ready && evo_quit()) return false;
    evo_text(2, 6 + 2 * choice, " ");
    if (evo_pressed(JOY_NORTH)) choice = (choice + 3) & 3;
    if (evo_pressed(JOY_SOUTH)) choice = (choice + 1) & 3;
    evo_text(2, 6 + 2 * choice, ">");
    if (ready && evo_pressed(JOY_FIRE) && evo_api_has_launch_evo(evo)) {
        evo_text(2, 15, "                            ");
        if (choice == 3) {
            if (!launch_evo("/Evo Games/LaunchTest/Absent.evo"))
                evo_text(2, 15, "PASS - MISSING FILE REJECTED");
        } else {
            /* Only a rejected request returns to this frame. */
            if (choice == 0) launch_evo_and_return(CHILD);
            else if (choice == 1) launch_evo(CHILD);
            else launch_evo_return(CHILD, SELF);
            evo_text(2, 15, "FAILED - CHECK APP PATHS");
        }
    }
    return true;
}
