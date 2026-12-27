# MouseTest

Click ten targets as quickly as you can. The clock starts on your first hit.
The crosshair starts on the first bullseye. A green spark marks a hit and a
red spark marks a miss. The game remembers the fastest round until you quit.

Build with `python evo.py build MouseTest` from the SDK root. Copy
`build/MouseTest/MouseTest.evo` to `/Evo Games/MouseTest/MouseTest.evo`
on the card. Use firmware with [buffered HID input](../../docs/API.md#buffered-mouse-and-keyboard-input).
For a desktop run, use `python evo.py preview MouseTest` and move the mouse
over the TV panel. The simulated mouse reports relative movement, so aim
with the crosshair.

| Control | Action |
| --- | --- |
| Left click | Shoot, or start a fresh round after the tenth hit |
| Right click or controller Fire | Switch between live and 500 ms reads |
| Wheel | Adjust movement from half a pixel to three pixels per count. Speed 2 is one pixel per count. |
| Middle click | Reset the round, recenter and clear the counters and overflow warning |
| Controller Arm | Return to the browser |

## Check the firmware buffer

1. Look for USB or BT at the top. For USB on config 1, connect the mouse
   or receiver directly to the powered adapter's data port or use one
   [hub with a wired keyboard](../InputMonitor/README.md#test-a-wired-keyboard-and-mouse-together).
   For Bluetooth, pair the mouse before launching.
2. Choose 500 MS. Without moving the mouse, double-click quickly on the first
   target. Expect one hit, one miss, DOWN 0002 and UP 0002. The pointer
   intentionally updates only twice a second. The game keeps drawing.
3. Hold left, drag and release. Check that L clears and the crosshair stops
   at the new position. Turn the wheel both ways to check signed changes.
4. Disconnect the only mouse while holding left. The held indicator should
   clear and the connect prompt should appear. Reconnect and try again.

OVERFLOW means the queue could not preserve every change or a movement
total reached its limit. Use [InputMonitor](../InputMonitor/README.md)
to inspect signed totals, button masks and keyboard events.
