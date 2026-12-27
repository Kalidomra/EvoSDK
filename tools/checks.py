"""Run the actual C game loops against the preview's software VRAM."""
from tools.preview import Game


def check_input():
    game = Game("InputMonitor")
    game.lib.set_keyboard_api(0)
    assert game.step() and "500 MS" in game.row(1) and "USB ON" in game.row(3)
    assert "UNAVAILABLE" in game.row(20) and "HELD  000" in game.row(19)
    game.lib.set_keyboard_api(1)
    game.move(100, 100)
    game.move(110, 70)
    game.move(115, 40)
    for _ in range(2):
        game.button(1, True)
        game.button(1, False)
    game.scroll(-60, 120)
    game.scroll(-60, 120)
    game.scroll(-2)
    game.key("Shift_L", True)
    game.key("A", True)
    game.key("A", True)  # Auto-repeat does not add a second press.
    game.key("a", False)
    game.key("Shift_L", False)
    for _ in range(29):
        assert game.step()
    assert "000000" in game.row(7) and "000000" in game.row(17)
    assert game.step()
    assert [game.row(i)[8:19].strip() for i in (4, 5, 6)] == ["+15", "-60", "-3"]
    assert "DOWN  01" in game.row(5) and "UP    01" in game.row(6)
    assert game.row(7).count("000002") == game.row(17).count("000002") == 2
    assert game.row(14).split() == ["USB", "04", "02", "DOWN"]
    assert game.row(16).split() == ["TEXT", "A"]
    assert game.row(20).split() == ["NUM", "ON", "CAPS", "OFF", "SCROLL", "OFF"]
    assert game.row(19).split() == ["HELD", "000", "MOD", "00"]
    game.key("space", True)
    game.button(3, True)
    assert game.step() and "LIVE" in game.row(1) and "HELD  02" in game.row(4)
    game.key("Shift_L", True)
    assert game.step() and "HELD  02" in game.row(4) and "DOWN  00" in game.row(5)
    assert game.row(19).split() == ["HELD", "002", "MOD", "02"]
    game.release()  # Focus loss
    assert game.step() and "UP    02" in game.row(6)
    assert game.row(12).split() == ["USB", "E1", "00", "UP"]
    assert game.row(13).split() == ["USB", "2C", "02", "UP"]
    assert game.row(19).split() == ["HELD", "000", "MOD", "00"]
    check_keyboard(game)
    for _ in range(33):
        for down in (True, False):
            game.button(1, down)
            game.key("F1", down)
    assert game.step() and "OVERFLOW YES" in game.row(8) and "OVERFLOW YES" in game.row(18)
    assert not game.step(arm=True)
    print("InputMonitor passed mouse, keyboard, locks, text, repeat, fallback, focus loss, overflow and exit")


def check_keyboard(game):
    def tap(key):
        game.key(key, True)
        game.key(key, False)

    def frames(count):
        for _ in range(count):
            assert game.step()

    def repeat(usage, total):
        assert game.row(21).split() == ["REPEAT", usage, "TOTAL", f"{total:06}"]

    tap("Return")
    tap("KP_1")
    tap("Num_Lock")
    tap("KP_End")  # Same physical key, now a navigation code.
    tap("Scroll_Lock")
    game.key("Caps_Lock", True)
    game.key("Caps_Lock", True)
    game.key("Caps_Lock", False)
    game.key("a", True)
    assert game.step() and game.row(16).split() == ["TEXT", "1A"]
    assert game.row(20).split() == ["NUM", "OFF", "CAPS", "ON", "SCROLL", "ON"]
    edges = game.row(17)
    frames(29)
    repeat("04", 0)
    frames(1)  # 500 ms since the press.
    repeat("04", 1)
    frames(5)
    repeat("04", 1)
    frames(1)  # First frame at or after the 90 ms interval.
    repeat("04", 2)
    assert game.row(17) == edges and game.row(16).split() == ["TEXT", "1AAA"]
    game.key("b", True)
    frames(10)
    repeat("05", 2)
    game.release()
    for shortcut in ("Control_L", "Alt_R", "Super_L"):
        game.key(shortcut, True)
        game.key("c", True)
        frames(35)
        repeat("00", 2)
        game.release()
    tap("BackSpace")
    assert game.step() and game.row(16).split() == ["TEXT", "1AAA"]
    game.key("x", True)
    assert game.step(64) and "500 MS" in game.row(1)
    frames(30)
    repeat("1B", 3)
    frames(30)  # All five repeats in the second half-second arrive together.
    repeat("1B", 8)
    game.key("x", False)
    assert game.step(64) and "LIVE" in game.row(1)
    repeat("00", 8)


def check_mouse_test():
    game = Game("MouseTest")

    def click(button=1):
        game.button(button, True)
        game.button(button, False)

    def aim():
        pointer, target, *_ = game.sprites()
        x, y = game.position
        game.move(x + target[0] - pointer[0], y + target[1] - pointer[1])

    game.move(0, 0)
    assert game.step() and "USB" in game.row(1) and "LIVE" in game.row(1)
    assert next(game.sprites())[:2] == (120, 80)
    # Press at the centre, then drag before the next read. The initial hit
    # belongs to the start, not the end, of that drag.
    game.button(1, True)
    game.move(28, -20)
    assert game.step() and "HITS 01/10" in game.row(3) and "L--" in game.row(3)
    assert next(game.sprites())[:2] == (148, 60)
    assert game.step() and "DOWN 0001" in game.row(18) and "UP 0000" in game.row(18)
    game.button(1, False)
    click(3)
    assert game.step() and "500 MS" in game.row(1)
    click()
    click()
    game.scroll(-1)
    for _ in range(29):
        assert game.step() and "DOWN 0001" in game.row(18)
    assert game.step() and game.row(18).split() == ["DOWN", "0003", "UP", "0003", "SPEED", "1"]
    assert "HITS 01/10" in game.row(3)
    assert game.step(64) and "LIVE" in game.row(1)
    game.move(29, -20)
    assert game.step() and next(game.sprites())[0] == 148
    game.move(30, -20)
    assert game.step() and next(game.sprites())[0] == 149
    game.scroll(1)
    assert game.step()
    for _ in range(9):
        aim()
        click()
        assert game.step()
    assert "ROUND COMPLETE" in game.row(9) and "BEST" in game.row(11)
    click()
    assert game.step() and "HITS 00/10" in game.row(3)
    for _ in range(20):
        click()
    assert game.step() and "OVERFLOW" in game.row(20)
    click(2)
    assert game.step() and "DOWN 0000" in game.row(18) and "OVERFLOW" not in game.row(20)
    game.button(1, True)
    assert game.step() and "L--" in game.row(3)
    game.mouse_connected(False)
    assert game.step() and "CONNECT" in game.row(10) and "UP 0001" in game.row(18)
    assert game.step() and "USB" not in game.row(1) and "---" in game.row(3)
    assert not list(game.sprites())
    game.mouse_connected(True)
    assert game.step() and "USB" in game.row(1) and list(game.sprites())
    assert not game.step(arm=True)
    print("MouseTest passed drag, double-click, slow reads, wheel, ten hits, overflow, reset, reconnect and exit")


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
    check_input()
    check_mouse_test()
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
