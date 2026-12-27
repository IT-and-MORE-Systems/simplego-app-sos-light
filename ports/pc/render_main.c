/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * PC renderer and UI scenario. LVGL draws into a memory buffer (no window);
 * a scripted pointer taps and holds on the real widgets; a fake host takes
 * the power requests. Every screen is written as a PNG, and every gesture
 * is checked: the program exits non-zero if the UI does not behave.
 *
 *   sos_render OUTPUT_DIR [PART]   the scenario, English and German; PART: only
 *                                  en, de or ways (they can run side by side)
 *   sos_render --ref OUTPUT_DIR    the page in the states that are compared
 *                                  with its template page
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#else
#include <sys/stat.h>
#endif

#include "lodepng.h"
#include "lvgl.h"
#include "src/libs/tjpgd/tjpgd.h"

#include "fake_host.h"
#include "sos_app.h"
#include "sos_dock_mock.h"
#include "sos_row.h"
#include "sos_theme.h"
#include "sos_ui.h"

#define W SOS_SCREEN_W
#define H SOS_SCREEN_H

/* where the names of the sections take a tap, in both languages */
#define NAME_SOS    60
#define NAME_LIGHT  180
#define NAME_TEXT   380

static uint32_t g_ms = 1000;
static uint8_t *g_buf;                 /* RGB888 as LVGL has it (B, G, R), W x H */
static lv_display_t *g_disp;
static struct { int x, y; bool down; } g_ptr;
static int g_fails, g_checks;
static const char *g_dir = ".";
static const char *g_prefix = "";
static fake_host_t g_host;
static sos_app_t g_app;
static int g_closed;

/* LVGL's memory, all of it */
static uint8_t *g_pool;
static size_t g_pool_n;
void *sos_pc_pool(size_t n);
void *sos_pc_pool(size_t n)
{
    g_pool_n = n;
    return g_pool = calloc(1, n);
}

static uint32_t tick_cb(void) { return g_ms; }
static uint32_t clock_cb(void *ctx) { (void)ctx; return g_ms; }
static void flush_cb(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
    (void)a; (void)px;
    lv_display_flush_ready(d);
}
static void ptr_read(lv_indev_t *i, lv_indev_data_t *d)
{
    (void)i;
    d->point.x = g_ptr.x;
    d->point.y = g_ptr.y;
    d->state = g_ptr.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void check(bool ok, const char *what)
{
    g_checks++;
    if (!ok) { g_fails++; printf("  FAIL: %s%s\n", g_prefix, what); }
    else printf("  ok  : %s%s\n", g_prefix, what);
}

/* one ms at a time, for the places in the film */
static void fine(uint32_t ms)
{
    while (ms--) {
        g_ms++;
        lv_timer_handler();
    }
}

static void step(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        g_ms += 5;
        lv_timer_handler();
    }
}

/* the rows y0 .. y0 + h - 1 of the screen, the whole width */
static void shot_rows(const char *name, int y0, int h)
{
    char path[512];
    lv_refr_now(NULL);
    static uint8_t rgba[W * H * 4];
    for (int i = 0; i < W * h; i++) {
        const uint8_t *src = g_buf + ((size_t)y0 * W + (size_t)i) * 3;
        rgba[i * 4 + 0] = src[2];
        rgba[i * 4 + 1] = src[1];
        rgba[i * 4 + 2] = src[0];
        rgba[i * 4 + 3] = 255;
    }
    snprintf(path, sizeof path, "%s/%s-%s.png", g_dir, g_prefix, name);
    unsigned char *png = NULL;
    size_t png_n = 0;
    unsigned err = lodepng_encode32(&png, &png_n, rgba, W, h);
    FILE *f = err ? NULL : fopen(path, "wb");
    bool ok = f && fwrite(png, 1, png_n, f) == png_n;
    if (f) fclose(f);
    lv_free(png);          /* LVGL's lodepng allocates with lv_malloc */
    printf("  shot: %s%s\n", path, ok ? "" : " (WRITE FAILED)");
    if (!ok) g_fails++;
}

static void shot(const char *name) { shot_rows(name, 0, H); }

static void press(int x, int y) { g_ptr.x = x; g_ptr.y = y; g_ptr.down = true; step(60); }
static void release(void) { g_ptr.down = false; step(60); }
static void tap(int x, int y) { press(x, y); release(); }

/* a finger from x to `to` in steps of 20 ms, and away */
static void swipe(int x, int to, int by)
{
    press(x, 330);
    for (; by > 0 ? x <= to : x >= to; x += by) { g_ptr.x = x; step(20); }
    release();
}

/* a tap on "Flashlight", up to the moment it is one */
static void tap_light(void)
{
    press(NAME_LIGHT, 98);
    g_ptr.down = false;
    for (int i = 0; i < 20 && g_app.phase == SOS_PH_PAGE; i++) step(5);
}

static void close_cb(void *ctx) { (void)ctx; g_closed++; }

/* the lens pictures: LVGL's TJpgDec here, the host's decoder on the Phone */
typedef struct {
    const uint8_t *in;
    size_t left;
    uint8_t *out;
    unsigned w;
} jpg_t;

static size_t jpg_in(JDEC *jd, uint8_t *buf, size_t n)
{
    jpg_t *j = jd->device;
    if (n > j->left) n = j->left;
    if (buf) memcpy(buf, j->in, n);
    j->in += n;
    j->left -= n;
    return n;
}

static int jpg_out(JDEC *jd, void *px, JRECT *r)
{
    jpg_t *j = jd->device;
    const uint8_t *s = px;
    size_t n = (size_t)(r->right - r->left + 1) * 3;
    for (unsigned y = r->top; y <= r->bottom; y++, s += n) memcpy(j->out + (y * j->w + r->left) * 3, s, n);
    return 1;
}

static bool decode(void *ctx, const uint8_t *jpeg, size_t len, uint16_t w, uint16_t h, uint8_t *out)
{
    (void)ctx;
    static uint8_t pool[8192];
    JDEC jd;
    jpg_t j = { jpeg, len, out, w };
    return jd_prepare(&jd, jpg_in, pool, sizeof pool, &j) == JDR_OK && jd.width == w && jd.height == h &&
           jd_decomp(&jd, jpg_out, 0) == JDR_OK;
}

/* the Phone's pixel engine in plain C (sg_app_pixels_t): its alpha has 255
 * steps, its scale 1/16. Off unless asked for. */
static bool g_engine;
static int g_jobs;

static bool engine(void *ctx, const sos_job_t *j)
{
    (void)ctx;
    if (!j) return true;
    if (!g_engine) return false;
    g_jobs++;
    int s = j->scale16 ? j->scale16 : 16, w = j->w * s / 16, h = j->h * s / 16;
    unsigned t = j->mix * 255u / 256u;
    const uint8_t c[3] = { (uint8_t)j->colour, (uint8_t)(j->colour >> 8), (uint8_t)(j->colour >> 16) };
    if (((uintptr_t)j->to_w * (uintptr_t)j->to_h * 3) % 128 || j->to_x < 0 || j->to_y < 0 || j->to_x + w > j->to_w || j->to_y + h > j->to_h ||
        (j->from && (j->x < 0 || j->y < 0 || j->x + j->w > j->from->w || j->y + j->h > j->from->h))) {
        check(false, "a job for the pixel engine lies inside its pictures");
        return false;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *d = j->to + ((size_t)(j->to_y + y) * (size_t)j->to_w + (size_t)(j->to_x + x)) * 3;
            for (int k = 0; k < 3; k++) {
                if (!j->from) { d[k] = c[k]; continue; }
                if (s != 16) {
                    float fx = ((float)x + 0.5f) * 16.0f / (float)s - 0.5f, fy = ((float)y + 0.5f) * 16.0f / (float)s - 0.5f;
                    int x0 = fx < 0 ? 0 : (int)fx, y0 = fy < 0 ? 0 : (int)fy;
                    int x1 = LV_MIN(x0 + 1, j->w - 1), y1 = LV_MIN(y0 + 1, j->h - 1);
                    float ax = LV_MAX(fx - (float)x0, 0.0f), ay = LV_MAX(fy - (float)y0, 0.0f);
#define SRC(X, Y) (float)sos_pic_row(j->from, j->y + (Y))[(j->x + (X)) * 3 + k]
                    d[k] = (uint8_t)((SRC(x0, y0) * (1 - ax) + SRC(x1, y0) * ax) * (1 - ay) +
                                     (SRC(x0, y1) * (1 - ax) + SRC(x1, y1) * ax) * ay + 0.5f);
                    continue;
                }
                unsigned a = sos_pic_row(j->from, j->y + y)[(j->x + x) * 3 + k];
                unsigned b = j->over ? sos_pic_row(j->over, j->y + y)[(j->x + x) * 3 + k] : c[k];
                d[k] = (uint8_t)((a * (255u - t) + b * t + 127u) / 255u);
            }
        }
    return true;
}

static int g_fast;

static void *fast(void *ctx, void *p, size_t n)
{
    (void)ctx;
    g_fast += n ? 1 : -1;
    if (n) return malloc(n);
    free(p);
    return NULL;
}

static void build(sos_lang_t lang)
{
    g_closed = 0;
    sos_ui_destroy();
    lv_obj_clean(lv_screen_active());
    fake_host_init(&g_host, 55);
    sos_app_cfg_t cfg = { .clock = { clock_cb, NULL }, .host = fake_host_iface(&g_host), .lang = lang };
    sos_app_init(&g_app, &cfg);
    lv_obj_t *scr = lv_screen_active();
    const sos_tools_t tools = { .engine = engine, .fast = fast };
    sos_ui_cfg_t uc = { .on_close = close_cb, .decode = decode, .tools = g_engine ? &tools : NULL, .dock_mock = true };
    sos_ui_create(scr, &g_app, &uc);
    /* a steady caret for the pictures */
    lv_obj_set_style_anim_duration(sos_ui_textarea(), 0, LV_PART_CURSOR);
    lv_timer_reset(lv_indev_get_read_timer(lv_indev_get_next(NULL)));       /* the finger is read at the same moments each time */
    step(100);
}

/* The Dock alone, on a black screen: the picture that tools/check_dock.py
 * measures against the reference values. 20 rows above the Dock are kept
 * (GO's glow reaches into them). */
#define DOCK_MARGIN_ROWS 20
static void dock_alone(void)
{
    g_prefix = "dock";
    printf("== dock alone\n");
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    (void)sos_dock_mock_bg(scr);
    sos_dock_cbs_t cbs = { NULL, NULL, NULL };
    sos_dock_mock_controls(scr, &cbs);
    step(50);
    int gx, gy;
    sos_dock_mock_go_center(&gx, &gy);
    shot_rows("alone", SOS_AREA_H - DOCK_MARGIN_ROWS, SOS_DOCK_H + DOCK_MARGIN_ROWS);
    press(gx, gy);
    shot_rows("alone-pressed", SOS_AREA_H - DOCK_MARGIN_ROWS, SOS_DOCK_H + DOCK_MARGIN_ROWS);
    release();
    check(true, "the Dock alone is rendered (at rest and with GO pressed)");
}

/* ---- the page in the states of its template --------------------------------- */

/* to the place t of the film on the page (ms from its beginning) */
static void film(uint32_t t)
{
    static sos_marks_t m;
    const bool text = g_app.tab == SOS_TAB_CUSTOM;
    const int i = text ? SOS_AT_TEXT : SOS_AT_SOS;
    sos_marks_of(&m, text ? &g_app.seq_custom : &g_app.seq_sos);
    /* a pass ends, then it goes dim 1000 ms after the next one began */
    while (sos_ui_lamp(i)->row != SOS_ROW_REST) step(5);
    while (sos_ui_lamp(i)->row == SOS_ROW_REST) fine(1);
    uint32_t len = sos_film_length(&m), at = SOS_FILM_REST_MS + 1;
    while (at < t) { fine(1); at++; }
    if (at > t) {
        step((len - at + t) / 5 * 5);
        fine((len - at + t) % 5);
    }
}

static void set_ruler(int percent) { press(30 + 1 + (percent - 10) * 364 / 90, 504); }

static void references(void)
{
    g_prefix = "ref";
    build(SOS_LANG_EN);
    lv_textarea_set_text(sos_ui_textarea(), "SOS 12 HELP");
    step(2000);
    const uint32_t dash = 1320 + 320 * 6 + 480;
    film(100); shot("rest");
    film(dash); shot("dash");
    film(1320 + 40); shot("dot-in-40");
    film(1160); shot("dim-160");
    tap(NAME_TEXT, 98); step(1000);
    film(100); shot("custom");
    film(1320 + 160); shot("custom-dot");
    tap(NAME_SOS, 98); step(1000);
    static const int pc[4] = { 10, 40, 80, 100 };
    for (int i = 0; i < 4; i++) {
        char nm[32];
        set_ruler(pc[i]); step(400);
        check(g_app.brightness == pc[i], "the ruler is where the template has it");
        snprintf(nm, sizeof nm, "ruler-%d", pc[i]);
        shot(nm);
        release();
    }
    tap(NAME_TEXT, 98); step(1000);
    set_ruler(40); step(400); shot("ruler-custom-40"); release();
    tap(NAME_SOS, 98); step(1000);
    set_ruler(30); release(); step(1500);
    film(dash); shot("dash-30");
    film(100); shot("rest-30");
    set_ruler(80); release(); step(1500);
    tap(240, 565); step(1200); shot("panel-power");
    tap(240, 200); step(1000);
    tap(240, 659); step(1200); shot("panel-end");
    tap(390, 562); step(600); shot("panel-end-custom");

    /* the flashlight, against page-3.html, in both languages */
    for (int l = 0; l < 2; l++) {
        char nm[32];
        build(l ? SOS_LANG_DE : SOS_LANG_EN);
        lv_textarea_set_text(sos_ui_textarea(), "SOS 12 HELP");
        step(2000);
        press(400, 330);
        for (int x = 400; x >= 100; x -= 20) { g_ptr.x = x; step(20); }
        release(); step(900);
        static const int at[4] = { 80, 10, 40, 100 };
        for (int i = 0; i < 4; i++) {
            if (i) { set_ruler(at[i]); step(400); }
            snprintf(nm, sizeof nm, "%s-light-%d", l ? "de" : "en", at[i]);
            shot(nm);
            if (i) release();
        }
        set_ruler(80); release(); step(1500);
        /* the strip at a quarter, half and three quarters of both ways: held by a finger */
        static const struct { int from, x, to; const char *nm; } k[6] = {
            { NAME_SOS, 400, 280, "q" }, { NAME_SOS, 400, 160, "h" }, { NAME_SOS, 440, 80, "t" },
            { NAME_TEXT, 40, 400, "q2" }, { NAME_TEXT, 40, 280, "h2" }, { NAME_TEXT, 40, 160, "t2" } };
        for (int i = 0; i < 6; i++) {
            tap(k[i].from, 98); step(1000);
            press(k[i].x, 330);
            for (int x = k[i].x; x != k[i].to; x += k[i].to > x ? 10 : -10) { g_ptr.x = x; step(10); }
            g_ptr.x = k[i].to; step(500);
            snprintf(nm, sizeof nm, "%s-strip-%s", l ? "de" : "en", k[i].nm);
            shot(nm);
            release(); step(800);
        }
    }
}

/* ---- the scenario ------------------------------------------------------------- */

static int count(uint32_t rgb, int x1, int y1, int x2, int y2, int tol)
{
    int n = 0;
    lv_refr_now(NULL);
    for (int y = y1; y < y2; y++)
        for (int x = x1; x < x2; x++) {
            const uint8_t *p = g_buf + ((size_t)y * W + (size_t)x) * 3;
            n += abs(p[2] - (int)(rgb >> 16 & 255)) <= tol && abs(p[1] - (int)(rgb >> 8 & 255)) <= tol &&
                 abs(p[0] - (int)(rgb & 255)) <= tol;
        }
    return n;
}

/* ---- what the user wrote is gone with the page ----------------------------------- */

#define SIGN_W 60
/* how often a piece of the screen (SIGN_W pixels from (x, y) on) is in LVGL's memory */
static int found(const uint8_t sign[SIGN_W * 3])
{
    int n = 0;
    for (size_t i = 0; i + SIGN_W * 3 <= g_pool_n; i++)
        if (g_pool[i] == sign[0] && memcmp(g_pool + i, sign, SIGN_W * 3) == 0) n++;
    return n;
}

static void sign(uint8_t out[SIGN_W * 3], int x, int y)
{
    lv_refr_now(NULL);
    memcpy(out, g_buf + ((size_t)y * W + (size_t)x) * 3, SIGN_W * 3);
}

static void wiped(void)
{
    static uint8_t field[SIGN_W * 3], row[SIGN_W * 3];
    g_prefix = "";
    printf("== what is left of a text\n");
    build(SOS_LANG_EN);
    lv_textarea_set_text(sos_ui_textarea(), "SOS 12 HELP");
    step(1500);
    tap(NAME_TEXT, 98);
    step(900);
    film(100);
    sign(field, 50, 159);
    sign(row, 200, 338);
    check(found(row) >= 1, "the Morse row is a picture");
    check(found(field) == 0, "the field is none");
    tap(240, 659);
    step(1500);
    check(found(field) == 1, "behind a panel the section is a picture, with the text");
    tap(240, 100);
    step(1500);
    check(found(field) == 0, "it is overwritten when the panel goes");
    tap_light();
    check(found(field) == 1, "on the way to the flashlight it is one again");
    while (!sos_ui_flash_visible()) step(5);
    check(found(field) == 0, "it is overwritten when the light is on");
    tap(200, 300); tap(200, 300); step(1000);
    int gx, gy;
    sos_dock_mock_go_center(&gx, &gy);
    tap(NAME_TEXT, 98); step(1000);
    press(gx, gy); step(SOS_HOLD_MS + 100);
    check(found(field) == 1 && g_app.phase == SOS_PH_PARTING, "GO held: the section is a picture");
    release();
    sos_ui_destroy();                   /* closed in the middle of the way */
    lv_obj_clean(lv_screen_active());
    check(found(field) == 0 && found(row) == 0, "the page is closed: neither the field nor the Morse row is left");
}

/* every movement at the same moments, with the pixel engine and without */
#define SAME_N 90
static uint8_t *g_seen[SAME_N];
static int g_at;

static void look(const char *what)
{
    lv_refr_now(NULL);
    size_t n = (size_t)W * SOS_AREA_H * 3;
    if (getenv("SOS_LOOK")) { char nm[64]; snprintf(nm, sizeof nm, "look-%d-%02d", g_engine, g_at); shot(nm); }
    if (g_at >= SAME_N) {
        check(false, "there is room for one more picture");
        return;
    }
    if (!g_engine) {
        g_seen[g_at] = malloc(n);
        memcpy(g_seen[g_at++], g_buf, n);
        return;
    }
    long sum = 0, far = 0;
    for (size_t i = 0; i < n; i++) {
        int d = abs(g_buf[i] - g_seen[g_at][i]);
        sum += d;
        far += d > 48;
    }
    free(g_seen[g_at++]);
    double mean = (double)sum / (double)n, bad = 100.0 * (double)far / (double)n;
    if (mean > 0.5) printf("  (%s: mean difference %.2f, %.2f %% differ by more than 48)\n", what, mean, bad);
    check(mean < 8.0 && bad < 2.5, what);        /* the engine's scale has steps: the rings of the glass lie a little beside */
}

static void same_ways(void)
{
    g_prefix = "";
    int gx, gy;
    sos_dock_mock_go_center(&gx, &gy);
    for (int k = 0; k < 2; k++) {
        g_engine = k == 1;
        g_at = 0;
        g_ms = 1000;
        printf("== movements %s the pixel engine\n", k ? "with" : "without");
        build(SOS_LANG_EN);
        step(1200);
        film(1320 + 40); look("a dot half lit");
        film(1320 + 320 * 6 + 480); look("a dash lit");
        film(1160); look("half dim");
        set_ruler(100); step(300); look("the ruler at 100 %");
        set_ruler(40); step(300); look("the ruler at 40 %"); set_ruler(80); release(); step(1500);
        tap(240, 565); step(200); look("a panel rises"); step(800); look("a panel stands");
        tap(240, 100); step(150); look("a panel goes"); step(800);
        press(gx, gy); step(SOS_HOLD_MS - 60);
        for (int i = 0; i < 11; i++) { step(50); if (g_app.phase == SOS_PH_PARTING) look("the page parts"); }
        release();
        while (!g_app.flashed) step(5);
        step(700);
        tap(240, 400); tap(240, 400);
        for (int i = 0; i < 9; i++) { step(80); if (g_app.phase == SOS_PH_RETURN) look("the page comes back"); }
        step(1000);
        lv_textarea_set_text(sos_ui_textarea(), "SOS 12 HELP");
        tap(NAME_TEXT, 98); step(1000);
        tap(240, 659); step(300); look("a panel over Custom Morse"); step(700);
        tap(390, 562); step(20); look("the own time opens"); step(700); look("the own time is open");
        tap(100, 436); step(20); look("the own time closes"); step(700); look("the own time is closed");
        tap(240, 100); step(1000);
        press(gx, gy); step(SOS_HOLD_MS - 60 + 150); look("Custom Morse parts"); step(200); look("Custom Morse parts, later");
        release();
        step(2000);
        tap(240, 400); tap(240, 400); step(1000);
        for (int f = 0; f < 2; f++) {           /* into the light, from both sides */
            tap(f ? NAME_SOS : NAME_TEXT, 98); step(1000);
            tap_light();
            for (int i = 0; i < 13; i++) { step(50); if (g_app.phase == SOS_PH_PARTING) look("the page opens into light"); }
            step(400);
            tap(240, 400); tap(240, 400);
            for (int i = 0; i < 4; i++) { step(160); if (g_app.phase == SOS_PH_RETURN) look("the flashlight comes back"); }
            step(1000);
        }
        tap(NAME_SOS, 98); step(1000);
        swipe(300, 180, -30); step(60); tap(330, 270);
        for (int i = 0; i < 6; i++) { step(40); if (g_app.phase == SOS_PH_PARTING) look("the lamp far from its place"); }
        step(1000);
        tap(240, 400); tap(240, 400); step(1000);
    }
    check(g_jobs > 200, "the engine was used");
    check(g_fast == 0, "and the fast RAM is given back");
    g_engine = false;
}

/* ---- the page in the Phone ----------------------------------------------------
 * There the App's page ends above the Dock, the Dock is no part of it, and only
 * what changed is drawn again: a frame that writes over the Dock stays on the
 * glass. The buffer is looked at as it is, nothing more is drawn for the look. */

static lv_obj_t *g_page, *g_scr;
static int g_dock_px;                   /* the Dock is down by this */
static uint8_t g_dock_rest[W * SOS_DOCK_H * 3];

static void phone_shift(void *ctx, int px)
{
    (void)ctx;
    if (!g_dock_px != !px) {
        lv_obj_set_height(g_page, px ? H : SOS_AREA_H);
        lv_obj_set_height(g_scr, px ? H : SOS_AREA_H);
    }
    g_dock_px = px;
    sos_dock_mock_shift(px);
}

static void phone_go_down(void *ctx) { (void)ctx; (void)sos_ui_go_down(); }
static void phone_go_up(void *ctx) { (void)ctx; sos_app_go_up(&g_app); }

/* rows of the Dock that are not on the glass where it stands; without GO, that
 * is smaller under the finger */
static int dock_lost(void)
{
    int lost = 0;
    for (int y = SOS_AREA_H + g_dock_px; y < H; y++) {
        const uint8_t *is = g_buf + (size_t)y * W * 3, *was = g_dock_rest + (size_t)(y - g_dock_px - SOS_AREA_H) * W * 3;
        lost += memcmp(is, was, 180 * 3) != 0 || memcmp(is + 300 * 3, was + 300 * 3, 180 * 3) != 0;
    }
    return lost;
}

static int g_lost;                      /* frames with a part of it missing */

static void phone_run(uint32_t ms)
{
    for (uint32_t t = 0; t < ms; t += 5) {
        g_ms += 5;
        lv_timer_handler();
        lv_refr_now(NULL);              /* what is due, no more: a whole frame of what moved */
        if (!sos_app_signalling(&g_app) && dock_lost()) g_lost++;
    }
}

static void phone_tap(int x, int y)
{
    g_ptr.x = x; g_ptr.y = y; g_ptr.down = true; phone_run(60);
    g_ptr.down = false; phone_run(60);
}

static void phone_hold(int x, int y, uint32_t ms)
{
    g_ptr.x = x; g_ptr.y = y; g_ptr.down = true; phone_run(ms);
    g_ptr.down = false; phone_run(60);
}

/* on the way there, back again and at rest */
static void dock_there(const char *way, bool lit)
{
    char what[128];
    snprintf(what, sizeof what, "%s: there is light", way);
    check(sos_app_signalling(&g_app) == lit, what);
    if (g_lost) printf("  (%d frames without the whole Dock on the way there)\n", g_lost);
    snprintf(what, sizeof what, "%s: the Dock goes down whole", way);
    check(!g_lost, what);
    g_lost = 0;
    if (lit) {
        phone_tap(240, 400);
        phone_tap(240, 400);
    }
    phone_run(1500);
    if (g_lost) printf("  (%d frames without the whole Dock on the way back)\n", g_lost);
    snprintf(what, sizeof what, "%s: the Dock comes back whole", way);
    check(!g_lost, what);
    snprintf(what, sizeof what, "%s: and stands there after it", way);
    check(g_app.phase == SOS_PH_PAGE && !g_dock_px && !dock_lost(), what);
    g_lost = 0;
}

static void phone(bool engine_on)
{
    int gx, gy;
    g_engine = engine_on;
    printf("== the page in the Phone, %s the pixel engine\n", engine_on ? "with" : "without");
    g_prefix = engine_on ? "phone-engine-" : "phone-";
    sos_ui_destroy();
    lv_obj_clean(lv_screen_active());
    lv_display_set_buffers(g_disp, g_buf, NULL, (uint32_t)W * H * 3, LV_DISPLAY_RENDER_MODE_DIRECT);
    fake_host_init(&g_host, 55);
    const sos_app_cfg_t cfg = { .clock = { clock_cb, NULL }, .host = fake_host_iface(&g_host), .lang = SOS_LANG_EN };
    sos_app_init(&g_app, &cfg);
    lv_obj_set_scrollable(lv_screen_active(), false);       /* the Dock goes out of it */
    g_page = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(g_page);
    lv_obj_set_size(g_page, W, SOS_AREA_H);
    lv_obj_set_scrollable(g_page, false);
    g_scr = lv_obj_create(g_page);
    const sos_tools_t tools = { .engine = engine, .fast = fast };
    const sos_ui_cfg_t uc = { .on_close = close_cb, .decode = decode, .tools = g_engine ? &tools : NULL, .dock_shift = phone_shift };
    sos_ui_create(g_scr, &g_app, &uc);
    lv_obj_set_size(g_scr, W, SOS_AREA_H);
    lv_obj_set_style_anim_duration(sos_ui_textarea(), 0, LV_PART_CURSOR);
    const sos_dock_cbs_t cbs = { phone_go_down, phone_go_up, NULL };
    (void)sos_dock_mock_bg(lv_screen_active());
    sos_dock_mock_controls(lv_screen_active(), &cbs);
    sos_dock_mock_go_center(&gx, &gy);
    g_dock_px = 0;
    step(1500);
    memcpy(g_dock_rest, g_buf + (size_t)SOS_AREA_H * W * 3, sizeof g_dock_rest);
    check(g_dock_rest[(40 * W + 8) * 3 + 1] || g_dock_rest[(46 * W + 20) * 3 + 1], "the Dock is on the glass when the App opens");
    g_lost = 0;

    phone_hold(gx, gy, SOS_HOLD_MS + SOS_PART_MS + 900);
    dock_there("SOS by GO", true);
    phone_tap(NAME_LIGHT, 98); phone_run(1500);
    dock_there("the name Flashlight from SOS", true);
    phone_tap(240, 270); phone_run(1500);
    dock_there("a tap on the lamp", true);
    phone_hold(gx, gy, SOS_HOLD_MS + SOS_PART_MS + 900);
    dock_there("the flashlight by GO", true);
    lv_textarea_set_text(sos_ui_textarea(), "SOS 12 HELP");
    phone_tap(NAME_TEXT, 98); phone_run(1000);
    phone_hold(gx, gy, SOS_HOLD_MS + SOS_PART_MS + 900);
    dock_there("Custom Morse by GO", true);
    phone_tap(NAME_LIGHT, 98); phone_run(1500);
    dock_there("the name Flashlight from Custom Morse", true);
    phone_tap(NAME_SOS, 98); phone_run(1000);
    phone_hold(gx, gy, 700); phone_run(1000);
    dock_there("GO let go early", false);
    phone_tap(240, 565); phone_run(1000); phone_tap(240, 100); phone_run(1000);
    dock_there("a panel", false);
    /* no patience: taps on everything while the page comes back */
    phone_tap(NAME_LIGHT, 98); phone_run(1200);
    phone_tap(240, 400); phone_tap(240, 400);
    for (int i = 0; i < 12; i++) phone_tap(i % 3 ? i % 3 == 1 ? NAME_LIGHT : gx : 240, i % 3 == 2 ? gy : i % 3 ? 98 : 400);
    phone_run(1500);
    dock_there("quick taps", sos_app_signalling(&g_app));
    /* the App goes in the middle of the way, and is opened again */
    phone_tap(NAME_SOS, 98); phone_run(1000);
    phone_hold(gx, gy, SOS_HOLD_MS + 250);
    sos_ui_destroy();
    lv_refr_now(NULL);
    check(!g_dock_px && !dock_lost(), "closed on the way to the light: the Dock is there");
    lv_obj_clean(lv_screen_active());
    lv_display_set_buffers(g_disp, g_buf, NULL, (uint32_t)W * H * 3, LV_DISPLAY_RENDER_MODE_FULL);
    g_engine = false;
}

static bool page(void) { return g_app.phase == SOS_PH_PAGE && !sos_app_signalling(&g_app); }

/* the flashlight between the two others */
static void flashlight(sos_lang_t lang)
{
    bool de = lang == SOS_LANG_DE;
    int gx, gy, opa, x1, x2, lines = 0;
    sos_dock_mock_go_center(&gx, &gy);
    build(lang);
    step(2000);

    printf("  (names: %d px between them", sos_ui_name_gap());
    for (int i = 0; i < SOS_PLACES; i++) {
        sos_ui_name(i, &x1, &x2);
        printf(", %d..%d", x1, x2);
        lines += x1 < SOS_MARGIN || x2 > W - SOS_MARGIN;
    }
    printf(")\n");
    check(sos_ui_name_gap() >= 28 && !lines, "three names fit, the gold line stays inside the margins");

    /* the finger opens the section, without light */
    swipe(400, 120, -20);
    step(800);
    check(g_app.tab == SOS_TAB_LIGHT && sos_ui_section_permille() == 1000 && page(), "a swipe opens Flashlight, without light");
    check(sos_ui_lamp(SOS_AT_LIGHT)->glass.lit == 256 && sos_ui_lamp(SOS_AT_LIGHT)->row == SOS_ROW_LIT, "its lamp stands on");
    check(strstr(sos_ui_hold_line(&opa), de ? "halten f\xC3\xBCr Licht" : "for light") && opa == 1024, "\"Hold GO for light\"");
    shot("26-light");
    step(6000);
    check(!sos_ui_moving() && sos_ui_lamp(SOS_AT_LIGHT)->row == SOS_ROW_LIT, "it plays no film");
    set_ruler(30); step(200);
    check(g_app.brightness == 30 && sos_ui_lamp(SOS_AT_LIGHT)->glass.lit == 0, "it follows the ruler at once");
    shot("27-light-30");
    set_ruler(80); release(); step(1500);

    /* a finger that moved is no tap, neither on a name nor on the lamp */
    press(NAME_LIGHT, 98);
    for (int x = NAME_LIGHT; x < NAME_LIGHT + 20; x += 5) { g_ptr.x = x; step(20); }
    release();
    step(300);
    check(page(), "a finger that moves on the name makes no light");
    press(240, 270);
    for (int x = 240; x < 270; x += 5) { g_ptr.x = x; step(20); }
    step(400);
    for (int x = 270; x >= 240; x -= 5) { g_ptr.x = x; step(20); }
    release();
    step(800);
    check(page() && g_app.tab == SOS_TAB_LIGHT, "nor one that moved the lamp and came back");

    /* a finger that starts in the middle can go both ways */
    swipe(200, 320, 30);
    step(60);
    int a = sos_ui_section_permille();
    check(a > 0 && a < 1000 && g_app.tab == SOS_TAB_SOS, "on the way to SOS");
    swipe(320, 200, -30);
    step(800);
    check(g_app.tab == SOS_TAB_LIGHT && page(), "caught in the middle and thrown back: Flashlight again");

    /* two quick moves, one right after the other: two sections */
    tap(NAME_SOS, 98); step(1000);
    swipe(320, 200, -30);
    step(120);
    swipe(320, 200, -30);
    step(800);
    check(g_app.tab == SOS_TAB_CUSTOM && sos_ui_section_permille() == 2000, "two quick moves in a row: two sections");
    swipe(200, 320, 30);
    step(800);
    check(g_app.tab == SOS_TAB_LIGHT, "  and one back");

    /* a panel right after a change of the section: behind it the page as it will stand */
    tap(NAME_SOS, 98); step(60);
    tap(240, 659); step(1000);
    check(sos_ui_panel() == SOS_PANEL_END && sos_ui_section_permille() == 0 &&
          strstr(sos_ui_hold_line(&opa), de ? "zum" : "to signal") && opa == 1024, "a panel right after a change of section");
    tap(240, 100); step(1000);
    swipe(400, 120, -20); step(800);

    /* a tap on the lamp: the light, straight from the lens */
    uint32_t t0 = g_ms;
    tap(240, 270);
    check(g_app.phase == SOS_PH_PARTING, "a tap on the lamp parts the page at once");
    check(sos_ui_hold_fill_permille() == 0, "  no gold in GO's line");
    int dark = 0;
    while (!sos_ui_flash_visible()) {
        step(5);
        dark += count(0x000000, 200, 380, 280, 420, 0) > 0;
    }
    printf("  (the light is on %u ms after the touch)\n", (unsigned)(g_ms - t0));
    check(sos_ui_flash_is_white() && !dark, "then it is white, without a dark picture before");
    check(count(0xFFFFFF, 0, 0, W, H, 0) == W * H, "  on every pixel");
    check(g_host.backlight == 80 && g_host.auto_lock_held, "  at the set brightness, the automatic lock waits");
    step(20000);
    check(count(0xFFFFFF, 0, 0, W, H, 0) == W * H && sos_app_signalling(&g_app), "and it stays white");
    tap(100, 100); step(600); tap(300, 760); step(600);
    check(sos_ui_flash_is_white(), "single touches do nothing");
    tap(200, 300); tap(300, 760);
    check(!sos_app_signalling(&g_app) && g_host.restore_calls == 1 && g_host.backlight == 55, "a double tap ends it, all is given back, once");
    step(200);
    shot("28-light-coming-back");
    step(800);
    check(page() && g_app.tab == SOS_TAB_LIGHT && !sos_ui_moving(), "the page is back in Flashlight");

    /* the name, from both sides: the page slides over and opens into light */
    static const int from[2] = { NAME_SOS, NAME_TEXT };
    lv_textarea_set_text(sos_ui_textarea(), "SOS 12 HELP");
    for (int k = 0; k < 2; k++) {
        tap(from[k], 98);
        step(1000);
        check(strstr(sos_ui_hold_line(&opa), de ? "zum" : "to signal") && opa == 1024, "\"Hold GO to signal\" again");
        t0 = g_ms;
        tap_light();
        check(g_app.phase == SOS_PH_OPENING && g_app.tab == SOS_TAB_LIGHT, "a tap on the name: the page slides over");
        uint32_t t1 = g_app.phase_ms;
        while (g_ms - t1 < 280) step(5);
        a = sos_ui_section_permille();
        check(g_app.phase == SOS_PH_PARTING && a != 1000 && a > 900 && a < 1100, "  and parts while it still slides");
        shot(k ? "30-text-into-light" : "29-sos-into-light");
        while (!sos_ui_flash_visible()) step(5);
        check(g_ms - t1 >= 780 && g_ms - t1 <= 795, "  the light 780 ms after the tap");
        check(sos_ui_flash_is_white(), "  at once white");
        step(300);
        tap(200, 300); tap(200, 300);
        step(1000);
        check(page() && g_app.tab == SOS_TAB_LIGHT && sos_ui_section_permille() == 1000, "  back in Flashlight");
    }

    /* GO, and a tap while the section still slides under a finger's push */
    press(gx, gy); step(SOS_HOLD_MS - 60 + 100);
    check(g_app.phase == SOS_PH_PARTING && sos_ui_hold_fill_permille() == 1000, "GO held for a second: the same light, its line full of gold");
    release();
    step(1000);
    check(sos_ui_flash_is_white(), "  it is on");
    tap(200, 300); tap(200, 300); step(1000);
    tap(NAME_SOS, 98); step(1000);
    swipe(300, 180, -30);
    step(80);
    a = sos_ui_section_permille();
    tap(330, 270);
    check(a < 950 && g_app.phase == SOS_PH_PARTING, "a tap on the lamp that is still on its way");
    step(100);
    shot("31-lamp-on-its-way");
    step(1000);
    check(sos_ui_flash_is_white(), "  makes light too");
    tap(200, 300); tap(200, 300); step(1000);

    /* the host refuses the light: the page comes back as it was */
    tap(NAME_SOS, 98); step(1000);
    g_host.deny_mask = 1u << CALL_BACKLIGHT;
    tap_light();
    step(SOS_OPEN_MS + SOS_PART_MS + 100);
    check(g_app.phase == SOS_PH_RETURN && !sos_ui_flash_visible(), "the host refuses the light: the page comes back");
    step(1200);
    check(page() && sos_ui_section_permille() == 1000 && strstr(sos_ui_hold_line(&opa), de ? "Licht" : "light") &&
          opa == 1024, "  whole, in Flashlight");
    g_host.deny_mask = 0;

    /* a panel is open: a tap on the name only closes it */
    tap(240, 659); step(1000);
    tap(NAME_LIGHT, 98); step(1000);
    check(page() && sos_ui_panel() == SOS_PANEL_NONE, "with a panel open a tap beside it closes it, no light");

    /* the page goes at any moment, also with its text on the way */
    tap(NAME_TEXT, 98); step(1000);
    for (int k = 0; k < 6; k++) {
        tap_light(); step(k * 130);
        sos_app_on_lock(&g_app);
        check(page(), "locked on the way to the light: the page stands, no light");
        step(1000);
        tap(NAME_TEXT, 98); step(1000);
    }
    check(g_host.wifi_on && g_host.backlight == 55 && !g_host.auto_lock_held, "nothing is held after it");
}

static void scenario(sos_lang_t lang)
{
    bool de = lang == SOS_LANG_DE;
    g_prefix = de ? "de" : "en";
    printf("== %s\n", g_prefix);
    build(lang);
    int gx, gy;
    sos_dock_mock_go_center(&gx, &gy);

    /* 1. the page at rest, section SOS */
    check(g_app.tab == SOS_TAB_SOS && g_app.brightness == 80 && g_app.profile == SOS_PROFILE_NORMAL &&
          g_app.end_taps == 2 && sos_app_lock_minutes(&g_app) == 0,
          "starts on SOS, 80 %, Normal, double tap, no lock time");
    check(count(0xFFFFFF, 236, 266, 244, 274, 40) > 8, "the lens is there with the page");
    shot("01-sos-rest");
    step(2000);
    film(1320 + 320 * 6 + 480);
    check(sos_ui_lamp(SOS_AT_SOS)->lit == 3 && sos_ui_lamp(SOS_AT_SOS)->glass.lit == 256, "the page plays the message: the first dash and the lens are lit");
    shot("02-sos-dash");

    /* 2. the sections slide */
    tap(NAME_TEXT, 98);
    int a = sos_ui_section_permille();
    step(150);
    int b = sos_ui_section_permille();
    shot("03-sections-sliding");
    check(a >= 0 && a < b && b < 2000 && sos_ui_moving(), "a tap on Custom Morse slides the strip");
    step(700);
    check(g_app.tab == SOS_TAB_CUSTOM && sos_ui_section_permille() == 2000 && !sos_ui_moving(), "  it is there after 760 ms");
    press(100, 330);
    for (int x = 100; x <= 300; x += 10) { g_ptr.x = x; step(20); }
    b = sos_ui_section_permille();
    check(b > 1540 && b < 1620, "the strip follows the finger");
    step(400);
    release();
    step(700);
    check(g_app.tab == SOS_TAB_CUSTOM && sos_ui_section_permille() == 2000, "let go before the middle: back to the nearer side");
    press(100, 330);
    for (int x = 100; x <= 400; x += 50) { g_ptr.x = x; step(10); }
    release();
    step(700);
    check(g_app.tab == SOS_TAB_LIGHT && sos_ui_section_permille() == 1000, "a quick long move goes one section further, not two");
    check(g_app.phase == SOS_PH_PAGE && g_host.n_log == 0, "  the section Flashlight opens without light");
    press(100, 330);
    for (int x = 100; x <= 220; x += 30) { g_ptr.x = x; step(10); }
    release();
    step(100);
    press(240, 470);                /* beside the strip: nothing catches it */
    release();
    step(700);
    check(g_app.tab == SOS_TAB_SOS && sos_ui_section_permille() == 0, "a quick move goes on in its direction");
    press(100, 330);
    for (int x = 100; x <= 340; x += 10) { g_ptr.x = x; step(20); }
    b = sos_ui_section_permille();
    check(b < -100 && b > -200, "at the end it gives way like rubber");
    release();
    step(700);
    check(sos_ui_section_permille() == 0, "  and goes back");
    tap(NAME_TEXT, 98);
    step(1000);
    lv_obj_add_state(sos_ui_textarea(), LV_STATE_FOCUSED);
    step(50);
    shot("04-custom-empty");

    /* hold GO on an empty text: refused, the frame turns amber */
    press(gx, gy);
    step(SOS_HOLD_MS + 100);
    check(!sos_app_busy(&g_app) && g_app.start_refused_empty, "hold GO on an empty text: no signal, flagged");
    check(g_host.n_log == 0, "  and the host was not asked for anything");
    release();
    shot("05-custom-empty-hold");

    /* 3. typing through the field's insert path (the host keyboard does the same) */
    lv_textarea_add_text(sos_ui_textarea(), "SOS 12 HELP");
    step(50);
    check(strcmp(g_app.text, "SOS 12 HELP") == 0 && g_app.custom_valid, "typed text reaches the controller");
    check(sos_row_count(sos_ui_text_row()) == 3 && sos_row_scale(sos_ui_text_row()) == 100, "three words, three rows, in the film's size");
    step(5000);
    check(sos_ui_lamp(SOS_AT_TEXT)->row == SOS_ROW_REST, "while the field has the keyboard the film stands");
    shot("06-custom-text");
    lv_textarea_add_text(sos_ui_textarea(), "!");
    step(50);
    check(strcmp(lv_textarea_get_text(sos_ui_textarea()), "SOS 12 HELP") == 0, "'!' is refused: the field keeps its text");
    check(g_app.hint_refused, "'!' is refused: the hint is shown");
    shot("07-custom-refused");
    lv_textarea_add_text(sos_ui_textarea(), "\xC3\xA5");
    check(strcmp(lv_textarea_get_text(sos_ui_textarea()), "SOS 12 HELP") == 0 && g_app.hint_refused &&
          strcmp(g_app.refused_ch, "\xC3\xA5") == 0, "'å' is refused too, and the hint names it");
    lv_textarea_add_text(sos_ui_textarea(), "A");
    check(!g_app.hint_refused, "the next accepted character takes the hint away");
    lv_textarea_delete_char(sos_ui_textarea());

    /* the German letters are accepted and sent as two letters; a note says so */
    lv_textarea_set_text(sos_ui_textarea(), "");
    lv_textarea_add_text(sos_ui_textarea(), "Gr\xC3\xBC\xC3\x9F" "e aus Bonn");
    step(50);
    check(strcmp(g_app.text, "Gr\xC3\xBC\xC3\x9F" "e aus Bonn") == 0 && g_app.custom_valid && !g_app.hint_refused,
          "'ü' and 'ß' are accepted");
    check(sos_ui_translit_note_visible(), "the note under the field is shown");
    shot("08-custom-translit");

    /* the longest texts: they shrink, and nothing sticks out */
    static const char *const longest[] = {
        "THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG 0123456789 SOS SOS 1",
        "0000000000000000000000000000000000000000000000000000000000000000",
        "A B C D E F G H I J K L M N O P Q R S T U V W X Y Z 0 1 2 3 4 5",
        "EEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEEE" };
    for (unsigned i = 0; i < 4; i++) {
        lv_textarea_set_text(sos_ui_textarea(), "");
        lv_textarea_add_text(sos_ui_textarea(), longest[i]);
        step(20);
        lv_obj_t *row = sos_ui_text_row();
        printf("  (%.12s...: %d rows, scale %d %%, widest %d)\n", longest[i], sos_row_count(row), sos_row_scale(row), sos_row_widest(row));
        check(sos_row_count(row) > 1 && sos_row_widest(row) <= 421 &&
              sos_row_count(row) * 30 * sos_row_scale(row) <= 17000, "a long text shrinks and fits its place");
        if (i == 0) shot("09-custom-long");
    }
    lv_textarea_add_text(sos_ui_textarea(), "X");
    check(g_app.text_chars <= 64, "the 65th character is refused");
    lv_textarea_set_text(sos_ui_textarea(), "");
    lv_textarea_add_text(sos_ui_textarea(), "SOS 12 HELP");
    lv_obj_remove_state(sos_ui_textarea(), LV_STATE_FOCUSED);
    lv_obj_send_event(sos_ui_textarea(), LV_EVENT_DEFOCUSED, NULL);
    step(100);
    film(1320 + 480 - 320 + 1);
    check(sos_ui_lamp(SOS_AT_TEXT)->lit == 0, "without the keyboard the film plays the text");

    /* 4. the panels */
    tap(NAME_SOS, 98);
    step(1000);
    tap(240, 565);
    check(sos_ui_panel() == SOS_PANEL_POWER, "a tap on Power profile opens the panel");
    step(200);
    shot("10-power-rising");
    step(700);
    shot("11-power");
    tap(240, 640);
    check(g_app.profile == SOS_PROFILE_RESERVE, "a tap on Reserve chooses it");
    step(1000);
    check(sos_ui_panel() == SOS_PANEL_NONE && !sos_ui_moving(), "  and the panel goes");
    check(g_host.n_log == 0, "choosing a profile asks the host for nothing");
    step(5000);
    check(sos_ui_lamp(SOS_AT_SOS)->row == SOS_ROW_REST && sos_ui_lamp(SOS_AT_SOS)->glass.rest == 256, "in Reserve the page stands at rest");
    shot("12-sos-reserve");
    press(30 + 1 + 90 * 364 / 90 - 1, 504);
    step(200);
    check(g_app.brightness == 100 && sos_ui_lamp(SOS_AT_SOS)->glass.max == 256, "but it answers the ruler: 100 % fills the glass");
    shot("13-ruler-100");
    g_ptr.x = 30; step(60);
    check(g_app.brightness == 10 && sos_ui_lamp(SOS_AT_SOS)->glass.mid == 51, "  10 % is a small glow");
    g_ptr.x = 30 + 1 + 70 * 364 / 90 + 1; step(60);
    release();
    check(g_app.brightness == 80, "  and 80 % again");
    step(2000);
    check(sos_ui_lamp(SOS_AT_SOS)->glass.mid == 0, "  back at rest");

    tap(240, 659);
    check(sos_ui_panel() == SOS_PANEL_END, "a tap on the line opens \"How the signal ends\"");
    step(1000);
    shot("14-end");
    tap(330, 455);
    step(500);
    check(g_app.end_taps == 3, "a tap on Triple tap chooses it");
    tap(390, 562);
    step(600);
    check(g_app.end_lock == SOS_LOCK_OWN && sos_app_lock_minutes(&g_app) == 25, "a tap on Custom: 25 minutes");
    shot("15-end-custom");
    press(24 + 1 + 33 + 1, 596);
    step(50);
    check(g_app.end_own_min == 1, "the ruler's left end: 1 minute");
    shot("16-end-1-min");
    g_ptr.x = 24 + 1 + 33 + 366; step(50);
    release();
    check(g_app.end_own_min == 120, "the ruler's right end: 120 minutes");
    tap(240, 100);
    step(1000);
    check(sos_ui_panel() == SOS_PANEL_NONE, "a tap beside the panel closes it");
    shot("17-sos-lines");
    tap(240, 659);
    step(1000);
    press(gx, gy);
    step(SOS_HOLD_MS + 1000);
    release();
    check(sos_ui_panel() == SOS_PANEL_NONE && g_app.phase == SOS_PH_PAGE, "GO with a panel open closes it, also a long press starts nothing");
    check(g_host.n_log == 0, "nothing of this asks the host for anything");
    sos_app_set_end(&g_app, 2, SOS_LOCK_OFF, 25);

    /* 5. GO: held, let go early, held */
    press(gx, gy);
    step(540);
    int f1 = sos_ui_hold_fill_permille();
    check(f1 > 500 && f1 < 700 && sos_ui_lamp(SOS_AT_SOS)->glass.mid > 0, "GO held: the line fills with gold, the lens with light");
    check(count(0xD4AF37, 40, 614, 440, 642, 12) > 40 && count(0xE9CC69, 40, 614, 440, 642, 12) > 40,
          "  the gold of the line, and GO keeps its lighter gold");
    shot("18-go-holding");
    release();
    int f2 = sos_ui_hold_fill_permille();
    step(400);
    check(f2 > 0 && f2 < f1 && sos_ui_hold_fill_permille() == 0 && sos_ui_lamp(SOS_AT_SOS)->glass.mid == 0 && !sos_app_busy(&g_app),
          "let go early: both go back, no signal");
    press(gx, gy);
    step(SOS_HOLD_MS - 60 + 200);
    check(g_app.phase == SOS_PH_PARTING && g_host.n_log == 0, "after a second the page parts, the host is not asked yet");
    shot("19-parting");
    step(200);
    shot("20-parting-later");
    release();
    step(200);
    check(g_app.phase == SOS_PH_SIGNAL && sos_ui_flash_visible() && !sos_ui_flash_is_white(), "then it is dark");
    check(!g_host.wifi_on && !g_host.bt_on && !g_host.bg_running && g_host.backlight == 80,
          "Reserve: Wi-Fi, Bluetooth and background apps paused, backlight 80 %");
    while (!sos_ui_flash_is_white()) step(5);
    check(g_app.flashed && g_ms - g_app.phase_ms >= 400 && g_ms - g_app.phase_ms <= 410, "the first flash 400 ms after the parting");
    check(count(0xFFFFFF, 0, 0, W, H, 0) == W * H, "a flash is white on every pixel, the Dock's place included");
    shot("21-flash-on");
    while (sos_ui_flash_is_white()) step(5);
    check(count(0x000000, 0, 0, W, H, 0) == W * H, "between two flashes every pixel is black");
    shot("22-flash-off");

    /* touches: only the double tap ends it */
    tap(gx, gy); step(600);
    tap(60, 80); step(600);
    press(240, 640); step(2000); release(); step(600);
    check(sos_app_signalling(&g_app) && g_closed == 0, "single touches, a long one, GO's place: the signal goes on");
    tap(200, 300);
    tap(300, 760);
    check(!sos_app_signalling(&g_app), "a double tap ends it, also where the Dock was");
    check(g_host.wifi_on && g_host.bt_on && g_host.bg_running && g_host.backlight == 55 && !g_host.auto_lock_held,
          "everything restored, backlight back to 55 %");
    check(g_host.restore_calls == 1 && g_host.self_restores == 0, "the App asked for the restore, once");
    check(!sos_ui_flash_visible() && g_app.phase == SOS_PH_RETURN, "the page comes back");
    step(200);
    shot("23-coming-back");
    tap(40, 38);
    check(g_closed == 0, "on the way back the page takes no touch");
    step(800);
    check(g_app.phase == SOS_PH_PAGE && !sos_ui_moving(), "it is back after 760 ms");
    shot("24-back");

    /* the same from the other section, with a lock time */
    tap(NAME_TEXT, 98);
    step(1000);
    sos_app_set_end(&g_app, 3, 1, 25);
    press(gx, gy);
    step(SOS_HOLD_MS - 60 + 150);
    shot("25-parting-custom");
    release();
    while (!g_app.flashed) step(5);
    for (int i = 0; i < 20; i++) { tap(240, 400); step(100); }
    check(sos_app_signalling(&g_app), "within the lock time no touch ends it");
    step(60000);
    tap(240, 400); tap(240, 400);
    check(sos_app_signalling(&g_app), "after it: two taps are not three");
    step(1000);
    tap(240, 400); tap(240, 400); tap(240, 400);
    check(!sos_app_signalling(&g_app), "  three are");
    step(1000);
    check(g_app.tab == SOS_TAB_CUSTOM && !sos_app_busy(&g_app), "the page is back in its section");

    /* the chevron closes the App when idle */
    tap(40, 38);
    check(g_closed == 1, "the chevron closes the App");

    /* every text fits its place */
    sos_app_set_end(&g_app, 3, 15, 25);
    step(50);
    check(count(0xE9CC69, 0, 645, 40, 675, 90) == 0 && count(0xE9CC69, 440, 645, 480, 675, 90) == 0,
          "the longest line about the end stays inside the page");
}

int main(int argc, char **argv)
{
    bool ref = argc > 2 && strcmp(argv[1], "--ref") == 0;
    if (argc > 1) g_dir = argv[ref ? 2 : 1];
#ifdef _WIN32
    _mkdir(g_dir);
#else
    mkdir(g_dir, 0777);
#endif
    lv_init();
    lv_tick_set_cb(tick_cb);

    g_buf = calloc((size_t)W * H, 3);
    g_disp = lv_display_create(W, H);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB888);
    lv_display_set_buffers(g_disp, g_buf, NULL, (uint32_t)W * H * 3, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(g_disp, flush_cb);

    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, ptr_read);

    if (ref) {
        references();
        return g_fails ? 1 : 0;
    }
    const char *part = argc > 2 ? argv[2] : "";
    if (!part[0]) dock_alone();
    if (!part[0] || !strcmp(part, "en")) { scenario(SOS_LANG_EN); flashlight(SOS_LANG_EN); }
    if (!part[0] || !strcmp(part, "de")) { scenario(SOS_LANG_DE); flashlight(SOS_LANG_DE); }
    if (!part[0] || !strcmp(part, "ways")) { same_ways(); wiped(); }
    if (!part[0] || !strcmp(part, "phone")) { phone(false); phone(true); }

    printf("%d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
