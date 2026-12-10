/*
 * ui.c: three screens.
 *
 *   Library      the four drones. Tap one to play it. Volume keys move the
 *                highlight, play/pause opens it, Home leaves the app.
 *   Now Playing  name, notes, state, a play/pause button, a Tune button, and
 *                a line of measurements (last retune time, DSP load). Volume
 *                keys set the volume, play/pause pauses, Home goes back.
 *   Tune         the parameter page: root, chord, detune, brightness,
 *                movement, noise, width. Changes crossfade in live. Keys as
 *                on Now Playing, Home goes back to it.
 *
 * Style helpers and the key-driven highlight follow NanoApps' Entrain UI
 * (MIT, copyright nfzerox, Merquice, Raphmatt).
 */

#include "ui.h"
#include "engine.h"
#include "platform/audio.h"
#include "platform/sys.h"

#include "nal_presets.h"
#include "nal_tune.h"
#include "lvgl/lvgl.h"

#include <string.h>

/* ---- look --------------------------------------------------------------- */

#define C_BG        0x08080A
#define C_SURFACE   0x141418
#define C_PRESSED   0x1E1E24
#define C_TEXT      0xEDEDF0
#define C_DIM       0x8C8C96
#define C_MUTE      0x5A5A64
#define C_ACCENT    0xF59E0B

#define F_HERO    (&lv_font_montserrat_36)
#define F_TITLE   (&lv_font_montserrat_20)
#define F_BODY    (&lv_font_montserrat_16)
#define F_CAPTION (&lv_font_montserrat_14)

#define PAD     16
#define ROW_H   68
#define VOL_MAX 80     /* keep long sessions at sane levels */

/* Per preset, same order as nal_presets. Notes spelled out for the eye. */
static const struct {
    uint32_t color;
    const char *notes;
    const char *mood;
} k_info[NAL_PRESET_COUNT] = {
    { 0xF59E0B, "D2  A2  D3  A3",       "bright, buzzing" },
    { 0x6366F1, "A1  A2  E2",           "deep, with rumble" },
    { 0x22D3EE, "E3  B3  F#4  G4  D5",  "airy cluster" },
    { 0x34D399, "F2  C3  D#3  A#3",     "open, windy" },
};

static lv_obj_t *s_lib, *s_now, *s_tune_scr;
static lv_obj_t *s_rows[NAL_PRESET_COUNT];
static int s_sel;
static int s_shown = -1;                /* preset on the Now screen */

static lv_obj_t *s_name_lbl, *s_notes_lbl, *s_state_lbl, *s_stats_lbl;
static lv_obj_t *s_play_btn, *s_play_icon;
static uint32_t s_vol_shown_ms;
static char s_notes_shown[48];

/* Tune screen */
enum { SL_DETUNE, SL_BRIGHT, SL_MOVE, SL_NOISE, SL_WIDTH, SL_COUNT };
static const char *const k_slider_names[SL_COUNT] = {
    "Detune", "Brightness", "Movement", "Noise", "Width",
};
static lv_obj_t *s_sliders[SL_COUNT];
static lv_obj_t *s_root_lbl, *s_chord_lbl, *s_tune_name_lbl;

static void flat(lv_obj_t *o, uint32_t bg)
{
    lv_obj_set_style_bg_color(o, lv_color_hex(bg), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_radius(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_shadow_width(o, 0, 0);
    lv_obj_set_style_outline_width(o, 0, 0);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
}

static lv_obj_t *label(lv_obj_t *parent, const char *text,
                       const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    return l;
}

static lv_obj_t *centered(lv_obj_t *parent, const char *text,
                          const lv_font_t *font, uint32_t color, int y)
{
    lv_obj_t *l = label(parent, text, font, color);
    lv_obj_set_width(l, DR_SCREEN_W - 2 * PAD);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

/* ---- navigation --------------------------------------------------------- */

static void refresh_now(void);
static void refresh_tune(void);

static void show_library(void)
{
    lv_screen_load_anim(s_lib, LV_SCR_LOAD_ANIM_MOVE_BOTTOM, 200, 0, false);
}

static void show_now(void)
{
    refresh_now();
    lv_screen_load_anim(s_now, LV_SCR_LOAD_ANIM_MOVE_TOP, 200, 0, false);
}

static void show_now_back(void)
{
    refresh_now();
    lv_screen_load_anim(s_now, LV_SCR_LOAD_ANIM_MOVE_RIGHT, 200, 0, false);
}

static void show_tune(void)
{
    refresh_tune();
    lv_screen_load_anim(s_tune_scr, LV_SCR_LOAD_ANIM_MOVE_LEFT, 200, 0, false);
}

static void open_preset(int i)
{
    s_shown = i;
    if (dr_engine_preset() != i || dr_engine_state() == DR_IDLE ||
        dr_engine_state() == DR_FAILED)
        dr_engine_play(i);
    show_now();
}

/* ---- library ------------------------------------------------------------ */

static void refresh_library(void)
{
    for (int i = 0; i < NAL_PRESET_COUNT; i++)
        lv_obj_set_style_bg_color(s_rows[i],
            lv_color_hex(i == s_sel ? C_SURFACE : C_BG), 0);
}

static void on_row(lv_event_t *e)
{
    int i = (int)(lv_intptr_t)lv_event_get_user_data(e);
    s_sel = i;
    refresh_library();
    open_preset(i);
}

static void build_library(void)
{
    s_lib = lv_obj_create(NULL);
    flat(s_lib, C_BG);

    lv_obj_t *t = label(s_lib, "Drone", F_TITLE, C_TEXT);
    lv_obj_set_pos(t, PAD, 18);
    lv_obj_t *sub = label(s_lib, "Hold mode", F_CAPTION, C_DIM);
    lv_obj_set_pos(sub, PAD, 44);

    for (int i = 0; i < NAL_PRESET_COUNT; i++) {
        lv_obj_t *row = lv_obj_create(s_lib);
        flat(row, C_BG);
        lv_obj_set_size(row, DR_SCREEN_W, ROW_H);
        lv_obj_set_pos(row, 0, 80 + i * (ROW_H + 4));
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_bg_color(row, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
        lv_obj_add_event_cb(row, on_row, LV_EVENT_CLICKED,
                            (void *)(lv_intptr_t)i);

        lv_obj_t *dot = lv_obj_create(row);
        flat(dot, k_info[i].color);
        lv_obj_set_size(dot, 10, 10);
        lv_obj_set_style_radius(dot, 5, 0);
        lv_obj_set_pos(dot, PAD, 18);

        lv_obj_t *n = label(row, nal_presets[i].name, F_BODY, C_TEXT);
        lv_obj_set_pos(n, PAD + 20, 12);
        lv_obj_t *d = label(row, k_info[i].notes, F_CAPTION, C_DIM);
        lv_obj_set_pos(d, PAD + 20, 36);
        s_rows[i] = row;
    }

    lv_obj_t *hint = centered(s_lib, "Tap a drone to play it", F_CAPTION,
                              C_MUTE, DR_SCREEN_H - 40);
    (void)hint;
    refresh_library();
}

/* ---- now playing -------------------------------------------------------- */

static const char *state_text(dr_state_t s)
{
    switch (s) {
    case DR_PREPARING: return "Preparing";
    case DR_PLAYING:   return dr_engine_retuning() ? "Retuning" : "Playing";
    case DR_PAUSED:    return "Paused";
    case DR_FAILED:    return "Could not start audio";
    default:           return "Stopped";
    }
}

/* The notes being played, or about to be, spaced like the library. */
static void refresh_notes(void)
{
    const nal_drone_params_t *p = dr_engine_params();
    char one[48], two[48];
    if (p && dr_engine_preset() == s_shown) {
        nal_tune_notes(p, one, sizeof one);
        int k = 0;
        for (const char *c = one; *c && k < (int)sizeof two - 2; c++) {
            two[k++] = *c;
            if (*c == ' ') two[k++] = ' ';
        }
        two[k] = 0;
    } else {
        lv_snprintf(two, sizeof two, "%s", k_info[s_shown].notes);
    }
    if (strcmp(two, s_notes_shown)) {
        lv_snprintf(s_notes_shown, sizeof s_notes_shown, "%s", two);
        lv_label_set_text(s_notes_lbl, s_notes_shown);
    }
}

static void refresh_now(void)
{
    if (s_shown < 0) return;
    lv_label_set_text(s_name_lbl, nal_presets[s_shown].name);
    s_notes_shown[0] = 0;
    refresh_notes();
    lv_obj_set_style_text_color(s_name_lbl, lv_color_hex(k_info[s_shown].color), 0);
}

static void on_back(lv_event_t *e)
{
    (void)e;
    show_library();
}

static void on_play(lv_event_t *e)
{
    (void)e;
    dr_state_t st = dr_engine_state();
    if (st == DR_PLAYING || st == DR_PAUSED) dr_engine_toggle_pause();
    else if (s_shown >= 0) dr_engine_play(s_shown);
}

static void on_open_tune(lv_event_t *e)
{
    (void)e;
    if (s_shown >= 0 && dr_engine_preset() == s_shown) show_tune();
}

static void build_now(void)
{
    s_now = lv_obj_create(NULL);
    flat(s_now, C_BG);

    lv_obj_t *back = lv_obj_create(s_now);
    flat(back, C_BG);
    lv_obj_set_size(back, 64, 48);
    lv_obj_set_pos(back, 0, 8);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(back, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
    lv_obj_add_event_cb(back, on_back, LV_EVENT_CLICKED, 0);
    lv_obj_t *chev = label(back, LV_SYMBOL_LEFT, F_TITLE, C_DIM);
    lv_obj_center(chev);

    s_name_lbl  = centered(s_now, "", F_HERO, C_TEXT, 100);
    s_notes_lbl = centered(s_now, "", F_BODY, C_DIM, 150);
    s_state_lbl = centered(s_now, "", F_CAPTION, C_MUTE, 180);

    s_play_btn = lv_obj_create(s_now);
    flat(s_play_btn, C_SURFACE);
    lv_obj_set_size(s_play_btn, 104, 104);
    lv_obj_set_style_radius(s_play_btn, 52, 0);
    lv_obj_align(s_play_btn, LV_ALIGN_TOP_MID, 0, 236);
    lv_obj_add_flag(s_play_btn, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(s_play_btn, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
    lv_obj_add_event_cb(s_play_btn, on_play, LV_EVENT_CLICKED, 0);
    s_play_icon = label(s_play_btn, LV_SYMBOL_PAUSE, F_HERO, C_TEXT);
    lv_obj_center(s_play_icon);

    lv_obj_t *tune = lv_obj_create(s_now);
    flat(tune, C_SURFACE);
    lv_obj_set_size(tune, 120, 40);
    lv_obj_set_style_radius(tune, 20, 0);
    lv_obj_align(tune, LV_ALIGN_TOP_MID, 0, 356);
    lv_obj_add_flag(tune, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(tune, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
    lv_obj_add_event_cb(tune, on_open_tune, LV_EVENT_CLICKED, 0);
    lv_obj_t *tl = label(tune, "Tune", F_BODY, C_TEXT);
    lv_obj_center(tl);

    s_stats_lbl = centered(s_now, "", F_CAPTION, C_MUTE, DR_SCREEN_H - 28);
}

/* ---- tune --------------------------------------------------------------- */

static int *tune_field(nal_tune_t *t, int i)
{
    switch (i) {
    case SL_DETUNE: return &t->detune;
    case SL_BRIGHT: return &t->bright;
    case SL_MOVE:   return &t->move;
    case SL_NOISE:  return &t->noise;
    default:        return &t->width;
    }
}

static void refresh_tune(void)
{
    nal_tune_t t = *dr_engine_tune();
    char note[6];
    nal_note_name(t.root, note);
    lv_label_set_text(s_root_lbl, note);
    lv_label_set_text(s_chord_lbl, nal_chords[t.chord].name);
    for (int i = 0; i < SL_COUNT; i++)
        lv_slider_set_value(s_sliders[i], *tune_field(&t, i), LV_ANIM_OFF);
    if (s_shown >= 0) {
        lv_label_set_text(s_tune_name_lbl, nal_presets[s_shown].name);
        lv_obj_set_style_text_color(s_tune_name_lbl,
                                    lv_color_hex(k_info[s_shown].color), 0);
    }
}

static void on_root(lv_event_t *e)
{
    int d = (int)(lv_intptr_t)lv_event_get_user_data(e);
    nal_tune_t t = *dr_engine_tune();
    t.root += d;
    dr_engine_retune(&t);
    refresh_tune();
}

static void on_chord(lv_event_t *e)
{
    (void)e;
    nal_tune_t t = *dr_engine_tune();
    t.chord = (t.chord + 1) % NAL_CHORD_COUNT;
    dr_engine_retune(&t);
    refresh_tune();
}

static void on_slider(lv_event_t *e)
{
    int i = (int)(lv_intptr_t)lv_event_get_user_data(e);
    nal_tune_t t = *dr_engine_tune();
    *tune_field(&t, i) = (int)lv_slider_get_value(lv_event_get_target_obj(e));
    dr_engine_retune(&t);
}

static void on_reset(lv_event_t *e)
{
    (void)e;
    dr_engine_reset_tune();
    refresh_tune();
}

static void on_tune_back(lv_event_t *e)
{
    (void)e;
    show_now_back();
}

static lv_obj_t *tap_box(lv_obj_t *parent, int x, int y, int w, int h,
                         lv_event_cb_t cb, void *ud)
{
    lv_obj_t *b = lv_obj_create(parent);
    flat(b, C_BG);
    lv_obj_set_size(b, w, h);
    lv_obj_set_pos(b, x, y);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(b, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);
    return b;
}

static void build_tune(void)
{
    s_tune_scr = lv_obj_create(NULL);
    flat(s_tune_scr, C_BG);

    lv_obj_t *back = tap_box(s_tune_scr, 0, 8, 64, 48, on_tune_back, 0);
    lv_obj_center(label(back, LV_SYMBOL_LEFT, F_TITLE, C_DIM));
    lv_obj_t *reset = tap_box(s_tune_scr, DR_SCREEN_W - 76, 8, 76, 48,
                              on_reset, 0);
    lv_obj_center(label(reset, "Reset", F_CAPTION, C_DIM));
    s_tune_name_lbl = label(s_tune_scr, "", F_BODY, C_TEXT);
    lv_obj_align(s_tune_name_lbl, LV_ALIGN_TOP_MID, 0, 22);

    /* Root: minus, note, plus. */
    int y = 70;
    lv_obj_t *rl = label(s_tune_scr, "Root", F_BODY, C_TEXT);
    lv_obj_set_pos(rl, PAD, y + 10);
    lv_obj_t *minus = tap_box(s_tune_scr, 104, y, 40, 40, on_root,
                              (void *)(lv_intptr_t)-1);
    flat(minus, C_SURFACE);
    lv_obj_set_style_radius(minus, 20, 0);
    lv_obj_set_style_bg_color(minus, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
    lv_obj_center(label(minus, LV_SYMBOL_MINUS, F_BODY, C_TEXT));
    s_root_lbl = label(s_tune_scr, "", F_TITLE, C_ACCENT);
    lv_obj_set_width(s_root_lbl, 40);
    lv_obj_set_style_text_align(s_root_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(s_root_lbl, 144, y + 8);
    lv_obj_t *plus = tap_box(s_tune_scr, DR_SCREEN_W - PAD - 40, y, 40, 40,
                             on_root, (void *)(lv_intptr_t)1);
    flat(plus, C_SURFACE);
    lv_obj_set_style_radius(plus, 20, 0);
    lv_obj_set_style_bg_color(plus, lv_color_hex(C_PRESSED), LV_STATE_PRESSED);
    lv_obj_center(label(plus, LV_SYMBOL_PLUS, F_BODY, C_TEXT));

    /* Chord: tap the row for the next one. */
    y = 120;
    lv_obj_t *crow = tap_box(s_tune_scr, 0, y, DR_SCREEN_W, 44, on_chord, 0);
    lv_obj_t *cl = label(crow, "Chord", F_BODY, C_TEXT);
    lv_obj_align(cl, LV_ALIGN_LEFT_MID, PAD, 0);
    s_chord_lbl = label(crow, "", F_BODY, C_ACCENT);
    lv_obj_align(s_chord_lbl, LV_ALIGN_RIGHT_MID, -PAD - 16, 0);
    lv_obj_t *chev = label(crow, LV_SYMBOL_RIGHT, F_CAPTION, C_DIM);
    lv_obj_align(chev, LV_ALIGN_RIGHT_MID, -PAD, 0);

    /* Sliders, 0..100. Same style as Entrain's volume slider. */
    y = 178;
    for (int i = 0; i < SL_COUNT; i++, y += 50) {
        lv_obj_t *l = label(s_tune_scr, k_slider_names[i], F_CAPTION, C_DIM);
        lv_obj_set_pos(l, PAD, y);
        lv_obj_t *sl = lv_slider_create(s_tune_scr);
        lv_obj_set_size(sl, DR_SCREEN_W - 2 * PAD - 8, 8);
        lv_obj_set_pos(sl, PAD + 4, y + 26);
        lv_slider_set_range(sl, 0, 100);
        lv_obj_set_style_bg_color(sl, lv_color_hex(C_SURFACE), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(sl, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(sl, lv_color_hex(C_ACCENT), LV_PART_INDICATOR);
        lv_obj_set_style_bg_color(sl, lv_color_hex(C_TEXT), LV_PART_KNOB);
        lv_obj_set_style_radius(sl, 2, LV_PART_MAIN);
        lv_obj_set_style_radius(sl, 2, LV_PART_INDICATOR);
        lv_obj_set_style_pad_all(sl, 9, LV_PART_KNOB);
        lv_obj_set_ext_click_area(sl, 18);
        lv_obj_add_event_cb(sl, on_slider, LV_EVENT_VALUE_CHANGED,
                            (void *)(lv_intptr_t)i);
        s_sliders[i] = sl;
    }
}

static void tick_now(void)
{
    if (lv_screen_active() != s_now) return;

    dr_state_t st = dr_engine_state();
    refresh_notes();
    lv_label_set_text(s_state_lbl, state_text(st));
    lv_label_set_text(s_play_icon,
                      st == DR_PLAYING || st == DR_PREPARING ? LV_SYMBOL_PAUSE
                                                             : LV_SYMBOL_PLAY);

    char buf[64];
    if (en_sys_millis() - s_vol_shown_ms < 1500) {
        lv_snprintf(buf, sizeof buf, "Volume %d", en_audio_get_volume());
    } else if (st == DR_PLAYING || st == DR_PAUSED) {
        uint32_t pm = dr_engine_dsp_permille();
        lv_snprintf(buf, sizeof buf, "retune %u ms   DSP %u.%u%%",
                    (unsigned)dr_engine_prepare_ms(),
                    (unsigned)(pm / 10), (unsigned)(pm % 10));
    } else {
        buf[0] = 0;
    }
    lv_label_set_text(s_stats_lbl, buf);
}

/* ---- entry points ------------------------------------------------------- */

void dr_ui_init(void)
{
    build_library();
    build_now();
    build_tune();
    if (!dr_engine_init()) {
        lv_obj_t *err = centered(s_lib, "Not enough memory for the synth",
                                 F_CAPTION, 0xF87171, DR_SCREEN_H - 64);
        (void)err;
    }
    lv_screen_load(s_lib);
}

void dr_ui_tick(void)
{
    dr_engine_tick();
    tick_now();
}

static void change_volume(int delta)
{
    int v = en_audio_get_volume() + delta;
    if (v < 0) v = 0;
    if (v > VOL_MAX) v = VOL_MAX;
    en_audio_set_volume(v);
    s_vol_shown_ms = en_sys_millis();
}

void dr_ui_key(dr_key_t key)
{
    if (lv_screen_active() == s_lib) {
        switch (key) {
        case DR_KEY_VOL_DOWN:
            s_sel = (s_sel + 1) % NAL_PRESET_COUNT;
            refresh_library();
            return;
        case DR_KEY_VOL_UP:
            s_sel = (s_sel + NAL_PRESET_COUNT - 1) % NAL_PRESET_COUNT;
            refresh_library();
            return;
        case DR_KEY_PLAY_PAUSE:
            open_preset(s_sel);
            return;
        case DR_KEY_BACK:
            en_sys_request_exit();
            return;
        }
        return;
    }

    switch (key) {
    case DR_KEY_VOL_UP:     change_volume(+5); break;
    case DR_KEY_VOL_DOWN:   change_volume(-5); break;
    case DR_KEY_PLAY_PAUSE: on_play(0); break;
    case DR_KEY_BACK:
        if (lv_screen_active() == s_tune_scr) show_now_back();
        else show_library();
        break;
    }
}

void dr_ui_shutdown(void)
{
    dr_engine_stop(600);
    dr_engine_shutdown();
    en_sys_backlight(100);
}
