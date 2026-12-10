/*
 * ui.h: the LVGL screens. Library (preset list) and Now Playing.
 */

#ifndef DRONE_UI_H
#define DRONE_UI_H

#define DR_SCREEN_W 240
#define DR_SCREEN_H 432

typedef enum {
    DR_KEY_VOL_UP = 0,
    DR_KEY_VOL_DOWN,
    DR_KEY_PLAY_PAUSE,
    DR_KEY_BACK            /* Home */
} dr_key_t;

void dr_ui_init(void);
void dr_ui_tick(void);
void dr_ui_key(dr_key_t key);
void dr_ui_shutdown(void);

#endif /* DRONE_UI_H */
