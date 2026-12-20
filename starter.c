/* Standalone Evo API v2 entry. The application owns all timing and I/O. */
#include "evo_api.h"

extern uint32_t __bss_start__[], __bss_end__[];

__attribute__((section(".text.entry")))
void _start(const EvoAPI_t *api) {
    if (!evo_api_is_compatible(api)) return;
    for (volatile uint32_t *p = __bss_start__; p < __bss_end__; ++p)
        *p = 0;

    static const uint8_t message[] = "FIRE FOR TONE   ARM TO EXIT";
    api->vdp_init_text();
    api->vdp_write(0x1800 + 11 * 32 + 2, message, sizeof message - 1);

    bool sounding = false;
    for (;;) {
        api->poll_input();
        if (api->input[2] & KEY_ARM) break;
        bool fire = (api->input[0] & JOY_FIRE) != 0;
        if (fire != sounding) {
            if (fire) api->psg_tone(0, 254, 5);
            else api->psg_silence(0);
            sounding = fire;
        }
        api->commit_frame(0, 0);
    }
    api->psg_mute();
}
