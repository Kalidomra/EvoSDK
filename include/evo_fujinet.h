#ifndef EVO_FUJINET_H
#define EVO_FUJINET_H

#include "evo_api.h"

/* Native EvoSD FujiNet units 0 and 1. Unit 15 is the utility gateway. */
enum {
    EVO_FN_READY = 1, EVO_FN_CONNECTED = 2, EVO_FN_ERROR = 4, EVO_FN_PENDING = 8,
    EVO_FN_OK = 1, EVO_FN_EOF = 136, EVO_FN_GENERAL = 144,
    EVO_FN_DISCONNECTED = 207, EVO_FN_PARSE_ERROR = 213
};

typedef struct {
    uint16_t waiting;
    uint8_t connected, error;
} EvoFnStatus;

static inline bool evo_fn_available(const EvoAPI_t *api)
{
    return evo_api_is_compatible(api) && (api->flags & EVO_API_FLAG_LAUNCH_SETTINGS) &&
           (api->launch_settings & EVO_NATIVE_FUJINET) && api->fujinet;
}

static inline bool evo_fn_adapter(const EvoAPI_t *api, EvoFnAdapter *out)
{
    return evo_fn_available(api) && out &&
        api->fujinet(EVO_FN_ADAPTER, EVO_FN_GATEWAY, out, sizeof *out) == (int32_t)sizeof *out;
}

static inline bool evo_fn_time(const EvoAPI_t *api, EvoFnTime *out)
{
    return evo_fn_available(api) && out &&
        api->fujinet(EVO_FN_TIME, EVO_FN_GATEWAY, out, sizeof *out) == (int32_t)sizeof *out;
}

/* AppKeys use ordinary app-relative files. Never access the ADAM key store. */
static inline int32_t evo_fn_appkey(const EvoAPI_t *api, uint16_t creator, uint8_t app,
                                     uint8_t key, void *data, uint32_t n, bool write)
{
    if (!evo_api_is_compatible(api) || !creator || n > 64 || (n && !data) ||
        !api->file_open || !api->file_close || !api->file_read || !api->file_write) return -1;
    char name[] = "00000000.key";
    uint32_t id = ((uint32_t)creator << 16) | ((uint32_t)app << 8) | key;
    for (int i = 7; i >= 0; --i, id >>= 4) name[i] = "0123456789ABCDEF"[id & 15];
    void *f = api->file_open(name, write ? 0x0a : 0x01);
    if (!f) return -1;
    uint32_t count = !n ? 0 : write ? api->file_write(f, data, n) : api->file_read(f, data, n);
    if (!api->file_close(f) || count > n || (write && count != n)) return -1;
    return (int32_t)count;
}

/* The first byte is the command. Returns device bits, gateway reply size,
   or -1 on failure. The firmware only reads command packets. */
static inline int32_t evo_fn_command(const EvoAPI_t *api, unsigned unit,
                                     const void *packet, uint32_t n)
{
    if (!evo_fn_available(api) || (unit > 1 && unit != EVO_FN_GATEWAY) ||
        !packet || !n || n > EVO_FN_PACKET_MAX) return -1;
    return api->fujinet(EVO_FN_COMMAND, unit, (void *)packet, n);
}

static inline int32_t evo_fn_read(const EvoAPI_t *api, unsigned unit, void *out, uint32_t n)
{
    if (!evo_fn_available(api) || (unit > 1 && unit != EVO_FN_GATEWAY) ||
        !out || !n || n > EVO_FN_PACKET_MAX) return -1;
    return api->fujinet(EVO_FN_READ, unit, out, n);
}

static inline bool evo_fn_reset(const EvoAPI_t *api, unsigned unit)
{
    return evo_fn_available(api) && (unit < 2 || unit == EVO_FN_GATEWAY) &&
           api->fujinet(EVO_FN_RESET, unit, NULL, 0) == 0;
}

/* Status starts a deferred HTTP GET. Peek only inspects current state. */
static inline bool evo_fn_get_status(const EvoAPI_t *api, unsigned unit,
                                     EvoFnStatus *status, bool passive)
{
    uint8_t bytes[4];
    if (!evo_fn_available(api) || unit > 1 || !status ||
        api->fujinet(passive ? EVO_FN_PEEK : EVO_FN_STATUS, unit, bytes, 4) != 4)
        return false;
    status->waiting = (uint16_t)(bytes[0] | (bytes[1] << 8));
    status->connected = bytes[2];
    status->error = bytes[3];
    return true;
}

static inline bool evo_fn_status(const EvoAPI_t *api, unsigned unit, EvoFnStatus *status)
{
    return evo_fn_get_status(api, unit, status, false);
}

static inline bool evo_fn_peek(const EvoAPI_t *api, unsigned unit, EvoFnStatus *status)
{
    return evo_fn_get_status(api, unit, status, true);
}

/* A single packet preserves UDP datagram boundaries. */
static inline int32_t evo_fn_write(const EvoAPI_t *api, unsigned unit,
                                   const void *data, uint32_t n)
{
    uint8_t packet[EVO_FN_PACKET_MAX];
    if (unit > 1 || !data || !n || n >= sizeof packet) return -1;
    packet[0] = 'W';
    for (uint32_t i = 0; i < n; ++i) packet[1+i] = ((const uint8_t *)data)[i];
    return evo_fn_command(api, unit, packet, n+1) < 0 ? -1 : (int32_t)n;
}

static inline bool evo_fn_text(const EvoAPI_t *api, unsigned unit, uint8_t op,
                               uint8_t mode, uint8_t translation, const char *text)
{
    uint8_t packet[EVO_FN_PACKET_MAX];
    if (unit > 1 || !text) return false;
    packet[0] = op;
    uint32_t n = 1;
    if (op == 'O') {
        if (!*text || translation > 3) return false;
        packet[n++] = mode;
        packet[n++] = translation;
    }
    while (*text) {
        if (n == sizeof packet) return false;
        packet[n++] = (uint8_t)*text++;
    }
    return evo_fn_command(api, unit, packet, n) >= 0;
}

static inline bool evo_fn_open(const EvoAPI_t *api, unsigned unit, const char *url,
                               uint8_t mode, uint8_t translation)
{
    return evo_fn_text(api, unit, 'O', mode, translation, url);
}

static inline bool evo_fn_close(const EvoAPI_t *api, unsigned unit)
{
    return unit < 2 && evo_fn_command(api, unit, "C", 1) >= 0;
}

static inline bool evo_fn_accept(const EvoAPI_t *api, unsigned unit)
{
    return unit < 2 && evo_fn_command(api, unit, "A", 1) >= 0;
}

static inline bool evo_fn_disconnect(const EvoAPI_t *api, unsigned unit)
{
    return unit < 2 && evo_fn_command(api, unit, "c", 1) >= 0;
}

static inline bool evo_fn_prefix(const EvoAPI_t *api, unsigned unit, const char *path)
{
    return evo_fn_text(api, unit, ',', 0, 0, path);
}

static inline bool evo_fn_udp_destination(const EvoAPI_t *api, unsigned unit, const char *spec)
{
    /* The device expects N:hostname:port. */
    return evo_fn_text(api, unit, 'D', 0, 0, spec);
}

static inline bool evo_fn_udp_peer(const EvoAPI_t *api, unsigned unit, char out[256])
{
    if (unit > 1 || !out || evo_fn_command(api, unit, "r", 1) < 0 ||
        evo_fn_read(api, unit, out, 256) != 256) return false;
    for (unsigned i = 0; i < 256; ++i) {
        if ((uint8_t)out[i] == 0x9b || !out[i]) {
            out[i] = 0;
            return true;
        }
    }
    return false;
}

static inline bool evo_fn_json_parse(const EvoAPI_t *api, unsigned unit)
{
    const uint8_t parser[] = {0xfc, 1};
    return unit < 2 && evo_fn_command(api, unit, parser, sizeof parser) >= 0 &&
           evo_fn_command(api, unit, "P", 1) >= 0;
}

static inline bool evo_fn_json_query(const EvoAPI_t *api, unsigned unit, const char *pointer)
{
    return evo_fn_text(api, unit, 'Q', 0, 0, pointer);
}

/* Read the entire gateway reply at the size returned by the command.
   Reset the gateway before retrying if the output buffer was too small. */
static inline int32_t evo_fn_gateway(const EvoAPI_t *api, const void *packet, uint32_t n,
                                     void *out, uint32_t capacity)
{
    int32_t size = evo_fn_command(api, EVO_FN_GATEWAY, packet, n);
    if (size <= 0) return size;
    if ((uint32_t)size > capacity || !out) return -1;
    return evo_fn_read(api, EVO_FN_GATEWAY, out, size) == size ? size : -1;
}

#endif
