/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_ruler.h"

#include "sos_theme.h"

#define SPAN    364     /* from the first tick to the last */

typedef struct {
    sos_ruler_cfg_t cfg;
    int value;
} ruler_t;

static ruler_t *of(const lv_obj_t *o) { return lv_obj_get_user_data((lv_obj_t *)o); }

static void draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    const ruler_t *r = of(obj);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);

    int range = r->cfg.max - r->cfg.min, at = r->value - r->cfg.min;
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.radius = 1;
    for (int i = 0; i <= r->cfg.steps; i++) {
        int x = a.x1 + (i * SPAN + r->cfg.steps / 2) / r->cfg.steps, h = i % 5 ? 14 : 18;
        d.bg_color = SOS_COL(i * range <= at * r->cfg.steps ? SOS_C_GOLD : SOS_C_TICK_OFF);
        lv_area_t c = { x, a.y1 + 17 - h / 2, x + 1, a.y1 + 17 + h / 2 - 1 };
        lv_draw_rect(layer, &d, &c);
    }
    int x = a.x1 + at * SPAN / range;
    d.bg_color = lv_color_white();
    lv_area_t c = { x, a.y1 + 3, x + 2, a.y1 + 30 };
    lv_draw_rect(layer, &d, &c);
}

static void touch_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    ruler_t *r = of(obj);
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST || code == LV_EVENT_INDEV_RESET) {
        if (r->cfg.touch) r->cfg.touch(r->cfg.ctx, false);
        return;
    }
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    if (code == LV_EVENT_PRESSED && r->cfg.touch) r->cfg.touch(r->cfg.ctx, true);
    lv_point_t p;
    lv_area_t a;
    lv_indev_get_point(in, &p);
    lv_obj_get_coords(obj, &a);
    int range = r->cfg.max - r->cfg.min, x = p.x - a.x1 - 1;
    int v = r->cfg.min + (LV_CLAMP(0, x, SPAN) * range + SPAN / 2) / SPAN;
    if (v != r->value) {
        sos_ruler_set(obj, v);
        r->cfg.value(r->cfg.ctx, v);
    }
}

static void delete_cb(lv_event_t *e)
{
    lv_free(of(lv_event_get_target_obj(e)));
}

lv_obj_t *sos_ruler_create(lv_obj_t *parent, const sos_ruler_cfg_t *cfg, int value)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, SOS_RULER_W, SOS_RULER_H);
    lv_obj_set_scrollable(obj, false);
    lv_obj_set_clickable(obj, true);
    lv_obj_set_press_lock(obj, true);
    lv_obj_set_ext_click_area(obj, 8);
    ruler_t *r = lv_malloc_zeroed(sizeof(*r));
    r->cfg = *cfg;
    r->value = value;
    lv_obj_set_user_data(obj, r);
    lv_obj_add_event_cb(obj, draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_RELEASED, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_PRESS_LOST, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_INDEV_RESET, NULL);     /* another finger took over */
    lv_obj_add_event_cb(obj, delete_cb, LV_EVENT_DELETE, NULL);
    return obj;
}

void sos_ruler_set(lv_obj_t *obj, int value)
{
    ruler_t *r = of(obj);
    if (r->value == value) return;
    r->value = value;
    lv_obj_invalidate(obj);
}
