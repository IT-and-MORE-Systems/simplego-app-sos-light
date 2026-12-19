/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Colours and sizes. The colours are the SimpleGo Phone's design tokens
 * (ui_tokens.h of the firmware), copied by value.
 */
#ifndef SOS_THEME_H
#define SOS_THEME_H

#include "lvgl.h"

#define SOS_SCREEN_W        480
#define SOS_SCREEN_H        800
#define SOS_DOCK_H          92                 /* the host's Dock, UI_DOCK_H */
#define SOS_AREA_H           (SOS_SCREEN_H - SOS_DOCK_H)
#define SOS_MARGIN          30

#define SOS_C_BACKGROUND    0x0A0A0B
#define SOS_C_SURFACE       0x161618
#define SOS_C_LINE          0x1E1E21
#define SOS_C_TILE_BORDER   0x2A2A2E
#define SOS_C_GOLD          0xD4AF37
#define SOS_C_GOLD_TOP      0xEACB6B
#define SOS_C_GOLD_LIGHT    0xFFF3C4
#define SOS_C_GOLD_FILL     0x14120C
#define SOS_C_ROW_SELECTED  0x1D1A10
#define SOS_C_TEXT          0xF2F2F2
#define SOS_C_TEXT_SECOND   0x9C9CA3
#define SOS_C_TEXT_DISABLED 0x5C5C62
#define SOS_C_WARNING       0xF2A23A
#define SOS_C_TICK_OFF      0x45454B
#define SOS_C_STATUS_DOT    0x8E8E95

#define SOS_COL(hex)        lv_color_hex(hex)

#endif
