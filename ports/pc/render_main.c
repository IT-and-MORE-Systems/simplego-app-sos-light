/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * PC renderer and UI scenario. LVGL draws into a memory buffer (no window);
 * a scripted pointer taps and holds on the real widgets; a fake host takes
 * the power requests. Every screen is written as a PNG, and every gesture
 * is checked: the program exits non-zero if the UI does not behave.
 *
 *   sos_render OUTPUT_DIR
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

#include "fake_host.h"
#include "sos_app.h"
#include "sos_dock_mock.h"
#include "sos_theme.h"
#include "sos_ui.h"

#define W SOS_SCREEN_W
#define H SOS_SCREEN_H

static uint32_t g_ms = 1000;
static uint8_t *g_buf;                 /* XRGB8888, W x H */
static lv_display_t *g_disp;
static struct { int x, y; bool down; } g_ptr;
static int g_fails, g_checks;
static const char *g_dir = ".";
static const char *g_prefix = "";
static fake_host_t g_host;
static sos_app_t g_app;
static int g_closed;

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
        const uint8_t *src = g_buf + ((size_t)y0 * W + (size_t)i) * 4;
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

static void close_cb(void *ctx) { (void)ctx; g_closed++; }

static void build(sos_lang_t lang)
{
    g_closed = 0;
    fake_host_init(&g_host, 55);
    sos_app_cfg_t cfg = { .clock = { clock_cb, NULL }, .host = fake_host_iface(&g_host), .lang = lang };
    sos_app_init(&g_app, &cfg);
    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    sos_ui_cfg_t uc = { .on_close = close_cb, .dock_mock = true };
    sos_ui_create(scr, &g_app, &uc);
    /* a steady caret for the pictures */
    lv_obj_set_style_anim_duration(sos_ui_textarea(), 0, LV_PART_CURSOR);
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

static void scenario(sos_lang_t lang)
{
    g_prefix = lang == SOS_LANG_DE ? "de" : "en";
    printf("== %s\n", g_prefix);
    build(lang);
    int gx, gy;
    sos_dock_mock_go_center(&gx, &gy);

    /* 1. idle, SOS tab */
    check(g_app.tab == SOS_TAB_SOS && g_app.brightness == 80 && g_app.profile == SOS_PROFILE_NORMAL,
          "starts on SOS, 80 %, Normal");
    shot("01-sos-idle");

    /* the hold line fills with gold from left to right during the hold */
    check(sos_ui_hold_fill_permille() == 0, "idle: the hold line is not filled");
    press(gx, gy);
    int f1 = sos_ui_hold_fill_permille();
    step(240);
    int f2 = sos_ui_hold_fill_permille();
    step(250);
    int f3 = sos_ui_hold_fill_permille();
    printf("  (hold fill after 60 / 300 / 550 ms: %d / %d / %d permille)\n", f1, f2, f3);
    check(f1 < f2 && f2 < f3, "the fill grows while GO is held");
    check(f2 > 150 && f2 < 450 && f3 > 400 && f3 < 700, "the fill follows the 1 s hold (about 25 % at 0.3 s, 50 % at 0.55 s)");
    {
        /* the fill is the rim gold #D4AF37, GO keeps #EACB6B: both colours are in the line */
        int rim = 0, go = 0;
        lv_refr_now(NULL);
        for (int y = 614; y < 642; y++)
            for (int x = 0; x < W; x++) {
                const uint8_t *px = g_buf + ((size_t)y * W + (size_t)x) * 4;   /* B G R X */
                int r = px[2], g = px[1], b = px[0];
                if (abs(r - 0xD4) < 12 && abs(g - 0xAF) < 12 && abs(b - 0x37) < 12) rim++;
                if (abs(r - 0xEA) < 12 && abs(g - 0xCB) < 12 && abs(b - 0x6B) < 12) go++;
            }
        printf("  (hold line pixels: %d in the rim gold, %d in GO's gold)\n", rim, go);
        check(rim > 40 && go > 40, "the fill is the rim gold #D4AF37 and the word GO keeps its lighter gold, so it stays readable");
    }
    release();
    check(!sos_app_signalling(&g_app), "released early: no signal");
    check(sos_ui_hold_fill_permille() == 0, "released early: the fill is empty again at once");
    press(gx, gy);
    step(SOS_HOLD_MS - 120);
    check(sos_ui_hold_fill_permille() > 800, "shortly before the end the fill is nearly full");
    release();
    check(sos_ui_hold_fill_permille() == 0 && !sos_app_signalling(&g_app), "released again just before the end: empty, still no signal");

    /* 2. custom tab */
    tap(332, 98);
    check(g_app.tab == SOS_TAB_CUSTOM, "tap on the Custom Morse tab switches to it");
    lv_obj_add_state(sos_ui_textarea(), LV_STATE_FOCUSED);
    step(50);
    shot("02-custom-empty");

    /* hold GO on an empty text: refused, nothing happens, the frame turns amber */
    press(gx, gy);
    step(SOS_HOLD_MS + 100);
    check(!sos_app_signalling(&g_app) && g_app.start_refused_empty, "hold GO on an empty text: no signal, flagged");
    check(g_host.n_log == 0, "  and the host was not asked for anything");
    shot("03-custom-empty-hold");
    release();

    /* 3. typing through the field's insert path (the host keyboard does the same) */
    lv_textarea_add_text(sos_ui_textarea(), "SOS 12 HELP");
    step(50);
    check(strcmp(g_app.text, "SOS 12 HELP") == 0 && g_app.custom_valid, "typed text reaches the controller");
    shot("04-custom-text");

    lv_textarea_add_text(sos_ui_textarea(), "!");
    step(50);
    check(strcmp(lv_textarea_get_text(sos_ui_textarea()), "SOS 12 HELP") == 0, "'!' is refused: the field keeps its text");
    check(g_app.hint_refused, "'!' is refused: the hint is shown");
    shot("05-custom-refused");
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
    shot("14-custom-translit");
    lv_textarea_set_text(sos_ui_textarea(), "");
    lv_textarea_add_text(sos_ui_textarea(), "SOS 12 HELP");
    step(50);
    check(!sos_ui_translit_note_visible(), "no German letter in the text: no note");

    /* a 64 character message: the longest, wrapped and scaled */
    lv_textarea_set_text(sos_ui_textarea(), "");
    lv_textarea_add_text(sos_ui_textarea(), "THE QUICK BROWN FOX JUMPS OVER THE LAZY DOG 0123456789 SOS SOS 1");
    step(50);
    check(g_app.text_chars == 64, "64 characters accepted");
    lv_textarea_add_text(sos_ui_textarea(), "X");
    check(g_app.text_chars == 64, "the 65th is refused");
    check(sos_ui_pattern_rows() > 1 && sos_ui_pattern_unit() >= 3, "a long text wraps and shrinks to fit");
    printf("  (64 characters: unit %d px, %d rows)\n", sos_ui_pattern_unit(), sos_ui_pattern_rows());
    shot("06-custom-long");
    lv_textarea_set_text(sos_ui_textarea(), "");
    lv_textarea_add_text(sos_ui_textarea(), "SOS 12 HELP");
    step(50);

    /* 4. profile choice */
    tap(126, 98);
    check(g_app.tab == SOS_TAB_SOS, "tap on the SOS tab");
    tap(240, 560);
    check(sos_ui_menu_open(), "tap on the Power profile row opens the choice");
    shot("07-profile-choice-normal");
    tap(240, 600);                           /* the Reserve row (the card's lowest row) */
    check(g_app.profile == SOS_PROFILE_RESERVE && !sos_ui_menu_open(), "tap on Reserve selects it and closes the choice");
    check(g_host.n_log == 0, "choosing a profile asks the host for nothing");
    shot("08-sos-reserve");
    tap(240, 560);
    shot("09-profile-choice-reserve");
    tap(240, 100);                           /* the dimmed part closes it */
    check(!sos_ui_menu_open() && g_app.profile == SOS_PROFILE_RESERVE, "tap outside closes the choice, profile unchanged");

    /* brightness: drag the ruler */
    tap(100, 486);
    check(g_app.brightness >= 10 && g_app.brightness < 30, "tap on the ruler near the left sets a low value");
    tap(30 + 2, 486);
    check(g_app.brightness == 10, "the ruler's left end gives the 10 % minimum");
    tap(30 + 366 - 2, 486);
    check(g_app.brightness == 100, "the ruler's right end gives 100 %");
    tap(30 + 2 + (366 - 4) * 80 / 100, 486);
    check(g_app.brightness == 80, "tap at 80 % gives 80");

    /* 5. signalling */
    press(gx, gy);
    step(500);
    check(!sos_app_signalling(&g_app), "after 500 ms of holding GO: not yet");
    shot("10-go-holding");
    step(SOS_HOLD_MS - 500 + 100);
    check(sos_app_signalling(&g_app) && sos_ui_flash_visible(), "after 1 s of holding GO: signalling, flash screen up");
    check(!g_host.wifi_on && !g_host.bt_on && !g_host.bg_running && g_host.backlight == 80,
          "Reserve: Wi-Fi, Bluetooth and background apps paused, backlight 80 %");
    uint32_t start = g_app.player.edge_ms - SOS_UNIT_MS;
    /* we are at start + (some ms): get to the middle of the first flash */
    g_ptr.down = true;
    check(sos_ui_flash_is_white(), "first flash is on (white)");
    shot("11-flash-on");
    while (g_ms < start + 300) step(5);
    check(!sos_ui_flash_is_white(), "300 ms after the start: dark between flashes");
    shot("12-flash-off");
    release();
    check(sos_app_signalling(&g_app), "letting go of GO does not stop the signal");

    tap(240, 300);
    check(sos_app_signalling(&g_app), "touching the screen elsewhere does not stop it");
    tap(60, 80);
    check(sos_app_signalling(&g_app), "touching the header (chevron area) does not stop it");
    tap(240, 640);
    check(sos_app_signalling(&g_app), "touching the stop hint does not stop it");
    check(g_closed == 0, "the chevron did not close the App while signalling");

    tap(gx, gy);
    check(!sos_app_signalling(&g_app) && !sos_ui_flash_visible(), "a tap on GO stops it, the flash screen is gone");
    check(g_host.wifi_on && g_host.bt_on && g_host.bg_running && g_host.backlight == 55 && !g_host.auto_lock_held,
          "everything restored, backlight back to 55 %");
    check(g_host.restore_calls == 1 && g_host.self_restores == 0, "the App asked for the restore, once");
    shot("13-after-stop");

    /* the chevron closes the App when idle */
    tap(40, 38);
    check(g_closed == 1, "the chevron closes the App");
}

int main(int argc, char **argv)
{
    if (argc > 1) g_dir = argv[1];
#ifdef _WIN32
    _mkdir(g_dir);
#else
    mkdir(g_dir, 0777);
#endif
    lv_init();
    lv_tick_set_cb(tick_cb);

    g_buf = calloc((size_t)W * H, 4);
    g_disp = lv_display_create(W, H);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_XRGB8888);
    lv_display_set_buffers(g_disp, g_buf, NULL, (uint32_t)W * H * 4, LV_DISPLAY_RENDER_MODE_FULL);
    lv_display_set_flush_cb(g_disp, flush_cb);

    lv_indev_t *in = lv_indev_create();
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, ptr_read);

    dock_alone();
    scenario(SOS_LANG_EN);
    scenario(SOS_LANG_DE);

    printf("%d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
