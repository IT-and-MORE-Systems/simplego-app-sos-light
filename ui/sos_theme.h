/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Colours and sizes.
 */
#ifndef SOS_THEME_H
#define SOS_THEME_H

#include "lvgl.h"

#define SOS_SCREEN_W        480
#define SOS_SCREEN_H        800
#define SOS_DOCK_H          92                 /* the host's Dock, UI_DOCK_H */
#define SOS_AREA_H           (SOS_SCREEN_H - SOS_DOCK_H)
#define SOS_MARGIN          30

/* the page, as its template has it (page-2.html, Apps 18) */
#define SOS_C_BACKGROUND    0x0A0A0B
#define SOS_C_SURFACE       0x161618        /* the text field */
#define SOS_C_LINE          0x1E1E21
#define SOS_C_TILE_BORDER   0x2A2A2E
#define SOS_C_GOLD          0xD4AF37
#define SOS_C_GOLD_TOP      0xE9CC69        /* gold text and icons */
#define SOS_C_TEXT          0xF2F2F2
#define SOS_C_TEXT_SECOND   0x9C9CA3
#define SOS_C_TEXT_DISABLED 0x5C5C62
#define SOS_C_WARNING       0xF2A23A
#define SOS_C_TICK_OFF      0x4A4A50
#define SOS_C_STATUS_DOT    0xA9C4A4
/* the panels */
#define SOS_C_PANEL         0x0F0F11
#define SOS_C_PANEL_EDGE    0x6B5418
#define SOS_C_ROW_SELECTED  0x1C1810
#define SOS_C_WARN_LINE     0xE0A040
#define SOS_C_SEGMENTS      0x19191C
#define SOS_C_SEGMENT_TEXT  0xC9C9CE
#define SOS_C_KNOB_TOP      0xEACB6B
#define SOS_C_KNOB_TEXT     0x1A160C
#define SOS_C_NUMBER        0xF5E3AC

#define SOS_COL(hex)        lv_color_hex(hex)

#endif
