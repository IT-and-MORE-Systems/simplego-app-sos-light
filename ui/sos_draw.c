/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_draw.h"

#include <string.h>

/* LVGL's inside, by path: its umbrella header needs the drivers of every
 * drawing unit of the build */
#include "src/draw/lv_draw_private.h"
#include "src/misc/lv_area_private.h"

/* lv_draw.c, as LVGL's own snapshot uses it */
void lv_draw_dispatch_wait_for_request(void);

/* ---- the buffer ------------------------------------------------------------ */

static bool pending(const lv_layer_t *l, const lv_area_t *a)
{
    for (const lv_draw_task_t *t = l->draw_task_head; t; t = t->next)
        if (t->state != LV_DRAW_TASK_STATE_FINISHED && t->state != LV_DRAW_TASK_STATE_FAILED &&
            lv_area_is_on(&t->_real_area, a)) return true;
    return false;
}

bool sos_fb_open(sos_fb_t *fb, lv_event_t *e)
{
    lv_layer_t *l = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(lv_event_get_target_obj(e), &a);
    if (!l || !lv_area_intersect(&fb->clip, &a, &l->_clip_area)) return false;
    if (!lv_draw_layer_alloc_buf(l)) return false;
    const lv_draw_buf_t *b = l->draw_buf;
    if (b->header.cf != LV_COLOR_FORMAT_RGB888) return false;
    lv_draw_dispatch();
    while (pending(l, &fb->clip)) {
        lv_draw_dispatch_wait_for_request();
        lv_draw_dispatch();
    }
    fb->all = lv_area_is_in(&l->_clip_area, &a, 0);
    fb->px = b->data;
    fb->stride = b->header.stride;
    fb->ox = l->buf_area.x1;
    fb->oy = l->buf_area.y1;
    return true;
}

/* An object with an opaque ground is what LVGL takes for one that covers its
 * place: it draws nothing under it. The ground itself is not drawn, `draw`
 * comes in its place. */
static void only_this(lv_event_t *e)
{
    lv_event_stop_processing(e);
}

void sos_covers(lv_obj_t *obj, lv_event_cb_t draw, void *ctx)
{
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(obj, draw, LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS, ctx);
    lv_obj_add_event_cb(obj, only_this, LV_EVENT_DRAW_MAIN | LV_EVENT_PREPROCESS, NULL);
}

/* ---- rows ----------------------------------------------------------------------

   Four pixels are three words: the loops take twelve bytes at a time, with
   the bytes of a word in two halves that are multiplied together. All rows
   begin on a word (the display's buffer, the pictures, and places in them
   that are a multiple of four pixels): a compiler that may not read a word
   from any address would otherwise read it byte by byte, which is four times
   as slow. What does not begin on a word goes byte by byte. */

#define EVEN    0x00FF00FFu
#define ODD     0xFF00FF00u
#define HALF    0x00800080u

#define ALIGNED(p)      (((uintptr_t)(p) & 3u) == 0)

static inline uint32_t rd(const uint8_t *p, int i)
{
    uint32_t v;
    memcpy(&v, (const uint8_t *)__builtin_assume_aligned(p, 4) + i * 4, 4);
    return v;
}

static inline void wr(uint8_t *p, int i, uint32_t v)
{
    memcpy((uint8_t *)__builtin_assume_aligned(p, 4) + i * 4, &v, 4);
}

/* a colour as the three words of four pixels */
static void words_of(uint32_t rgb, uint32_t w[3])
{
    uint32_t c = rgb & 0xFFFFFFu;       /* in memory blue, green, red: the word's low byte first */
    w[0] = c | c << 24;
    w[1] = c >> 8 | c << 16;
    w[2] = c >> 16 | c << 8;
}

void sos_px_fill(uint8_t *dst, uint32_t rgb, int32_t n)
{
    for (; n > 0 && !ALIGNED(dst); n--, dst += SOS_PX) {
        dst[0] = (uint8_t)rgb;
        dst[1] = (uint8_t)(rgb >> 8);
        dst[2] = (uint8_t)(rgb >> 16);
    }
    uint32_t w[3];
    words_of(rgb, w);
    for (; n >= 4; n -= 4, dst += 12) {
        wr(dst, 0, w[0]);
        wr(dst, 1, w[1]);
        wr(dst, 2, w[2]);
    }
    for (; n > 0; n--, dst += SOS_PX) {
        dst[0] = (uint8_t)rgb;
        dst[1] = (uint8_t)(rgb >> 8);
        dst[2] = (uint8_t)(rgb >> 16);
    }
}

static inline uint32_t mix2(uint32_t x, uint32_t y, unsigned u, unsigned t)
{
    uint32_t lo = ((x & EVEN) * u + (y & EVEN) * t + HALF) >> 8;
    uint32_t hi = ((x >> 8) & EVEN) * u + ((y >> 8) & EVEN) * t + HALF;
    return (lo & EVEN) | (hi & ODD);
}

void sos_px_mix(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b, unsigned t, int32_t n)
{
    if (t == 0 || t >= 256) {
        memcpy(dst, t ? b : a, (size_t)n * SOS_PX);
        return;
    }
    const unsigned u = 256u - t;
    if (ALIGNED(dst) && ALIGNED(a) && ALIGNED(b))
        for (; n >= 4; n -= 4, dst += 12, a += 12, b += 12) {
            uint32_t v0 = mix2(rd(a, 0), rd(b, 0), u, t);
            uint32_t v1 = mix2(rd(a, 1), rd(b, 1), u, t);
            uint32_t v2 = mix2(rd(a, 2), rd(b, 2), u, t);
            wr(dst, 0, v0);
            wr(dst, 1, v1);
            wr(dst, 2, v2);
        }
    for (int32_t k = 0; k < n * SOS_PX; k++) dst[k] = (uint8_t)((a[k] * u + b[k] * t + 128u) >> 8);
}

/* (x * u + a constant) / 256, the constant's halves with the rounding in them */
static inline uint32_t mixc(uint32_t x, unsigned u, uint32_t lo, uint32_t hi)
{
    return ((((x & EVEN) * u + lo) >> 8) & EVEN) | ((((x >> 8) & EVEN) * u + hi) & ODD);
}

void sos_px_fade(uint8_t *restrict dst, const uint8_t *a, uint32_t rgb, unsigned t, int32_t n)
{
    if (t == 0) {
        memcpy(dst, a, (size_t)n * SOS_PX);
        return;
    }
    if (t >= 256) {
        sos_px_fill(dst, rgb, n);
        return;
    }
    const unsigned u = 256u - t;
    uint32_t w[3], lo[3], hi[3];
    words_of(rgb, w);
    for (int i = 0; i < 3; i++) {
        lo[i] = (w[i] & EVEN) * t + HALF;
        hi[i] = ((w[i] >> 8) & EVEN) * t + HALF;
    }
    if (ALIGNED(dst) && ALIGNED(a))
        for (; n >= 4; n -= 4, dst += 12, a += 12) {
            uint32_t v0 = mixc(rd(a, 0), u, lo[0], hi[0]);
            uint32_t v1 = mixc(rd(a, 1), u, lo[1], hi[1]);
            uint32_t v2 = mixc(rd(a, 2), u, lo[2], hi[2]);
            wr(dst, 0, v0);
            wr(dst, 1, v1);
            wr(dst, 2, v2);
        }
    for (; n > 0; n--, dst += SOS_PX, a += SOS_PX)
        for (int k = 0; k < SOS_PX; k++)
            dst[k] = (uint8_t)((a[k] * u + ((rgb >> (8 * k)) & 0xFFu) * t + 128u) >> 8);
}

void sos_px_mix3(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b, const uint8_t *c,
                 unsigned wa, unsigned wb, unsigned wc, int32_t n)
{
    int32_t k = n * SOS_PX;
    if (ALIGNED(dst) && ALIGNED(a) && ALIGNED(b) && ALIGNED(c))
        for (; k >= 4; k -= 4, dst += 4, a += 4, b += 4, c += 4) {
            uint32_t x = rd(a, 0), y = rd(b, 0), z = rd(c, 0);
            uint32_t lo = ((x & EVEN) * wa + (y & EVEN) * wb + (z & EVEN) * wc + HALF) >> 8;
            uint32_t hi = ((x >> 8) & EVEN) * wa + ((y >> 8) & EVEN) * wb + ((z >> 8) & EVEN) * wc + HALF;
            wr(dst, 0, (lo & EVEN) | (hi & ODD));
        }
    for (; k > 0; k--, dst++, a++, b++, c++) *dst = (uint8_t)((*a * wa + *b * wb + *c * wc + 128u) >> 8);
}

static sos_tools_t s_tools;         /* what the host has */

void sos_px_mix2c(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b, uint32_t rgb,
                  unsigned wa, unsigned wc, int32_t n)
{
    if (s_tools.mix2c && s_tools.mix2c(dst, a, b, rgb, wa, wc, n)) return;
    const unsigned wb = 256u - wa - wc;
    uint32_t w[3], lo[3], hi[3];
    words_of(rgb, w);
    for (int i = 0; i < 3; i++) {
        lo[i] = (w[i] & EVEN) * wc + HALF;
        hi[i] = ((w[i] >> 8) & EVEN) * wc + HALF;
    }
    if (ALIGNED(dst) && ALIGNED(a) && ALIGNED(b))
        for (; n >= 4; n -= 4, dst += 12, a += 12, b += 12)
            for (int i = 0; i < 3; i++) {
                uint32_t x = rd(a, i), y = rd(b, i);
                wr(dst, i, ((((x & EVEN) * wa + (y & EVEN) * wb + lo[i]) >> 8) & EVEN) |
                           ((((x >> 8) & EVEN) * wa + ((y >> 8) & EVEN) * wb + hi[i]) & ODD));
            }
    for (; n > 0; n--, dst += SOS_PX, a += SOS_PX, b += SOS_PX)
        for (int k = 0; k < SOS_PX; k++)
            dst[k] = (uint8_t)((a[k] * wa + b[k] * wb + ((rgb >> (8 * k)) & 0xFFu) * wc + 128u) >> 8);
}

void sos_px_grow(uint8_t *restrict dst, const uint8_t *src, const uint16_t *at, const uint8_t *wa, const uint8_t *wb,
                 int32_t n)
{
    if (s_tools.grow && s_tools.grow(dst, src, at, wa, wb, n)) return;
    for (; n > 0; n--, dst += SOS_PX, at++, wa += SOS_PX, wb += SOS_PX) {
        const uint8_t *p = src + *at;
        const unsigned u = *wa, f = *wb;
        const uint32_t rb = ((uint32_t)p[0] | (uint32_t)p[2] << 16) * u + ((uint32_t)p[3] | (uint32_t)p[5] << 16) * f + HALF;
        dst[0] = (uint8_t)(rb >> 8);
        dst[1] = (uint8_t)((p[1] * u + p[4] * f + 128u) >> 8);
        dst[2] = (uint8_t)(rb >> 24);
    }
}

/* ---- pictures ------------------------------------------------------------------ */

void sos_pic_fill(const sos_pic_t *p, uint32_t rgb)
{
    /* also the rows below it that only the engine needs: LVGL shows the whole buffer */
    for (int32_t y = 0; p->buf && y < (int32_t)p->buf->header.h; y++) sos_px_fill(sos_pic_row(p, y), rgb, p->w);
}

sos_pic_t sos_pic_new(int32_t w, int32_t h, uint32_t rgb)
{
    const sos_pic_t p = { lv_draw_buf_create((uint32_t)w, (uint32_t)h, LV_COLOR_FORMAT_RGB888, LV_STRIDE_AUTO), w, h };
    sos_pic_fill(&p, rgb);
    return p;
}

sos_pic_t sos_pic_target(int32_t w, int32_t h)
{
    int32_t rows = h;
    while ((rows * w * SOS_PX) % 128) rows++;
    return (sos_pic_t){ lv_draw_buf_create((uint32_t)w, (uint32_t)rows, LV_COLOR_FORMAT_RGB888, LV_STRIDE_AUTO), w, h };
}

sos_pic_t sos_pic_of(lv_obj_t *obj)
{
    lv_obj_update_layout(obj);
    sos_pic_t p = { lv_snapshot_take(obj, LV_COLOR_FORMAT_RGB888), 0, 0 };
    if (p.buf) {
        p.w = (int32_t)p.buf->header.w;
        p.h = (int32_t)p.buf->header.h;
    }
    return p;
}

void sos_pic_free(sos_pic_t *p)
{
    if (p->buf) lv_draw_buf_destroy(p->buf);
    p->buf = NULL;
}

void sos_pic_wipe(sos_pic_t *p)
{
    if (p->buf) memset(p->buf->data, 0, (size_t)p->buf->header.h * p->buf->header.stride);
    sos_pic_free(p);
}

/* ---- the engine ------------------------------------------------------------------ */

void sos_tools_set(const sos_tools_t *tools) { s_tools = tools ? *tools : (sos_tools_t){ 0 }; }

void *sos_fast_alloc(size_t n) { return s_tools.fast ? s_tools.fast(s_tools.ctx, NULL, n) : NULL; }
void sos_fast_free(void *p) { if (p) (void)s_tools.fast(s_tools.ctx, p, 0); }

bool sos_engine(void) { return s_tools.engine != NULL; }
bool sos_do(const sos_job_t *job) { return s_tools.engine && s_tools.engine(s_tools.ctx, job); }
void sos_wait(void) { if (s_tools.engine) (void)s_tools.engine(s_tools.ctx, NULL); }
