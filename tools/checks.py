"""Run the actual C game loops against the preview's software VRAM."""
from tools.preview import Game


def check_lcd():
    def pixel(data, x, y):
        offset = 3 * (320 * y + x)
        return data[offset:offset + 3]

    for mode in ("on", "basic", "off"):
        meter = Game("LCDMeter", mode)
        assert meter.step() and "050%" in meter.row(9)
        first = meter.lcd_frame()
        assert meter.lcd_frame() is None
        if mode == "off":
            assert first is None and "LCD DISABLED" in meter.row(6)
        else:
            assert len(first) == 320 * 240 * 3
            assert pixel(first, 0, 0) == bytes((8, 24, 41))
            assert pixel(first, 0, 232) == pixel(first, 0, 239)
            if mode == "on":
                assert pixel(first, 0, 232) == bytes((49, 223, 239))
                assert pixel(first, 319, 239) == bytes((239, 101, 239))
            else:
                assert pixel(first, 0, 232) == pixel(first, 319, 239) == bytes((57, 239, 239))
            assert pixel(first, 134, 104) != pixel(first, 162, 104)
            assert pixel(first, 162, 104) == pixel(first, 185, 163)
            assert pixel(first, 186, 163) == pixel(first, 0, 0)
            assert bytes((255, 255, 255)) in first[62*960:86*960]
        assert meter.step(2) and "060%" in meter.row(9)
        second = meter.lcd_frame()
        if mode != "off":
            assert pixel(first, 162, 104) != pixel(second, 162, 104)
            assert first[62*960:86*960] != second[62*960:86*960]
        else:
            assert second is None
        assert meter.step(2) and meter.lcd_frame() is None
        assert meter.step(64) and meter.lcd_frame() == first
        assert not meter.step(arm=True)
    print("LCDMeter passed text, fills, stripe order, fallback, disabled mode and reset")

    for mode in ("on", "basic", "off"):
        game = Game("LCDCanvas", mode)
        assert game.step() and "SUNSET" in game.row(10)
        day = game.lcd_frame()
        assert game.step(2) and "170" in game.row(10)
        moved = game.lcd_frame()
        assert game.step(64) and "NIGHT" in game.row(10)
        night = game.lcd_frame()
        if mode == "off":
            assert day is moved is night is None
        else:
            assert day != moved != night
            assert pixel(day, 54, 165) == bytes((255, 255, 255))
            assert pixel(day, 53, 169) == bytes(3)
            assert pixel(day, 0, 0) != pixel(night, 0, 0)
            if mode == "on":
                assert pixel(day, 0, 0) == bytes((41, 20, 115))
                assert pixel(day, 319, 239) == bytes((8, 12, 24))
                assert len({pixel(day, 0, y) for y in range(0, 240, 8)}) == 30
            else:
                assert "BASIC MODE" in game.row(6)
        assert not game.step(arm=True)
    print("LCDCanvas passed full frame, blit, pixel, controls and fallback modes")


def run():
    if not __debug__:
        raise ValueError("Run the tests without Python optimization.")
    flash = Game("FlashDemo")
    assert flash.step() and "DESKTOP PREVIEW" in flash.row(3)
    assert next(flash.sprites())[0] == 120 and "0001" in flash.row(15)
    assert flash.step(2) and next(flash.sprites())[0] == 121
    assert not flash.step(arm=True)
    print("FlashDemo passed sprite, frame counter and exit in desktop preview")
    net = Game("FujiNet")
    assert net.step() and "API UNAVAILABLE" in net.row(12)
    assert net.step(64) and not net.step(arm=True)
    print("FujiNet passed offline preview and exit")
    check_lcd()
    hello = Game("HelloEvo")
    assert hello.step() and "EVO SDK" in hello.row(4)
    assert hello.step(66) and hello.row(10).index("<") == 13
    assert hello.step(64) and "0001" in hello.row(13)
    assert hello.lib.divider() == 254
    for _ in range(6):
        assert hello.step()
    assert not hello.lib.divider() and not hello.step(arm=True)
    print("HelloEvo passed movement, edge input, tone duration and exit")

    stars = Game("StarCatch")
    assert stars.step() and "FIRE TO START" in stars.row(16)
    assert stars.step(64) and list(stars.pixels())
    for _ in range(700):
        falling, net = stars.sprites()
        # Steer to one catch, then deliberately miss three times.
        target = falling[0] if "0000" in stars.row(1)[8:12] else (0 if falling[0] > 120 else 240)
        assert stars.step(2 if target > net[0] else 8 if target < net[0] else 0)
        if "FIRE TO START" in stars.row(16):
            break
    assert stars.lib.saved_score() == 1 and stars.row(1)[25:29] == "0001"
    assert stars.step(64) and stars.row(1)[8:12] == "0000"
    assert stars.row(1)[25:29] == "0001" and not stars.step(arm=True)
    print("StarCatch passed catch, misses, in-memory high score, restart and exit")

    grid = Game("GlowGrid")
    assert grid.step()

    def tap(mask):
        assert grid.step(mask) and grid.step()

    for level in range(1, 7):
        assert grid.row(3)[11] == str(level)
        lamps = list(grid.sprites())[1:]
        assert len(lamps) == 9 and list(grid.pixels())
        layout = sum((lamp[2] == 0) << i for i, lamp in enumerate(lamps))
        # Solve independently by trying all possible sets of presses.
        masks = [sum(1 << j for j in range(9)
                     if abs(i % 3 - j % 3) + abs(i // 3 - j // 3) <= 1) for i in range(9)]
        for presses in range(1, 512):
            state = layout
            for i in range(9):
                if presses & (1 << i):
                    state ^= masks[i]
            if state == 0:
                break
        assert state == 0
        x = y = 1
        for i in range(9):
            if presses & (1 << i):
                for _ in range(abs(x - i % 3)):
                    tap(2 if x < i % 3 else 8)
                for _ in range(abs(y - i // 3)):
                    tap(4 if y < i // 3 else 1)
                x, y = i % 3, i // 3
                tap(64)
        assert "LIGHTS OUT" in grid.row(18)
        tap(64)
    assert grid.row(3)[11] == "1" and not grid.step(arm=True)
    print("GlowGrid passed all six puzzles, wraparound and exit")
