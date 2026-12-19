/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The Morse pattern row: dots and dashes drawn from a sequence, to scale
 * (dot 1, dash 3, gap 1, letter gap 3, word gap 7). One object, drawn in
 * one pass; long texts wrap by word and shrink to fit.
 */
#ifndef SOS_PATTERN_H
#define SOS_PATTERN_H

#include "lvgl.h"
#include "sos_morse.h"

#ifdef __cplusplus
extern "C" {
#endif

lv_obj_t *sos_pattern_create(lv_obj_t *parent, int width, int height);
/* q may be NULL (nothing drawn). fixed_unit > 0 forces the unit in pixels
 * (the SOS tab), 0 picks the largest unit that fits. */
void sos_pattern_set(lv_obj_t *obj, const sos_seq_t *q, int fixed_unit);
int  sos_pattern_unit(const lv_obj_t *obj);     /* the unit in use, pixels */
int  sos_pattern_rows(const lv_obj_t *obj);

#ifdef __cplusplus
}
#endif
#endif
