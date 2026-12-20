#ifndef EVO_SMS_H
#define EVO_SMS_H
#include <stdbool.h>
#include <stdint.h>
#include "z80.h"

enum { SMS_WIDTH = 256, SMS_HEIGHT = 192, SMS_ROM_CAPACITY = 262144,
       SMS_UP=1, SMS_DOWN=2, SMS_LEFT=4, SMS_RIGHT=8, SMS_FIRE1=16, SMS_FIRE2=32 };
enum { SMS_BG_ROW_CACHE_SIZE=64 };
typedef struct {
    uint32_t planes;
    uint8_t pixels[8], opacity, tag;
} SmsBackgroundRow;
typedef struct {
    Z80 cpu;
    const uint8_t *rom;
    unsigned rom_size;
    uint32_t plane_nibbles[256];
    SmsBackgroundRow background_rows[SMS_BG_ROW_CACHE_SIZE];
    uint8_t decoded_palette[32];
    bool palette_dirty;
    uint8_t ram[8192], vram[16384], cram[32], reg[16], bank[4];
    uint8_t pixels[SMS_WIDTH * SMS_HEIGHT];
    uint8_t sprite_pixels[SMS_WIDTH * SMS_HEIGHT / 8];
    uint8_t pad[2], status, latch, buffered, code, io_control, mem_control;
    uint16_t address;
    bool pending, line_irq, frame_irq, pause_down;
    uint8_t line_count, scroll_y, h_latch;
    unsigned line;
    uint64_t next_line;
    uint32_t frames, interrupts, vdp_writes, psg_writes, pad_reads, scroll_writes;
    uint32_t background_row_decodes;
    bool unsupported;
    void (*sound)(uint8_t value);
} Sms;
bool sms_init(Sms *s, const uint8_t *rom, unsigned size);
void sms_frame(Sms *s, uint8_t pad1, uint8_t pad2, bool pause);
uint8_t sms_read(void *ctx, uint16_t address);
void sms_write(void *ctx, uint16_t address, uint8_t value);
uint8_t sms_in(void *ctx, uint16_t port);
void sms_out(void *ctx, uint16_t port, uint8_t value);
#endif
