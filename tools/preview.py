"""Play the examples using a desktop compiler and Tk."""
import ctypes
import os
import shutil
import subprocess
import sys

from evo import COMMON, ROOT, sources

KEYS = {"Up": 1, "Right": 2, "Down": 4, "Left": 8, "space": 64}
PALETTE = ("#101526", "#000000", "#30c36b", "#72dc82", "#5666ec", "#7b8bff",
           "#cf5448", "#41e4f0", "#ff6860", "#ff9686", "#c5b342", "#ffe066",
           "#26a65b", "#cd6aca", "#b6bccd", "#ffffff")


class Game:
    def __init__(self, name, lcd="on"):
        files = sources(name)
        compiler = os.getenv("EVO_HOST_CC") or shutil.which("cc") or shutil.which("gcc")
        if not compiler:
            raise ValueError("Preview requires desktop GCC or Clang. Set EVO_HOST_CC.")
        folder = ROOT / "build" / name
        folder.mkdir(parents=True, exist_ok=True)
        suffix = {"on": "", "basic": "-basic", "off": "-off"}[lcd]
        target = folder / ("preview" + suffix + (".dll" if os.name == "nt" else ".so"))
        flags = ["-dynamiclib" if sys.platform == "darwin" else "-shared"]
        if os.name != "nt":
            flags.append("-fPIC")
        subprocess.run([compiler, *flags, "-I", ROOT / "include", *COMMON, ROOT / "tools/preview.c",
                        *files, "-o", target], check=True)
        self.lib = ctypes.CDLL(str(target))
        self.lib.video.restype = ctypes.c_void_p
        self.lib.start_game.restype = None
        self.lib.start_game.argtypes = [ctypes.c_int, ctypes.c_int]
        self.lib.take_lcd_frame.restype = ctypes.c_void_p
        self.lib.start_game(lcd != "off", lcd != "basic")
        self.ram = (ctypes.c_ubyte * 16384).from_address(self.lib.video())

    def lcd_frame(self):
        """Return RGB bytes once per changed LCD frame."""
        pixels = self.lib.take_lcd_frame()
        return ctypes.string_at(pixels, 320 * 240 * 3) if pixels else None

    def step(self, keys=0, arm=False):
        return bool(self.lib.step_game(keys, arm))

    def row(self, y):
        pos = 0x1800 + 32 * y
        return bytes(self.ram[pos:pos + 32]).decode("ascii", "replace")

    def sprites(self):
        for pos in range(0x3b00, 0x3b80, 4):
            y, x, pattern, color = self.ram[pos:pos + 4]
            if y == 0xd0:
                return
            yield x, (y + 1) & 255, pattern // 4, color & 15

    def pixels(self):
        for x, y, pattern, color in reversed(list(self.sprites())):
            if not color:
                continue
            for row in range(16):
                pos = 0x3800 + pattern * 32 + row
                bits = self.ram[pos] * 256 + self.ram[pos + 16]
                for col in range(16):
                    if bits & (0x8000 >> col) and x + col < 256 and y + row < 192:
                        yield x + col, y + row, PALETTE[color]


def play(name, lcd="on"):
    import tkinter as tk
    from tkinter import font

    game = Game(name, lcd)
    window = tk.Tk()
    window.title(f"Evo SDK    /    {name}")
    window.resizable(False, False)
    scale = 3
    displays = tk.Frame(window, bg="#202a41")
    displays.pack()
    panel = tk.Canvas(displays, width=256 * scale, height=192 * scale,
                      bg=PALETTE[0], highlightthickness=0)
    panel.pack(side="left")
    cartridge = tk.Frame(displays, bg="#202a41")
    tk.Label(cartridge, text="CARTRIDGE LCD", bg="#202a41", fg="white", pady=8).pack()
    screen = tk.Label(cartridge, borderwidth=0)
    screen.pack()
    face = font.nametofont("TkFixedFont").copy()
    face.configure(size=-19, weight="bold")
    status = tk.Label(window, text="Arrows   /   Space to fire   /   Esc to exit",
                      bg="#202a41", fg="white", pady=9)
    status.pack(fill="x")
    held = set()
    window.bind("<KeyPress>", lambda e: held.add(e.keysym))
    window.bind("<KeyRelease>", lambda e: held.discard(e.keysym))
    window.bind("<FocusOut>", lambda e: held.clear())
    window.bind("<Escape>", lambda e: window.destroy())
    last = [None]

    def redraw():
        if not game.step(sum(KEYS.get(k, 0) for k in held)):
            window.destroy()
            return
        state = (bytes(game.ram[0x1800:0x1b00]), bytes(game.ram[0x3800:0x3b80]))
        if state != last[0]:
            last[0] = state
            panel.delete("all")
            for y in range(24):
                for x, char in enumerate(game.row(y)):
                    if char != " ":
                        panel.create_text(x * 24 + 12, y * 24 + 12, text=char,
                                          font=face, fill="#e6edf9")
            for x, y, color in game.pixels():
                panel.create_rectangle(x * scale, y * scale, (x + 1) * scale,
                                       (y + 1) * scale, fill=color, outline="")
        pixels = game.lcd_frame()
        if pixels is not None:
            if not hasattr(screen, "image"):
                cartridge.pack(side="left", padx=12)
            screen.image = tk.PhotoImage(data=b"P6\n320 240\n255\n" + pixels, format="PPM")
            screen.configure(image=screen.image)
        status.configure(fg=PALETTE[11] if game.lib.divider() else PALETTE[15])
        window.after(16, redraw)

    redraw()
    window.mainloop()
