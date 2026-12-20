# Tests and troubleshooting

[Overview](../README.md) · [Game guide](GUIDE.md) · [API reference](API.md)

## Development checks

| Command from the SDK root | Expected result |
| --- | --- |
| `python evo.py doctor` | Prints the path and version of Arm GCC and objcopy |
| `python native.py build/Starter.evo -- -std=c11 -Os starter.c` | Builds a standalone raw API application with its own entry point |
| `python evo.py build all` | Produces five raw binaries and verifies the ELF target, Thumb entry and binary size |
| `python evo.py build Sonic --zot ../ZOT` | Builds the separate [SMS launcher example](../examples/Sonic/README.md) using an external CPU core |
| `python evo.py test` | Runs the example C loops against simulated input and video memory, including all six puzzles |
| `python evo.py preview GlowGrid` | Opens a desktop window with the first puzzle |
| `python evo.py preview LCDCanvas` | Shows a full-screen sunset on the cartridge panel. Space switches to night. |
| `python evo.py preview LCDMeter` | Shows a 50% meter with a gradient footer. Arrows change it and Space resets it. |
| `python evo.py preview LCDMeter --lcd basic` | Draws a solid footer with stripe support unavailable |
| `python evo.py preview LCDMeter --lcd off` | Shows LCD DISABLED on the TV and keeps the meter controls working |

The host checks use a desktop C compiler and run the source as native code.
Only run them on trusted projects. Set `EVO_HOST_CC` to the path of a
native GCC or Clang executable if automatic detection fails.

The preview handles the helper library, player 1, a simulated millisecond
clock and the example's in-memory `best.dat`. The LCD panel appears on
the first draw. Its font approximates the cartridge glyphs. The TV uses a desktop font and
approximate colors. It visualizes sound with a footer flash. It does not
emulate the CPUs, firmware sandbox, hardware timing, scanline limits,
audio output or persistent storage. Unsupported callbacks are null.
Use the console for other firmware features. The preview never opens
a compiled `.evo` image. The Sonic launcher uses direct I/O and requires
its own [test procedure](../examples/Sonic/README.md#check-the-build).

## Console checklist

Test on each intended host and record the firmware version and host type.

1. Launch HelloEvo. Move both ways, hold Fire and release it. Expect one
   note and one counter increment per press. Exit with Arm.
2. Launch Star Catch from its own writable folder. Catch a star and miss
   three. The score should appear under BEST. Exit and relaunch. Confirm
   that the score survived and the folder contains `best.dat`.
3. Launch Glow Grid. Fire at the center clears the first puzzle. Release
   and press again to advance. Confirm the cursor and all bulbs stay visible.
4. With LCD enabled, check both LCD examples. Confirm the meter matches
   the TV, the gradient reaches the bottom row and the sunset changes
   to night. On basic firmware expect a solid footer and square sun.
   Disable LCD and relaunch. Both TV displays should still respond.
5. Try the firmware menu, resume play and return to the browser.
   Check the display and sound after returning.

## Common problems

| Symptom | What to check |
| --- | --- |
| Compiler missing | Set `EVO_ARM_BIN` to the folder containing both `arm-none-eabi-gcc` and `arm-none-eabi-objcopy`. On Windows the tool also searches local STM32Cube bundles. |
| Missing `tkinter` | Install Tk support for your Python installation. You can build games and run command-line tests without Tk. |
| Project already exists | Choose a new name. Project creation leaves existing files untouched. |
| Linker says APP overflowed | Move large constant assets to files or reduce static arrays. The image and static data share 448 KiB. |
| Unresolved `printf` or `malloc` | The default build is freestanding. Use the text helpers and static storage, or supply a suitable library. |
| Game exits immediately | Confirm the device supports Evo API v2. Release Arm and select the raw `.evo` file. |
| Save fails | Check that the game is inside a folder on writable media. A game in the SD card root cannot open files. |
| Preview DLL is locked | Close any running preview of the same game before rebuilding it. |

For example, in PowerShell set the path for the current terminal and check it.

```powershell
$env:EVO_ARM_BIN = 'C:\Toolchains\Arm\bin'
python evo.py doctor
```

In a POSIX shell, substitute the path to your own installation.

```sh
export EVO_ARM_BIN="$HOME/toolchains/arm/bin"
python3 evo.py doctor
```

## Rebuild the SDK

From the SDK root, run `python -m tools.package`. This runs the host tests,
builds the native starter and Arm examples, then writes `dist/EvoSDK.zip`
and prints its SHA-256 checksum. The package uses an explicit file list. Projects,
desktop libraries and ELF files are excluded. To regenerate the gallery
after editing the examples, run `python -m tools.gallery` first.
