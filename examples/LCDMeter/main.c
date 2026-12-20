#include "evo.h"

/* TV and cartridge show the same level. The TV works without the LCD. */
enum { NAVY = 0x08c5, EMPTY = 0x2149, WHITE = 0xffff, CYAN = 0x3f7d };
static unsigned level = 5;
static uint8_t stripe[EVO_LCD_STRIPE_BYTES];

static uint16_t accent(unsigned x) {
    return evo_rgb565(48 + x * 190 / 319, 220 - x * 120 / 319, 236);
}

static void draw_footer(void) {
    if (!evo_lcd_has_stripes(evo)) {
        evo->lcd_fill_rect(0, 232, 319, 239, CYAN);
        return;
    }
    /* Stripe pixels are high byte first, unlike a native uint16_t array. */
    for (unsigned x = 0; x < 320; ++x) {
        uint16_t color = accent(x);
        for (unsigned y = 0; y < 8; ++y) {
            unsigned i = 2 * (320 * y + x);
            evo_lcd_pack(stripe + i, color);
        }
    }
    evo->lcd_write_stripe(232, stripe);
}

static void draw_level(void) {
    evo_number(14, 9, level * 10, 3);
    if (!evo_lcd_ready(evo)) return;

    char value[] = "  0%";
    if (level == 10) value[0] = '1';
    if (level) value[1] = (char)('0' + level % 10);
    evo->lcd_draw_string(200, 62, value, WHITE, NAVY, 3);
    for (unsigned i = 0; i < 10; ++i) {
        unsigned x = 22 + 28 * i;
        evo->lcd_fill_rect(x, 104, x + 23, 163, i < level ? accent(x) : EMPTY);
    }
}

void game_start(void) {
    evo_text(9, 4, "CARTRIDGE LCD");
    evo_text(17, 9, "%");
    evo_text(6, 14, "LEFT / RIGHT  ADJUST");
    evo_text(6, 16, "FIRE          RESET");
    evo_text(6, 18, "ARM           EXIT");
    if (evo_lcd_ready(evo)) {
        evo->lcd_fill_screen(NAVY);
        evo->lcd_draw_string(22, 22, "EVO  /  AUX DISPLAY", CYAN, NAVY, 1);
        evo->lcd_draw_string(22, 70, "POWER", WHITE, NAVY, 2);
        evo->lcd_draw_string(22, 190, "LEFT / RIGHT TO ADJUST", WHITE, NAVY, 1);
        draw_footer();
    } else {
        evo_text(10, 6, "LCD DISABLED");
    }
    draw_level();
}

bool game_frame(void) {
    if (evo_quit()) return false;
    unsigned last = level;
    if (evo_pressed(JOY_WEST) && level > 0) --level;
    if (evo_pressed(JOY_EAST) && level < 10) ++level;
    if (evo_pressed(JOY_FIRE)) level = 5;
    if (level != last) draw_level();
    return true;
}
