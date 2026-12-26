/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Pixels by hand, for what has to move at the display's rate: rows of
 * RGB888 (in memory blue, green, red) mixed four bytes at a time, and the
 * way to draw them straight into the buffer LVGL is drawing.
 */
#ifndef SOS_DRAW_H
#define SOS_DRAW_H

#include "lvgl.h"

#define SOS_PX      3                       /* bytes of one pixel */

/* The buffer a draw event draws into. px is the byte of the screen's pixel
 * (x, y) at px + (y - oy) * stride + (x - ox) * SOS_PX; clip is what may be
 * drawn, inside the object. */
typedef struct {
    uint8_t *px;
    uint32_t stride;
    int32_t  ox, oy;
    lv_area_t clip;
    bool     all;                           /* clip is all that is drawn in this pass */
} sos_fb_t;

/* In a LV_EVENT_DRAW_MAIN of an object that covers its whole area: waits
 * until nothing below it is drawn there any more. False: nothing to draw. */
bool sos_fb_open(sos_fb_t *fb, lv_event_t *e);
static inline uint8_t *sos_fb_at(const sos_fb_t *fb, int32_t x, int32_t y)
{
    return fb->px + (uint32_t)(y - fb->oy) * fb->stride + (uint32_t)(x - fb->ox) * SOS_PX;
}

/* An object of the App that covers its area with pixels of its own */
void sos_covers(lv_obj_t *obj, lv_event_cb_t draw, void *ctx);

/* n pixels of one colour (0xRRGGBB) */
void sos_px_fill(uint8_t *dst, uint32_t rgb, int32_t n);
/* The next ones are fast where dst and what is read begin on a word: rows of
 * the display and of the pictures from every fourth pixel on. dst is another
 * place than what is read. */
/* dst = a + (b - a) * t / 256, n pixels */
void sos_px_mix(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b, unsigned t, int32_t n);
/* dst = a + (rgb - a) * t / 256 */
void sos_px_fade(uint8_t *restrict dst, const uint8_t *a, uint32_t rgb, unsigned t, int32_t n);
/* dst = (a * wa + b * wb + c * wc) / 256, the weights are 256 together */
void sos_px_mix3(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b, const uint8_t *c,
                 unsigned wa, unsigned wb, unsigned wc, int32_t n);
/* dst = (a * wa + b * (256 - wa - wc) + rgb * wc) / 256 */
void sos_px_mix2c(uint8_t *restrict dst, const uint8_t *a, const uint8_t *b, uint32_t rgb,
                  unsigned wa, unsigned wc, int32_t n);
/* n pixels, each from two that follow each other in src: the first at the
 * byte at[i], its weight in wa, the second one's in wb (three bytes for a
 * pixel, together 256). Up to four bytes behind the second one are read. */
void sos_px_grow(uint8_t *restrict dst, const uint8_t *src, const uint16_t *at, const uint8_t *wa, const uint8_t *wb,
                 int32_t n);

/* one pixel as 0xRRGGBB: a + (b - a) * t / 256 */
static inline uint32_t sos_rgb_mix(uint32_t a, uint32_t b, unsigned t)
{
    uint32_t rb = ((a & 0xFF00FFu) * (256u - t) + (b & 0xFF00FFu) * t + 0x800080u) >> 8;
    uint32_t g = ((a & 0x00FF00u) * (256u - t) + (b & 0x00FF00u) * t + 0x008000u) >> 8;
    return (rb & 0xFF00FFu) | (g & 0x00FF00u);
}

/* a picture of the App in memory: RGB888, opaque */
typedef struct {
    lv_draw_buf_t *buf;
    int32_t w, h;
} sos_pic_t;
/* a new picture, or the object drawn as one; buf NULL: no memory */
sos_pic_t sos_pic_new(int32_t w, int32_t h, uint32_t rgb);
sos_pic_t sos_pic_of(lv_obj_t *obj);
/* one the pixel engine can write to: with a few rows more below it, so that
 * its size is a multiple of 128 bytes. There is nothing in it yet */
sos_pic_t sos_pic_target(int32_t w, int32_t h);
void sos_pic_fill(const sos_pic_t *p, uint32_t rgb);
void sos_pic_free(sos_pic_t *p);
/* the same for one that shows what the user wrote: it is overwritten first */
void sos_pic_wipe(sos_pic_t *p);
static inline uint8_t *sos_pic_row(const sos_pic_t *p, int32_t y)
{
    return p->buf->data + (uint32_t)y * p->buf->header.stride;
}

/* ---- the host's pixel engine ---- */

/* A part of a picture into a buffer whose rows follow each other without a
 * gap; over it, mix of 256, the same part of another picture of its size, or
 * a colour. from NULL: the place in the colour. */
typedef struct {
    const sos_pic_t *from;
    int x, y, w, h;
    const sos_pic_t *over;
    uint32_t colour;
    unsigned mix;
    int scale16;                    /* 0: as it is; else larger, in 1/16, without mix */
    uint8_t *to;
    int to_w, to_h, to_x, to_y;
    bool alone;                     /* nothing else draws in the rows beside it now */
    bool later;                     /* do not wait, sos_wait() does */
} sos_job_t;
/* job NULL: wait for those put off; false: not done */
typedef bool (*sos_engine_t)(void *ctx, const sos_job_t *job);

/* What a host has to make this fast; each may be NULL: there is none. */
typedef struct {
    void *ctx;
    sos_engine_t engine;
    /* some KB of the processor's own fast RAM for a while, and back (n 0) */
    void *(*fast)(void *ctx, void *p, size_t n);
    /* sos_px_mix2c() and sos_px_grow() by a processor that takes many bytes
     * at a time. False: not for these places, or not for this many. */
    bool (*mix2c)(uint8_t *dst, const uint8_t *a, const uint8_t *b, uint32_t rgb, unsigned wa, unsigned wc, int32_t n);
    bool (*grow)(uint8_t *dst, const uint8_t *src, const uint16_t *at, const uint8_t *wa, const uint8_t *wb, int32_t n);
} sos_tools_t;
void sos_tools_set(const sos_tools_t *tools);       /* NULL: none of them */
void *sos_fast_alloc(size_t n);
void sos_fast_free(void *p);
bool sos_engine(void);
bool sos_do(const sos_job_t *job);
void sos_wait(void);

#endif
