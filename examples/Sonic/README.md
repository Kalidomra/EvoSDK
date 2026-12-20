# Sonic the Hedgehog · Master System launcher

[SDK overview](../../README.md) · [ZOT changes](ZOT_CHANGES.md) · [Patch](zot-evosd.patch) · [Evo API](../../docs/API.md)

This advanced example builds the native EvoSD application that runs the
Master System version of Sonic the Hedgehog. The application's Arm code
emulates the console and sends display updates, sound and input through
the Evo API. Game code and art come from the player's separate ROM.

## Build from the SDK root

1. Install the [native build tools](../../NATIVE.md#try-the-interface).
2. Obtain [ZOT at the tested revision](https://github.com/antirez/ZOT/tree/1cb85abbbd1b5e00d9e2b7c6c2ab87b3f8c11cf3).
   Place its `z80.c`, `z80.h` and `LICENSE` together outside the SDK. The
   commands below assume that folder is called `ZOT` alongside `EvoSDK`.
3. For the EvoSD core, [apply the patch](#apply-the-evosd-patch) before
   building. To use stock ZOT, skip that step. Run the following commands
   from the extracted `EvoSDK` directory.

```sh
python evo.py doctor
python evo.py build Sonic --zot ../ZOT
```

The output is `build/Sonic/Sonic The Hedgehog.evo`. The ROM is only needed
when you play. The linker also produces an ELF and memory map for inspection.
The build copies the dependency's license beside the executable when present.
Keep the applicable SDK and ZOT notices with distributions.

[build.py](build.py) calls the same [native compiler driver](../../native.py)
you can use in your own projects. It compiles four application source files
and the external CPU core. `build all` and the desktop preview cover the three
self-contained examples. This example needs an explicit ZOT directory.

## Apply the EvoSD patch

The optional [zot-evosd.patch](zot-evosd.patch) changes only `z80.c` and
`z80.h` in the external ZOT folder. It includes ZOT's MIT notice. Start
with a clean copy of [revision 1cb85ab](https://github.com/antirez/ZOT/tree/1cb85abbbd1b5e00d9e2b7c6c2ab87b3f8c11cf3)
and keep its `LICENSE`. A downloaded source folder works without a Git
checkout. The commands require Git and assume `EvoSDK` and `ZOT` are
sibling folders. Run them from `EvoSDK`.

First check that the patch fits. A successful check produces no output.

```sh
git -C ../ZOT apply --check ../EvoSDK/examples/Sonic/zot-evosd.patch
```

If the check succeeds, apply the patch once and rebuild. The example
detects the new `io_clock` field automatically.

```sh
git -C ../ZOT apply ../EvoSDK/examples/Sonic/zot-evosd.patch
python evo.py build Sonic --zot ../ZOT
```

If the check fails, confirm the revision and folder names. To check whether
the patch is already applied, use the reverse check below. Run the second
command only when that check succeeds and you want to restore stock ZOT.

```sh
git -C ../ZOT apply --reverse --check ../EvoSDK/examples/Sonic/zot-evosd.patch
git -C ../ZOT apply --reverse ../EvoSDK/examples/Sonic/zot-evosd.patch
```

Rebuild after switching cores. See the [comparison](ZOT_CHANGES.md#verification)
for reference sizes and the differences you can expect.

## Run on EvoSD

Create the following folder on the SD card. Supply your own compatible
256 KiB Master System game image and use the exact filename below.

```text
Evo Games/
  Sonic/
    Sonic The Hedgehog.evo
    Sonic The Hedgehog (USA, Europe, Brazil) (En).sms
```

Launch the `.evo` file. The loader first opens the ROM next to the application.
The original launcher also handles firmware-assisted installation when an
appropriate sidecar exists. The SDK includes no ROM, download sidecar, game
artwork, compiled launcher or complete ZOT core. If a download error appears, check
the local folder and filename. A local ROM works without network access.

| Control | Action |
| --- | --- |
| Joystick | Direction pad |
| Left Fire | Button 1, start or jump |
| Right Fire / Arm | Button 2 |
| Keypad # | Pause and request a timing log in `sms_perf.csv` |
| MENU | Use the firmware menu or hold to return to the browser |

## Read the source

1. [evo_main.c](evo_main.c) contains `_start`. Follow the ROM load, controller
   mapping, `psg_write` callback and the checks that service audio and input
   during large display updates.
2. [sms.c](sms.c) connects the Z80 memory and port callbacks to the cartridge
   mapper, RAM and virtual display. `sms_frame` advances the guest in scanlines.
3. [video.c](video.c) converts the source picture to Graphics II tiles and
   sprite overlays. It compares each update with previously sent data and
   sends changes through the API.
4. [pacing.c](pacing.c) schedules updates. [profile.h](profile.h) sets the
   filename, presentation divisor and log name. [api_compat.h](api_compat.h)
   checks the v2 prefix the launcher needs. New applications can use the
   standard `evo_api_is_compatible` check.

## Check the build

The public core builds without modification. With Arm GCC 14.3.1 the tested
upstream revision produced **29,128 bytes**. The EvoSD fork produced
**29,960 bytes**, matching the reference launcher byte for byte. Compiler
versions and CPU cores can change those sizes. See the [test comparison and
core changes](ZOT_CHANGES.md#verification).

On hardware check that the title screen appears, Fire starts play, scrolling
follows the player, sound continues while moving, # pauses and MENU returns
to the browser. Check `sms_perf.csv` after a pause on writable storage.
Host tests do not measure console timing.

Sonic the Hedgehog belongs to Sega. The SDK license covers the example
source. Game content and the external CPU core retain their own terms.
