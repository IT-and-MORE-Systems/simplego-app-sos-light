/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * MOCK OF THE HOST'S DOCK: see sos_dock_mock.h. Not part of the App.
 */
#include "sos_dock_mock.h"

#include "sos_images.h"
#include "sos_fonts.h"
#include "sos_theme.h"

#define GO_D        84
#define GO_CY       (SOS_AREA_H + SOS_DOCK_H / 2)

static lv_obj_t *s_arc;
static sos_dock_cbs_t s_cbs;

lv_obj_t *sos_dock_mock_bg(lv_obj_t *parent)
{
    lv_obj_t *bg = lv_obj_create(parent);
    lv_obj_remove_style_all(bg);
    lv_obj_set_size(bg, SOS_SCREEN_W, SOS_DOCK_H);
    lv_obj_set_pos(bg, 0, SOS_AREA_H);
    lv_obj_set_style_bg_color(bg, SOS_COL(SOS_C_BACKGROUND), 0);
    lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(bg, SOS_COL(SOS_C_LINE), 0);
    lv_obj_set_style_border_width(bg, 1, 0);
    lv_obj_set_style_border_side(bg, LV_BORDER_SIDE_TOP, 0);
    lv_obj_remove_flag(bg, LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_CLICKABLE);
    return bg;
}

static lv_obj_t *tinted(lv_obj_t *parent, const lv_image_dsc_t *src, uint32_t color, int size, int opa)
{
    lv_obj_t *im = lv_image_create(parent);
    lv_image_set_src(im, src);
    lv_obj_set_style_image_recolor(im, SOS_COL(color), 0);
    lv_obj_set_style_image_recolor_opa(im, LV_OPA_COVER, 0);
    lv_obj_set_style_image_opa(im, (lv_opa_t)opa, 0);
    if (size != (int)src->header.w) lv_image_set_scale(im, (uint32_t)(256 * size / src->header.w));
    lv_obj_remove_flag(im, LV_OBJ_FLAG_CLICKABLE);
    return im;
}

static lv_obj_t *handle(lv_obj_t *parent, bool left, const lv_image_dsc_t *icon)
{
    lv_obj_t *h = lv_obj_create(parent);
    lv_obj_remove_style_all(h);
    lv_obj_set_size(h, 68, 44);
    lv_obj_set_pos(h, left ? -26 : SOS_SCREEN_W - 42, GO_CY - 22);
    lv_obj_set_style_radius(h, 22, 0);
    lv_obj_set_style_bg_color(h, SOS_COL(SOS_C_GOLD_FILL), 0);
    lv_obj_set_style_bg_opa(h, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(h, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_border_opa(h, LV_OPA_70, 0);
    lv_obj_set_style_border_width(h, 2, 0);
    lv_obj_set_style_shadow_color(h, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_shadow_opa(h, LV_OPA_20, 0);
    lv_obj_set_style_shadow_width(h, 14, 0);
    lv_obj_remove_flag(h, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *im = tinted(h, icon, SOS_C_GOLD_TOP, 26, 255);
    lv_obj_align(im, left ? LV_ALIGN_LEFT_MID : LV_ALIGN_RIGHT_MID, left ? 36 : -36, 0);
    return h;
}

static void go_event(lv_event_t *e)
{
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED && s_cbs.go_down) s_cbs.go_down(s_cbs.ctx);
    if ((c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) && s_cbs.go_up) s_cbs.go_up(s_cbs.ctx);
}

void sos_dock_mock_controls(lv_obj_t *parent, const sos_dock_cbs_t *cbs)
{
    s_cbs = *cbs;
    handle(parent, true, &sos_img_bell);
    handle(parent, false, &sos_img_moon);

    /* chevrons: three on each side, fading outwards */
    static const int opa[3] = { 255, 170, 90 };
    for (int k = 0; k < 3; k++) {
        lv_obj_t *r = tinted(parent, &sos_img_chevron_right, SOS_C_GOLD, 22, opa[k]);
        lv_obj_set_pos(r, SOS_SCREEN_W / 2 + GO_D / 2 + 12 + k * 11 - 1, GO_CY - 12);
        lv_obj_t *l = tinted(parent, &sos_img_chevron_right, SOS_C_GOLD, 22, opa[k]);
        lv_image_set_rotation(l, 1800);
        lv_obj_set_pos(l, SOS_SCREEN_W / 2 - GO_D / 2 - 12 - 22 - k * 11 + 1, GO_CY - 12);
    }

    /* GO */
    lv_obj_t *go = lv_obj_create(parent);
    lv_obj_remove_style_all(go);
    lv_obj_set_size(go, GO_D, GO_D);
    lv_obj_set_pos(go, SOS_SCREEN_W / 2 - GO_D / 2, GO_CY - GO_D / 2);
    lv_obj_set_style_radius(go, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(go, SOS_COL(SOS_C_GOLD_FILL), 0);
    lv_obj_set_style_bg_opa(go, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(go, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_border_width(go, 3, 0);
    lv_obj_set_style_shadow_color(go, SOS_COL(SOS_C_GOLD), 0);
    lv_obj_set_style_shadow_opa(go, LV_OPA_30, 0);
    lv_obj_set_style_shadow_width(go, 26, 0);
    lv_obj_remove_flag(go, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(go, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(go, go_event, LV_EVENT_ALL, NULL);
    lv_obj_t *t = lv_label_create(go);
    lv_label_set_text(t, "GO");
    lv_obj_set_style_text_font(t, &sos_font_inter_600_21, 0);
    lv_obj_set_style_text_color(t, SOS_COL(SOS_C_GOLD_LIGHT), 0);
    lv_obj_set_style_text_letter_space(t, 1, 0);
    lv_obj_center(t);
    lv_obj_remove_flag(t, LV_OBJ_FLAG_CLICKABLE);

    /* the hold ring, a little outside the button */
    s_arc = lv_arc_create(parent);
    lv_obj_set_size(s_arc, GO_D + 8, GO_D + 8);
    lv_obj_set_pos(s_arc, SOS_SCREEN_W / 2 - (GO_D + 8) / 2, GO_CY - (GO_D + 8) / 2);
    lv_arc_set_rotation(s_arc, 270);
    lv_arc_set_bg_angles(s_arc, 0, 360);
    lv_arc_set_range(s_arc, 0, 1000);
    lv_arc_set_value(s_arc, 0);
    lv_obj_remove_style(s_arc, NULL, LV_PART_KNOB);
    lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_arc_width(s_arc, 3, LV_PART_MAIN);
    lv_obj_set_style_arc_opa(s_arc, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_arc_width(s_arc, 3, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(s_arc, SOS_COL(SOS_C_GOLD_TOP), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(s_arc, true, LV_PART_INDICATOR);
    lv_obj_add_flag(s_arc, LV_OBJ_FLAG_HIDDEN);
}

void sos_dock_mock_set_progress(int permille)
{
    if (!s_arc) return;
    if (permille <= 0) { lv_obj_add_flag(s_arc, LV_OBJ_FLAG_HIDDEN); return; }
    lv_arc_set_value(s_arc, permille);
    lv_obj_remove_flag(s_arc, LV_OBJ_FLAG_HIDDEN);
}

void sos_dock_mock_go_center(int *x, int *y)
{
    *x = SOS_SCREEN_W / 2;
    *y = GO_CY;
}
