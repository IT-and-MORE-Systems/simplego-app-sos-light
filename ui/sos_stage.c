/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The page as pictures. When the whole screen moves (the page parts for the
 * signal, comes back after it, or goes dark behind a panel) its labels and
 * lines are not drawn again in every frame: its parts are taken as pictures
 * once, and each frame is put together from them, straight into the
 * display's buffer: by the host's pixel engine where there is one (the
 * whole frame in a few jobs), else row by row.
 */
#include "sos_ui_priv.h"

#include <math.h>
#include <string.h>

#define HEAD_AWAY   130     /* the head goes up by this, */
#define LOW_AWAY    270     /* what is below the lens goes down by this */
#define GROW_TO     9216    /* 9 times, in 1/1024 */
#define BACK_FROM   2458    /* 2.4 times */
#define CY_AWAY     130     /* the lens' centre on its way to the screen's */
#define W           SOS_SCREEN_W
#define CARD_X1     SOS_PANEL_X                         /* a panel's sides, */
#define CARD_X2     (SOS_PANEL_X + SOS_PANEL_W)
#define CARD_ROUND  22                                  /* and its round corners */
#define STRIP_ROWS  16
#define ASIDE_ROWS  32      /* of the other parts for each strip: about as long as a strip takes */
#define STRETCH_FROM 1331   /* the engine's scale has steps of 1/16: from 1.3 on, where the lens is fast */

static struct {
    lv_obj_t *obj;
    sos_stage_src_t src;
    lv_obj_t *lens, *row;           /* of the section that is taken */
    bool text;                      /* it is Custom Morse */
    sos_pic_t head, low, mid;       /* mid: Custom Morse, or the section beside the flashlight */
    bool mid_text;                  /* it shows what the user wrote */
    /* this frame */
    int head_y, low_y;              /* where the two parts are */
    int scale;                      /* the lens, 1/1024 */
    int cx, cy;                     /* its centre, from the middle of the screen, and from its top */
    unsigned hold;                  /* "Hold GO ..." in the low part, 0..256 */
    unsigned lens_opa, row_opa, mid_opa;    /* 0..256 */
    uint32_t fade_rgb;              /* over everything */
    unsigned fade;
    int32_t card_y1, card_y2;       /* a panel covers the middle of these rows */
    sos_pic_t card;                 /* the panel while it moves, on black */
    int32_t card_y, card_h;
    int32_t card_cut;               /* the rows for which card_h has no room are left out above this one */
    uint8_t *ground;                /* a row of the background with the fade over it */
    /* the part of each row of a picture that is not the background */
    uint16_t (*head_x)[2], (*low_x)[2], (*mid_x)[2];
    /* with an engine: the whole frame is put together when its first part is
     * drawn, the other parts find it done */
    bool whole, done;
    bool way;                       /* the next ones were asked for */
    sos_pic_t work;                 /* the lens with the light over it, before it is made larger */
    sos_pic_t strip[2];             /* a few rows in fast RAM each */
    lv_draw_buf_t strip_buf[2];
    void *strip_px;
    /* the lens at this scale: where each pixel comes from and how much it has
     * of the two pixels there, and two of its rows across the screen */
    uint16_t *xi;
    uint8_t *wa, *wb;
    uint8_t *line[2];
    int line_y[2];
    int from[2], to[2];             /* the part of a line that is not the background */
    int32_t step;                   /* source pixels a screen pixel, 1/65536 */
} S;

/* ---- the lens, larger ------------------------------------------------------- */

static bool grow_ready(void)
{
    if (S.xi) return true;
    /* the rows begin on a multiple of 16 bytes and are as long */
    enum { ROW = W * SOS_PX };
    uint8_t *m = lv_malloc(W * 2 + 5 * ROW + 15);
    if (!m) return false;
    S.xi = (uint16_t *)m;
    m = (uint8_t *)(((uintptr_t)(m + W * 2) + 15) & ~(uintptr_t)15);
    S.wa = m;
    S.wb = m + ROW;
    S.line[0] = m + 2 * ROW;
    S.line[1] = m + 3 * ROW;
    S.ground = m + 4 * ROW;
    return true;
}

static void grow_setup(void)
{
    S.step = (int32_t)(65536LL * 1024 / S.scale);
    S.line_y[0] = S.line_y[1] = -2;         /* -1 is the row above the lens */
    /* the middles of the pixels: (x + .5 - 240 - cx) / scale + 240 - .5;
     * beside the lens its first and last pixels, that are the background */
    int32_t sx = (int32_t)((1 - W - 2 * S.cx) * (int64_t)S.step / 2) + ((SOS_LENS_W - 1) << 15);
    for (int x = 0; x < W; x++, sx += S.step) {
        const int f = LV_MAX((sx >> 8) & 0xFF, 1);      /* 1 to 255: a weight is a byte */
        S.xi[x] = (uint16_t)(LV_CLAMP(0, sx >> 16, SOS_LENS_W - 4) * SOS_PX);
        memset(S.wa + x * SOS_PX, 256 - f, SOS_PX);
        memset(S.wb + x * SOS_PX, f, SOS_PX);
    }
}

/* Row y of the lens across the screen, in line y & 1: only its part that is
 * not the background, from[] to to[], multiples of 16 (whole blocks for a
 * processor that takes many bytes at a time). */
static const uint8_t *grown(int y)
{
    int k = y & 1;
    uint8_t *d = S.line[k];
    if (S.line_y[k] == y) return d;
    S.line_y[k] = y;
    S.from[k] = W;
    S.to[k] = 0;
    if (y < 0 || y >= SOS_LENS_H) return d;
    int from = (int)(((int64_t)(sos_lens_span[y][0] - SOS_LENS_W / 2) * 65536) / S.step) + W / 2 + S.cx - 1;
    int to = (int)(((int64_t)(sos_lens_span[y][1] - SOS_LENS_W / 2) * 65536) / S.step) + W / 2 + S.cx + 1;
    from = LV_MAX(from, 0) & ~15;
    to = LV_MIN((LV_MAX(to, 0) + 15) & ~15, W);
    if (from >= to) return d;
    sos_px_grow(d + from * SOS_PX, sos_pic_row(sos_lens_picture(S.lens), y), S.xi + from, S.wa + from * SOS_PX,
                S.wb + from * SOS_PX, to - from);
    S.from[k] = from;
    S.to[k] = to;
    return d;
}

/* ---- one row of the frame ------------------------------------------------------ */

static void ground(uint8_t *d, int x1, int x2)
{
    if (x2 > x1) memcpy(d + x1 * SOS_PX, S.ground + x1 * SOS_PX, (size_t)(x2 - x1) * SOS_PX);
}

/* A picture that is out by itself, opa of 256: into the background, that has
 * the fade over it. What is mixed into it then, and how much. */
static uint32_t gone(unsigned opa, unsigned *mix)
{
    *mix = opa >= 256 ? S.fade : 256u - (opa * (256u - S.fade) >> 8);
    if (opa >= 256) return S.fade_rgb;
    return sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, *mix ? S.fade * 256u / *mix : 0);
}

/* a row of a picture with the fade over it: only its part that is not the
 * background is mixed */
static void pic_row(uint8_t *d, const uint8_t *s, const uint16_t span[2], unsigned opa)
{
    int a = span[0], b = span[1];
    unsigned mix;
    const uint32_t rgb = gone(opa, &mix);
    ground(d, 0, a);
    sos_px_fade(d + a * SOS_PX, s + a * SOS_PX, rgb, mix, b - a);
    ground(d, b, W);
}

/* what is beside the lens in row y: the background, and as long as the
 * section slides the end of the other one */
static bool beside(void) { return S.cx && S.mid.buf; }

static void side(uint8_t *d, int x1, int x2, int y)
{
    ground(d, x1, x2);
    if (!beside() || y < Y_HEAD_H || y >= Y_LOW) return;
    const int a = LV_MAX(x1, S.cx > 0 ? 0 : W + S.cx), b = LV_MIN(x2, S.cx > 0 ? S.cx : W);
    const int from = S.cx > 0 ? W - S.cx : -(W + S.cx);
    if (a < b) sos_px_fade(d + a * SOS_PX, sos_pic_row(&S.mid, y - Y_HEAD_H) + (a + from) * SOS_PX, S.fade_rgb, S.fade, b - a);
}

/* the lens as it is, in its place */
static bool at_home(void) { return S.scale == 1024 && S.lens_opa >= 256 && !S.cx; }

/* what a line lacks at a place is the background there */
static void widen(int k, int from, int to)
{
    if (S.from[k] >= S.to[k]) {
        sos_px_fill(S.line[k] + from * SOS_PX, SOS_C_BACKGROUND, to - from);
    } else {
        if (from < S.from[k]) sos_px_fill(S.line[k] + from * SOS_PX, SOS_C_BACKGROUND, S.from[k] - from);
        if (to > S.to[k]) sos_px_fill(S.line[k] + S.to[k] * SOS_PX, SOS_C_BACKGROUND, to - S.to[k]);
    }
    S.from[k] = LV_MIN(S.from[k], from);
    S.to[k] = LV_MAX(S.to[k], to);
}

/* around: with what is beside the lens, else only its own part */
static void lens_row(uint8_t *d, int y, bool around)
{
    if (at_home()) {
        int k = y - (S.cy - SOS_LENS_H / 2);
        if (k < 0 || k >= SOS_LENS_H) ground(d, 0, W);
        else pic_row(d, sos_pic_row(sos_lens_picture(S.lens), k), sos_lens_span[k], 256);
        return;
    }
    /* the light over it and what is missing to the full picture, in one */
    unsigned show = S.lens_opa * (256u - S.fade) >> 8;
    int32_t sy = (int32_t)((2 * (y - S.cy) + 1) * (int64_t)S.step / 2) + ((SOS_LENS_H - 1) << 15);
    int i = sy >> 16;
    unsigned f = (unsigned)(sy >> 8) & 0xFFu;
    if (i < -1 || i >= SOS_LENS_H || !show) {
        if (around) side(d, 0, W, y);
        return;
    }
    const uint8_t *s = grown(i), *t = grown(i + 1);
    int k = i & 1, m = k ^ 1, from = LV_MIN(S.from[k], S.from[m]), to = LV_MAX(S.to[k], S.to[m]);
    if (from >= to) {
        if (around) side(d, 0, W, y);
        return;
    }
    if (S.from[k] != from || S.to[k] != to) widen(k, from, to);
    if (S.from[m] != from || S.to[m] != to) widen(m, from, to);
    if (around) side(d, 0, from, y);
    uint32_t rest = show >= 256 ? 0 : sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, S.fade * 256u / (256u - show));
    sos_px_mix2c(d + from * SOS_PX, s + from * SOS_PX, t + from * SOS_PX, rest, show * (256u - f) >> 8,
                 256u - show, to - from);
    if (around) side(d, to, W, y);
}

/* the row under the lens over row y of the screen */
static void morse_row(uint8_t *d, int y)
{
    const int k = y - ROW_Y, x = (W - sos_row_picture(S.row)->w) / 2 + S.cx;
    if (S.row_opa) sos_row_over(S.row, d, k, x, LV_MIN(S.row_opa * (256u - S.fade) >> 8, 255u));
}

/* the opacity of the low part's row k */
static unsigned low_opa(int k) { return k >= HOLD_Y1 && k < HOLD_Y2 ? S.hold : 256u; }

static void page_row(uint8_t *d, int y)
{
    if (y < S.head_y + Y_HEAD_H) {
        int k = y - S.head_y;
        pic_row(d, sos_pic_row(&S.head, k), S.head_x[k], 256);
        return;
    }
    if (y >= S.low_y) {
        int k = y - S.low_y;
        if (k < LOW_H) pic_row(d, sos_pic_row(&S.low, k), S.low_x[k], low_opa(k));
        else ground(d, 0, W);
        return;
    }
    if (S.text) {
        int k = y - Y_HEAD_H, m = y - TEXT_ROW_Y;
        if (k < 0 || k >= MID_H) {
            ground(d, 0, W);
        } else {
            const uint8_t *s = sos_pic_row(&S.mid, k);
            static const uint16_t whole[2] = { 0, W };
            const uint16_t *span = S.mid_x[k];
            if (m >= 0 && m < TEXT_ROW_H) {         /* its Morse row is not a still picture */
                s = sos_pic_row(sos_row_picture(S.row), m);
                span = whole;
            }
            pic_row(d, s, span, S.mid_opa);
        }
        return;
    }
    lens_row(d, y, true);
    int k = y - ROW_Y;
    if (k < 0 || k >= ROW_H) return;
    const sos_pic_t *p = sos_row_picture(S.row);
    if (S.row_opa >= 256 && at_home()) sos_px_fade(d + (W - p->w) / 2 * SOS_PX, sos_pic_row(p, k), S.fade_rgb, S.fade, p->w);
    else morse_row(d, y);
}

/* ---- the whole frame by the engine ---------------------------------------------- */

static struct {
    uint8_t *px;
    int w, h, end;          /* the buffer, and where the stage's rows in sight end */
} F;

/* rows [y1, y2) in one colour or from row py of a picture at x, with the
 * fade over it; not where the panel is */
static void put(int y1, int y2, const sos_pic_t *p, int py, int x)
{
    if (y1 < 0) {
        py -= y1;
        y1 = 0;
    }
    y2 = LV_MIN(y2, F.end);
    if (y1 >= y2) return;
    if (y1 < S.card_y2 && y2 > S.card_y1 && S.card_y1 < S.card_y2) {
        int c1 = LV_MAX(y1, S.card_y1), c2 = LV_MIN(y2, S.card_y2), end = S.card_y2;
        int save = S.card_y1;
        S.card_y2 = save;                   /* the two parts beside it are whole */
        put(y1, c1, p, py, x);
        put(c2, y2, p, py + c2 - y1, x);
        sos_job_t j = { .x = 0, .w = CARD_X1, .h = c2 - c1, .colour = sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, S.fade),
                        .to = F.px, .to_w = F.w, .to_h = F.h, .to_y = c1, .alone = true, .later = true };
        (void)sos_do(&j);
        j.to_x = CARD_X2;
        (void)sos_do(&j);
        S.card_y2 = end;
        return;
    }
    sos_job_t j = { .from = p, .y = py, .w = p ? p->w : W, .h = y2 - y1, .colour = S.fade_rgb, .mix = S.fade,
                    .to = F.px, .to_w = F.w, .to_h = F.h, .to_x = x, .to_y = y1, .alone = true, .later = true };
    if (!p) j.colour = sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, S.fade);
    if (sos_do(&j)) return;
    for (int y = y1; y < y2; y++) {
        uint8_t *d = F.px + (size_t)(y * F.w + x) * SOS_PX;
        if (p) sos_px_fade(d, sos_pic_row(p, py + y - y1), S.fade_rgb, S.fade, p->w);
        else memcpy(d, S.ground, W * SOS_PX);
    }
}

/* the same with a picture that is out by itself, opa of 256 */
static void put_gone(int y1, int y2, const sos_pic_t *p, int py, unsigned opa)
{
    const uint32_t rgb = S.fade_rgb;
    const unsigned fade = S.fade;
    unsigned mix;
    S.fade_rgb = gone(opa, &mix);
    S.fade = mix;
    put(y1, y2, p, py, 0);
    S.fade = fade;
    S.fade_rgb = rgb;
}

/* the row of the panel's picture that shows in its row k */
static int card_row(int k)
{
    const int out = S.card.h - S.card_h;
    return k < S.card_cut - out ? k : k + out;
}

/* the round corners in the panel's row k, mixed with the page; d is the
 * screen's row */
static void corner_row(uint8_t *d, int k)
{
    const bool low = k >= S.card_h - CARD_ROUND;
    if (k >= CARD_ROUND && !low) return;
    const uint8_t *c = sos_pic_row(&S.card, card_row(k));
    const float dy = (float)CARD_ROUND - ((float)(low ? S.card_h - 1 - k : k) + 0.5f);
    d += CARD_X1 * SOS_PX;
    for (int i = 0; i < CARD_ROUND; i++) {
        const float dx = (float)CARD_ROUND - ((float)i + 0.5f);
        float in = (float)CARD_ROUND - sqrtf(dx * dx + dy * dy) + 0.5f;
        in = in < 0.0f ? 0.0f : in > 1.0f ? 1.0f : in;
        const unsigned page = (unsigned)((1.0f - in) * 256.0f + 0.5f);
        for (int side = 0; side < 2; side++) {
            const int x = (side ? S.card.w - 1 - i : i) * SOS_PX;
            for (int b = 0; b < SOS_PX; b++) d[x + b] = (uint8_t)LV_MIN(c[x + b] + (d[x + b] * page >> 8), 255u);
        }
    }
}

static void put_card(void)
{
    if (!S.card.buf) return;
    const int32_t save1 = S.card_y1, save2 = S.card_y2;
    const unsigned fade = S.fade;
    S.card_y1 = S.card_y2 = 0;
    S.fade = 0;
    const int cut = LV_CLAMP(CARD_ROUND, S.card_cut - (S.card.h - S.card_h), S.card_h - CARD_ROUND);
    put(S.card_y + CARD_ROUND, S.card_y + cut, &S.card, CARD_ROUND, CARD_X1);
    put(S.card_y + cut, S.card_y + S.card_h - CARD_ROUND, &S.card, card_row(cut), CARD_X1);
    /* the first and the last rows between the corners */
    for (int low = 0; low < 2; low++) {
        const int at = low ? S.card_h - CARD_ROUND : 0, row = card_row(at), y = S.card_y + at, h = LV_MIN(CARD_ROUND, F.end - y);
        if (h <= 0) continue;
        const sos_job_t j = { .from = &S.card, .x = CARD_ROUND, .y = row, .w = S.card.w - 2 * CARD_ROUND, .h = h,
                              .to = F.px, .to_w = F.w, .to_h = F.h, .to_x = CARD_X1 + CARD_ROUND, .to_y = y, .alone = true, .later = true };
        if (sos_do(&j)) continue;
        for (int k = 0; k < h; k++)
            memcpy(F.px + (size_t)((y + k) * F.w + j.to_x) * SOS_PX, sos_pic_row(&S.card, row + k) + CARD_ROUND * SOS_PX,
                   (size_t)j.w * SOS_PX);
    }
    sos_wait();
    for (int k = 0; k < CARD_ROUND; k++) {
        const int y = S.card_y + k, z = S.card_y + S.card_h - 1 - k;
        if (y >= 0 && y < F.end) corner_row(F.px + (size_t)y * W * SOS_PX, k);
        if (z >= 0 && z < F.end) corner_row(F.px + (size_t)z * W * SOS_PX, S.card_h - 1 - k);
    }
    S.card_y1 = save1;
    S.card_y2 = save2;
    S.fade = fade;
}

/* What the engine draws beside the lens while the processor works on that:
 * the head, the low part and what is below it, a few rows at a time. */
enum { ASIDES = 5 };
static struct {
    int y1, y2, py;
    const sos_pic_t *p;
    unsigned opa;
} A[ASIDES];

static void aside_set(int m1)
{
    static const int k_low[4] = { 0, HOLD_Y1, HOLD_Y2, LOW_H };
    A[0].y1 = LV_MAX(S.head_y, 0), A[0].y2 = m1, A[0].py = A[0].y1 - S.head_y, A[0].p = &S.head, A[0].opa = 256;
    for (int i = 0; i < 3; i++) {
        A[1 + i].y1 = S.low_y + k_low[i];
        A[1 + i].y2 = LV_MIN(S.low_y + k_low[i + 1], F.end);
        A[1 + i].py = k_low[i];
        A[1 + i].p = &S.low;
        A[1 + i].opa = low_opa(k_low[i]);
    }
    if (S.hold >= 256) A[1].y2 = A[3].y2, A[2].y2 = A[3].y2 = 0;       /* all of it in one */
    A[4].y1 = S.low_y + LOW_H, A[4].y2 = F.end, A[4].p = NULL, A[4].opa = 256;
}

static void aside(int rows)
{
    for (int i = 0; i < ASIDES && rows > 0; i++) {
        const int n = LV_MIN(A[i].y2 - A[i].y1, rows);
        if (n <= 0) continue;
        put_gone(A[i].y1, A[i].y1 + n, A[i].p, A[i].py, A[i].opa);
        A[i].y1 += n;
        A[i].py += n;
        rows -= n;
    }
}

/* The lens at S.scale over rows [y1, y2). Returns the row up to which the
 * Morse row is in it already. */
static int put_lens(int y1, int y2)
{
    const int half = SOS_LENS_H * S.scale / 2048 + 1;
    /* with the other section beside it all rows of that */
    const int l1 = LV_MAX(y1, beside() ? LV_MIN(S.cy - half, Y_HEAD_H) : S.cy - half);
    const int l2 = LV_MIN(y2, beside() ? LV_MAX(S.cy + half, Y_LOW) : S.cy + half);
    if (l1 >= l2 || !S.lens_opa) {
        put(y1, y2, NULL, 0, 0);
        return 0;
    }
    const int n = (S.scale * 16 + 512) / 1024;
    /* still far from its place it does not cover what is beside it */
    if (S.scale >= STRETCH_FROM && S.work.buf && (!beside() || LV_ABS(S.cx) * 1024 <= (S.scale - 1024) * (W / 2))) {
        /* the part that will be seen, with the light over it, then larger. A
         * step of its scale is less than the lens grows in a frame here */
        const unsigned show = S.lens_opa * (256u - S.fade) >> 8;
        int w = LV_MIN(W * 16 / n, SOS_LENS_W), sx = (SOS_LENS_W - w) / 2, to_x = (W - w * n / 16) / 2;
        if (S.cx) {                     /* the first pixel that begins on the screen, and where */
            sx = LV_MAX(0, SOS_LENS_W / 2 - (W / 2 + S.cx) * 16 / n);
            to_x = ((W / 2 + S.cx) * 16 + (sx - SOS_LENS_W / 2) * n) / 16;
            w = LV_MIN((W - to_x) * 16 / n, SOS_LENS_W - sx);
        }
        const int out_w = w * n / 16;
        const int top = S.cy * 16 - SOS_LENS_H * n / 2;             /* its first row, in 1/16 */
        const int k = LV_MAX(0, (y1 * 16 - top) / n), to_y = LV_MAX(0, (top + k * n + 8) / 16);
        int h = LV_MIN(SOS_LENS_H - k, ((LV_MIN(l2, y2) - to_y) * 16 + n - 1) / n);
        h = LV_MIN(h, (F.end - to_y) * 16 / n);
        const sos_pic_t *lens = sos_lens_picture(S.lens);
        sos_job_t a = { .from = lens, .x = sx, .y = k, .w = w, .h = h, .mix = 256u - show,
                        .colour = show >= 256 ? 0 : sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, S.fade * 256u / (256u - show)),
                        .to = S.work.buf->data, .to_w = S.work.w, .to_h = (int)S.work.buf->header.h, .to_x = sx, .to_y = k, .alone = true };
        sos_job_t b = { .from = show >= 256 ? lens : &S.work, .x = sx, .y = k, .w = w, .h = h, .scale16 = n,
                        .to = F.px, .to_w = F.w, .to_h = F.h, .to_x = to_x, .to_y = to_y, .alone = true };
        put(y1, to_y, NULL, 0, 0);
        put(to_y + h * n / 16, y2, NULL, 0, 0);
        sos_wait();
        if (h > 0 && (show >= 256 || sos_do(&a)) && sos_do(&b)) {
            /* what is missing at the sides, two or three pixels */
            for (int side = 0; side < 2; side++) {
                int x = side ? b.to_x + out_w : 0, m = side ? W - x : b.to_x;
                sos_job_t c = { .w = m, .h = h * n / 16, .colour = sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, S.fade),
                                .to = F.px, .to_w = F.w, .to_h = F.h, .to_x = x, .to_y = to_y, .alone = true, .later = true };
                if (m > 0) (void)sos_do(&c);
            }
            sos_wait();
            return 0;
        }
    }
    /* By hand. The processor writes to the external RAM far slower than it
     * mixes, so it draws a strip of rows in fast RAM and the engine takes it
     * from there, while the other strip is drawn. */
    put(y1, l1, NULL, 0, 0);
    put(l2, y2, NULL, 0, 0);
    if (S.strip[0].buf) {
        for (int y = l1, k = 0; y < l2; y += STRIP_ROWS, k ^= 1) {
            const int h = LV_MIN(STRIP_ROWS, l2 - y);
            for (int i = 0; i < h; i++) {
                lens_row(sos_pic_row(&S.strip[k], i), y + i, true);
                if (y + i >= ROW_Y && y + i < ROW_Y + ROW_H) morse_row(sos_pic_row(&S.strip[k], i), y + i);
            }
            sos_wait();                         /* the other one is free again */
            const sos_job_t j = { .from = &S.strip[k], .w = W, .h = h, .to = F.px, .to_w = F.w, .to_h = F.h,
                                  .to_y = y, .alone = true, .later = true };
            const bool ok = sos_do(&j);
            aside(ASIDE_ROWS);
            if (ok) continue;
            for (int i = 0; i < h; i++) memcpy(F.px + (size_t)((y + i) * F.w) * SOS_PX, sos_pic_row(&S.strip[k], i), W * SOS_PX);
        }
        return l2;
    }
    put(l1, l2, NULL, 0, 0);
    sos_wait();
    for (int y = l1; y < l2; y++) lens_row(F.px + (size_t)y * (size_t)F.w * SOS_PX, y, beside());
    return 0;
}

/* Writes the rows of the stage that can be seen, and no other. The host's page
 * ends above the Dock while that is in its place: what is below is not drawn
 * again in this frame, and a row of the stage there would stay on the glass. */
static bool compose(const sos_fb_t *fb)
{
    lv_area_t a;
    lv_obj_get_coords(S.obj, &a);
    if (!lv_obj_area_is_visible(S.obj, &a)) return false;       /* the part that shown() had drawn again */
    F.px = fb->px;
    F.w = (int)(fb->stride / SOS_PX);
    F.h = SOS_SCREEN_H;
    F.end = lv_area_get_height(&a);
    if (F.w != W || fb->ox || fb->oy || a.x1 || a.y1 || lv_area_get_width(&a) != W) return false;
    const int m1 = LV_MAX(0, S.head_y + Y_HEAD_H), m2 = LV_MIN(S.low_y, F.end);
    aside_set(m1);
    if (S.text) {
        const int e1 = LV_MIN(m2, Y_HEAD_H + MID_H), f1 = LV_MAX(m1, Y_HEAD_H), r1 = LV_MAX(f1, TEXT_ROW_Y);
        const int r2 = LV_MAX(f1, TEXT_ROW_Y + TEXT_ROW_H);
        put(m1, Y_HEAD_H, NULL, 0, 0);
        put(LV_MAX(e1, m1), m2, NULL, 0, 0);
        put_gone(f1, TEXT_ROW_Y, &S.mid, f1 - Y_HEAD_H, S.mid_opa);
        put_gone(r1, LV_MIN(e1, TEXT_ROW_Y + TEXT_ROW_H), sos_row_picture(S.row), r1 - TEXT_ROW_Y, S.mid_opa);
        put_gone(r2, e1, &S.mid, r2 - Y_HEAD_H, S.mid_opa);
    } else if (at_home()) {
        const sos_pic_t *row = sos_row_picture(S.row);
        put(m1, Y_LENS, NULL, 0, 0);
        put(Y_LENS, Y_LENS + SOS_LENS_H, sos_lens_picture(S.lens), 0, 0);
        put(Y_LENS + SOS_LENS_H, m2, NULL, 0, 0);
        sos_wait();
        put(ROW_Y, LV_MIN(ROW_Y + ROW_H, m2), row, 0, (W - row->w) / 2);
    } else {
        const int done = put_lens(m1, m2);
        sos_wait();
        for (int y = LV_MAX(LV_MAX(ROW_Y, m1), done); y < LV_MIN(ROW_Y + ROW_H, m2); y++)
            morse_row(F.px + (size_t)y * W * SOS_PX, y);
    }
    aside(F.end);
    sos_wait();
    put_card();
    return true;
}

static void frame_cb(lv_event_t *e)
{
    if (lv_event_get_code(e) == LV_EVENT_REFR_START) S.done = false;
    else S.whole = false;
}

/* row y of the whole stage */
static void full_row(uint8_t *d, int y)
{
    const int k = y - S.card_y;
    if (S.card.buf && y >= S.card_y1 && y < S.card_y2) {
        /* the panel is over the middle, beside it is nothing */
        ground(d, 0, CARD_X1);
        ground(d, CARD_X2, W);
    } else {
        page_row(d, y);
    }
    if (!S.card.buf || k < 0 || k >= S.card_h) return;
    const int in = k < CARD_ROUND || k >= S.card_h - CARD_ROUND ? CARD_ROUND : 0;
    memcpy(d + (CARD_X1 + in) * SOS_PX, sos_pic_row(&S.card, card_row(k)) + in * SOS_PX, (size_t)(S.card.w - 2 * in) * SOS_PX);
    corner_row(d, k);
}

static void draw_cb(lv_event_t *e)
{
    sos_fb_t fb;
    if (!sos_stage_taken() || !sos_fb_open(&fb, e)) return;
    lv_area_t a;
    lv_obj_get_coords(S.obj, &a);
    /* where more than the stage is drawn, the page under it is drawn too:
     * then its rows are drawn again, also when the frame was done before */
    if (sos_engine() && S.whole && fb.all) {
        if (!S.done) S.done = compose(&fb);
        if (S.done) return;
    }
    const int32_t x1 = fb.clip.x1 - a.x1, n = lv_area_get_width(&fb.clip);
    for (int32_t at = fb.clip.y1; at <= fb.clip.y2; at++) {
        uint8_t *d = sos_fb_at(&fb, fb.clip.x1, at);
        if (n == W) {
            full_row(d, at - a.y1);
        } else {
            _Alignas(4) uint8_t line[W * SOS_PX];
            full_row(line, at - a.y1);
            memcpy(d, line + x1 * SOS_PX, (size_t)n * SOS_PX);
        }
    }
}

/* ---- the pictures ------------------------------------------------------------------ */

void sos_stage_create(lv_obj_t *parent, const sos_stage_src_t *src)
{
    memset(&S, 0, sizeof(S));
    S.src = *src;
    S.obj = sos_box(parent, 0, 0, SOS_SCREEN_W, SOS_SCREEN_H);
    lv_obj_set_clickable(S.obj, true);
    lv_obj_set_hidden(S.obj, true);     /* takes the touches while it shows */
    sos_covers(S.obj, draw_cb, NULL);
    lv_display_add_event_cb(lv_obj_get_display(parent), frame_cb, LV_EVENT_REFR_START, NULL);
    lv_display_add_event_cb(lv_obj_get_display(parent), frame_cb, LV_EVENT_REFR_READY, NULL);
}

/* wipe: it shows what the user wrote, and is overwritten where it stands */
static void pic_drop(sos_pic_t *p, uint16_t (**span)[2], bool wipe)
{
    if (wipe && *span) memset(*span, 0, (size_t)p->h * sizeof(**span));
    if (wipe) sos_pic_wipe(p);
    else sos_pic_free(p);
    lv_free(*span);
    *span = NULL;
}

void sos_stage_drop(void)
{
    pic_drop(&S.head, &S.head_x, false);
    pic_drop(&S.low, &S.low_x, false);
    pic_drop(&S.mid, &S.mid_x, S.mid_text);
    sos_pic_free(&S.work);
    sos_pic_free(&S.card);
    sos_fast_free(S.strip_px);
    S.strip_px = NULL;
    S.strip[0].buf = S.strip[1].buf = NULL;
    S.way = false;
}

/* Without fast RAM to spare the lens is drawn where it belongs, slower. */
void sos_stage_ready(void)
{
    if (S.way || S.text || !sos_engine() || !sos_stage_taken()) return;
    S.way = true;
    S.work = sos_pic_target(SOS_LENS_W, SOS_LENS_H);
    const size_t n = W * SOS_PX * STRIP_ROWS;
    S.strip_px = sos_fast_alloc(2 * n);
    for (int i = 0; S.strip_px && i < 2; i++) {
        (void)lv_draw_buf_init(&S.strip_buf[i], W, STRIP_ROWS, LV_COLOR_FORMAT_RGB888, W * SOS_PX,
                               (uint8_t *)S.strip_px + (size_t)i * n, (uint32_t)n);
        S.strip[i] = (sos_pic_t){ &S.strip_buf[i], W, STRIP_ROWS };
    }
}

bool sos_stage_card(lv_obj_t *card, int32_t cut)
{
    sos_pic_free(&S.card);
    if (card && sos_stage_taken()) S.card = sos_pic_of(card);
    S.card_cut = cut;
    return S.card.buf != NULL;
}

/* an object as a picture, and where in its rows there is something */
static bool pic_take(lv_obj_t *o, sos_pic_t *p, uint16_t (**span)[2])
{
    *p = sos_pic_of(o);
    if (!p->buf) return false;
    *span = lv_malloc((size_t)p->h * sizeof(**span));
    if (!*span) return false;
    uint32_t blank[3];
    _Alignas(4) uint8_t four[4 * SOS_PX];
    sos_px_fill(four, SOS_C_BACKGROUND, 4);
    memcpy(blank, four, sizeof(blank));
    for (int32_t y = 0; y < p->h; y++) {
        const uint32_t *w = (const uint32_t *)(const void *)sos_pic_row(p, y);
        int a = 0, b = p->w / 4;
        while (a < b && w[a * 3] == blank[0] && w[a * 3 + 1] == blank[1] && w[a * 3 + 2] == blank[2]) a++;
        while (b > a && w[b * 3 - 3] == blank[0] && w[b * 3 - 2] == blank[1] && w[b * 3 - 1] == blank[2]) b--;
        (*span)[y][0] = (uint16_t)(a * 4);
        (*span)[y][1] = (uint16_t)(b * 4);
    }
    return true;
}

void sos_stage_destroy(void)
{
    if (S.obj) (void)lv_display_remove_event_cb_with_user_data(lv_obj_get_display(S.obj), frame_cb, NULL);
    sos_stage_drop();
    lv_free(S.xi);
    memset(&S, 0, sizeof(S));
}

bool sos_stage_next(int place, int beside)
{
    if (sos_stage_taken()) return false;
    S.lens = S.src.lens[place];
    S.row = S.src.row[place];
    S.text = !S.lens;
    /* the live ones, that are not taken here */
    bool ok = sos_row_picture(S.row)->buf && (!S.lens || sos_lens_picture(S.lens)->buf);
    const int mid = S.text ? place : beside;
    if (ok && mid >= 0 && !S.low_x && !S.mid_x) {
        S.mid_text = !S.src.lens[mid];
        ok = pic_take(S.src.pane[mid], &S.mid, &S.mid_x);
    } else if (ok && !S.low_x) {
        ok = pic_take(S.src.low, &S.low, &S.low_x);
    } else if (ok) {                    /* the last one: with it they are all there */
        ok = grow_ready() && pic_take(S.src.head, &S.head, &S.head_x);
    }
    if (!ok) sos_stage_drop();          /* no memory: the page changes without the movement */
    return ok && !S.head_x;
}

bool sos_stage_take(int place)
{
    sos_stage_drop();
    while (sos_stage_next(place, -1)) {
    }
    return sos_stage_taken();
}

bool sos_stage_taken(void) { return S.head_x != NULL; }

/* ---- the movements ------------------------------------------------------------------- */

static void still(void)
{
    S.head_y = 0;
    S.low_y = Y_LOW;
    S.scale = 1024;
    S.cx = 0;
    S.cy = GLASS_CY;
    S.lens_opa = S.row_opa = S.mid_opa = S.hold = 256;
    S.fade = 0;
    S.fade_rgb = 0;
    S.card_y1 = S.card_y2 = 0;
}

static void shown(int32_t h)
{
    if (!sos_stage_taken()) return;
    grow_setup();
    sos_px_fill(S.ground, sos_rgb_mix(SOS_C_BACKGROUND, S.fade_rgb, S.fade), W);
    if (lv_obj_get_style_height(S.obj, 0) != h) lv_obj_set_height(S.obj, h);
    sos_show(S.obj, true);
    lv_obj_invalidate(S.obj);
    S.whole = true;
}

static unsigned part_of(int t, int from, int to)       /* 0..256 */
{
    if (t <= from) return 0;
    if (t >= to) return 256;
    return (unsigned)((t - from) * 256 / (to - from));
}

int sos_stage_dock(int t, bool back)
{
    int p = sos_ease(t);
    return SOS_DOCK_AWAY * (back ? SOS_ONE - p : p) / SOS_ONE;
}

void sos_stage_dim(int dim, int32_t card_y, int32_t card_h)
{
    still();
    S.card_y = card_y;
    S.card_h = card_h;
    S.card_y1 = card_y + CARD_ROUND;
    S.card_y2 = card_y + card_h - CARD_ROUND;
    S.fade = (unsigned)(dim * 179 / SOS_ONE);       /* .7 */
    shown(SOS_AREA_H);
}

/* the gold line in the picture of the head, that slides on under it */
static void line_put(int l, int r)
{
    for (int y = Y_TAB_LINE; sos_stage_taken() && y < Y_TAB_LINE + 2; y++) {
        uint8_t *d = sos_pic_row(&S.head, y);
        const uint32_t end = sos_rgb_mix(SOS_C_BACKGROUND, SOS_C_GOLD, 192);       /* it is round, a little */
        l = LV_CLAMP(0, l, W - 2);
        r = LV_CLAMP(l + 2, r, W);
        sos_px_fill(d, SOS_C_BACKGROUND, W);
        sos_px_fill(d + l * SOS_PX, SOS_C_GOLD, r - l);
        sos_px_fill(d + l * SOS_PX, end, 1);
        sos_px_fill(d + (r - 1) * SOS_PX, end, 1);
        S.head_x[y][0] = 0;
        S.head_x[y][1] = W;
    }
}

void sos_stage_part(int t, const sos_stage_slide_t *s)
{
    int p = sos_ease(t), g = sos_ease_grow(t);
    still();
    if (s) {
        S.cx = LV_CLAMP(-W, s->dx, W);
        S.hold = s->hold;
        line_put(s->line_l, s->line_r);
    }
    S.head_y = -HEAD_AWAY * p / SOS_ONE;
    S.low_y = Y_LOW + LOW_AWAY * p / SOS_ONE;
    S.scale = 1024 + (GROW_TO - 1024) * g / SOS_ONE;
    S.cy = GLASS_CY + CY_AWAY * g / SOS_ONE;
    S.row_opa = 256u - part_of(t, 0, 410);          /* gone after .4 of the time */
    S.mid_opa = 256u - part_of(t, 0, 614);          /* .6 */
    S.fade_rgb = 0xFFFFFF;
    S.fade = part_of(t, 461, SOS_ONE);              /* from .45 on */
    sos_stage_ready();
    shown(SOS_SCREEN_H);
}

void sos_stage_return(int t)
{
    int p = sos_ease(t), q = SOS_ONE - p;
    still();
    S.head_y = -HEAD_AWAY * q / SOS_ONE;
    S.low_y = Y_LOW + LOW_AWAY * q / SOS_ONE;
    S.scale = 1024 + (BACK_FROM - 1024) * q / SOS_ONE;
    S.cy = GLASS_CY + CY_AWAY * q / SOS_ONE;
    S.lens_opa = S.mid_opa = (unsigned)(p / 4);
    S.row_opa = part_of(t, 0, SOS_ONE);
    S.fade = 256u - part_of(t, 0, 717);             /* out of the dark, .7 of the time */
    sos_stage_ready();
    shown(SOS_SCREEN_H);
}

void sos_stage_hide(void)
{
    if (S.obj) sos_show(S.obj, false);
    sos_stage_drop();
}

bool sos_stage_shown(void) { return S.obj && !lv_obj_is_hidden(S.obj); }
