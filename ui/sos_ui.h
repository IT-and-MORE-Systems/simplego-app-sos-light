/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The App's LVGL screens: SOS tab, Custom Morse tab, profile choice and the
 * signalling screen. It only draws and forwards touches: every decision is
 * the App controller's (core/include/sos_app.h).
 */
#ifndef SOS_UI_H
#define SOS_UI_H

#include "lvgl.h"
#include "sos_app.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    void (*on_close)(void *ctx);     /* the chevron: the host closes the App */
    void *ctx;
    bool  dock_mock;                 /* draw the static copy of the host Dock (PC only) */
} sos_ui_cfg_t;

/* Build the App on `screen` (480 x 800). The UI takes over the controller's
 * on_light / on_change hooks. One instance. */
void sos_ui_create(lv_obj_t *screen, sos_app_t *app, const sos_ui_cfg_t *cfg);

/* Re-read the controller and update every widget (texts follow the language). */
void sos_ui_refresh(void);

/* for the PC scenario */
lv_obj_t *sos_ui_textarea(void);
bool      sos_ui_menu_open(void);
bool      sos_ui_flash_visible(void);
int       sos_ui_hold_fill_permille(void);      /* the gold fill of "Hold GO to signal", 0..1000 */
bool      sos_ui_translit_note_visible(void);   /* the note under the field */
bool      sos_ui_flash_is_white(void);
int       sos_ui_pattern_rows(void);
int       sos_ui_pattern_unit(void);

#ifdef __cplusplus
}
#endif
#endif
