# Evo API v2 reference

[Start here](../README.md) · [Direct I/O starter](../starter.c) · [C declarations](../include/evo_api.h)

The firmware passes a pointer to `EvoAPI_t` to your entry point. After checking
compatibility, call `api->get_tick()` to read elapsed milliseconds.
The optional helper runtime names this pointer `evo`.
The sections below describe firmware services. Optional features depend on
the installed firmware and hardware. Check each capability before accessing
an extension beyond the v2 base.

## Compatibility

The v2 binary interface uses the following fields.

- `magic` must equal `EVO_API_MAGIC` (`EVO2`).
- `version` must equal `EVO_API_VERSION` (`2`).
- `struct_size` describes the original v2 base.

An application must call `evo_api_is_compatible()` before dereferencing the
table. `struct_size` remains the exact size of the original version-2 base,
`EVO_API_V2_BASE_SIZE`, preserving existing binaries' exact-size checks.
The appended live-AI callback is advertised separately by
`EVO_API_FLAG_AI_CHAT`. Call `evo_api_has_ai_chat()` before accessing it. Old firmware does not set the flag or expose that extension. Do not infer
extension availability from `sizeof(EvoAPI_t)`.

## Custom startup

The [starter](../starter.c) uses the [linker script](../runtime/evo.ld)
to build bare-metal Arm Cortex-M7 Thumb code.
The first instruction of the raw binary must be the entry to
`void _start(const EvoAPI_t *api)` at `0x24000000`. The loader uses the Thumb
bit when calling it. Clear BSS, validate the table with
`evo_api_is_compatible(api)` and return when done. Include `evo_api.h` directly.
Do not copy or reorder the table fields.

## Input

`poll_input()` updates four active-high controller bytes in `input[4]` and
preserves the previous values in `prev_input[4]`. The firmware merges both
physical joystick/keypad ports, USB and Bluetooth controllers, physical ADAM
keyboard events, and USB and Bluetooth keyboard events. To request physical ADAM
keyboard input, call `evo_enable_adam_keyboard(api)` during initialization
before the first input poll. Check the result before relying on that keyboard.

- `input[0]` / `input[1]`: Port 1 / Port 2 joystick and left fire button
  (`JOY_NORTH` bit 0, `JOY_EAST` bit 1, `JOY_SOUTH` bit 2, `JOY_WEST` bit 3,
  `JOY_FIRE` bit 6).
- `input[2]` / `input[3]`: Port 1 / Port 2 ColecoVision keypad nibble (bits 0-3)
  and right fire / arm button (`KEY_ARM` bit 6).

Text and navigation keys are read with `read_text()`, `read_key()`, and
`clear_input()`. USB, Bluetooth and enabled ADAM keyboards share these calls.
The older `bt_read_text()`, `bt_read_menu()`, and `bt_clear_text()` names are
aliases. Firmware owns all device communication.

The merged text queue (`read_text()`) reports navigation with stable byte values.
Page Up `0x01`, Page Down `0x02`, Insert `0x03`, Up `0x0e`, Down `0x0f`, Left
`0x11`, Right `0x12`, Home `0x13`, End `0x14`, and Delete `0x7f`. On ADAM,
Move/Copy, Store/Fetch, and Clear produce Page Up, Page Down, and End
respectively. Simultaneous arrow diagonals produce the matching
Home/Page Up/End/Page Down event.

`read_key()` returns byte codes for Home `0x15`, Cut `0x16`, Copy `0x17`,
Paste `0x18`, Delete `0x19`, Rename `0x1a`, End `0x1c`, New Folder `0x1d`,
F6-F9 `0x1e`-`0x21`, F1-F5 `0x22`-`0x26`, F10-F12 `0x27`-`0x29`, Shift+F1/F2
`0x80`/`0x81`, Enter `0x82`, Escape `0x83`, and Ctrl+F1..F4/Ctrl+Shift+F1..F2
`0x84`+. SmartKeys I-VI appear as F1-F6 in `read_key()`. Shift+SmartKey I and
II appear as Shift+F1 and Shift+F2. Shift+SmartKey III-VI appear as F9-F12.
During a native Evo app session, USB and Bluetooth Shift+F3-F6 emit those same F9-F12
events.

### Two USB and Bluetooth gamepads

On config 1, plug a pad into the powered OTG adapter's data port or use
one USB hub for two pads. USB pads take the first free slot. Unplugging
P1 leaves P2 in place. Pair Bluetooth pads in EvoSD before launch.
[GamepadTest](../examples/GamepadTest/README.md) shows both players,
checks travel and button presses, and edits saved mappings.

Use `evo_has_gamepad(api)` to check the native `EVO_NATIVE_GAMEPAD` feature.
The firmware collects reports asynchronously. A read returns immediately
and needs no preceding `poll_input()` or app interrupt. Player 0 is P1 and
player 1 is P2. A USB pad takes priority over the Bluetooth pad with the
same player number. Use `player | EVO_PAD_FORCE_BT` to select that Bluetooth
pad explicitly. For example, a game can read USB P1 with selector 0 and
assign Bluetooth P1 to the other player with selector `EVO_PAD_FORCE_BT`.
Check `source` before doing a second read so you do not read one pad twice.

```c
EvoGamepad_t pad;
for (uint8_t player = 0; player < EVO_GAMEPAD_COUNT; ++player) {
    if (!evo_read_gamepad(api, player, &pad)) continue;
    // player 0 is P1, player 1 is P2. Releases can arrive on disconnect.
    if (pad.pressed & EVO_PAD_A) { /* count one tap */ }
    if (!pad.connected) continue;
    if (pad.buttons & EVO_PAD_A) { /* fire while held */ }
    if (pad.dpad & EVO_PAD_UP) { /* move up */ }
}
```

A valid read returns true even when idle or disconnected. An invalid slot,
null destination or unavailable service returns false. Use the snapshot
only on success. The fields of `EvoGamepad_t` are as follows.

| Fields | Meaning |
| --- | --- |
| `connected`, `source` | Present and either `EVO_HID_USB` or `EVO_HID_BLUETOOTH` when connected. Both zero offline. |
| `protocol` | The [controller family](#controller-families) while connected. |
| `buttons`, `pressed`, `released` | Held, pressed and released button masks. HID buttons 1–32 occupy bits 0–31. Buttons 1–8 are `EVO_PAD_A`, `EVO_PAD_B`, `EVO_PAD_X`, `EVO_PAD_Y`, `EVO_PAD_LB`, `EVO_PAD_RB`, `EVO_PAD_SELECT` and `EVO_PAD_START`. Printed labels may differ. |
| `dpad`, `dpad_pressed`, `dpad_released` | Held and edge masks. `EVO_PAD_UP`, `EVO_PAD_RIGHT`, `EVO_PAD_DOWN` and `EVO_PAD_LEFT` are 1, 2, 4 and 8. Diagonals combine two bits. |
| `left_x`, `left_y`, `right_x`, `right_y` | Latest signed positions from -32768 to 32767. Right and down are positive. |
| `left_trigger`, `right_trigger` | Latest analog travel from 0 to 255. Digital triggers may appear in the button mask. |
| `axes` | Presence bits `EVO_PAD_AXIS_LX`, `EVO_PAD_AXIS_LY`, `EVO_PAD_AXIS_RX`, `EVO_PAD_AXIS_RY`, `EVO_PAD_AXIS_LT`, `EVO_PAD_AXIS_RT` and `EVO_PAD_HAT`. Missing axes read zero. |

On generic HID pads, X/Y drive the left stick. Rx/Ry drive the right stick when present, with
Z/Rz as triggers. Without Rx/Ry, Z/Rz drive the right stick. Explicit
brake/accelerator fields take priority for the triggers. A hat or discrete
D-pad reports direction bits. A directional pad wired as X/Y moves the
left stick instead.

Each read clears only the selected device's four edge masks. A quick tap sets both
press and release bits. Repeated transitions of the same kind coalesce.
Unplugging releases held controls and centers the axes. Reconnecting starts
a fresh snapshot. `clear_input()` clears pending edges for both players.

#### Controller families

| Protocol | Input layout |
| --- | --- |
| `EVO_PAD_HID` | USB HID Game Pad or Joystick. Buttons use HID usage numbers. |
| `EVO_PAD_LOGITECH_D` | Logitech Dual Action and F310 D mode (`046d:c216`). Eight-byte reports work without a report descriptor. X, A, B, Y occupy buttons 1–4. LT and RT are buttons 7 and 8 with levels 0 or 255. |
| `EVO_PAD_8BITDO` | 8BitDo USB HID, vendor `2dc8`. Uses the report descriptor. X mode and Switch emulation use their respective protocols when identified as such. |
| `EVO_PAD_SWITCH_PRO` | Wired Switch Pro or compatible `057e:2009` emulation. Includes USB startup, stick calibration when provided, and full report 0x30. |
| `EVO_PAD_PS4`, `EVO_PAD_PS5` | USB DualShock 4 and DualSense, including Edge. Sony product IDs `05c4`, `09cc`, `0ce6` and `0df2`, report 1. |
| `EVO_PAD_XBOX_ORIGINAL` | Original Xbox XID with a USB adapter. A controller containing a hub needs the OTG data port directly because the host supports one hub tier. |
| `EVO_PAD_XBOX360`, `EVO_PAD_XBOX360_WIRELESS` | Wired 360 including compatible X-mode pads, or the first two controller interfaces of a 360 USB wireless gaming receiver. A Play & Charge cable alone carries no controller input. |
| `EVO_PAD_XBOX_ONE`, `EVO_PAD_XBOX_SERIES` | Wired GIP with a USB data cable. |
| `EVO_PAD_BT_GENERIC`, `EVO_PAD_BT_XBOX`, `EVO_PAD_BT_PS`, `EVO_PAD_BT_SWITCH` | Classic or BLE HID Game Pad / Joystick using the paired slot. The detected profile is a layout hint. Actual controls depend on the device's HID reports. |

USB Switch Pro buttons 1–4 are B, A, Y, X in positional order, then
L, R, Minus, Plus, stick clicks, Home, Capture, ZL and ZR. ZL and ZR
also report trigger levels of 0 or 255. USB PlayStation buttons 1–4 are
Square, Cross, Circle and Triangle, then L1, R1, L2, R2, Share/Create,
Options, L3, R3, PS and touchpad click. DualSense adds mute on 15.
Bluetooth follows the reported HID usages even when the same model uses
a different USB layout. Use the live grid to identify each control.

#### Xbox input

Use a wired Xbox 360 controller or a USB **data** cable for Xbox One
and Series X/S. On switchable pads, the wired 360 interface is often
called XInput or X mode. One and Series use the Xbox Game Input Protocol
(GIP). The firmware handles startup and Guide acknowledgements. Both
families report the same stick orientation, triggers from 0 to 255 and
independent D-pad bits. Check `connected` before interpreting `protocol`.

| Evo button | Mask | Xbox control |
| --- | --- | --- |
| 1–4 | `EVO_PAD_A`, `EVO_PAD_B`, `EVO_PAD_X`, `EVO_PAD_Y` | A, B, X, Y |
| 5–6 | `EVO_PAD_LB`, `EVO_PAD_RB` | Left and right bumpers |
| 7–8 | `EVO_PAD_SELECT`, `EVO_PAD_START` | Back/View and Start/Menu |
| 9–10 | `EVO_PAD_LS`, `EVO_PAD_RS` | Left and right stick clicks |
| 11 | `EVO_PAD_GUIDE` | Xbox logo |
| 12 | `EVO_PAD_SHARE` | Share on the Microsoft Series X/S controller |

GamepadTest shows the detected protocol. The Series label and Share
mapping use Microsoft USB ID `045e:0b12`. Other compatible GIP devices
report the Xbox One layout. Third-party controllers may require their own
initialization. Original XID reports A/B/X/Y and White/Black as digital
buttons 1–6. Triggers stay analog. The 360 receiver reports each controller's
connection independently. Rumble, headset audio and Elite paddle extensions
are outside this input driver.

#### Digital mapping

`poll_input()` reads the controllers independently of the raw edge masks.
The default D-pad takes priority over the left stick. A stick direction
engages past 40% travel and releases at 30%. The table shows defaults
for generic USB HID, USB Xbox and USB Switch Pro.

| USB input | ColecoVision action |
| --- | --- |
| 1, 2 | Fire, Arm |
| 3, 4, 5, 6 | Keypad 1, 2, *, # |
| Hold 7 and press 1 through 6 | Keypad 1 through 6 |
| Hold 7 and press Up, Right, Down, Left | Keypad 7, 8, 9, 0 |
| 8 | In-game menu until the app reads this player's raw snapshot |

The first raw read reserves the selected device's menu action for the app
until exit. All 32 buttons remain available. The cartridge MENU button
still works. Original-mode cartridge ROMs read the physical console ports
directly.

#### Saving a mapping

Use `evo_gamepad_map()` with the same player selectors as the raw read.
It requires `EVO_NATIVE_GAMEPAD_MAP` and a connected controller.
`EVO_PAD_MAP_GET` returns the current map. `EVO_PAD_MAP_DEFAULTS` returns
a draft of the factory layout. Neither changes the live controls.
`EVO_PAD_MAP_SAVE` validates and saves the map, then applies it. Only
SAVE performs synchronous SD I/O. Call it on confirmation outside the
rendering loop. A failed save returns false and keeps the previous map.

```c
EvoGamepadMap_t map;
if (evo_gamepad_map(api, 0, EVO_PAD_MAP_GET, &map)) {
    map.bind[EVO_PAD_BIND_FIRE] = EVO_PAD_SRC_LT;
    map.deadzone = 35;
    bool saved = evo_gamepad_map(api, 0, EVO_PAD_MAP_SAVE, &map);
    if (!saved) { /* show a retry prompt */ }
}
```

Keep `vendor`, `product` and `protocol` unchanged. The firmware matches those
fields and the player number. `deadzone` is a percentage from 10 to 90.
The release point is ten percentage points lower, or half the threshold
for settings below 20%. The twelve `bind[]` entries in order are Up,
Right, Down, Left, Fire, Arm, keypad 1, 2, *, #, Select and Start.

| Binding value | Source |
| --- | --- |
| 0 | Disabled |
| 1–32 | Raw button number |
| 33–36 | D-pad Up, Right, Down, Left |
| 37–40, 41–44 | Left or right stick in the same direction order |
| 45, 46 | Left or right trigger at 128 or more |
| 47–50 | D-pad if active, otherwise left stick, in the same direction order |

Factory button numbers for the eight actions from Fire through Start
are `2 3 1 4 5 6 9 10` for PlayStation and Logitech D mode, `2 1 5 4 7 8 11 12` for USB
8BitDo, `1 2 4 5 7 8 11 12` for Bluetooth Xbox, and `1 2 3 4 5 6 9 10`
for Bluetooth Switch. Other layouts use 1 through 8.

The firmware keeps up to 12 profiles across two alternating files,
`/EvoSD System/pads0.cfg` and `pads1.cfg`. A new profile replaces the
oldest saved entry when full. Bluetooth uses EvoSD's mapped events
until a native profile is saved. Native Bluetooth profiles leave the
browser and emulator Bluetooth settings unchanged. Saving a layout
affects digital input. Raw snapshots always retain the original controls.

### Buffered mouse and keyboard input

Use `evo_has_hid(api)` to check for the native `EVO_NATIVE_HID` extension.
Firmware collects reports while you draw. No app interrupt, registration,
or preceding `poll_input()` is required. Each read immediately takes at most
one event. Drain a bounded batch before drawing the next frame.

```c
EvoMouse_t m;
for (unsigned i = 0; i < 32; ++i) {
    bool changed = evo_read_mouse(api, &m);
    if (!changed) break;
    move_pointer(m.dx, m.dy);
    scroll_by(m.wheel);
    if (m.pressed  & EVO_MOUSE_LEFT) begin_drag();
    if (m.released & EVO_MOUSE_LEFT) end_drag();
    if (!m.more) break;
}
// m.buttons and m.connected are valid even on an idle read.
```

* `dx`, `dy` and `wheel` are signed 32-bit totals. Positive values mean right,
  down and wheel up. Motion coalesces between transitions. Add every sample's
  deltas once. The next idle read returns false with zero deltas and edges.
* `buttons` holds eight button bits. `pressed` and `released` are changes
  since the last sample. Use `EVO_MOUSE_LEFT`, `RIGHT`, `MIDDLE`, `BACK` and
  `FORWARD` with the common `EVO_MOUSE_` prefix. A double-click gives four
  transitions even if it finishes within a frame.
* `connected` means at least one mouse is present. `sources` is a mask of
  `EVO_HID_USB` and `EVO_HID_BLUETOOTH`. Motion combines and held buttons
  are ORed. Disconnecting the last device holding a button releases it.
  A disconnect can carry the final motion. Read through `more` for the latest
  state. Older firmware returns false and a zeroed sample from the helper.
* `evo_read_key_event(api, &key)` takes an `EvoKeyEvent_t` and returns true
  for each key press or release. `usage` is the raw HID keyboard usage,
  `modifiers` is that source's modifier byte, `pressed` is the new level,
  and `source` identifies USB or the Bluetooth input channel. Modifiers
  generate their own usages from 0xE0 to 0xE7. For held keys use
  `api->keyboard_snapshot(keys, &mods)` when `EVO_API_FLAG_RAW_KEYBOARD`
  is present. Test bit `1u << (usage & 7)` in `uint8_t keys[32]` at
  `keys[usage >> 3]`. Text, navigation and raw events drain independently.
* The main MCU buffers 32 mouse samples and 64 raw key transitions. The
  ESP32 buffers 32 mouse transitions while the radio link is busy. On
  `overflow`, some transitions merged or dropped, or a delta reached its
  signed limit. Resync to the latest held state. `clear_input()` drops
  pending app events. Launch clears browser history from these queues.

#### Held keys, repeat and locks

Call `evo_read_keyboard(api, &state)` once per frame to sample the combined
USB and Bluetooth keyboards. It returns true even with no keys down. Older
firmware returns false and a zeroed structure. Use `evo_has_keyboard(api)`
to check for the optional native `EVO_NATIVE_KEYBOARD` extension.

```c
EvoKeyboard_t state;
if (evo_read_keyboard(api, &state)) {
    if (evo_key_held(&state, 0x51)) move_down();  // Down arrow, every frame
    if (state.locks & EVO_LOCK_CAPS) show_caps_indicator();
    if (state.repeat_usage == 0x2a && state.repeat_count)
        delete_characters(state.repeat_count);    // extra Backspace repeats
}
```

* `keys[32]` covers all 256 physical HID usages. `modifiers` mirrors byte
  28. Use `evo_key_held(&state, usage)` for continuous movement or chords.
  This snapshot is independent of key remapping, the ADAM keyboard and
  the event and text queues.
* `locks` contains `EVO_LOCK_NUM` (1), `EVO_LOCK_CAPS` (2) and
  `EVO_LOCK_SCROLL` (4). Their physical usages are 0x53, 0x39 and 0x47.
  Num starts on. Locks toggle once per press and survive input clearing
  and keyboard reconnection. Firmware sends the current state to supported
  USB keyboard LEDs. Scroll Lock is a flag for the application to interpret.
* `repeat_usage` identifies the latest held repeatable key, or zero.
  `repeat_count` counts extra repeats since the previous snapshot, up to
  255. The first repeat is due after 500 ms, then every 90 ms. Release,
  a new repeatable key, Ctrl, Alt, GUI or clearing input cancels pending
  repeats. Consume the initial press with `evo_read_key_event()`. Its queue
  contains only physical transitions, even if a key repeats for minutes.
* For a text box use `api->read_text()` alone. It already repeats printable
  characters, edit and navigation keys. Shift reverses Caps for letters.
  Num off turns keypad digits and decimal into navigation and editing keys.
  The raw HID usage stays unchanged. Command shortcuts and lock keys never
  generate repeated text.

On config 1, attach the powered OTG adapter to J4. Plug a supported USB
device, a combined HID receiver or **one USB hub** into its data port.
Connect the keyboard, mouse and gamepads to separate hub ports. Firmware
keeps polling active devices while another device connects. The SDK sees
one USB keyboard state, one USB mouse state and [two gamepads](#two-usb-and-bluetooth-gamepads).
Removing one device releases only the keys and buttons it alone held.

The host supports one full-speed hub with up to seven ports and four active
input interfaces total. Two pads, a keyboard and a mouse can run together if
each uses a single input interface. A composite device can use up to three of those
interfaces behind the hub, leaving a channel for a second device.
Nested hubs and the config 2 USBHS0 port are unsupported. The driver accepts
64-byte interrupt packets, 768-byte descriptors, keyboard arrays and NKRO
bitmaps. Boot-protocol mouse fallback provides X/Y and three buttons. Wheel
input needs a report descriptor.

Prefer full-speed peripherals on the hub. A low-speed peripheral behind a
hub can cause an STM32H743 disconnect. See [ST ES0392, section 2.25.3](https://www.st.com/resource/en/errata_sheet/dm00368411-stm32h742xig-and-stm32h743xig-device-limitations-stmicroelectronics.pdf#page=50).
Firmware attempts to rediscover the hub after a disconnect. Bluetooth requires
matching ESP32 firmware, radio power and Bluetooth enabled at launch.

Play [MouseTest](../examples/MouseTest/README.md) to check aiming, wheel
speed and quick clicks. [InputMonitor](../examples/InputMonitor/README.md)
shows raw keyboard events and mouse totals. Both examples can pause for
half a second between input reads while continuing to draw.

### USB diagnostics

On config 1, call `evo_usb_diagnostics(api, &snapshot)` with an aligned
`EvoUsbDiagnostics_t` in writable app memory. It returns false when the
`EVO_NATIVE_USB_DIAGNOSTICS` extension is unavailable. The call copies a
snapshot immediately. Polling at 10 Hz lets the host read optional identity
and string descriptors asynchronously when the control channel is idle.
No keyboard, mouse or pad events are consumed by the diagnostic API.

`snapshot.bus.device[0]` is the USB root device. Entries 1 through
`snapshot.bus.ports` correspond to one hub's physical ports. Check
`valid_id`, `status_valid` and `hub_valid` before interpreting optional data.
`power_units` gives the USB 2.0 configuration maximum in 2 mA units and
`power_good_units` gives the hub delay in 2 ms units. Port status uses
USB hub wPortStatus flags. The direct 5 V sense is at the Evo connector.
It cannot measure the splitter's downstream voltage or USB-C negotiations.

Use the unsigned change in `snapshot.bus.sequence` to find new records.
The newest record is at `(sequence - 1) % EVO_USB_EVENTS` for a nonempty
history. Changes beyond 24 events overwrite old records. See
[USB Detective](../examples/USBDetective/main.c) for the event fields,
host stage labels and a longer application-side history.

### Pause and resume

Tap MENU to pause. A one-second hold exits to the browser. The firmware
shows Resume and Exit to Browser on the console by default. It restores
the game display on resume and leaves the cartridge LCD unchanged.

To provide additional menu actions, register a short title with `draw_ingame_menu`
and `EVO_IGM_REGISTER_NATIVE`. Registered games take each released MENU
tap or dedicated Bluetooth menu request once through `menu_pressed()`.
Set `EVO_IGM_BEGIN` on the first draw, then call `poll_ingame_menu(mask)`
with the actions supported by the current page. Use `EVO_IGM_LIST` for
Up, Down, Select and Back. A custom screen can start with
`poll_ingame_menu(EVO_IGM_INPUT_BEGIN)`. Call `poll_ingame_menu(0)` on
exit to consume the closing input before returning to play.

The firmware handles switch release, keyboard, mouse, both controller
ports and the system navigation sound setting. Games restore their own
video and audio after resuming.

## FujiNet network and gateway

Native games include `evo_fujinet.h` and call `evo_fn_available(evo)` before
using the extension. It checks API v2 and the native launch setting
`EVO_NATIVE_FUJINET`. This reports firmware support even when Wi-Fi is off.
The [FujiNet example](../examples/FujiNet/main.c) streams a page one block
per game frame and handles unavailable firmware. The desktop preview is offline.

Use unit 0 or 1 for N1 or N2. The two units have independent sockets, replies,
JSON documents and working prefixes. Only one HTTP response can stream at a
time. Opening a second HTTP URL closes the first. The older TCP interface
reserves unit 1 while open. Close it before claiming unit 1 here, or call
`evo_fn_reset(evo, 1)` to release the unit to the older interface.
Exit and fault cleanup release all claimed units. Finish ESP module work
before accessing FujiNet. Calls are synchronous and can block during DNS,
connection, HTTP or JSON processing. Keep polling input between calls.

### Connections and reads

| Call | Result |
| --- | --- |
| `evo_fn_open(evo, u, url, mode, translation)` | Opens a URL. Use mode 4 for reads or 12 for sockets. Translation 0 is binary, 1 CR, 2 LF, 3 CRLF. |
| `evo_fn_status(evo, u, &s)` | Fills `EvoFnStatus` with waiting bytes, connected and error. Starts a pending HTTP GET. |
| `evo_fn_peek(evo, u, &s)` | Same fields without starting a GET. |
| `evo_fn_read(evo, u, buffer, capacity)` | Returns 1 to 1024 bytes, 0 when empty or -1 on failure. |
| `evo_fn_write(evo, u, buffer, length)` | Writes 1 to 1023 bytes in a single packet. Returns the length or -1. |
| `evo_fn_close(evo, u)` | Closes a unit and preserves its working prefix. |
| `evo_fn_reset(evo, u)` | Clears the unit including its prefix and releases ownership. |

Read queued bytes even when disconnected. A zero read can mean idle.
Check status for `EVO_FN_OK` (1), `EVO_FN_EOF` (136), `EVO_FN_GENERAL` (144),
`EVO_FN_DISCONNECTED` (207) or `EVO_FN_PARSE_ERROR` (213). For unknown HTTP
lengths waiting is an estimate. A failed write may already have reached the
peer. Do not automatically repeat it.

- TCP clients use `tcp://host:port`. Use `tcp://:port` to listen, call
  `evo_fn_accept(evo, u)` when a client is pending and
  `evo_fn_disconnect(evo, u)` to drop the client while keeping the listener.
  Use listeners only on trusted networks. Telnet URLs provide raw TCP.
- IPv4 UDP uses `udp://host:port` or `udp://:port`. Each write sends one
  datagram. Read with enough capacity to avoid truncating the datagram.
  After receiving, `evo_fn_udp_peer(evo, u, peer)` fills a 256-byte char
  array with the sender's address and port. A bound socket replies to the
  last sender unless `evo_fn_udp_destination(evo, u, "N:host:port")` sets a target.
- HTTP and HTTPS are deferred GETs. **The FujiNet compatibility client does
  not verify server certificates.** Use only public, untrusted data. Keep
  credentials and private information out of URLs and payloads. Avoid using
  responses as executable code or update packages. HTTP status codes are
  not returned by this interface. POST, custom headers and raw TLS sockets
  are unavailable.
- Set a base URL with `evo_fn_prefix(evo, u, url)` to open relative paths.
  Pass an empty string to clear it.

### Query a JSON document

Parse before reading any body bytes. The ESP parser is limited to 512 KiB
and available heap. Use small documents. Query results are text and have
no guaranteed NUL terminator. Drain a result before the next query.

```c
/* Replace the URL with a server returning {"player":{"score":42}}. */
if (evo_fn_open(evo, 0, "http://192.168.1.42/score.json", 4, 0)) {
    char score[16];
    if (evo_fn_json_parse(evo, 0) && evo_fn_json_query(evo, 0, "/player/score")) {
        int n = evo_fn_read(evo, 0, score, sizeof score - 1);
        if (n > 0) {
            score[n] = 0;
            evo_text(2, 8, score);
        }
    }
    evo_fn_close(evo, 0);
}
```

### Device packets and gateway

`evo_fn_command(evo, u, packet, size)` sends a 1 to 1024 byte binary command.
The first byte selects the operation. A negative return indicates failure.
For N1/N2 the result bits are 1 data ready, 2 connected, 4 device error,
8 client pending. Read replies using `evo_fn_read`. Use the helpers above
for ordinary operations. This is EvoSD's supported FujiNet subset.

| Command byte | Remaining bytes |
| --- | --- |
| O, W, C, S | Mode + translation + URL, write payload, close, or queue four status bytes |
| A, c, r, D | Accept, disconnect, queue UDP peer, or set UDP destination |
| comma, 0 (ASCII) | Set prefix or queue current prefix |
| M, T, L, E | Mode byte, translation byte, one or two EOL bytes, or queue error |
| 0xFC, P, Q | Parser mode 1 selects JSON, parse, query with JSON pointer |
| 0xFB | Selector 0 and flags or selector 1 and EOL byte |

Use `evo_fn_gateway(evo, packet, size, out, capacity)` for ESP gateway unit
15. It returns -1 on failure, 0 for no reply or the exact byte count.
Pass NULL and zero for commands with no reply. For example, send one byte
0xBB and provide 37 bytes for a terminated UUID. For multi-step operations,
reset with `evo_fn_reset(evo, EVO_FN_GATEWAY)` before starting a new job.
Counts are little-endian. Append packets contain opcode, 16-bit length and
data. Read packets contain opcode and 16-bit requested length (1 to 1024).

| Service | Command bytes (hex) |
| --- | --- |
| UUID / random | BB for a UUID, D3 for four random bytes |
| Base64 | D0 append, CF encode, CE size, CD read. CC append, CB decode, CA size, C9 read |
| Digest | C8 append, C7 compute and clear or C3 compute and retain input. Algorithm byte 0 MD5, 1 SHA1, 2 SHA256, 3 SHA512. C6 size or C5 read with format byte 0 binary or 1 hex. C2 clear |
| QR | BC append, BD version + error correction + zero, BE render mode and return size, BF read |

`evo_fn_time(evo, &time)` fills an `EvoFnTime` with ESP local time after clock
sync. The year is `100 * time.century + time.year`. `evo_fn_adapter(evo, &info)`
returns the cached radio flag, Wi-Fi status (3 connected, 6 disconnected)
and IP in `EvoFnAdapter`. Use `evo_fn_appkey(evo, creator, app, key, data, n, write)`
for 0 to 64 binary bytes in an app-relative file. Creator must be nonzero.
True replaces the file, false reads up to n bytes. The return is a byte count
or -1. Keep games in separate folders. AppKeys follow the normal game save
rules and are separate from the ADAM key store.

Firmware retains control of credentials, mounts, configuration and reboot.
Use the SDK filesystem for permitted TNFS/FTP launch-folder access.
This API does not emulate disk slots, printers, external buses or other
hardware peripherals.


## FujiNet TCP

Check `EVO_API_FLAG_FUJINET_TCP` before accessing the appended `tcp_open`,
`tcp_read`, `tcp_write`, and `tcp_close` callbacks. An app can open one
outgoing TCP stream through EvoSD's existing FujiNet Wi-Fi backend. Supply a
host or IP address and a nonzero port. Pass bare IPv6 addresses at this layer.
Opening another connection replaces the current stream. The sandbox closes
the stream on exit, including a fault or forced exit.

`tcp_read` accepts a writable app buffer of up to 256 bytes. It returns the
bytes received, zero when idle, or `EVO_TCP_CLOSED` / `EVO_TCP_ERROR`.
`tcp_write` takes up to 240 bytes per call and returns true on a complete
write. The stream is binary and does not translate line endings or implement
Telnet negotiation. Calls wait for the ESP command response, and dialing
can wait up to 15 seconds for the connection result.

## Video

The firmware owns all physical Z80/VDP transport. Applications use
`commit_frame()`, `commit_vdp_nowait()`, and the named `vdp_*` operations.

| Call | Contract |
| --- | --- |
| `vdp_init_text()` | Initializes Graphics II with three font banks, a 32 by 24 name table at `0x1800`, 16 by 16 sprites, patterns at `0x3800` and sprite attributes at `0x3b00`. |
| `vdp_write(address, bytes, length)` | Write one contiguous VRAM range wholly inside `0x0000` through `0x3fff`. |
| `vdp_write_checked(address, bytes, length)` | Native games must check `EVO_NATIVE_PICO_IO` before accessing this callback. Returns transport completion for a range inside one 16 KiB bank. Use [linear writes](PICO9918.md#update-only-changed-bytes) to cross banks. |
| `vdp_write_reg(reg, value)` | Set R0-R7 on every VDP. Native PICO I/O also accepts guarded six-bit register numbers for the active layer. |
| `vdp_set_write_addr(address)` | Set a VRAM write address, then use `vdp_write_data(value)` or `vdp_write_data_run(bytes, length)`. |
| `commit_frame(video_bytes, audio_bytes)` | Wait for the frame clock, then process the submitted stream lengths. Zero lengths are valid. |
| `commit_vdp_nowait(video_bytes)` | Submit video without waiting for the frame clock. The transfer itself still takes time. |

Check `vdp_stream_size` and `aud_stream_size` before filling the shared
buffers. Pass the used lengths in bytes. Submit complete records only.

`vdp_stream` is a 1024-byte application work buffer. Each VDP run has a five-byte header.

```text
0x02, addr_lo, addr_hi | 0x40, len_hi, len_lo, data...
```

Graphics-II applications can send pattern and color tiles together.

```text
0x03, count, {pattern_addr_lo, pattern_addr_hi | 0x40,
              8 pattern bytes, 8 color bytes}...
```

The firmware completes both rows of each `0x03` tile consecutively before it
starts another tile, preventing a new pattern row from being shown with stale
color data. A final chunk may use tag `0x04` with the same record layout.

Applications must not access the physical cartridge bus or VDP ports directly.

On API v2 the published `EVO_API_FLAG_ADDRESSED_TILES` and
`EVO_API_FLAG_HTTPS_ROM` share bit 3. That bit alone cannot distinguish the
two capabilities. Prefer the regular video records for portable applications.
Check the HTTPS callback as well as its flag before calling it.

For pixel output independent of the TV, see [Cartridge LCD](API.md#cartridge-lcd).

### Expansion ports

Check `evo_api_has_expansion_io(api)` before using `port_in(port)` or
`port_out(port, value)`. These callbacks are appended to the version 2 table
and advertised by `EVO_API_FLAG_EXPANSION_IO`. `port_in` returns 0–255 on
success or -1 on failure. `port_out` returns a boolean.

| Flag | Available operations |
| --- | --- |
| `EVO_API_FLAG_SGM` | EvoSD detected SGM RAM or AY hardware on ColecoVision. |
| `EVO_API_FLAG_SGM_AY` | OUT to `EVO_PORT_SGM_AY_SELECT` ($50) selects an AY sound register 0–13. OUT to `EVO_PORT_SGM_AY_WRITE` ($51) writes it, and IN from `EVO_PORT_SGM_AY_READ` ($52) reads it back. Select a register again after `psg_mute()`. |
| `EVO_API_FLAG_PICO9918` | IN and OUT on `EVO_PORT_PICO9918_DATA` ($BE) and `EVO_PORT_PICO9918_CTRL` ($BF) give access to Pico9918 graphics, VRAM, palette, and status. |

See [PICO9918 graphics](PICO9918.md) for the native capability checks,
V9938L and F18A APIs, command engine, banked reads and checked writes.
A V9938 base can be available even when F18A identification is blocked.
Use `evo_pico_open` to check both cases.

Send consecutive low and high control bytes to $BF. EvoSD buffers the first
byte and writes the complete pair together. Reading $BF discards an unfinished
pair. Check both OUT results before using the data port. Restore status
register 0 before using frame or resident audio/video services.

The AY general-purpose pins stay in input mode. The firmware retains control
of SGM memory mapping ($53 and $7F), physical VDP interrupts, the Pico9918
GPU, and its persistent configuration and flash. Use the ordinary VDP and
SN76489 APIs on hosts without these expansions.

## Audio

The firmware owns physical PSG output. Applications use `psg_write()`,
`psg_write_run()`, `psg_tone()`, `psg_silence()`, `psg_mute()`,
`audio_beep()`, or `audio_play_sequence()`.

`EVO_API_FLAG_PCM_STREAM` advertises live PCM playback. On firmware with this
flag, `audio_submit_pcm_s8()` submits up to `EVO_AUDIO_PCM_MAX_SAMPLES` (315) signed 8-bit
mono samples at `EVO_AUDIO_PCM_RATE` Hz. A return value of `false` means the
previous block is still playing and the caller must retry the same block. The
firmware converts each sample to a 6-bit level and drives the physical SN76489
through the cartridge port by combining all three tone-channel attenuators.
The resident Z80 plays each accepted block while the application can render its
next block. Video and controller operations that need the physical Z80 may
wait for block completion. Keep those operations infrequent during streaming.
PCM playback uses all three PSG tone channels.

`EVO_API_FLAG_ARCADE_PCM` advertises the timed SN76489 stream on ColecoVision and ADAM.
`arcade_pcm_queue(volume, tiles, tile_count)` copies exactly 100 triples of
volume latches. Each triple must contain one of `0x9n`, `0xBn`, and `0xDn`,
in the order the app wants them written. An optional array of up to 99
`EvoArcadePcmTile_t` records updates Graphics II patterns at tile indices 0
through 767. Configure the tile map and colors and terminate the sprite list
before starting the stream.

Supply two packets to start continuous playback. A return of
`EVO_ARCADE_PCM_QUEUED` transfers a copy to the firmware. Retry the same packet
on `EVO_ARCADE_PCM_BUSY`. `EVO_ARCADE_PCM_ERROR` reports a rejected packet or
unavailable transport. Input polling can use the controller sample in the
stream. Call `arcade_pcm_stop()` to drain and mute explicitly. Services that
need the Z80 ports or firmware workspace also stop the stream. Queue two more
packets to resume.

`EVO_API_FLAG_PARROT_LIST` advertises `parrot_list_queue(list, size, cadence)`
on ColecoVision and ADAM. It accepts a Parrot `gbkernel.asm` two-section command list of
up to `EVO_PARROT_LIST_MAX` bytes. Choose `EVO_PARROT_CADENCE_STANDARD`,
`EVO_PARROT_CADENCE_ARCADE`, or `EVO_PARROT_CADENCE_ARCADE_PAD2` to match the
source kernel. The firmware copies the list, checks the command lengths and
timing bounds, and clears the VDP NMI-enable bit. It syncs ordinary display
lists to VBlank and splices continuous audio lists at the requested cadence.
The call uses the same queue results, two-packet prefill and stop function as
`arcade_pcm_queue()`.

ColecoVision and ADAM use the same controller scan and three controller reports.
On ADAM, a separate fourth report carries a completed physical keyboard
read in PCM padding or at the end of a list. The keyboard never blocks
playback. Call `poll_input()` each frame to consume queued keys.
Arrows, fire, keypad and text use the same mapping as other native Evo games.
The firmware preserves the keyboard request when playback stops.

`aud_stream` is a 1024-byte SN76489 command buffer consumed by
`commit_frame()`. For `commit_frame()` audio timelines (up to
`EVO_AUDIO_TIMELINE_MAX` = 240 bytes), byte 0 is the number of VBlank states,
and each state is `{psg_byte_count, raw SN76489 bytes...}`. `evo_api.h` provides
`SN_TONE_LATCH(ch, N)`, `SN_TONE_DATA(N)`, `SN_VOL(ch, v)`, and
`SN_SILENT(ch)` helpers.

`audio_play_sequence(steps, count)` plays up to 512 `EvoPsgStep_t` entries
(`divider` 1-1023, `duration_ticks > 0`, total ticks `<= 1,200,000`). The
firmware guarantees a final PSG mute while the safe app transport is still
active whenever an app returns.

## Directory browsing

Native apps and descriptor-based emulators can enumerate the local SD card
from `/`. These three calls require firmware with the directory API.
There is one cursor per app. Opening another directory requires closing
the current one first. The firmware closes it automatically on app exit.

| Call | Result |
| --- | --- |
| `api->dir_open("/Games")` | True on success. Use an absolute SD path of up to 1,023 bytes plus NUL. |
| `api->dir_read(&entry)` | `EVO_DIR_ENTRY` (1), `EVO_DIR_END` (0), or `EVO_DIR_ERROR` (-1). Only use the entry on 1. |
| `api->dir_close()` | True if the open directory closed successfully. Close after end, error or early exit. |

`EvoDirEntry_t` contains `name[256]` (NUL-terminated basename), `size`
(unsigned 32-bit byte count, zero for directories) and `is_dir` (1 or 0).
Use `is_dir` to distinguish folders from empty files. FatFs returns names
in its configured OEM encoding and may supply a short FAT alias. Keep the
returned bytes when building a child path. The root already ends in `/`.

```c
bool list_sd(const EvoAPI_t *api, const char *path,
             void (*visit)(const EvoDirEntry_t *)) {
    EvoDirEntry_t entry;
    if (!api->dir_open(path)) return false;
    int32_t result;
    while ((result = api->dir_read(&entry)) == EVO_DIR_ENTRY) {
        visit(&entry); /* Copy any names you want to keep. */
    }
    return api->dir_close() && result == EVO_DIR_END;
}
```

Entries arrive in SD directory order, one per call, with no extension
filter or 256-entry cap. For a paged browser, pause reading between pages
and resume from the same cursor. Close before entering a subfolder.
The earlier `file_list_launch` call still has its own filter and limits.
File operations keep their existing path lengths and access rules.

## Launch an emulator from a ROM

The same `.evo` can start with a browser-selected ROM or open its own
picker. Read `api->flags` in this order, as shown in
[RomLaunch](../examples/RomLaunch/main.c).

1. `api->flags & EVO_API_FLAG_LAUNCH_ROM` means the ROM is in RAM. Use
   `api->launch_rom` and `api->launch_rom_size`. The media flag can also
   be set, so give the bytes priority over the filename.
2. Otherwise, `api->flags & EVO_API_FLAG_LAUNCH_MEDIA` means the browser
   supplied a path. Use `api->file_open(api->launch_media, 0x01)`. A ROM
   at the platform root gives `Test.rom`. A nested ROM gives `Games/Test.rom`.
3. With neither flag there is no selected ROM. A standalone launch can use
   the [directory API](#directory-browsing) to offer a picker. A platform
   with Power On enabled can instead boot without media.

See [both launch methods](EMULATORS.md#how-the-app-detects-a-rom) for
SD layout, `Emulator.cfg` values, C code and desktop preview commands.

## Files

The API supports up to `EVO_API_MAX_FILES` (16) logical handles through
`file_open()`, `file_close()`, `file_read()`, `file_write()`, `file_seek()`, and
`file_size()`.

With `EVO_API_FLAG_LAUNCH_LIST`, `file_list_launch(extension, names, count, stride)`
lists immediate files in the actual launch folder with a case-insensitive
extension such as `.sid`. Pass space for `count * stride` bytes. The callback
returns the number of NUL-terminated names placed in fixed-size slots, or
`-1` on error. Both count and stride are bounded by the corresponding
`EVO_API_LIST_MAX_*` constants. Listings cover SD, TNFS, and FTP launch
folders. With `EVO_NATIVE_SD_PATHS`, a filter may include an SD folder.
For example, `"/Music/.sid"` lists matching filenames directly under
`/Music`, and `"/.dat"` selects the SD root. Join the returned name to
the same folder before opening it. The extension including its dot must
fit in `EVO_API_LIST_EXT_CAP` with its NUL terminator.

`file_open(path, mode)` uses FatFs `FA_*` mode flags (masked by `0x3f`):
`FA_READ` (`0x01`), `FA_WRITE` (`0x02`), `FA_OPEN_EXISTING` (`0x00`),
`FA_CREATE_NEW` (`0x04`), `FA_CREATE_ALWAYS` (`0x08`), `FA_OPEN_ALWAYS`
(`0x10`), and `FA_OPEN_APPEND` (`0x30`).

OR `EVO_FILE_LAUNCH_STORAGE` (`0x40`) into the mode to explicitly select the
app's actual launch directory instead of its SD save overlay. For a TNFS/FTP
app this permits network reads/writes beside the `.evo`. For a local app it
uses the normal local directory. The modifier is removed before passing the
mode to FatFs or the remote backend. For a network launch, use this modifier
only with relative package paths. Omit it to open an absolute SD path. This option requires firmware with
launch-storage support. Older firmware rejects the mode rather than writing
to a different destination.

`EVO_FILE_SIBLING_SAVE` (`0x80`) and `EVO_API_FLAG_SIBLING_SAVE` expose
the two NES checkpoint slots for local apps launched from a folder under
`/Evo Games`. Supply an eight-digit lowercase hexadecimal ROM ID and
`.sv0` or `.sv1`, using read or create-always write mode. The firmware
places the file in the parent directory's `SAVES` folder and prefixes its
name with the launch folder. Pass the slot name without path separators.

### SD paths

With `EVO_NATIVE_SD_PATHS`, any native game can read and write files across
the SD card, including games launched over TNFS or FTP. There is no per-game
prompt. Run only trusted games. They can overwrite other games' saves,
configuration and update files. Keep backups.

| Path | Destination |
| --- | --- |
| `save.dat` | Beside a local game, including a game at the SD root. Network games retain the save overlay below. |
| `../Shared/map.dat` | A sibling folder of a local game |
| `/Media/map.dat` | The SD card's Media folder from any native launch |
| `/save.dat` | The SD root from any native launch |

Check the native launch capability before relying on cross-folder paths.

```c
if (evo_api_is_compatible(api) &&
    (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
    (api->launch_settings & EVO_NATIVE_SD_PATHS)) {
    void *file = api->file_open("/Shared/map.dat", 0x01);
    if (file) {
        /* Read the data and check the returned byte count. */
        api->file_close(file);
    }
}
```

Local SD paths accept `.` and `..` directory components within the volume.
Use a leading slash for the SD root. Drive prefixes, attempts to go above
root, empty components and control characters are rejected. Both the input
and resolved SD path must fit in 255 bytes plus the terminator. Creation
modes can create missing parent directories. Older firmware requires a
game folder and relative paths below that folder.

### Remote package paths

Relative TNFS and FTP package paths stay inside the game's launch directory
on the selected mount. They cannot contain parent or dot components.
An explicit absolute SD path bypasses the save overlay.

For ordinary relative paths, TNFS and FTP packages use an SD overlay. Every
read first checks `/Evo Games/Remote Saves/<Game name>/<requested path>` on the SD card and
then falls back to the game's remote launch directory. Every write goes
only to that SD overlay unless `EVO_FILE_LAUNCH_STORAGE` was explicitly set.
The game name is the sanitized `.evo` filename
without its extension. Thus `Ultima4.evo` stores `SAVE1/PARTY.SAV` at
`/Evo Games/Remote Saves/Ultima4/SAVE1/PARTY.SAV`. Evo Games use the same relative paths and do
not need to know whether they were launched from TNFS, FTP, or local storage.

- SD and TNFS handles can be interleaved and repositioned.
- FTP package read handles are reopened and advanced when switching handles.
- TNFS/FTP-launched application writes use ordinary interleavable SD handles
  in the application-specific overlay folder.

All handles are closed by firmware when an app returns.

`file_last_error()` returns the stable `EVO_FILE_ERROR_*` reason for the most
recent file operation. Each new file operation clears it first. A short read
at normal end-of-file therefore leaves `EVO_FILE_ERROR_NONE`, while failed or
short writes report the underlying SD/TNFS/FTP reason.

## Timing and lifecycle

`get_tick()` and `delay_ms()` (clamped to 5000 ms per call) provide millisecond
timing. `get_cycle_count()` provides the read-only 32-bit 480 MHz monotonic
cycle counter for short, precise intervals. It wraps about every 8.95 seconds. Compute elapsed time with unsigned subtraction. Use `get_tick()` for longer
intervals and never access Cortex-M debug/system registers directly.

`exit_app()` terminates the unprivileged application cleanly through the sandbox
with `EVO_APP_RESULT_OK`, muting audio and closing open files. A normal exit
relaunches a requested return app once or opens the EvoSD browser.

### Launch another native app

Check `evo_api_has_launch_evo(api)` before reading the optional callbacks.
`api->launch_evo(path)` selects the browser on exit. Use
`api->launch_evo_return(path, "")` to relaunch the caller or supply a
second absolute .evo path. Success replaces the caller immediately.
See [launch and return](LAUNCH.md) for validation, lifecycle and examples.

`vdp_nmi_sync()` waits on the virtual VDP NMI clock. Normal frame publication
should use `commit_frame()`.

## Application flash / asset cache

The [flash build guide](FLASH.md) covers automatic launcher generation,
engine linking, cache installation and split flash/SD reads. Use the
callbacks below directly only when providing your own launcher.

Bank 2 (`0x08100000`) is a firmware-managed 1 MiB single-slot application
payload. The final 256 bytes are firmware metadata and an atomic commit, so an
app may install at most `EVO_ASSET_CACHE_CAPACITY` (1,048,320) bytes.

`asset_cache_install()` consumes an already-open read-only application file and
a 32-byte expected SHA-256. Firmware hashes the whole source before erasing,
programs only Bank 2, verifies every flashword and the final payload hash, then
writes the commit last. An interrupted install is invalid. Only one install
attempt is accepted per app launch. Reinstalling the exact already-committed
owner/payload succeeds without another erase cycle.

The slot is bound to the SHA-256 of the exact `.evo` image that installed it.
`asset_cache_info()` returns `VALID|EXECUTABLE`, the payload size/hash, and the
fixed pointer only to that same app image. Other applications see an empty
slot. The owner sees the payload read-only and executable. Writable SVC output
pointers remain AXI-only. This supports XIP code/constant tables and large game
assets without giving the app access to the main firmware bank or flash
controller.

Internal flash has finite erase endurance. Apps should query the slot and skip
installation when its hash is already correct. Firmware also limits attempts
per launch. Keep the authoritative copy of user data elsewhere.

## Cartridge LCD

The cartridge has a separate **320 × 240** landscape drawing surface.
Games can set every pixel. The origin is the upper left. X increases
to the right and Y increases downward. LCD writes take effect directly,
independent of the TV, VDP stream and `commit_frame`. Check availability
before drawing and keep gameplay usable when the user disables the LCD.
Firmware owns panel setup, power, backlight and the SPI bus. The API has
no pixel readback or atomic page flip.

### Basic drawing

These are the five function pointers in [EvoAPI_t](../include/evo_api.h).
Call them through `api->` in your own entry point or `evo->` in a helper game.

| Callback | Behavior |
| --- | --- |
| `lcd_is_enabled()` | Returns whether the game can use the display. |
| `lcd_fill_screen(color)` | Fills all 76,800 pixels with one RGB565 value. |
| `lcd_fill_rect(x0, y0, x1, y1, color)` | Includes both endpoints. Use `x0 <= x1 < 320` and `y0 <= y1 < 240`. Equal endpoints draw one pixel. |
| `lcd_draw_string(x, y, str, fg, bg, size)` | Draws one opaque line. Use printable ASCII, NUL terminated, with up to 254 bytes before the NUL. |
| `lcd_write_stripe(y, pixels)` | Optional. Writes 320 × 8 pixels starting at row `y` (0–232). Requires `EVO_API_FLAG_LCD_STRIPE` and a valid callback. |

Text cells are 8 × 8, 16 × 16 or 24 × 24 at sizes 1, 2 or 3. The current
driver renders size 4 as size 3. It fits whole cells up to the right edge
and skips a line that extends below the display. Limit each size-3 call to
eight characters so the line fits the driver's 10 KiB drawing buffer.

### Game-owned pixels

[evo_lcd.h](../include/evo_lcd.h) is header-only and included by `evo.h`.
Pass a compatible `EvoAPI_t` pointer first. No helper runtime is required.
`evo_lcd_ready(api)` checks availability and the basic callbacks.
`evo_lcd_has_stripes(api)` checks only the optional capability.

```c
#include "evo_lcd.h"

void draw_status(const EvoAPI_t *api) {
    if (!evo_lcd_ready(api)) return;
    api->lcd_fill_screen(0);
    api->lcd_draw_string(12, 12, "READY", 0xffff, 0, 2);
    api->lcd_fill_rect(12, 36, 91, 39, evo_rgb565(24, 200, 240));
    evo_lcd_pixel(api, 319, 239, 0xffff);
}
```

| Helper | Use |
| --- | --- |
| `evo_rgb565(r, g, b)` | Convert three 8-bit channels to a native 16-bit color. |
| `evo_lcd_pixel(api, x, y, color)` | Set one pixel. |
| `evo_lcd_blit(api, x, y, w, h, src, pitch)` | Copy a small opaque RGB565 image. Pitch is the distance between rows in pixels, at least `w`. Provide at least `(h - 1) * pitch + w` native `uint16_t` pixels. Uses one rectangle per horizontal run of equal colors. |
| `evo_lcd_rows(api, y, rows, src, scratch)` | Send `rows` full-width rows, a positive multiple of eight, from `320 * rows` native pixels. Requires stripes. |
| `evo_lcd_present(api, frame, scratch)` | Send all 240 rows from `EVO_LCD_PIXELS` native pixels in 30 synchronous writes. Requires stripes. |
| `evo_lcd_pack(dst, color)` | Write one color to two bytes, high byte first, for a raw stripe. |

The pixel, blit, rows and present helpers return false for unavailable
output or invalid geometry. They reject out-of-bounds requests without
clipping. True means the calls were issued. Firmware provides no transfer
status. Supply valid buffers of the sizes shown and keep scratch separate.

### Choose a memory budget

**5 KiB** — Render directly into a static byte array. Each raw stripe
contains `EVO_LCD_STRIPE_BYTES` (5,120) bytes in row order, high byte first.
The firmware consumes it before returning. You can immediately reuse it.
[LCD Meter](../examples/LCDMeter/main.c) draws just the bottom stripe.
This example draws a full screen with the same buffer.

```c
static uint8_t stripe[EVO_LCD_STRIPE_BYTES];
if (evo_lcd_ready(api) && evo_lcd_has_stripes(api)) {
    for (unsigned y = 0; y < EVO_LCD_HEIGHT; y += EVO_LCD_STRIPE_ROWS) {
        for (unsigned i = 0; i < EVO_LCD_STRIPE_BYTES / 2; ++i) {
            unsigned x = i % EVO_LCD_WIDTH;
            unsigned row = y + i / EVO_LCD_WIDTH;
            evo_lcd_pack(stripe + 2 * i, evo_rgb565(x * 255 / 319, row, 96));
        }
        api->lcd_write_stripe(y, stripe);
    }
}
```

**155 KiB** — Keep a 150 KiB native framebuffer and a 5 KiB conversion
buffer in static memory. [LCD Canvas](../examples/LCDCanvas/main.c) uses
this approach. Redraw only changed bands with `evo_lcd_rows` when possible.
Direct overlays do not update the game-owned framebuffer.

```c
static uint16_t frame[EVO_LCD_PIXELS];
static uint8_t scratch[EVO_LCD_STRIPE_BYTES];
frame[12 * EVO_LCD_WIDTH + 24] = evo_rgb565(255, 80, 0);
evo_lcd_present(api, frame, scratch);
// Later, send just rows 8 through 15 after changing this pixel.
frame[12 * EVO_LCD_WIDTH + 24] = 0;
evo_lcd_rows(api, 8, 8, frame + 8 * EVO_LCD_WIDTH, scratch);
```

## Immediate I/O

`io_write(ops, len)` (`len <= 4096`) accepts only documented `EVO_IO_*` VDP and
PSG bytecodes (`EVO_IO_END` `0x00`, `EVO_IO_VDP_DATA` `0x01` + 1B,
`EVO_IO_VDP_CTRL` `0x02` + 1B, `EVO_IO_PSG_DATA` `0x03` + 1B,
`EVO_IO_VDP_REG` `0x04` + reg/val, `EVO_IO_VDP_ADDR` `0x05` + LE16 addr,
`EVO_IO_VDP_DATA_RUN` `0x06` + LE16 len + data, `EVO_IO_PSG_DATA_RUN` `0x07` +
LE16 len + data). It does not expose arbitrary MCU port access. Prefer named
calls unless batching materially simplifies an app.

## Loadable ESP32 components

This optional interface is for developers who already have an authenticated
ESP component. The SDK includes [host declarations](../include/evo_esp.h).
It does not include a module signer. The included examples need only the Arm CPU.
Include `evo_api.h` and `evo_esp.h`.
The version 2 base size and existing callback offsets are unchanged.
Native apps must check `EVO_API_FLAG_LAUNCH_SETTINGS`,
then `launch_settings & EVO_NATIVE_ESP_MODULE`, then the `esp_module` pointer.
OPEN checks actual runtime availability. Apps are unsigned. Each embedded
native ESP component requires independent authentication by the ESP loader.

| esp_module action | arg | buffer and size | Success result |
| --- | --- | --- | --- |
| EVO_ESP_OPEN | module-specific initialization word | embedded EPM1 image, exact size up to 96 KiB | STM32 clock in Hz |
| EVO_ESP_WRITE | module-specific word | readable bytes, 1 to 8192 | bytes accepted |
| EVO_ESP_PRIME | module-specific command or input word | NULL, 0 | 1 after ESP ready and SPI DMA launch |
| EVO_ESP_SUBMIT | module-specific command or input word | NULL, 0 | 1 after UART TX with READY receive DMA armed on config 1 |
| EVO_ESP_FETCH | 0 | aligned static EvoEspReply below app vectors, sizeof(EvoEspReply) | 1 after completion and validation |
| EVO_ESP_VDP_POLL | 0 | NULL, 0 | 1 clear, 2 physical VDP frame flag consumed, 0 unavailable |
| EVO_ESP_CLOSE | 0 | NULL, 0 | 1 |

Treat zero as failure and close the session. Commands can have side effects.
Only one reply may be in flight. Choose PRIME to overlap SPI with app work,
or SUBMIT to overlap ESP execution with app work. With SUBMIT on config 1, a completed VDP write of 32 bytes or more
can start SPI DMA if the tagged READY line has arrived. FETCH performs
the handoff if still pending, waits for completion and validates the frame.
The same reply buffer and lease rules apply in either case. Do not retry
a failed SUBMIT or FETCH. Between either start operation and FETCH use only get_tick,
get_cycle_count, vdp_write, vdp_write_reg, psg_write, psg_write_run and EVO_ESP_VDP_POLL.
VDP_POLL reads the physical status port and resets its address latch. Use it
between complete commands. A set flag can be stale until a read clears it.
Other firmware services can end the lease. Poll input before PRIME or SUBMIT.
Only the first reply.length bytes of reply.payload are valid (1 to 2048).
Check message schema, sequence and bounds before dispatch. The spi_cycles
field counts STM32 cycles from SPI start to IRQ observation or completion
polling. Zero marks recovery by polling the same reply after a failed DMA transfer. Firmware drains outstanding transfers on app exit. The ESP also
releases the module after 30 seconds of idle UART time.

## Gemini chat extension

Games that keep a controller active during a reply can use `ai_start`,
`ai_poll`, and `ai_cancel` after checking `evo_api_has_ai_async()`. Start
copies the bounded key and request over UART and returns true when the ESP
accepts the job. Poll returns `0` while the job runs, a positive byte count
with a terminating NUL on success, or a negative result. After a valid
request fails to start, an immediate poll can return an `EVO_AI_START_*`
error once. An `EVO_AI_REPLY_*` error identifies where a reply failed.
For a TLS diagnostic, the magnitude of the result contains a source above the
lower 24 bits, which hold the SDK error or certificate flags.
TCP diagnostics use the same encoding and carry a socket error or an ESP-TLS
connection code.
The caller can poll
from its ordinary input loop and update the display while waiting. Cancel
immediately discards the local job and asks the ESP worker to stop. Worker
cleanup may still be in progress when a subsequent start is attempted.
The sandbox also cancels the job when exiting an app, including on a fault.

The ESP32 performs asynchronous HTTPS alongside its UART and Bluetooth
tasks. Starting a job and collecting a completed reply still transfer
bounded data over UART. Ordinary in-flight polls send only a status query,
limited to one every 50 ms. This API does not suspend Bluetooth. Both MCUs
need firmware with asynchronous AI support. The existing blocking API
remains available to previously built apps.

`ai_chat(key, request_json, response_json, capacity)` sends one non-streaming
JSON request to the fixed, certificate-verified Google endpoint
`https://generativelanguage.googleapis.com/v1beta/openai/chat/completions`.
It cannot select another host, supply raw headers, follow redirects, access
firmware files, or read firmware memory. Google API model and free-tier access
depend on the caller's own key/project. Billing is not controlled by the app.

Keys are 1-128 ASCII letters/digits/underscore/hyphen. Request JSON is a
NUL-terminated app-readable string of at most 8192 bytes. Response capacity
must be 2-8193 bytes and wholly app-writable, excluding the protected vector
proxy. Success returns body length and adds a terminating NUL. Negative values
are `-1` invalid arguments, `-2` transport failure, `-3` oversized reply, or
minus the provider HTTP status (for example `-401`, `-403`, `-429`). No partial
response is usable after failure.

The call blocks during the HTTPS transaction and temporarily suspends the
Bluetooth transport using the existing HTTP suspension path. AI UART command
payloads and responses are excluded from diagnostics. Keep app-owned keys out
of logs and distribution packages. Applications must enforce their own
response schema and game invariants. Valid JSON does not confer authority.

## HTTPS ROM install

An app with `EVO_API_FLAG_HTTPS_ROM` can call
`https_fetch_rom(scratch, capacity)` once per launch. The app supplies a
writable buffer in its image/data region for the ROM. The
firmware reads the matching `.romlink` beside the app in `/Evo Games`.
The link contains five newline-terminated lines in this order.

1. Installed `.nes` or `.sms` filename. For NES, this is also the exact ZIP member name.
2. HTTPS URL under `https://archive.org/download/`. Use `.zip` for NES or `.sms` for a raw Master System image.
3. Lowercase SHA-256 of the ROM.
4. Download byte count.
5. ROM byte count.

Raw SMS installs additionally require `EVO_API_FLAG_RAW_SMS_ROM`. The last
two lines match for a raw download. The firmware verifies the size, Sega
header, and digest before installing it. NES ZIP installs validate the ZIP
member and ROM digest. An existing destination is
preserved. On `EVO_HTTPS_ROM_OK`, open the file beside the app. Other
results distinguish missing metadata, offline Wi-Fi, HTTPS connection and
transfer failures, size mismatches, invalid data, and SD errors. Server
errors return the negative HTTP status, such as `-403`. Show progress text before calling because the
operation blocks while downloading.

## Execution and memory limits

Every `.evo` app runs unprivileged on PSP. The MPU exposes the 512 KiB AXI
application region plus, only for its exact owner, the fixed read-only Bank-2
application payload. API function pointers lead to SRAM SVC veneers rather
than firmware. The supervisor validates app pointers and arguments before
performing input, video, audio, file, LCD, timing, or Bank-2 work.

The sandbox is open to every developer and accepts unsigned apps. It relies on
MPU/SVC confinement and structural validation.

Ordinary RAM-only images and static BSS are limited to the first 448 KiB of AXI SRAM
(`0x24000000`-`0x2406ffff`). Use the current linker scripts. A custom `_sbrk`
may extend only through `0x24076fff` (28 KiB heap). The final 36 KiB is
reserved for a protected 1 KiB exception-vector proxy (`0x24077000`-`0x240773ff`),
a ~31 KiB application stack (`0x24077400`-`0x2407efff`, `PSP` top at
`0x2407eff0`), and the 4 KiB API gateway (`0x2407f000`-`0x2407ffff`).

The [two-stage linker](../runtime/flash.ld) reserves the first 32 KiB for
the launcher. Engine data, BSS and heap share the next 444 KiB, ending
before the same protected vector region.

The MPU protects firmware memory. Native games on firmware advertising
`EVO_NATIVE_SD_PATHS` can read and write any SD file, even when launched
from a network server. See [SD paths](#sd-paths) before running downloaded games.
