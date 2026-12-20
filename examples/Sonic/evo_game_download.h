#ifndef EVO_GAME_DOWNLOAD_H
#define EVO_GAME_DOWNLOAD_H

#include <string.h>
#include "evo_api.h"
#include "evo_download_bar.h"

enum {
    EVO_GAME_DOWNLOAD_UPDATE_REQUIRED = -1000,
    EVO_GAME_DOWNLOAD_TITLE_ROW = 3,
    EVO_GAME_DOWNLOAD_SUBTITLE_ROW = 6,
    EVO_GAME_DOWNLOAD_DETAIL_ROW = 13,
    EVO_GAME_DOWNLOAD_EXIT_ROW = 16,
    EVO_GAME_DOWNLOAD_TEXT_WIDTH = 32,
    EVO_GAME_DOWNLOAD_NAME_TABLE = 0x1800
};

static __attribute__((noinline)) void evo_game_download_line(const EvoAPI_t *api,
                                                            unsigned row,
                                                            const char *message)
{
    uint8_t text[EVO_GAME_DOWNLOAD_TEXT_WIDTH];
    size_t length = 0;
    size_t i;
    while (length < sizeof(text) && message[length] != '\0') ++length;
    size_t left = (sizeof(text) - length) / 2u;
    memset(text, ' ', sizeof(text));
    for (i = 0; i < length; ++i) {
        uint8_t c = (uint8_t)message[i];
        text[left + i] = c >= 'a' && c <= 'z' ? (uint8_t)(c - 'a' + 'A') : c;
    }
    api->vdp_write(EVO_GAME_DOWNLOAD_NAME_TABLE + row * sizeof(text), text, sizeof(text));
}

static __attribute__((noinline)) void evo_game_download_screen(const EvoAPI_t *api,
                                                              const char *title)
{
    api->vdp_init_text();
    evo_game_download_line(api, EVO_GAME_DOWNLOAD_TITLE_ROW, title);
    evo_game_download_line(api, EVO_GAME_DOWNLOAD_SUBTITLE_ROW, "Game Data Download");
}

static inline int32_t evo_game_download_fetch(const EvoAPI_t *api, const char *title,
                                              void *scratch, uint32_t capacity)
{
    uint8_t colors[sizeof(evo_download_bar_patterns)];
    if (!(api->flags & EVO_API_FLAG_HTTPS_ROM) || !api->https_fetch_rom)
        return EVO_GAME_DOWNLOAD_UPDATE_REQUIRED;
    evo_game_download_screen(api, title);
    evo_game_download_line(api, EVO_DOWNLOAD_STATUS_ROW, "Connecting...");
    /* Seed the visible graphics bank for firmware that only uploads the
       download bar patterns to the browser's bottom bank. */
    memset(colors, 0xf0, sizeof(colors));
    api->vdp_write(EVO_DOWNLOAD_BAR_PATTERN_ADDR, evo_download_bar_patterns,
                   sizeof(evo_download_bar_patterns));
    api->vdp_write(EVO_DOWNLOAD_BAR_COLOR_ADDR, colors, sizeof(colors));
    return api->https_fetch_rom(scratch, capacity);
}

static inline void evo_game_download_error(const EvoAPI_t *api, const char *title,
                                            int32_t status)
{
    char http_error[] = "Archive.org HTTP 000";
    const char *detail = "Download interrupted";
    switch (status) {
    case EVO_GAME_DOWNLOAD_UPDATE_REQUIRED: detail = "Firmware update required"; break;
    case EVO_HTTPS_ROM_NO_LINK: detail = "Download link missing on SD"; break;
    case EVO_HTTPS_ROM_OFFLINE: detail = "Connect Wi-Fi to download"; break;
    case EVO_HTTPS_ROM_INVALID: detail = "Invalid link or game data"; break;
    case EVO_HTTPS_ROM_STORAGE: detail = "Can't save game data to SD"; break;
    case EVO_HTTPS_ROM_CONNECT: detail = "Can't connect to Archive.org"; break;
    case EVO_HTTPS_ROM_SIZE: detail = "Unexpected download size"; break;
    case EVO_HTTPS_ROM_TLS: detail = "HTTPS certificate or TLS error"; break;
    case EVO_HTTPS_ROM_NO_RESPONSE: detail = "Wi-Fi module did not respond"; break;
    default:
        if (status <= -400 && status >= -599) {
            unsigned code = (unsigned)-status;
            http_error[17] = (char)('0' + code / 100);
            http_error[18] = (char)('0' + code / 10 % 10);
            http_error[19] = (char)('0' + code % 10);
            detail = http_error;
        }
        break;
    }
    evo_game_download_screen(api, title);
    evo_game_download_line(api, EVO_DOWNLOAD_STATUS_ROW, "Download Failed");
    evo_game_download_line(api, EVO_GAME_DOWNLOAD_DETAIL_ROW, detail);
    evo_game_download_line(api, EVO_GAME_DOWNLOAD_EXIT_ROW, "Menu or Esc to exit");
    if (api->commit_frame) api->commit_frame(0u, 0u);
    for (;;) {
        char key;
        api->poll_input();
        if (api->menu_pressed() || (api->read_key(&key) && key == 27)) return;
        api->delay_ms(10u);
    }
}

#endif
