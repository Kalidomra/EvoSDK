/* One executable, three entry paths. See docs/EMULATORS.md. */
#include "evo.h"
#define ROOT "/Evo Emulators/RomLaunch"

static void show_file(const char *path, const char *label);
static void open_picker(void);
static bool picking, ready;

static void show_bytes(uint32_t size, uint8_t first)
{
    /* Replace this display with your core's ROM loader. */
    evo_text(2, 8, "BYTES");
    evo_number(15, 8, size, 10);
    evo_text(2, 10, "FIRST BYTE");
    evo_number(15, 10, first, 3);
}

void game_start(void)
{
    evo_text(2, 20, "ARM TO EXIT");
    /* The browser can supply BOTH a name and preloaded bytes. Prefer RAM. */
    if (evo->flags & EVO_API_FLAG_LAUNCH_ROM) {
        evo_text(2, 2, "PRELOADED ROM");
        if (evo->flags & EVO_API_FLAG_LAUNCH_MEDIA)
            evo_text(2, 5, evo->launch_media);
        show_bytes(evo->launch_rom_size, evo->launch_rom[0]);
    } else if (evo->flags & EVO_API_FLAG_LAUNCH_MEDIA) {
        evo_text(2, 2, "BROWSER FILE");
        show_file(evo->launch_media, evo->launch_media);
    } else {
        /* Opening the .evo directly supplies no ROM. Choose one here. */
        open_picker();
    }
}

static void show_file(const char *path, const char *label)
{
    /* Browser paths are relative to the platform root. Direct launches
       can use absolute SD paths, even from a different launch folder. */
    evo_text(2, 5, label);
    void *rom = evo->file_open(path, 0x01);
    if (!rom) {
        evo_text(2, 8, "OPEN FAILED");
        return;
    }
    uint32_t size = evo->file_size(rom);
    uint8_t first;
    uint32_t got = evo->file_read(rom, &first, 1);
    /* An emulator can read further or seek to a bank before closing. */
    bool closed = evo->file_close(rom);
    if (got != 1 || !closed) {
        evo_text(2, 8, "EMPTY ROM OR READ ERROR");
        return;
    }
    show_bytes(size, first);
}

/* Stream one item at a time, keeping only the current folder and entry.
   Limit the combined path to what file_open accepts, including the NUL. */
static char path[255] = ROOT;
static unsigned end = sizeof ROOT - 1;
static EvoDirEntry_t item;
static bool have_item, at_end;

static bool matches(const char *name, const char *lower)
{
    while (*name && ((*name | 32) == *lower)) { ++name; ++lower; }
    return !*name && !*lower;
}

static void next_item(void)
{
    evo_clear();
    evo_text(2, 2, "ROM PICKER");
    evo_text(2, 4, end == sizeof ROOT - 1 ? ROOT : path + sizeof ROOT - 1);
    evo_text(2, 16, "RIGHT NEXT    LEFT PARENT");
    evo_text(2, 18, "FIRE OPEN     ARM EXIT");
    have_item = false;
    at_end = false;
    for (;;) {
        int32_t status = evo->dir_read(&item);
        if (status != EVO_DIR_ENTRY) {
            at_end = true;
            evo_text(2, 8, status == EVO_DIR_END ? "END - RIGHT TO RESTART" : "READ ERROR");
            return;
        }
        unsigned n = 0;
        while (item.name[n]) ++n;
        if (item.is_dir) {
            if (matches(item.name, "system")) continue;
        } else if (n <= 4 || item.name[n-4] != '.' ||
                   (!matches(item.name+n-3, "rom") && !matches(item.name+n-3, "bin"))) {
            continue;
        }
        evo_text(2, 7, item.is_dir ? "FOLDER" : "ROM");
        evo_text(2, 8, item.name);
        have_item = end + 1 + n < sizeof path;
        if (have_item) return;
        evo_text(2, 10, "PATH TOO LONG");
        return;
    }
}

static void open_picker(void)
{
    picking = evo->dir_open(path);
    if (picking) next_item();
    else evo_text(2, 8, "CANNOT OPEN ROM FOLDER");
}

bool game_frame(void)
{
    if (evo_quit()) {
        if (picking) evo->dir_close();
        return false;
    }
    if (!picking) return true;
    if (!ready) {
        ready = !evo_held(JOY_FIRE);
        return true;
    }
    if (evo_pressed(JOY_WEST) && end > sizeof ROOT - 1) {
        evo->dir_close();
        while (path[--end] != '/') {}
        path[end] = 0;
        open_picker();
    } else if (evo_pressed(JOY_EAST)) {
        if (!at_end) next_item();
        else {
            evo->dir_close();
            open_picker();
        }
    } else if (have_item && evo_pressed(JOY_FIRE)) {
        evo->dir_close();
        path[end++] = '/';
        for (unsigned i = 0; item.name[i]; ++i) path[end++] = item.name[i];
        path[end] = 0;
        if (item.is_dir) open_picker();
        else {
            picking = false;
            evo_clear();
            evo_text(2, 2, "PICKED FILE");
            evo_text(2, 20, "ARM TO EXIT");
            /* A descriptor's Power On uses platform-relative file paths. */
            const char *relative = path + sizeof ROOT;
            show_file((evo->launch_settings & EVO_NATIVE_SD_PATHS) ? path : relative, relative);
        }
    }
    return true;
}
