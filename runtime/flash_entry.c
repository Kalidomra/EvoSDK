#include "evo_flash.h"

extern uint32_t __stage2_data_load__[], __stage2_data_start__[], __stage2_data_end__[];
extern uint32_t __bss_start__[], __bss_end__[];
extern void _start(const EvoAPI_t *api);

/* No initialized globals are usable until the flash load image is copied. */
__attribute__((section(".text.flash_entry")))
void evo_flash_entry(const EvoAPI_t *api)
{
    const uint32_t *src = __stage2_data_load__;
    for (volatile uint32_t *p = __stage2_data_start__; p < __stage2_data_end__; ++p)
        *p = *src++;
    for (volatile uint32_t *p = __bss_start__; p < __bss_end__; ++p)
        *p = 0;
    _start(api);
}
