#include "evo.h"

/* A game-owned 150 KiB framebuffer. For a smaller design render eight rows
 * at a time, or pack straight into stripe as LCDMeter does. */
static uint16_t frame[EVO_LCD_PIXELS];
static uint8_t stripe[EVO_LCD_STRIPE_BYTES];
static int sun = 160;
static bool night;

/* A sunset over water, generated entirely in game code. */
static uint16_t landscape(int x, int y) {
    int dx = x - sun, dy = y - 98;
    if (y < 144) {
        if (y > 62 && dx * dx + dy * dy < 36 * 36 && (y < 99 || y % 5 != 0))
            return night ? 0xdfff : evo_rgb565(255, 255 - y / 2, 115);
        if (night && ((x * 317 + y * 751) % 509 == 0)) return 0xffff;
        return night ? evo_rgb565(6 + y / 5, 10 + y / 3, 38 + y / 2)
                     : evo_rgb565(45 + y * 210 / 144, 22 + y * y / 180, 112 + y / 4);
    }
    int depth = y - 144;
    int wave = ((y * 73) ^ (y * y)) % 21 - 10;
    int width = 30 - depth / 4;
    if (dx + wave > -width && dx + wave < width && (depth % 4 < 2))
        return night ? 0x8e7f : 0xfdb1;
    int ripple = ((x / 12 + y * 3) % 11 == 0) ? 12 : 0;
    return evo_rgb565(8 + ripple, 60 - depth / 2 + ripple, 125 - depth + ripple);
}

static void draw(void) {
    evo_text(9, 10, night ? "NIGHT " : "SUNSET");
    evo_number(17, 10, sun, 3);
    if (!evo_lcd_ready(evo)) return;

    if (evo_lcd_has_stripes(evo)) {
        for (int y = 0; y < EVO_LCD_HEIGHT; ++y)
            for (int x = 0; x < EVO_LCD_WIDTH; ++x)
                frame[y * EVO_LCD_WIDTH + x] = landscape(x, y);
        evo_lcd_present(evo, frame, stripe);
    } else {
        /* Basic firmware can still draw a two-color sky and a square sun. */
        evo->lcd_fill_screen(night ? 0x0845 : 0x91d0);
        evo->lcd_fill_rect(0, 144, 319, 239, 0x01ef);
        evo->lcd_fill_rect(sun - 30, 68, sun + 29, 127, night ? 0xdfff : 0xfda0);
    }

    /* Small overlays can go directly to the screen. No frame readback. */
    static const uint16_t boat[] = {
        0x01ef, 0x01ef, 0xffff, 0x01ef, 0x01ef,
        0x01ef, 0xffff, 0xffff, 0x01ef, 0x01ef,
        0xfbc2, 0xfbc2, 0xfbc2, 0xfbc2, 0xfbc2,
        0x01ef, 0x0000, 0x0000, 0x0000, 0x01ef
    };
    evo_lcd_blit(evo, 52, 166, 5, 4, boat, 5);
    evo_lcd_pixel(evo, 54, 165, 0xffff);
}

void game_start(void) {
    evo_text(9, 4, "LCD CANVAS");
    evo_text(6, 14, "LEFT / RIGHT  MOVE");
    evo_text(6, 16, "FIRE          DAY/NIGHT");
    evo_text(6, 18, "ARM           EXIT");
    if (!evo_lcd_ready(evo)) evo_text(10, 6, "LCD DISABLED");
    else if (!evo_lcd_has_stripes(evo)) evo_text(10, 6, "BASIC MODE");
    draw();
}

bool game_frame(void) {
    if (evo_quit()) return false;
    int last = sun;
    if (evo_pressed(JOY_WEST) && sun > 40) sun -= 10;
    if (evo_pressed(JOY_EAST) && sun < 280) sun += 10;
    bool toggle = evo_pressed(JOY_FIRE);
    if (toggle) night = !night;
    if (last != sun || toggle) draw();
    return true;
}
