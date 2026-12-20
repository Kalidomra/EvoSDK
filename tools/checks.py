"""Run the actual C game loops against the preview's software VRAM."""
from tools.preview import Game


def run():
    if not __debug__:
        raise ValueError("Run the tests without Python optimization.")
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
