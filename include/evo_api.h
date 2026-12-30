#ifndef EVO_API_H
#define EVO_API_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EVO_API_MAGIC          0x324F5645u  /* "EVO2" */
#define EVO_API_VERSION        2u

#define EVO_API_FLAG_HOST_ADAM 0x00000001u
#define EVO_API_FLAG_HOST_CV   0x00000002u
#define EVO_API_FLAG_AI_CHAT   0x00000004u
#define EVO_API_FLAG_HTTPS_ROM 0x00000008u
#define EVO_API_FLAG_PCM_STREAM 0x00000010u
#define EVO_API_FLAG_SIBLING_SAVE 0x00000020u
#define EVO_API_FLAG_LAUNCH_LIST  0x00000040u
#define EVO_API_FLAG_RAW_SMS_ROM  0x00000080u
#define EVO_API_FLAG_FUJINET_TCP 0x00000100u
#define EVO_API_FLAG_LCD_STRIPE  0x00000200u
#define EVO_API_FLAG_AI_ASYNC    0x00000400u
#define EVO_API_FLAG_ARCADE_PCM  0x00000800u
#define EVO_API_FLAG_PARROT_LIST 0x00001000u
#define EVO_API_FLAG_EXPANSION_IO 0x00002000u
#define EVO_API_FLAG_SGM         0x00004000u
#define EVO_API_FLAG_SGM_AY      0x00008000u
#define EVO_API_FLAG_PICO9918    0x00010000u
#define EVO_API_FLAG_LAUNCH_MEDIA 0x00020000u
#define EVO_API_FLAG_APP_MENU    0x00040000u
#define EVO_API_FLAG_DEV_TOOLS   0x00080000u
#define EVO_API_FLAG_IGM_DRAW    0x00100000u
#define EVO_API_FLAG_LAUNCH_ROM  0x00200000u
#define EVO_API_FLAG_RAW_KEYBOARD 0x00400000u
#define EVO_API_FLAG_LAUNCH_SETTINGS 0x00800000u
#define EVO_API_FLAG_VIC20_MEDIA 0x01000000u
#define EVO_API_FLAG_LEGACY_STREAM 0x02000000u
#define EVO_API_FLAG_TI99_DISK     0x04000000u
#define EVO_API_FLAG_C64_MEDIA     0x08000000u
#define EVO_API_FLAG_C64_DRIVE     0x10000000u
#define EVO_API_FLAG_C64_SETUP     0x20000000u
#define EVO_API_FLAG_C64_VBLANK    0x40000000u
#define EVO_API_FLAG_C64_ESP_DRIVE 0x80000000u
#define EVO_API_LAUNCH_MEDIA_CAP 256u
#define EVO_API_DEV_TIMING_CAP 512u

enum { EVO_IGM_MAIN, EVO_IGM_SAVE, EVO_IGM_LOAD, EVO_IGM_CONTROLS,
       EVO_IGM_VIC20_MAIN, EVO_IGM_VIC20_MOUNT, EVO_IGM_VIC20_CONFIG, EVO_IGM_VIC20_RAM,
       EVO_IGM_PENCIL_MAIN, EVO_IGM_PENCIL_TAPE, EVO_IGM_PENCIL_PROGRAMS, EVO_IGM_PENCIL_POSITION,
       EVO_IGM_TI99_MAIN, EVO_IGM_TI99_DISK, EVO_IGM_C64_MAIN, EVO_IGM_C64_DRIVE,
       EVO_IGM_C64_CONFIG, EVO_IGM_C64_MENU, EVO_IGM_NATIVE_BASIC };
#define EVO_IGM_BEGIN 0x80u
/* Native apps with IGM_DRAW can claim MENU taps by passing their title as
 * status on this page. Other arguments are zero. No screen is drawn. */
#define EVO_IGM_REGISTER_NATIVE 0x100u
/* Descriptor-based emulator launch. See docs/EMULATORS.md. */
#define EVO_PACK_ACTION(settings) ((settings) & 3u)
#define EVO_PACK_PLATFORM(settings) (((settings) >> 16) & 4095u)
enum { EVO_PACK_MEDIA=1, EVO_PACK_CONFIGURE=2, EVO_PACK_POWER_ON=3 };

/* Native launch_settings capability for the shared menu without state slots. */
#define EVO_NATIVE_IGM_BASIC 1u
#define EVO_NATIVE_ESP_MODULE (1u << 2)
#define EVO_NATIVE_ADAM_KEYBOARD (1u << 3)
#define EVO_NATIVE_FUJINET (1u << 4)
#define EVO_NATIVE_PICO_IO (1u << 5) /* checked writes and extended register policy */
#define EVO_NATIVE_V9938 (1u << 6) /* base VDP, independent of F18A unlock */
#define EVO_NATIVE_HID (1u << 7)
#define EVO_NATIVE_KEYBOARD (1u << 8)
#define EVO_NATIVE_GAMEPAD (1u << 9)
#define EVO_NATIVE_GAMEPAD_MAP (1u << 10)
#define EVO_NATIVE_USB_DIAGNOSTICS (1u << 11)
#define EVO_NATIVE_LAUNCH_EVO (1u << 13) /* Local SD native app handoff */
#define EVO_NATIVE_SD_PATHS (1u << 12) /* Native SD absolute and parent paths */

#define EVO_DIR_PATH_CAP 1024u /* Absolute SD path including NUL */
#define EVO_DIR_NAME_CAP 256u
typedef struct {
    char name[EVO_DIR_NAME_CAP]; /* NUL-terminated basename */
    uint32_t size;             /* Bytes, zero for directories */
    uint32_t is_dir;           /* 1 for directories, 0 for files */
} EvoDirEntry_t;
enum { EVO_DIR_ERROR = -1, EVO_DIR_END = 0, EVO_DIR_ENTRY = 1 };
enum { EVO_FN_COMMAND, EVO_FN_READ, EVO_FN_STATUS, EVO_FN_PEEK, EVO_FN_RESET,
       EVO_FN_TIME, EVO_FN_ADAPTER };
typedef struct { uint8_t century, year, month, day, hour, minute, second; } EvoFnTime;
typedef struct { uint8_t enabled, status; char ip[20]; } EvoFnAdapter;
#define EVO_FN_PACKET_MAX 1024u
#define EVO_FN_GATEWAY 15u
/* NABU-only launch_settings capability. Only the fixed cycle IDs are exposed. */
#define EVO_NABU_NETWORK (1u << 16)
#define EVO_NABU_STORE (1u << 17)
#define EVO_NABU_LCD (1u << 18)
#define EVO_NABU_CHANNEL (1u << 19)
#define EVO_NABU_ISHKUR (1u << 20)
#define EVO_NABU_CLOUD (1u << 21)

/* Optional NABU front panel. No app-supplied names or LCD coordinates. */
enum { NABU_LCD_LOCAL, NABU_LCD_CYCLE, NABU_LCD_CPM, NABU_LCD_TCP };
enum { NABU_LCD_READY, NABU_LCD_WAIT, NABU_LCD_ERROR };
enum { NABU_IO_READ=1, NABU_IO_WRITE=2, NABU_IO_ERROR=4 };
typedef struct {
    uint32_t segment, bytes;
    uint32_t disk_bytes[2], record[2]; /* 128-byte record, one-based, 0 = idle since boot */
    uint8_t mode, cycle, status, lamps;
    uint8_t disk_io[2], protected_mask, link_io;
    uint8_t retronet, socket_open, sgm_ay;
} EvoNabuPanel_t;
#define EVO_NABU_FILE_MAX (104u * 1024u)
#define EVO_NABU_TIME_ID 0x7fffffu
enum { EVO_VIC20_LAUNCH_MEDIA, EVO_VIC20_PICK_DISK, EVO_VIC20_PICK_TAPE };
enum { EVO_LEGACY_LAUNCH_MEDIA, EVO_PENCIL2_PICK_TAPE, EVO_TI99_PICK_DISK, EVO_TI99_LAUNCH_DISK,
       EVO_C64_LAUNCH_MEDIA, EVO_C64_PICK_DISK };
#define EVO_C64_BOOT_MEDIA 1u
#define EVO_C64_BOOT_DISK  2u

#define EVO_PORT_SGM_AY_SELECT   0x50u
#define EVO_PORT_SGM_AY_WRITE    0x51u
#define EVO_PORT_SGM_AY_READ     0x52u
#define EVO_PORT_PICO9918_DATA   0xBEu
#define EVO_PORT_PICO9918_CTRL   0xBFu
#define EVO_LCD_STRIPE_BYTES (320u * 8u * 2u)
#define EVO_TCP_HOST_CAP 128u
#define EVO_TCP_READ_MAX 256u
#define EVO_TCP_WRITE_MAX 240u

enum {
    EVO_TCP_ERROR = -1,
    EVO_TCP_CLOSED = -2
};
#define EVO_API_LIST_MAX_ENTRIES  256u
#define EVO_API_LIST_MAX_STRIDE   256u
#define EVO_API_LIST_EXT_CAP      16u

enum {
    EVO_HTTPS_ROM_OK = 0,
    EVO_HTTPS_ROM_NO_LINK = -1,
    EVO_HTTPS_ROM_OFFLINE = -2,
    EVO_HTTPS_ROM_DOWNLOAD = -3,
    EVO_HTTPS_ROM_INVALID = -4,
    EVO_HTTPS_ROM_STORAGE = -5,
    EVO_HTTPS_ROM_CONNECT = -6,
    EVO_HTTPS_ROM_SIZE = -7,
    EVO_HTTPS_ROM_TLS = -8,
    EVO_HTTPS_ROM_NO_RESPONSE = -9
};
#define EVO_API_FLAG_ADDRESSED_TILES 0x00000008u
#define EVO_VDP_ADDRESSED_TILES 0x05u /* Standalone video-only tile packet. */
#define EVO_VDP_ADDRESSED_TILES_MAX 256u
#define EVO_API_MAX_FILES      16u

/* Bounded, certificate-verified Gemini chat endpoint. Negative results are
 * transport/argument errors, or minus the provider's HTTP status. */
#define EVO_AI_REQUEST_MAX 8192u
#define EVO_AI_RESPONSE_MAX 8192u
#define EVO_AI_KEY_MAX 128u
/* A poll immediately after a failed async start can report one of these. */
enum {
    EVO_AI_START_WIFI_DISABLED = -10,
    EVO_AI_START_CHANNEL = -11,
    EVO_AI_START_ESP_VERSION = -12,
    EVO_AI_START_ESP_NO_REPLY = -13,
    EVO_AI_START_ESP_REFUSED = -14,
    EVO_AI_START_UPLOAD = -15,
    EVO_AI_START_LAUNCH = -16
};
/* Async reply failures distinct from the original generic transport error. */
enum {
    EVO_AI_REPLY_LINK = -20,
    EVO_AI_REPLY_TRANSFER = -21,
    EVO_AI_REPLY_TIMEOUT = -22,
    EVO_AI_REPLY_CONNECT = -23,
    EVO_AI_REPLY_MEMORY = -24,
    EVO_AI_REPLY_HTTP_IO = -25,
    EVO_AI_REPLY_WIFI = -26,
    EVO_AI_REPLY_DNS = -27,
    EVO_AI_REPLY_TLS = -28,
    EVO_AI_REPLY_TCP = -29,
    EVO_AI_REPLY_TLS_TIMEOUT = -30
};
/* Optional TLS diagnostics encode the source and 24-bit SDK diagnostic. */
#define EVO_AI_REPLY_TLS_MBEDTLS_BASE 0x1000000
#define EVO_AI_REPLY_TLS_VERIFY_BASE  0x2000000
#define EVO_AI_REPLY_TLS_ESP_BASE     0x3000000
#define EVO_AI_REPLY_TLS_DETAIL_MASK  0xFFFFFF
#define EVO_AI_REPLY_TLS_DETAIL_MAX   0x3FFFFFF
#define EVO_AI_REPLY_TCP_ERRNO_BASE   0x4000000
#define EVO_AI_REPLY_TCP_ESP_BASE     0x5000000
#define EVO_AI_REPLY_TCP_DETAIL_MAX   0x500FFFF
/* file_open mode modifier: use the app's actual launch directory rather
 * than the SD save overlay for a TNFS/FTP app. Normal relative-path and
 * mount confinement still applies. Strip this bit before FatFs/ESP modes. */
#define EVO_FILE_LAUNCH_STORAGE 0x40u
#define EVO_FILE_SIBLING_SAVE 0x80u /* Fixed, launch-folder-scoped NES save slots. */

/* The second 1 MiB internal-flash bank is a firmware-managed, single-owner
 * application payload.  A valid payload is mapped read-only/executable so a
 * large app can XIP code and constant assets while keeping AXI SRAM for live
 * state.  It never becomes privileged and cannot address firmware flash. */
#define EVO_ASSET_CACHE_BASE         0x08100000u
#define EVO_ASSET_CACHE_BYTES        (1024u * 1024u)
#define EVO_ASSET_CACHE_HEADER_BYTES 256u
#define EVO_ASSET_CACHE_CAPACITY     (EVO_ASSET_CACHE_BYTES - EVO_ASSET_CACHE_HEADER_BYTES)
#define EVO_ASSET_CACHE_FLAG_VALID   0x00000001u
#define EVO_ASSET_CACHE_FLAG_EXECUTABLE 0x00000002u

/* Stable file-operation errors returned by file_last_error(). */
typedef enum {
    EVO_FILE_ERROR_NONE = 0,
    EVO_FILE_ERROR_NOT_FOUND,
    EVO_FILE_ERROR_EXISTS,
    EVO_FILE_ERROR_INVALID_PATH,
    EVO_FILE_ERROR_PERMISSION,
    EVO_FILE_ERROR_WRITE_PROTECTED,
    EVO_FILE_ERROR_FULL,
    EVO_FILE_ERROR_MEDIA_REMOVED,
    EVO_FILE_ERROR_NOT_READY,
    EVO_FILE_ERROR_LOCKED,
    EVO_FILE_ERROR_TOO_MANY_FILES,
    EVO_FILE_ERROR_NO_MEMORY,
    EVO_FILE_ERROR_AUTH,
    EVO_FILE_ERROR_CONNECTION_LOST,
    EVO_FILE_ERROR_TIMEOUT,
    EVO_FILE_ERROR_SPI_UNAVAILABLE,
    EVO_FILE_ERROR_TRANSFER_CORRUPT,
    EVO_FILE_ERROR_SHORT_WRITE,
    EVO_FILE_ERROR_COMMIT,
    EVO_FILE_ERROR_VERIFY,
    EVO_FILE_ERROR_CLEANUP,
    EVO_FILE_ERROR_OUT_OF_RANGE,
    EVO_FILE_ERROR_UNSUPPORTED,
    EVO_FILE_ERROR_IO,
    EVO_FILE_ERROR_FIRMWARE_MISMATCH
} EvoFileError;

/* Joystick / keypad bit definitions (active HIGH). */
#define JOY_NORTH              (1u << 0u)
#define JOY_EAST               (1u << 1u)
#define JOY_SOUTH              (1u << 2u)
#define JOY_WEST               (1u << 3u)
#define JOY_FIRE               (1u << 6u)
#define KEY_ARM                (1u << 6u)

/* read_key() returns menu tokens, distinct from ASCII text input. */
#define EVO_MENU_ESCAPE        0x83u

/* poll_ingame_menu returns one accepted edge. Both triggers and Enter
 * report JOY_FIRE. MENU, Escape and either star report EVO_IGM_BACK. */
#define EVO_IGM_BACK           (1u << 7u)
#define EVO_IGM_LIST           (JOY_NORTH | JOY_SOUTH | JOY_FIRE | EVO_IGM_BACK)
#define EVO_IGM_ALL            (EVO_IGM_LIST | JOY_WEST | JOY_EAST)
#define EVO_IGM_INPUT_BEGIN    (1u << 8u) /* For a custom screen without IGM_BEGIN. */

/* SN76489 latch/data helpers. */
#define SN_TONE_LATCH(ch,N)    ((uint8_t)(0x80u | ((ch) << 5u) | ((N) & 0x0Fu)))
#define SN_TONE_DATA(N)        ((uint8_t)(((N) >> 4u) & 0x3Fu))
#define SN_VOL(ch,v)           ((uint8_t)(0x90u | ((ch) << 5u) | ((v) & 0x0Fu)))
#define SN_SILENT(ch)          SN_VOL((ch), 15u)

/* Compact immediate I/O stream bytecodes for io_write(). */
#define EVO_IO_END             0x00u
#define EVO_IO_VDP_DATA        0x01u
#define EVO_IO_VDP_CTRL        0x02u
#define EVO_IO_PSG_DATA        0x03u
#define EVO_IO_VDP_REG         0x04u
#define EVO_IO_VDP_ADDR        0x05u
#define EVO_IO_VDP_DATA_RUN    0x06u
#define EVO_IO_PSG_DATA_RUN    0x07u

#define VDP_STREAM_OFFSET      0x0400u
#define VDP_STREAM_MAX         0x0400u
#define AUD_STREAM_OFFSET      0x0800u
#define AUD_STREAM_MAX         0x0400u

/* commit_frame audio timeline. Audio is synchronized by the resident physical
 * Z80, never emitted by an STM32-side PSG takeover. Byte 0 is the number of
 * VBlank states. Each state is {PSG-byte-count, raw SN76489 bytes}. The first
 * state is applied after commit_frame's VBlank wait; subsequent states are
 * applied on VBlank observations between coherent tile writes. The resident
 * implementation currently accepts at most 240 timeline bytes. */
#define EVO_AUDIO_TIMELINE_MAX 240u

/* One tone-channel step for audio_play_sequence().  Each duration tick is one
 * pass through the controlled Z80 delay loop: 30 T-states while looping and
 * 25 T-states for the final pass, including the ColecoVision M1 wait states.
 * A zero duration is invalid and is ignored by the firmware. */
struct C64DrivePacket;

typedef struct {
    uint16_t divider;
    uint16_t duration_ticks;
} EvoPsgStep_t;

/* The physical SN76489 is used as a logarithmic sampled-audio DAC. A submit
 * starts one bounded asynchronous block. Retry the same block if busy. */
#define EVO_AUDIO_PCM_RATE       11025u
#define EVO_AUDIO_PCM_MAX_SAMPLES 315u

#define EVO_ARCADE_PCM_SAMPLES 100u
#define EVO_ARCADE_PCM_BYTES (3u * EVO_ARCADE_PCM_SAMPLES)
#define EVO_ARCADE_PCM_TILES (EVO_ARCADE_PCM_SAMPLES - 1u)
#define EVO_PARROT_LIST_MAX 3000u
enum {
    EVO_PARROT_CADENCE_STANDARD = 1,
    EVO_PARROT_CADENCE_ARCADE = 2,
    EVO_PARROT_CADENCE_ARCADE_PAD2 = 3
};
typedef struct {
    uint16_t index; /* Sequential Graphics II pattern tile, 0 through 767. */
    uint8_t pattern[8];
} EvoArcadePcmTile_t;

enum {
    EVO_ARCADE_PCM_ERROR = -1,
    EVO_ARCADE_PCM_BUSY = 0,
    EVO_ARCADE_PCM_QUEUED = 1
};

/* TI-99 resident PCM and video transport. Each sample can carry one aligned
 * four-byte VRAM write or one base register write. The final sample polls input. */
#define EVO_TI99_AV UINT32_C(0x80000000)
/* C64 launch_settings capability for the same resident A/V transport. */
#define EVO_C64_TIMED_AV UINT32_C(0x80000000)
#define EVO_TI99_AV_MAX_SAMPLES 120u
#define EVO_TI99_AV_RATE 6991u
#define EVO_TI99_AV_REGISTER UINT16_C(0x8000)
typedef struct {
    uint16_t address;
    uint8_t data[4];
} EvoTi99VideoOp_t;

typedef struct {
    const uint8_t *data;
    uint32_t size;
    uint32_t capacity;
    uint32_t flags;
    uint8_t sha256[32];
} EvoAssetCacheInfo_t;

/* Read-only USB host snapshot. Index 0 is the root, 1..7 are hub ports.
 * status holds USB hub wPortStatus bits, not a voltage measurement. */
#define EVO_USB_EVENTS 24u
#define EVO_USB_PORTS 8u
enum { EVO_USB_EMPTY, EVO_USB_ENUM, EVO_USB_READY, EVO_USB_UNSUPPORTED, EVO_USB_FAILED };
enum { EVO_USB_KEYBOARD=1, EVO_USB_MOUSE=2, EVO_USB_PAD=4, EVO_USB_HUB=8 };
enum { EVO_USB_VBUS, EVO_USB_ATTACH, EVO_USB_DETACH, EVO_USB_RESET,
       EVO_USB_ONLINE, EVO_USB_ERROR, EVO_USB_PORT, EVO_USB_ID, EVO_USB_PROBE_ERROR,
       EVO_USB_HUB_STATUS, EVO_USB_RETRY, EVO_USB_UNHANDLED };
typedef struct {
    uint16_t vendor, product, revision, status;
    uint8_t speed, kinds, state, mps; /* speed 1 low, 2 full, 3 high */
    uint8_t device_class, probe, valid_id, status_valid; /* probe 1 pending, 2 done, 3 partial */
    uint32_t packets; /* successful interrupt IN data packets, no input contents */
    uint16_t usb_version;
    uint8_t attributes, power_units, interfaces, pipes, subclass, protocol;
    char manufacturer[24], model[32];
} EvoUsbDevice_t;
typedef struct {
    uint32_t ms;
    uint16_t a, b;
    uint8_t port, event, stage, reserved;
} EvoUsbEvent_t;
typedef struct {
    uint32_t ms, sequence;
    uint16_t resets, errors, hub_status;
    uint8_t active, vbus, connected, ports, stage, hub_valid;
    uint16_t hub_flags;
    uint8_t advertised_ports, hub_current_ma, power_good_units, nonremovable;
    uint16_t vbus_losses, disconnects;
    EvoUsbDevice_t device[EVO_USB_PORTS];
} EvoUsbBus_t;
typedef struct {
    EvoUsbBus_t bus;
    EvoUsbEvent_t events[EVO_USB_EVENTS]; /* newest at (sequence-1) % EVO_USB_EVENTS */
} EvoUsbDiagnostics_t;

#define EVO_HID_USB       1u
#define EVO_HID_BLUETOOTH 2u
#define EVO_MOUSE_LEFT    1u
#define EVO_MOUSE_RIGHT   2u
#define EVO_MOUSE_MIDDLE  4u
#define EVO_MOUSE_BACK    8u
#define EVO_MOUSE_FORWARD 16u

typedef struct {
    int32_t dx, dy, wheel;
    uint8_t buttons, pressed, released, connected;
    uint8_t sources, overflow, more, reserved;
} EvoMouse_t;

typedef struct {
    uint8_t usage, modifiers, pressed, source;
    uint8_t overflow, more, reserved[2];
} EvoKeyEvent_t;

/* Lock bits follow the standard HID keyboard LED report. */
#define EVO_LOCK_NUM    1u
#define EVO_LOCK_CAPS   2u
#define EVO_LOCK_SCROLL 4u
#define EVO_KEY_REPEAT_DELAY_MS 500u
#define EVO_KEY_REPEAT_RATE_MS   90u

typedef struct {
    uint8_t keys[32]; /* USB and Bluetooth keyboard usages, including modifiers */
    uint8_t modifiers, locks, repeat_usage, repeat_count;
} EvoKeyboard_t;

/* USB and Bluetooth gamepads. HID buttons follow usage numbers. USB
 * Xbox pads use the layout below, with Back/View = SELECT and Start/Menu = START. */
#define EVO_GAMEPAD_COUNT 2u
#define EVO_PAD_HID         0u
#define EVO_PAD_XBOX360     1u
#define EVO_PAD_XBOX_ONE    2u
#define EVO_PAD_XBOX_SERIES 3u
#define EVO_PAD_XBOX_ORIGINAL 4u
#define EVO_PAD_XBOX360_WIRELESS 5u
#define EVO_PAD_SWITCH_PRO 6u
#define EVO_PAD_PS4 7u
#define EVO_PAD_PS5 8u
#define EVO_PAD_8BITDO 9u
#define EVO_PAD_LOGITECH_D 10u
#define EVO_PAD_BT_GENERIC 11u
#define EVO_PAD_BT_XBOX 12u
#define EVO_PAD_BT_PS 13u
#define EVO_PAD_BT_SWITCH 14u
#define EVO_PAD_FORCE_BT 0x80u /* OR into player to select only its Bluetooth pad */
#define EVO_PAD_A       (1u << 0)
#define EVO_PAD_B       (1u << 1)
#define EVO_PAD_X       (1u << 2)
#define EVO_PAD_Y       (1u << 3)
#define EVO_PAD_LB      (1u << 4)
#define EVO_PAD_RB      (1u << 5)
#define EVO_PAD_SELECT  (1u << 6)
#define EVO_PAD_START   (1u << 7)
#define EVO_PAD_LS      (1u << 8)
#define EVO_PAD_RS      (1u << 9)
#define EVO_PAD_GUIDE   (1u << 10)
#define EVO_PAD_SHARE   (1u << 11)
#define EVO_PAD_LT      (1u << 12)
#define EVO_PAD_RT      (1u << 13)
#define EVO_PAD_UP      1u
#define EVO_PAD_RIGHT   2u
#define EVO_PAD_DOWN    4u
#define EVO_PAD_LEFT    8u
#define EVO_PAD_AXIS_LX  1u
#define EVO_PAD_AXIS_LY  2u
#define EVO_PAD_AXIS_RX  4u
#define EVO_PAD_AXIS_RY  8u
#define EVO_PAD_AXIS_LT 16u
#define EVO_PAD_AXIS_RT 32u
#define EVO_PAD_HAT     64u

typedef struct {
    uint32_t buttons, pressed, released; /* usages 1..32, bit 0 first */
    int16_t left_x, left_y, right_x, right_y; /* positive right/down */
    uint8_t left_trigger, right_trigger; /* 0..255 */
    uint8_t dpad, dpad_pressed, dpad_released;
    uint8_t connected : 1, protocol : 7; /* EVO_PAD_* family when connected */
    uint8_t source, axes;
} EvoGamepad_t;

#define EVO_PAD_MAP_GET      0u
#define EVO_PAD_MAP_DEFAULTS 1u
#define EVO_PAD_MAP_SAVE     2u
#define EVO_PAD_BIND_COUNT   12u
#define EVO_PAD_SOURCE_MAX   50u
enum {
    EVO_PAD_BIND_UP, EVO_PAD_BIND_RIGHT, EVO_PAD_BIND_DOWN, EVO_PAD_BIND_LEFT,
    EVO_PAD_BIND_FIRE, EVO_PAD_BIND_ARM, EVO_PAD_BIND_1, EVO_PAD_BIND_2,
    EVO_PAD_BIND_STAR, EVO_PAD_BIND_HASH, EVO_PAD_BIND_SELECT, EVO_PAD_BIND_MENU
};
enum {
    EVO_PAD_SRC_OFF = 0,
    EVO_PAD_SRC_UP = 33, EVO_PAD_SRC_RIGHT, EVO_PAD_SRC_DOWN, EVO_PAD_SRC_LEFT,
    EVO_PAD_SRC_L_UP, EVO_PAD_SRC_L_RIGHT, EVO_PAD_SRC_L_DOWN, EVO_PAD_SRC_L_LEFT,
    EVO_PAD_SRC_R_UP, EVO_PAD_SRC_R_RIGHT, EVO_PAD_SRC_R_DOWN, EVO_PAD_SRC_R_LEFT,
    EVO_PAD_SRC_LT, EVO_PAD_SRC_RT, EVO_PAD_SRC_AUTO_UP, EVO_PAD_SRC_AUTO_RIGHT,
    EVO_PAD_SRC_AUTO_DOWN, EVO_PAD_SRC_AUTO_LEFT
};
/* Digital outputs, in order: Up, Right, Down, Left, Fire, Arm, keypad
 * 1, 2, *, #, Select (keypad modifier), Start (menu). Binding sources:
 * 0 disabled, 1..32 raw buttons, 33..36 D-pad, 37..40 L stick, 41..44 R
 * stick, 45/46 LT/RT, 47..50 D-pad or L stick. Directions follow URDL. */
typedef struct {
    uint16_t vendor, product;
    uint8_t protocol, deadzone; /* stick threshold percent, 10..90 */
    uint8_t bind[EVO_PAD_BIND_COUNT];
} EvoGamepadMap_t;

static inline bool evo_key_held(const EvoKeyboard_t *state, uint8_t usage)
{
    return state && (state->keys[usage >> 3] & (1u << (usage & 7u)));
}

static inline bool evo_key_repeatable(uint8_t usage)
{
    return (usage >= 0x04 && usage <= 0x27) || (usage >= 0x2a && usage <= 0x38) ||
           (usage >= 0x49 && usage <= 0x52) || (usage >= 0x54 && usage <= 0x57) ||
           (usage >= 0x59 && usage <= 0x63) || usage == 0x67;
}

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t struct_size;
    uint32_t flags;

    const char *firmware_name;
    const char *firmware_version;

    uint8_t *input;
    uint8_t *prev_input;

    uint8_t *vdp_stream;
    uint32_t vdp_stream_size;
    uint8_t *aud_stream;
    uint32_t aud_stream_size;

    void     (*poll_input)(void);
    void     (*commit_frame)(uint16_t vdp_len, uint16_t aud_len);
    void     (*commit_vdp_nowait)(uint16_t vdp_len);

    uint32_t (*get_tick)(void);
    void     (*delay_ms)(uint32_t ms);

    void     (*vdp_init_text)(void);
    void     (*vdp_write)(uint16_t vram_addr, const uint8_t *data, uint16_t len);
    void     (*vdp_set_write_addr)(uint16_t vram_addr);
    void     (*vdp_write_data)(uint8_t value);
    void     (*vdp_write_ctrl)(uint8_t value);
    void     (*vdp_write_reg)(uint8_t reg, uint8_t value);
    void     (*vdp_write_data_run)(const uint8_t *data, uint16_t len);

    void     (*psg_write)(uint8_t value);
    void     (*psg_write_run)(const uint8_t *data, uint16_t len);
    void     (*psg_tone)(uint8_t channel, uint16_t note_n, uint8_t volume);
    void     (*psg_silence)(uint8_t channel);
    void     (*psg_mute)(void);
    void     (*audio_beep)(uint16_t note_n, uint8_t frames);

    void     (*io_write)(const uint8_t *ops, uint16_t len);

    bool     (*bt_read_text)(char *out);
    bool     (*bt_read_menu)(char *out);
    void     (*bt_clear_text)(void);

    bool     (*vdp_nmi_sync)(void);

    /* File System Access */
    void*    (*file_open)(const char *path, uint8_t mode);
    bool     (*file_close)(void *file);
    uint32_t (*file_read)(void *file, void *buf, uint32_t btr);
    uint32_t (*file_write)(void *file, const void *buf, uint32_t btw);
    bool     (*file_seek)(void *file, uint32_t offset);
    uint32_t (*file_size)(void *file);

    /* Blocking, sub-frame PSG tone sequence. */
    void     (*audio_play_sequence)(const EvoPsgStep_t *steps, uint16_t count);

    /* Non-blocking signed 8-bit mono PCM through the cartridge-port PSG. */
    bool     (*audio_submit_pcm_s8)(const int8_t *samples, uint16_t count);

    /* Optional application LCD drawing. Coordinates use the native 320x240
     * landscape surface; colours are RGB565. */
    bool     (*lcd_is_enabled)(void);
    void     (*lcd_fill_screen)(uint16_t color);
    void     (*lcd_fill_rect)(uint16_t x0, uint16_t y0,
                              uint16_t x1, uint16_t y1, uint16_t color);
    void     (*lcd_draw_string)(uint16_t x, uint16_t y, const char *str,
                                uint16_t color, uint16_t bg, uint8_t size);

    /* With APP_MENU, take one released MENU tap for the app's own menu.
     * Otherwise the firmware opens its common menu. A one-second hold
     * forces a return to the browser in either mode. */
    bool     (*menu_pressed)(void);

    /* Keyboard queues include USB and Bluetooth. Native apps must explicitly
     * request physical ADAM input with evo_enable_adam_keyboard(). */
    bool     (*read_text)(char *out);
    bool     (*read_key)(char *out);
    void     (*clear_input)(void);

    /* Read-only high-resolution monotonic clock. Applications must use this
     * gateway instead of accessing privileged Cortex-M debug registers. */
    uint32_t (*get_cycle_count)(void);

    /* Terminate the unprivileged app through the sandbox. This callback does
     * not return; firmware resumes at the browser cleanup boundary. */
    void     (*exit_app)(void);

    /* Error for the most recent file operation. */
    uint32_t (*file_last_error)(void);

    /* Query/install the dedicated Bank-2 asset cache.  Installation consumes
     * an existing read-only file handle, verifies expected_sha256 before any
     * erase, and makes a successful payload directly readable through data.
     * Firmware binds the cache to the SHA-256 of the complete .evo image. */
    bool     (*asset_cache_info)(EvoAssetCacheInfo_t *out);
    bool     (*asset_cache_install)(void *file,
                                    const uint8_t expected_sha256[32]);
    int32_t  (*ai_chat)(const char *key, const char *request_json,
                        char *response_json, uint32_t capacity);
    /* Installs the ROM declared by the local app's .romlink sidecar.
     * Scratch belongs to the app and is overwritten during verification. */
    int32_t  (*https_fetch_rom)(void *scratch, uint32_t capacity);
    /* List launch files by extension. EVO_NATIVE_SD_PATHS also accepts
     * a directory-qualified SD filter such as "/Music/.sid".
     * Returns the count, or -1. Each output slot is a NUL-terminated name. */
    int32_t  (*file_list_launch)(const char *extension, char *names,
                                 uint32_t count, uint32_t stride);
    /* One outgoing FujiNet TCP connection per app. Read returns bytes,
     * zero when idle, or a negative EVO_TCP_* result. */
    bool     (*tcp_open)(const char *host, uint16_t port);
    int32_t  (*tcp_read)(void *data, uint32_t capacity);
    bool     (*tcp_write)(const void *data, uint32_t length);
    void     (*tcp_close)(void);
    /* Draw eight 320-pixel rows of big-endian RGB565 on the cartridge LCD. */
    void     (*lcd_write_stripe)(uint16_t y, const uint8_t *pixels);
    /* One Gemini request per app. Poll returns zero while pending, bytes
     * written for a finished reply, or a negative transport/HTTP result.
     * Start copies request data before returning. Cancel discards the job. */
    bool     (*ai_start)(const char *key, const char *request_json);
    int32_t  (*ai_poll)(char *response_json, uint32_t capacity);
    void     (*ai_cancel)(void);
    /* Queue 100 ordered triples of SN volume latches and up to 99 pattern
       tiles. The resident driver starts when two packets are queued. */
    int32_t  (*arcade_pcm_queue)(const uint8_t *volume,
                                 const EvoArcadePcmTile_t *tiles, uint16_t tile_count);
    void     (*arcade_pcm_stop)(void);
    int32_t  (*parrot_list_queue)(const uint8_t *list, uint16_t size, uint8_t cadence);
    /* Optional physical expansion I/O. Check EVO_API_FLAG_EXPANSION_IO and
     * the hardware flag. IN returns a byte or -1. OUT returns true on success.
     * The first Pico9918 control byte is buffered until its second byte. */
    int32_t  (*port_in)(uint8_t port);
    bool     (*port_out)(uint8_t port, uint8_t value);
    /* EVO_API_FLAG_LAUNCH_MEDIA supplies the file relative to the platform
     * root. Check EVO_API_FLAG_LAUNCH_ROM first because both can be set.
     * Neither flag means no selected media. See docs/EMULATORS.md. */
    const char *launch_media;
    /* Render the firmware's native IGM for a cooperating emulator.
     * Add EVO_IGM_BEGIN to the first page draw after entering the menu. */
    void     (*draw_ingame_menu)(uint32_t page, uint32_t selected,
                                 uint32_t occupied_slots, const char *status);
    /* DEV_TOOLS receives MSX snapshots or fixed NABU events in firmware RAM.
     * Firmware writes the summary only after the sandbox exits. */
    bool     (*publish_timing)(const char *data, uint32_t size);
    /* EVO_API_FLAG_LAUNCH_ROM supplies the bytes and size directly in RAM. */
    const uint8_t *launch_rom;
    uint32_t launch_rom_size;
    /* Copy a raw HID key bitmap and modifier byte into app memory. */
    void     (*keyboard_snapshot)(uint8_t pressed[32], uint8_t *modifiers);
    /* Platform-defined settings selected by the browser for this launch. */
    uint32_t launch_settings;
    /* Open the selected launch file or a disk/tape explicitly picked by the player. */
    void *(*vic20_open_media)(uint32_t source);
    void *(*open_legacy_media)(uint32_t source);
    /* Saves validated C64 options to its own System/machine.ini. */
    bool (*c64_save_setup)(uint32_t options);
    /* Poll the physical VDP's frame flag once without waiting for an edge. */
    bool (*c64_poll_vblank)(void);
    /* Start, exchange one bounded SPI packet, or stop the ESP32 drive. */
    bool (*c64_drive_io)(uint32_t action, const struct C64DrivePacket *request,
                         struct C64DrivePacket *response);
    /* TI-99 and C64 advertise this extension through launch_settings. */
    int32_t (*ti99_av_queue)(const int8_t *pcm, uint16_t samples,
                             const EvoTi99VideoOp_t *video, uint16_t ops);
    /* Menu-only input. Pass an action mask, or zero on exit to consume
       the last press before handing control back to the game. */
    uint32_t (*poll_ingame_menu)(uint32_t actions);
    /* Present for EVO_NABU_NETWORK. Returns bytes received or a negative error. */
    int32_t (*nabu_fetch)(uint32_t cycle, uint32_t id, void *data, uint32_t capacity);
    /* EVO_NABU_STORE. Metadata operations confined to the NABU RetroNET folder. */
    int32_t (*nabu_store)(uint32_t op, const char *path, void *extra, uint32_t arg);
    /* EVO_NABU_LCD. Consumed synchronously. */
    void (*nabu_lcd)(const EvoNabuPanel_t *panel);
    /* Native apps advertising EVO_NATIVE_ESP_MODULE only. See evo_esp.h. */
    uint32_t (*esp_module)(uint32_t action, uint32_t arg, void *buffer, uint32_t size);
    /* Optional, native apps only. Enable before the first poll. */
    bool (*enable_adam_keyboard)(void);
    /* Reserved emulator fields. Keep the same offsets as the firmware. */
    char vic20_pick_label[21];
    /* Also available to native apps with EVO_NATIVE_PICO_IO. */
    bool (*vdp_write_checked)(uint16_t address, const uint8_t *data, uint16_t length);
    /* Native apps with EVO_NATIVE_FUJINET. See evo_fujinet.h. */
    int32_t (*fujinet)(uint32_t action, uint32_t unit, void *packet, uint32_t size);
    /* EVO_NATIVE_HID. Each call consumes at most one buffered event. */
    bool (*read_mouse)(EvoMouse_t *out);
    bool (*read_key_event)(EvoKeyEvent_t *out);
    /* EVO_NATIVE_KEYBOARD. Sampling consumes only the pending repeat count. */
    bool (*read_keyboard)(EvoKeyboard_t *out);
    /* EVO_NATIVE_GAMEPAD. Per-player edge masks are independent of poll_input. */
    bool (*read_gamepad)(uint8_t player, EvoGamepad_t *out);
    bool (*gamepad_map)(uint8_t player, uint8_t op, EvoGamepadMap_t *map);
    bool (*usb_diagnostics)(EvoUsbDiagnostics_t *out);
    /* EVO_NATIVE_LAUNCH_EVO. Success exits immediately. Failure returns false.
     * NULL returns to the browser, "" relaunches the current SD app. */
    bool (*launch_evo)(const char *path);
    bool (*launch_evo_return)(const char *path, const char *return_path);
    /* One live SD cursor per app. Open "/" for the root. Read until END. */
    bool (*dir_open)(const char *path);
    int32_t (*dir_read)(EvoDirEntry_t *entry);
    bool (*dir_close)(void);
} EvoAPI_t;

/* Controller and Bluetooth polling never require this call. The opt-in
 * lasts for this launch only. Older firmware retains its own policy. */
static inline bool evo_enable_adam_keyboard(const EvoAPI_t *api)
{
    return api && (api->flags & EVO_API_FLAG_HOST_ADAM) &&
           (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
           (api->launch_settings & EVO_NATIVE_ADAM_KEYBOARD) &&
           api->enable_adam_keyboard && api->enable_adam_keyboard();
}

/* Keep the original version-2 table size visible to previously compiled
 * apps. The appended AI callback is advertised explicitly by a capability
 * flag; old firmware never sets it and must not be read beyond the base. */
#define EVO_API_V2_BASE_SIZE ((uint16_t)offsetof(EvoAPI_t, ai_chat))

static inline bool evo_api_is_compatible(const EvoAPI_t *api)
{
    return api != NULL &&
           api->magic == EVO_API_MAGIC &&
           api->version == EVO_API_VERSION &&
           api->struct_size == EVO_API_V2_BASE_SIZE;
}

static inline bool evo_has_hid(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) && (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
           (api->launch_settings & EVO_NATIVE_HID) && api->read_mouse && api->read_key_event;
}

static inline bool evo_has_keyboard(const EvoAPI_t *api)
{
    return evo_has_hid(api) && (api->launch_settings & EVO_NATIVE_KEYBOARD) &&
           api->read_keyboard;
}

static inline bool evo_usb_diagnostics(const EvoAPI_t *api, EvoUsbDiagnostics_t *out)
{
    return out && evo_api_is_compatible(api) && (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
           (api->launch_settings & EVO_NATIVE_USB_DIAGNOSTICS) && api->usb_diagnostics &&
           api->usb_diagnostics(out);
}

static inline bool evo_has_gamepad(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) && (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
           (api->launch_settings & EVO_NATIVE_GAMEPAD) &&
           api->read_gamepad;
}

/* Players 0 and 1 prefer USB and fall back to paired Bluetooth. OR in
 * EVO_PAD_FORCE_BT for Bluetooth only. True even for a disconnected slot. */
static inline bool evo_read_gamepad(const EvoAPI_t *api, uint8_t player, EvoGamepad_t *out)
{
    return (player & ~EVO_PAD_FORCE_BT) < EVO_GAMEPAD_COUNT && out && evo_has_gamepad(api) &&
           api->read_gamepad(player, out);
}

/* Read the current or factory map before editing. Save matches its identity
 * to the connected device. Only SAVE performs synchronous SD I/O. */
static inline bool evo_gamepad_map(const EvoAPI_t *api, uint8_t player,
                                   uint8_t op, EvoGamepadMap_t *map)
{
    return (player & ~EVO_PAD_FORCE_BT) < EVO_GAMEPAD_COUNT && op <= EVO_PAD_MAP_SAVE && map &&
           evo_has_gamepad(api) && (api->launch_settings & EVO_NATIVE_GAMEPAD_MAP) &&
           api->gamepad_map && api->gamepad_map(player, op, map);
}

/* True means the snapshot is available, including when no key is down. */
static inline bool evo_read_keyboard(const EvoAPI_t *api, EvoKeyboard_t *out)
{
    if (!out) return false;
    if (evo_has_keyboard(api)) return api->read_keyboard(out);
    const EvoKeyboard_t empty = {0};
    *out = empty;
    return false;
}

/* False means no new event. Held buttons and connection are still valid. */
static inline bool evo_read_mouse(const EvoAPI_t *api, EvoMouse_t *out)
{
    if (!out) return false;
    if (evo_has_hid(api)) return api->read_mouse(out);
    const EvoMouse_t empty = {0};
    *out = empty;
    return false;
}

static inline bool evo_read_key_event(const EvoAPI_t *api, EvoKeyEvent_t *out)
{
    return out && evo_has_hid(api) && api->read_key_event(out);
}

static inline bool evo_api_has_launch_evo(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) && (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
           (api->launch_settings & EVO_NATIVE_LAUNCH_EVO) &&
           api->launch_evo && api->launch_evo_return;
}

static inline bool evo_api_has_ai_chat(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) &&
           (api->flags & EVO_API_FLAG_AI_CHAT) != 0u && api->ai_chat != NULL;
}

static inline bool evo_api_has_ai_async(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) &&
           (api->flags & EVO_API_FLAG_AI_ASYNC) != 0u &&
           api->ai_start != NULL && api->ai_poll != NULL && api->ai_cancel != NULL;
}

static inline bool evo_api_has_expansion_io(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) &&
           (api->flags & EVO_API_FLAG_EXPANSION_IO) != 0u &&
           api->port_in != NULL && api->port_out != NULL;
}

#endif /* EVO_API_H */
