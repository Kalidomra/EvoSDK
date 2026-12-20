#pragma once
#include <stdint.h>
/* Native v2 SDK extension. Each app defines its own payload schema. */
enum { EVO_ESP_OPEN=1, EVO_ESP_WRITE, EVO_ESP_PRIME, EVO_ESP_CLOSE, EVO_ESP_FETCH, EVO_ESP_SUBMIT,
       EVO_ESP_VDP_POLL, /* (0,NULL,0): unavailable=0, clear=1, VBlank latched=2 */
       /* PUMP takes no arguments. 0 unavailable, 1 pending, 2 ready for
          the normal validated FETCH. Never submits another guest step. */
       EVO_ESP_PUMP,
       /* Same STEP as SUBMIT. Return once UART has accepted all bytes.
          Use only after PUMP confirms support on a previous request. */
       EVO_ESP_SUBMIT_FIFO,
       /* Bind AXI bytes (borrowed for this session) at offset zero, then
          append exactly one 16 KiB bank per STORE. No firmware pointer
          is exposed, only the active signed module may request a line. */
       EVO_ESP_ROM_BIND, EVO_ESP_ROM_STORE,
       /* (0,NULL,0) after failed OPEN. No raw transport data or pointers. */
       EVO_ESP_OPEN_STATUS,
       /* Physical SGM only, no SPI buffer. Query with 0x10000, otherwise
          (register << 8) | data, NULL, 0. Returns one on success. */
       EVO_ESP_AY_PAIR,
       /* Full-duplex worker. BEGIN parks until NEXT grants DMA. Each
          NEXT sends the following input and retrieves the prior reply.
          LAST drains without stepping. TAKE returns 1 pending, 2 complete,
          0 fault. PARK restores UART STEP and storage. */
       EVO_ESP_LIVE_BEGIN, EVO_ESP_LIVE_NEXT, EVO_ESP_LIVE_LAST,
       EVO_ESP_LIVE_TAKE, EVO_ESP_LIVE_PARK,
       /* Evo+ only, before LIVE. Cached UTC seconds or zero. */
       EVO_ESP_CACHED_UTC,
       /* Embedded Evo+ only. 1 arms the physical NMI, 2 waits at startup,
          0 takes a captured edge without waiting. Edge = 2 + age in us. */
       EVO_ESP_MAX_NMI };
enum { EVO_OPEN_OK, EVO_OPEN_ARGUMENT, EVO_OPEN_POWER, EVO_OPEN_WAKE, EVO_OPEN_BEGIN,
       EVO_OPEN_IMAGE, EVO_OPEN_TRANSFER, EVO_OPEN_ACK, EVO_OPEN_SIGNATURE,
       EVO_OPEN_LAYOUT, EVO_OPEN_EXEC, EVO_OPEN_DATA, EVO_OPEN_INIT, EVO_OPEN_REJECTED };
enum { EVO_ESP_STM_BANKS=26, EVO_ESP_AXI_BANKS=16, EVO_ESP_ROM_LINE=256 };
enum { EVO_ESP_BLOCK=8192, EVO_ESP_MODULE_MAX=98304, EVO_ESP_REPLY_MAX=2048 };
typedef struct {
    uint32_t spi_cycles, length;
    uint8_t payload[EVO_ESP_REPLY_MAX];
} EvoEspReply;
