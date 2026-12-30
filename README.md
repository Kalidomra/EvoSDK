# Evo SDK

Write a game in C for the **EvoSD cartridge** on ColecoVision and Coleco ADAM.
Your game runs on the cartridge's Arm processor. The firmware handles video,
sound, controllers and storage. Games use the native `.evo` format and require
no signing key, firmware build or Z80 code.

![Text and sprites from three desktop previews](docs/examples.svg)

**Development build · Evo API v2 · MIT**

[First game](docs/GUIDE.md) · [API reference](docs/API.md) · [Changelog](docs/CHANGES.md) · [Test checklist](docs/TESTING.md) · [License](LICENSE)

## Build a launcher

Use [launch and return](docs/LAUNCH.md) to start a local SD game and
choose whether a normal exit reopens your launcher or the EvoSD browser.
Try [LaunchTest](examples/LaunchTest/main.c) with [LaunchChild](examples/LaunchChild/main.c).

## Build a ROM-driven emulator

Follow [Evo emulator folders and Emulator.cfg](docs/EMULATORS.md) to put
your `.evo` and descriptor under `/Evo Emulators/<platform>/System/`.
Select a ROM outside `System` to pass its filename or preloaded bytes.
Open the same `.evo` directly to choose a ROM in the app. The
[RomLaunch example](examples/RomLaunch/main.c) shows
[how the launch flags distinguish these cases](docs/EMULATORS.md#how-the-app-detects-a-rom).

```sh
python evo.py preview RomLaunch --launch file
python evo.py preview RomLaunch --launch ram
python evo.py preview RomLaunch --launch direct
```

## SD card access

Use [directory browsing](docs/API.md#directory-browsing) to stream every
file and subfolder on the SD card. On the cartridge, the RomLaunch picker
and directory calls require firmware with the new directory API.

On firmware with [SD-wide file access](docs/API.md#sd-paths), every native
game can read and overwrite files anywhere on the SD card without a prompt.
This includes games launched over the network. Run trusted games and back
up important files. Use `/Shared/data.bin` for a shared file or `data.bin`
for a game-relative file.

## PICO9918 graphics

For 128 KiB of VRAM, select **Base VDP → V9938L** in the PICO9918
configurator, save and power-cycle the console. The board needs the
V9938-capable firmware image. A game can choose graphics modes after boot.
It cannot change the board's configured base. On the TMS9918A base,
PicoTest skips the V9938 tests even if the F18A test succeeds.

Build [PicoTest](PicoTest.c) from the SDK root and run it from the local
SD browser. Substitute your EvoSD address.

```sh
python native.py build/PicoTest.evo -- -std=c11 -Os PicoTest.c
python evo.py run build/PicoTest.evo --ip 192.168.1.42
```

The [PICO9918 guide](docs/PICO9918.md) covers detection, R14 bank
selection, partial updates, bitmap commands and F18A graphics.
[Hardware results](docs/PICO9918.md#hardware-results) include byte
readback and timings for a 32 KiB frame and a 384-byte update.

See [SDK changes](docs/CHANGES.md) for flash builds, FujiNet and LAN deployment.

## Run an engine from the 1 MiB flash bank

Use the [two-stage flash build](docs/FLASH.md) for a larger engine. The SDK
creates a small RAM launcher and an executable flash payload. Code and
constants stay in Bank 2, leaving 444 KiB of RAM for mutable engine state.
You can also cache the first part of a large data file and stream the rest.

```sh
python evo.py new MyEngine --flash
python evo.py build MyEngine
python evo.py run MyEngine --ip 192.168.1.42
```

`run` builds and transfers the matching files together. The first launch
replaces the shared game cache. Keep power on during installation.

## Bring your own engine

The [direct I/O build](NATIVE.md) lets you own startup, timing, display,
input, sound and file handling. The same SDK includes optional game helpers,
examples and a desktop preview. Games can draw on the
[320×240 cartridge LCD](docs/API.md#cartridge-lcd) independently of the TV.

```sh
python native.py build/Starter.evo -- -std=c11 -Os starter.c
```

Replace `starter.c` with your entry point, source files and libraries.
The driver links only the application and its selected toolchain libraries.

## Play the examples

`EvoSDK.zip` includes a ready-to-copy `SD` folder. Merge its `Evo Games`
and `Evo Emulators` folders into the root of the card. Keep each game in its own folder.
Select the `.evo` file in the EvoSD browser on firmware with Evo API v2.
You can also rebuild the examples from the included source.

| Example | How to play | What to look at in the code |
| --- | --- | --- |
| [LaunchTest](examples/LaunchTest/main.c) | Select a return option with Up or Down and press Fire. | Native launch requests and missing files |
| [LaunchChild](examples/LaunchChild/main.c) | Arm returns normally. Fire calls exit_app. | A game that works unchanged with either return destination |
| [RomLaunch](examples/RomLaunch/main.c) | Select a ROM or open the app directly. Right advances, Fire opens, Left goes up. | [Launch flags, RAM, file reads and directory browsing](docs/EMULATORS.md) |
| [HelloEvo](examples/HelloEvo/main.c) | Move left or right. Press Fire to play a note. | Held input, button presses, text and a counter |
| [Star Catch](examples/StarCatch/main.c) | Press Fire. Move the net to catch falling stars. Three misses end the round. | Pixel art, collision, difficulty and `best.dat` |
| [Glow Grid](examples/GlowGrid/main.c) | Tap directions to choose a bulb. Fire toggles it and its neighbors. Turn them all off. | Six puzzles, bit masks and sprite priority |
| [LCD Meter](examples/LCDMeter/main.c) | Adjust power with Left and Right. Fire resets to 50%. | LCD text, fills and an eight-row gradient using 5 KiB |
| [LCD Canvas](examples/LCDCanvas/main.c) | Move the sun with Left and Right. Fire toggles night. | A full RGB565 framebuffer, a bitmap and a single pixel |
| [FujiNet](examples/FujiNet/main.c) | Enable Wi-Fi. Press Fire to fetch a public page. | [Network channels](docs/API.md#fujinet-network-and-gateway), status and streamed reads |
| [FlashDemo](examples/FlashDemo/main.c) | Move the diamond with Left and Right. | Flash code, a sprite stored in flash and mutable RAM state |
| [MouseTest](examples/MouseTest/README.md) | Click ten targets. Turn the wheel for speed and right-click for slow reads. | Relative motion, drag position, button transitions and connection status |
| [InputMonitor](examples/InputMonitor/README.md) | Move the mouse, hold a key and toggle each lock. Fire switches between live and 500 ms reads. | Signed totals, button edges, held keys, repeats, lock state and queue overflow |
| [USB Detective](examples/USBDetective/README.md) | Compare splitters, hubs and power supplies on config 1. Left and Right switch pages. | USB identity, power flags, packet counts, event history and numbered reports on SD |
| [GamepadTest](examples/GamepadTest/README.md) | Test two USB or Bluetooth players. Hold Up and a button for one second to map controls, Down and a button for checks. | Generic HID, Xbox, Switch Pro, PlayStation and 8BitDo. Includes stick sweeps, trigger peaks, button edges, dead zones and saved layouts. |

Use controller 1. **Fire** is the left button. **Arm** is the right button
and returns to the browser in these examples.

## Advanced example · Sonic the Hedgehog

The [SMS launcher](examples/Sonic/README.md) shows how an emulator uses
direct video, sound, file and input calls in its own frame loop. Its source
is included. Supply the external ZOT CPU core to build it and your own
Master System ROM to play. You can use the public core as supplied or
[apply the included EvoSD patch](examples/Sonic/README.md#apply-the-evosd-patch)
to reproduce [our ZOT changes](examples/Sonic/ZOT_CHANGES.md).

```sh
python evo.py build Sonic --zot ../ZOT
```

## Make your first game

1. Extract the entire SDK to a writable folder.
2. Install [Python 3.9 or newer](https://www.python.org/downloads/) and the
   [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
   for your computer. Choose the **arm-none-eabi** bare-metal target.
   Add the toolchain's `bin` directory to PATH and open a new terminal.
3. From the folder containing `evo.py`, run the following commands. Use
   `python3` on macOS or Linux if needed. There are no pip dependencies.

```sh
python evo.py doctor
python evo.py new MyGame
python evo.py build MyGame
```

4. Copy `build/MyGame/MyGame.evo` to `/Evo Games/MyGame/MyGame.evo` on
   the SD card. Launch it. You should see a movable **< EVO >** marker.
5. Change the greeting in `projects/MyGame/main.c`, save and build again.
   Copy the new file to the card. Keep the project folder when updating the SDK.

On Windows, `Create Project.bat` creates a project and `Build Examples.bat`
compiles the examples. In VS Code, open the SDK root and use **Ctrl+Shift+B**,
then enter the project name or `all`.

## Build, upload and launch over Wi-Fi

Leave EvoSD in the local SD browser on a trusted network. Use main firmware
with LAN launch support and ESP32 firmware with streamed SD uploads.
Replace the example IP with your cartridge's address.

```sh
python evo.py run MyGame --ip 192.168.1.42
```

This builds the project, creates its SD folder, saves the binary at
`/Evo Games/MyGame/MyGame.evo` and requests launch. Return to the browser
and repeat the same command after each edit. `run` automatically replaces
the previous binary and its generated flash companions. Other files stay in place.

To copy a file without launching it, use `upload`. It preserves existing
files unless you add `--replace`.

The SDK connects directly using Python 3.9+ and needs no Commander, WinFsp
or mapped drive. See [upload and launch options](docs/TESTING.md#lan-deployment)
for prebuilt games, assets and scripts.

## Try a game on your computer

The optional preview needs **desktop GCC or Clang** and Python with Tk.
Run only trusted game source. Preview compiles native code and runs it
directly on your computer. The EvoSD sandbox applies on the cartridge.

```sh
python evo.py preview StarCatch
python evo.py preview MouseTest
python evo.py preview InputMonitor
python evo.py preview GamepadTest
python evo.py preview LCDMeter
python evo.py preview LCDCanvas
python evo.py preview MyGame
python evo.py test
```

Use the arrow keys, Space for Fire and Escape to close. The preview shows
text and sprites. A second panel appears when the game draws on the LCD.
The footer flashes for sound. See [preview limits](docs/TESTING.md)
before using advanced firmware calls.

## Build all fourteen examples

```sh
python evo.py build all
```

Most outputs use `build/<name>/<name>.evo`. USB Detective uses
`build/USBDetective/USB Detective.evo`. The `.elf` beside each app is for
inspection on your computer. Copy the `.evo`, any matching `.evx` and `.evd`,
and your own game assets into the same game folder on SD.

**Distribution** — The SDK and examples use the [MIT License](LICENSE).
You may make and sell games. Include the copyright and permission notice
when distributing the SDK or substantial portions of it, including the bundled
runtime. You choose the terms for your own original game code and assets.

## Credits

Developed by Kalidomra with assistance from OpenAI Codex.
