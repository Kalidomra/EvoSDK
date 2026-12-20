#include "pacing.h"
#include <string.h>

void sms_pacing_init(SmsPacing *p,uint32_t now)
{
    memset(p,0,sizeof(*p));p->epoch_ms=p->last_present_ms=now;
}
void sms_pacing_advance(SmsPacing *p)
{
    p->cycles+=SMS_FRAME_CYCLES;++p->frames;
}
uint32_t sms_pacing_deadline(const SmsPacing *p)
{
    return p->epoch_ms+(uint32_t)(p->cycles*1000/SMS_CLOCK_HZ);
}
bool sms_pacing_present(SmsPacing *p,uint32_t now,unsigned minimum_interval)
{
    bool behind=(int32_t)(sms_pacing_deadline(p)-now)<0;
    if(behind) ++p->catchup_frames;
    if(p->frames-p->last_present_frame<minimum_interval) return false;
    bool force=now-p->last_present_ms>=SMS_MAX_DISPLAY_GAP_MS;
    if(behind && !force) {++p->deferred;return false;}
    if(behind) ++p->forced;
    ++p->presentations;
    p->last_present_frame=p->frames;p->last_present_ms=now;
    return true;
}
void sms_pacing_rebase_after_io(SmsPacing *p,uint32_t now)
{
    /* Only a user-requested diagnostic write may restart the epoch.
       Overload never discards emulated work or accumulated timing debt. */
    p->epoch_ms=p->last_present_ms=now;p->cycles=0;
}
