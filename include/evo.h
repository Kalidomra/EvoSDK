#ifndef EVO_H
#define EVO_H

#include "evo_api.h"
#include "evo_flash.h"
#include "evo_lcd.h"

/* Your game implements both functions. Return false to leave the game. */
void game_start(void);
bool game_frame(void);

/* The checked firmware table. Use it directly for advanced features. */
extern const EvoAPI_t *evo;

/* On success the firmware replaces this app. Save state before calling. */
static inline bool launch_evo(const char *path)
{
    return evo_api_has_launch_evo(evo) && evo->launch_evo(path);
}
static inline bool launch_evo_return(const char *path, const char *return_path)
{
    return evo_api_has_launch_evo(evo) && evo->launch_evo_return(path, return_path);
}
static inline bool launch_evo_and_return(const char *path)
{
    return launch_evo_return(path, "");
}

static inline bool evo_held(unsigned mask) {
    return (evo->input[0] & mask) != 0;
}
static inline bool evo_pressed(unsigned mask) {
    return (evo->input[0] & ~evo->prev_input[0] & mask) != 0;
}
static inline bool evo_quit(void) {
    return (evo->input[2] & KEY_ARM) != 0;
}

/* Text persists. Re-submit visible sprites each frame, in priority order. */
void evo_clear(void);
void evo_text(int x, int y, const char *text);
void evo_number(int x, int y, unsigned value, unsigned digits);
void evo_pattern(unsigned id, const uint16_t rows[16]);
void evo_sprite(unsigned id, int x, int y, unsigned color);
void evo_tone(unsigned divider, unsigned frames);

static inline bool evo_overlap(int x, int y, int w, int h,
                               int bx, int by, int bw, int bh) {
    return x < bx + bw && bx < x + w && y < by + bh && by < y + h;
}

#endif
