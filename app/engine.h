/*
 * engine.h: between the UI and the sound. Picks a preset, prepares the drone
 * core, and feeds it to the audio backend's pull stream.
 *
 * Milestone 2: Hold mode only. One preset plays until stopped.
 */

#ifndef DRONE_ENGINE_H
#define DRONE_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    DR_IDLE = 0,
    DR_PREPARING,   /* building tables and measuring levels */
    DR_PLAYING,
    DR_PAUSED,
    DR_FAILED
} dr_state_t;

bool dr_engine_init(void);
void dr_engine_shutdown(void);

/* Once per UI frame. Runs a pending prepare and the audio backend tick. */
void dr_engine_tick(void);

/* Start a preset. The heavy work happens on the next tick, so the UI can show
   "preparing" first. */
void dr_engine_play(int preset);
void dr_engine_stop(uint32_t fade_ms);
void dr_engine_toggle_pause(void);

dr_state_t dr_engine_state(void);
int        dr_engine_preset(void);          /* -1 when nothing is chosen */

/* Measurements for the Now screen, to learn what the iPod can afford. */
uint32_t dr_engine_prepare_ms(void);        /* last prepare, wall clock */
uint32_t dr_engine_dsp_permille(void);      /* render time / audio time */

#endif /* DRONE_ENGINE_H */
