#ifndef EVO_LCD_H
#define EVO_LCD_H

#include "evo_api.h"

/* Header-only helpers for both raw API v2 applications and evo.h games.
 * Pass the checked API table. No global state or framebuffer is allocated. */
enum {
    EVO_LCD_WIDTH = 320, EVO_LCD_HEIGHT = 240, EVO_LCD_STRIPE_ROWS = 8,
    EVO_LCD_PIXELS = EVO_LCD_WIDTH * EVO_LCD_HEIGHT
};

static inline bool evo_lcd_ready(const EvoAPI_t *api) {
    return api && api->lcd_is_enabled && api->lcd_is_enabled() &&
           api->lcd_fill_screen && api->lcd_fill_rect && api->lcd_draw_string;
}

/* Capability only. The user can disable a stripe-capable display. */
static inline bool evo_lcd_has_stripes(const EvoAPI_t *api) {
    return api && (api->flags & EVO_API_FLAG_LCD_STRIPE) && api->lcd_write_stripe;
}

static inline uint16_t evo_rgb565(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xf8u) << 8) | ((g & 0xfcu) << 3) | (b >> 3));
}

/* Store one pixel in the byte order used by lcd_write_stripe. */
static inline void evo_lcd_pack(uint8_t *dst, uint16_t color) {
    dst[0] = (uint8_t)(color >> 8);
    dst[1] = (uint8_t)color;
}

static inline bool evo_lcd_pixel(const EvoAPI_t *api, unsigned x, unsigned y,
                                 uint16_t color) {
    if (x >= EVO_LCD_WIDTH || y >= EVO_LCD_HEIGHT || !evo_lcd_ready(api)) return false;
    api->lcd_fill_rect(x, y, x, y, color);
    return true;
}

/* Opaque subimage in native RGB565. Pitch counts pixels, including padding.
 * Use horizontal runs to preserve adjacent pixels on basic LCD firmware. */
static inline bool evo_lcd_blit(const EvoAPI_t *api, unsigned x, unsigned y,
                                unsigned w, unsigned h, const uint16_t *src, unsigned pitch) {
    if (!src || !w || !h || x >= EVO_LCD_WIDTH || y >= EVO_LCD_HEIGHT ||
        w > EVO_LCD_WIDTH - x || h > EVO_LCD_HEIGHT - y || pitch < w ||
        (h > 1 && pitch > (SIZE_MAX / sizeof(*src) - w) / (h - 1)) ||
        !evo_lcd_ready(api)) return false;
    for (unsigned row = 0; row < h; ++row) {
        const uint16_t *line = src + (size_t)row * pitch;
        for (unsigned i = 0; i < w;) {
            unsigned start = i++;
            while (i < w && line[i] == line[start]) ++i;
            api->lcd_fill_rect(x + start, y + row, x + i - 1, y + row, line[start]);
        }
    }
    return true;
}

/* Send one or more complete 8-row bands from packed native RGB565 rows.
 * Scratch must hold EVO_LCD_STRIPE_BYTES and must not overlap the source. */
static inline bool evo_lcd_rows(const EvoAPI_t *api, unsigned y, unsigned rows,
                                const uint16_t *src, uint8_t *scratch) {
    if (!src || !scratch || !rows || rows % EVO_LCD_STRIPE_ROWS ||
        y >= EVO_LCD_HEIGHT || rows > EVO_LCD_HEIGHT - y ||
        !evo_lcd_has_stripes(api) || !evo_lcd_ready(api)) return false;
    while (rows) {
        for (unsigned i = 0; i < EVO_LCD_STRIPE_BYTES; i += 2)
            evo_lcd_pack(scratch + i, *src++);
        api->lcd_write_stripe(y, scratch);
        y += EVO_LCD_STRIPE_ROWS;
        rows -= EVO_LCD_STRIPE_ROWS;
    }
    return true;
}

/* Exactly EVO_LCD_PIXELS native RGB565 pixels in top-to-bottom row order. */
static inline bool evo_lcd_present(const EvoAPI_t *api, const uint16_t *frame,
                                   uint8_t *scratch) {
    return evo_lcd_rows(api, 0, EVO_LCD_HEIGHT, frame, scratch);
}

#endif
