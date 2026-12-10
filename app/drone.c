/*
 * drone.c: the iPod entry point.
 *
 * Derived from NanoApps apps/entrain/entrain.c at 40e92c8.
 * MIT License. Copyright (c) 2026 nfzerox, Merquice, Raphmatt.
 *
 * Bring the UI up, keep the screen awake, map the physical buttons, and make
 * sure audio never outlives the app.
 */

#include "hb_sdk.h"
#include "hb_lv_surface.h"
#include "lvgl/lvgl.h"

#include "ui.h"
#include "platform/sys.h"

/* Buttons are polled, so they need their own edge detection. */
typedef struct {
    hb_button_t btn;
    dr_key_t    key;
    bool        was_down;
} btn_map_t;

static btn_map_t s_buttons[] = {
    { HB_BTN_VOL_UP,     DR_KEY_VOL_UP,     false },
    { HB_BTN_VOL_DOWN,   DR_KEY_VOL_DOWN,   false },
    { HB_BTN_PLAY_PAUSE, DR_KEY_PLAY_PAUSE, false },
    { HB_BTN_HOME,       DR_KEY_BACK,       false },
};
#define N_BUTTONS ((int)(sizeof s_buttons / sizeof s_buttons[0]))

static bool s_shut_down;

/* RetailOS acts on play/pause itself before we see it, which starts the Music
   app underneath us. We cannot stop that, but we can undo it: if the system
   player has started, pause it. Two things playing at once is never wanted. */
static uint32_t s_media_check_ms;

static void suppress_os_media(void)
{
    uint32_t now = hb_time_uptime_ms();
    if (now - s_media_check_ms < 250) return;
    s_media_check_ms = now;
    if (hb_media_state() == 0)                   /* 0 = playing */
        hb_media_set_paused(true);
}

static void poll_buttons(void)
{
    for (int i = 0; i < N_BUTTONS; i++) {
        bool down = hb_button_pressed(s_buttons[i].btn);
        if (down && !s_buttons[i].was_down)
            dr_ui_key(s_buttons[i].key);
        s_buttons[i].was_down = down;
    }
}

/* Called once per OS timer tick, before lv_timer_handler. */
static void frame(void)
{
    if (s_shut_down) return;
    poll_buttons();
    suppress_os_media();
    dr_ui_tick();

    /* Home from the Library asks to leave. The resident does the actual exit;
       our job is to be silent first. */
    if (en_sys_exit_requested()) {
        dr_ui_shutdown();
        s_shut_down = true;
    }
}

HB_APP_ENTRY(payload_entry)
{
    /* A drone runs for a long time with no touches. Keep the OS from dimming
       and sleeping underneath it. */
    hb_wake_lock(true);
    dr_ui_init();
    hb_lv_set_frame_cb(frame);
}
