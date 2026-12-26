/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The glass lens: five pictures of it (dark, at rest with its small star,
 * half lit, lit, full), blended into one. They are JPEG files in the App,
 * decoded into memory when the page opens and gone when it closes. Only the
 * part of each row that is not the page's background is kept.
 */
#ifndef SOS_LENS_H_INC
#define SOS_LENS_H_INC

#include "sos_draw.h"
#include "sos_film.h"
#include "sos_images.h"

/* a JPEG of w x h pixels into out (RGB888 as LVGL has it, rows of w * 3
 * bytes); the host's decoder on the Phone */
typedef bool (*sos_decode_t)(void *ctx, const uint8_t *jpeg, size_t len, uint16_t w, uint16_t h, uint8_t *out);

/* the object, SOS_LENS_W x SOS_LENS_H, showing the background until the
 * first pictures are there */
lv_obj_t *sos_lens_create(lv_obj_t *parent, sos_decode_t decode, void *ctx);
/* another one with the same five pictures; it goes before `lens` does, or with it */
lv_obj_t *sos_lens_again(lv_obj_t *parent, lv_obj_t *lens);
/* Decode one more picture, for all lenses. `show`: one that this glass needs;
 * NULL: any, the caller takes them one by one while nothing moves. False:
 * there was none to decode. What a lens shows is new only with the next
 * sos_lens_set(). */
bool sos_lens_load(lv_obj_t *lens, const sos_glass_t *show);
bool sos_lens_ready(const lv_obj_t *lens);          /* all five are there */
void sos_lens_set(lv_obj_t *lens, const sos_glass_t *g);
/* what it shows, as a picture (it belongs to the lens) */
const sos_pic_t *sos_lens_picture(const lv_obj_t *lens);

#endif
