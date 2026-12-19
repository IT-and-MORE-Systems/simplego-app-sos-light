/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_ruler.h"

#include "sos_theme.h"

#define TICKS 51

typedef struct {
    int width, height;
    int value, min;
    sos_ruler_cb_t cb;
    void *ctx;
} ruler_t;

static void draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    ruler_t *r = lv_obj_get_user_data(obj);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);

    int cy = a.y1 + r->height / 2;
    int vt = (r->value * (TICKS - 1) + 50) / 100;       /* the value's tick */
    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.radius = 1;
    for (int i = 0; i < TICKS; i++) {
        int x = a.x1 + 2 + i * (r->width - 4) / (TICKS - 1);
        int h = (i % 5 == 0) ? 15 : 10;
        d.bg_color = SOS_COL(i <= vt ? SOS_C_GOLD : SOS_C_TICK_OFF);
        if (i == vt) { h = 28; d.bg_color = SOS_COL(SOS_C_TEXT); }
        int w = (i == vt) ? 3 : 2;
        lv_area_t c = { x - w / 2, cy - h / 2, x - w / 2 + w - 1, cy - h / 2 + h - 1 };
        lv_draw_rect(layer, &d, &c);
    }
}

static void set_from_point(lv_obj_t *obj, ruler_t *r, lv_point_t p)
{
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    int v = ((p.x - a.x1 - 2) * 100 + (r->width - 4) / 2) / (r->width - 4);
    if (v < r->min) v = r->min;
    if (v > 100) v = 100;
    if (v != r->value && r->cb) r->cb(r->ctx, v);
}

static void touch_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    ruler_t *r = lv_obj_get_user_data(obj);
    lv_indev_t *in = lv_indev_active();
    if (!in) return;
    lv_point_t p;
    lv_indev_get_point(in, &p);
    set_from_point(obj, r, p);
}

static void delete_cb(lv_event_t *e)
{
    lv_free(lv_obj_get_user_data(lv_event_get_target_obj(e)));
}

lv_obj_t *sos_ruler_create(lv_obj_t *parent, int width, int height,
                           int min_percent, sos_ruler_cb_t cb, void *ctx)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, width, height);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    ruler_t *r = lv_malloc_zeroed(sizeof(*r));
    r->width = width;
    r->height = height;
    r->min = min_percent;
    r->value = 80;
    r->cb = cb;
    r->ctx = ctx;
    lv_obj_set_user_data(obj, r);
    lv_obj_add_event_cb(obj, draw_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(obj, touch_cb, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(obj, delete_cb, LV_EVENT_DELETE, NULL);
    return obj;
}

void sos_ruler_set(lv_obj_t *obj, int percent)
{
    ruler_t *r = lv_obj_get_user_data(obj);
    if (r->value == percent) return;
    r->value = percent;
    lv_obj_invalidate(obj);
}
