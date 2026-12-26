/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The page: head, the two sections side by side on one strip, brightness and
 * what is below it; and the step that moves everything.
 */
#include "sos_ui_priv.h"

#include <stdio.h>
#include <string.h>

#include "sos_dock_mock.h"

#define CONTENT_W       (SOS_SCREEN_W - 2 * SOS_MARGIN)
#define TICK_MS         10      /* the page's step while nothing moves */
#define LOAD_AFTER_MS   900     /* the pictures of the light come after the page has slid in */
#define TAKE_AT_MS      200     /* GO is held: the page's pictures are taken for the way */
#define DRAG_MIN        8
#define FIELD_Y         132
#define FIELD_H         104
#define HINT_CY         254

/* the sections' names */
static const int k_tab_cx[2] = { 253, 664 };            /* the middle, in half pixels */
static const sos_text_id_t k_tab_text[2] = { SOS_T_TAB_SOS, SOS_T_TAB_CUSTOM };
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
    lv_obj_t *tab[2][2];                /* the name at rest, and chosen */
    lv_obj_t *tab_ul;
    int tab_w[2];                       /* the line under a name */
    /* the strip with the two sections */
    lv_obj_t *strip, *pane[2];
    lv_obj_t *lens, *row_sos, *row_text;
    lv_obj_t *card, *ta, *counter, *hint, *note;
    sos_move_t pos;                     /* 0: SOS, SOS_ONE: Custom Morse */
    bool press, drag;
    int press_x, press_pos;
    uint32_t press_t;
    /* brightness and below */
    lv_obj_t *low, *br_lbl, *br_val, *ruler;
    lv_obj_t *pw_title, *pw_line, *pw_val;
    lv_obj_t *hold, *hold_clip, *hold_fill, *end_lbl, *end_chev, *light;
    int hold_tw;                        /* width of the hold line's text */
    sos_move_t fill;                    /* its gold, 0..SOS_HOLD_MS */
    /* the lamp */
    sos_marks_t marks[2];
    sos_lamp_t lamp[2];
    sos_lamp_view_t view[2];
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
    const char *text = sos_ui_tr(SOS_T_HOLD_GO), *go = strstr(text, "GO");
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
static void lamp_paint(int section)
{
    if (lv_obj_is_hidden(U.pane[section])) return;
    if (section) {
        sos_row_set(U.row_text, &U.view[1]);
    } else {
        sos_lens_set(U.lens, &U.view[0].glass);
        sos_row_set(U.row_sos, &U.view[0]);
    }
}

/* v: 0 SOS, SOS_ONE Custom Morse; a little beyond at the ends */
static void strip_put(int v)
{
    U.pos.now = v;
    int x = -SOS_SCREEN_W * v / SOS_ONE;
    lv_obj_set_x(U.pane[0], x);
    lv_obj_set_x(U.pane[1], x + SOS_SCREEN_W);
    /* what cannot be seen is not drawn */
    bool in[2] = { x > -SOS_SCREEN_W, x < 0 };
    for (int i = 0; i < 2; i++) {
        if (in[i] != lv_obj_is_hidden(U.pane[i])) continue;
        sos_show(U.pane[i], in[i]);
        lamp_paint(i);
    }

    /* its front edge runs ahead, its back edge follows */
    int lead = LV_MIN(SOS_ONE, v * 135 / 100), lag = LV_MAX(0, (v - 266) * 100 / 74);
    int l0 = k_tab_cx[0] - U.tab_w[0], l1 = k_tab_cx[1] - U.tab_w[1];           /* half pixels */
    int r0 = k_tab_cx[0] + U.tab_w[0], r1 = k_tab_cx[1] + U.tab_w[1];
    int l = l0 + (l1 - l0) * lag / SOS_ONE, r = r0 + (r1 - r0) * lead / SOS_ONE;
    lv_obj_set_pos(U.tab_ul, (l + 1) / 2, 121);
    lv_obj_set_width(U.tab_ul, LV_MAX((r + 1) / 2 - (l + 1) / 2, 2));

    int on = LV_CLAMP(0, v, SOS_ONE) * 255 / SOS_ONE;
    for (int i = 0; i < 2; i++) {
        int o = i ? on : 255 - on;
        lv_obj_set_style_text_opa(U.tab[i][1], (lv_opa_t)o, 0);
        lv_obj_set_style_text_opa(U.tab[i][0], (lv_opa_t)(255 - o), 0);
    }
}

static void strip_go(int section, uint32_t ms)
{
    if (!section) field_leave();
    sos_app_set_tab(U.app, section ? SOS_TAB_CUSTOM : SOS_TAB_SOS);
    int to = section ? SOS_ONE : 0;
    if (U.pos.now != to) sos_move_to(&U.pos, to, ms, sos_ease_slide);
}

static void tab_click(lv_event_t *e)
{
    if (!idle() || sos_panel_shown()) return;
    strip_go((int)(intptr_t)lv_event_get_user_data(e), SOS_MOVE_IN_MS);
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
        U.press_pos = U.pos.now;
        U.press_t = sos_ui_now();
        U.pos.on = false;               /* the finger holds it */
        return;
    }
    if (!U.press) return;
    int dx = p.x - U.press_x;
    if (code == LV_EVENT_PRESSING) {
        if (LV_ABS(dx) > DRAG_MIN) U.drag = true;
        if (!U.drag) return;
        int v = U.press_pos - dx * SOS_ONE / SOS_SCREEN_W;
        if (v < 0) v = v * 3 / 10;                          /* at the ends it gives way like rubber */
        if (v > SOS_ONE) v = SOS_ONE + (v - SOS_ONE) * 3 / 10;
        if (v != U.pos.now) strip_put(v);
        return;
    }
    /* let go: to the nearer side, or where a quick move goes */
    U.press = false;
    int to = U.pos.now > SOS_ONE / 2;
    if (!U.drag) to = U.app->tab == SOS_TAB_CUSTOM;
    else if ((uint32_t)LV_ABS(dx) * 10 > (sos_ui_now() - U.press_t) * 4) to = dx < 0;
    U.drag = false;
    strip_go(to, SOS_MOVE_FINGER_MS);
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
    for (int i = 0; i < 2; i++) sos_lamp_ruler(&U.lamp[i], sos_ui_now(), down && idle());
}

static void panel_click(lv_event_t *e)
{
    if (!idle() || sos_panel_shown()) return;
    field_leave();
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
    sos_marks_of(&U.marks[1], U.app->custom_valid ? &U.app->seq_custom : NULL);
    sos_row_set_text(U.row_text, U.app->custom_valid ? &U.app->seq_custom : NULL);
    lamp_paint(1);
    sos_lamp_restart(&U.lamp[1]);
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

/* the gold of the hold line: with the hold, back to nothing after it */
static void fill_put(int held)
{
    U.fill.now = held;
    lv_obj_set_width(U.hold_clip, U.hold_tw * held / (int)SOS_HOLD_MS);
}

/* The page's pictures for the way to the signal: with the line full of gold,
 * as it is when they are needed. One in each step while GO is held, or all. */
static void take_for_the_way(bool all)
{
    int held = U.fill.now;
    fill_put(SOS_HOLD_MS);
    while (sos_stage_next(U.app->tab == SOS_TAB_CUSTOM) && all) {
    }
    fill_put(held);
}

static void on_phase(void *ctx, sos_phase_t ph)
{
    (void)ctx;
    switch (ph) {
    case SOS_PH_PARTING:
        field_leave();
        take_for_the_way(true);
        U.press = U.drag = false;
        break;
    case SOS_PH_SIGNAL:                 /* the lamp is dark and covers everything */
        if (!U.cfg.light) {
            U.flash_white = false;
            lv_obj_set_style_bg_color(U.flash, lv_color_black(), 0);
            sos_show(U.flash, true);
        }
        sos_stage_hide();
        if (U.cfg.armed) U.cfg.armed(U.cfg.ctx);
        break;
    case SOS_PH_RETURN:
        if (!sos_stage_taken()) sos_ui_signal_over();   /* the start was refused */
        break;
    case SOS_PH_PAGE:
        sos_stage_hide();
        sos_show(U.flash, false);
        dock_to(0);
        break;
    }
}

void sos_ui_signal_over(void)
{
    if (!U.app) return;
    fill_put(0);
    for (int i = 0; i < 2; i++) sos_lamp_restart(&U.lamp[i]);
    int i = U.app->tab == SOS_TAB_CUSTOM;
    sos_lamp_step(&U.lamp[i], sos_ui_now(), &U.marks[i], false, 0, U.app->brightness, &U.view[i]);
    lamp_paint(i);
    if (sos_stage_take(i)) {
        dock_to(SOS_DOCK_AWAY);
        sos_stage_return(0);
    } else {
        dock_to(0);
    }
    sos_show(U.flash, false);
}

/* ---- the step --------------------------------------------------------------------- */

/* the film plays on the page as it stands: power profile Normal, nothing
 * open over it, no finger moving it */
static bool may_play(int section)
{
    return U.app->phase == SOS_PH_PAGE && U.app->profile == SOS_PROFILE_NORMAL && sos_lens_ready(U.lens) &&
           (int)(U.app->tab == SOS_TAB_CUSTOM) == section && !U.drag && !sos_panel_shown() &&
           !lv_obj_has_state(U.ta, LV_STATE_FOCUSED) && lv_obj_is_visible(U.low);
}

static bool lamp_step(uint32_t now)
{
    bool changed = false;
    unsigned go = U.app->phase == SOS_PH_PARTING ? SOS_HOLD_MS : sos_app_go_progress(U.app);
    int tab = U.app->tab == SOS_TAB_CUSTOM;
    for (int i = 0; i < 2; i++) {
        sos_lamp_view_t v;
        sos_lamp_step(&U.lamp[i], now, &U.marks[i], may_play(i), i == tab ? go : 0, U.app->brightness, &v);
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
    uint32_t now = sos_ui_now();
    bool moving = false;

    if (sos_move_step(&U.pos)) {
        strip_put(U.pos.now);
        moving = true;
    }
    moving = sos_panel_step() || moving || U.drag;

    /* GO */
    unsigned held = sos_app_go_progress(U.app);
    if (U.app->phase == SOS_PH_PARTING) held = SOS_HOLD_MS;
    if (held) {
        U.fill.on = false;
        if ((int)held != U.fill.now) fill_put((int)held);
        moving = true;
        if (held >= TAKE_AT_MS && !sos_stage_taken() && !sos_panel_shown() && sos_app_current_seq(U.app))
            take_for_the_way(false);
    } else if (U.app->phase == SOS_PH_PAGE) {
        if (U.fill.now && !U.fill.on) sos_move_to(&U.fill, 0, SOS_CHARGE_BACK_MS, NULL);
        if (sos_move_step(&U.fill)) {
            fill_put(U.fill.now);
            moving = true;
        }
        if (!sos_stage_shown()) sos_stage_drop();       /* let go early */
    }

    moving = lamp_step(now) || moving || U.lamp[0].touched;

    /* the way to the signal and back */
    if (U.app->phase == SOS_PH_PARTING || U.app->phase == SOS_PH_RETURN) {
        bool back = U.app->phase == SOS_PH_RETURN;
        unsigned ms = back ? SOS_RETURN_MS : SOS_PART_MS, at = LV_MIN(sos_app_phase_ms(U.app), ms);
        int p = (int)(at * SOS_ONE / ms);
        if (sos_stage_taken()) {
            if (back) sos_stage_return(p);
            else sos_stage_part(p);
            dock_to(sos_stage_dock(p, back));
        }
        moving = true;
    }

    /* the pictures of the light, one at a time while the page stands */
    if (!sos_lens_ready(U.lens) && !moving && !U.press && now - U.opened >= LOAD_AFTER_MS) {
        (void)sos_lens_load(U.lens);
        lamp_paint(0);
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
    for (int i = 0; i < 2; i++) {
        U.tab[i][0] = sos_label(h, &sos_font_inter_500_20, SOS_C_TEXT_SECOND);
        U.tab[i][1] = sos_label(h, &sos_font_inter_600_20, SOS_C_TEXT);
        button(h, i ? 229 : 0, 74, i ? 251 : 229, 50, tab_click, i);
    }
    U.tab_ul = sos_box(h, 0, 121, 10, 2);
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
    for (int i = 0; i < 2; i++) {
        U.pane[i] = sos_box(U.strip, i * SOS_SCREEN_W, 0, SOS_SCREEN_W, MID_H);
        sos_ground(U.pane[i], SOS_C_BACKGROUND);
    }

    U.lens = sos_lens_create(U.pane[0], U.cfg.decode, U.cfg.ctx);
    lv_obj_set_pos(U.lens, 0, Y_LENS - Y_HEAD_H);
    U.row_sos = sos_row_create(U.pane[0], 276 + 2 * SOS_ROW_GLOW, ROW_H);
    lv_obj_set_pos(U.row_sos, (SOS_SCREEN_W - 276) / 2 - SOS_ROW_GLOW, ROW_Y - Y_HEAD_H);
    sos_row_set_sos(U.row_sos);

    lv_obj_t *p = U.pane[1];
    U.row_text = sos_row_create(p, SOS_SCREEN_W, TEXT_ROW_H);
    lv_obj_set_pos(U.row_text, 0, TEXT_ROW_Y - Y_HEAD_H);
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
    for (int i = 0; i < 2; i++) sos_lamp_init(&U.lamp[i]);
    sos_marks_of(&U.marks[0], &app->seq_sos);

    sos_tools_set(cfg->tools);

    lv_obj_remove_style_all(screen);
    sos_ground(screen, SOS_C_BACKGROUND);
    lv_obj_set_scrollable(screen, false);

    U.area = sos_box(screen, 0, 0, SOS_SCREEN_W, SOS_AREA_H);
    build_sections();
    build_head();
    build_low();
    sos_stage_src_t src = { .head = U.head, .low = U.low, .lens = U.lens, .row = U.row_sos,
                            .mid = U.pane[1], .text_row = U.row_text };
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
    /* the state of rest is there from the first frame on */
    (void)sos_lens_load(U.lens);
    if (sos_strength_low(app->brightness) < SOS_ONE) (void)sos_lens_load(U.lens);
    sos_ui_refresh();
    (void)lamp_step(U.opened);
    strip_put(app->tab == SOS_TAB_CUSTOM ? SOS_ONE : 0);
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
    for (int i = 0; i < 2; i++) {
        for (int k = 0; k < 2; k++) {
            sos_text_set(U.tab[i][k], sos_ui_tr(k_tab_text[i]));
            lv_obj_set_pos(U.tab[i][k], (k_tab_cx[i] - sos_text_w(U.tab[i][k]) + 1) / 2,
                           sos_line_top(&sos_font_inter_600_20, 99));
        }
        U.tab_w[i] = sos_text_w(U.tab[i][1]) + 28;
    }
    strip_put(U.pos.now);

    lv_textarea_set_placeholder_text(U.ta, sos_ui_tr(SOS_T_CUSTOM_PLACEHOLDER));
    sos_text_set(U.br_lbl, sos_ui_tr(SOS_T_BRIGHTNESS));
    sos_at_left(U.br_lbl, SOS_MARGIN, 22);
    sos_text_set(U.pw_title, sos_ui_tr(SOS_T_POWER_PROFILE));
    sos_at_left(U.pw_title, 68, 108);

    char buf[128];
    hold_text(buf, sizeof buf);
    sos_text_set(U.hold, buf);
    sos_text_set(U.hold_fill, buf);
    U.hold_tw = sos_text_w(U.hold);
    int h = (int)lv_font_get_line_height(&sos_font_inter_500_28);
    sos_at_center(U.hold, SOS_SCREEN_W / 2, 178);
    lv_obj_set_pos(U.hold_clip, lv_obj_get_style_x(U.hold, 0), sos_line_top(&sos_font_inter_500_28, 178));
    lv_obj_set_height(U.hold_clip, h);
    fill_put(U.fill.now);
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
lv_obj_t *sos_ui_text_row(void) { return U.row_text; }
const sos_lamp_view_t *sos_ui_lamp(int section) { return &U.view[section != 0]; }
