#include "evo.h"

/* A sprite and its drawing routine live in flash. The frame state lives in RAM. */
static EVO_FLASH_DATA const uint16_t diamond[16] = {
    0x0180, 0x03c0, 0x07e0, 0x0ff0, 0x1bd8, 0x33cc, 0x63c6, 0xffff,
    0xffff, 0x63c6, 0x33cc, 0x1bd8, 0x0ff0, 0x07e0, 0x03c0, 0x0180
};
static volatile int x = 120;
static unsigned frames;

static EVO_FLASH_CODE void draw(void)
{
    evo_sprite(0, x, 88, 7 + ((frames >> 4) & 1));
    evo_number(13, 15, frames % 10000, 4);
}

void game_start(void)
{
    evo_pattern(0, diamond);
#ifdef EVO_FLASH_BUILD
    evo_text(5, 3, "BANK 2 ENGINE RUNNING");
    evo_text(5, 5, "FLASH BYTES");
    evo_number(18, 5, evo_flash_header()->total_bytes, 7);
#else
    evo_text(5, 3, "DESKTOP PREVIEW");
#endif
    evo_text(4, 19, "LEFT / RIGHT TO MOVE");
    evo_text(9, 21, "ARM TO EXIT");
}

bool game_frame(void)
{
    if (evo_quit()) return false;
    if (evo_held(JOY_WEST) && x > 0) --x;
    if (evo_held(JOY_EAST) && x < 240) ++x;
    ++frames;
    draw();
    return true;
}
