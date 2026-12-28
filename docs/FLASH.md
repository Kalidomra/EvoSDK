# Running a game from Bank 2

[SDK home](../README.md) · [Native builds](../NATIVE.md) · [Cache API](API.md#application-flash--asset-cache)

This is the two-stage layout used by the EvoSD Doom port. A small launcher
runs in RAM. It installs a verified engine into Bank 2 when needed, then
calls the engine directly in flash. Code and read-only tables leave RAM
available for a framebuffer, game state and a custom allocator. A large
game archive can stay on SD with its frequently used first part in flash.
The SDK uses its own EVX format and contains no Doom code or game data.

## First build

From the SDK root, create a project and try it on a cartridge with the
Evo API v2 asset-cache callbacks and LAN launch support.

```sh
python evo.py new MyEngine --flash
python evo.py build MyEngine
python evo.py run MyEngine --ip 192.168.1.42
```

The last command rebuilds the game. Substitute the cartridge address and
leave it at the local SD browser. To use a card reader, copy **both**
`build/MyEngine/MyEngine.evo` and `MyEngine.evx` into
`/Evo Games/MyEngine/`. Select the `.evo`. Keep companions together in a game folder for
compatibility with older firmware. Keep power on until installation completes.

The starter displays a moving diamond and a frame counter. Its initialized
X coordinate and counter live in RAM. The drawing routine and sprite pixels
live in flash. See [FlashDemo](../examples/FlashDemo/main.c). Preview runs
the game logic on the desktop without simulating installation.

To convert an existing standard SDK project, put a file named `flash.json`
containing `{}` beside its C sources. Future builds and runs use flash.
Remove the configuration to return to a RAM-only build. The SDK recognizes
companions from the launcher manifest, so old files beside an ordinary RAM
build are ignored.

## Native engine and memory map

Use your own `void _start(const EvoAPI_t *api)` with the same sources and
libraries you normally give Arm GCC. Put SDK options before the output path.

```sh
python native.py --flash build/Engine.evo -- -std=c11 -Os starter.c
python evo.py native --flash build/Engine.evo -- -std=c11 -Os starter.c
```

These commands are equivalent. The compiler defines `EVO_FLASH_BUILD`.
Include [evo_flash.h](../include/evo_flash.h) for flash-specific helpers.
The [linker script](../runtime/flash.ld) places functions and constants in
flash automatically. Optional `EVO_FLASH_CODE` and `EVO_FLASH_DATA` annotations
mark explicit sections. Keep flash data `const`. Mutable variables, even
when initialized, consume RAM. Their initial values also occupy flash.

| Region | Exact range, inclusive | Purpose |
| --- | --- | --- |
| RAM launcher | `0x24000000–0x24007fff` | 32 KiB reserved throughout execution |
| Engine RAM | `0x24008000–0x24076fff` | 444 KiB for initialized data, BSS and heap |
| Reserved RAM | `0x24077000–0x2407ffff` | Vector proxy, process stack and API gateway |
| EVX header | `0x08100000–0x081000ff` | 256 bytes of SDK metadata |
| Engine and asset prefix | `0x08100100–0x081ffeff` | Up to 1,048,064 bytes including alignment |
| Firmware metadata | `0x081fff00–0x081fffff` | Owner, digest and commit record |

The [launcher](../runtime/bootstrap.c) enters the Thumb stub at
`0x08100101`. [Startup](../runtime/flash_entry.c) copies initialized data
from flash to RAM, zeros BSS and calls your entry. Return normally to exit.
The public API and MPU rules are unchanged. Do not install another payload
from a running flash engine.

For a zone allocator, take the half-open range from `__stage2_heap_start__`
to `__stage2_heap_end__`. The linker puts the start after your BSS and
fixes the end at `0x24077000`. For example, a static 320 × 200 indexed
framebuffer consumes 64,000 of the 454,656 engine RAM bytes. The SDK
does not supply a heap allocator or run C++ constructors. Inspect
`MyEngine.engine.elf` for engine symbols and `MyEngine.elf` for launcher
symbols. Neither ELF goes on the card.

## Cache the start of a larger data file

Put frequently accessed tables and records first in your archive. Place
`world.bin` under the project directory and change `flash.json` to

```json
{"asset": "world.bin", "block_bytes": 4096}
```

The SDK copies the entire archive to `MyEngine.evd` and fills the space
after the engine with as many whole 4 KiB blocks as fit. The default
block size is one byte. For variable-length records, have your converter
choose the end of the last complete record and set `cache_bytes` to that
exact byte offset. Set it to zero for SD-only data. The build rejects an
explicit prefix that exceeds the file, breaks block alignment or no
longer fits after an engine change.

The equivalent native build accepts `--asset`, `--block-bytes` and
`--cache-bytes`. For example, with your own engine and archive, run

```sh
python native.py --flash --asset world.bin --block-bytes 4096 build/Engine.evo -- -Os engine.c
python evo.py run build/Engine.evo --ip 192.168.1.42
```

Read the generated header only from a running flash engine. Obtain one
file handle on startup and keep it for the level. Close it on exit.

```c
#include "evo_flash.h"

/* The returned bytes are valid until scratch is reused or the game exits. */
static const uint8_t *load_record(const EvoAPI_t *api, void *archive,
                                  uint32_t offset, uint8_t scratch[4096])
{
    const uint8_t *direct = evo_flash_view(offset, 4096);
    if (direct) return direct;
    return evo_flash_read(api, archive, offset, scratch, 4096) ? scratch : NULL;
}

/* Inside _start, with a configured data file */
static void example(const EvoAPI_t *api)
{
    const EvoFlashHeader *h = evo_flash_header();
    void *archive = api->file_open(h->asset_name, 0x01);
    if (!archive) return;
    static uint8_t scratch[4096];
    const uint8_t *record = load_record(api, archive, 0, scratch);
    if (record) { /* Decode or draw the record here. */ }
    api->file_close(archive);
}
```

Offsets are relative to the full archive. `evo_flash_view` returns a
read-only pointer for a completely cached range or NULL. `evo_flash_read`
copies cached bytes and seeks to the correct SD offset for any remainder.
It rejects out-of-range requests and handles short reads. Check its return
before using the output. The helper may change the file position.

## Installation and deployment

- The SDK EVX version 2 header records the entry, engine size, 32-byte
  aligned prefix offset, cached and total data sizes, block size, data
  SHA-256 and filename. The launcher embeds the EVX size, name and SHA-256.
- `run` and `upload` check companion sizes and hashes before sending a file.
  The order is full `.evd` if configured, then `.evx`, then `.evo`.
  Keep the generated filenames together when moving a prebuilt game.
  A custom `--dest` may change the directory. Keep the original basename.
  Additional unrelated assets need a separate upload.
- `run` replaces all generated files and launches after the final commit.
  `upload` requires `--replace` to overwrite. Each file commits separately.
  If a transfer stops halfway, repeat the whole build transfer before
  launching. Use `launch` for an already installed, unchanged build.
- The launcher checks that the full data file exists at its expected size.
  Manual card copies do not receive the PC-side digest check. Firmware checks
  the EVX digest before erasing and verifies the programmed bytes. The
  cache belongs to the exact launcher image. Only one game can own it.
- An unchanged build reuses the cache. A changed build or another flash
  game may require a new erase. Flash has finite endurance. Use RAM builds
  or desktop preview for rapid iteration where possible. Keep saves in
  separate files. Never use the EVX or EVD as a save file.
