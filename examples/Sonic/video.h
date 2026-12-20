#ifndef EVO_SMS_VIDEO_H
#define EVO_SMS_VIDEO_H
#include "evo_api.h"
#define SMS_LINEAR_PACKET_BYTES 192
enum { SMS_VIDEO_IO_BYTES=SMS_LINEAR_PACKET_BYTES, SMS_SCROLL_HEADROOM_MS=11 };
#define SMS_TILE_PACKET_BYTES SMS_VIDEO_IO_BYTES
typedef struct {
    uint32_t converted_tiles, reused_tiles, detail_rebuilds, reused_detail_frames;
} SmsVideoStats;
SmsVideoStats sms_video_stats(void);
enum { SMS_PERF_CONVERT, SMS_PERF_DETAIL, SMS_PERF_ASSIGN, SMS_PERF_TILES,
       SMS_PERF_SPRITES, SMS_PERF_PHASES };
typedef struct {
    uint64_t cycles[SMS_PERF_PHASES],io_cycles;
    uint32_t maximum[SMS_PERF_PHASES],samples,io_calls,io_max_cycles,service_calls;
    uint32_t bytes_by_kind[3],calls_by_kind[3];
} SmsVideoPerf;
SmsVideoPerf sms_video_perf(void);
void sms_video_set_service(void (*service)(void));
void sms_video_set_before_transfer(void (*service)(void));
void sms_video_setup(const EvoAPI_t *api);
bool sms_video_present(const EvoAPI_t *api, const uint8_t *pixels,
                       const uint8_t *sprite_mask, bool limit_scenery);
#endif
