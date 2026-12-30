# Install a ROM-driven Evo emulator

[SDK overview](../README.md) · [API reference](API.md) · [RomLaunch source](../examples/RomLaunch/main.c) · [Emulator.cfg](../examples/RomLaunch/Emulator.cfg)

**One `.evo` can start two ways.** Select a ROM in the EvoSD browser
to start the emulator with that game, or open the `.evo` itself to
choose a game inside the emulator. The same RomLaunch binary handles both.

When you select a ROM, the browser reads `System/Emulator.cfg` to find
the app and decide how to deliver the ROM. This route uses local SD
storage and the Evo+ browser on hardware configurations 1 and 2
(ESP32-WROVER). The direct-launch picker uses the
[directory API](API.md#directory-browsing) and needs firmware with those calls.

## How the app detects a ROM

Read `evo->flags` in `game_start()`. If you supply your own `_start`,
read `api->flags` on the pointer the firmware passes in. Test
`EVO_API_FLAG_LAUNCH_ROM` **first**. A preloaded ROM can also have a
filename, so testing the filename first could reopen a file already in RAM.

| Player action | Runtime flags | What the app does |
| --- | --- | --- |
| Select a ROM with descriptor flags `4` | `EVO_API_FLAG_LAUNCH_ROM`, possibly also `EVO_API_FLAG_LAUNCH_MEDIA` | Use `launch_rom` and `launch_rom_size` directly. The name is optional display information. |
| Select a ROM with descriptor flags `0` | `EVO_API_FLAG_LAUNCH_MEDIA` alone of these two | Pass `launch_media` unchanged to `file_open`. |
| Open the `.evo` directly | Neither ROM nor media flag | Show the app's own file picker. Power On also supplies no ROM. |

The [complete C example](../examples/RomLaunch/main.c) uses this decision
in `game_start()`. The helper names below describe where your emulator
would take over.

```c
if (evo->flags & EVO_API_FLAG_LAUNCH_ROM) {
    load_from_memory(evo->launch_rom, evo->launch_rom_size);
} else if (evo->flags & EVO_API_FLAG_LAUNCH_MEDIA) {
    load_from_file(evo->launch_media);
} else {
    open_picker();
}
```

`0` and `4` are values in `Emulator.cfg`. Other bits in `evo->flags`
describe unrelated services, so use the bit tests above.

## Try RomLaunch

Try each path on a PC. The preview uses four bytes of test data with
first byte 42. The sample displays the source, filename, byte count and
first byte in decimal. Replace the byte display with your emulator core.

| Command | Expected result |
| --- | --- |
| `python evo.py preview RomLaunch --launch file` | `BROWSER FILE` opens `Games/Test.rom`. This is the default preview. |
| `python evo.py preview RomLaunch --launch ram` | `PRELOADED ROM` reads the bytes from memory even though the browser also supplied `Games/Test.rom`. |
| `python evo.py preview RomLaunch --launch direct` | `ROM PICKER` opens the platform folder. Press Right then Space for `Root.bin`, or Space twice for `Games/Test.rom`. |

### Install on the card

1. From the SDK root, run `python evo.py build RomLaunch`.
2. Create `/Evo Emulators/RomLaunch/System/` on the card. Copy in
   `build/RomLaunch/RomLaunch.evo` and
   [Emulator.cfg](../examples/RomLaunch/Emulator.cfg). The standalone
   SDK ZIP also includes this pair under `SD/Evo Emulators/RomLaunch/System/`.
3. Put your own nonempty `Test.rom` directly in `RomLaunch/`.
   Subfolders such as `Games/` are optional. For the RAM test use a
   file no larger than 65,536 bytes.

```text
SD card/
└── Evo Emulators/
    └── RomLaunch/
        ├── Test.rom
        ├── System/
        │   ├── Emulator.cfg
        │   └── RomLaunch.evo
        └── Games/
            └── Other.bin
```

### Method 1 — Select a ROM in the EvoSD browser

With the supplied descriptor, select **Evo Emulators → RomLaunch → Test.rom**.
Expect `BROWSER FILE` and the relative name `Test.rom`. Selecting the nested
file supplies `Games/Other.bin`. To try preloading, replace the single line
in `System/Emulator.cfg` with the following line, reopen the folder and
select `Test.rom` again. Expect `PRELOADED ROM` with the same size and
first byte. No rebuild is needed.

```text
EVOEMU1 365 4 RomLaunch.evo rom,bin
```

Restore `0` for file-based loading or larger ROMs.

### Method 2 — Open the .evo directly

Keep the original app in `System` for method 1. To make the app selectable
even when the browser hides `System`, copy the **same binary** to
`/Evo Emulators/RomLaunch/RomLaunch.evo` and select that file.
The app shows `ROM PICKER`. It starts at `/Evo Emulators/RomLaunch`,
skips `System`, and shows folders and `.rom` or `.bin` files.

* **Right** advances one item and restarts after the end of the folder.
* **Fire** enters a folder or opens the selected ROM. Expect `PICKED FILE`.
* **Left** returns to the parent folder within the platform.
* **Arm** exits. On a PC use the arrow keys, Space and Escape.

The picker streams entries using `dir_open`, `dir_read` and `dir_close`.
It opens the chosen file by absolute SD path on a standalone launch.
When adapting this example, change `ROOT` and the picker extensions in
`main.c` to match your own platform. For app-to-app launches see the
[native launcher API](LAUNCH.md).

## Set up your own platform

The platform folder sits directly inside `/Evo Emulators/`. Pick a new name
that does not collide with a built-in system or an installed platform.
Use 1–48 ASCII letters, digits, spaces, underscores or hyphens. Start
with a letter or digit and leave off trailing spaces.

| Relative to the platform folder | Purpose |
| --- | --- |
| `System/Emulator.cfg` | Required browser descriptor. Use this exact filename. |
| `System/<app>.evo` | Required ARM executable named in the descriptor. |
| `System/Configure.bin` | Required only when the Configure flag is set. The firmware reads this binary settings layout. |
| `System/Images/LCD.idx4` | Optional platform artwork for the cartridge display. |
| `System/…` | Platform assets such as fonts or BIOS data. The browser excludes this tree from media discovery. |
| `Games/…` or other subfolders | Optional organization for player media. The browser looks up the same descriptor throughout the platform tree. |
| `Saves/` | Writable data. Preserve it when updating the emulator. The Configure menu stores `Saves/<app>.cfg` here. |

Keep emulator assets under `System` and player ROMs outside it. A separate
`Games` directory is optional. Avoid using `System`, `Saves`, `BIOS`,
`Images` or `Manuals` as a ROM folder because browser settings can hide them.

## Emulator.cfg format

Write one ASCII line with five fields separated by single spaces. Use
at most **191 bytes** including any final LF or CRLF. Omit the byte-order
mark, quotes, comments, tabs and trailing spaces.

```text
EVOEMU1 <platform_id> <flags> <app>.evo <extensions>
```

The [included example](../examples/RomLaunch/Emulator.cfg) contains the following line.

```text
EVOEMU1 365 0 RomLaunch.evo rom,bin
```

| Field | Meaning and limits |
| --- | --- |
| `EVOEMU1` | Literal, case-sensitive format identifier. |
| `365` | Example decimal platform ID. Choose an unused ID from 5–4095 without leading zeros. Keep it stable. IDs 1–4 belong to Intellivision, Game Boy, ZX Spectrum and VIC-20 respectively. |
| `0` | One decimal digit from 0–7. Add the flag values below. |
| `RomLaunch.evo` | Basename inside `System`. Use a stem of 1–40 ASCII letters, digits, underscores or hyphens, followed by lowercase `.evo`. No directory prefix or spaces. |
| `rom,bin` | One or more comma-separated extensions, 1–8 lowercase ASCII letters or digits each, up to 95 characters total. Omit dots and spaces. The browser matches media case-insensitively. `evo` and `ev2` are reserved. |

### Choose the flags

| Value | Effect |
| --- | --- |
| `0` | Media selection only. The app opens the selected file by name. Start here for a normal ROM loader. |
| `1` | Add **Configure** at the platform root. The browser handles it using `System/Configure.bin` and stores values in `Saves/<app>.cfg`. Leave this bit clear if you have no settings layout. |
| `2` | Add **Power On** at the platform root. The app must start without a media file. |
| `4` | Preload the selected ROM into RAM. Only for raw files of 1–65,536 bytes. |

For example, `3` combines Configure and Power On with file-based loading.
`6` combines Power On with preloading when the player picks a ROM.
The flags in this line are distinct from the action passed to the app.

## Receive the selection

The SDK passes an `EvoAPI_t` pointer to `_start`. Helper games use `evo`
for the same table. `EVO_PACK_PLATFORM(api->launch_settings)` gives the
platform ID. `EVO_PACK_ACTION(api->launch_settings)` returns
`EVO_PACK_MEDIA` (1) for a file or `EVO_PACK_POWER_ON` (3) for Power On.
The browser handles Configure internally. Do not expect a ROM on Power On.

### Open a file by name

For the default flags `0`, `api->launch_media` points to the selected
path relative to the platform folder, including subfolders. For example,
`Games/Test.rom` is ready to pass straight to `file_open`. The app's
file root is the platform directory, one level above `System`.

```c
void *rom = api->file_open(api->launch_media, 0x01);  /* FA_READ */
if (rom) {
    uint8_t header[16];
    uint32_t size = api->file_size(rom);
    uint32_t got = api->file_read(rom, header, sizeof header);
    /* Consume got bytes. Read more or seek to a bank before closing. */
    (void)size;
    (void)got;
    api->file_close(rom);
}
```

This mode supports files larger than 64 KiB. Keep the full path short
enough for the 256-byte file path buffer including the leading slash,
platform prefix and NUL. Only list formats the emulator understands.
Advertising `zip` leaves archive handling to the app.

### Use a preloaded ROM

With flag `4` and a media launch, use `api->launch_rom` and
`api->launch_rom_size`. The browser copies the raw file into the
64 KiB window at `0x24060000`. The app's code, initialized data, BSS
and heap must fit in the **384 KiB** below it. The supplied
[RAM linker script](../runtime/evo.ld) allows 448 KiB by default.
For a direct-ROM project use a project-specific copy with `LENGTH = 384K`,
or choose file-based loading to keep the complete 448 KiB app area.

### Browse from the app

Use [dir_open, dir_read and dir_close](API.md#directory-browsing) to list
the SD card by absolute path, for example `/Evo Emulators/RomLaunch/Games`.
The descriptor filters browser selections only. The directory API returns
every filesystem entry and does not grant extra file read or write access.
A descriptor also grants no signing authority for ESP32 modules.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| The browser does not show the platform or ROM | Use local SD and Evo+ mode. Check the platform name, exact `System/Emulator.cfg` location, ID, extension list and hidden folders. Reopen the folder after editing the descriptor. |
| The wrong app starts or media is missing | Select the ROM itself. Verify that your platform folder is unique and the basename matches the executable in `System`. |
| The app cannot open the ROM | Pass the relative `launch_media` unchanged. Check the complete path length and the byte count returned by `file_read`. |
| The browser reports an invalid ROM or a size over 64 KiB | Use flag `0` with file-based loading for larger media. Check for an empty file. |
| Configure reports a settings error | Supply the matching binary layout and settings version or clear flag `1`. |
| The menu says Needs ESP32-WROVER | The generic platform launcher requires hardware config 1 or 2. |
