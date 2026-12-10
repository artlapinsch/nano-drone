/*
 * engine.c: see engine.h.
 *
 * NanoApps' device backend (platform/audio_device.c) pulls PCM from us one
 * 250 ms chunk at a time, from the UI tick, and chains the blocks itself with
 * sample-exact joins. So the drone streams forever from nal_player.
 *
 * Everything here runs on the UI thread, including the pull, so the player
 * needs no locking. Prepare work is cut into slices of about 10 ms per tick,
 * so the screen stays responsive while a retune is built.
 */

#include "engine.h"
#include "platform/audio.h"
#include "platform/sys.h"

#include "nal_player.h"
#include "nal_presets.h"

#define SLICE_MS     10      /* prepare work per UI tick */
#define STEP_FRAMES  256     /* measuring frames per work call */
#define SETTLE_MS    150     /* controls still this long before a retune */

static nal_player_t *s_pl;
static nal_drone_t  *s_a, *s_b;        /* about 135 KB each */
static uint32_t      s_rate;
static int           s_preset = -1;
static nal_tune_t    s_tune;
static nal_drone_params_t s_params;    /* last asked for */
static bool          s_dirty;          /* tune changed, not yet asked */
static uint32_t      s_dirty_ms;
static bool          s_streaming;      /* backend stream started */
static dr_state_t    s_state;

static uint32_t s_ask_ms, s_seen_changes;
static bool     s_waiting;
static uint32_t s_prepare_ms;
static uint32_t s_dsp_ms;              /* render time in this window */
static uint32_t s_dsp_frames;          /* audio rendered in this window */
static uint32_t s_dsp_permille;

/* The audio backend's pull. The device backend always asks for whole chunks
   (frames == advance_frames). */
static uint32_t pull(int16_t *dst, uint32_t frames, uint32_t advance_frames,
                     void *ctx)
{
    (void)advance_frames;
    (void)ctx;
    if (!s_pl) return 0;

    uint32_t t0 = en_sys_millis();
    nal_player_pull(s_pl, dst, frames);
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
    s_a = (nal_drone_t *)en_sys_alloc((uint32_t)sizeof *s_a);
    s_b = (nal_drone_t *)en_sys_alloc((uint32_t)sizeof *s_b);
    s_pl = (nal_player_t *)en_sys_alloc((uint32_t)sizeof *s_pl);
    if (!s_a || !s_b || !s_pl) {
        dr_engine_shutdown();
        s_state = DR_FAILED;
        return false;
    }
    nal_player_init(s_pl, s_a, s_b, s_rate, s_rate);   /* 1 s fades */
    s_state = DR_IDLE;
    return true;
}

void dr_engine_shutdown(void)
{
    /* Never leave sound playing behind us. */
    en_audio_stop(0);
    en_audio_shutdown();
    s_streaming = false;
    s_preset = -1;
    en_sys_free(s_pl);
    en_sys_free(s_b);
    en_sys_free(s_a);
    s_pl = 0;
    s_a = s_b = 0;
}

static void ask(void)
{
    nal_tune_apply(&s_tune, &nal_presets[s_preset], &s_params);
    nal_player_set(s_pl, &s_params);
    s_dirty = false;
    s_ask_ms = en_sys_millis();
    s_waiting = true;
}

void dr_engine_play(int preset)
{
    if (!s_pl || preset < 0 || preset >= NAL_PRESET_COUNT) return;
    s_preset = preset;
    nal_tune_from_preset(&s_tune, &nal_presets[preset]);
    ask();
    if (!s_pl->playing) s_state = DR_PREPARING;
}

const nal_tune_t *dr_engine_tune(void) { return &s_tune; }

void dr_engine_retune(const nal_tune_t *t)
{
    if (!s_pl || s_preset < 0) return;
    s_tune = *t;
    nal_tune_clamp(&s_tune);
    s_dirty = true;
    s_dirty_ms = en_sys_millis();
}

void dr_engine_reset_tune(void)
{
    if (s_preset < 0) return;
    nal_tune_t t;
    nal_tune_from_preset(&t, &nal_presets[s_preset]);
    dr_engine_retune(&t);
}

const nal_drone_params_t *dr_engine_params(void)
{
    if (s_preset < 0) return 0;
    if (s_dirty) nal_tune_apply(&s_tune, &nal_presets[s_preset], &s_params);
    return &s_params;
}

void dr_engine_tick(void)
{
    if (!s_pl) return;
    uint32_t now = en_sys_millis();

    if (s_dirty && now - s_dirty_ms >= SETTLE_MS) ask();

    /* A slice of prepare work. */
    while (en_sys_millis() - now < SLICE_MS && nal_player_work(s_pl, STEP_FRAMES)) {}

    if (s_waiting && s_pl->changes != s_seen_changes) {
        s_seen_changes = s_pl->changes;
        s_prepare_ms = en_sys_millis() - s_ask_ms;
        s_waiting = s_pl->has_pending || s_pl->preparing;
    }

    if (s_pl->playing && !s_streaming) {
        s_dsp_ms = s_dsp_frames = s_dsp_permille = 0;
        if (!en_audio_start_stream(s_rate, pull, 0)) {
            s_state = DR_FAILED;
            return;
        }
        s_streaming = true;
    }

    en_audio_tick();

    if (s_state == DR_FAILED) return;
    if (!s_streaming) {
        s_state = s_pl->preparing || s_pl->has_pending ? DR_PREPARING : DR_IDLE;
        return;
    }
    switch (en_audio_state()) {
    case EN_AUDIO_PLAYING:   s_state = DR_PLAYING;   break;
    case EN_AUDIO_PAUSED:    s_state = DR_PAUSED;    break;
    case EN_AUDIO_PREPARING: s_state = DR_PREPARING; break;
    case EN_AUDIO_FAILED:    s_state = DR_FAILED;    break;
    default:
        /* The backend stopped (a stop fade ended): forget the drone. */
        s_state = DR_IDLE;
        s_streaming = false;
        nal_player_stop(s_pl);
        break;
    }
}

void dr_engine_stop(uint32_t fade_ms)
{
    s_dirty = false;
    s_waiting = false;
    en_audio_stop(fade_ms);
    if (!fade_ms && s_pl) {
        nal_player_stop(s_pl);
        s_streaming = false;
        s_state = DR_IDLE;
    }
}

void dr_engine_toggle_pause(void)
{
    en_audio_state_t a = en_audio_state();
    if (a == EN_AUDIO_PLAYING || a == EN_AUDIO_PAUSED)
        en_audio_set_paused(a != EN_AUDIO_PAUSED);
}

dr_state_t dr_engine_state(void) { return s_state; }
int dr_engine_preset(void) { return s_preset; }
bool dr_engine_retuning(void)
{
    return s_pl && s_pl->playing
           && (s_dirty || s_pl->has_pending || s_pl->preparing
               || s_pl->ready || s_pl->fading);
}
uint32_t dr_engine_prepare_ms(void) { return s_prepare_ms; }
uint32_t dr_engine_dsp_permille(void) { return s_dsp_permille; }
