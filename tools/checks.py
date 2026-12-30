"""Run the actual C game loops against the preview's software VRAM."""
from tools.preview import Game


def check_pad_mapping(game):
    """Check the four game-facing controller bytes separately from raw HID."""
    def expect(joy=0, key=0, joy2=0, key2=0):
        assert game.step()
        got = tuple(game.lib.controller_byte(i) for i in range(4))
        assert got == (joy, joy2, key, key2), got

    game.gamepad(0)
    game.gamepad(1)
    expect()
    for x, direction in ((13107, 0), (13108, 2), (10000, 2), (9830, 0),
                         (-13108, 8), (-10000, 8), (-9830, 0)):
        game.gamepad(0, lx=x)
        expect(direction)
    game.gamepad(0, lx=-32768, ly=32767)
    game.gamepad(0, lx=-32768, ly=32767, hat=3)
    expect(3)  # A held D-pad beats an earlier stick tap.
    game.gamepad(0, lx=-32768, ly=32767)
    expect(12)
    game.gamepad(0)
    for player in (0, 1):
        game.gamepad(player, buttons=3, hat=8)
        game.gamepad(player)
    expect(72, 64, 72, 64)
    expect()  # Taps last exactly one poll.

    for button, code in zip((4, 8, 16, 32), (2, 8, 6, 9)):
        game.gamepad(0, buttons=button | 2)
        game.gamepad(0)
        expect(key=code | 64)
        expect()
    for i, digit in enumerate((2, 8, 3, 13, 12, 1, 10, 14, 4, 5)):
        button = 1 << i if i < 6 else 0
        hat = 1 << (i - 6) if i >= 6 else 0
        game.gamepad(1, buttons=64 | button, hat=hat)
        expect(key2=digit)
        game.gamepad(1, buttons=button, hat=hat)  # Select released first.
        expect()
        game.gamepad(1)
        expect()
        game.gamepad(1, buttons=button, hat=hat)
        expect(joy2=hat | (64 if i == 0 else 0), key2=(0, 64, 2, 8, 6, 9, 0, 0, 0, 0)[i])
        game.gamepad(1)
        expect()
    game.gamepad(1, buttons=65, lx=-32768)
    game.gamepad(1, online=False)
    game.gamepad(1, buttons=1, lx=-10000)
    expect(joy2=64)  # No previous digit, shifted mask or hysteresis on reconnect.
    game.gamepad(1)
    expect()


def check_control_editor(game):
    def tick(count=1):
        for _ in range(count):
            assert game.step()

    def key(name):
        game.key(name, True)
        tick()
        game.key(name, False)
        tick()

    def move(d, times=1):
        for _ in range(times):
            game.gamepad(1, hat=d)
            tick()
            game.gamepad(1)
            tick()

    def learn(**report):
        # A held confirmation must not learn itself.
        game.gamepad(1, buttons=1)
        tick(3)
        assert "RELEASE ALL" in game.row(21)
        game.gamepad(1)
        tick()
        assert "MOVE ONE" in game.row(21)
        game.gamepad(1, **report)
        tick()
        game.gamepad(1)
        tick()

    game.gamepad(0)
    game.gamepad(1, buttons=2, hat=1)
    tick(62)
    game.gamepad(1)
    tick()
    assert "P2 CONTROLS" in game.row(1)
    learn(hat=1)
    assert "D-PAD   UP" in game.row(4)
    move(4)
    learn(lx=32000)
    assert "L STICK RIGHT" in game.row(5)
    move(4)
    learn(ry=31000)
    assert "R STICK DOWN" in game.row(6)
    move(4)
    learn(buttons=0x80000000)
    assert "BTN 32" in game.row(7)
    move(4)
    learn(rt=180)
    assert "RT TRIGGER" in game.row(8)
    move(4)
    learn(lt=140)
    assert "LT TRIGGER" in game.row(9)
    move(4, 7)
    move(2)
    assert "45%" in game.row(16)
    move(4)
    game.lib.fail_gamepad_save(1)
    key("Return")
    assert "SAVE FAILED" in game.row(21) and "P2 CONTROLS" in game.row(1)
    game.lib.fail_gamepad_save(0)
    key("Return")
    assert "P2 SAVED" in game.row(22)
    game.gamepad(1, online=False)
    tick()
    game.gamepad(1, rt=128, lt=128, lx=14000, ry=18000)
    game.gamepad(0, rt=128, lt=128, lx=14000, ry=18000)
    tick()
    assert tuple(game.lib.controller_byte(i) for i in range(4)) == (2, 68, 0, 64)
    game.gamepad(0)
    game.gamepad(1)
    tick()
    key("F2")
    assert "45%" in game.row(16)
    key("Delete")
    assert "UNBOUND" in game.row(4)
    move(1)
    key("Return")  # CANCEL
    key("F2")
    assert "D-PAD" in game.row(4)
    key("Return")
    tick(362)
    assert "TIMED OUT" in game.row(21)
    move(1, 2)
    key("Return")  # DEFAULTS only changes the draft.
    assert "40%" in game.row(16) and "AUTO" in game.row(4)
    move(1)
    key("Return")
    key("F2")
    assert "40%" in game.row(16)
    game.gamepad(1, online=False)
    tick()
    assert "EDIT CANCELED" in game.row(22)
    game.gamepad(1)
    key("F2")
    move(1, 4)
    move(8, 7)
    assert "10%" in game.row(16)
    move(4)
    key("Return")
    for x, expected in ((3300, 2), (1800, 2), (1600, 0), (0, 0)):
        game.gamepad(1, lx=x)
        tick()
        assert game.lib.controller_byte(1) == expected
    game.gamepad(1, buttons=0x8001, hat=4, rx=-30000, rt=237)
    tick(62)
    assert "INPUT CHECK" in game.row(1) and "237" in game.row(11)
    assert "--D-  F -  -" in game.row(21)
    game.gamepad(1, buttons=4)
    tick()
    assert "----  - -  1" in game.row(21)
    game.gamepad(1)
    tick()
    assert "---L" in game.row(7) and "03 DIFFERENT" in game.row(19)
    key("F3")
    assert "GAMEPAD TEST" in game.row(1)

    # Keyboard-only access to every Bluetooth family. USB stays live on P1.
    key("t")
    assert "USB +BT" in game.row(2)
    key("F4")
    for family in ("GENERIC BT", "XBOX", "PLAYSTATION", "SWITCH"):
        assert family in game.row(3) and "BT +USB" in game.row(2)
        key("F1")
        assert "BT" in game.row(2)
        if family == "XBOX":
            assert "BTN 11" in game.row(14)
        key("BackSpace")
        key("p")
    key("p")  # BT Xbox
    key("F1")
    key("Return")
    game.gamepad(0, buttons=1, protocol=12)
    tick()
    assert "SWAPPED" in game.row(21) and "BTN 01" in game.row(4) and "AUTO" in game.row(8)
    game.gamepad(0, protocol=12)
    tick()
    for _ in range(3):
        key("Up")
    key("Return")
    assert "P1 SAVED" in game.row(22)
    game.gamepad(0, buttons=1, protocol=12)
    tick()
    assert game.lib.controller_byte(0) == 1
    game.gamepad(0, buttons=2, hat=2, protocol=12)
    tick(70)
    assert "USB +BT" in game.row(2) and "GENERIC HID" in game.row(3)
    game.gamepad(0, protocol=12)
    game.gamepad(0, online=False)
    tick()
    assert "BT ON" in game.row(2)
    # Auto-selecting BT must preserve a tap between frames and disconnect edges.
    game.gamepad(0, buttons=8, protocol=12)
    game.gamepad(0, protocol=12)
    tick()
    assert "+00000008" in game.row(19) and "-00000008" in game.row(20)
    game.gamepad(0, buttons=16, protocol=12)
    tick()
    key("c")
    assert "P1 OFFLINE" in game.row(2) and "-00000010" in game.row(20)
    key("c")
    key("F1")
    assert "BTN 01" in game.row(4)
    key("BackSpace")
    key("c")
    key("t")
    assert "USB ON" in game.row(2)
    print("GamepadTest passed raw learning, checks, deadzone, SD failure, reconnect, USB/BT and player isolation")


def check_gamepads():
    game = Game("GamepadTest")

    def side(player, row):
        pos = 1 + player * 16
        return game.row(row)[pos:pos + 14].strip()

    def tap(key):
        game.key(key, True)
        game.key(key, False)

    game.lib.set_gamepad_api(0)
    assert game.step() and "GAMEPAD API UNAVAILABLE" in game.row(10)
    game.lib.set_gamepad_api(1)
    assert game.step() and game.row(2).count("USB ON") == 2
    assert game.row(3).count("GENERIC HID") == 2
    assert list(game.sprites()) == [(8, 16, 0, 7), (28, 44, 1, 7), (84, 44, 1, 7),
                                    (136, 16, 0, 11), (156, 44, 1, 11), (212, 44, 1, 11)]
    # Press and release separate buttons on each player before the same read.
    tap("1")
    tap("Up")
    tap("Tab")
    tap("8")
    tap("Right")
    assert game.step()
    for i, edges in enumerate(("00000001 U---", "00000080 -R--")):
        assert side(i, 14) == "01 > .... ...."
        assert side(i, 19) == "+" + edges and side(i, 20) == "-" + edges
    for key in ("2", "Right", "Down", "l", "e"):
        game.key(key, True)
    tap("Tab")
    for key in ("1", "a", "s", "q"):
        game.key(key, True)
    assert game.step() and "KEEP HOLDING" not in game.row(22)
    assert side(0, 9) == "L-32768 +32767" and side(1, 10) == "R+32767 +00000"
    assert side(0, 11) == "LT 255  RT 000" and side(1, 12) == "......  ======"
    assert side(1, 13).endswith("-RD-") and side(0, 13).endswith("----")
    assert side(0, 14).endswith("#... ....") and side(1, 14).endswith(".#.. ....")
    assert list(game.sprites())[1][:2] == (19, 53) and list(game.sprites())[5][:2] == (221, 44)
    tap("c")
    assert game.step() and "P1 OFFLINE" in game.row(2)
    assert side(0, 20).startswith("-00000001") and side(1, 14).endswith(".#.. ....")
    assert len(list(game.sprites())) == 4
    tap("c")
    game.release()  # Focus loss, including player 2 while player 1 is selected.
    assert game.step() and side(0, 20) == "-00000000 ----"
    assert side(1, 20) == "-00000002 -RD-"
    game.gamepad(0, buttons=0x80000000, lx=1234, ly=-2345, axes=3)
    game.gamepad(1, buttons=0x10, lt=127, rt=192)
    assert game.step() and side(0, 9) == "L+01234 -02345"
    assert side(0, 10).split() == ["R", "--", "--"] and "N/A" in side(0, 13)
    assert side(0, 17) == "25 > .... ...#" and side(0, 19) == "+80000000 ----"
    assert side(1, 11) == "LT 127  RT 192" and side(1, 12) == "===...  =====."
    check_pad_mapping(game)

    # Mix two Xbox generations, change just P2, then return to a mixed HID hub.
    tap("p")
    for key in "149g":
        game.key(key, True)
    tap("Tab")
    tap("p")
    tap("p")
    for key in "780h":
        game.key(key, True)
    assert game.step()
    assert side(0, 3) == "XBOX 360" and side(1, 3) == "XBOX ONE"
    assert side(0, 18) == "A..Y .... LS.." and side(0, 21) == "GUIDE#"
    assert side(0, 19) == "+00000509 ----"
    assert side(1, 13) == "D-PAD <>  ----" and side(1, 18) == ".... .... ..RS"
    assert side(1, 19) == "+000002C0 ----" and side(1, 21) == "GUIDE."
    game.release()
    assert game.step() and side(0, 20) == "-00000509 ----"
    tap("p")
    for key in "1234567890gh":
        game.key(key, True)
    assert game.step() and side(1, 3) == "XBOX SERIES"
    assert side(1, 18) == "ABXY LBRB LSRS" and side(1, 21) == "GUIDE#  SHARE#"
    assert side(1, 14) == "01 > #### ####" and side(1, 15) == "09 > #### ...."
    assert side(1, 19) == "+00000FFF ----" and side(1, 20) == "-00000000 ----"
    assert all(game.row(y)[15:17] == "  " for y in range(2, 22))
    game.release()
    assert game.step() and side(1, 20) == "-00000FFF ----"
    tap("g")
    tap("h")
    assert game.step() and side(1, 21) == "GUIDE.  SHARE."
    assert side(1, 19) == "+00000C00 ----" and side(1, 20) == "-00000C00 ----"
    tap("Tab")
    for family in ("XBOX ONE", "XBOX SERIES", "XBOX ORIG", "360 RADIO", "SWITCH PRO",
                   "PS4", "PS5", "8BITDO", "LOGITECH D", "GENERIC HID"):
        tap("p")
        assert game.step() and side(0, 3) == family
        if family in ("PS4", "PS5", "SWITCH PRO", "LOGITECH D"):
            game.key("F1", True)
            expected = {"LOGITECH D": "A", "SWITCH PRO": "B"}.get(family, "CROSS")
            assert game.step() and expected == game.row(8)[23:].strip()
            game.key("F1", False)
            game.key("BackSpace", True)
            assert game.step()
            game.key("BackSpace", False)
            assert game.step()
    assert game.step() and side(0, 3) == "GENERIC HID" and side(1, 3) == "XBOX SERIES"
    check_control_editor(game)
    game.gamepad(1, buttons=3, protocol=3)
    assert game.step() and "KEEP HOLDING" in game.row(22)
    game.gamepad(1, buttons=2, protocol=3)
    assert game.step() and "KEEP HOLDING" not in game.row(22)
    game.gamepad(1, buttons=3, protocol=3)
    for _ in range(120):
        assert game.step()
    assert not game.step()
    print("GamepadTest passed HID, Xbox 360/One/Series, Guide, Share, two players, axes, taps, keypad, reconnect and exit")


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


def check_rom_launch():
    def result(game, mode, label):
        assert mode in game.row(2) and label in game.row(5)
        assert "0000000004" in game.row(8) and "042" in game.row(10)
        assert not game.step(arm=True)

    for launch, mode in [(None, "BROWSER FILE"), ("ram", "PRELOADED ROM")]:
        game = Game("RomLaunch", launch=launch)
        assert game.step()
        result(game, mode, "Games/Test.rom")

    game = Game("RomLaunch", launch="direct")
    assert game.step(64) and "ROM PICKER" in game.row(2)  # Ignore launch Fire.
    assert game.step() and "Games" in game.row(8)
    assert game.step(64) and game.step() and "Test.rom" in game.row(8)
    assert game.step(8) and game.step() and "Games" in game.row(8)
    assert game.step(2) and game.step() and "Root.bin" in game.row(8)
    assert game.step(2) and game.step() and "END" in game.row(8)
    assert game.step(2) and game.step() and "Games" in game.row(8)
    assert game.step(64) and game.step() and game.step(64)
    result(game, "PICKED FILE", "Games/Test.rom")

    root = Game("RomLaunch", lcd="off", launch="direct")
    assert root.step() and root.step(2) and root.step() and root.step(64)
    result(root, "PICKED FILE", "Root.bin")
    print("RomLaunch passed file, preloaded ROM with filename, direct picker, root and nested paths")


def run():
    if not __debug__:
        raise ValueError("Run the tests without Python optimization.")
    check_rom_launch()
    launcher = Game("LaunchTest")
    assert launcher.step() and "API UNAVAILABLE" in launcher.row(15)
    assert launcher.step(4) and ">" in launcher.row(8)
    assert launcher.step(64) and not launcher.step(arm=True)
    child = Game("LaunchChild")
    assert child.step(64) and child.step() and "000002" in child.row(8)
    assert not child.step(arm=True)
    print("LaunchTest fallback and LaunchChild button release and exit passed")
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
    check_gamepads()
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
