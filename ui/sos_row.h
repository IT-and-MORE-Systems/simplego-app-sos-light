/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The Morse row: dots and dashes in the sizes of the App's first film, at
 * rest, dim, or lit with a soft light around. A picture of its own that is
 * mixed again where something changes.
 */
#ifndef SOS_ROW_H
#define SOS_ROW_H

#include "sos_draw.h"
#include "sos_film.h"

#define SOS_ROW_GLOW    16      /* the soft light reaches this far */

/* a picture of w x h on the page's background */
lv_obj_t *sos_row_create(lv_obj_t *parent, int32_t w, int32_t h);
/* The distress signal: one row, 276 wide, in the middle. */
void sos_row_set_sos(lv_obj_t *row);
/* The flashlight's line: one light, 276 wide with round ends. */
void sos_row_set_light(lv_obj_t *row);
/* A text: each word a row of its own, smaller when the text needs it, in the
 * middle of the picture; NULL: nothing. */
void sos_row_set_text(lv_obj_t *row, const sos_seq_t *q);
void sos_row_set(lv_obj_t *row, const sos_lamp_view_t *v);
/* Row y of the picture over a row of the screen (dst: its first pixel), from
 * its pixel x on, which may lie outside: at 256 the picture itself, below it
 * the marks and their soft light, opa of 256 */
void sos_row_over(const lv_obj_t *row, uint8_t *dst, int y, int x, unsigned opa);
const sos_pic_t *sos_row_picture(const lv_obj_t *row);

int sos_row_count(const lv_obj_t *row);             /* rows of dots and dashes */
int sos_row_scale(const lv_obj_t *row);             /* 100: the film's size */
int sos_row_widest(const lv_obj_t *row);            /* the widest row, pixels */

#endif
