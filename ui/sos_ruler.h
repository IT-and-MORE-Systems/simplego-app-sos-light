/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * A ruler: ticks from the smallest to the largest value, gold up to the
 * value, grey after it, one white tall tick at the value. It follows the
 * finger from the first touch on.
 */
#ifndef SOS_RULER_H_INC
#define SOS_RULER_H_INC

#include "lvgl.h"

#define SOS_RULER_W     366
#define SOS_RULER_H     34

typedef struct {
    int min, max;
    int steps;                                  /* ticks without the first; every fifth is taller */
    void (*value)(void *ctx, int v);            /* the finger is at a new value */
    void (*touch)(void *ctx, bool down);        /* the finger is on the ruler, or gone; may be NULL */
    void *ctx;
} sos_ruler_cfg_t;

lv_obj_t *sos_ruler_create(lv_obj_t *parent, const sos_ruler_cfg_t *cfg, int value);
void sos_ruler_set(lv_obj_t *obj, int value);

#endif
