# InputMonitor

From the SDK root run `python evo.py build InputMonitor`. Copy
`build/InputMonitor/InputMonitor.evo` to
`/Evo Games/InputMonitor/InputMonitor.evo` on the card.
Use firmware with [buffered HID input](../../docs/API.md#buffered-mouse-and-keyboard-input).
Press Fire to switch between 500 ms and live reads. Arm exits.

- USB and BT indicate connected mouse sources. Move left, right, up and
  down and roll the wheel both ways. X, Y and WHEEL show signed totals.
- HELD is the latest button mask. DOWN and UP beside it combine the edges
  in the last batch. The hex masks for left, right and middle are 01, 02
  and 04. The decimal counters below count individual transitions.
  A quick double-click should add two to each counter.
- The four newest keyboard events show the source, hexadecimal HID usage,
  modifier byte and direction. Tap Shift+A to check that the modifier
  and letter each produce a press and release. The bottom HELD count
  includes modifiers. Hold left Shift and A to see HELD 002 and MOD 02.
  Repeat while moving the mouse.
- TEXT shows the latest 22 printable characters from `read_text()`. Enter
  clears the line and Backspace removes one character. Try typing with
  Caps Lock, then hold Shift to reverse the case.
- NUM, CAPS and SCROLL show firmware lock state. Num Lock starts on at
  power-up. Tap it to switch the keypad between digits and navigation.
  The raw usage for keypad 1 remains 59 in both modes. Press each lock
  once and compare the display to the USB keyboard lights. Holding a
  lock down should change its state only once.
- REPEAT shows the current repeatable usage in hex. TOTAL adds the
  repeats reported by each keyboard snapshot. Hold A for a second to
  see REPEAT 04 and about six repeats after the initial press. The first
  repeat arrives after 500 ms and the rest every 90 ms. DOWN counts
  just one press. Release A to see REPEAT 00 and one UP. A release
  cancels repeats the app has yet to read. Try LIVE for short holds.
- Earlier firmware with buffered HID still shows raw events and the
  held-key snapshot when available. It marks locks and repeat unavailable.
- OVERFLOW stays visible for the session if the queue overflows or a
  signed mouse delta saturates. Relaunch the app to reset the display.

## Test a wired keyboard and mouse together

On config 1, connect a USB hub to the powered OTG adapter's data port.
Plug the keyboard and mouse into the hub. Use a single hub with up to seven
ports. See [supported speeds and limits](../../docs/API.md#buffered-mouse-and-keyboard-input).

1. Select LIVE with Fire. Hold left Shift and A while moving the mouse,
   clicking and scrolling. Expect HELD 002 and MOD 02 while the mouse
   totals and click counters change.
2. Unplug the keyboard while holding both keys. Expect HELD 000 and MOD 00.
   Check that USB stays ON for the mouse and that movement still registers.
3. Reconnect the keyboard. Unplug the mouse while holding its left button.
   Expect HELD 00 in the mouse panel and USB OFF. Type on the keyboard,
   then reconnect the mouse and check USB ON and movement.

For a playable test, try [MouseTest](../MouseTest/README.md).
Run `python evo.py preview InputMonitor` from the SDK root for simulated
USB input from the TV panel and the preview window's keyboard. The preview
uses a US layout and tracks its own locks. Space also toggles speed and
Escape exits. It cannot test pairing, device LEDs or physical disconnects.
