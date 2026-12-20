/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * MOCK OF THE HOST'S DOCK. The Dock (the side handles, GO with its chevrons,
 * the starry sky) is part of the SimpleGo Phone host, not of this App. This
 * static copy only exists so the PC screenshots can be judged as a whole
 * screen. On the device it is not built: the host draws the Dock and passes
 * GO's press and release to the App (sos_app_go_down / sos_app_go_up).
 *
 * The look follows the Dock reference (template release 1, sections 2 and 3):
 * see tools/gen_dock.py for every value and tools/check_dock.py for the
 * measurement of the render against them.
 */
#ifndef SOS_DOCK_MOCK_H
#define SOS_DOCK_MOCK_H

#include "lvgl.h"

typedef struct {
    void (*go_down)(void *ctx);
    void (*go_up)(void *ctx);
    void *ctx;
} sos_dock_cbs_t;

/* the Dock's starry sky: created first, so a flashing overlay can cover it */
lv_obj_t *sos_dock_mock_bg(lv_obj_t *parent);
/* GO, its chevrons and the two handles: created last, they stay on top of
 * the flash. While GO is pressed it shows the Phone's press look (scale 0.92). */
void sos_dock_mock_controls(lv_obj_t *parent, const sos_dock_cbs_t *cbs);
void sos_dock_mock_go_center(int *x, int *y);

#endif
