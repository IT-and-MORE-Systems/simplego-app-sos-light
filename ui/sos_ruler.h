/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The brightness ruler: 51 ticks for 0 to 100 percent, gold up to the
 * value, grey after it, one white tall tick at the value. Touch or drag
 * sets the value.
 */
#ifndef SOS_RULER_H
#define SOS_RULER_H

#include "lvgl.h"

typedef void (*sos_ruler_cb_t)(void *ctx, int percent);

lv_obj_t *sos_ruler_create(lv_obj_t *parent, int width, int height,
                           int min_percent, sos_ruler_cb_t cb, void *ctx);
void sos_ruler_set(lv_obj_t *obj, int percent);

#endif
