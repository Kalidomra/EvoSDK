"""Play the examples using a desktop compiler and Tk."""
import ctypes
import os
import shutil
import subprocess
import sys

from evo import COMMON, ROOT, sources

KEYS = {"Up": 1, "Right": 2, "Down": 4, "Left": 8, "space": 64}
# Tk keysyms approximate a US keyboard. Keep the physical usage for shifted keys.
USAGES = {k: i for i, k in enumerate("abcdefghijklmnopqrstuvwxyz1234567890", 4)}
USAGES.update(zip("exclam at numbersign dollar percent asciicircum ampersand asterisk parenleft parenright".split(),
                  range(30, 40)))
USAGES.update(zip("Return Escape BackSpace Tab space minus equal bracketleft bracketright backslash".split(),
                  range(40, 50)))
USAGES.update(zip("semicolon apostrophe grave comma period slash Caps_Lock".split(), range(51, 58)))
USAGES.update(zip("underscore plus braceleft braceright bar colon quotedbl asciitilde less greater question".split(),
                  (45, 46, 47, 48, 49, 51, 52, 53, 54, 55, 56)))
USAGES.update({f"F{i}": 57 + i for i in range(1, 13)})
USAGES.update(zip("Print Scroll_Lock Pause Insert Home Prior Delete End Next Right Left Down Up Num_Lock "
                  "KP_Divide KP_Multiply KP_Subtract KP_Add KP_Enter KP_1 KP_2 KP_3 KP_4 KP_5 KP_6 KP_7 "
                  "KP_8 KP_9 KP_0 KP_Decimal".split(), range(70, 100)))
# Num Lock changes the Tk keysym but the keypad still sends the same HID usage.
USAGES.update(zip("KP_End KP_Down KP_Next KP_Left KP_Begin KP_Right KP_Home KP_Up KP_Prior "
                  "KP_Insert KP_Delete".split(), range(89, 100)))
USAGES["KP_Equal"] = 0x67
USAGES.update(zip("Control_L Shift_L Alt_L Super_L Control_R Shift_R Alt_R Super_R".split(), range(224, 232)))
USAGES.update({"Win_L": 227, "Win_R": 231, "Meta_L": 227, "Meta_R": 231})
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
        self.lib.post_key.restype = self.lib.post_mouse.restype = None
        self.lib.set_mouse_connected.restype = self.lib.set_keyboard_api.restype = None
        self.held = set()
        self.buttons = 0
        self.wheel_remainder = 0
        self.position = None
        self.lib.start_game(lcd != "off", lcd != "basic")
        self.ram = (ctypes.c_ubyte * 16384).from_address(self.lib.video())

    def lcd_frame(self):
        """Return RGB bytes once per changed LCD frame."""
        pixels = self.lib.take_lcd_frame()
        return ctypes.string_at(pixels, 320 * 240 * 3) if pixels else None

    def step(self, keys=None, arm=False):
        if keys is None:
            keys = sum(mask for key, mask in KEYS.items() if USAGES[key] in self.held)
        return bool(self.lib.step_game(keys, arm))

    def key(self, keysym, down):
        usage = USAGES.get(keysym.lower() if len(keysym) == 1 else keysym)
        if usage and (usage in self.held) != down:
            self._post_key(usage, down)

    def _post_key(self, usage, down):
        if down:
            self.held.add(usage)
        else:
            self.held.remove(usage)
        mods = sum(1 << (k - 224) for k in self.held if 224 <= k < 232)
        self.lib.post_key(usage, mods, down)

    def move(self, x, y):
        if self.position and self.position != (x, y):
            self.lib.post_mouse(x - self.position[0], y - self.position[1], 0, self.buttons)
        self.position = x, y

    def mouse_connected(self, connected):
        self.lib.set_mouse_connected(connected)
        self.buttons = self.wheel_remainder = 0
        self.position = None

    def button(self, number, down):
        if number in (4, 5) and down:  # X11 wheel
            self.scroll(1 if number == 4 else -1)
        bit = {1: 1, 2: 4, 3: 2, 8: 8, 9: 16}.get(number, 0)
        if bit and bool(self.buttons & bit) != down:
            self.buttons ^= bit
            self.lib.post_mouse(0, 0, 0, self.buttons)

    def scroll(self, delta, units=1):
        # Windows wheels can send fractions of a 120-unit detent.
        delta += self.wheel_remainder
        steps = int(delta / units)
        self.wheel_remainder = delta - steps * units
        if steps:
            self.lib.post_mouse(0, 0, steps, self.buttons)

    def release(self):
        for usage in sorted(self.held):
            self._post_key(usage, False)
        self.position = None
        self.wheel_remainder = 0
        if self.buttons:
            self.buttons = 0
            self.lib.post_mouse(0, 0, 0, 0)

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
    hint = ("Mouse over TV   /   Type keys   /   Space for speed   /   Esc to exit"
            if name == "InputMonitor" else "Arrows   /   Space to fire   /   Esc to exit")
    if name == "MouseTest":
        hint = "Left to hit   /   Right for slow reads   /   Wheel for speed   /   Esc to exit"
    status = tk.Label(window, text=hint,
                      bg="#202a41", fg="white", pady=9)
    status.pack(fill="x")
    # X11 auto-repeat emits a release/press pair with identical timestamps.
    # Discard that pair so the preview clock remains the only repeat source.
    x11 = window.tk.call("tk", "windowingsystem") == "x11"
    pending = None

    def finish_release():
        nonlocal pending
        if pending:
            game.key(pending.keysym, False)
            pending = None

    def keyboard(e):
        nonlocal pending
        down = e.type == tk.EventType.KeyPress
        if pending and down and (pending.keycode, pending.time) == (e.keycode, e.time):
            pending = None
            return
        finish_release()
        if x11 and not down:
            pending = e
            window.after_idle(finish_release)
        else:
            game.key(e.keysym, down)

    window.bind("<KeyPress>", keyboard)
    window.bind("<KeyRelease>", keyboard)
    window.bind("<FocusOut>", lambda e: game.release())
    window.bind("<Escape>", lambda e: window.destroy())

    # Local bindings only. Ignore motion outside the panel during a drag.
    def motion(e):
        if e.type == tk.EventType.Motion and 0 <= e.x < 256 * scale and 0 <= e.y < 192 * scale:
            game.move(e.x, e.y)
        else:
            game.position = None

    def wheel(e):
        if window.winfo_containing(e.x_root, e.y_root) == panel:
            game.scroll(e.delta, 120 if os.name == "nt" else 1)

    panel.bind("<Motion>", motion)
    panel.bind("<Leave>", motion)
    panel.bind("<ButtonPress>", lambda e: game.button(e.num, True))
    panel.bind("<ButtonRelease>", lambda e: game.button(e.num, False))
    window.bind("<MouseWheel>", wheel)
    last = [None]

    def redraw():
        if not game.step():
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
