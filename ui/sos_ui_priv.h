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
#define Y_TAB_LINE      121     /* the gold line under a section's name, 2 high */
#define HOLD_CY         178     /* "Hold GO ...", from Y_LOW on, */
#define HOLD_Y1         156     /* and the rows that only it is in */
#define HOLD_Y2         198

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
int        sos_ui_place(void);              /* where the chosen section is */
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
    lv_obj_t *pane[SOS_PLACES];     /* the sections, */
    lv_obj_t *lens[SOS_PLACES];     /* their lens, NULL: none, */
    lv_obj_t *row[SOS_PLACES];      /* and their row; both live */
} sos_stage_src_t;

/* The page parts while its section still slides to its place (the flashlight
 * from another section). */
typedef struct {
    int dx;                         /* so far the section is from its place, to the right */
    int line_l, line_r;             /* the gold line under the names, from and up to */
    unsigned hold;                  /* the opacity of "Hold GO ...", 0..256 */
} sos_stage_slide_t;

void sos_stage_create(lv_obj_t *parent, const sos_stage_src_t *src);
void sos_stage_destroy(void);
/* the pictures of the page as it is now, with the section at this place */
bool sos_stage_take(int place);
/* The next of them, where they are taken one by one ahead of a movement: the
 * section, the low part, the head. beside: the place whose section still
 * shows beside it, -1: none. False: there is none left; whether they are
 * there says sos_stage_taken() */
bool sos_stage_next(int place, int beside);
void sos_stage_drop(void);
bool sos_stage_taken(void);
/* What else the pixel engine needs for the way of the lens (46 KB of fast RAM,
 * so not earlier than that). Else the first frame of the way takes it. */
void sos_stage_ready(void);
/* the page behind a panel, dim: 0..SOS_ONE; the panel covers card_h rows from
 * card_y on */
void sos_stage_dim(int dim, int32_t card_y, int32_t card_h);
/* the panel as a picture, drawn by sos_stage_dim() while it moves; NULL: it
 * is drawn by itself again. Where the picture is higher than card_h,
 * the rows above its row `cut` are left out. False: no picture */
bool sos_stage_card(lv_obj_t *card, int32_t cut);
/* the way to the light, 0..SOS_ONE of its time; s NULL: the section is in its place */
void sos_stage_part(int t, const sos_stage_slide_t *s);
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
