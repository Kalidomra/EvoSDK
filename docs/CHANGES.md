# Evo SDK development changes

[Overview](../README.md) | [API reference](API.md) | [Testing](TESTING.md)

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
