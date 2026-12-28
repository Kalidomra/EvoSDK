# Your first Evo game

[Overview](../README.md) · [Helper declarations](../include/evo.h) · [Firmware calls](API.md)

## Start with a moving player

Run `python evo.py new MyGame` in the SDK root. This copies the HelloEvo lesson.
To make your own game, replace `projects/MyGame/main.c` with the code below.

```c
#include "evo.h"

static int x = 15;

void game_start(void) {
    evo_text(4, 3, "MOVE TO THE STAR AND FIRE");
    evo_text(24, 11, "*");
}

bool game_frame(void) {
    if (evo_quit()) return false;
    evo_text(x, 12, " ");
    if (evo_held(JOY_WEST) && x > 0) --x;
    if (evo_held(JOY_EAST) && x < 31) ++x;
    evo_text(x, 12, "^");
    if (x == 24 && evo_pressed(JOY_FIRE)) {
        evo_text(11, 16, "YOU WIN!");
        evo_tone(190, 12);
    }
    return true;
}
```

Build with `python evo.py build MyGame`. Try `python evo.py preview MyGame`
with a desktop compiler. Move the arrow under the star and press Fire.
To add a challenge, move the star after each hit. Store its column in a
variable, erase its old position and update it with `(column + 13) % 32`.

## How the loop works

[Startup](../runtime/start.c) checks API v2 and clears uninitialized static
memory. [The runtime](../runtime/evo.c) initializes the console display and
calls `game_start` once. Before each `game_frame`, it polls the controllers
and updates the sound timer. On `true` it submits the changed rows and the
sprite list through `commit_frame`. On `false` it mutes sound and returns.

Use `evo->get_tick()` for elapsed milliseconds. Subtract two `uint32_t`
values to handle wraparound. Frame-based movement can feel different across
video standards. Avoid blocking delays inside an action game's loop.

## Drawing and input

The top left is (0, 0). Text uses **32 columns by 24 rows**. Sprites use
**256 by 192 pixels**. One text cell spans eight pixels in each direction.

| Helper | Behavior |
| --- | --- |
| `evo_clear()` | Fill the text grid with spaces. Unchanged rows cost no video transfer. |
| `evo_text(x, y, text)` | Write a zero-terminated string on one row. Text clips at the edges and persists until overwritten. Use printable ASCII. |
| `evo_number(x, y, value, digits)` | Draw up to ten digits, padding with zeros and keeping the rightmost digits. |
| `evo_held(mask)` | True while any requested direction or Fire is held on controller 1. |
| `evo_pressed(mask)` | True on a transition from released to pressed for any bit in the mask. |
| `evo_quit()` | True while controller 1's Arm button is held. |
| `evo_tone(divider, frames)` | Play on channel 0 for the given number of updates. A smaller divider raises the pitch. Valid dividers run from 1 through 1023. A new tone replaces the last one. |
| `evo_overlap(x,y,w,h,bx,by,bw,bh)` | Test two rectangles with positive dimensions. Touching edges alone do not count. |

Use `JOY_NORTH`, `JOY_SOUTH`, `JOY_WEST`, `JOY_EAST` and `JOY_FIRE`.
For a second player, use `evo->input[1]` for directions and Fire, and
`evo->input[3] & KEY_ARM` for Arm. The runtime already polls both ports.

## Make a sprite

Put the pattern at file scope, load it in `game_start` and draw it during
each `game_frame`. One bit represents one pixel. Bit 15 is the left edge.

```c
static const uint16_t diamond[16] = {
    0x0180, 0x03c0, 0x07e0, 0x0ff0, 0x1ff8, 0x3ffc, 0x7ffe, 0xffff,
    0xffff, 0x7ffe, 0x3ffc, 0x1ff8, 0x0ff0, 0x07e0, 0x03c0, 0x0180
};
// In game_start
// evo_pattern(0, diamond);
// In game_frame
// evo_sprite(0, 120, 88, 11);
```

`evo_pattern(id, rows)` accepts IDs 0 through 23. `evo_sprite(id, x, y, color)`
uses the top left pixel. Keep x in 0–240 and y in 0–176 for full visibility.
Out-of-range origins outside the screen are skipped. Color 0 is transparent,
7 is cyan, 11 is light yellow and 15 is white. Submit at most 32 sprites
per frame and plan for four on a scanline. Earlier sprites have priority.
[Glow Grid](../examples/GlowGrid/main.c) draws a cursor before the bulbs.

## Draw on the cartridge LCD

Add this to `game_start()` to display a label and an orange bar on the
cartridge. Keep important information on the TV when the LCD is disabled.

```c
if (evo_lcd_ready(evo)) {
    evo->lcd_fill_screen(0);
    evo->lcd_draw_string(16, 16, "POWER", 0xffff, 0, 2);
    evo->lcd_fill_rect(16, 44, 175, 59, evo_rgb565(255, 144, 0));
}
```

Update just the parts that change. [LCD Meter](../examples/LCDMeter/main.c)
shows how to draw a gradient in 5 KiB. [LCD Canvas](../examples/LCDCanvas/main.c)
renders every pixel from game code and adds a boat with `evo_lcd_blit`.
See the [LCD reference](API.md#cartridge-lcd) for buffer sizes and byte order.

## Save a high score

A separate folder per game helps avoid save name collisions. [Star Catch](../examples/StarCatch/main.c)
opens `best.dat` with mode `0x01` to read or `0x0a` to replace the file.
It checks the handle, transfer size and close result on write. The saved value
is a four-byte little-endian unsigned score. A failed save leaves the game
playable. For a larger game, version the file format and validate its contents
before using them. [File services](API.md#files) describes remote saves.

## Go beyond the helpers

All top-level `.c` files in a project compile together. Keep shared declarations
in local headers. This is freestanding C11. The runtime supplies `memcpy`,
`memmove`, `memset` and `memcmp`. Supply any other library routines you need.
The default build has no allocator, console streams or operating system.
Keep code, constants and static data together within **448 KiB**. Use files
for larger assets. Keep large arrays off the stack.

The checked `evo` pointer exposes the [firmware table](../include/evo_api.h).
Check feature flags before reading optional callbacks. Access devices only
through the API. The helpers own the text grid, sprite tables, channel 0
and frame submission. If you replace the display mode or stream format,
use the [direct I/O build](../NATIVE.md) with your own presentation loop.
See [the low-level reference](API.md#custom-startup) for the entry contract.
