/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_lens.h"

#include <string.h>

#include "src/misc/cache/instance/lv_image_cache.h"

#include "sos_theme.h"

/* left and right of this is nothing but the background */
#define KEEP_X      40
#define KEEP_W      400

enum { DARK, REST, MID, LIT, FULL };
static const uint8_t k_order[SOS_LENS_STATES] = { REST, DARK, MID, LIT, FULL };

typedef struct {
    sos_decode_t decode;
    void *ctx;
    sos_pic_t state[SOS_LENS_STATES];   /* their middle, KEEP_W wide; buf NULL: not there */
    uint8_t loaded;                     /* how many of k_order were tried */
    sos_pic_t half;                     /* dark and rest together, for a third one over them */
    unsigned half_t;                    /* how much of rest is in it; 0: it is not made */
    sos_pic_t pic;                      /* the blend, as wide as the screen */
    sos_glass_t now;
    bool shown;
} lens_t;

static lens_t *of(const lv_obj_t *o) { return lv_obj_get_user_data((lv_obj_t *)o); }

static void delete_cb(lv_event_t *e)
{
    lens_t *l = of(lv_event_get_target_obj(e));
    for (int i = 0; i < SOS_LENS_STATES; i++) sos_pic_free(&l->state[i]);
    sos_pic_free(&l->half);
    lv_image_cache_drop(l->pic.buf);
    sos_pic_free(&l->pic);
    lv_free(l);
}

lv_obj_t *sos_lens_create(lv_obj_t *parent, sos_decode_t decode, void *ctx)
{
    lv_obj_t *o = lv_image_create(parent);
    lens_t *l = lv_malloc_zeroed(sizeof(*l));
    l->decode = decode;
    l->ctx = ctx;
    l->pic = sos_pic_target(SOS_LENS_W, SOS_LENS_H);
    sos_pic_fill(&l->pic, SOS_C_BACKGROUND);
    lv_obj_set_user_data(o, l);
    lv_obj_add_event_cb(o, delete_cb, LV_EVENT_DELETE, NULL);
    lv_obj_set_clickable(o, false);
    if (l->pic.buf) lv_image_set_src(o, l->pic.buf);
    return o;
}

bool sos_lens_load(lv_obj_t *o)
{
    lens_t *l = of(o);
    if (l->loaded >= SOS_LENS_STATES) return false;
    int i = k_order[l->loaded++];
    const size_t row = SOS_LENS_W * SOS_PX;
    uint8_t *all = lv_malloc(row * SOS_LENS_H);
    sos_pic_t p = sos_pic_new(KEEP_W, SOS_LENS_H, SOS_C_BACKGROUND);
    if (!l->half.buf && sos_engine()) l->half = sos_pic_target(KEEP_W, SOS_LENS_H);
    if (all && p.buf && l->decode && l->decode(l->ctx, sos_lens_jpeg[i].data, sos_lens_jpeg[i].size,
                                              SOS_LENS_W, SOS_LENS_H, all)) {
        /* outside the glass it is exactly the background, whatever the JPEG has there */
        for (int y = 0; y < SOS_LENS_H; y++) {
            int x = sos_lens_span[y][0], n = sos_lens_span[y][1] - x;
            memcpy(sos_pic_row(&p, y) + (x - KEEP_X) * SOS_PX, all + (size_t)y * row + (size_t)x * SOS_PX, (size_t)n * SOS_PX);
        }
        l->state[i] = p;
        p.buf = NULL;
        l->shown = false;               /* the blend may look different now */
        l->half_t = 0;
    }
    sos_pic_free(&p);
    lv_free(all);
    return l->loaded < SOS_LENS_STATES;
}

bool sos_lens_ready(const lv_obj_t *o) { return of(o)->loaded >= SOS_LENS_STATES; }

const sos_pic_t *sos_lens_picture(const lv_obj_t *o) { return &of(o)->pic; }

/* the nearest state that is there, below i */
static const sos_pic_t *state(const lens_t *l, int i)
{
    for (; i >= 0; i--)
        if (l->state[i].buf) return &l->state[i];
    return &l->state[REST];
}

/* a and b together, t of 256, by the engine; to_x: where in `to` */
static bool two(const sos_pic_t *a, const sos_pic_t *b, unsigned t, const sos_pic_t *to, int to_x)
{
    const sos_job_t j = { .from = a, .w = KEEP_W, .h = SOS_LENS_H, .over = b, .mix = t,
                          .to = to->buf->data, .to_w = to->w, .to_h = (int)to->buf->header.h, .to_x = to_x, .alone = true };
    return sos_do(&j);
}

void sos_lens_set(lv_obj_t *o, const sos_glass_t *g)
{
    lens_t *l = of(o);
    if (l->shown && memcmp(&l->now, g, sizeof(*g)) == 0) return;
    l->now = *g;
    l->shown = true;
    if (!l->pic.buf) return;

    /* what lies under a full layer does not show: three pictures at most,
     * a, b over it, c over both */
    const sos_pic_t *a = state(l, DARK), *b = state(l, REST), *c = state(l, MID);
    unsigned t = g->rest, u = g->mid;
    if (g->mid >= 256) {
        bool above = g->lit >= 256;
        a = state(l, above ? LIT : MID);
        b = state(l, above ? FULL : LIT);
        t = above ? g->max : g->lit;
        u = 0;
    }
    if (!a->buf || !b->buf) return;     /* no picture at all: the background */
    lv_obj_invalidate(o);
    if (u && l->half.buf) {
        /* mostly the star does not change while the light does */
        const sos_pic_t *under = t == 0 ? a : t >= 256 ? b : &l->half;
        if (under == &l->half && l->half_t != t) l->half_t = two(a, b, t, &l->half, 0) ? t : 0;
        if ((under != &l->half || l->half_t) && two(under, c, u, &l->pic, KEEP_X)) return;
    } else if (!u && two(a, b, t, &l->pic, KEEP_X)) {
        return;
    }
    /* by hand */
    unsigned wb = (256u - u) * t / 256u;
    for (int y = 0; y < SOS_LENS_H; y++) {
        int32_t x = sos_lens_span[y][0], n = sos_lens_span[y][1] - x, at = (x - KEEP_X) * SOS_PX;
        uint8_t *d = sos_pic_row(&l->pic, y) + x * SOS_PX;
        const uint8_t *pa = sos_pic_row(a, y) + at, *pb = sos_pic_row(b, y) + at;
        if (u) sos_px_mix3(d, pa, pb, sos_pic_row(c, y) + at, 256u - wb - u, wb, u, n);
        else sos_px_mix(d, pa, pb, wb, n);
    }
}
