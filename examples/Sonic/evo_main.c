#include <string.h>
#include "sms.h"
#include "video.h"
#include "pacing.h"
#include "api_compat.h"
#include "profile.h"
#include "evo_game_download.h"

static Sms machine;
static uint8_t rom[SMS_ROM_CAPACITY];
static const EvoAPI_t *evo;
static uint64_t machine_cycles,sound_cycles;
static uint32_t machine_max,sound_max,sound_calls,late_frames,max_late_ms,launch_tick;
static SmsPacing pacing;
static uint32_t diagnostic_io_ms;
static bool stop_requested,profile_requested,pause_was_down,have_sound_frame;
static uint32_t video_service_frames,last_sound_frame,last_sound_start,sound_gap_samples,sound_gap_max;
static uint64_t sound_gap_cycles;
static uint64_t pacing_wait_ms;
static uint32_t pacing_wait_calls,pacing_wait_max;
static uint64_t ready_wait_ms;
static uint32_t ready_wait_calls, ready_picture_presentations;
static uint32_t scrolling_frames, scrolling_presentations;
static uint8_t scroll_hold;
static uint8_t previous_pad;
static bool input_pending, have_poll_sample;
static uint32_t input_sample_cycle, last_poll_cycle, input_samples, input_max_cycles;
static uint32_t poll_gap_samples, poll_gap_max;
static uint64_t input_cycles, poll_gap_cycles;
static uint64_t input_wait_cycles, input_upload_cycles;
static uint32_t input_worst_wait, input_worst_upload;
static bool early_scroll_uploading, input_during_early_scroll;
static uint32_t input_after_early_scroll_samples;
static uint64_t input_after_early_scroll_cycles;
static uint32_t input_after_early_scroll_max;
static uint32_t early_press_presentations;
static uint32_t early_scroll_presentations;
static uint32_t transfer_deadline_waits;

static char *number(char *p,uint64_t value)
{
    char digits[20];unsigned n=0;
    do {digits[n++]=(char)('0'+value%10);value/=10;} while(value);
    while(n) *p++=digits[--n];
    return p;
}
static char *profile_row(char *p,const char *name,uint32_t samples,uint64_t total,uint32_t maximum)
{
    while(*name) *p++=*name++;
    *p++=',';p=number(p,samples);*p++=',';p=number(p,total);
    *p++=',';p=number(p,maximum);*p++='\n';return p;
}
static void save_profile(void)
{
    /* Called on keypad Pause presses or cooperative exit, never periodically
       during gameplay. MENU may terminate before this code is reached. */
    char text[3072],*p=text;
    const char *header="metric,samples,total,max\n";
    while(*header) *p++=*header++;
    uint32_t elapsed=evo->get_tick()-launch_tick;
    p=profile_row(p,"wall_ms",1,elapsed,elapsed);
    p=profile_row(p,"active_ms",1,elapsed-diagnostic_io_ms,elapsed-diagnostic_io_ms);
    p=profile_row(p,"emulated_ms",machine.frames,(uint64_t)machine.frames*SMS_FRAME_CYCLES*1000/SMS_CLOCK_HZ,0);
    p=profile_row(p,"deferred_presentations",pacing.deferred,pacing.deferred,0);
    p=profile_row(p,"catchup_frames",pacing.catchup_frames,pacing.catchup_frames,0);
    p=profile_row(p,"forced_presentations",pacing.forced,pacing.forced,0);
    p=profile_row(p,"pacing_wait_ms",pacing_wait_calls,pacing_wait_ms,pacing_wait_max);
    p=profile_row(p,"ready_picture_wait_ms",ready_wait_calls,ready_wait_ms,0);
    p=profile_row(p,"ready_picture_presentations",ready_picture_presentations,ready_picture_presentations,0);
    p=profile_row(p,"scrolling_emulated_ms",scrolling_frames,(uint64_t)scrolling_frames*SMS_FRAME_CYCLES*1000/SMS_CLOCK_HZ,0);
    p=profile_row(p,"scrolling_presentations",scrolling_presentations,scrolling_presentations,0);
    p=profile_row(p,"p1_press_to_upload_end_cycles",input_samples,input_cycles,input_max_cycles);
    p=profile_row(p,"p1_press_wait_cycles",input_samples,input_wait_cycles,input_worst_wait);
    p=profile_row(p,"p1_press_upload_cycles",input_samples,input_upload_cycles,input_worst_upload);
    p=profile_row(p,"p1_press_during_early_scroll_cycles",input_after_early_scroll_samples,
        input_after_early_scroll_cycles,input_after_early_scroll_max);
    p=profile_row(p,"input_poll_gap_cycles",poll_gap_samples,poll_gap_cycles,poll_gap_max);
    p=profile_row(p,"early_press_presentations",early_press_presentations,early_press_presentations,0);
    p=profile_row(p,"early_scroll_presentations",early_scroll_presentations,early_scroll_presentations,0);
    p=profile_row(p,"video_batch_limit_bytes",1,SMS_VIDEO_IO_BYTES,0);
    p=profile_row(p,"transfer_deadline_waits",transfer_deadline_waits,transfer_deadline_waits,0);
    p=profile_row(p,"machine_cycles",machine.frames,machine_cycles,machine_max);
    p=profile_row(p,"psg_cycles",sound_calls,sound_cycles,sound_max);
    p=profile_row(p,"psg_adjacent_gap_cycles",sound_gap_samples,sound_gap_cycles,sound_gap_max);
    p=profile_row(p,"video_service_frames",video_service_frames,video_service_frames,0);
    p=profile_row(p,"late_frame_ms",late_frames,0,max_late_ms);
    SmsVideoPerf perf=sms_video_perf();
    p=profile_row(p,"video_io_cycles",perf.io_calls,perf.io_cycles,perf.io_max_cycles);
    p=profile_row(p,"video_checkpoints",perf.service_calls,perf.service_calls,0);
    const char *kind_names[]={"tile_bytes","name_bytes","sprite_bytes"};
    for(unsigned i=0;i<3;++i)
        p=profile_row(p,kind_names[i],perf.calls_by_kind[i],perf.bytes_by_kind[i],0);
    const char *names[]={"convert_cycles","detail_cycles","assign_cycles","tile_transfer_cycles","sprite_transfer_cycles"};
    for(unsigned i=0;i<SMS_PERF_PHASES;++i)
        p=profile_row(p,names[i],perf.samples,perf.cycles[i],perf.maximum[i]);
    void *file=evo->file_open(SMS_PROFILE_NAME,0x0a|EVO_FILE_LAUNCH_STORAGE);
    if(file) {evo->file_write(file,text,(uint32_t)(p-text));evo->file_close(file);}
}

static bool exit_requested(void)
{
    char key;
    return evo->menu_pressed() || (evo->read_key(&key) && key == 27);
}

static void error(const char *text)
{
    evo->psg_mute();
    evo->vdp_init_text();
    evo->vdp_write(0x1841, (const uint8_t *)text, (uint16_t)strlen(text));
    const uint8_t footer[] = "MENU OR ESC TO EXIT";
    evo->vdp_write(0x1881, footer, sizeof(footer)-1);
    while (!exit_requested()) evo->delay_ms(10);
}

static uint8_t read_pad(unsigned port)
{
    uint8_t joy=evo->input[port], key=evo->input[port+2], pad=0;
    if(joy & JOY_NORTH) pad|=SMS_UP;
    if(joy & JOY_SOUTH) pad|=SMS_DOWN;
    if(joy & JOY_WEST) pad|=SMS_LEFT;
    if(joy & JOY_EAST) pad|=SMS_RIGHT;
    if(joy & JOY_FIRE) pad|=SMS_FIRE1;
    if(key & KEY_ARM) pad|=SMS_FIRE2;
    return pad;
}

/* Writes stay in guest execution order. Bounded video calls service guest
   frames between transfers, rather than holding a note through a full upload. */
static void sound(uint8_t value)
{
    uint32_t started=evo->get_cycle_count();
    if(!have_sound_frame || last_sound_frame!=machine.frames) {
        if(have_sound_frame && machine.frames-last_sound_frame==1) {
            uint32_t gap=started-last_sound_start;
            sound_gap_cycles+=gap;++sound_gap_samples;
            if(gap>sound_gap_max) {
                sound_gap_max=gap;
            }
        }
        last_sound_start=started;last_sound_frame=machine.frames;have_sound_frame=true;
    }
    evo->psg_write(value);
    uint32_t completed=evo->get_cycle_count();
    uint32_t elapsed=completed-started;
    sound_cycles+=elapsed;++sound_calls;
    if(elapsed>sound_max) sound_max=elapsed;
}

static bool run_frame(void)
{
    evo->poll_input();
    if(exit_requested()) {stop_requested=true;return false;}
    bool pause=(evo->input[2]&15)==9;
    uint8_t pad=read_pad(0), pad2=read_pad(1);
    uint32_t started=evo->get_cycle_count();
    if(have_poll_sample) {
        uint32_t gap=started-last_poll_cycle;
        poll_gap_cycles+=gap;
        ++poll_gap_samples;
        if(gap>poll_gap_max) {
            poll_gap_max=gap;
        }
    }
    have_poll_sample=true;
    last_poll_cycle=started;
    uint8_t pressed=pad&~previous_pad;
    /* Keep the oldest new direction/fire press pending for each snapshot. */
    if(pressed && !input_pending) {
        input_pending=true;
        input_sample_cycle=started;
        input_during_early_scroll=early_scroll_uploading;
    }
    previous_pad=pad;
    uint8_t scroll_x=machine.reg[8],scroll_y=machine.reg[9];
    sms_frame(&machine,pad,pad2,pause);
    uint32_t frame_end=evo->get_cycle_count();
    uint32_t elapsed=frame_end-started;
    machine_cycles+=elapsed;
    if(elapsed>machine_max) machine_max=elapsed;
    if(machine.unsupported) {stop_requested=true;return false;}
    if(scroll_x!=machine.reg[8] || scroll_y!=machine.reg[9]) scroll_hold=6;
    else if(scroll_hold) --scroll_hold;
    if(scroll_hold) {
        ++scrolling_frames;
    }
    sms_pacing_advance(&pacing);
    if(pause && !pause_was_down) profile_requested=true;
    pause_was_down=pause;
    return true;
}

static void service_realtime(void)
{
    /* Video owns an already-converted snapshot. Advance only guest frames
       whose start is due; never start a nested presentation or file write. */
    while(!stop_requested && (int32_t)(evo->get_tick()-sms_pacing_deadline(&pacing))>=0) {
        bool advanced=run_frame();
        if(!advanced) return;
        ++video_service_frames;
    }
}

static void service_before_transfer(void)
{
    /* A large synchronous write can span the next guest frame deadline. */
    if (stop_requested) return;
    uint32_t deadline=sms_pacing_deadline(&pacing);
    int32_t slack = (int32_t)(deadline-evo->get_tick());
    if (slack > 1) return;
    if (slack == 1) {
        ++transfer_deadline_waits;
        evo->delay_ms(1);
    }
    service_realtime();
}

#ifdef SMS_HOST_APP
void sms_app_test_start(const EvoAPI_t *api)
#else
__attribute__((section(".text.main")))
void _start(const EvoAPI_t *api)
#endif
{
#ifndef SMS_HOST_APP
    extern uint32_t __bss_start__, __bss_end__;
    for(uint32_t *p=&__bss_start__;p<&__bss_end__;++p) *p=0;
#endif
    if(!sms_api_is_compatible(api) || api->vdp_stream_size<133) return;
    evo=api;
    for(unsigned c=0;c<4;++c) evo->psg_silence(c);
    void *file=evo->file_open(SMS_ROM_NAME,1);
    if(!file) {
        const char *title = "Sonic the Hedgehog";
        int32_t status = EVO_GAME_DOWNLOAD_UPDATE_REQUIRED;
        if (sms_api_can_fetch_rom(evo))
            status = evo_game_download_fetch(evo, title, rom, sizeof(rom));
        if (status == EVO_HTTPS_ROM_OK) {
            file = evo->file_open(SMS_ROM_NAME, 1);
            if (!file) status = EVO_HTTPS_ROM_INVALID;
        }
        if (status != EVO_HTTPS_ROM_OK) {
            evo_game_download_error(evo, title, status);
            return;
        }
    }
    unsigned size=evo->file_size(file), offset=(size % 16384 == 512) ? 512 : 0;
    bool ok=size>=offset && size-offset<=sizeof(rom) && evo->file_seek(file,offset);
    size-=offset;
    if(ok) ok=evo->file_read(file,rom,size)==size;
    evo->file_close(file);
    if(!ok || !sms_init(&machine,rom,size)) {error("UNSUPPORTED SMS ROM SIZE"); return;}
    machine.sound=sound;
    sms_video_setup(evo);
    launch_tick=evo->get_tick();
    sms_pacing_init(&pacing,launch_tick);
    sms_video_set_service(service_realtime);
    sms_video_set_before_transfer(service_before_transfer);
    for(;;) {
        bool guest_due=(int32_t)(evo->get_tick()-sms_pacing_deadline(&pacing))>=0;
        if(guest_due && !run_frame()) break;
        uint32_t now=evo->get_tick();
        bool short_interval=pacing.frames-pacing.last_present_frame<SMS_DISPLAY_DIVISOR;
        bool early_press=input_pending && short_interval;
        /* Extra scrolling pictures need time for conversion and the first
           transfer before the guest and PSG service are due again. */
        bool early_scroll=short_interval && scroll_hold && !early_press &&
            (int32_t)(sms_pacing_deadline(&pacing)-now)>=SMS_SCROLL_HEADROOM_MS;
        unsigned interval=early_press || early_scroll ? 1 : SMS_DISPLAY_DIVISOR;
        bool presented=
            sms_pacing_present(&pacing,now,interval);
        if(presented) {
            bool scrolling=scroll_hold!=0;
            bool has_input_sample=input_pending;
            uint32_t sampled_at=input_sample_cycle;
            bool sampled_during_early_scroll=input_during_early_scroll;
            input_pending=false;
            early_scroll_uploading=early_scroll;
            uint32_t upload_started=has_input_sample?evo->get_cycle_count():0;
            bool published=sms_video_present(evo,machine.pixels,machine.sprite_pixels,scrolling);
            early_scroll_uploading=false;
            if(published) {
                if(early_press) ++early_press_presentations;
                if(early_scroll) ++early_scroll_presentations;
                if(!guest_due) ++ready_picture_presentations;
                if(scrolling) ++scrolling_presentations;
            }
            /* Service checkpoints can sample presses for the next picture. */
            if(has_input_sample && !stop_requested) {
                uint32_t wait=upload_started-sampled_at;
                uint32_t upload=evo->get_cycle_count()-upload_started;
                uint32_t latency=wait+upload;
                input_cycles+=latency;
                input_wait_cycles+=wait;
                input_upload_cycles+=upload;
                ++input_samples;
                if(latency>input_max_cycles) {
                    input_max_cycles=latency;
                    input_worst_wait=wait;
                    input_worst_upload=upload;
                }
                if(sampled_during_early_scroll) {
                    ++input_after_early_scroll_samples;
                    input_after_early_scroll_cycles+=latency;
                    if(latency>input_after_early_scroll_max) input_after_early_scroll_max=latency;
                }
            }
        }
        if(stop_requested) break;
        if(profile_requested) {
            uint32_t io_start=evo->get_tick();
            save_profile();
            /* Deliberate diagnostic file I/O must not become pacing debt. */
            uint32_t now=evo->get_tick();
            diagnostic_io_ms+=now-io_start;
            sms_pacing_rebase_after_io(&pacing,now);
            have_sound_frame=false; /* Exclude the explicit log-write stall from cadence samples. */
            have_poll_sample=false;
            input_pending=false;
            profile_requested=false;
        }
        if(presented) continue;
        uint32_t deadline=sms_pacing_deadline(&pacing);
        int32_t slack=(int32_t)(deadline-evo->get_tick());
        if(slack>0) {
            uint32_t wait_started=evo->get_tick();
            evo->delay_ms((uint32_t)slack);
            uint32_t waited=evo->get_tick()-wait_started;
            pacing_wait_ms+=waited;++pacing_wait_calls;
            if(
                pacing.frames-pacing.last_present_frame>=SMS_DISPLAY_DIVISOR) {
                ready_wait_ms+=waited;++ready_wait_calls;
            }
            if(waited>pacing_wait_max) pacing_wait_max=waited;
        }
        else if(slack<0) {
            ++late_frames;
            if((uint32_t)-slack>max_late_ms) max_late_ms=(uint32_t)-slack;
        }

    }
    sms_video_set_service(NULL);
    sms_video_set_before_transfer(NULL);
    if(machine.unsupported) error("SMS MODE NOT SUPPORTED");
    evo->psg_mute();
    save_profile();
}
