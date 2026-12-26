#include "evo_flash.h"
#include "evx_manifest.h"

/* This launcher and its final manifest are hashed together by the firmware. */
static const struct {
    char tag[8];
    uint32_t bytes;
    uint8_t digest[32];
    char filename[64];
} manifest __attribute__((section(".manifest"), used)) = {
    "EVOXIP02", EVX_BYTES, EVX_DIGEST, EVX_NAME
};
_Static_assert(sizeof(EvoFlashHeader) == 256, "EVX header layout");

static void message(const EvoAPI_t *api, const char *line)
{
    uint8_t row[32];
    for (unsigned i = 0; i < 32; ++i) row[i] = *line ? *line++ : ' ';
    api->vdp_write(0x1800 + 11 * 32, row, sizeof row);
    api->commit_frame(0, 0);
}

static bool installed(const EvoAPI_t *api)
{
    EvoAssetCacheInfo_t info;
    const unsigned flags = EVO_ASSET_CACHE_FLAG_VALID | EVO_ASSET_CACHE_FLAG_EXECUTABLE;
    if (!api->asset_cache_info(&info) || (info.flags & flags) != flags ||
        info.data != (const uint8_t *)EVO_ASSET_CACHE_BASE || info.size != manifest.bytes ||
        info.size <= sizeof(EvoFlashHeader) || info.size > EVO_ASSET_CACHE_CAPACITY) return false;
    for (unsigned i = 0; i < 32; ++i)
        if (info.sha256[i] != manifest.digest[i]) return false;
    const EvoFlashHeader *h = (const EvoFlashHeader *)info.data;
    return h->magic == 0x31585645u && h->version == 2 && h->header_bytes == sizeof *h &&
           h->total_bytes == info.size && h->entry_offset == sizeof *h && h->engine_bytes >= 2 &&
           h->asset_offset >= sizeof *h && h->asset_offset <= info.size &&
           h->engine_bytes <= h->asset_offset - sizeof *h &&
           h->cached_bytes == info.size - h->asset_offset && h->cached_bytes <= h->asset_bytes;
}

static const char *prepare(const EvoAPI_t *api)
{
    if (!api->asset_cache_info || !api->asset_cache_install) return "Flash API unavailable";
    if (EVX_ASSET_BYTES) {
        void *f = api->file_open(EVX_ASSET_NAME, 1);
        if (!f) return "Missing EVD data file";
        bool ok = api->file_size(f) == EVX_ASSET_BYTES;
        if (!api->file_close(f) || !ok) return "Invalid EVD data file";
    }
    if (installed(api)) return NULL;
    void *f = api->file_open(manifest.filename, 1);
    if (!f) return "Missing EVX engine";
    bool ok = api->file_size(f) == manifest.bytes;
    if (ok) {
        message(api, "Installing EVX - keep power on");
        ok = api->asset_cache_install(f, manifest.digest);
    }
    if (!api->file_close(f) || !ok) return "EVX install failed";
    return installed(api) ? NULL : "EVX verification failed";
}

__attribute__((section(".text.entry")))
void _start(const EvoAPI_t *api)
{
    if (!evo_api_is_compatible(api)) return;
    api->psg_mute();
    api->vdp_init_text();
    message(api, "Loading...");
    const char *error = prepare(api);
    if (error) {
        message(api, error);
        api->delay_ms(3000);
        return;
    }
    typedef void (*Entry)(const EvoAPI_t *);
    ((Entry)(uintptr_t)(EVO_ASSET_CACHE_BASE + sizeof(EvoFlashHeader) + 1u))(api);
    api->psg_mute();
}
