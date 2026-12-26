/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The App's LVGL screens: the page with its two sections side by side, the
 * two panels, and the way to the signal and back. It draws, moves and
 * forwards touches: every decision is the App controller's
 * (core/include/sos_app.h).
 */
#ifndef SOS_UI_H
#define SOS_UI_H

#include "lvgl.h"
#include "sos_app.h"
#include "sos_lens.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void *ctx;
    void (*on_close)(void *ctx);     /* the chevron: the host closes the App */
    sos_decode_t decode;             /* the lens pictures (JPEG) */
    void (*keyboard_away)(void *ctx);   /* the field is left; NULL: there is none */
    /* the host's Dock goes down by px (0: in its place, SOS_DOCK_AWAY: gone),
     * and the App may draw where it was. NULL: it stays */
    void (*dock_shift)(void *ctx, int px);
    /* something moves: frames at the display's rate. NULL: as it is */
    void (*every_frame)(void *ctx, bool on);
    const sos_tools_t *tools;        /* what makes the drawing fast, read once; NULL: nothing */
    /* The host's lamp (the backlight over a white screen without anything on
     * it): every edge of the light, and `armed` when the lamp is dark and the
     * first edge is known. NULL (PC): the App's own white and black. */
    void (*light)(void *ctx, bool on, uint32_t t_ms);
    void (*armed)(void *ctx);
    bool dock_mock;                  /* draw the static copy of the host's Dock (PC only) */
} sos_ui_cfg_t;

#define SOS_DOCK_AWAY   110

/* Build the App on `screen` (480 wide; 708 high above the Dock, 800 while the
 * Dock is away). The UI takes over the controller's hooks. One instance. */
void sos_ui_create(lv_obj_t *screen, sos_app_t *app, const sos_ui_cfg_t *cfg);

/* Re-read the controller and update what changed. */
void sos_ui_refresh(void);

/* The UI goes: its timer is deleted, its pictures are freed and the
 * controller's hooks are taken back. The host deletes `screen` itself. */
void sos_ui_destroy(void);

/* The signal is over, before the host takes its lamp away: the first picture
 * of the way back (dark) is there. */
void sos_ui_signal_over(void);

/* An open panel closes (the host's way back). False: none was open. */
bool sos_ui_panel_close(void);

/* GO is pressed: its hold begins. False: a panel was open, it goes, and this
 * press does nothing more. */
bool sos_ui_go_down(void);

lv_obj_t *sos_ui_textarea(void);

/* the sections from left to right; their numbers in the App are others (sos_tab_t) */
enum { SOS_AT_SOS = 0, SOS_AT_LIGHT, SOS_AT_TEXT, SOS_PLACES };

/* for the PC scenario */
enum { SOS_PANEL_NONE = 0, SOS_PANEL_POWER, SOS_PANEL_END };
int       sos_ui_panel(void);
bool      sos_ui_moving(void);
bool      sos_ui_flash_visible(void);
bool      sos_ui_flash_is_white(void);
int       sos_ui_hold_fill_permille(void);      /* the gold fill of "Hold GO to signal", 0..1000 */
bool      sos_ui_translit_note_visible(void);   /* the note under the field */
int       sos_ui_section_permille(void);        /* 0: SOS, 1000: Flashlight, 2000: Custom Morse */
lv_obj_t *sos_ui_text_row(void);                /* the row of "Custom Morse" */
const sos_lamp_view_t *sos_ui_lamp(int place);
int       sos_ui_name_gap(void);                /* between two names of sections */
void      sos_ui_name(int place, int *x1, int *x2);     /* the gold line under one */
const char *sos_ui_hold_line(int *opa);         /* "Hold GO ..." and how far it shows, 0..1024 */

#ifdef __cplusplus
}
#endif
#endif /* SOS_UI_H */
