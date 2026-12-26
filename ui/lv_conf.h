/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * LVGL configuration of the PC build. Everything not set here keeps the
 * default of lv_conf_internal.h. The Phone firmware uses LVGL 9.6.0 too;
 * its own lv_conf.h decides the colour depth and the memory there.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

/* the Phone's format: the App mixes pixels of it by hand */
#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB888

#define LV_USE_STDLIB_MALLOC    LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_STRING    LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF   LV_STDLIB_BUILTIN
#define LV_MEM_SIZE             (24 * 1024 * 1024)
/* the renderer looks through it for what should not be left there */
#ifndef __ASSEMBLY__
#include <stddef.h>
extern void *sos_pc_pool(size_t n);
#endif
#define LV_MEM_ADR              0
#define LV_MEM_POOL_ALLOC       sos_pc_pool

#define LV_USE_OS               LV_OS_NONE
#define LV_USE_LOG              0
#define LV_USE_ASSERT_NULL      1
#define LV_USE_ASSERT_MALLOC    1

/* the drawing the App uses: rectangles, images, text, gradients, shadows */
#define LV_DRAW_SW_COMPLEX      1
#define LV_USE_DRAW_SW          1

/* the App takes the page as pictures for its big movements */
#define LV_USE_SNAPSHOT         1

/* PNG writing for the screenshots (the bundled lodepng), JPEG reading for the
 * lens (the bundled TJpgDec; on the Phone the host decodes) */
#define LV_USE_LODEPNG          1
#define LV_USE_TJPGD            1

/* the fallback font; the App uses its own Inter fonts */
#define LV_FONT_MONTSERRAT_14   1
#define LV_FONT_DEFAULT         &lv_font_montserrat_14

#define LV_BUILD_EXAMPLES       0
#define LV_BUILD_DEMOS          0
#define LV_USE_DEMO_WIDGETS     0

/* not used by the App: keeps the build short */
#define LV_USE_VECTOR_GRAPHIC   0
#define LV_USE_THORVG_INTERNAL  0
#define LV_USE_THORVG_EXTERNAL  0
#define LV_USE_SVG              0

#endif /* LV_CONF_H */
