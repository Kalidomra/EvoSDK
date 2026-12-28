# USB Detective

## Run the test

Use a config 1 EvoSD with the USB diagnostics firmware. From the SDK ZIP,
copy the `SD/Evo Games` folder to the card root. Launch
`/Evo Games/USBDetective/USB Detective.evo`. Keep the app in its own
folder to group its reports and support older firmware.

From a source checkout, run `python evo.py run USBDetective --ip 192.168.1.42`
from the SDK root with your cartridge's IP address.

1. Connect the powered splitter and keyboard as you normally would. If you
   use a meter during the test, use one that passes USB data.
2. Launch **USB Detective** using controller 1. Leave the setup alone until
   the TV shows **SAVED** and a filename. The first save starts after three
   seconds. Keep the name of this first report.
3. Leave the splitter and its power supply in place. Unplug **only the
   keyboard**, wait three seconds, reconnect it and wait five seconds.
   Press **Fire** to save another report. The TV shows the new filename.
4. Exit with **Arm**. Send both text files from the folder containing
   the app. Include the meter reading at the keyboard for each test.
   If you used a meter, repeat once without it. For a comparison, repeat
   with the working splitter, keeping the keyboard and supply the same.

Use **Left / Right** to cycle the five pages. On Devices, **Up / Down** selects
the root or a hub port. On History, it scrolls through the events.
The latest event is at the top. The top event's USB host stage appears
below the list. Times on the TV show seconds since USB host startup,
wrapping after 10,000 seconds. The file includes full host tick counts in ms.

## Compare splitters, chargers and hubs

Use **Left** from Overview to reach **Test Setup**. Use **Up / Down**
to select a field and **Fire** to cycle its value. Select **SAVE THIS RUN**
and press **Fire**. The first automatic save can happen before you finish
labeling. Use the filename shown after saving your completed setup.
Write down which product and model each letter represents. Meter readings
and setup labels come from you. The next section of each report contains
only readings from EvoSD. Unset fields are fine.

Change one thing between tests. Keep a separate report for each change.

| Test | What to compare |
| --- | --- |
| Baseline | Working splitter, same charger and cable, one keyboard |
| No load | Powered adapter with the keyboard disconnected |
| Adapter | Same keyboard and supply with each Y cable or dock |
| USB-C plug | Same setup with the plug reversed |
| Supply and cable | Substitute one compatible supply or one cable at a time |
| Meter | Repeat with and without the inline data-capable meter |
| Order | Attached at startup versus adding the peripheral in the app |
| Hub | Start empty, test each port separately, then add devices one at a time |
| Mixed load | Test keyboard, mouse and pads separately and together |
| Hub power | Compare bus and external power only on hubs designed for both |

On **Hub**, PWR is the port power flag, LINK is device presence, EN is
port enable and OC is overcurrent. A dash means that flag is clear.
Try pressing keys or moving the mouse. The packet count shows data arriving
from the device, even if the LEDs stay dark. A quiet device can also send
periodic packets. Counts are per connection. A hub's own packets report
changes. Current in mA and power-good delay come from USB descriptors.
They are specifications, not real-time electrical measurements.

The host handles one low/full-speed peripheral or one full-speed hub
with up to seven ports and four active peripheral interrupt interfaces.
A dock or a larger hub can contain multiple internal hub tiers. A second
tier or unsupported hub layout is outside the scan. Use a direct connection
or a single supported hub for comparison. Seeing no USB identity does not
rule out a separate power controller in the adapter.

## Read the results

- **EVO 5V** senses incoming USB power at EvoSD. It cannot measure voltage
  or current on the keyboard leg. **USB LINK** indicates a detected USB
  data connection at EvoSD.
- **ROOT** is the first visible USB device. When it says **KEYBOARD**,
  the displayed VID and PID belong to the keyboard. A splitter can pass
  the data through without exposing a USB hub. A power-control chip may
  have no USB identity, even when the splitter contains electronics.
- **HUB** identifies a USB hub. **P1** through **P7** are downstream ports.
  POWER, ENABLED and OVERCURRENT are hub status flags. A flag does not
  replace a meter reading. A reported speed describes the USB data link.
- **FAILED** or **ERR** means to check the event history for the failed
  stage. **NO MAKER** or **NO MODEL** only describes an optional name
  request. A device can still work. Dashes indicate unavailable values.
- Reports use new filenames such as `USB0001.TXT`. Fire creates another
  file outside the editable setup fields. Arm also saves new events or
  changed labels before returning to the browser. If a
  save fails, check the card and free space, then press Fire to retry.
  Device names use printable ASCII, shortened to 23 and 31 characters.
  The app retains 128 events including up to 24 from before it started.
  Lost events are counted. No serial numbers or keystrokes are logged.

## SDK build

Run `python evo.py build USBDetective` from the SDK folder. The file
is `build/USBDetective/USB Detective.evo`. The computer preview has no
EvoSD USB hardware and displays the firmware requirement.
