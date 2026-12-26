/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_row.h"

#include <math.h>
#include <string.h>

#include "src/misc/cache/instance/lv_image_cache.h"

#include "sos_theme.h"

/* the film's sizes, for a glass of 138 */
#define DOT             10
#define DASH            34
#define GAP_DOTS        11      /* dot to dot */
#define GAP_DASHES      16
#define GAP_MIXED       19
/* a text: gaps inside a letter, between letters, between words in one row */
#define GAP_MARK        11
#define GAP_LETTER      30
#define GAP_WORD        58
#define PITCH           26
#define TEXT_W          420
#define TEXT_H          170     /* of rows of 30 */
#define SCALE_STEP      8
#define SCALE_LAST      36      /* a word a row down to this size, then several in one */
#define SCALE_MIN       20

#define GLOW_COLOUR     0xFFFCE1u
#define GLOW_SIGMA      5.5f    /* CSS: 0 0 11px 4px, half transparent */
#define GLOW_SPREAD     4
#define GLOW_OPA        0.50f
#define RIM_OPA         0.45f   /* CSS: 0 0 0 1px */

typedef struct { int16_t x, y, w, h; } mark_t;
typedef struct { uint8_t *a; int w, h; } mask_t;    /* the soft light of a dot or a dash */

typedef struct {
    sos_pic_t pic;
    uint8_t *core, *glow;       /* coverage of the marks, their soft light together; w x h */
    mark_t   m[SOS_MARKS_MAX];
    int      n, rows, scale, widest;
    mask_t   one[2];            /* dot, dash */
    sos_lamp_view_t now;
    bool     shown;
} row_t;

static row_t *of(const lv_obj_t *o) { return lv_obj_get_user_data((lv_obj_t *)o); }

static void delete_cb(lv_event_t *e)
{
    row_t *r = of(lv_event_get_target_obj(e));
    const size_t n = (size_t)(r->pic.w * r->pic.h);
    lv_image_cache_drop(r->pic.buf);
    /* it may be what the user wrote: overwritten where it stands */
    sos_pic_wipe(&r->pic);
    if (r->core) memset(r->core, 0, n);
    if (r->glow) memset(r->glow, 0, n);
    memset(r->m, 0, sizeof(r->m));
    lv_free(r->core);
    lv_free(r->glow);
    lv_free(r->one[0].a);
    lv_free(r->one[1].a);
    lv_free(r);
}

lv_obj_t *sos_row_create(lv_obj_t *parent, int32_t w, int32_t h)
{
    lv_obj_t *o = lv_image_create(parent);
    row_t *r = lv_malloc_zeroed(sizeof(*r));
    r->pic = sos_pic_new(w, h, SOS_C_BACKGROUND);
    r->core = lv_malloc_zeroed((size_t)(w * h));
    r->glow = lv_malloc_zeroed((size_t)(w * h));
    r->scale = 100;
    lv_obj_set_user_data(o, r);
    lv_obj_add_event_cb(o, delete_cb, LV_EVENT_DELETE, NULL);
    lv_obj_set_clickable(o, false);
    if (r->pic.buf) lv_image_set_src(o, r->pic.buf);
    return o;
}

/* ---- shapes ------------------------------------------------------------------ */

/* how much of the pixel at (px, py) lies in a bar with round ends, w x h at
 * (0, 0), made larger by grow on every side */
static float bar(float px, float py, float w, float h, float grow)
{
    float rad = h * 0.5f, x = px;
    if (x < rad) x = rad;
    if (x > w - rad) x = w - rad;
    float d = rad + grow - hypotf(px - x, py - rad) + 0.5f;
    return d < 0.0f ? 0.0f : d > 1.0f ? 1.0f : d;
}

/* The light around one mark as CSS draws "0 0 0 1px" at .45 over "0 0 11px
 * 4px" at .5: a bar 4 larger, softened by a Gaussian of half the blur, and
 * outside the mark only. */
static void mask_make(mask_t *k, int w, int h)
{
    enum { LONG = 64 };                 /* from here on the middle of a bar is all the same */
    if (w > LONG) {
        mask_make(k, LONG, h);
        const mask_t s = *k;
        const int more = w - LONG, half = s.w / 2;
        k->w = s.w + more;
        k->a = s.a ? lv_malloc((size_t)(k->w * k->h)) : NULL;
        for (int y = 0; k->a && y < k->h; y++) {
            const uint8_t *a = s.a + y * s.w;
            uint8_t *d = k->a + y * k->w;
            memcpy(d, a, (size_t)half);
            memset(d + half, a[half], (size_t)more);
            memcpy(d + half + more, a + half, (size_t)(s.w - half));
        }
        lv_free(s.a);
        return;
    }
    lv_free(k->a);
    k->w = w + 2 * SOS_ROW_GLOW;
    k->h = h + 2 * SOS_ROW_GLOW;
    k->a = lv_malloc((size_t)(k->w * k->h));
    float *f = lv_malloc((size_t)(k->w * k->h) * sizeof(float)), *line = lv_malloc((size_t)k->w * sizeof(float));
    if (!k->a || !f || !line) {
        lv_free(k->a);
        lv_free(f);
        lv_free(line);
        k->a = NULL;
        return;
    }
    float g[SOS_ROW_GLOW + 1], sum = 0.0f;
    for (int i = 0; i <= SOS_ROW_GLOW; i++) {
        g[i] = expf(-(float)(i * i) / (2.0f * GLOW_SIGMA * GLOW_SIGMA));
        sum += i ? 2.0f * g[i] : g[i];
    }
    for (int i = 0; i <= SOS_ROW_GLOW; i++) g[i] /= sum;
    /* across, then down */
    for (int y = 0; y < k->h; y++) {
        for (int x = 0; x < k->w; x++)
            line[x] = bar((float)(x - SOS_ROW_GLOW) + 0.5f, (float)(y - SOS_ROW_GLOW) + 0.5f, (float)w, (float)h,
                          (float)GLOW_SPREAD);
        for (int x = 0; x < k->w; x++) {
            float s = line[x] * g[0];
            for (int i = 1; i <= SOS_ROW_GLOW; i++) {
                if (x - i >= 0) s += line[x - i] * g[i];
                if (x + i < k->w) s += line[x + i] * g[i];
            }
            f[y * k->w + x] = s;
        }
    }
    for (int x = 0; x < k->w; x++)
        for (int y = 0; y < k->h; y++) {
            float s = f[y * k->w + x] * g[0];
            for (int i = 1; i <= SOS_ROW_GLOW; i++) {
                if (y - i >= 0) s += f[(y - i) * k->w + x] * g[i];
                if (y + i < k->h) s += f[(y + i) * k->w + x] * g[i];
            }
            float px = (float)(x - SOS_ROW_GLOW) + 0.5f, py = (float)(y - SOS_ROW_GLOW) + 0.5f;
            float rim = bar(px, py, (float)w, (float)h, 1.0f) * RIM_OPA;
            float a = rim + (1.0f - rim) * s * GLOW_OPA;
            k->a[y * k->w + x] = (uint8_t)(a * (1.0f - bar(px, py, (float)w, (float)h, 0.0f)) * 255.0f + 0.5f);
        }
    lv_free(f);
    lv_free(line);
}

/* the marks into the two masks */
static void masks(row_t *r)
{
    int W = r->pic.w, H = r->pic.h, dot = 0, dash = 0, h = 0;
    if (!r->core || !r->glow) return;
    memset(r->core, 0, (size_t)(W * H));
    memset(r->glow, 0, (size_t)(W * H));
    for (int i = 0; i < r->n; i++) {
        h = r->m[i].h;
        if (r->m[i].w > h * 2) dash = r->m[i].w;
        else dot = r->m[i].w;
    }
    if (dot) mask_make(&r->one[0], dot, h);
    if (dash) mask_make(&r->one[1], dash, h);
    for (int i = 0; i < r->n; i++) {
        const mark_t *m = &r->m[i];
        for (int y = 0; y < m->h; y++)
            for (int x = 0; x < m->w; x++)
                r->core[(m->y + y) * W + m->x + x] =
                    (uint8_t)(bar((float)x + 0.5f, (float)y + 0.5f, (float)m->w, (float)m->h, 0.0f) * 255.0f + 0.5f);
        const mask_t *k = &r->one[m->w > m->h * 2];
        if (!k->a) continue;
        for (int y = 0; y < k->h; y++) {
            int dy = m->y - SOS_ROW_GLOW + y;
            if (dy < 0 || dy >= H) continue;
            for (int x = 0; x < k->w; x++) {
                int dx = m->x - SOS_ROW_GLOW + x;
                if (dx < 0 || dx >= W) continue;
                uint8_t *g = &r->glow[dy * W + dx];
                *g = (uint8_t)(*g + (255 - *g) * k->a[y * k->w + x] / 255);
            }
        }
    }
}

/* ---- where the marks are -------------------------------------------------------- */

void sos_row_set_sos(lv_obj_t *o)
{
    static const uint8_t u[9] = { 1, 1, 1, 3, 3, 3, 1, 1, 1 };
    row_t *r = of(o);
    int x = (r->pic.w - 276) / 2, y = (r->pic.h - DOT) / 2;
    for (int i = 0; i < 9; i++) {
        if (i) x += u[i] != u[i - 1] ? GAP_MIXED : u[i] == 1 ? GAP_DOTS : GAP_DASHES;
        int w = u[i] == 1 ? DOT : DASH;
        r->m[i] = (mark_t){ (int16_t)x, (int16_t)y, (int16_t)w, DOT };
        x += w;
    }
    r->n = 9;
    r->rows = 1;
    r->widest = 276;
    masks(r);
    r->shown = false;
}

void sos_row_set_light(lv_obj_t *o)
{
    row_t *r = of(o);
    r->m[0] = (mark_t){ (int16_t)((r->pic.w - 276) / 2), (int16_t)((r->pic.h - DOT) / 2), 276, DOT };
    r->n = r->rows = 1;
    r->widest = 276;
    masks(r);
    r->shown = false;
}

typedef struct {
    uint8_t  units;
    uint8_t  gap;           /* before it, in units: 0 the first, 1, 3 a letter, 7 a word */
} el_t;

#define ROWS_MAX    40
typedef struct {
    float   x[SOS_MARKS_MAX];
    uint8_t row[SOS_MARKS_MAX];
    float   w[ROWS_MAX];
    int     rows;
    bool    wrapped;        /* a word took more than one row, or shares one */
} lay_t;

static float mark_w(const el_t *e, float k) { return (e->units == 1 ? DOT : DASH) * k; }

/* the width of the letter that begins at i, and of the word */
static float run_w(const el_t *e, int n, int i, float k, bool word)
{
    float w = mark_w(&e[i], k);
    for (i++; i < n && e[i].gap < (word ? SOS_GAP_WORD_UNITS : SOS_GAP_LETTER_UNITS); i++)
        w += (e[i].gap == 1 ? GAP_MARK : GAP_LETTER) * k + mark_w(&e[i], k);
    return w;
}

/* share: words go on in the row while there is room; else each word begins a
 * row. A word wider than a row goes on in the next one, letter by letter. */
static void lay(lay_t *l, const el_t *e, int n, float k, bool share)
{
    float x = 0.0f;
    int row = 0;
    memset(l->w, 0, sizeof(l->w));
    l->wrapped = false;
    for (int i = 0; i < n; i++) {
        float gap = (e[i].gap >= SOS_GAP_WORD_UNITS ? GAP_WORD : e[i].gap >= SOS_GAP_LETTER_UNITS ? GAP_LETTER
                     : GAP_MARK) * k;
        if (i == 0) {
            gap = 0.0f;
        } else if (e[i].gap >= SOS_GAP_LETTER_UNITS) {
            bool word = e[i].gap >= SOS_GAP_WORD_UNITS;
            bool fits = x + gap + run_w(e, n, i, k, word) <= TEXT_W;
            if (word && !fits && share && run_w(e, n, i, k, true) > TEXT_W)     /* it will not fit in any row */
                fits = x + gap + run_w(e, n, i, k, false) <= TEXT_W;
            if (word ? !share || !fits : !fits) {
                if (!word) l->wrapped = true;
                if (row < ROWS_MAX - 1) row++;
                x = 0.0f;
                gap = 0.0f;
            }
        }
        x += gap;
        l->x[i] = x;
        l->row[i] = (uint8_t)row;
        x += mark_w(&e[i], k);
        if (x > l->w[row]) l->w[row] = x;
    }
    l->rows = n ? row + 1 : 0;
}

static int rnd(float v) { return (int)floorf(v + 0.5f); }

void sos_row_set_text(lv_obj_t *o, const sos_seq_t *q)
{
    row_t *r = of(o);
    lay_t *l = lv_malloc(sizeof(*l));
    el_t *e = lv_malloc(SOS_MARKS_MAX * sizeof(*e));
    r->n = r->rows = r->widest = 0;
    r->scale = 100;
    int n = 0;
    unsigned gap = 0;
    if (l && e && q)
        for (unsigned i = 0; i < q->n && n < SOS_MARKS_MAX; i++) {
            unsigned u = SOS_SEG_UNITS(q->seg[i]);
            if (SOS_SEG_IS_ON(q->seg[i])) e[n++] = (el_t){ (uint8_t)u, (uint8_t)(n ? gap : 0) };
            else gap = u;
        }
    if (n) {
        int s;
        bool done = false;
        for (s = 100; s >= SCALE_LAST; s -= SCALE_STEP) {
            lay(l, e, n, (float)s / 100.0f, false);
            done = !l->wrapped && l->rows * 30 * s <= TEXT_H * 100;
            if (done) break;
        }
        if (!done)
            for (s = 100; s > SCALE_MIN; s -= 4) {      /* a long text: several words in a row */
                lay(l, e, n, (float)s / 100.0f, true);
                if (l->rows * 30 * s <= TEXT_H * 100) break;
            }
        float k = (float)s / 100.0f;
        int h = rnd(DOT * k), cx = r->pic.w / 2, cy = r->pic.h / 2;
        for (int i = 0; i < n; i++) {
            float x = (float)cx - l->w[l->row[i]] * 0.5f + l->x[i];
            float y = (float)cy + ((float)l->row[i] - (float)(l->rows - 1) * 0.5f) * PITCH * k - DOT * k * 0.5f;
            int x0 = rnd(x), w = e[i].units == 1 ? h : rnd(DASH * k);
            r->m[i] = (mark_t){ (int16_t)x0, (int16_t)rnd(y), (int16_t)w, (int16_t)h };
        }
        r->n = n;
        r->rows = l->rows;
        r->scale = s;
        for (int i = 0; i < l->rows; i++)
            if (rnd(l->w[i]) > r->widest) r->widest = rnd(l->w[i]);
    }
    if (l) memset(l, 0, sizeof(*l));
    if (e) memset(e, 0, SOS_MARKS_MAX * sizeof(*e));
    lv_free(l);
    lv_free(e);
    masks(r);
    r->shown = false;
}

/* ---- mixing ------------------------------------------------------------------------ */

static inline void put(uint8_t *d, uint32_t c)
{
    d[0] = (uint8_t)c;
    d[1] = (uint8_t)(c >> 8);
    d[2] = (uint8_t)(c >> 16);
}

static inline unsigned part(unsigned v) { return v + (v >> 7); }        /* 0..255 to 0..256 */

/* the picture inside [x1, x2) x [y1, y2), without the lit one */
static void mix(row_t *r, int x1, int y1, int x2, int y2, uint32_t colour, unsigned glow)
{
    int W = r->pic.w;
    for (int y = y1; y < y2; y++) {
        const uint8_t *c = r->core + y * W, *g = r->glow + y * W;
        uint8_t *d = sos_pic_row(&r->pic, y);
        for (int x = x1; x < x2; x++) {
            uint32_t v = SOS_C_BACKGROUND;
            if (glow && g[x]) v = sos_rgb_mix(v, GLOW_COLOUR, part(g[x]) * glow >> 8);
            if (c[x]) v = sos_rgb_mix(v, colour, part(c[x]));
            put(d + x * SOS_PX, v);
        }
    }
}

/* one lit mark with its light over what is there */
static void light(row_t *r, int i, uint32_t colour, unsigned glow)
{
    const mark_t *m = &r->m[i];
    const mask_t *k = &r->one[m->w > m->h * 2];
    int W = r->pic.w, H = r->pic.h;
    for (int y = 0; k->a && y < k->h; y++) {
        int dy = m->y - SOS_ROW_GLOW + y;
        if (dy < 0 || dy >= H) continue;
        uint8_t *d = sos_pic_row(&r->pic, dy);
        for (int x = 0; x < k->w; x++) {
            int dx = m->x - SOS_ROW_GLOW + x;
            unsigned a = part(k->a[y * k->w + x]) * glow >> 8;
            if (!a || dx < 0 || dx >= W) continue;
            uint8_t *p = d + dx * SOS_PX;
            put(p, sos_rgb_mix((uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16, GLOW_COLOUR, a));
        }
    }
    for (int y = m->y; y < m->y + m->h; y++) {
        uint8_t *d = sos_pic_row(&r->pic, y);
        for (int x = m->x; x < m->x + m->w; x++) {
            unsigned c = r->core[y * W + x];
            if (!c) continue;
            uint8_t *p = d + x * SOS_PX;
            /* over the background, not over the dim mark: its edge stays clean */
            uint32_t under = glow ? sos_rgb_mix(SOS_C_BACKGROUND, GLOW_COLOUR, 128u * glow >> 8) : SOS_C_BACKGROUND;
            put(p, sos_rgb_mix(under, colour, part(c)));
        }
    }
}

/* the part of the picture that mark i and its light can touch */
static bool around(const row_t *r, int i, int *x1, int *y1, int *x2, int *y2)
{
    if (i < 0 || i >= r->n) return false;
    const mark_t *m = &r->m[i];
    *x1 = LV_MAX(m->x - SOS_ROW_GLOW, 0);
    *y1 = LV_MAX(m->y - SOS_ROW_GLOW, 0);
    *x2 = LV_MIN(m->x + m->w + SOS_ROW_GLOW, r->pic.w);
    *y2 = LV_MIN(m->y + m->h + SOS_ROW_GLOW, r->pic.h);
    return true;
}

static void dirty(lv_obj_t *o, int x1, int y1, int x2, int y2)
{
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    a = (lv_area_t){ a.x1 + x1, a.y1 + y1, a.x1 + x2 - 1, a.y1 + y2 - 1 };
    lv_obj_invalidate_area(o, &a);
}

void sos_row_set(lv_obj_t *o, const sos_lamp_view_t *v)
{
    row_t *r = of(o);
    if (!r->pic.buf || !r->core || !r->glow) return;
    if (r->shown && r->now.row == v->row && r->now.row_glow == v->row_glow && r->now.lit == v->lit &&
        r->now.lit_colour == v->lit_colour && r->now.lit_glow == v->lit_glow) return;
    int x1, y1, x2, y2;
    if (!r->shown) {
        mix(r, 0, 0, r->pic.w, r->pic.h, v->row, v->row_glow);
        lv_obj_invalidate(o);
    } else if (r->now.row != v->row || r->now.row_glow != v->row_glow) {
        /* the marks alone; with their soft light where it is or was. The rest
         * of a text's picture is large and does not change */
        const bool wide = v->row_glow || r->now.row_glow;
        const bool lit = around(r, r->now.lit, &x1, &y1, &x2, &y2);
        if (lit && !wide) mix(r, x1, y1, x2, y2, v->row, 0);
        int l = r->pic.w, t = r->pic.h, e = 0, b = 0;
        for (int i = 0; around(r, i, &x1, &y1, &x2, &y2); i++) {
            const mark_t *m = &r->m[i];
            if (!wide) mix(r, m->x, m->y, m->x + m->w, m->y + m->h, v->row, 0);
            l = LV_MIN(l, x1), t = LV_MIN(t, y1), e = LV_MAX(e, x2), b = LV_MAX(b, y2);
        }
        if (wide) mix(r, l, t, e, b, v->row, v->row_glow);
        if (e > l) dirty(o, l, t, e, b);
    } else if (around(r, r->now.lit, &x1, &y1, &x2, &y2)) {     /* the one that was lit */
        mix(r, x1, y1, x2, y2, v->row, v->row_glow);
        dirty(o, x1, y1, x2, y2);
    }
    if (around(r, v->lit, &x1, &y1, &x2, &y2)) {
        if (v->lit != r->now.lit) dirty(o, x1, y1, x2, y2);
        light(r, v->lit, v->lit_colour, v->lit_glow);
    }
    r->now = *v;
    r->shown = true;
}

void sos_row_over(const lv_obj_t *o, uint8_t *dst, int y, int x, unsigned opa)
{
    const row_t *r = of(o);
    if (!r->pic.buf || !r->core || !r->glow || y < 0 || y >= r->pic.h) return;
    const int a = LV_MAX(0, -x), b = LV_MIN(r->pic.w, SOS_SCREEN_W - x);
    if (a >= b) return;
    uint8_t *d = dst + (x + a) * SOS_PX;
    if (opa >= 256) {
        memcpy(d, sos_pic_row(&r->pic, y) + a * SOS_PX, (size_t)(b - a) * SOS_PX);
        return;
    }
    const uint8_t *c = r->core + y * r->pic.w, *g = r->glow + y * r->pic.w;
    const unsigned glow = r->now.row_glow * opa >> 8;
    for (int i = a; i < b; i++, d += SOS_PX) {
        const unsigned s = part(g[i]) * glow >> 8;
        if (!c[i] && !s) continue;
        uint32_t v = (uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16;
        if (s) v = sos_rgb_mix(v, GLOW_COLOUR, s);
        if (c[i]) v = sos_rgb_mix(v, r->now.row, part(c[i]) * opa >> 8);
        put(d, v);
    }
}

const sos_pic_t *sos_row_picture(const lv_obj_t *o) { return &of(o)->pic; }
int sos_row_count(const lv_obj_t *o) { return of(o)->rows; }
int sos_row_scale(const lv_obj_t *o) { return of(o)->scale; }
int sos_row_widest(const lv_obj_t *o) { return of(o)->widest; }
