/* Host-only 320 x 240 cartridge display. A compact preview font approximates
 * the user-configurable cartridge font inside the same scaled 8 x 8 cells. */
static uint8_t lcd_rgb[240][320][3];
static bool lcd_on, lcd_dirty;

static bool lcd_enabled(void) { return lcd_on; }

static void pixel(unsigned x, unsigned y, uint16_t color) {
    uint8_t *p = lcd_rgb[y][x];
    unsigned r = color >> 11, g = (color >> 5) & 63, b = color & 31;
    p[0] = (uint8_t)((r << 3) | (r >> 2));
    p[1] = (uint8_t)((g << 2) | (g >> 4));
    p[2] = (uint8_t)((b << 3) | (b >> 2));
}

static void lcd_rect(uint16_t x, uint16_t y, uint16_t x1, uint16_t y1, uint16_t color) {
    if (!lcd_on || x > x1 || y > y1 || x1 >= 320 || y1 >= 240) return;
    for (unsigned j = y; j <= y1; ++j)
        for (unsigned i = x; i <= x1; ++i) pixel(i, j, color);
    lcd_dirty = true;
}

static void lcd_fill(uint16_t color) { lcd_rect(0, 0, 319, 239, color); }

static void lcd_stripe(uint16_t y, const uint8_t *data) {
    if (!lcd_on || !data || y > 232) return;
    for (unsigned i = 0; i < 8 * 320; ++i)
        pixel(i % 320, y + i / 320, (uint16_t)((data[2*i] << 8) | data[2*i+1]));
    lcd_dirty = true;
}

/* Six rows of four bits per printable ASCII character, top row first. */
static const uint32_t glyphs[95] = {
    /* space ... / */
    0x000000,0x222202,0x550000,0x5f55f5,0x27e372,0x912489,0x4a4a95,0x220000,
    0x244442,0x422224,0x0a4ea0,0x004e40,0x000024,0x000e00,0x000002,0x112448,
    /* 0 ... ? */
    0x699996,0x262227,0x69124f,0xe1611e,0x359f11,0xf8e11e,0x68e996,0xf11244,
    0x696996,0x699716,0x020020,0x020024,0x124421,0x00e0e0,0x842248,0x691202,
    /* @ ... O */
    0x69bb86,0x699f99,0xe9e99e,0x698896,0xe9999e,0xf8e88f,0xf8e888,0x698b97,
    0x99f999,0x722227,0x311196,0x9aca99,0x88888f,0x9ff999,0x9ddbb9,0x699996,
    /* P ... _ */
    0xe99e88,0x6999b7,0xe99ea9,0x78e11e,0x722222,0x999996,0x9999a4,0x999ff9,
    0x996699,0x999622,0xf1248f,0x644446,0x884221,0x622226,0x4a0000,0x00000f,
    /* backtick ... o */
    0x420000,0x006197,0x88e99e,0x007887,0x117997,0x006bc7,0x34e444,0x007971,
    0x88e999,0x202227,0x101196,0x889ca9,0x622227,0x009ff9,0x00e999,0x006996,
    /* p ... tilde */
    0x00e9e8,0x007971,0x00b488,0x007c3e,0x44e443,0x009997,0x0099a4,0x0099f6,
    0x009669,0x009971,0x00f24f,0x324223,0x222222,0xc4244c,0x005a00
};

static void lcd_text(uint16_t x, uint16_t y, const char *text, uint16_t fg,
                     uint16_t bg, uint8_t size) {
    if (!lcd_on || !text || x >= 320 || size < 1 || size > 4) return;
    if (size > 3) size = 3;
    unsigned width = 8 * size, count = 0;
    while (count < 255 && text[count]) ++count;
    if (count == 255 || y + width > 240) return;
    if (count > (320 - x) / width) count = (320 - x) / width;
    if (!count || count * width * width * 2 > 10240) return;
    lcd_rect(x, y, x + count * width - 1, y + width - 1, bg);
    for (unsigned i = 0; i < count; ++i) {
        unsigned char ch = (unsigned char)text[i];
        if (ch < 32 || ch > 126) continue;
        uint32_t bits = glyphs[ch - 32];
        for (unsigned j = 0; j < 24; ++j) {
            if (!(bits & (0x800000u >> j))) continue;
            unsigned u = x + i * width + (2 + j % 4) * size;
            unsigned v = y + (1 + j / 4) * size;
            lcd_rect(u, v, u + size - 1, v + size - 1, fg);
        }
    }
}

EXPORT const uint8_t *take_lcd_frame(void) {
    if (!lcd_dirty) return NULL;
    lcd_dirty = false;
    return &lcd_rgb[0][0][0];
}
