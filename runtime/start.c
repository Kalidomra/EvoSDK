#include "evo.h"

extern uint32_t __bss_start__[], __bss_end__[];
void evo_begin(const EvoAPI_t *api);
bool evo_step(void);

__attribute__((section(".text.entry")))
void _start(const EvoAPI_t *api) {
    if (!evo_api_is_compatible(api) || api->vdp_stream_size < VDP_STREAM_MAX)
        return;

#ifndef EVO_FLASH_BUILD
    /* Flash projects initialize both sections in flash_entry.c. */
    for (volatile uint32_t *p = __bss_start__; p < __bss_end__; ++p)
        *p = 0;
#endif

    evo_begin(api);
    while (evo_step()) {}
    api->psg_mute();
}
