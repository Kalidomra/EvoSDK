# Evo SDK development changes

[Overview](../README.md) | [API reference](API.md) | [Testing](TESTING.md)

## 2026-12-30 · SD browsing and emulator launch

- **SD browsing.** [`dir_open`, `dir_read` and `dir_close`](API.md#directory-browsing)
  return one filename, byte size and directory flag at a time. Apps can browse
  from the SD root without an extension filter or a 256-entry limit.
- **ROM launch.** [RomLaunch](../examples/RomLaunch/main.c) demonstrates one
  `.evo` that accepts a browser-selected ROM or opens its own picker. It uses
  preloaded bytes first when the browser supplies both a filename and data.
- **Installation.** The [emulator guide](EMULATORS.md) explains the `System`
  folder, `Emulator.cfg`, and ROMs at the platform root or in subfolders.
  Choose flag `0` to open a file by name or `4` to preload up to 64 KiB.
- **Desktop preview.** Try `python evo.py preview RomLaunch --launch file`.
  Replace `file` with `ram` or `direct` to test the other paths.

The on-device picker and directory calls require firmware with the new
directory API. Updating the SDK alone leaves the cartridge firmware unchanged.

## Native launcher support

[LaunchTest and LaunchChild](LAUNCH.md) show how to launch an SD game
and choose the EvoSD browser, current launcher or a named return app.
Check `EVO_NATIVE_LAUNCH_EVO` on the installed firmware.

## Native SD file access

Firmware with `EVO_NATIVE_SD_PATHS` allows any native game to read and write
any SD file, including from a network launch. Use [absolute SD paths](API.md#sd-paths)
for shared files. Existing relative saves keep their original locations.

## Two-player USB and Bluetooth gamepads

- [Controller support](API.md#controller-families) includes original Xbox,
  360 wired and USB receiver, One, Series X/S, Switch Pro, DualShock 4,
  DualSense, 8BitDo, Logitech F310 and generic USB HID. Bluetooth supports Classic and BLE HID.
- [`evo_read_gamepad()`](API.md#two-usb-and-bluetooth-gamepads) returns a
  cached 28-byte snapshot with transport, protocol, sticks, triggers and
  latched edges. Use `EVO_PAD_FORCE_BT` to select Bluetooth alongside USB.
- [`evo_gamepad_map()`](API.md#saving-a-mapping) reads the active or default
  layout and saves digital controls for a player and model on SD.
- [GamepadTest](../examples/GamepadTest/README.md) adds a checklist and
  control editor to the two-player live view. The desktop preview simulates
  both transports and keeps saved layouts for the preview session.

## USB diagnostics

On config 1, [USB Detective](../examples/USBDetective/README.md) uses
[USB diagnostics](API.md#usb-diagnostics) to inspect devices, hub ports,
power flags and host events. Save numbered reports to SD for comparison.

## Buffered HID input

- [Held keys, repeat and locks](API.md#held-keys-repeat-and-locks) are
  available through `evo_read_keyboard()`. USB keyboards receive lock LED
  updates. InputMonitor shows the current locks, text and repeat count.
- Config 1 can use a wired keyboard and mouse together through one USB hub.
  Try the [simultaneous input test](../examples/InputMonitor/README.md#test-a-wired-keyboard-and-mouse-together).
- Check `evo_has_hid(api)` before using the optional native v2 mouse and
  keyboard queues. See [the API guide](API.md#buffered-mouse-and-keyboard-input)
  for button transitions, signed movement and connection state.
- [MouseTest](../examples/MouseTest/README.md) and
  [InputMonitor](../examples/InputMonitor/README.md) run on EvoSD and
  in the desktop preview.

## PICO9918 and V9938L

- Native Evo API v2 adds capability checks for extended registers and
  checked writes. Existing games retain the same API table layout.
- [evo_pico9918.h](../include/evo_pico9918.h) supports 17-bit VRAM
  addresses, partial updates, commands, status reads and F18A graphics.
  Select V9938L in the board configurator and power-cycle before using R14.
- [PicoTest](TESTING.md#picotest-on-hardware) checks bank isolation,
  boundary crossings, dirty updates and command results on the console.
  See the [measured results](PICO9918.md#hardware-results).

## Flash builds

- Use [Bank 2](FLASH.md) for a native engine and read-only assets in
  the 1 MiB game cache. Start with `python evo.py new MyEngine --flash`
  or pass `--flash` to `native.py`. FlashDemo illustrates the layout.
- Keep the RAM launcher, matching EVX engine and any EVD asset file
  together. Installing another flash game replaces the shared cache.
  Keep power on during installation.

## Wi-Fi deployment

- The [standalone Python CLI](TESTING.md#lan-deployment) accepts both
  HTTP 200 and empty 204 device status responses. EvoSD Commander is
  optional. Use the local SD browser on a trusted LAN.
- Flash deployments send the asset file when present, then the engine,
  then the launcher. A failed transfer stops the launch.
- `run` replaces the previous build automatically. `upload` preserves
  existing files unless given `--replace`. Use `launch` to start a copy
  already on SD without rebuilding or transferring it again.

## Network access from games

The [FujiNet API](API.md#fujinet-network-and-gateway) provides two
network units, streamed reads and JSON queries. Check firmware support
with `evo_fn_available` and handle offline operation separately.
See the [FujiNet example](../examples/FujiNet/main.c). Use public data
only with the FujiNet HTTPS interface, which does not authenticate servers.
