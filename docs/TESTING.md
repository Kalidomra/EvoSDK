# Tests and troubleshooting

[Overview](../README.md) · [Game guide](GUIDE.md) · [API reference](API.md)

## PicoTest on hardware

[Configure the board](PICO9918.md#configure-the-board-once) first. PicoTest
is a separate native diagnostic. The ZIP includes a ready-to-run copy in
`SD/Evo Games/PicoTest/`. To build and deploy from a source checkout, use
the SDK root and your cartridge IP.

```sh
python native.py build/PicoTest.evo -- -std=c11 -Os PicoTest.c
python evo.py run build/PicoTest.evo --ip 192.168.1.42
```

The test starts automatically and uses scratch VRAM. Press Arm to exit.
To repeat it after changing the board configuration, return to the SD
browser and launch the saved copy.

```sh
python evo.py launch "/Evo Games/PicoTest/PicoTest.evo" --ip 192.168.1.42
```

| Screen result | Interpretation |
| --- | --- |
| V9938 CHECKS PASS | R14, dirty regions, commands and CPU transfers passed. Compare the [hardware sample](PICO9918.md#hardware-results). |
| F18A I/O COMPLETE | F18A was available. The V9938 base was not detected. Check the configurator and power-cycle. |
| NO PICO API | Check firmware capabilities and board configuration. Stock hardware also shows this result. |
| TEST FAILED | Record the first failing row, both firmware versions and the Base VDP setting. Later rows may be skipped. |
| SENT | Transport accepted the settings. Check the rendered picture separately. |

For a host-only register and transfer test, run the following from the SDK
root with GCC. This uses a simulated bus and does not measure hardware speed.

```sh
gcc -std=c11 -Wall -Wextra -Werror -Iinclude tools/test_pico9918.c -o test_pico9918.exe
./test_pico9918.exe
```

## LAN deployment

Connect the PC and EvoSD to the same trusted LAN. Leave the console at the
local SD browser with no prompt open. The SDK uses HTTP on port 8765.
Use firmware with LAN launch and streamed upload support. No desktop
application or Python package installation is needed.

```sh
python evo.py run HelloEvo --ip 192.168.1.42
python evo.py upload MyGame --ip 192.168.1.42
python evo.py upload MyGame --ip 192.168.1.42 --replace
python evo.py launch MyGame --ip 192.168.1.42
python evo.py run build/Starter.evo --ip 192.168.1.42
python evo.py upload art.dat --dest "/Evo Games/MyGame/art.dat" --ip 192.168.1.42
python evo.py launch "/ColecoVision/Test.col" --ip 192.168.1.42
```

Each line is independent. Replace the example address or set
`$env:EVOSD_IP = '192.168.1.42'` in PowerShell and omit `--ip`.
Return to the browser before another transfer.

- **run** builds a named project, uploads it and requests launch. Pass an
  existing file to skip compilation. Both forms automatically replace the
  destination file, including a custom `--dest`. Check that path before running.
- **upload** stops after saving. If the destination exists, the command fails
  and preserves the file unless you specify `--replace`.
- **launch** starts the copy already on SD by project name or absolute SD path.
- Project binaries go to `/Evo Games/NAME/NAME.evo`. Prebuilt Evo files use
  their filename stem for the folder. ColecoVision .rom, .bin and .col files
  default to `/ColecoVision/`. Use `--dest` for a different absolute filename.
  Missing parent folders are created. [Flash builds](FLASH.md) transfer a
  matching `.evd` when present, then `.evx`, then `.evo`. Keep the original
  filename with `--dest`. Upload unrelated assets separately.
- Replacement applies only to the files in the build. Keep saves separate.
- Exit code zero means the SD commit or launch request was acknowledged.
  Check the TV for actual gameplay. A failure returns nonzero. If the connection
  drops after a commit or launch request, check the card or console before retrying.
  If the binary was saved, use **launch** without uploading again.

For a smoke test, run HelloEvo, verify its marker responds to input and return
to the browser. Repeat with **launch** and confirm that no build is needed.

## Development checks

| Command from the SDK root | Expected result |
| --- | --- |
| `python evo.py doctor` | Prints the path and version of Arm GCC and objcopy |
| `python native.py build/Starter.evo -- -std=c11 -Os starter.c` | Builds a standalone raw API application with its own entry point |
| `python evo.py build all` | Builds fourteen examples including RomLaunch and the FlashDemo launcher and EVX engine |
| `python evo.py preview MouseTest` | Move the crosshair, click targets and right-click to test 500 ms reads |
| `python evo.py preview InputMonitor` | Shows simulated USB mouse and keyboard events from the preview window |
| `python evo.py preview GamepadTest` | Tab selects a player, T selects USB or Bluetooth, P cycles pad types and C toggles connection. F1/F2 edit controls, F3 shows checks and F4/F5 switch displayed transports. |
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

The preview handles the helper library, player 1 controls, two simulated
pads in GamepadTest, a millisecond clock and the example's in-memory
`best.dat`. Directory calls see a small simulated SD tree under
`/Evo Emulators/RomLaunch` with `Root.bin` and `Games/Test.rom`. Both
contain four bytes starting with 42. See [RomLaunch preview modes](EMULATORS.md#try-romlaunch)
for filename, RAM and direct app tests. The LCD panel appears on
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
6. With Wi-Fi enabled, run `python evo.py run FujiNet --ip 192.168.1.42`
   using your device address. Fire requests a public page from example.com.
   Check for a nonzero byte count and DONE. Repeat, exit with Arm, and
   relaunch to check cleanup. The offline preview should say API UNAVAILABLE.
   See [FujiNet network and gateway](API.md#fujinet-network-and-gateway).
7. Launch FlashDemo with both files present. Keep power on during installation.
   Expect BANK 2 ENGINE RUNNING, a counter and a diamond that moves left and
   right. Exit with Arm and relaunch the same build. It should skip installation.
   After another flash game takes the slot, the next launch should reinstall.
8. Run [MouseTest](../examples/MouseTest/README.md) with USB and Bluetooth
   separately. Try a fast double-click in slow mode. Check the disconnect
   prompt and reconnect while the game runs.
9. In [InputMonitor](../examples/InputMonitor/README.md) press and release
   Shift+A, move the mouse and turn the wheel in both directions. Check
   each key transition and confirm the signed totals change as expected.
   With a USB hub, run the [simultaneous keyboard and mouse test](../examples/InputMonitor/README.md#test-a-wired-keyboard-and-mouse-together)
   and unplug each device in turn while the other stays active.
10. Launch [GamepadTest](../examples/GamepadTest/README.md) with two USB
    pads on a hub. Check simultaneous sticks, trigger peaks, D-pad diagonals,
    short taps and reconnects. Hold Down plus a button for the checklist.
    Add Bluetooth. Hold Right and a button for one second to switch a
    player's view between USB and Bluetooth when both are active.
11. In GamepadTest hold Up and a button for one second to edit a profile.
    Learn a stick, trigger and button, adjust deadzone and save. Reconnect
    and check the binding, the other player and the other transport.
    Load defaults and cancel to check that the saved layout survives.
    Hold raw buttons 1 and 2 on one player for two seconds to exit.

12. On config 1, run [USB Detective](../examples/USBDetective/README.md).
    Wait for the first saved report, reconnect the keyboard and press Fire.
    Check that the second report has a different filename.

13. Run the [LaunchTest and LaunchChild checklist](LAUNCH.md#console-test)
    for normal return, explicit exit, browser selection and a missing target.

14. [Install RomLaunch](EMULATORS.md#install-on-the-card). Select the same
    1–65,536 byte ROM under flags `0` and `4`. Expect `BROWSER FILE`
    and `PRELOADED ROM` respectively. Open the `.evo` directly and use
    the picker to select the same ROM. Expect `PICKED FILE`. Compare
    the displayed length and first byte across all three runs. Try a ROM
    at the platform root and another inside a subfolder. Arm exits.
    Test directory enumeration separately on a folder containing over
    256 files, an extensionless file, a subdirectory and an empty file.
    Compare the names, sizes and directory flags with the SD card.

## Common problems

| Symptom | What to check |
| --- | --- |
| Compiler missing | Set `EVO_ARM_BIN` to the folder containing both `arm-none-eabi-gcc` and `arm-none-eabi-objcopy`. On Windows the tool also searches local STM32Cube bundles. |
| Missing `tkinter` | Install Tk support for your Python installation. You can build games and run command-line tests without Tk. |
| Project already exists | Choose a new name. Project creation leaves existing files untouched. |
| Linker says APP overflowed | Move large constant assets to files or reduce static arrays. The image and static data share 448 KiB. |
| Unresolved `printf` or `malloc` | The default build is freestanding. Use the text helpers and static storage, or supply a suitable library. |
| Game exits immediately | Confirm the device supports Evo API v2. Release Arm and select the raw `.evo` file. |
| Save fails | Check free space, write protection and the [SD path capability](API.md#sd-paths). On older firmware launch from a game folder. |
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
