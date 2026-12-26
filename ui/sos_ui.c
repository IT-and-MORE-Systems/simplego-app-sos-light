/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The page: head, the three sections side by side on one strip, brightness
 * and what is below it; and the step that moves everything.
 */
#include "sos_ui_priv.h"

#include <stdio.h>
#include <string.h>

#include "sos_dock_mock.h"

#define CONTENT_W       (SOS_SCREEN_W - 2 * SOS_MARGIN)
#define TICK_MS         10      /* the page's step while nothing moves */
#define LOAD_AFTER_MS   900     /* the pictures of the light come after the page has slid in */
#define TAKE_AT_MS      200     /* GO is held: the page's pictures are taken for the way */
#define HEAD_AT_MS      170     /* the page slides to the flashlight: the last one, of the head */
#define HOLD_OUT_MS     140     /* the line "Hold GO ..." changes with the section */
#define HOLD_IN_MS      240
#define TAB_CY          99      /* the sections' names */
#define TAB_GAP         56      /* between two, less if they are long ... */
#define TAB_GAP_MIN     28      /* ... but never under this */
#define TAB_OVER        14      /* the gold line reaches this far past a name */
#define DRAG_MIN        8
#define FIELD_Y         132
#define FIELD_H         104
#define HINT_CY         254

/* the sections from left to right */
static const sos_tab_t k_tab[SOS_PLACES] = { SOS_TAB_SOS, SOS_TAB_LIGHT, SOS_TAB_CUSTOM };
static const sos_text_id_t k_tab_text[SOS_PLACES] = { SOS_T_TAB_SOS, SOS_T_TAB_LIGHT, SOS_T_TAB_CUSTOM };
static const sos_text_id_t k_profile_name[SOS_PROFILE_COUNT] = {
    SOS_T_PROFILE_NORMAL, SOS_T_PROFILE_SAVER, SOS_T_PROFILE_RESERVE };
static const sos_text_id_t k_profile_line[SOS_PROFILE_COUNT] = {
    SOS_T_PROFILE_NORMAL_LINE, SOS_T_PROFILE_SAVER_LINE, SOS_T_PROFILE_RESERVE_LINE };

typedef struct {
    sos_app_t *app;
    sos_ui_cfg_t cfg;
    lv_obj_t *area, *flash;
    /* head */
    lv_obj_t *head, *title, *dot, *st1, *st2;
    lv_obj_t *tab[SOS_PLACES][2];       /* the name at rest, and chosen */
    lv_obj_t *tab_hit[SOS_PLACES];
    lv_obj_t *tab_ul;
    int tab_cx[SOS_PLACES];             /* the middle, in half pixels */
    int tab_w[SOS_PLACES];              /* the line under a name */
    int tab_gap;
    int line_l, line_r;                 /* the line now */
    lv_point_t tab_press;
    /* the strip with the sections */
    lv_obj_t *strip, *pane[SOS_PLACES];
    lv_obj_t *lens[SOS_PLACES], *row[SOS_PLACES];
    lv_obj_t *card, *ta, *counter, *hint, *note;
    sos_move_t pos;                     /* a place is SOS_ONE */
    bool press, drag;
    bool low_due;                       /* on the way to the flashlight: the part below is the next picture */
    int press_x, press_y, press_pos;
    uint32_t press_t;
    /* brightness and below */
    lv_obj_t *low, *br_lbl, *br_val, *ruler;
    lv_obj_t *pw_title, *pw_line, *pw_val;
    lv_obj_t *hold, *hold_clip, *hold_fill, *end_lbl, *end_chev, *light;
    int hold_tw;                        /* width of the hold line's text */
    sos_text_id_t hold_id;              /* which one it is, */
    int hold_opa;                       /* and how far it shows, 0..SOS_ONE */
    uint32_t stepped;                   /* the last step */
    sos_move_t fill;                    /* its gold, 0..SOS_HOLD_MS */
    /* the lamp; the flashlight has no film */
    sos_marks_t marks[SOS_PLACES];
    sos_lamp_t lamp[SOS_PLACES];
    sos_lamp_view_t view[SOS_PLACES];
    uint32_t opened;
    bool flash_white;
    bool fast;                          /* frames at the display's rate were asked for */
    int dock;
    int lang;
} ui_t;

static ui_t U;
static lv_timer_t *s_timer;

/* ---- small helpers ------------------------------------------------------ */

sos_app_t *sos_ui_app(void) { return U.app; }
uint32_t sos_ui_now(void) { return U.app->clock.now_ms(U.app->clock.ctx); }
const char *sos_ui_tr(sos_text_id_t id) { return sos_tr(U.app->lang, id); }

int sos_ui_place(void)
{
    int i = 0;
    while (i < SOS_PLACES - 1 && k_tab[i] != U.app->tab) i++;
    return i;
}

void sos_move_to(sos_move_t *m, int to, uint32_t ms, int (*ease)(int))
{
    *m = (sos_move_t){ .on = true, .t0 = sos_ui_now(), .ms = ms, .from = m->now, .to = to, .now = m->now, .ease = ease };
}

bool sos_move_step(sos_move_t *m)
{
    if (!m->on) return false;
    uint32_t t = sos_ui_now() - m->t0;
    if (t >= m->ms) {
        m->on = false;
        m->now = m->to;
        return true;
    }
    int x = (int)(t * SOS_ONE / m->ms);
    if (m->ease) x = m->ease(x);
    m->now = m->from + (m->to - m->from) * x / SOS_ONE;
    return true;
}

lv_obj_t *sos_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, SOS_COL(color), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_set_clickable(l, false);
    return l;
}

bool sos_text_set(lv_obj_t *l, const char *text)
{
    if (strcmp(lv_label_get_text(l), text) == 0) return false;
    lv_label_set_text(l, text);
    return true;
}

int sos_text_w(const lv_obj_t *l)
{
    lv_obj_update_layout(l);
    return lv_obj_get_width(l);
}

/* The top of a line whose middle is at cy, as CSS places Inter: LVGL's line
 * is a little higher than the font's own, by more the larger the font (28
 * high is the 21 px size, whose line rounds up most) */
int sos_line_top(const lv_font_t *f, int cy)
{
    int h = (int)lv_font_get_line_height(f);
    return cy - (h + 1) / 2 - h / 26 - (h == 28);
}

static int top_of(const lv_obj_t *l, int cy) { return sos_line_top(lv_obj_get_style_text_font(l, 0), cy); }

void sos_at_left(lv_obj_t *l, int x, int cy) { lv_obj_set_pos(l, x, top_of(l, cy)); }
void sos_at_right(lv_obj_t *l, int right, int cy) { lv_obj_set_pos(l, right - sos_text_w(l), top_of(l, cy)); }
void sos_at_center(lv_obj_t *l, int cx, int cy) { lv_obj_set_pos(l, cx - sos_text_w(l) / 2, top_of(l, cy)); }

lv_obj_t *sos_icon(lv_obj_t *parent, const lv_image_dsc_t *src, uint32_t color, int x, int y)
{
    lv_obj_t *im = lv_image_create(parent);
    lv_image_set_src(im, src);
    lv_obj_set_style_image_recolor(im, SOS_COL(color), 0);
    lv_obj_set_style_image_recolor_opa(im, LV_OPA_COVER, 0);
    lv_obj_set_clickable(im, false);
    lv_obj_set_pos(im, x, y);
    return im;
}

lv_obj_t *sos_box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_set_scrollable(b, false);
    lv_obj_set_clickable(b, false);
    return b;
}

void sos_ground(lv_obj_t *o, uint32_t color)
{
    lv_obj_set_style_bg_color(o, SOS_COL(color), 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
}

void sos_show(lv_obj_t *o, bool on)
{
    lv_obj_set_hidden(o, !on);
}

static lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, lv_event_cb_t cb, int arg)
{
    lv_obj_t *b = sos_box(parent, x, y, w, h);
    lv_obj_set_clickable(b, true);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)arg);
    return b;
}

static void rule(lv_obj_t *parent, int y)
{
    sos_ground(sos_box(parent, SOS_MARGIN, y, CONTENT_W, 1), SOS_C_LINE);
}

/* "Hold GO to signal" with GO in gold: the GO of the translation is found
 * in the text, so it works in every language */
static void hold_text(char *buf, size_t n)
{
    const char *text = sos_ui_tr(U.hold_id), *go = strstr(text, "GO");
    if (go) snprintf(buf, n, "%.*s#E9CC69 GO#%s", (int)(go - text), text, go + 2);
    else snprintf(buf, n, "%s", text);
}

/* the page takes no touch on the way to the signal, in it and on the way back */
static bool idle(void) { return !sos_app_busy(U.app); }

/* the field is left: the keyboard goes with it */
static void field_leave(void)
{
    if (!lv_obj_has_state(U.ta, LV_STATE_FOCUSED)) return;
    if (U.cfg.keyboard_away) U.cfg.keyboard_away(U.cfg.ctx);
    lv_obj_remove_state(U.ta, LV_STATE_FOCUSED);
    lv_obj_send_event(U.ta, LV_EVENT_DEFOCUSED, NULL);
}

/* ---- the sections: one strip, the line under their names goes along -------- */

/* the lamp as it is now, in a section that can be seen */
static void lamp_paint(int place)
{
    if (lv_obj_is_hidden(U.pane[place])) return;
    if (U.lens[place]) sos_lens_set(U.lens[place], &U.view[place].glass);
    sos_row_set(U.row[place], &U.view[place]);
}

/* Where the page is, a place is SOS_ONE; a little beyond at the ends. The gold
 * line goes from one name to the next: its front edge runs ahead, its back
 * edge follows; in half pixels. */
static void strip_at(int v)
{
    const int k = v < SOS_ONE ? 0 : SOS_PLACES - 2, x = v - k * SOS_ONE;
    const int lead = x < 0 ? x : LV_MIN(SOS_ONE, x * 135 / 100), lag = x < 0 ? x : LV_MAX(0, (x - 266) * 100 / 74);
    const int l0 = U.tab_cx[k] - U.tab_w[k], l1 = U.tab_cx[k + 1] - U.tab_w[k + 1];
    const int r0 = U.tab_cx[k] + U.tab_w[k], r1 = U.tab_cx[k + 1] + U.tab_w[k + 1];
    U.pos.now = v;
    U.line_l = (l0 + (l1 - l0) * lag / SOS_ONE + 1) / 2;
    U.line_r = LV_MAX((r0 + (r1 - r0) * lead / SOS_ONE + 1) / 2, U.line_l + 2);
}

/* and the page put there */
static void strip_put(int v)
{
    strip_at(v);
    for (int i = 0; i < SOS_PLACES; i++) {
        const int x = i * SOS_SCREEN_W - SOS_SCREEN_W * v / SOS_ONE;
        const bool in = x > -SOS_SCREEN_W && x < SOS_SCREEN_W;
        lv_obj_set_x(U.pane[i], x);
        if (in != lv_obj_is_hidden(U.pane[i])) continue;
        sos_show(U.pane[i], in);        /* what cannot be seen is not drawn */
        lamp_paint(i);
    }

    lv_obj_set_pos(U.tab_ul, U.line_l, Y_TAB_LINE);
    lv_obj_set_width(U.tab_ul, U.line_r - U.line_l);

    for (int i = 0; i < SOS_PLACES; i++) {
        const int o = LV_MAX(0, SOS_ONE - LV_ABS(v - i * SOS_ONE)) * 255 / SOS_ONE;
        lv_obj_set_style_text_opa(U.tab[i][1], (lv_opa_t)o, 0);
        lv_obj_set_style_text_opa(U.tab[i][0], (lv_opa_t)(255 - o), 0);
    }
}

static void strip_go(int place, uint32_t ms)
{
    if (place != SOS_AT_TEXT) field_leave();
    sos_app_set_tab(U.app, k_tab[place]);
    if (U.pos.now != place * SOS_ONE) sos_move_to(&U.pos, place * SOS_ONE, ms, sos_ease_slide);
}

/* ---- the line "Hold GO ...": its text belongs to the section ---- */

static sos_text_id_t hold_want(void) { return U.app->tab == SOS_TAB_LIGHT ? SOS_T_HOLD_LIGHT : SOS_T_HOLD_GO; }

/* the gold of the hold line: with the hold, back to nothing after it */
static void fill_put(int held)
{
    U.fill.now = held;
    lv_obj_set_width(U.hold_clip, U.hold_tw * held / (int)SOS_HOLD_MS);
}

/* that text, opa 0..SOS_ONE */
static void hold_put(sos_text_id_t id, int opa)
{
    char buf[128];
    U.hold_id = id;
    U.hold_opa = opa;
    if (sos_stage_shown() && U.app->phase == SOS_PH_PARTING) return;        /* the stage draws it */
    hold_text(buf, sizeof buf);
    if (sos_text_set(U.hold, buf)) {
        sos_text_set(U.hold_fill, buf);
        U.hold_tw = sos_text_w(U.hold);
        sos_at_center(U.hold, SOS_SCREEN_W / 2, HOLD_CY);
        lv_obj_set_pos(U.hold_clip, lv_obj_get_style_x(U.hold, 0), sos_line_top(&sos_font_inter_500_28, HOLD_CY));
        fill_put(U.fill.now);
    }
    lv_obj_set_style_text_opa(U.hold, (lv_opa_t)(opa * 255 / SOS_ONE), 0);
    lv_obj_set_style_text_opa(U.hold_fill, (lv_opa_t)(opa * 255 / SOS_ONE), 0);
}

/* the old one goes, then the new one comes; true: it changed */
static bool hold_step(uint32_t dt)
{
    const sos_text_id_t want = hold_want();
    const int ms = (int)LV_MIN(dt, 1000u);
    if (U.hold_id != want) {
        const int opa = U.hold_opa - ms * SOS_ONE / HOLD_OUT_MS;
        hold_put(opa > 0 ? U.hold_id : want, LV_MAX(opa, 0));
        return true;
    }
    if (U.hold_opa >= SOS_ONE) return false;
    hold_put(want, LV_MIN(U.hold_opa + ms * SOS_ONE / HOLD_IN_MS, SOS_ONE));
    return true;
}

/* ---- the way to the light ---- */

/* The next n pictures of the page for the way: as the page is when they are
 * needed, with the section's own line, and full of gold if GO starts it. */
static void take(int place, int beside, int n)
{
    const int held = U.fill.now, opa = U.hold_opa;
    const sos_text_id_t id = U.hold_id;
    const bool gold = U.app->phase == SOS_PH_PAGE ? sos_app_go_progress(U.app) > 0 : U.app->by_go;
    if (sos_stage_taken()) return;
    hold_put(place == SOS_AT_LIGHT ? SOS_T_HOLD_LIGHT : SOS_T_HOLD_GO, SOS_ONE);
    fill_put(gold ? (int)SOS_HOLD_MS : 0);
    while (n-- > 0 && sos_stage_next(place, beside)) {
    }
    if (sos_stage_taken()) sos_stage_ready();
    hold_put(id, opa);
    fill_put(held);
}

/* the place whose section still shows beside this one, -1: none */
static int beside(int place)
{
    const int off = U.pos.now - place * SOS_ONE;
    return !off ? -1 : off < 0 ? place - 1 : place + 1 < SOS_PLACES ? place + 1 : -1;
}

/* A tap on "Flashlight" or on its lamp: the page slides there and opens into
 * the light on the way. */
static void light_go(void)
{
    if (!idle() || sos_panel_shown()) return;
    const int to = SOS_AT_LIGHT * SOS_ONE;
    field_leave();
    while (sos_lens_load(U.lens[SOS_AT_LIGHT], &U.view[SOS_AT_LIGHT].glass)) {
    }
    lamp_paint(SOS_AT_LIGHT);
    sos_stage_drop();
    U.press = U.drag = false;
    /* the time runs from the tap on, the first picture comes before the first frame of the way */
    if (U.pos.on ? U.pos.to != to : U.pos.now != to) sos_move_to(&U.pos, to, SOS_MOVE_BACK_MS, sos_ease_slide);
    (void)sos_app_light(U.app, U.app->tab == SOS_TAB_LIGHT ? 0 : SOS_OPEN_MS);
    if (beside(SOS_AT_LIGHT) >= 0) take(SOS_AT_LIGHT, beside(SOS_AT_LIGHT), 1);
    U.low_due = true;
}

/* ---- the names and the strip under the finger ---- */

/* a finger that moved is no tap */
static bool moved(lv_point_t a, lv_point_t b)
{
    return LV_ABS(a.x - b.x) > DRAG_MIN || LV_ABS(a.y - b.y) > DRAG_MIN;
}

static void tab_touch(lv_event_t *e)
{
    lv_point_t p;
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    lv_indev_get_point(in, &p);
    if (lv_event_get_code(e) == LV_EVENT_PRESSED) {
        U.tab_press = p;
        return;
    }
    const int place = (int)(intptr_t)lv_event_get_user_data(e);
    if (moved(p, U.tab_press) || !idle() || sos_panel_shown()) return;
    if (place == SOS_AT_LIGHT) light_go();
    else strip_go(place, SOS_MOVE_IN_MS);
}

static void strip_touch(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *in = lv_indev_active();
    lv_point_t p = { 0, 0 };
    if (in) lv_indev_get_point(in, &p);
    if (code == LV_EVENT_PRESSED) {
        if (!idle()) return;
        U.press = true;
        U.drag = false;
        U.press_x = p.x;
        U.press_y = p.y;
        U.press_pos = U.pos.now;
        U.press_t = sos_ui_now();
        U.pos.on = false;               /* the finger holds it */
        return;
    }
    if (!U.press) return;
    const int dx = p.x - U.press_x, last = (SOS_PLACES - 1) * SOS_ONE;
    if (code == LV_EVENT_PRESSING) {
        if (LV_ABS(dx) > DRAG_MIN) U.drag = true;
        if (!U.drag) return;
        int v = U.press_pos - dx * SOS_ONE / SOS_SCREEN_W;
        if (v < 0) v = v * 3 / 10;                          /* at the ends it gives way like rubber */
        if (v > last) v = last + (v - last) * 3 / 10;
        if (v != U.pos.now) strip_put(v);
        return;
    }
    /* let go: to the nearest one, or one further where a quick move goes */
    const bool tap = !U.drag && code == LV_EVENT_RELEASED && LV_ABS(p.y - U.press_y) <= DRAG_MIN;
    U.press = false;
    const int at = sos_ui_place();
    int to = at;
    /* from the section that is chosen, also if the page was still on its way
     * there: each quick move is one section */
    if (U.drag && (uint32_t)LV_ABS(dx) * 10 > (sos_ui_now() - U.press_t) * 4)
        to = dx < 0 ? LV_MAX(U.press_pos / SOS_ONE, at) + 1 : LV_MIN((U.press_pos + SOS_ONE - 1) / SOS_ONE, at) - 1;
    else if (U.drag) to = (U.pos.now + SOS_ONE / 2) / SOS_ONE;
    U.drag = false;
    /* a tap on the flashlight's lamp */
    const int x = p.x - (SOS_AT_LIGHT * SOS_SCREEN_W - SOS_SCREEN_W * U.pos.now / SOS_ONE);
    if (tap && x >= 0 && x < SOS_SCREEN_W && p.y >= Y_LENS && p.y < Y_LENS + SOS_LENS_H) light_go();
    else strip_go(LV_CLAMP(0, to, SOS_PLACES - 1), SOS_MOVE_FINGER_MS);
}

/* ---- other touches ------------------------------------------------------------ */

static void close_click(lv_event_t *e)
{
    (void)e;
    if (!idle()) return;
    sos_app_on_close(U.app);
    if (U.cfg.on_close) U.cfg.on_close(U.cfg.ctx);
}

static void ruler_value(void *ctx, int percent)
{
    (void)ctx;
    sos_app_set_brightness(U.app, percent);
}

static void ruler_touch(void *ctx, bool down)
{
    (void)ctx;
    for (int i = 0; i < SOS_PLACES; i++) sos_lamp_ruler(&U.lamp[i], sos_ui_now(), down && idle());
}

static void panel_click(lv_event_t *e)
{
    if (!idle() || sos_panel_shown()) return;
    field_leave();
    /* the page behind it is taken as it will stand */
    U.pos.on = false;
    strip_put(sos_ui_place() * SOS_ONE);
    hold_put(hold_want(), SOS_ONE);
    sos_panel_open((int)(intptr_t)lv_event_get_user_data(e));
}

static void ta_insert(lv_event_t *e)
{
    const char *txt = lv_event_get_param(e);
    if (!txt || !txt[0]) return;
    if (strcmp(txt, "\b") == 0) return;                 /* delete */
    if (strcmp(txt, "\n") == 0) {                       /* Enter: not text */
        lv_textarea_set_insert_replace(U.ta, "");
        return;
    }
    size_t chars = 0;
    for (const char *c = lv_textarea_get_text(U.ta); *c; c++)
        if (((unsigned char)*c & 0xC0u) != 0x80u) chars++;      /* UTF-8 characters */
    if (sos_app_filter_insert(U.app, txt, chars) != SOS_FILTER_ACCEPT)
        lv_textarea_set_insert_replace(U.ta, "");        /* refused, hint is on */
}

static void ta_changed(lv_event_t *e)
{
    (void)e;
    sos_app_set_text(U.app, lv_textarea_get_text(U.ta));
    sos_marks_of(&U.marks[SOS_AT_TEXT], U.app->custom_valid ? &U.app->seq_custom : NULL);
    sos_row_set_text(U.row[SOS_AT_TEXT], U.app->custom_valid ? &U.app->seq_custom : NULL);
    lamp_paint(SOS_AT_TEXT);
    sos_lamp_restart(&U.lamp[SOS_AT_TEXT]);
}

static void ta_focus(lv_event_t *e)
{
    (void)e;
    sos_ui_refresh();                                   /* the field's frame */
}

static void flash_touch(lv_event_t *e)
{
    (void)e;
    sos_app_touch(U.app, sos_ui_now());
}

#ifndef SOS_NO_DOCK_MOCK
static void go_down(void *ctx) { (void)ctx; (void)sos_ui_go_down(); }
static void go_up(void *ctx) { (void)ctx; sos_app_go_up(U.app); }
#endif

/* ---- the controller's hooks ------------------------------------------------------ */

static void on_light(void *ctx, bool on, uint32_t t)
{
    (void)ctx;
    U.flash_white = on;
    if (U.cfg.light) U.cfg.light(U.cfg.ctx, on, t);
    else lv_obj_set_style_bg_color(U.flash, on ? lv_color_white() : lv_color_black(), 0);
}

static void on_change(void *ctx)
{
    (void)ctx;
    sos_ui_refresh();
}

static void dock_to(int px)
{
    if (px == U.dock) return;
    U.dock = px;
    if (U.cfg.dock_shift) U.cfg.dock_shift(U.cfg.ctx, px);
#ifndef SOS_NO_DOCK_MOCK
    if (U.cfg.dock_mock) sos_dock_mock_shift(px);
#endif
}

static void on_phase(void *ctx, sos_phase_t ph)
{
    (void)ctx;
    switch (ph) {
    case SOS_PH_OPENING:
        break;
    case SOS_PH_PARTING:
        field_leave();
        take(sos_ui_place(), beside(sos_ui_place()), 3);
        U.press = U.drag = false;
        break;
    case SOS_PH_SIGNAL:                 /* the lamp covers everything: dark, or the flashlight's light */
        if (!U.cfg.light) sos_show(U.flash, true);
        sos_stage_hide();
        if (U.cfg.armed) U.cfg.armed(U.cfg.ctx);
        break;
    case SOS_PH_RETURN:
        if (!sos_stage_taken()) sos_ui_signal_over();   /* the start was refused */
        break;
    case SOS_PH_PAGE:
        sos_stage_hide();
        strip_put(U.pos.now);           /* it may have been stopped on its way */
        hold_put(U.hold_id, U.hold_opa);
        sos_show(U.flash, false);
        dock_to(0);
        break;
    }
}

void sos_ui_signal_over(void)
{
    if (!U.app) return;
    sos_stage_hide();                   /* it still shows when the host refused the light */
    fill_put(0);
    hold_put(hold_want(), SOS_ONE);
    for (int i = 0; i < SOS_PLACES; i++) sos_lamp_restart(&U.lamp[i]);
    const int i = sos_ui_place();
    U.pos.on = false;
    strip_put(i * SOS_ONE);
    if (i != SOS_AT_LIGHT)
        sos_lamp_step(&U.lamp[i], sos_ui_now(), &U.marks[i], false, 0, U.app->brightness, &U.view[i]);
    lamp_paint(i);
    if (sos_stage_take(i)) {
        dock_to(SOS_DOCK_AWAY);
        sos_stage_return(0);
    } else {
        dock_to(0);
    }
    sos_show(U.flash, false);
    lv_obj_set_style_bg_color(U.flash, lv_color_black(), 0);        /* the next one begins dark, or says so */
    U.flash_white = false;
}

/* ---- the step --------------------------------------------------------------------- */

/* the film plays on the page as it stands: power profile Normal, nothing
 * open over it, no finger moving it */
static bool may_play(int place)
{
    return U.app->phase == SOS_PH_PAGE && U.app->profile == SOS_PROFILE_NORMAL && sos_lens_ready(U.lens[0]) &&
           U.app->tab == k_tab[place] && !U.drag && !sos_panel_shown() &&
           !lv_obj_has_state(U.ta, LV_STATE_FOCUSED) && lv_obj_is_visible(U.low);
}

static bool lamp_step(uint32_t now)
{
    bool changed = false;
    unsigned go = U.app->phase == SOS_PH_PARTING && U.app->by_go ? SOS_HOLD_MS : sos_app_go_progress(U.app);
    for (int i = 0; i < SOS_PLACES; i++) {
        sos_lamp_view_t v;
        if (i == SOS_AT_LIGHT) sos_lamp_steady(U.app->brightness, &v);      /* it stands on */
        else sos_lamp_step(&U.lamp[i], now, &U.marks[i], may_play(i), U.app->tab == k_tab[i] ? go : 0, U.app->brightness, &v);
        if (sos_lamp_same(&v, &U.view[i])) continue;
        U.view[i] = v;
        lamp_paint(i);
        changed = true;
    }
    return changed;
}

static void step_cb(lv_timer_t *t)
{
    (void)t;
    sos_app_poll(U.app);
    if (!U.app) return;
    uint32_t now = sos_ui_now(), dt = now - U.stepped;
    U.stepped = now;
    bool moving = U.app->phase == SOS_PH_OPENING;

    if (sos_move_step(&U.pos)) {
        /* what the stage covers is not moved: it is put in its place after the light */
        if (U.app->phase == SOS_PH_PARTING && sos_stage_shown()) strip_at(U.pos.now);
        else strip_put(U.pos.now);
        moving = true;
    }
    moving = hold_step(dt) || moving;
    moving = sos_panel_step() || moving || U.drag;

    /* GO */
    unsigned held = sos_app_go_progress(U.app);
    if (U.app->phase == SOS_PH_PARTING && U.app->by_go) held = SOS_HOLD_MS;
    if (held) {
        U.fill.on = false;
        if ((int)held != U.fill.now) fill_put((int)held);
        moving = true;
        if (held >= TAKE_AT_MS && !sos_stage_taken() && !sos_panel_shown() && sos_app_current_seq(U.app))
            take(sos_ui_place(), beside(sos_ui_place()), 1);
    } else if (U.app->phase == SOS_PH_PAGE) {
        if (U.fill.now && !U.fill.on) sos_move_to(&U.fill, 0, SOS_CHARGE_BACK_MS, NULL);
        if (sos_move_step(&U.fill)) {
            fill_put(U.fill.now);
            moving = true;
        }
        if (!sos_stage_shown()) sos_stage_drop();       /* let go early */
    }
    if (U.app->phase == SOS_PH_OPENING && (U.low_due || sos_app_phase_ms(U.app) >= HEAD_AT_MS)) {
        take(SOS_AT_LIGHT, beside(SOS_AT_LIGHT), 1);        /* never two in one frame */
        U.low_due = false;
    }

    moving = lamp_step(now) || moving || U.lamp[SOS_AT_SOS].touched;

    /* the way to the signal and back */
    if (U.app->phase == SOS_PH_PARTING || U.app->phase == SOS_PH_RETURN) {
        bool back = U.app->phase == SOS_PH_RETURN;
        unsigned ms = back ? SOS_RETURN_MS : SOS_PART_MS, at = LV_MIN(sos_app_phase_ms(U.app), ms);
        int p = (int)(at * SOS_ONE / ms);
        if (sos_stage_taken()) {
            const int place = sos_ui_place();
            const sos_stage_slide_t slide = {
                .dx = place * SOS_SCREEN_W - SOS_SCREEN_W * U.pos.now / SOS_ONE, .line_l = U.line_l, .line_r = U.line_r,
                .hold = U.hold_id == hold_want() ? (unsigned)U.hold_opa / 4u : 0u };
            if (back) sos_stage_return(p);
            else sos_stage_part(p, U.app->by_go ? NULL : &slide);
            dock_to(sos_stage_dock(p, back));
        }
        moving = true;
    }

    /* the pictures of the light, one at a time while the page stands */
    if (!sos_lens_ready(U.lens[0]) && !moving && !U.press && now - U.opened >= LOAD_AFTER_MS) {
        (void)sos_lens_load(U.lens[0], NULL);
        for (int i = 0; i < SOS_PLACES; i++) lamp_paint(i);
    }

    if (moving != U.fast) {
        U.fast = moving;
        lv_timer_set_period(s_timer, moving ? 1 : TICK_MS);
        if (U.cfg.every_frame) U.cfg.every_frame(U.cfg.ctx, moving);
    }
}

/* ---- construction ------------------------------------------------------- */

static void build_head(void)
{
    lv_obj_t *h = U.head = sos_box(U.area, 0, 0, SOS_SCREEN_W, Y_HEAD_H);
    sos_ground(h, SOS_C_BACKGROUND);
    sos_icon(h, &sos_img_chevron_down, SOS_C_GOLD, 27, 24);
    U.title = sos_label(h, &sos_font_inter_600_28, SOS_C_TEXT);
    U.dot = sos_box(h, 0, 0, 7, 7);
    sos_ground(U.dot, SOS_C_STATUS_DOT);
    lv_obj_set_style_radius(U.dot, LV_RADIUS_CIRCLE, 0);
    U.st1 = sos_label(h, &sos_font_inter_600_14, SOS_C_TEXT);
    U.st2 = sos_label(h, &sos_font_inter_400_13, SOS_C_TEXT_SECOND);
    rule(h, 72);
    for (int i = 0; i < SOS_PLACES; i++) {
        U.tab[i][0] = sos_label(h, &sos_font_inter_500_18, SOS_C_TEXT_SECOND);
        U.tab[i][1] = sos_label(h, &sos_font_inter_600_18, SOS_C_TEXT);
        U.tab_hit[i] = button(h, 0, 74, 10, 50, tab_touch, i);
        lv_obj_add_event_cb(U.tab_hit[i], tab_touch, LV_EVENT_PRESSED, (void *)(intptr_t)i);
    }
    U.tab_ul = sos_box(h, 0, Y_TAB_LINE, 10, 2);
    sos_ground(U.tab_ul, SOS_C_GOLD);
    lv_obj_set_style_radius(U.tab_ul, 1, 0);
    button(h, 0, 0, 230, 72, close_click, 0);       /* the chevron's touch area is larger than the icon */
}

static void build_sections(void)
{
    U.strip = sos_box(U.area, 0, Y_HEAD_H, SOS_SCREEN_W, MID_H);
    lv_obj_set_clickable(U.strip, true);
    lv_obj_add_event_cb(U.strip, strip_touch, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(U.strip, strip_touch, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(U.strip, strip_touch, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(U.strip, strip_touch, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_add_event_cb(U.strip, strip_touch, LV_EVENT_INDEV_RESET, NULL);      /* another finger took over */
    for (int i = 0; i < SOS_PLACES; i++) {
        U.pane[i] = sos_box(U.strip, i * SOS_SCREEN_W, 0, SOS_SCREEN_W, MID_H);
        sos_ground(U.pane[i], SOS_C_BACKGROUND);
        lv_obj_set_hidden(U.pane[i], true);     /* strip_put() shows what is in sight */
    }

    U.lens[SOS_AT_SOS] = sos_lens_create(U.pane[SOS_AT_SOS], U.cfg.decode, U.cfg.ctx);
    U.lens[SOS_AT_LIGHT] = sos_lens_again(U.pane[SOS_AT_LIGHT], U.lens[SOS_AT_SOS]);
    for (int i = SOS_AT_SOS; i <= SOS_AT_LIGHT; i++) {
        lv_obj_set_pos(U.lens[i], 0, Y_LENS - Y_HEAD_H);
        U.row[i] = sos_row_create(U.pane[i], 276 + 2 * SOS_ROW_GLOW, ROW_H);
        lv_obj_set_pos(U.row[i], (SOS_SCREEN_W - 276) / 2 - SOS_ROW_GLOW, ROW_Y - Y_HEAD_H);
    }
    sos_row_set_sos(U.row[SOS_AT_SOS]);
    sos_row_set_light(U.row[SOS_AT_LIGHT]);

    lv_obj_t *p = U.pane[SOS_AT_TEXT];
    U.row[SOS_AT_TEXT] = sos_row_create(p, SOS_SCREEN_W, TEXT_ROW_H);
    lv_obj_set_pos(U.row[SOS_AT_TEXT], 0, TEXT_ROW_Y - Y_HEAD_H);
    U.card = sos_box(p, SOS_MARGIN, FIELD_Y - Y_HEAD_H, CONTENT_W, FIELD_H);
    sos_ground(U.card, SOS_C_SURFACE);
    lv_obj_set_style_radius(U.card, 18, 0);
    lv_obj_set_style_border_width(U.card, 1, 0);
    lv_obj_set_style_border_color(U.card, SOS_COL(SOS_C_TILE_BORDER), 0);

    U.ta = lv_textarea_create(U.card);
    lv_obj_remove_style_all(U.ta);
    lv_obj_set_pos(U.ta, 18, 12);
    lv_obj_set_size(U.ta, 384, 58);
    lv_textarea_set_max_length(U.ta, SOS_TEXT_MAX_CHARS);
    lv_textarea_set_one_line(U.ta, false);
    lv_obj_set_style_text_font(U.ta, &sos_font_inter_400_20, 0);
    lv_obj_set_style_text_color(U.ta, SOS_COL(SOS_C_TEXT), 0);
    lv_obj_set_style_text_line_space(U.ta, 28 - (int)lv_font_get_line_height(&sos_font_inter_400_20), 0);
    lv_obj_set_style_pad_top(U.ta, sos_line_top(&sos_font_inter_400_20, 14), 0);
    lv_obj_set_style_text_font(U.ta, &sos_font_inter_400_20, LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_text_color(U.ta, SOS_COL(SOS_C_TEXT_DISABLED), LV_PART_TEXTAREA_PLACEHOLDER);
    lv_obj_set_style_border_side(U.ta, LV_BORDER_SIDE_LEFT, LV_PART_CURSOR);
    lv_obj_set_style_border_width(U.ta, 2, LV_PART_CURSOR);
    lv_obj_set_style_border_color(U.ta, SOS_COL(SOS_C_GOLD_TOP), LV_PART_CURSOR);
    lv_obj_set_style_bg_opa(U.ta, LV_OPA_TRANSP, LV_PART_CURSOR);
    lv_obj_add_event_cb(U.ta, ta_insert, LV_EVENT_INSERT, NULL);
    lv_obj_add_event_cb(U.ta, ta_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(U.ta, ta_focus, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(U.ta, ta_focus, LV_EVENT_DEFOCUSED, NULL);

    U.counter = sos_label(U.card, &sos_font_inter_500_14, SOS_C_TEXT_DISABLED);
    U.hint = sos_label(p, &sos_font_inter_500_15, SOS_C_WARNING);
    U.note = sos_label(p, &sos_font_inter_500_15, SOS_C_TEXT_SECOND);
}

static void build_low(void)
{
    /* places in the part below the lens: Y_LOW is its top */
    lv_obj_t *l = U.low = sos_box(U.area, 0, Y_LOW, SOS_SCREEN_W, LOW_H);
    sos_ground(l, SOS_C_BACKGROUND);
    U.br_lbl = sos_label(l, &sos_font_inter_500_21, SOS_C_TEXT);
    U.br_val = sos_label(l, &sos_font_inter_500_21, SOS_C_TEXT);
    sos_ruler_cfg_t rc = { .min = SOS_BRIGHTNESS_MIN, .max = SOS_BRIGHTNESS_MAX, .steps = 50,
                           .value = ruler_value, .touch = ruler_touch };
    U.ruler = sos_ruler_create(l, &rc, U.app->brightness);
    lv_obj_set_pos(U.ruler, SOS_MARGIN, 37);
    sos_icon(l, &sos_img_sun, SOS_C_GOLD_TOP, SOS_SCREEN_W - 28 - 30, 39);
    rule(l, 82);

    sos_icon(l, &sos_img_leaf, SOS_C_GOLD_TOP, 29, 94);
    U.pw_title = sos_label(l, &sos_font_inter_600_21, SOS_C_TEXT);
    U.pw_line = sos_label(l, &sos_font_inter_400_17, SOS_C_TEXT_SECOND);
    U.pw_val = sos_label(l, &sos_font_inter_600_20, SOS_C_GOLD_TOP);
    sos_icon(l, &sos_img_chevron_right, SOS_C_GOLD_TOP, SOS_SCREEN_W - 27 - 24, 96);
    button(l, 0, 83, SOS_SCREEN_W, 66, panel_click, SOS_PANEL_POWER);

    U.hold = sos_label(l, &sos_font_inter_500_28, SOS_C_TEXT);
    lv_label_set_recolor(U.hold, true);
    /* the hold fill: a gold copy of the line, shown from the left up to the
     * hold's progress (the clip box grows, the text inside stays put). GO
     * keeps its lighter gold, so the word stays readable */
    U.hold_clip = sos_box(l, 0, 0, 0, 0);
    U.hold_fill = sos_label(U.hold_clip, &sos_font_inter_500_28, SOS_C_GOLD);
    lv_label_set_recolor(U.hold_fill, true);
    U.end_lbl = sos_label(l, &sos_font_inter_500_18, SOS_C_GOLD_TOP);
    U.end_chev = sos_icon(l, &sos_img_chevron_small, SOS_C_GOLD_TOP, 0, 0);
    button(l, 60, 193, SOS_SCREEN_W - 120, 36, panel_click, SOS_PANEL_END);
    U.light = sos_label(l, &sos_font_inter_400_17, SOS_C_TEXT_SECOND);
}

void sos_ui_create(lv_obj_t *screen, sos_app_t *app, const sos_ui_cfg_t *cfg)
{
    if (s_timer) lv_timer_delete(s_timer);
    s_timer = NULL;
    memset(&U, 0, sizeof(U));
    U.app = app;
    U.cfg = *cfg;
    U.lang = -1;
    U.opened = sos_ui_now();
    U.stepped = U.opened;
    U.hold_id = hold_want();
    U.hold_opa = SOS_ONE;
    for (int i = 0; i < SOS_PLACES; i++) sos_lamp_init(&U.lamp[i]);
    sos_marks_of(&U.marks[SOS_AT_SOS], &app->seq_sos);

    sos_tools_set(cfg->tools);

    lv_obj_remove_style_all(screen);
    sos_ground(screen, SOS_C_BACKGROUND);
    lv_obj_set_scrollable(screen, false);

    U.area = sos_box(screen, 0, 0, SOS_SCREEN_W, SOS_AREA_H);
    build_sections();
    build_head();
    build_low();
    sos_stage_src_t src = { .head = U.head, .low = U.low };
    for (int i = 0; i < SOS_PLACES; i++) src.pane[i] = U.pane[i], src.lens[i] = U.lens[i], src.row[i] = U.row[i];
    sos_stage_create(screen, &src);
    sos_panel_create(screen);

#ifndef SOS_NO_DOCK_MOCK
    if (cfg->dock_mock) {               /* MOCK of the host's Dock */
        sos_dock_cbs_t cbs = { go_down, go_up, NULL };
        (void)sos_dock_mock_bg(screen);
        sos_dock_mock_controls(screen, &cbs);
    }
#endif
    /* the App's own white and black where the host has no lamp */
    U.flash = sos_box(screen, 0, 0, SOS_SCREEN_W, SOS_SCREEN_H);
    sos_ground(U.flash, 0x000000);
    lv_obj_set_clickable(U.flash, true);
    lv_obj_set_hidden(U.flash, true);
    lv_obj_add_event_cb(U.flash, flash_touch, LV_EVENT_PRESSED, NULL);

    app->on_light = on_light;
    app->on_change = on_change;
    app->on_phase = on_phase;
    app->ui_ctx = NULL;

    if (app->text[0]) lv_textarea_set_text(U.ta, app->text);        /* the App has kept one */
    sos_ui_refresh();
    (void)lamp_step(U.opened);
    /* what the first frame shows is there: the state of rest, or the lamp that stands on */
    const int at = sos_ui_place();
    while (sos_lens_load(U.lens[0], &U.view[at == SOS_AT_LIGHT ? at : SOS_AT_SOS].glass)) {
    }
    strip_put(at * SOS_ONE);
    lamp_paint(at);                     /* it was painted before its pictures were there */
    s_timer = lv_timer_create(step_cb, TICK_MS, NULL);
}

void sos_ui_destroy(void)
{
    if (s_timer) lv_timer_delete(s_timer);
    s_timer = NULL;
    if (U.app) {
        if (U.fast && U.cfg.every_frame) U.cfg.every_frame(U.cfg.ctx, false);
        dock_to(0);
        U.app->on_light = NULL;
        U.app->on_change = NULL;
        U.app->on_phase = NULL;
        sos_panel_destroy();
        sos_stage_destroy();
    }
    sos_tools_set(NULL);
    memset(&U, 0, sizeof(U));
}

bool sos_ui_panel_close(void)
{
    return U.app && sos_panel_close();
}

bool sos_ui_go_down(void)
{
    if (sos_panel_shown()) {
        sos_panel_close();
        return false;
    }
    sos_app_go_down(U.app);
    return true;
}

/* ---- refresh ------------------------------------------------------------ */

/* The names of the sections: the same gap between them, the group in the
 * middle, the gold line inside the margins. */
static void names_put(void)
{
    int w[SOS_PLACES], all = 0;
    for (int i = 0; i < SOS_PLACES; i++) {
        for (int k = 0; k < 2; k++) sos_text_set(U.tab[i][k], sos_ui_tr(k_tab_text[i]));
        w[i] = sos_text_w(U.tab[i][0]);
        U.tab_w[i] = sos_text_w(U.tab[i][1]) + 2 * TAB_OVER;
        all += w[i];
    }
    U.tab_gap = LV_CLAMP(TAB_GAP_MIN, (CONTENT_W - 2 * TAB_OVER - all) / (SOS_PLACES - 1), TAB_GAP);
    /* a chosen name is a little wider than the others: closer together, then */
    const int last = SOS_PLACES - 1;
    int x;                              /* where the first one begins, half pixels */
    for (;; U.tab_gap--) {
        x = SOS_SCREEN_W - all - last * U.tab_gap;
        if (U.tab_gap <= TAB_GAP_MIN) break;
        if (x + w[0] - U.tab_w[0] >= 2 * SOS_MARGIN && x + w[last] - U.tab_w[last] >= 2 * SOS_MARGIN) break;
    }
    for (int i = 0; i < SOS_PLACES; i++) {
        U.tab_cx[i] = x + w[i];
        x += 2 * (w[i] + U.tab_gap);
        for (int k = 0; k < 2; k++)
            lv_obj_set_pos(U.tab[i][k], (U.tab_cx[i] - sos_text_w(U.tab[i][k]) + 1) / 2,
                           sos_line_top(&sos_font_inter_600_18, TAB_CY));
        /* half of the gap on either side takes the touch, at the ends all that is there */
        const int l = i ? (U.tab_cx[i] - w[i] - U.tab_gap) / 2 : 0;
        const int e = i < SOS_PLACES - 1 ? (U.tab_cx[i] + w[i] + U.tab_gap) / 2 : SOS_SCREEN_W;
        lv_obj_set_pos(U.tab_hit[i], l, 74);
        lv_obj_set_width(U.tab_hit[i], e - l);
    }
}

static void refresh_language(void)
{
    if (U.lang == (int)U.app->lang) return;
    U.lang = (int)U.app->lang;
    sos_text_set(U.title, sos_ui_tr(SOS_T_TITLE));
    sos_at_left(U.title, 62, 39);
    sos_text_set(U.st1, sos_ui_tr(SOS_T_READY));
    sos_text_set(U.st2, sos_ui_tr(SOS_T_NO_INTERNET));
    sos_at_right(U.st1, SOS_SCREEN_W - SOS_MARGIN, 28);
    sos_at_right(U.st2, SOS_SCREEN_W - SOS_MARGIN, 50);
    lv_obj_set_pos(U.dot, SOS_SCREEN_W - SOS_MARGIN - sos_text_w(U.st1) - 14, 25);
    names_put();
    strip_put(U.pos.now);

    lv_textarea_set_placeholder_text(U.ta, sos_ui_tr(SOS_T_CUSTOM_PLACEHOLDER));
    sos_text_set(U.br_lbl, sos_ui_tr(SOS_T_BRIGHTNESS));
    sos_at_left(U.br_lbl, SOS_MARGIN, 22);
    sos_text_set(U.pw_title, sos_ui_tr(SOS_T_POWER_PROFILE));
    sos_at_left(U.pw_title, 68, 108);

    lv_obj_set_height(U.hold_clip, (int)lv_font_get_line_height(&sos_font_inter_500_28));
    hold_put(U.hold_id, U.hold_opa);
    sos_text_set(U.light, sos_ui_tr(SOS_T_LIGHT_ONLY));
    sos_at_center(U.light, SOS_SCREEN_W / 2, 235);
}

static void refresh_custom(void)
{
    sos_app_t *app = U.app;
    char cnt[16];
    snprintf(cnt, sizeof cnt, "%u/%u", (unsigned)app->text_chars, (unsigned)SOS_TEXT_MAX_CHARS);
    if (sos_text_set(U.counter, cnt)) sos_at_right(U.counter, CONTENT_W - 20, FIELD_H - 21);

    /* the refused-character hint names the character: "!" has no Morse code */
    char hint[96];
    sos_fmt(hint, sizeof hint, sos_ui_tr(SOS_T_REFUSED_CHAR), app->refused_ch, NULL);
    sos_text_set(U.hint, hint);
    sos_at_left(U.hint, SOS_MARGIN + 4, HINT_CY - Y_HEAD_H);
    sos_show(U.hint, app->hint_refused);

    /* the note under the field for a transliterated letter: "ä is sent as AE"
     * (up to two letters named; the hint, when it is up, takes the place) */
    uint32_t cps[3];
    size_t nc = sos_translit_chars(app->text, cps, 3);
    char note[160] = "";
    for (size_t i = 0; i < nc && i < 2; i++) {
        char ch[5] = { 0 };
        size_t o = 0;
        uint32_t c = cps[i];
        if (c < 0x800) { ch[o++] = (char)(0xC0 | (c >> 6)); ch[o++] = (char)(0x80 | (c & 0x3F)); }
        else { ch[o++] = (char)(0xE0 | (c >> 12)); ch[o++] = (char)(0x80 | ((c >> 6) & 0x3F)); ch[o++] = (char)(0x80 | (c & 0x3F)); }
        char one[64];
        sos_fmt(one, sizeof one, sos_ui_tr(SOS_T_TRANSLIT_NOTE), ch, sos_translit(c));
        if (i) strncat(note, "  \xC2\xB7  ", sizeof note - strlen(note) - 1);
        strncat(note, one, sizeof note - strlen(note) - 1);
    }
    if (nc > 2) strncat(note, " \xE2\x80\xA6", sizeof note - strlen(note) - 1);
    sos_text_set(U.note, note);
    sos_at_left(U.note, SOS_MARGIN + 4, HINT_CY - Y_HEAD_H);
    sos_show(U.note, nc && !app->hint_refused);

    /* a hold on an empty text: the field's frame turns amber */
    lv_obj_set_style_border_color(U.card, SOS_COL(app->start_refused_empty ? SOS_C_WARNING :
        lv_obj_has_state(U.ta, LV_STATE_FOCUSED) ? SOS_C_GOLD : SOS_C_TILE_BORDER), 0);
}

static void refresh_low(void)
{
    sos_app_t *app = U.app;
    char v[96], min[8];
    snprintf(v, sizeof v, "%u%%", (unsigned)app->brightness);
    if (sos_text_set(U.br_val, v)) sos_at_right(U.br_val, SOS_SCREEN_W - SOS_MARGIN, 22);
    sos_ruler_set(U.ruler, app->brightness);

    if (sos_text_set(U.pw_line, sos_ui_tr(k_profile_line[app->profile]))) sos_at_left(U.pw_line, 68, 133);
    if (sos_text_set(U.pw_val, sos_ui_tr(k_profile_name[app->profile]))) sos_at_right(U.pw_val, SOS_SCREEN_W - 56, 108);

    unsigned m = sos_app_lock_minutes(app);
    bool three = app->end_taps == 3;
    snprintf(min, sizeof min, "%u", m);
    sos_fmt(v, sizeof v, sos_ui_tr(m ? (three ? SOS_T_END_LINE_TRIPLE_AFTER : SOS_T_END_LINE_DOUBLE_AFTER)
                                     : (three ? SOS_T_END_LINE_TRIPLE : SOS_T_END_LINE_DOUBLE)), min, NULL);
    if (sos_text_set(U.end_lbl, v)) {
        int w = sos_text_w(U.end_lbl), x = (SOS_SCREEN_W - w - 24) / 2;
        sos_at_left(U.end_lbl, x, 209);
        lv_obj_set_pos(U.end_chev, x + w + 4, 199);
    }
}

void sos_ui_refresh(void)
{
    if (!U.app) return;
    refresh_language();
    refresh_low();
    refresh_custom();
    sos_panel_refresh();
}

/* ---- for the host and the PC scenario ------------------------------------- */

lv_obj_t *sos_ui_textarea(void) { return U.ta; }
int sos_ui_panel(void) { return sos_panel_which(); }
bool sos_ui_moving(void) { return U.fast; }
bool sos_ui_flash_visible(void) { return !lv_obj_is_hidden(U.flash); }
bool sos_ui_flash_is_white(void) { return U.flash_white; }
/* how much of the hold line is filled, 0..1000 (of its text width) */
int sos_ui_hold_fill_permille(void) { return U.fill.now * 1000 / (int)SOS_HOLD_MS; }
bool sos_ui_translit_note_visible(void) { return !lv_obj_is_hidden(U.note); }
int sos_ui_section_permille(void) { return U.pos.now * 1000 / SOS_ONE; }
lv_obj_t *sos_ui_text_row(void) { return U.row[SOS_AT_TEXT]; }
const sos_lamp_view_t *sos_ui_lamp(int place) { return &U.view[place]; }
int sos_ui_name_gap(void) { return U.tab_gap; }
void sos_ui_name(int place, int *x1, int *x2)
{
    *x1 = (U.tab_cx[place] - U.tab_w[place]) / 2;
    *x2 = (U.tab_cx[place] + U.tab_w[place] + 1) / 2;
}
const char *sos_ui_hold_line(int *opa) { *opa = U.hold_opa; return lv_label_get_text(U.hold); }
