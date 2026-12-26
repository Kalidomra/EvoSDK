#ifndef EVO_FLASH_H
#define EVO_FLASH_H
#include "evo_api.h"

/* Flash builds place all engine code and constants in Bank 2 by default. */
#ifdef EVO_FLASH_BUILD
#define EVO_FLASH_CODE __attribute__((section(".flash.code"), noinline))
#define EVO_FLASH_DATA __attribute__((section(".flash.data"), aligned(4)))
#else
#define EVO_FLASH_CODE
#define EVO_FLASH_DATA
#endif

typedef struct {
    uint32_t magic;
    uint16_t version, header_bytes;
    uint32_t total_bytes, engine_bytes, entry_offset;
    uint32_t asset_offset, cached_bytes, asset_bytes, block_bytes;
    uint8_t asset_sha256[32];
    char asset_name[64];
    uint8_t reserved[124];
} EvoFlashHeader;

#ifdef EVO_FLASH_BUILD
extern uint8_t __stage2_heap_start__[], __stage2_heap_end__[];

static inline const EvoFlashHeader *evo_flash_header(void)
{
    return (const EvoFlashHeader *)EVO_ASSET_CACHE_BASE;
}

/* Zero-copy access only when the entire range resides in the cached prefix. */
static inline const uint8_t *evo_flash_view(uint32_t offset, uint32_t size)
{
    const EvoFlashHeader *h = evo_flash_header();
    if (offset > h->cached_bytes || size > h->cached_bytes - offset) return NULL;
    return (const uint8_t *)h + h->asset_offset + offset;
}

/* Pass an open .evd handle for reads extending beyond the cached bytes. */
static inline bool evo_flash_read(const EvoAPI_t *api, void *file, uint32_t offset,
                                  void *destination, uint32_t size)
{
    const EvoFlashHeader *h = evo_flash_header();
    if ((!destination && size) || offset > h->asset_bytes || size > h->asset_bytes - offset)
        return false;
    uint8_t *out = (uint8_t *)destination;
    if (offset < h->cached_bytes) {
        uint32_t n = h->cached_bytes - offset;
        if (n > size) n = size;
        const uint8_t *p = evo_flash_view(offset, n);
        for (uint32_t i = 0; i < n; ++i) out[i] = p[i];
        offset += n;
        size -= n;
        if (!size) return true;
        out += n;
    }
    if (!size) return true;
    if (!file || !api->file_seek(file, offset)) return false;
    while (size) {
        uint32_t n = api->file_read(file, out, size);
        if (!n || n > size) return false;
        out += n;
        size -= n;
    }
    return true;
}
#endif
#endif
