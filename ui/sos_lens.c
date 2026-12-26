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
    int uses;                           /* lenses with these pictures */
    sos_pic_t state[SOS_LENS_STATES];   /* their middle, KEEP_W wide; buf NULL: not there */
    uint8_t tried;                      /* a bit for each that was decoded, or could not be */
} set_t;

typedef struct {
    set_t *set;
    uint8_t seen;                       /* set->tried when the blend was made */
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
    if (--l->set->uses == 0) {
        for (int i = 0; i < SOS_LENS_STATES; i++) sos_pic_free(&l->set->state[i]);
        lv_free(l->set);
    }
    sos_pic_free(&l->half);
    lv_image_cache_drop(l->pic.buf);
    sos_pic_free(&l->pic);
    lv_free(l);
}

static lv_obj_t *create(lv_obj_t *parent, set_t *set)
{
    lv_obj_t *o = lv_image_create(parent);
    lens_t *l = lv_malloc_zeroed(sizeof(*l));
    l->set = set;
    set->uses++;
    l->pic = sos_pic_target(SOS_LENS_W, SOS_LENS_H);
    sos_pic_fill(&l->pic, SOS_C_BACKGROUND);
    lv_obj_set_user_data(o, l);
    lv_obj_add_event_cb(o, delete_cb, LV_EVENT_DELETE, NULL);
    lv_obj_set_clickable(o, false);
    if (l->pic.buf) lv_image_set_src(o, l->pic.buf);
    return o;
}

lv_obj_t *sos_lens_create(lv_obj_t *parent, sos_decode_t decode, void *ctx)
{
    set_t *s = lv_malloc_zeroed(sizeof(*s));
    s->decode = decode;
    s->ctx = ctx;
    return create(parent, s);
}

lv_obj_t *sos_lens_again(lv_obj_t *parent, lv_obj_t *lens) { return create(parent, of(lens)->set); }

/* the pictures that a glass is made of, a bit each: what lies under a full
 * one does not show */
static unsigned needs(const sos_glass_t *g)
{
    if (g->mid >= 256 && g->lit >= 256) return 1u << LIT | (g->max ? 1u << FULL : 0u);
    if (g->mid >= 256) return 1u << MID | (g->lit ? 1u << LIT : 0u);
    return 1u << REST | (g->rest < 256 ? 1u << DARK : 0u) | (g->mid ? 1u << MID : 0u);
}

bool sos_lens_load(lv_obj_t *o, const sos_glass_t *show)
{
    lens_t *l = of(o);
    set_t *s = l->set;
    const unsigned want = show ? needs(show) : (1u << SOS_LENS_STATES) - 1u;
    int i = -1;
    for (int k = 0; k < SOS_LENS_STATES && i < 0; k++)
        if (want & ~(unsigned)s->tried & 1u << k_order[k]) i = k_order[k];
    if (i < 0) return false;
    s->tried |= (uint8_t)(1u << i);
    const size_t row = SOS_LENS_W * SOS_PX;
    uint8_t *all = lv_malloc(row * SOS_LENS_H);
    sos_pic_t p = sos_pic_new(KEEP_W, SOS_LENS_H, SOS_C_BACKGROUND);
    if (all && p.buf && s->decode && s->decode(s->ctx, sos_lens_jpeg[i].data, sos_lens_jpeg[i].size,
                                              SOS_LENS_W, SOS_LENS_H, all)) {
        /* outside the glass it is exactly the background, whatever the JPEG has there */
        for (int y = 0; y < SOS_LENS_H; y++) {
            int x = sos_lens_span[y][0], n = sos_lens_span[y][1] - x;
            memcpy(sos_pic_row(&p, y) + (x - KEEP_X) * SOS_PX, all + (size_t)y * row + (size_t)x * SOS_PX, (size_t)n * SOS_PX);
        }
        s->state[i] = p;
        p.buf = NULL;
    }
    sos_pic_free(&p);
    lv_free(all);
    return true;
}

bool sos_lens_ready(const lv_obj_t *o) { return of(o)->set->tried == (1u << SOS_LENS_STATES) - 1u; }

const sos_pic_t *sos_lens_picture(const lv_obj_t *o) { return &of(o)->pic; }

/* the nearest state that is there, below i */
static const sos_pic_t *state(const lens_t *l, int i)
{
    for (; i >= 0; i--)
        if (l->set->state[i].buf) return &l->set->state[i];
    return &l->set->state[REST];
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
    if (l->seen != l->set->tried) l->shown = false, l->half_t = 0;     /* it may look different now */
    if (l->shown && memcmp(&l->now, g, sizeof(*g)) == 0) return;
    l->seen = l->set->tried;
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
    if (u && t && t < 256 && !l->half.buf && sos_engine()) l->half = sos_pic_target(KEEP_W, SOS_LENS_H);
    if (u && (l->half.buf || t == 0 || t >= 256)) {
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
