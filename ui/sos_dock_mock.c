/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * MOCK OF THE HOST'S DOCK: see sos_dock_mock.h. Not part of the App.
 *
 * Everything is placed in Dock units (1 u = 1 px on the Phone), on one centre
 * line at 46 u: GO (66 u, top 13), its chevrons (18 u glyph, top 37), the two
 * handles (68 x 44 u box, top 24, 42 u visible) and their icons.
 */
#include "sos_dock_mock.h"

#include "sos_images.h"
#include "sos_theme.h"

#define DOCK_Y          0                   /* in s_dock                           */
#define CENTRE          46                  /* the Dock's centre line              */
#define GO_D            66
#define GO_HOME_X       ((SOS_SCREEN_W - GO_D) / 2)
#define GO_IMG          114                 /* GO with its glow margin (24 u)      */
#define CHEV_M          6                   /* glow margin of the chevron images   */
#define H_W             68
#define H_H             44
#define H_VIS           42
#define H_M             20                  /* glow margin of the handle images    */
#define PRESS_SCALE     235                 /* 256 * 0.92, the Phone's press look  */

static lv_obj_t *s_go_img;
static lv_obj_t *s_dock;                    /* everything of it, at the Dock's place */
static sos_dock_cbs_t s_cbs;

static lv_obj_t *picture(lv_obj_t *parent, const lv_image_dsc_t *src, int x, int y)
{
    lv_obj_t *im = lv_image_create(parent);
    lv_image_set_src(im, src);
    lv_obj_set_pos(im, x, y);
    lv_obj_set_clickable(im, false);
    return im;
}

lv_obj_t *sos_dock_mock_bg(lv_obj_t *parent)
{
    s_dock = lv_obj_create(parent);
    lv_obj_remove_style_all(s_dock);
    lv_obj_set_pos(s_dock, 0, SOS_AREA_H);
    lv_obj_set_size(s_dock, SOS_SCREEN_W, SOS_DOCK_H);
    lv_obj_set_scrollable(s_dock, false);
    lv_obj_set_clickable(s_dock, false);
    lv_obj_set_overflow_visible(s_dock, true);
    /* 480 x 92: ground, the seeded stars and the 1 u hairline on top */
    lv_obj_t *bg = picture(s_dock, &sos_img_dock_sky, 0, DOCK_Y);
    lv_obj_set_clickable(bg, true);      /* touches on the Dock stay there */
    return bg;
}

static void go_event(lv_event_t *e)
{
    lv_event_code_t c = lv_event_get_code(e);
    if (c == LV_EVENT_PRESSED) {
        lv_image_set_scale(s_go_img, PRESS_SCALE);
        if (s_cbs.go_down) s_cbs.go_down(s_cbs.ctx);
    } else if (c == LV_EVENT_RELEASED || c == LV_EVENT_PRESS_LOST) {
        lv_image_set_scale(s_go_img, 256);
        if (s_cbs.go_up) s_cbs.go_up(s_cbs.ctx);
    }
}

void sos_dock_mock_controls(lv_obj_t *parent, const sos_dock_cbs_t *cbs)
{
    (void)parent;                           /* on the ground, sos_dock_mock_bg() */
    parent = s_dock;
    s_cbs = *cbs;

    /* the handles: a half pill flush to the screen edge, 42 u of its 68 u box
     * visible; the image is the box plus its glow margin */
    picture(parent, &sos_img_dock_handle_l, -(H_W - H_VIS) - H_M, DOCK_Y + CENTRE - H_H / 2 - H_M);
    picture(parent, &sos_img_dock_handle_r, SOS_SCREEN_W - H_VIS - H_M, DOCK_Y + CENTRE - H_H / 2 - H_M);

    /* the chevrons: 10 x 18 u, 12 u apart, 10 u from GO, brightest next to GO */
    static const lv_opa_t opa[6] = { 51, 115, 204, 204, 115, 51 };
    for (int i = 0; i < 3; i++) {
        lv_obj_t *l = picture(parent, &sos_img_dock_chev_l, GO_HOME_X - 10 - 34 + i * 12 - CHEV_M,
                              DOCK_Y + CENTRE - 9 - CHEV_M);
        lv_obj_set_style_image_opa(l, opa[i], 0);
        lv_obj_t *r = picture(parent, &sos_img_dock_chev_r, GO_HOME_X + GO_D + 10 + i * 12 - CHEV_M,
                              DOCK_Y + CENTRE - 9 - CHEV_M);
        lv_obj_set_style_image_opa(r, opa[3 + i], 0);
    }

    /* GO: the picture (body, glow, word), and a clear object over it that takes the touch */
    s_go_img = picture(parent, &sos_img_dock_go, SOS_SCREEN_W / 2 - GO_IMG / 2, DOCK_Y + CENTRE - GO_IMG / 2);
    lv_obj_t *hit = lv_obj_create(parent);
    lv_obj_remove_style_all(hit);
    lv_obj_set_size(hit, GO_D + 20, GO_D + 20);                  /* the Phone's extended click area */
    lv_obj_set_pos(hit, SOS_SCREEN_W / 2 - (GO_D + 20) / 2, DOCK_Y + CENTRE - (GO_D + 20) / 2);
    lv_obj_set_clickable(hit, true);
    lv_obj_set_scrollable(hit, false);
    lv_obj_add_event_cb(hit, go_event, LV_EVENT_ALL, NULL);
}

void sos_dock_mock_go_center(int *x, int *y)
{
    *x = SOS_SCREEN_W / 2;
    *y = SOS_AREA_H + CENTRE;
}

void sos_dock_mock_shift(int px)
{
    if (s_dock) lv_obj_set_y(s_dock, SOS_AREA_H + px);
}
