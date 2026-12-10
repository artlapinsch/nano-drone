/*
 * engine.c: see engine.h.
 *
 * NanoApps' device backend (platform/audio_device.c) pulls PCM from us one
 * 250 ms chunk at a time, from the UI tick, and chains the blocks itself with
 * sample-exact joins. So the drone streams: nal_drone_stream() continues the
 * sound for as long as it is asked. No loop file, no 1 MiB ceiling.
 *
 * Everything here runs on the UI thread, including the pull, so the drone
 * state needs no locking.
 */

#include "engine.h"
#include "platform/audio.h"
#include "platform/sys.h"

#include "nal_drone.h"
#include "nal_presets.h"

static nal_drone_t *s_drone;           /* about 150 KB, from the OS heap */
static uint32_t     s_rate;
static int          s_preset = -1;
static int          s_pending = -1;
static dr_state_t   s_state;

static uint32_t s_prepare_ms;
static uint32_t s_dsp_ms;              /* render time in this window */
static uint32_t s_dsp_frames;          /* audio rendered in this window */
static uint32_t s_dsp_permille;

/* The audio backend's pull. The device backend always asks for whole chunks
   (frames == advance_frames). A backend that overlaps chunks would ask for a
   tail it re-renders later; the drone state is too big to snapshot for that,
   so the tail is simply rendered once. Only the device matters here. */
static uint32_t pull(int16_t *dst, uint32_t frames, uint32_t advance_frames,
                     void *ctx)
{
    (void)advance_frames;
    (void)ctx;
    if (!s_drone || s_preset < 0) return 0;

    uint32_t t0 = en_sys_millis();
    nal_drone_stream(s_drone, dst, frames);
    s_dsp_ms += en_sys_millis() - t0;
    s_dsp_frames += frames;

    /* Report over about two seconds of audio, so millisecond timer steps
       average out. */
    if (s_dsp_frames >= 2 * s_rate) {
        uint32_t audio_ms = (uint32_t)((uint64_t)s_dsp_frames * 1000u / s_rate);
        s_dsp_permille = audio_ms ? s_dsp_ms * 1000u / audio_ms : 0;
        s_dsp_ms = 0;
        s_dsp_frames = 0;
    }
    return frames;
}

bool dr_engine_init(void)
{
    en_audio_init();
    s_rate = en_audio_preferred_rate();
    if (s_rate != 11025 && s_rate != 22050 && s_rate != 44100) s_rate = 22050;
    s_drone = (nal_drone_t *)en_sys_alloc((uint32_t)sizeof *s_drone);
    s_state = s_drone ? DR_IDLE : DR_FAILED;
    return s_drone != 0;
}

void dr_engine_shutdown(void)
{
    /* Never leave sound playing behind us. */
    en_audio_stop(0);
    en_audio_shutdown();
    s_preset = -1;
    en_sys_free(s_drone);
    s_drone = 0;
}

void dr_engine_play(int preset)
{
    if (!s_drone || preset < 0 || preset >= NAL_PRESET_COUNT) return;
    s_pending = preset;
    s_state = DR_PREPARING;
}

static void start_pending(void)
{
    int i = s_pending;
    s_pending = -1;

    /* The old sound is still queued in the backend, but nothing pulls while
       we are in here: the pull runs on this same thread. */
    s_preset = -1;
    uint32_t t0 = en_sys_millis();
    if (nal_drone_prepare(s_drone, &nal_presets[i], s_rate) != 0) {
        en_audio_stop(0);
        s_state = DR_FAILED;
        return;
    }
    s_prepare_ms = en_sys_millis() - t0;
    s_dsp_ms = s_dsp_frames = s_dsp_permille = 0;

    /* Replaces whatever was playing, fading it out where it stands. */
    s_preset = i;
    if (!en_audio_start_stream(s_rate, pull, 0)) {
        s_state = DR_FAILED;
        return;
    }
    s_state = DR_PLAYING;
}

void dr_engine_tick(void)
{
    if (s_pending >= 0) start_pending();
    en_audio_tick();

    if (s_pending >= 0 || s_state == DR_FAILED) return;
    switch (en_audio_state()) {
    case EN_AUDIO_PLAYING:   s_state = DR_PLAYING;   break;
    case EN_AUDIO_PAUSED:    s_state = DR_PAUSED;    break;
    case EN_AUDIO_PREPARING: s_state = DR_PREPARING; break;
    case EN_AUDIO_FAILED:    s_state = DR_FAILED;    break;
    default:                 s_state = DR_IDLE;      break;
    }
}

void dr_engine_stop(uint32_t fade_ms)
{
    s_pending = -1;
    en_audio_stop(fade_ms);
}

void dr_engine_toggle_pause(void)
{
    en_audio_state_t a = en_audio_state();
    if (a == EN_AUDIO_PLAYING || a == EN_AUDIO_PAUSED)
        en_audio_set_paused(a != EN_AUDIO_PAUSED);
}

dr_state_t dr_engine_state(void) { return s_state; }
int dr_engine_preset(void) { return s_pending >= 0 ? s_pending : s_preset; }
uint32_t dr_engine_prepare_ms(void) { return s_prepare_ms; }
uint32_t dr_engine_dsp_permille(void) { return s_dsp_permille; }
