/*
 * engine.h: between the UI and the sound. Picks a preset, applies the tune
 * from the parameter page, and feeds nal_player to the audio backend's pull
 * stream. Retunes crossfade in over a second while the old sound plays on.
 */

#ifndef DRONE_ENGINE_H
#define DRONE_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "nal_tune.h"

typedef enum {
    DR_IDLE = 0,
    DR_PREPARING,   /* building the first drone, nothing sounding yet */
    DR_PLAYING,
    DR_PAUSED,
    DR_FAILED
} dr_state_t;

bool dr_engine_init(void);
void dr_engine_shutdown(void);

/* Once per UI frame. Does a slice of prepare work, then the audio tick. */
void dr_engine_tick(void);

/* Start a preset with its own tune. While another drone plays, this
   crossfades to it. */
void dr_engine_play(int preset);
void dr_engine_stop(uint32_t fade_ms);
void dr_engine_toggle_pause(void);

/* The parameter page. A new tune is applied once the controls have been
   still for a moment. */
const nal_tune_t *dr_engine_tune(void);
void dr_engine_retune(const nal_tune_t *t);
void dr_engine_reset_tune(void);

/* What will be heard once the current change lands. */
const nal_drone_params_t *dr_engine_params(void);

dr_state_t dr_engine_state(void);
int        dr_engine_preset(void);          /* -1 when nothing is chosen */
bool       dr_engine_retuning(void);        /* a change is on its way */

/* Measurements for the Now screen, to learn what the iPod can afford. */
uint32_t dr_engine_prepare_ms(void);        /* last change: ask to sound */
uint32_t dr_engine_dsp_permille(void);      /* render time / audio time */

#endif /* DRONE_ENGINE_H */
