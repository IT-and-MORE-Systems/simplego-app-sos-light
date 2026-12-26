/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The two panels, "Power profile" and "How the signal ends". They slide up
 * out of the Dock's line and down again, the page behind them goes dark in
 * the same time.
 */
#include "sos_ui_priv.h"

#include <stdio.h>
#include <string.h>

#define PANEL_X         SOS_PANEL_X
#define PANEL_W         SOS_PANEL_W
#define PANEL_BOTTOM    SOS_PANEL_END_Y
#define IN_W            (PANEL_W - 2)       /* inside the frame */
#define ROUND           22
#define HEAD_H          58
#define ROW_H1          76
#define ROW_H2          99                  /* the row with a third line */
#define SEG_H           56
#define SEG_BTN_H       48
#define OWN_H           126
#define NUMBER_TOP      7
#define NOTE_W          (IN_W - 48)
#define NOTE_LINE       22
#define CLOSE_AFTER_MS  140                 /* the choice shows, then the panel goes */
#define KNOB_COLOUR_MS  400

static const sos_text_id_t k_name[SOS_PROFILE_COUNT] = {
    SOS_T_PROFILE_NORMAL, SOS_T_PROFILE_SAVER, SOS_T_PROFILE_RESERVE };
static const sos_text_id_t k_line[SOS_PROFILE_COUNT] = {
    SOS_T_PROFILE_NORMAL_LINE, SOS_T_PROFILE_SAVER_LINE, SOS_T_PROFILE_RESERVE_LINE };
static const uint8_t k_lock[5] = { SOS_LOCK_OFF, 1, 5, 15, SOS_LOCK_OWN };

/* a row of choices with a golden knob under the chosen one */
typedef struct {
    lv_obj_t *box, *knob, *hit[5], *lbl[5];
    int n, sel, last;
    int x[5], w[5];
    sos_move_t go;              /* the knob from the last choice to this one, 0..SOS_ONE */
    sos_move_t tint;            /* the colours of the two */
} seg_t;

static struct {
    lv_obj_t *clip;             /* the page's area: nothing shows below the Dock's line */
    lv_obj_t *dim;              /* takes the touches beside the panel */
    lv_obj_t *card, *round[2], *plain;
    lv_obj_t *in;               /* what is on it, inside the frame */
    int which;                  /* the open one; also while it goes */
    bool ready, leaving;
    int h;                      /* the card's height */
    sos_move_t up;              /* 0: below the line, SOS_ONE: in its place */
    sos_move_t dark;
    bool close_due;
    uint32_t close_at;
    /* power profile */
    lv_obj_t *row[SOS_PROFILE_COUNT], *name[SOS_PROFILE_COUNT], *check[SOS_PROFILE_COUNT];
    lv_obj_t *last_round;       /* the last row's lower end, with the card's corners */
    /* how the signal ends */
    seg_t taps, lock;
    lv_obj_t *own, *num, *unit, *note;
    lv_obj_t *own_ruler;
    int own_y;
    sos_move_t open_own;        /* 0..OWN_H */
    bool apart;                 /* it opens or closes: the stage draws the card */
} P;

static int lh(const lv_font_t *f) { return (int)lv_font_get_line_height(f); }

/* a label whose line box of h begins at y (CSS line-height) */
static lv_obj_t *line(lv_obj_t *parent, const lv_font_t *f, uint32_t color, int x, int y, int h, const char *text)
{
    lv_obj_t *l = sos_label(parent, f, color);
    lv_label_set_text(l, text);
    sos_at_left(l, x, y + h / 2);
    return l;
}

/* ---- the card ------------------------------------------------------------- */

static int card_y(void) { return PANEL_BOTTOM - P.h + (P.h + 40) * (SOS_ONE - P.up.now) / SOS_ONE; }

static void place(void)
{
    if (!P.card) return;
    lv_obj_set_pos(P.card, PANEL_X, card_y());
    lv_obj_set_height(P.card, P.h);
    lv_obj_set_y(P.round[1], P.h - 2 * ROUND);
    lv_obj_set_height(P.plain, P.h - 2 * ROUND);
    lv_obj_set_height(P.in, P.h - 2);
}

/* a rounded frame with its ground */
static lv_obj_t *band(int y)
{
    lv_obj_t *b = sos_box(P.card, 0, y, PANEL_W, 2 * ROUND);
    sos_ground(b, SOS_C_PANEL);
    lv_obj_set_style_radius(b, ROUND, 0);
    lv_obj_set_style_border_color(b, SOS_COL(SOS_C_PANEL_EDGE), 0);
    lv_obj_set_style_border_width(b, 1, 0);
    return b;
}

/* The card's ground in three: round above and below, and plain between them.
 * A plain ground is filled by the display's own engine, a large round one by
 * the processor in every frame. */
static void card_make(void)
{
    P.card = sos_box(P.clip, PANEL_X, SOS_AREA_H, PANEL_W, 100);
    lv_obj_set_clickable(P.card, true);
    P.round[0] = band(0);
    P.round[1] = band(0);
    P.plain = sos_box(P.card, 0, ROUND, PANEL_W, 10);
    sos_ground(P.plain, SOS_C_PANEL);
    lv_obj_set_style_border_color(P.plain, SOS_COL(SOS_C_PANEL_EDGE), 0);
    lv_obj_set_style_border_width(P.plain, 1, 0);
    lv_obj_set_style_border_side(P.plain, LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT, 0);
    P.in = sos_box(P.card, 1, 1, IN_W, 10);
}


/* ---- power profile ---------------------------------------------------------- */

static void profile_click(lv_event_t *e)
{
    if (P.leaving) return;
    sos_app_set_profile(sos_ui_app(), (sos_profile_t)(intptr_t)lv_event_get_user_data(e));
    P.close_due = true;
    P.close_at = sos_ui_now() + CLOSE_AFTER_MS;
}

static void power_make(void)
{
    line(P.in, &sos_font_inter_600_20, SOS_C_TEXT, 24, 20, 24, sos_ui_tr(SOS_T_POWER_PROFILE));
    int y = HEAD_H, ys[SOS_PROFILE_COUNT];
    for (int i = 0; i < SOS_PROFILE_COUNT; i++) {
        ys[i] = y;
        y += i == SOS_PROFILE_RESERVE ? ROW_H2 : ROW_H1;
    }
    P.h = y + 2;
    for (int i = 0; i < SOS_PROFILE_COUNT; i++) {
        bool last = i == SOS_PROFILE_COUNT - 1;
        int h = last ? ROW_H2 : ROW_H1;
        if (last) {
            P.last_round = sos_box(P.in, 0, ys[i] + h - 2 * (ROUND - 1), IN_W, 2 * (ROUND - 1));
            lv_obj_set_style_radius(P.last_round, ROUND - 1, 0);
        }
        lv_obj_t *r = P.row[i] = sos_box(P.in, 0, ys[i], IN_W, last ? h - (ROUND - 1) : h);
        lv_obj_set_clickable(r, true);
        lv_obj_add_event_cb(r, profile_click, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        if (last) lv_obj_set_ext_click_area(r, ROUND - 1);
        lv_obj_t *ln = sos_box(r, 0, 0, IN_W, 1);
        sos_ground(ln, SOS_C_LINE);
        lv_obj_set_clickable(ln, false);
        P.name[i] = line(r, &sos_font_inter_600_21, SOS_C_TEXT, 24, 14, 26, sos_ui_tr(k_name[i]));
        line(r, &sos_font_inter_400_17, SOS_C_TEXT_SECOND, 24, 40, 23, sos_ui_tr(k_line[i]));
        if (last)
            line(P.in, &sos_font_inter_400_15, SOS_C_WARN_LINE, 24, ys[i] + 64, 23, sos_ui_tr(SOS_T_RESERVE_OFFLINE_NOTE));
        P.check[i] = sos_icon(r, &sos_img_check, SOS_C_GOLD_TOP, IN_W - 22 - 24, 17);
    }
}

static void power_refresh(void)
{
    for (int i = 0; i < SOS_PROFILE_COUNT; i++) {
        bool on = sos_ui_app()->profile == (sos_profile_t)i;
        lv_obj_set_style_text_color(P.name[i], SOS_COL(on ? SOS_C_GOLD_TOP : SOS_C_TEXT), 0);
        sos_ground(P.row[i], on ? SOS_C_ROW_SELECTED : SOS_C_PANEL);
        if (i == SOS_PROFILE_COUNT - 1) sos_ground(P.last_round, on ? SOS_C_ROW_SELECTED : SOS_C_PANEL);
        sos_show(P.check[i], on);
    }
}

/* ---- choices with a knob ------------------------------------------------------ */

static void seg_draw(seg_t *s)
{
    int a = s->last, b = s->sel, p = s->go.now;
    lv_obj_set_x(s->knob, s->x[a] + (s->x[b] - s->x[a]) * p / SOS_ONE);
    lv_obj_set_width(s->knob, s->w[a] + (s->w[b] - s->w[a]) * p / SOS_ONE);
    for (int i = 0; i < s->n; i++) {
        unsigned t = i == b ? (unsigned)s->tint.now : i == a ? (unsigned)(SOS_ONE - s->tint.now) : 0;
        lv_obj_set_style_text_color(s->lbl[i], SOS_COL(sos_mix(SOS_C_SEGMENT_TEXT, SOS_C_KNOB_TEXT, t)), 0);
    }
}

static void seg_set(seg_t *s, int sel, bool move)
{
    if (s->sel == sel && move) return;
    s->last = move ? s->sel : sel;
    s->sel = sel;
    s->go.now = s->tint.now = move ? 0 : SOS_ONE;
    s->go.on = s->tint.on = false;
    if (move) {
        sos_move_to(&s->go, SOS_ONE, SOS_MOVE_SMALL_MS, sos_ease);
        sos_move_to(&s->tint, SOS_ONE, KNOB_COLOUR_MS, sos_ease);
    }
    seg_draw(s);
}

static bool seg_step(seg_t *s)
{
    bool a = sos_move_step(&s->go), b = sos_move_step(&s->tint);
    if (a || b) seg_draw(s);
    return a || b;
}

/* grow[i]: a choice's share of the width in 1/100 */
static void seg_make(seg_t *s, int y, int n, const char *const *text, const int *grow, lv_event_cb_t cb)
{
    s->n = n;
    s->box = sos_box(P.in, 20, y, IN_W - 40, SEG_H);
    sos_ground(s->box, SOS_C_SEGMENTS);
    lv_obj_set_style_radius(s->box, 26, 0);
    s->knob = sos_box(s->box, 4, 4, 10, SEG_BTN_H);
    sos_ground(s->knob, SOS_C_KNOB_TOP);
    lv_obj_set_style_bg_grad_color(s->knob, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_bg_grad_dir(s->knob, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_radius(s->knob, 24, 0);
    lv_obj_set_clickable(s->knob, false);
    int sum = 0, room = IN_W - 40 - 8 - 4 * (n - 1), before = 0;
    for (int i = 0; i < n; i++) sum += grow[i];
    for (int i = 0; i < n; i++) {
        s->x[i] = 4 + i * 4 + room * before / sum;
        before += grow[i];
        s->w[i] = 4 + i * 4 + room * before / sum - s->x[i];
        s->hit[i] = sos_box(s->box, s->x[i], 0, s->w[i], SEG_H);
        lv_obj_set_clickable(s->hit[i], true);
        lv_obj_add_event_cb(s->hit[i], cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        s->lbl[i] = sos_label(s->hit[i], &sos_font_inter_600_17, SOS_C_SEGMENT_TEXT);
        lv_label_set_text(s->lbl[i], text[i]);
        sos_at_center(s->lbl[i], s->w[i] / 2, SEG_H / 2);
    }
}

/* ---- how the signal ends --------------------------------------------------------- */

static void taps_click(lv_event_t *e)
{
    sos_app_t *a = sos_ui_app();
    if (!P.leaving) sos_app_set_end(a, 2 + (int)(intptr_t)lv_event_get_user_data(e), a->end_lock, a->end_own_min);
}

static void lock_click(lv_event_t *e)
{
    sos_app_t *a = sos_ui_app();
    if (!P.leaving) sos_app_set_end(a, a->end_taps, k_lock[(intptr_t)lv_event_get_user_data(e)], a->end_own_min);
}

static void own_value(void *ctx, int v)
{
    (void)ctx;
    sos_app_t *a = sos_ui_app();
    sos_app_set_end(a, a->end_taps, a->end_lock, v);
}

static int lock_index(void)
{
    for (int i = 0; i < 5; i++)
        if (k_lock[i] == sos_ui_app()->end_lock) return i;
    return 0;
}

/* the page behind: its pictures, darker; without them a dark veil over it */
static void darken(void)
{
    if (sos_stage_taken()) sos_stage_dim(P.dark.now, lv_obj_get_style_y(P.card, 0), P.h);
    lv_obj_set_style_bg_opa(P.dim, sos_stage_taken() ? LV_OPA_TRANSP : (lv_opa_t)(P.dark.now * 178 / SOS_ONE), 0);
}

/* The own time opens and closes: everything on the card moves, but nothing
 * on it changes other than the choice above. So the stage has a picture of
 * the card with the own time open, and shows as much of that as there is
 * room for; of the card itself only the choice is drawn. */
static void apart(bool on)
{
    lv_obj_t *all[] = { P.round[0], P.round[1], P.plain };
    P.apart = on;
    for (int i = 0; i < 3; i++) sos_show(all[i], !on);
    for (uint32_t i = 0; i < lv_obj_get_child_count(P.in); i++) {
        lv_obj_t *o = lv_obj_get_child(P.in, (int32_t)i);
        if (o != P.lock.box && o != P.own) sos_show(o, !on);
    }
    if (!on) (void)sos_stage_card(NULL, 0);
}

static void end_layout(void)
{
    int y = P.own_y + P.open_own.now;
    lv_obj_set_height(P.own, P.open_own.now);
    sos_show(P.own, P.open_own.now > 0 && !P.apart);
    lv_obj_update_layout(P.note);
    int lines = (lv_obj_get_height(P.note) + NOTE_LINE - lh(&sos_font_inter_400_16)) / NOTE_LINE;
    lv_obj_set_pos(P.note, 24, sos_line_top(&sos_font_inter_400_16, y + 2 + NOTE_LINE / 2));
    P.h = y + LV_MAX(44, 2 + lines * NOTE_LINE + 20) + 2;
    place();
}

static void end_refresh(bool move)
{
    sos_app_t *a = sos_ui_app();
    static const sos_text_id_t k_free[2] = { SOS_T_END_NOTE_DOUBLE, SOS_T_END_NOTE_TRIPLE };
    static const sos_text_id_t k_one[2] = { SOS_T_END_NOTE_DOUBLE_1, SOS_T_END_NOTE_TRIPLE_1 };
    static const sos_text_id_t k_n[2] = { SOS_T_END_NOTE_DOUBLE_N, SOS_T_END_NOTE_TRIPLE_N };
    unsigned min = sos_app_lock_minutes(a);
    int t = a->end_taps == 3;
    char buf[200], n[8];
    snprintf(n, sizeof n, "%u", min);
    sos_fmt(buf, sizeof buf, sos_ui_tr(min == 0 ? k_free[t] : min == 1 ? k_one[t] : k_n[t]), n, NULL);
    sos_text_set(P.note, buf);
    snprintf(n, sizeof n, "%u", (unsigned)a->end_own_min);
    if (sos_text_set(P.num, n) || !move) {
        /* the number and its unit together in the middle */
        int w = sos_text_w(P.num), u = sos_text_w(P.unit);
        int x = (IN_W - w - 8 - u) / 2;
        const lv_font_t *f = &sos_font_number_64, *g = &sos_font_number_24;
        lv_obj_set_pos(P.num, x, NUMBER_TOP);
        lv_obj_set_pos(P.unit, x + w + 8, NUMBER_TOP + (lh(f) - f->base_line) - (lh(g) - g->base_line));
    }
    seg_set(&P.taps, t, move);
    seg_set(&P.lock, lock_index(), move);
    int own = a->end_lock == SOS_LOCK_OWN ? OWN_H : 0;
    if (!move) {
        P.open_own = (sos_move_t){ .now = own, .to = own };
    } else if (P.open_own.to != own || P.apart) {
        const int now = P.open_own.now;
        if (P.apart) apart(false);
        P.open_own.now = OWN_H;
        end_layout();
        if (sos_stage_card(P.card, 1 + P.own_y + OWN_H)) apart(true);
        P.open_own.now = now;
        if (P.open_own.to != own) sos_move_to(&P.open_own, own, SOS_MOVE_SMALL_MS, sos_ease);
    }
    end_layout();
    if (P.apart) darken();          /* a frame may come before the next step: with its picture in it */
}

static void end_make(void)
{
    static const int even[2] = { 100, 100 }, five[5] = { 100, 100, 100, 145, 145 };
    const char *two[2] = { sos_ui_tr(SOS_T_END_DOUBLE), sos_ui_tr(SOS_T_END_TRIPLE) };
    const char *times[5] = { sos_ui_tr(SOS_T_END_OFF), "1", "5", sos_ui_tr(SOS_T_END_15), sos_ui_tr(SOS_T_END_OWN) };
    line(P.in, &sos_font_inter_600_20, SOS_C_TEXT, 24, 20, 24, sos_ui_tr(SOS_T_END_TITLE));
    int y = HEAD_H;
    line(P.in, &sos_font_inter_500_15, SOS_C_TEXT_SECOND, 24, y, 20, sos_ui_tr(SOS_T_END_WITH));
    seg_make(&P.taps, y + 28, 2, two, even, taps_click);
    y += 28 + SEG_H + 18;
    line(P.in, &sos_font_inter_500_15, SOS_C_TEXT_SECOND, 24, y, 20, sos_ui_tr(SOS_T_END_LOCK));
    seg_make(&P.lock, y + 28, 5, times, five, lock_click);
    P.own_y = y + 28 + SEG_H + 18;

    P.own = sos_box(P.in, 0, P.own_y, IN_W, 0);
    P.num = sos_label(P.own, &sos_font_number_64, SOS_C_NUMBER);
    P.unit = sos_label(P.own, &sos_font_number_24, SOS_C_SEGMENT_TEXT);
    lv_label_set_text(P.num, "");
    lv_label_set_text(P.unit, sos_ui_tr(SOS_T_END_MIN));
    sos_ruler_cfg_t rc = { .min = SOS_OWN_MIN, .max = SOS_OWN_MAX, .steps = 60, .value = own_value };
    P.own_ruler = sos_ruler_create(P.own, &rc, sos_ui_app()->end_own_min);
    lv_obj_set_pos(P.own_ruler, 33, 76);

    P.note = sos_label(P.in, &sos_font_inter_400_16, SOS_C_SEGMENT_TEXT);
    lv_label_set_long_mode(P.note, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(P.note, NOTE_W);
    lv_obj_set_style_text_align(P.note, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_line_space(P.note, NOTE_LINE - lh(&sos_font_inter_400_16), 0);
    end_refresh(false);
}

/* ---- both ---------------------------------------------------------------------------- */

static void dim_click(lv_event_t *e)
{
    (void)e;
    sos_panel_close();
}

/* While the card moves the stage draws a picture of it; without one it moves
 * itself. */
static void as_picture(bool on)
{
    if (P.apart) apart(false);
    sos_show(P.card, true);
    if (sos_stage_card(on ? P.card : NULL, 0)) sos_show(P.card, false);
}

void sos_panel_create(lv_obj_t *parent)
{
    memset(&P, 0, sizeof(P));
    P.clip = sos_box(parent, 0, 0, SOS_SCREEN_W, SOS_AREA_H);
    lv_obj_set_hidden(P.clip, true);
    P.dim = sos_box(P.clip, 0, 0, SOS_SCREEN_W, SOS_AREA_H);
    lv_obj_set_style_bg_color(P.dim, lv_color_black(), 0);
    lv_obj_set_clickable(P.dim, true);
    lv_obj_add_event_cb(P.dim, dim_click, LV_EVENT_CLICKED, NULL);
}

void sos_panel_destroy(void) { memset(&P, 0, sizeof(P)); }

static void gone(void)
{
    sos_show(P.clip, false);
    if (P.card) lv_obj_delete(P.card);      /* from the step, never inside an event of it */
    P.card = NULL;
    P.which = SOS_PANEL_NONE;
    P.ready = P.leaving = P.close_due = P.apart = false;
    sos_stage_hide();
}

void sos_panel_open(int which)
{
    if (P.which) return;
    sos_stage_take(sos_ui_app()->tab == SOS_TAB_CUSTOM);
    memset(&P.taps, 0, sizeof(P.taps));
    memset(&P.lock, 0, sizeof(P.lock));
    P.which = which;
    P.leaving = P.close_due = false;
    P.up = P.dark = (sos_move_t){ 0 };
    card_make();
    if (which == SOS_PANEL_POWER) power_make();
    else end_make();
    P.ready = true;
    sos_panel_refresh();
    place();
    as_picture(true);
    sos_show(P.clip, true);
    sos_move_to(&P.up, SOS_ONE, SOS_MOVE_IN_MS, sos_ease);
    sos_move_to(&P.dark, SOS_ONE, SOS_MOVE_IN_MS, NULL);
    darken();
}

bool sos_panel_close(void)
{
    if (!P.which || P.leaving) return false;
    P.leaving = true;
    P.close_due = P.open_own.on = false;
    as_picture(true);
    sos_move_to(&P.up, 0, SOS_MOVE_BACK_MS, sos_ease);
    sos_move_to(&P.dark, 0, SOS_MOVE_BACK_MS, NULL);
    darken();                       /* a frame may come before the next step: with its picture in it */
    return true;
}

int sos_panel_which(void) { return P.leaving ? SOS_PANEL_NONE : P.which; }
bool sos_panel_shown(void) { return P.which != SOS_PANEL_NONE; }

void sos_panel_refresh(void)
{
    if (!P.ready) return;
    if (P.which == SOS_PANEL_POWER) power_refresh();
    else end_refresh(true);
}

bool sos_panel_step(void)
{
    if (!P.which) return false;
    if (P.close_due && (int32_t)(sos_ui_now() - P.close_at) >= 0) sos_panel_close();
    bool up = sos_move_step(&P.up), dark = sos_move_step(&P.dark), in = false;
    if (P.which == SOS_PANEL_END) {
        in = seg_step(&P.taps);
        in = seg_step(&P.lock) || in;
        if (sos_move_step(&P.open_own)) {
            if (P.apart && !P.open_own.on) apart(false);
            end_layout();
            darken();
            in = true;
        }
    }
    if (up) place();
    if (up && !P.up.on && !P.leaving) as_picture(false);        /* it stands */
    if (up || dark) darken();
    if (P.leaving && !P.up.on && !P.dark.on) {
        gone();
        return true;
    }
    return up || dark || in;
}
