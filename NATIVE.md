# Evo SDK · Direct I/O

Building an emulator? See [Evo emulator folders and Emulator.cfg](docs/EMULATORS.md)
for the SD layout and how to receive a browser-selected ROM.

Build an unsigned `.evo` application with your own main loop, renderer,
sound engine and dependencies. The firmware passes a pointer to the
[Evo API v2 table](include/evo_api.h) when it starts your code. You choose
when to poll input, send video, write sound and access files. The cartridge
runs the code unprivileged. Hardware access goes through firmware services.

Use `api->lcd_is_enabled()` and the other [cartridge LCD calls](docs/API.md#cartridge-lcd)
directly. Include [evo_lcd.h](include/evo_lcd.h) for pixel, bitmap, row and
framebuffer helpers. Pass your `api` pointer as the first argument. These
functions need no helper runtime, game loop or TV display initialization.

[API reference](docs/API.md) · [Minimal C program](starter.c) · [Linker script](runtime/evo.ld) · [MIT license](LICENSE)

## Try the interface

Install [Python 3.9+](https://www.python.org/downloads/) and the
[Arm GNU toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
for the bare-metal `arm-none-eabi` target. Put its `bin` directory on PATH
or set `EVO_ARM_BIN` to that directory. No Python packages are required.
From the extracted SDK directory, run

```sh
python native.py build/Starter.evo -- -std=c11 -Os starter.c
```

Use `python3` if required by your system. Copy `build/Starter.evo` to
`/Evo Games/Starter/Starter.evo` on the SD card. Launch it in the browser
on Evo API v2 firmware. Hold Fire for a tone, release to silence it and
press Arm to exit. See [SD paths](docs/API.md#sd-paths) for root and shared file access.

## Use an existing codebase

Keep the SDK beside your project and run the compiler from your own source
directory. Everything after `--` is passed as individual arguments to Arm GCC.
For example, given an entry file, renderer, library sources and headers, run

```sh
python ../EvoSDK/native.py build/MyApp.evo -- -std=gnu11 -O2 -Ivendor main.c video.c vendor/core.c
```

- Specify source files in link order. Include only the files your program needs.
  You can also pass `-D` definitions, `-I` paths, prebuilt Arm object files and
  libraries. Place static archives after the objects that reference them.
- Use paths relative to your working directory. Quote each path containing
  spaces. Use `-mfpu=fpv5-d16 -mfloat-abi=hard` if your code and libraries
  require that ABI. All linked inputs must use compatible Arm settings.
- The driver supplies the Cortex-M7 Thumb target, public include path, section
  garbage collection, `-nostartfiles`, linker script and output names.
  It links no game loop or SDK helper objects. GCC's normal library selection
  remains available. For fully freestanding builds use `-ffreestanding
  -nostdlib` and supply the memory routines and compiler support you use.
- To inspect memory use, pass `-Wl,-Map,build/MyApp.map`. The driver writes
  an ELF alongside the raw image and checks the Arm Thumb entry point.
  Keep the ELF, map and source on the development computer.
- An application using OS facilities must supply its own adapters to the
  firmware APIs. Standard desktop filesystem, graphics and audio drivers
  cannot access hardware directly from the cartridge.

## Run a native engine from Bank 2

```sh
python native.py --flash build/Engine.evo -- -std=c11 -Os starter.c
python evo.py run build/Engine.evo --ip 192.168.1.42
```

Keep your own `_start(api)`. The SDK supplies a RAM launcher and an XIP
entry stub that initializes writable data and clears BSS before calling
your entry. See [flash builds](docs/FLASH.md) for the linker map, heap,
asset streaming and native build options.

## RAM-only entry contract

Export `void _start(const EvoAPI_t *api)` in `.text.entry` or the legacy
`.text.main` section. Export exactly one entry. Include `evo_api.h`. Check
`evo_api_is_compatible(api)` before using callbacks. Clear BSS between
`__bss_start__` and `__bss_end__` before using uninitialized static objects.
The loader already copied initialized data. Return to leave the application.

The image begins at `0x24000000` and the Thumb entry is `0x24000001`.
Code, constants, initialized data, BSS and alignment share 448 KiB.
A small file can still overflow memory if it reserves large arrays.
Use [file services](docs/API.md#files) for game-relative or absolute SD paths.

## Choosing the right call

| Task | Firmware interface |
| --- | --- |
| Poll both controllers | `poll_input()` updates `input` and `prev_input`. Mask directions, fire and keypad bits. |
| Drive video directly | `vdp_write_reg` selects a register. `vdp_write` sends bytes to VRAM. |
| Send a frame | Fill `vdp_stream` and optionally `aud_stream`. Pass actual byte counts to `commit_frame`. Empty commits wait for a frame. |
| Schedule your own updates | `commit_vdp_nowait` submits a video stream without the frame wait. Transport can still take time. |
| Generate sound | Send SN76489 bytes via `psg_write` or `psg_write_run`, or use `psg_tone` and `psg_silence`. |
| Measure elapsed time | Subtract unsigned `get_tick()` values for milliseconds or `get_cycle_count()` for short intervals. |
| Read game data | Open a relative path with `file_open`. Check counts and always close the handle. |

Check feature flags before reading optional fields. Some table entries are
specific to particular firmware launch contexts. An installed firmware build
determines which extensions are available. See the [API reference](docs/API.md)
for file access, video streams, audio, expansion I/O, LCD, networking and limits.

## Native launchers

[Launch and return](docs/LAUNCH.md) covers `api->launch_evo(path)` and
`api->launch_evo_return(path, return_path)`. Save state before launching.
The firmware starts a fresh instance when returning to the caller.

## PICO9918 direct I/O

Include [evo_pico9918.h](include/evo_pico9918.h) and pass your entry
point's API pointer to `evo_pico_open`. Check `evo_pico_v9938` before
using R14 or the bitmap command engine. The board's base is selected in
the configurator. See the [setup and transfer examples](docs/PICO9918.md)
and [PicoTest source](PicoTest.c) for a complete native application.

## Use your own build system

Python is optional if you already have a build system. These commands build
the same starter directly from the SDK root with Arm GNU tools on PATH.

```sh
arm-none-eabi-gcc -mcpu=cortex-m7 -mthumb -Iinclude -ffunction-sections -fdata-sections -nostartfiles -Wl,--gc-sections -Wl,--build-id=none -T runtime/evo.ld -std=c11 -Os starter.c -o Starter.elf
arm-none-eabi-objcopy -O binary Starter.elf Starter.evo
```

Distribute your own game assets separately from the SDK. Include the
[MIT notice](LICENSE) when distributing the SDK or substantial portions
of it. Third-party dependencies retain their own terms.
