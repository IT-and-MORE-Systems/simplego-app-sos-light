/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_film.h"

#include <string.h>

#include "sos_host.h"

/* ---- the film ------------------------------------------------------------ */

void sos_marks_of(sos_marks_t *m, const sos_seq_t *q)
{
    m->n = 0;
    if (!q) return;
    for (unsigned i = 0; i < q->n && m->n < SOS_MARKS_MAX; i++)
        if (SOS_SEG_IS_ON(q->seg[i])) m->units[m->n++] = (uint8_t)SOS_SEG_UNITS(q->seg[i]);
}

/* 0 before a, SOS_ONE after a + len */
static uint16_t ramp(uint32_t t, uint32_t a, uint32_t len)
{
    if (t <= a) return 0;
    if (t >= a + len) return SOS_ONE;
    return (uint16_t)((t - a) * SOS_ONE / len);
}

uint32_t sos_film_length(const sos_marks_t *m)
{
    uint32_t t = SOS_FILM_REST_MS + SOS_FILM_DIM_MS + SOS_FILM_BACK_MS + SOS_FILM_AFTER_MS;
    for (unsigned i = 0; i < m->n; i++) t += (m->units[i] + (i ? 1u : 0u)) * SOS_FILM_UNIT_MS;
    return t;
}

void sos_film_at(const sos_marks_t *m, uint32_t t, sos_film_at_t *out)
{
    out->rest = SOS_ONE;
    out->lit = -1;
    out->level = 0;
    if (m->n == 0) return;
    uint32_t a = SOS_FILM_REST_MS + SOS_FILM_DIM_MS;
    if (t < a) {
        out->rest = (uint16_t)(SOS_ONE - ramp(t, SOS_FILM_REST_MS, SOS_FILM_DIM_MS));
        return;
    }
    out->rest = 0;
    for (unsigned i = 0; i < m->n; i++) {
        if (i) a += SOS_FILM_UNIT_MS;               /* dark between two */
        uint32_t len = m->units[i] * SOS_FILM_UNIT_MS;
        if (t < a) return;
        if (t < a + len) {
            uint16_t in = ramp(t, a, SOS_FILM_EDGE_MS);
            uint16_t gone = ramp(t, a + len - SOS_FILM_EDGE_MS, SOS_FILM_EDGE_MS);
            out->level = gone ? (uint16_t)(SOS_ONE - gone) : in;
            out->lit = out->level ? (int16_t)i : -1;
            return;
        }
        a += len;
    }
    out->rest = ramp(t, a, SOS_FILM_BACK_MS);
}

/* ---- the set strength ----------------------------------------------------- */

/* 0.10 + 0.90 * ((b - 10) / 70) ^ 0.85 up to 80 %, 1 + (b - 80) / 20 above,
 * times SOS_ONE, for 10 to 100 % */
static const uint16_t k_power[SOS_BRIGHTNESS_MAX - SOS_BRIGHTNESS_MIN + 1] = {
     102,  127,  147,  166,  183,  200,  217,  233,  248,  264,  279,  294,  308,
     323,  337,  351,  365,  379,  393,  407,  420,  434,  447,  460,  473,  487,
     500,  512,  525,  538,  551,  564,  576,  589,  601,  614,  626,  638,  651,
     663,  675,  687,  699,  711,  723,  735,  747,  759,  771,  783,  795,  807,
     818,  830,  842,  853,  865,  876,  888,  899,  911,  922,  934,  945,  956,
     968,  979,  990, 1002, 1013, 1024, 1075, 1126, 1178, 1229, 1280, 1331, 1382,
    1434, 1485, 1536, 1587, 1638, 1690, 1741, 1792, 1843, 1894, 1946, 1997, 2048,
};

unsigned sos_strength_low(uint8_t brightness)
{
    unsigned b = sos_brightness_clamp(brightness);
    if (b >= SOS_BRIGHTNESS_DEFAULT) return SOS_ONE;
    return (b - SOS_BRIGHTNESS_MIN) * SOS_ONE / (SOS_BRIGHTNESS_DEFAULT - SOS_BRIGHTNESS_MIN);
}

unsigned sos_strength_power(uint8_t brightness)
{
    return k_power[sos_brightness_clamp(brightness) - SOS_BRIGHTNESS_MIN];
}

uint32_t sos_mix(uint32_t a, uint32_t b, unsigned t)
{
    uint32_t out = 0;
    for (int sh = 0; sh <= 16; sh += 8) {
        int ca = (int)((a >> sh) & 0xFFu), cb = (int)((b >> sh) & 0xFFu);
        int v = (ca * (int)(SOS_ONE - t) + cb * (int)t + SOS_ONE / 2) / SOS_ONE;
        out |= (uint32_t)v << sh;
    }
    return out;
}

/* ---- the lamp -------------------------------------------------------------- */

void sos_lamp_init(sos_lamp_t *l)
{
    memset(l, 0, sizeof(*l));
    sos_lamp_restart(l);
}

void sos_lamp_restart(sos_lamp_t *l)
{
    l->playing = false;
    l->rest = SOS_FULL;
    l->level = 0;
    l->lit = -1;
    l->live = 0;
    l->touched = l->holding = false;
    l->charge = 0;
}

void sos_lamp_ruler(sos_lamp_t *l, uint32_t now, bool down)
{
    if (l->touched && !down) {
        l->holding = true;
        l->hold_t0 = now;
    }
    l->touched = down;
}

static uint32_t up(uint32_t v, uint32_t dt, uint32_t ms)
{
    v += dt * SOS_FULL / ms;
    return v > SOS_FULL ? SOS_FULL : v;
}

static uint32_t down(uint32_t v, uint32_t dt, uint32_t ms)
{
    uint32_t d = dt * SOS_FULL / ms;
    return v > d ? v - d : 0;
}

static unsigned clamp_one(unsigned v)
{
    return v > SOS_ONE ? SOS_ONE : v;
}

/* the glass: z 0..2 how much light, star 0..SOS_ONE the small one at rest */
static void glass(unsigned z, unsigned star, unsigned low, sos_glass_t *out)
{
    unsigned z2 = 2u * z;
    star = star * (82u * SOS_ONE + 18u * low) / (100u * SOS_ONE);
    out->rest = (uint16_t)((star + 2u) / 4u);
    out->mid = (uint16_t)((clamp_one(z2) + 2u) / 4u);
    out->lit = (uint16_t)((clamp_one(z2 > SOS_ONE ? z2 - SOS_ONE : 0) + 2u) / 4u);
    out->max = (uint16_t)((clamp_one(z > SOS_ONE ? z - SOS_ONE : 0) + 2u) / 4u);
}

/* the soft light of a lit element, 0..SOS_ONE */
static unsigned glow_of(unsigned low) { return (30u * SOS_ONE + 70u * low) / 100u; }

void sos_lamp_step(sos_lamp_t *l, uint32_t now, const sos_marks_t *m, bool run, unsigned go,
                   uint8_t brightness, sos_lamp_view_t *out)
{
    uint32_t dt = l->has_last ? now - l->last : 0;
    if (dt > 1000u) dt = 1000u;
    l->last = now;
    l->has_last = true;

    /* the ruler: at once with the finger, for a while after it */
    if (l->holding && now - l->hold_t0 >= SOS_LIVE_HOLD_MS) l->holding = false;
    bool on = l->touched || l->holding;
    l->live = on ? up(l->live, dt, SOS_LIVE_IN_MS) : down(l->live, dt, SOS_LIVE_OUT_MS);

    /* GO: slowly first, then faster */
    if (go > 1000u) go = 1000u;
    if (go) l->charge = go * go / 1000u * SOS_ONE;
    else l->charge = down(l->charge, dt, SOS_CHARGE_BACK_MS);

    /* the film, or back to rest from where it was */
    bool play = run && m->n && !on && !l->live && !go && !l->charge;
    if (!play) l->playing = false;
    if (play && !l->playing && l->rest == SOS_FULL && !l->level) {
        l->playing = true;
        l->t0 = now;
    }
    if (l->playing) {
        uint32_t len = sos_film_length(m), t = now - l->t0;
        if (t >= len) {
            t = (t - len) % len;
            l->t0 = now - t;
        }
        sos_film_at_t at;
        sos_film_at(m, t, &at);
        l->rest = at.rest * 1000u;
        l->level = at.level * 1000u;
        l->lit = at.lit;
    } else {
        l->rest = up(l->rest, dt, SOS_FILM_BACK_MS);
        l->level = down(l->level, dt, SOS_FILM_EDGE_MS);
        if (!l->level) l->lit = -1;
    }

    /* what it looks like */
    unsigned low = sos_strength_low(brightness), power = sos_strength_power(brightness);
    unsigned rest = l->rest / 1000u, live = l->live / 1000u, level = l->level / 1000u, charge = l->charge / 1000u;
    unsigned lit = live > level ? live : level;
    unsigned z = (charge > lit ? charge : lit) * power / SOS_ONE;       /* 0..2 */
    unsigned star = clamp_one(lit * 6u / 5u);
    if (star < rest) star = rest;
    glass(z, star, low, &out->glass);

    uint32_t ground = sos_mix(SOS_ROW_DIM, SOS_ROW_REST, rest);
    uint32_t lit_colour = sos_mix(SOS_ROW_LIT_LOW, SOS_ROW_LIT, low);
    unsigned glow = glow_of(low);
    out->row = sos_mix(ground, lit_colour, live);
    out->row_glow = (uint16_t)(live * glow / SOS_ONE / 4u);
    out->lit = level > live ? l->lit : -1;
    out->lit_colour = out->lit >= 0 ? sos_mix(ground, lit_colour, level) : 0;
    out->lit_glow = out->lit >= 0 ? (uint16_t)(level * glow / SOS_ONE / 4u) : 0;
}

void sos_lamp_steady(uint8_t brightness, sos_lamp_view_t *out)
{
    unsigned low = sos_strength_low(brightness);
    memset(out, 0, sizeof(*out));
    glass(sos_strength_power(brightness), SOS_ONE, low, &out->glass);
    out->row = sos_mix(SOS_ROW_LIT_LOW, SOS_ROW_LIT, low);
    out->row_glow = (uint16_t)(glow_of(low) / 4u);
    out->lit = -1;
}

bool sos_lamp_same(const sos_lamp_view_t *a, const sos_lamp_view_t *b)
{
    return a->glass.rest == b->glass.rest && a->glass.mid == b->glass.mid && a->glass.lit == b->glass.lit &&
           a->glass.max == b->glass.max && a->row == b->row && a->row_glow == b->row_glow && a->lit == b->lit &&
           a->lit_colour == b->lit_colour && a->lit_glow == b->lit_glow;
}

/* ---- the curves ------------------------------------------------------------- */

static float cubic(float a, float b, float t)
{
    float u = 1.0f - t;
    return 3.0f * a * t * u * u + 3.0f * b * t * t * u + t * t * t;
}

int sos_bezier(int t, int x1, int y1, int x2, int y2)
{
    if (t <= 0) return 0;
    if (t >= SOS_ONE) return SOS_ONE;
    float x = (float)t / (float)SOS_ONE, lo = 0.0f, hi = 1.0f, s = x;
    for (int i = 0; i < 16; i++) {
        s = (lo + hi) * 0.5f;
        if (cubic((float)x1 / 1000.0f, (float)x2 / 1000.0f, s) < x) lo = s;
        else hi = s;
    }
    return (int)(cubic((float)y1 / 1000.0f, (float)y2 / 1000.0f, s) * (float)SOS_ONE + 0.5f);
}

int sos_ease(int t) { return sos_bezier(t, 450, 50, 150, 1000); }
int sos_ease_slide(int t) { return sos_bezier(t, 320, 720, 0, 1000); }
int sos_ease_grow(int t) { return sos_bezier(t, 600, 0, 800, 400); }
