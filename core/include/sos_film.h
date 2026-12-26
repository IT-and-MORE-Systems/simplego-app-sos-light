/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * What the lamp on the page shows: the film (the message once, then a rest,
 * then again), the set strength while the ruler is moved, and the glass that
 * fills while GO is held. Only numbers, driven by the time that is handed in:
 * nothing here draws and nothing touches the real light.
 *
 * Parts are in 0..1024 (SOS_ONE), weights and opacities in 0..256.
 */
#ifndef SOS_FILM_H
#define SOS_FILM_H

#include <stdbool.h>
#include <stdint.h>

#include "sos_morse.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SOS_ONE             1024

/* the film, ms (measured in the App's first film) */
#define SOS_FILM_UNIT_MS    320u    /* a dot; a dash is three; between two elements one */
#define SOS_FILM_REST_MS    1000u   /* at rest before the message */
#define SOS_FILM_DIM_MS     320u    /* the row goes dim, the star goes out */
#define SOS_FILM_EDGE_MS    80u     /* an element lights up, or goes out */
#define SOS_FILM_BACK_MS    320u    /* back to rest */
#define SOS_FILM_AFTER_MS   1600u   /* at rest after the message */

/* the ruler */
#define SOS_LIVE_IN_MS      120u    /* the lamp comes on at the set strength */
#define SOS_LIVE_HOLD_MS    900u    /* it stays after the finger is gone */
#define SOS_LIVE_OUT_MS     420u    /* and goes back to rest */
#define SOS_CHARGE_BACK_MS  300u    /* GO let go early: the glass empties */

/* the row's colours, 0xRRGGBB */
#define SOS_ROW_REST        0xE9CC69u
#define SOS_ROW_DIM         0x564C26u
#define SOS_ROW_LIT_LOW     0xCEB058u   /* a lit element at 10 % */
#define SOS_ROW_LIT         0xFFFCC1u   /* at 80 % and above */

/* The elements of a sequence, one byte each: 1 a dot, 3 a dash. */
#define SOS_MARKS_MAX       (SOS_SEQ_MAX_SEGS / 2 + 1)
typedef struct {
    uint8_t  units[SOS_MARKS_MAX];
    uint16_t n;
} sos_marks_t;
void sos_marks_of(sos_marks_t *m, const sos_seq_t *q);      /* q NULL: none */

/* one place in the film */
typedef struct {
    uint16_t rest;          /* the row and the star at rest, 0..SOS_ONE */
    int16_t  lit;           /* the element that is lit, -1: none */
    uint16_t level;         /* how far it is lit, 0..SOS_ONE */
} sos_film_at_t;
uint32_t sos_film_length(const sos_marks_t *m);             /* one pass, ms */
void     sos_film_at(const sos_marks_t *m, uint32_t t, sos_film_at_t *out);

/* the set strength (brightness 10..100 %) */
unsigned sos_strength_low(uint8_t brightness);      /* 0 at 10 %, SOS_ONE from 80 % up */
unsigned sos_strength_power(uint8_t brightness);    /* 0.10 at 10 %, 1 at 80 %, 2 at 100 %; times SOS_ONE */

/* the glass: rest over dark, then mid, lit and max, each with an opacity
 * of 0..256 over what is below it */
typedef struct {
    uint16_t rest, mid, lit, max;
} sos_glass_t;

/* everything the page draws of it */
typedef struct {
    sos_glass_t glass;
    uint32_t row;           /* the row's colour */
    uint16_t row_glow;      /* its soft light, 0..256 */
    int16_t  lit;           /* one element that looks different, -1: none */
    uint32_t lit_colour;
    uint16_t lit_glow;
} sos_lamp_view_t;

/* parts that grow and shrink with the time, 0..SOS_FULL, so that short steps
 * add up without a loss */
#define SOS_FULL            (SOS_ONE * 1000u)

typedef struct {
    uint32_t t0;            /* the film's start */
    uint32_t last;          /* the last step */
    bool     has_last;
    bool     playing;       /* the film runs from t0 */
    uint32_t rest, level;   /* the film's place, or what is left of it on the way back to rest */
    int16_t  lit;
    bool     touched, holding;  /* the ruler: the finger is on it, or was just now */
    uint32_t hold_t0;
    uint32_t live;
    uint32_t charge;        /* GO: how far the glass is filled */
} sos_lamp_t;

void sos_lamp_init(sos_lamp_t *l);
void sos_lamp_ruler(sos_lamp_t *l, uint32_t now, bool down);    /* the finger is on the ruler, or gone */
void sos_lamp_restart(sos_lamp_t *l);                           /* at rest, the film from its beginning */
/* One step to `now`. run: the film may play, else the lamp goes back to rest
 * and stays there. go: how far GO is held, 0..1000. The ruler's light and
 * GO's come first, the film starts again after them. */
void sos_lamp_step(sos_lamp_t *l, uint32_t now, const sos_marks_t *m, bool run, unsigned go,
                   uint8_t brightness, sos_lamp_view_t *out);
/* The flashlight's lamp: it stands on at the set strength, its line is one
 * lit element. */
void sos_lamp_steady(uint8_t brightness, sos_lamp_view_t *out);
bool sos_lamp_same(const sos_lamp_view_t *a, const sos_lamp_view_t *b);

/* a + (b - a) * t / SOS_ONE for each channel */
uint32_t sos_mix(uint32_t a, uint32_t b, unsigned t);

/* ---- the curves of the movements ---- */

/* CSS cubic-bezier(x1, y1, x2, y2), all in 1/1000; t and the result in
 * 0..SOS_ONE */
int sos_bezier(int t, int x1, int y1, int x2, int y2);
int sos_ease(int t);            /* the template's curve: .45 .05 .15 1 */
int sos_ease_slide(int t);      /* sections: .32 .72 0 1 */
int sos_ease_grow(int t);       /* the lens grows: .6 0 .8 .4 */

/* the movements' lengths, ms */
#define SOS_MOVE_IN_MS      760u
#define SOS_MOVE_BACK_MS    680u
#define SOS_MOVE_SMALL_MS   420u
#define SOS_MOVE_FINGER_MS  640u

#ifdef __cplusplus
}
#endif
#endif /* SOS_FILM_H */
