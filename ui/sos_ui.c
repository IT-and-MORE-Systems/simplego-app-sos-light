/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_ui.h"

#include <stdio.h>
#include <string.h>

#include "sos_dock_mock.h"
#include "sos_fonts.h"
#include "sos_images.h"
#include "sos_pattern.h"
#include "sos_ruler.h"
#include "sos_theme.h"

/* vertical layout of the App area (480 x 708), pixels from its top */
#define Y_HDR_CY        38
#define Y_DIV1          72
#define Y_TAB_CY        98
#define Y_TAB_UL        121
#define Y_LENS          124      /* image 440 x 280, the glass is centred in it */
#define Y_DOTS_CY       414
#define Y_BR_CY         452
#define Y_RULER_CY      486
#define Y_DIV2          518
#define Y_PW_TITLE_CY   548
#define Y_PW_LINE_CY    574
#define Y_HOLD_CY       628
#define Y_LIGHT_CY      660
#define CUSTOM_CARD_Y   124
#define CUSTOM_CARD_H   112
#define CUSTOM_HINT_CY  254
#define CUSTOM_PAT_Y    272
#define CUSTOM_PAT_H    134

#define CONTENT_W       (SOS_SCREEN_W - 2 * SOS_MARGIN)

typedef struct {
    sos_app_t *app;
    sos_ui_cfg_t cfg;
    lv_obj_t *area, *flash, *pill, *pill_lbl;
    lv_obj_t *chev, *title, *dot, *st1, *st2, *div1;
    lv_obj_t *tab[2], *tab_ul;
    lv_obj_t *lens, *pat_sos;
    lv_obj_t *card, *ta, *counter, *hint, *note, *pat_custom;
    lv_obj_t *br_lbl, *br_val, *ruler, *sun, *div2;
    lv_obj_t *pw_row, *pw_icon, *pw_title, *pw_line, *pw_val, *pw_chev;
    lv_obj_t *hold, *hold_clip, *hold_fill, *light;
    int hold_tw;                     /* width of the hold line's text, px */
    /* profile choice */
    lv_obj_t *menu_dim, *menu_card, *menu_title;
    lv_obj_t *menu_row[SOS_PROFILE_COUNT], *menu_name[SOS_PROFILE_COUNT];
    lv_obj_t *menu_line[SOS_PROFILE_COUNT], *menu_check[SOS_PROFILE_COUNT];
    lv_obj_t *menu_note;
    bool menu_is_open;
    bool flash_white;
} ui_t;

static ui_t U;

static const sos_text_id_t k_profile_name[SOS_PROFILE_COUNT] = {
    SOS_T_PROFILE_NORMAL, SOS_T_PROFILE_SAVER, SOS_T_PROFILE_RESERVE };
static const sos_text_id_t k_profile_line[SOS_PROFILE_COUNT] = {
    SOS_T_PROFILE_NORMAL_LINE, SOS_T_PROFILE_SAVER_LINE, SOS_T_PROFILE_RESERVE_LINE };

/* ---- small helpers ------------------------------------------------------ */

static const char *tr(sos_text_id_t id) { return sos_tr(U.app->lang, id); }

static lv_obj_t *mk_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, SOS_COL(color), 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE);
    return l;
}

static int lh(const lv_font_t *f) { return (int)lv_font_get_line_height(f); }

/* centre a label's line on y and put its left edge at x */
static void at_left(lv_obj_t *l, int x, int cy)
{
    const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
    lv_obj_set_pos(l, x, cy - lh(f) / 2);
}

static void at_right(lv_obj_t *l, int right_x, int cy)
{
    const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
    lv_label_set_long_mode(l, LV_LABEL_LONG_CLIP);
    lv_obj_update_layout(l);
    lv_obj_set_pos(l, right_x - lv_obj_get_width(l), cy - lh(f) / 2);
}

static void at_center(lv_obj_t *l, int cx, int cy)
{
    const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
    lv_obj_update_layout(l);
    lv_obj_set_pos(l, cx - lv_obj_get_width(l) / 2, cy - lh(f) / 2);
}

static lv_obj_t *mk_icon(lv_obj_t *parent, const lv_image_dsc_t *src, uint32_t color)
{
    lv_obj_t *im = lv_image_create(parent);
    lv_image_set_src(im, src);
    lv_obj_set_style_image_recolor(im, SOS_COL(color), 0);
    lv_obj_set_style_image_recolor_opa(im, LV_OPA_COVER, 0);
    lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
    return im;
}

static lv_obj_t *mk_line(lv_obj_t *parent, int y)
{
    lv_obj_t *l = lv_obj_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_size(l, CONTENT_W, 1);
    lv_obj_set_pos(l, SOS_MARGIN, y);
    lv_obj_set_style_bg_color(l, SOS_COL(SOS_C_LINE), 0);
    lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
    lv_obj_remove_flag(l, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE);
    return l;
}

static lv_obj_t *mk_box(lv_obj_t *parent, int x, int y, int w, int h)
{
    lv_obj_t *b = lv_obj_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, x, y);
    lv_obj_set_size(b, w, h);
    lv_obj_remove_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    return b;
}

/* "Hold GO to signal" with GO in gold: the GO of the translation is found
 * in the text, so it works in every language */
static void set_hold_text(lv_obj_t *l, const char *text)
{
    char buf[128];
    const char *go = strstr(text, "GO");
    if (!go) { lv_label_set_text(l, text); return; }
    snprintf(buf, sizeof buf, "%.*s#EACB6B GO#%s", (int)(go - text), text, go + 2);
    lv_label_set_text(l, buf);
}

/* ---- events ------------------------------------------------------------- */

static void tab_click(lv_event_t *e)
{
    int which = (int)(intptr_t)lv_event_get_user_data(e);
    sos_app_set_tab(U.app, which ? SOS_TAB_CUSTOM : SOS_TAB_SOS);
}

static void close_click(lv_event_t *e)
{
    (void)e;
    sos_app_on_close(U.app);
    if (U.cfg.on_close) U.cfg.on_close(U.cfg.ctx);
}

static void ruler_cb(void *ctx, int percent)
{
    (void)ctx;
    sos_app_set_brightness(U.app, percent);
}

static void menu_show(bool on)
{
    U.menu_is_open = on;
    if (on) lv_obj_remove_flag(U.menu_dim, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(U.menu_dim, LV_OBJ_FLAG_HIDDEN);
    sos_ui_refresh();
}

static void power_click(lv_event_t *e) { (void)e; menu_show(true); }
static void menu_dim_click(lv_event_t *e) { (void)e; menu_show(false); }

static void menu_row_click(lv_event_t *e)
{
    int p = (int)(intptr_t)lv_event_get_user_data(e);
    sos_app_set_profile(U.app, (sos_profile_t)p);
    menu_show(false);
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
}

static void ta_focus(lv_event_t *e)
{
    bool f = lv_event_get_code(e) == LV_EVENT_FOCUSED;
    lv_obj_set_style_border_color(U.card, SOS_COL(f ? SOS_C_GOLD : SOS_C_TILE_BORDER), 0);
}

#ifndef SOS_NO_DOCK_MOCK
static void go_down(void *ctx) { (void)ctx; sos_app_go_down(U.app); }
static void go_up(void *ctx) { (void)ctx; sos_app_go_up(U.app); }
#endif

static void on_light(void *ctx, bool on, uint32_t t)
{
    (void)ctx;
    U.flash_white = on;
    if (U.cfg.light) {
        U.cfg.light(U.cfg.ctx, on, t);      /* the overlay stays white */
        return;
    }
    lv_obj_set_style_bg_color(U.flash, on ? lv_color_white() : lv_color_black(), 0);
}

static void on_change(void *ctx)
{
    (void)ctx;
    sos_ui_refresh();
}

/* "Hold GO to signal" fills with gold from left to right while GO is held
 * (0 to SOS_HOLD_MS), and is empty again the moment GO is let go early */
static void hold_fill_update(void)
{
    unsigned held = sos_app_go_progress(U.app);
    int w = U.hold_tw * (int)held / (int)SOS_HOLD_MS;
    if (w > U.hold_tw) w = U.hold_tw;
    if (lv_obj_get_width(U.hold_clip) != w) lv_obj_set_width(U.hold_clip, w);
}

static void timer_cb(lv_timer_t *t)
{
    (void)t;
    sos_app_poll(U.app);
    hold_fill_update();
}

/* ---- construction ------------------------------------------------------- */

static void build_header(void)
{
    lv_obj_t *a = U.area;
    U.chev = mk_icon(a, &sos_img_chevron_down, SOS_C_GOLD);
    lv_obj_set_pos(U.chev, SOS_MARGIN - 2, Y_HDR_CY - 12);
    /* the chevron's touch area is larger than the icon */
    lv_obj_t *hit = mk_box(a, 0, 0, 120, Y_DIV1);
    lv_obj_add_flag(hit, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(hit, close_click, LV_EVENT_CLICKED, NULL);

    U.title = mk_label(a, &sos_font_inter_600_28, SOS_C_TEXT);
    U.dot = mk_box(a, 0, 0, 7, 7);
    lv_obj_set_style_radius(U.dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(U.dot, SOS_COL(SOS_C_STATUS_DOT), 0);
    lv_obj_set_style_bg_opa(U.dot, LV_OPA_COVER, 0);
    U.st1 = mk_label(a, &sos_font_inter_600_14, SOS_C_TEXT);
    U.st2 = mk_label(a, &sos_font_inter_400_13, SOS_C_STATUS_DOT);
    U.div1 = mk_line(a, Y_DIV1);
}

static void build_tabs(void)
{
    lv_obj_t *a = U.area;
    for (int i = 0; i < 2; i++) {
        U.tab[i] = mk_label(a, &sos_font_inter_600_20, SOS_C_TEXT);
        lv_obj_add_flag(U.tab[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(U.tab[i], tab_click, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        lv_obj_set_ext_click_area(U.tab[i], 30);
    }
    U.tab_ul = mk_box(a, 0, Y_TAB_UL, 10, 2);
    lv_obj_set_style_bg_color(U.tab_ul, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_bg_opa(U.tab_ul, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(U.tab_ul, 1, 0);
}

static void build_sos_tab(void)
{
    lv_obj_t *a = U.area;
    U.lens = lv_image_create(a);
    lv_image_set_src(U.lens, &sos_img_lens);
    lv_obj_set_pos(U.lens, (SOS_SCREEN_W - 440) / 2, Y_LENS);
    lv_obj_remove_flag(U.lens, LV_OBJ_FLAG_CLICKABLE);
    U.pat_sos = sos_pattern_create(a, CONTENT_W, 24);
    lv_obj_set_pos(U.pat_sos, SOS_MARGIN, Y_DOTS_CY - 12);
}

static void build_custom_tab(void)
{
    lv_obj_t *a = U.area;
    U.card = mk_box(a, SOS_MARGIN, CUSTOM_CARD_Y, CONTENT_W, CUSTOM_CARD_H);
    lv_obj_set_style_radius(U.card, 18, 0);
    lv_obj_set_style_bg_color(U.card, SOS_COL(SOS_C_SURFACE), 0);
    lv_obj_set_style_bg_opa(U.card, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(U.card, 1, 0);
    lv_obj_set_style_border_color(U.card, SOS_COL(SOS_C_TILE_BORDER), 0);

    U.ta = lv_textarea_create(U.card);
    lv_obj_remove_style_all(U.ta);
    lv_obj_set_pos(U.ta, 20, 14);
    lv_obj_set_size(U.ta, CONTENT_W - 40, 62);
    lv_textarea_set_max_length(U.ta, SOS_TEXT_MAX_CHARS);
    lv_textarea_set_one_line(U.ta, false);
    lv_obj_set_style_text_font(U.ta, &sos_font_inter_400_20, 0);
    lv_obj_set_style_text_color(U.ta, SOS_COL(SOS_C_TEXT), 0);
    lv_obj_set_style_text_line_space(U.ta, 4, 0);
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

    U.counter = mk_label(U.card, &sos_font_inter_500_14, SOS_C_TEXT_DISABLED);

    U.hint = mk_label(a, &sos_font_inter_500_15, SOS_C_WARNING);
    U.note = mk_label(a, &sos_font_inter_500_15, SOS_C_TEXT_SECOND);
    U.pat_custom = sos_pattern_create(a, CONTENT_W, CUSTOM_PAT_H);
    lv_obj_set_pos(U.pat_custom, SOS_MARGIN, CUSTOM_PAT_Y);
}

static void build_settings(void)
{
    lv_obj_t *a = U.area;
    U.br_lbl = mk_label(a, &sos_font_inter_500_21, SOS_C_TEXT);
    U.br_val = mk_label(a, &sos_font_inter_500_21, SOS_C_TEXT);
    U.ruler = sos_ruler_create(a, 366, 34, SOS_BRIGHTNESS_MIN, ruler_cb, NULL);
    lv_obj_set_pos(U.ruler, SOS_MARGIN, Y_RULER_CY - 17);
    U.sun = mk_icon(a, &sos_img_sun, SOS_C_GOLD_TOP);
    lv_obj_set_pos(U.sun, SOS_SCREEN_W - SOS_MARGIN - 32, Y_RULER_CY - 16);
    U.div2 = mk_line(a, Y_DIV2);

    U.pw_row = mk_box(a, 0, Y_DIV2 + 1, SOS_SCREEN_W, 84);
    lv_obj_add_flag(U.pw_row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(U.pw_row, power_click, LV_EVENT_CLICKED, NULL);
    U.pw_icon = mk_icon(a, &sos_img_leaf, SOS_C_GOLD_TOP);
    lv_obj_set_pos(U.pw_icon, SOS_MARGIN, Y_PW_TITLE_CY - 16);
    U.pw_title = mk_label(a, &sos_font_inter_600_21, SOS_C_TEXT);
    U.pw_line = mk_label(a, &sos_font_inter_400_17, SOS_C_TEXT_SECOND);
    U.pw_val = mk_label(a, &sos_font_inter_600_20, SOS_C_GOLD_TOP);
    U.pw_chev = mk_icon(a, &sos_img_chevron_right, SOS_C_GOLD_TOP);
    lv_obj_set_pos(U.pw_chev, SOS_SCREEN_W - SOS_MARGIN - 20, Y_PW_TITLE_CY - 12);

    U.hold = mk_label(a, &sos_font_inter_500_28, SOS_C_TEXT);
    lv_label_set_recolor(U.hold, true);
    /* the hold fill: a gold copy of the line, shown from the left up to the
     * hold's progress (the clip box grows, the text inside stays put) */
    U.hold_clip = mk_box(a, 0, 0, 0, 0);
    /* the fill is the rim gold; GO keeps its lighter gold, so the word stays readable */
    U.hold_fill = mk_label(U.hold_clip, &sos_font_inter_500_28, SOS_C_GOLD);
    lv_label_set_recolor(U.hold_fill, true);
    lv_obj_set_pos(U.hold_fill, 0, 0);
    U.light = mk_label(a, &sos_font_inter_400_18, SOS_C_TEXT_SECOND);
}

static void build_menu(void)
{
    lv_obj_t *a = U.area;
    U.menu_dim = mk_box(a, 0, 0, SOS_SCREEN_W, SOS_AREA_H);
    lv_obj_set_style_bg_color(U.menu_dim, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(U.menu_dim, LV_OPA_70, 0);
    lv_obj_add_flag(U.menu_dim, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(U.menu_dim, menu_dim_click, LV_EVENT_CLICKED, NULL);

    const int row_h = 78, note_h = 26, title_h = 54, pad = 10;
    const int card_h = pad + title_h + 3 * row_h + note_h + pad;
    const int card_y = SOS_AREA_H - 26 - card_h;
    U.menu_card = mk_box(U.menu_dim, SOS_MARGIN - 6, card_y, CONTENT_W + 12, card_h);
    lv_obj_set_style_radius(U.menu_card, 22, 0);
    lv_obj_set_style_bg_color(U.menu_card, SOS_COL(0x0F0F11), 0);
    lv_obj_set_style_bg_opa(U.menu_card, LV_OPA_COVER, 0);
    /* the frame rule: an open menu has a visible frame */
    lv_obj_set_style_border_color(U.menu_card, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_border_opa(U.menu_card, LV_OPA_50, 0);
    lv_obj_set_style_border_width(U.menu_card, 1, 0);
    lv_obj_set_style_clip_corner(U.menu_card, true, 0);
    lv_obj_add_flag(U.menu_card, LV_OBJ_FLAG_CLICKABLE);

    const int cw = CONTENT_W + 12;
    U.menu_title = mk_label(U.menu_card, &sos_font_inter_600_20, SOS_C_TEXT);
    lv_obj_set_pos(U.menu_title, 24, pad + (title_h - lh(&sos_font_inter_600_20)) / 2 + 2);

    int y = pad + title_h;
    for (int i = 0; i < SOS_PROFILE_COUNT; i++) {
        int h = row_h + (i == SOS_PROFILE_RESERVE ? note_h : 0);
        U.menu_row[i] = mk_box(U.menu_card, 0, y, cw - 2, h);
        lv_obj_add_flag(U.menu_row[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_border_side(U.menu_row[i], LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_width(U.menu_row[i], 1, 0);
        lv_obj_set_style_border_color(U.menu_row[i], SOS_COL(SOS_C_LINE), 0);
        lv_obj_set_style_bg_opa(U.menu_row[i], LV_OPA_COVER, 0);
        lv_obj_add_event_cb(U.menu_row[i], menu_row_click, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        U.menu_name[i] = mk_label(U.menu_row[i], &sos_font_inter_600_21, SOS_C_TEXT);
        lv_obj_set_pos(U.menu_name[i], 24, 14);
        U.menu_line[i] = mk_label(U.menu_row[i], &sos_font_inter_400_17, SOS_C_TEXT_SECOND);
        lv_obj_set_pos(U.menu_line[i], 24, 14 + lh(&sos_font_inter_600_21) + 3);
        U.menu_check[i] = mk_icon(U.menu_row[i], &sos_img_check, SOS_C_GOLD_TOP);
        lv_obj_set_pos(U.menu_check[i], cw - 2 - 24 - 24, 16);
        y += h;
    }
    U.menu_note = mk_label(U.menu_row[SOS_PROFILE_RESERVE], &sos_font_inter_400_15, SOS_C_WARNING);
    lv_obj_set_pos(U.menu_note, 24, 14 + lh(&sos_font_inter_600_21) + 3 + lh(&sos_font_inter_400_17) + 2);
}

static lv_timer_t *s_timer;

static void build_flash(lv_obj_t *screen)
{
    U.flash = mk_box(screen, 0, 0, SOS_SCREEN_W, SOS_SCREEN_H);
    lv_obj_set_style_bg_color(U.flash, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(U.flash, LV_OPA_COVER, 0);
    lv_obj_add_flag(U.flash, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_HIDDEN);   /* swallows touches: only GO stops */

    U.pill = mk_box(screen, 0, 0, 10, 10);
    lv_obj_set_style_bg_color(U.pill, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(U.pill, LV_OPA_80, 0);
    lv_obj_set_style_radius(U.pill, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_color(U.pill, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_border_opa(U.pill, LV_OPA_60, 0);
    lv_obj_set_style_border_width(U.pill, 1, 0);
    lv_obj_add_flag(U.pill, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(U.pill, LV_OBJ_FLAG_CLICKABLE);
    U.pill_lbl = mk_label(U.pill, &sos_font_inter_500_20, SOS_C_TEXT);
}

void sos_ui_create(lv_obj_t *screen, sos_app_t *app, const sos_ui_cfg_t *cfg)
{
    memset(&U, 0, sizeof(U));
    U.app = app;
    U.cfg = *cfg;

    lv_obj_remove_style_all(screen);
    lv_obj_set_style_bg_color(screen, SOS_COL(SOS_C_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);

    U.area = mk_box(screen, 0, 0, SOS_SCREEN_W, SOS_AREA_H);
    build_header();
    build_tabs();
    build_sos_tab();
    build_custom_tab();
    build_settings();
    build_menu();

#ifndef SOS_NO_DOCK_MOCK
    if (cfg->dock_mock) (void)sos_dock_mock_bg(screen);   /* MOCK of the host Dock */
#endif
    build_flash(screen);
#ifndef SOS_NO_DOCK_MOCK
    if (cfg->dock_mock) {
        sos_dock_cbs_t cbs = { go_down, go_up, NULL };
        sos_dock_mock_controls(screen, &cbs);
    }
#endif

    app->on_light = on_light;
    app->on_change = on_change;
    app->ui_ctx = NULL;

    if (s_timer) lv_timer_delete(s_timer);
    s_timer = lv_timer_create(timer_cb, 10, NULL);
    sos_ui_refresh();
}

void sos_ui_destroy(void)
{
    if (s_timer) lv_timer_delete(s_timer);
    s_timer = NULL;
    if (U.app) {
        U.app->on_light = NULL;
        U.app->on_change = NULL;
    }
    memset(&U, 0, sizeof(U));
}

bool sos_ui_menu_close(void)
{
    if (!U.app || !U.menu_is_open) return false;
    menu_show(false);
    return true;
}

/* the flash overlay and the pill "Tap GO to stop" */
void sos_ui_signal_screen(bool on)
{
    if (!U.app) return;
    if (on) {
        /* a lamp stays white; without one the player's light colours it */
        if (U.cfg.light) lv_obj_set_style_bg_color(U.flash, lv_color_white(), 0);
        lv_obj_remove_flag(U.flash, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(U.pill_lbl, tr(SOS_T_STOP_HINT));
        lv_obj_set_size(U.pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_pad_hor(U.pill, 22, 0);
        lv_obj_set_style_pad_ver(U.pill, 11, 0);
        lv_obj_update_layout(U.pill);
        lv_obj_set_pos(U.pill, (SOS_SCREEN_W - lv_obj_get_width(U.pill)) / 2,
                       SOS_AREA_H - 20 - lv_obj_get_height(U.pill));
        lv_obj_remove_flag(U.pill, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(U.flash, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(U.pill, LV_OBJ_FLAG_HIDDEN);
    }
}

/* ---- refresh ------------------------------------------------------------ */

static void refresh_header(void)
{
    lv_label_set_text(U.title, tr(SOS_T_TITLE));
    at_left(U.title, 62, Y_HDR_CY);
    lv_label_set_text(U.st1, tr(SOS_T_READY));
    lv_label_set_text(U.st2, tr(SOS_T_NO_INTERNET));
    lv_obj_update_layout(U.st1);
    at_right(U.st1, SOS_SCREEN_W - SOS_MARGIN, Y_HDR_CY - 11);
    at_right(U.st2, SOS_SCREEN_W - SOS_MARGIN, Y_HDR_CY + 11);
    lv_obj_set_pos(U.dot, lv_obj_get_x(U.st1) - 14, Y_HDR_CY - 11 - 3);
}

static void refresh_tabs(void)
{
    static const int cx[2] = { 126, 332 };
    static const sos_text_id_t ids[2] = { SOS_T_TAB_SOS, SOS_T_TAB_CUSTOM };
    for (int i = 0; i < 2; i++) {
        bool act = (U.app->tab == (i ? SOS_TAB_CUSTOM : SOS_TAB_SOS));
        lv_label_set_text(U.tab[i], tr(ids[i]));
        lv_obj_set_style_text_font(U.tab[i], act ? &sos_font_inter_600_20 : &sos_font_inter_500_20, 0);
        lv_obj_set_style_text_color(U.tab[i], SOS_COL(act ? SOS_C_TEXT : SOS_C_TEXT_SECOND), 0);
        at_center(U.tab[i], cx[i], Y_TAB_CY);
        if (act) {
            int w = lv_obj_get_width(U.tab[i]) + 28;
            lv_obj_set_width(U.tab_ul, w);
            lv_obj_set_x(U.tab_ul, cx[i] - w / 2);
        }
    }
}

static void refresh_custom(void)
{
    sos_app_t *app = U.app;
    lv_textarea_set_placeholder_text(U.ta, tr(SOS_T_CUSTOM_PLACEHOLDER));
    char cnt[16];
    snprintf(cnt, sizeof cnt, "%u/%u", (unsigned)app->text_chars, (unsigned)SOS_TEXT_MAX_CHARS);
    lv_label_set_text(U.counter, cnt);
    lv_obj_update_layout(U.counter);
    lv_obj_set_pos(U.counter, CONTENT_W - 20 - lv_obj_get_width(U.counter), CUSTOM_CARD_H - 34);

    /* the refused-character hint names the character: "!" has no Morse code */
    char hint[96];
    sos_fmt(hint, sizeof hint, tr(SOS_T_REFUSED_CHAR), app->refused_ch, NULL);
    lv_label_set_text(U.hint, hint);
    at_left(U.hint, SOS_MARGIN + 4, CUSTOM_HINT_CY);
    if (app->hint_refused) lv_obj_remove_flag(U.hint, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(U.hint, LV_OBJ_FLAG_HIDDEN);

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
        sos_fmt(one, sizeof one, tr(SOS_T_TRANSLIT_NOTE), ch, sos_translit(c));
        if (i) strncat(note, "  \xC2\xB7  ", sizeof note - strlen(note) - 1);
        strncat(note, one, sizeof note - strlen(note) - 1);
    }
    if (nc > 2) strncat(note, " \xE2\x80\xA6", sizeof note - strlen(note) - 1);
    lv_label_set_text(U.note, note);
    at_left(U.note, SOS_MARGIN + 4, CUSTOM_HINT_CY);
    if (nc && !app->hint_refused) lv_obj_remove_flag(U.note, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(U.note, LV_OBJ_FLAG_HIDDEN);

    /* a hold on an empty text: the field's frame turns amber */
    bool warn = app->start_refused_empty;
    lv_obj_set_style_border_color(U.card,
        SOS_COL(warn ? SOS_C_WARNING : (lv_obj_has_state(U.ta, LV_STATE_FOCUSED) ? SOS_C_GOLD : SOS_C_TILE_BORDER)), 0);

    sos_pattern_set(U.pat_custom, sos_app_current_seq(app), 0);
}

static void refresh_settings(void)
{
    sos_app_t *app = U.app;
    lv_label_set_text(U.br_lbl, tr(SOS_T_BRIGHTNESS));
    at_left(U.br_lbl, SOS_MARGIN, Y_BR_CY);
    char v[8];
    snprintf(v, sizeof v, "%u%%", (unsigned)app->brightness);
    lv_label_set_text(U.br_val, v);
    at_right(U.br_val, SOS_SCREEN_W - SOS_MARGIN, Y_BR_CY);
    sos_ruler_set(U.ruler, app->brightness);

    sos_profile_t p = app->profile;
    lv_label_set_text(U.pw_title, tr(SOS_T_POWER_PROFILE));
    at_left(U.pw_title, 68, Y_PW_TITLE_CY);
    lv_label_set_text(U.pw_line, tr(k_profile_line[p]));
    at_left(U.pw_line, 68, Y_PW_LINE_CY);
    lv_label_set_text(U.pw_val, tr(k_profile_name[p]));
    at_right(U.pw_val, SOS_SCREEN_W - SOS_MARGIN - 28, Y_PW_TITLE_CY);

    set_hold_text(U.hold, tr(SOS_T_HOLD_GO));
    lv_obj_set_width(U.hold, SOS_SCREEN_W);
    lv_obj_set_style_text_align(U.hold, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(U.hold, 0, Y_HOLD_CY - lh(&sos_font_inter_500_28) / 2);
    set_hold_text(U.hold_fill, tr(SOS_T_HOLD_GO));
    lv_obj_update_layout(U.hold_fill);
    U.hold_tw = lv_obj_get_width(U.hold_fill);
    lv_obj_set_pos(U.hold_clip, (SOS_SCREEN_W - U.hold_tw) / 2, Y_HOLD_CY - lh(&sos_font_inter_500_28) / 2);
    lv_obj_set_height(U.hold_clip, lh(&sos_font_inter_500_28));
    hold_fill_update();
    lv_label_set_text(U.light, tr(SOS_T_LIGHT_ONLY));
    lv_obj_set_width(U.light, SOS_SCREEN_W);
    lv_obj_set_style_text_align(U.light, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(U.light, 0, Y_LIGHT_CY - lh(&sos_font_inter_400_18) / 2);
}

static void refresh_menu(void)
{
    lv_label_set_text(U.menu_title, tr(SOS_T_POWER_PROFILE));
    for (int i = 0; i < SOS_PROFILE_COUNT; i++) {
        bool cur = (U.app->profile == (sos_profile_t)i);
        lv_label_set_text(U.menu_name[i], tr(k_profile_name[i]));
        lv_label_set_text(U.menu_line[i], tr(k_profile_line[i]));
        lv_obj_set_style_text_color(U.menu_name[i], SOS_COL(cur ? SOS_C_GOLD_TOP : SOS_C_TEXT), 0);
        lv_obj_set_style_bg_color(U.menu_row[i], SOS_COL(cur ? SOS_C_ROW_SELECTED : 0x0F0F11), 0);
        if (cur) lv_obj_remove_flag(U.menu_check[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(U.menu_check[i], LV_OBJ_FLAG_HIDDEN);
    }
    lv_label_set_text(U.menu_note, tr(SOS_T_RESERVE_OFFLINE_NOTE));
}

void sos_ui_refresh(void)
{
    if (!U.app) return;
    sos_app_t *app = U.app;
    bool custom = app->tab == SOS_TAB_CUSTOM;

    refresh_header();
    refresh_tabs();
    refresh_settings();
    refresh_menu();
    refresh_custom();

    if (custom) {
        lv_obj_add_flag(U.lens, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(U.pat_sos, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(U.card, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(U.pat_custom, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(U.lens, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(U.pat_sos, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(U.card, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(U.hint, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(U.note, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(U.pat_custom, LV_OBJ_FLAG_HIDDEN);
        sos_pattern_set(U.pat_sos, &app->seq_sos, 11);
    }

    /* the signalling screen: the whole screen flashes, only GO stops */
    bool sig = sos_player_state(&app->player) == SOS_ST_SIGNALLING;
    sos_ui_signal_screen(sig);
}

/* ---- for the PC scenario ------------------------------------------------ */

lv_obj_t *sos_ui_textarea(void) { return U.ta; }
bool sos_ui_menu_open(void) { return U.menu_is_open; }
bool sos_ui_flash_visible(void) { return !lv_obj_has_flag(U.flash, LV_OBJ_FLAG_HIDDEN); }
bool sos_ui_flash_is_white(void) { return U.flash_white; }
/* how much of the hold line is filled, 0..1000 (of its text width) */
int sos_ui_hold_fill_permille(void)
{
    return U.hold_tw ? lv_obj_get_width(U.hold_clip) * 1000 / U.hold_tw : 0;
}

bool sos_ui_translit_note_visible(void) { return !lv_obj_has_flag(U.note, LV_OBJ_FLAG_HIDDEN); }

int sos_ui_pattern_rows(void) { return sos_pattern_rows(U.pat_custom); }
int sos_ui_pattern_unit(void) { return sos_pattern_unit(U.pat_custom); }
