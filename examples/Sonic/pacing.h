#ifndef EVO_SMS_PACING_H
#define EVO_SMS_PACING_H
#include <stdbool.h>
#include <stdint.h>

enum { SMS_FRAME_CYCLES=228*262, SMS_CLOCK_HZ=3579545, SMS_MAX_DISPLAY_GAP_MS=150 };
typedef struct {
    uint64_t cycles;
    uint32_t epoch_ms,frames,last_present_frame,last_present_ms;
    uint32_t presentations,deferred,catchup_frames,forced;
} SmsPacing;
void sms_pacing_init(SmsPacing *p,uint32_t now);
void sms_pacing_advance(SmsPacing *p);
uint32_t sms_pacing_deadline(const SmsPacing *p);
bool sms_pacing_present(SmsPacing *p,uint32_t now,unsigned minimum_interval);
void sms_pacing_rebase_after_io(SmsPacing *p,uint32_t now);
#endif
