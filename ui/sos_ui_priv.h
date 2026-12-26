/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * What the files of the UI share.
 */
#ifndef SOS_UI_PRIV_H
#define SOS_UI_PRIV_H

#include "sos_fonts.h"
#include "sos_images.h"
#include "sos_lens.h"
#include "sos_row.h"
#include "sos_ruler.h"
#include "sos_theme.h"
#include "sos_ui.h"

/* the page (480 x 708), pixels from its top */
#define Y_HEAD_H        124     /* title and sections */
#define Y_LENS          127
#define Y_ROW_CY        434
#define Y_LOW           450     /* brightness and everything below */
#define MID_H           (Y_LOW - Y_HEAD_H)
#define LOW_H           (SOS_AREA_H - Y_LOW)
#define GLASS_CY        270

#define ROW_H           (10 + 2 * SOS_ROW_GLOW)
#define ROW_Y           (Y_ROW_CY - ROW_H / 2)
#define TEXT_ROW_CY     338     /* the row of "Custom Morse" */
#define TEXT_ROW_H      204
#define TEXT_ROW_Y      (TEXT_ROW_CY - TEXT_ROW_H / 2)

/* a panel */
#define SOS_PANEL_X     24
#define SOS_PANEL_W     432
#define SOS_PANEL_END_Y (SOS_AREA_H - 12)

/* ---- a movement: a value on its way ---- */

typedef struct {
    bool on;
    uint32_t t0, ms;
    int from, to, now;
    int (*ease)(int);
} sos_move_t;
void sos_move_to(sos_move_t *m, int to, uint32_t ms, int (*ease)(int));
bool sos_move_step(sos_move_t *m);          /* true: it moved, or arrived just now */

/* ---- small helpers (sos_ui.c) ---- */

sos_app_t *sos_ui_app(void);
uint32_t   sos_ui_now(void);
const char *sos_ui_tr(sos_text_id_t id);
lv_obj_t *sos_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color);
bool      sos_text_set(lv_obj_t *label, const char *text);      /* true: it changed */
int       sos_text_w(const lv_obj_t *label);
int       sos_line_top(const lv_font_t *f, int cy);
void      sos_at_left(lv_obj_t *label, int x, int cy);
void      sos_at_right(lv_obj_t *label, int right, int cy);
void      sos_at_center(lv_obj_t *label, int cx, int cy);
lv_obj_t *sos_icon(lv_obj_t *parent, const lv_image_dsc_t *src, uint32_t color, int x, int y);
lv_obj_t *sos_box(lv_obj_t *parent, int x, int y, int w, int h);
void      sos_ground(lv_obj_t *o, uint32_t color);
void      sos_show(lv_obj_t *o, bool on);

/* ---- the page as pictures, for the big movements (sos_stage.c) ---- */

typedef struct {
    lv_obj_t *head, *low;           /* the parts that move away */
    lv_obj_t *lens, *row;           /* section SOS: the lens and its row (live) */
    lv_obj_t *mid, *text_row;       /* section Custom Morse: its whole part, and its row (live) */
} sos_stage_src_t;

void sos_stage_create(lv_obj_t *parent, const sos_stage_src_t *src);
void sos_stage_destroy(void);
/* the pictures of the page as it is now; custom: with that section */
bool sos_stage_take(bool custom);
/* The next of them, where they are taken one by one ahead of a movement.
 * False: there is none left; whether they are there says sos_stage_taken() */
bool sos_stage_next(bool custom);
void sos_stage_drop(void);
bool sos_stage_taken(void);
/* the page behind a panel, dim: 0..SOS_ONE; the panel covers card_h rows from
 * card_y on */
void sos_stage_dim(int dim, int32_t card_y, int32_t card_h);
/* the panel as a picture, drawn by sos_stage_dim() while it moves; NULL: it
 * is drawn by itself again. Where the picture is higher than card_h,
 * the rows above its row `cut` are left out. False: no picture */
bool sos_stage_card(lv_obj_t *card, int32_t cut);
void sos_stage_part(int t);                         /* the way to the signal, 0..SOS_ONE of its time */
void sos_stage_return(int t);                       /* and back */
int  sos_stage_dock(int t, bool back);              /* where the Dock is then, 0..SOS_DOCK_AWAY */
void sos_stage_hide(void);
bool sos_stage_shown(void);

/* ---- the panels (sos_panel.c) ---- */

void sos_panel_create(lv_obj_t *parent);
void sos_panel_destroy(void);
void sos_panel_open(int which);
bool sos_panel_close(void);
int  sos_panel_which(void);
void sos_panel_refresh(void);
bool sos_panel_step(void);          /* true: something moves */
bool sos_panel_shown(void);

#endif
