# GamepadTest

Compare two controllers, check their travel and button response, and save
an independent control layout for each player. This example uses the
current `evo_read_gamepad()` and `evo_gamepad_map()` services.

From the SDK root run `python evo.py build GamepadTest`. Copy
`build/GamepadTest/GamepadTest.evo` to
`/Evo Games/GamepadTest/GamepadTest.evo` on the card.

## Quick controls

On the live or check screen, hold a direction and any one button together
for **one second**. Use the D-pad or a stick. The probe reads raw input
even if the saved layout has no directions or Fire button.

| Pad | Keyboard | Result |
| --- | --- | --- |
| Up + button | F1 for P1 or F2 for P2 | Edit that player's controls |
| Down + button | F3 | Switch between live input and the check screen |
| Right + button | F4 for P1 or F5 for P2 | Switch between USB and Bluetooth for that player when both are present |
| Buttons 1 + 2 for **two seconds** | | Exit from the live or check screen |

The cartridge MENU button remains available. USB has priority when both
transports are active. `USB +BT` means the panel is showing USB and a
Bluetooth pad is also available. `BT +USB` shows the Bluetooth pad.
Either device can switch the view. The app passes `EVO_PAD_FORCE_BT` to
the read and map services to select the radio independently. The checks
restart on a new connection or when the displayed pad changes.

## Test on the console

1. For Bluetooth, pair the pad in EvoSD and enable Bluetooth before
   launching the app. For USB on config 1, connect a pad to the powered
   OTG adapter's data port. For two USB pads,
   connect a USB hub to the adapter and use two separate ports. Use a
   wired 360 controller or a USB data cable for Xbox One or Series X/S.
   For generic controllers with a mode switch, choose HID or D-input.
2. Check the connection and the protocol label below it. The label comes from
   `EvoGamepad_t.protocol`. Move each stick. The cyan P1 and yellow P2
   dots track the sticks. The two numbers below each panel show X then Y.
   Right and down are positive. A missing axis shows `--`.
3. Squeeze each analog trigger. LT and RT range from 000 to 255.
   A digital trigger may appear in the button grid instead.
4. Press each D-pad direction and try diagonals. The four positions are
   Up, Right, Down and Left. Pads that use X/Y for direction move the
   stick dot and show N/A for the separate D-pad.
5. Press buttons while checking both panels. Each grid row starts with
   its first Evo button number. Count from left to right. A held button
   changes from a dot to `#`. Button 1 occupies the first position on row
   01, and button 32 occupies the last position on row 25.
6. Tap a button quickly. The bottom `+` and `-` rows retain the latest
   press and release masks for buttons and D-pad separately. Button masks
   are hexadecimal. A tap on button 1 leaves `00000001` in both rows even
   if the game never drew it held. Simultaneous buttons combine in one mask.
7. Hold Down and a button to open **Input Check**. Move each stick past
   half travel in all four directions. Try the D-pad and squeeze both
   triggers fully. The panel retains directions seen, peak trigger readings
   and every distinct button since connection. Generic HID pads can have
   fewer than 32 buttons. Only count the controls physically present.
   The **GAME** row shows the digital input a game receives, including
   directions, Fire (F), Arm (A) and keypad. This combines input for
   that player. Release other controllers while checking a new mapping.
8. Unplug one pad while holding a button. Confirm OFFLINE or the remaining
   transport on that side and uninterrupted movement on the other.
   Reconnect and check both again.

## Edit a control layout

1. Hold Up and one button on the pad to edit. Release both when the
   Controls screen appears. The header shows the selected player,
   controller type, transport and vendor/product identifiers.
2. Move Up or Down to one of the twelve actions. Press any button or
   Enter, release it and then press the desired button, tap the D-pad,
   move either stick or squeeze a trigger. If the input already has an
   assignment, the two actions swap. Wait six seconds to skip learning.
3. Use Left or Right to cycle sources manually. `AUTO` follows the D-pad
   or left stick. `UNBOUND` disables the action. Delete clears a binding.
   The keyboard arrows and Enter work throughout the editor.
4. On **Deadzone**, use Left and Right to change the stick threshold by
   five percentage points, from 10% to 90%. Raise it if the stick drifts.
   The diagnostic screen always shows the raw values.
5. Select **Save and apply** to store the layout on SD for the player and
   device. A failed save leaves the editor open for a retry. **Load defaults**
   edits a draft until you save. **Cancel** or Backspace discards edits.
   Unplugging the selected controller while editing cancels the session.
6. Return to Input Check. Press each newly assigned control and compare
   the raw button grid with the GAME row. Reconnect and repeat to check
   the stored layout. The SD card holds up to twelve player/model profiles.

The saved layout drives the digital controls in native Evo games.
Bluetooth controls for the browser and emulators have their own profiles.
The raw button grid keeps the original numbers so you can check any
assignment, including Menu.

## Controller labels

The USB panel distinguishes generic HID, original Xbox, Xbox 360 wired
and receiver, Xbox One, Xbox Series X/S, Switch Pro, PS4, PS5, 8BitDo
and Logitech D mode. The Logitech F310 in X mode reports as a wired 360.
The Bluetooth panel reports generic, Xbox, PlayStation or Switch. Bluetooth
buttons, USB PlayStation and 8BitDo use the reported HID numbers.

The four grid rows and both edge masks use the same bit positions on
each player. USB Xbox and Switch Pro panels also identify controls as
you hold them. Some buttons are model-specific.

| Evo button | Control | Display |
| --- | --- | --- |
| 1–4 | Face buttons in positional order | Xbox `ABXY`, Switch `BAYX` |
| 5–6 | Bumpers or original Xbox White/Black | `LB`, `RB` or `WH`, `BK`. Switch `L`, `R` |
| 7–8 | Back or View, Start or Menu | `<`, `>` next to D-PAD |
| 9–10 | Click the sticks | `LS`, `RS` |
| 11 | Xbox button or Switch Home | `GUIDE#` or `HOME#` |
| 12 | Share on Series X/S or Switch Capture | `SHARE#` or `CAPTURE#` |
| 13–14 | Switch ZL and ZR | Buttons 13 and 14 in the grid |

The editor labels USB PlayStation buttons by name. For Bluetooth and
generic HID, learn the button by pressing it and check the number in
the grid. See [controller families](../../docs/API.md#controller-families)
for USB modes, receiver limits and supported input reports.

Hold a direction and tap Guide. The direction should stay active. Check
for `00000400` on both edge rows. Repeat with Share on a Series controller
and look for `00000800`. Release one pad while keeping the other active.

## Desktop preview

Run `python evo.py preview GamepadTest`. The preview starts with two USB
pads and can add a Bluetooth pad to each player. It uses simulated device
identifiers and keeps saved layouts in memory until the preview closes.
Use hardware to verify actual USB, hub, Bluetooth and SD behavior.

| Key | Action |
| --- | --- |
| Tab | Switch which pad receives new key presses. Keys held across a switch stay with the original pad until released. |
| T | Switch the keyboard target between USB and Bluetooth. The target connects if needed. Use F4 or F5 to change the displayed transport. |
| C | Connect or disconnect the selected pad |
| P | Cycle controller types for the selected USB or Bluetooth pad |
| WASD / IJKL | Left / right stick |
| Arrow keys | D-pad |
| Q / E | Left / right trigger |
| 1 through 9, then 0 | Buttons 1 through 10 |
| G / H | Guide / Share on Xbox Series, or generic buttons 11 / 12. Xbox 360 and One use G only. |
| Escape | Close the preview |
