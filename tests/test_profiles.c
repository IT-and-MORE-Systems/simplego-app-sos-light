/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Power profiles and brightness against a fake host: the right requests per
 * profile, the restore on every stop path, the host's own restore when the
 * App ends without asking, the brightness range and the previous level.
 */
#include "tests.h"
#include "test_util.h"
#include "fake_host.h"
#include "sos_app.h"

typedef struct {
    fake_clock_t clk;
    fake_host_t  host;
    sos_app_t    app;
    int          on_edges, off_edges;
    bool         light;
} fix_t;

static void light_cb(void *ctx, bool on, uint32_t t)
{
    fix_t *f = ctx;
    (void)t;
    f->light = on;
    if (on) f->on_edges++; else f->off_edges++;
}

static void fix_init(fix_t *f, uint8_t backlight)
{
    memset(f, 0, sizeof(*f));
    f->clk.t = 100000;
    fake_host_init(&f->host, backlight);
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &f->clk },
        .host = fake_host_iface(&f->host), .lang = SOS_LANG_EN,
        .on_light = light_cb, .ui_ctx = f };
    sos_app_init(&f->app, &cfg);
}

static void tick(fix_t *f, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) { f->clk.t++; sos_app_poll(&f->app); }
}

/* hold GO, let it go, and wait for the first flash */
static void hold_start(fix_t *f)
{
    sos_app_go_down(&f->app);
    tick(f, SOS_HOLD_MS + 20);
    sos_app_go_up(&f->app);
    tick(f, SOS_PART_MS + SOS_DARK_MS);
}

/* two taps on the screen, and the page is back */
static void end_taps(fix_t *f)
{
    sos_app_touch(&f->app, f->clk.t);
    tick(f, 150);
    sos_app_touch(&f->app, f->clk.t);
}

static const char *call_names(const fake_host_t *h, char *buf, size_t cap)
{
    static const char *nm[] = { "", "awake", "backlight", "background", "wifi", "bt", "restore" };
    buf[0] = 0;
    for (int i = 0; i < h->n_log; i++) {
        if (i) strncat(buf, ",", cap - strlen(buf) - 1);
        strncat(buf, nm[h->log[i]], cap - strlen(buf) - 1);
    }
    return buf;
}

static void profile_case(sos_profile_t p, const char *name, const char *want_requests,
                         bool wifi_off, bool bt_off, bool bg_off)
{
    static fix_t f;
    char buf[160], nm[128];
    fix_init(&f, 55);
    sos_app_set_profile(&f.app, p);
    snprintf(nm, sizeof nm, "%s: choosing it makes no host call", name);
    ROW_INT(nm, 0, f.host.n_log);
    hold_start(&f);
    snprintf(nm, sizeof nm, "%s: signalling", name);
    ROW_BOOL(nm, true, sos_app_signalling(&f.app));
    snprintf(nm, sizeof nm, "%s: requests in order", name);
    ROW_STR(nm, want_requests, call_names(&f.host, buf, sizeof buf));
    snprintf(nm, sizeof nm, "%s: Wi-Fi paused while signalling", name);
    ROW_BOOL(nm, wifi_off, !f.host.wifi_on);
    snprintf(nm, sizeof nm, "%s: Bluetooth paused while signalling", name);
    ROW_BOOL(nm, bt_off, !f.host.bt_on);
    snprintf(nm, sizeof nm, "%s: background apps suspended while signalling", name);
    ROW_BOOL(nm, bg_off, !f.host.bg_running);
    snprintf(nm, sizeof nm, "%s: backlight at the chosen level while signalling", name);
    ROW_INT(nm, 80, f.host.backlight);
    snprintf(nm, sizeof nm, "%s: automatic lock held back while signalling", name);
    ROW_BOOL(nm, true, f.host.auto_lock_held);

    end_taps(&f);
    snprintf(nm, sizeof nm, "%s: after the double tap: idle", name);
    ROW_BOOL(nm, false, sos_app_signalling(&f.app));
    snprintf(nm, sizeof nm, "%s: after the double tap: everything restored", name);
    ROW_BOOL(nm, true, fake_host_pristine(&f.host) && f.host.backlight == 55);
    snprintf(nm, sizeof nm, "%s: the App asked for the restore once", name);
    ROW_INT(nm, 1, f.host.restore_calls);
    snprintf(nm, sizeof nm, "%s: the host did not have to restore by itself", name);
    fake_host_app_ended(&f.host);
    ROW_INT(nm, 0, f.host.self_restores);
}

typedef enum { P_TAP, P_CLOSE, P_LOCK, P_ERROR } path_t;

static void path_case(path_t path, const char *name, sos_profile_t prof)
{
    static fix_t f;
    char nm[160];
    fix_init(&f, 33);
    sos_app_set_profile(&f.app, prof);
    hold_start(&f);
    tick(&f, 1234);
    CHECK(sos_app_signalling(&f.app));
    switch (path) {
    case P_TAP:   end_taps(&f); break;
    case P_CLOSE: sos_app_on_close(&f.app); break;
    case P_LOCK:  sos_app_on_lock(&f.app); break;
    case P_ERROR: sos_app_on_error(&f.app); break;
    }
    snprintf(nm, sizeof nm, "%s (profile %d): idle", name, (int)prof);
    ROW_BOOL(nm, false, sos_app_signalling(&f.app));
    snprintf(nm, sizeof nm, "%s (profile %d): light off", name, (int)prof);
    ROW_BOOL(nm, false, f.light);
    snprintf(nm, sizeof nm, "%s (profile %d): restore requested by the App", name, (int)prof);
    ROW_INT(nm, 1, f.host.restore_calls);
    snprintf(nm, sizeof nm, "%s (profile %d): Wi-Fi, Bluetooth, background, lock, backlight back", name, (int)prof);
    ROW_BOOL(nm, true, fake_host_pristine(&f.host) && f.host.backlight == 33);
}

void test_profiles(void)
{
    test_group("power profiles");
    profile_case(SOS_PROFILE_NORMAL,  "Normal",  "awake,backlight", false, false, false);
    profile_case(SOS_PROFILE_SAVER,   "Saver",   "awake,backlight,background", false, false, true);
    profile_case(SOS_PROFILE_RESERVE, "Reserve", "awake,backlight,background,wifi,bt", true, true, true);

    ROW_INT("requests mask Normal", 0, sos_profile_requests(SOS_PROFILE_NORMAL));
    ROW_INT("requests mask Saver", SOS_REQ_BACKGROUND, sos_profile_requests(SOS_PROFILE_SAVER));
    ROW_INT("requests mask Reserve", SOS_REQ_BACKGROUND | SOS_REQ_WIFI | SOS_REQ_BLUETOOTH,
            sos_profile_requests(SOS_PROFILE_RESERVE));

    test_group("restore on every stop path");
    for (int prof = 0; prof < SOS_PROFILE_COUNT; prof++) {
        path_case(P_TAP,   "double tap", (sos_profile_t)prof);
        path_case(P_CLOSE, "App closed", (sos_profile_t)prof);
        path_case(P_LOCK,  "lock", (sos_profile_t)prof);
        path_case(P_ERROR, "error", (sos_profile_t)prof);
    }

    test_group("host restores by itself");
    {
        static fix_t f;
        fix_init(&f, 70);
        sos_app_set_profile(&f.app, SOS_PROFILE_RESERVE);
        hold_start(&f);
        ROW_BOOL("Reserve signalling: phone is held", false, fake_host_pristine(&f.host));
        /* the App ends without asking (killed, crashed, closed by the host) */
        fake_host_app_ended(&f.host);
        ROW_BOOL("App ended without asking: host restored everything", true,
                 fake_host_pristine(&f.host) && f.host.backlight == 70);
        ROW_INT("App ended without asking: counted as a host self-restore", 1, f.host.self_restores);
        ROW_INT("App ended without asking: the App made no restore call", 0, f.host.restore_calls);
        fake_host_app_ended(&f.host);
        ROW_INT("host restore is idempotent", 1, f.host.self_restores);
    }

    test_group("host refuses a request");
    {
        static fix_t f;
        char buf[160];
        fix_init(&f, 60);
        f.host.deny_mask = 1u << CALL_WIFI;
        sos_app_set_profile(&f.app, SOS_PROFILE_RESERVE);
        hold_start(&f);
        ROW_BOOL("Wi-Fi pause refused: the signal still runs", true, sos_app_signalling(&f.app));
        ROW_BOOL("Wi-Fi pause refused: flagged as degraded", true, f.app.player.power_degraded);
        ROW_STR("Wi-Fi pause refused: other requests still made",
                "awake,backlight,background,wifi,bt", call_names(&f.host, buf, sizeof buf));
        end_taps(&f);
        ROW_BOOL("Wi-Fi pause refused: stop restores the rest", true,
                 fake_host_pristine(&f.host) && f.host.backlight == 60);

        fix_init(&f, 60);
        f.host.deny_mask = 1u << CALL_BACKLIGHT;
        hold_start(&f);
        ROW_BOOL("backlight refused: no signal", false, sos_app_signalling(&f.app));
        ROW_INT("backlight refused: start result", SOS_START_HOST_ERROR, f.app.last_start);
        ROW_INT("backlight refused: no light flash", 0, f.on_edges);
        ROW_INT("backlight refused: restore asked once", 1, f.host.restore_calls);
        ROW_BOOL("backlight refused: nothing is held", true, fake_host_pristine(&f.host) && f.host.backlight == 60);

        fix_init(&f, 60);
        f.host.deny_mask = 1u << CALL_AWAKE;
        hold_start(&f);
        ROW_INT("keep-awake refused: start result", SOS_START_HOST_ERROR, f.app.last_start);
        ROW_INT("keep-awake refused: no backlight request was made", 0, fake_host_count(&f.host, CALL_BACKLIGHT));
        ROW_BOOL("keep-awake refused: nothing is held", true, fake_host_pristine(&f.host));
    }

    test_group("only while signalling");
    {
        static fix_t f;
        fix_init(&f, 50);
        sos_app_set_profile(&f.app, SOS_PROFILE_RESERVE);
        sos_app_set_brightness(&f.app, 90);
        sos_app_set_tab(&f.app, SOS_TAB_CUSTOM);
        sos_app_set_tab(&f.app, SOS_TAB_SOS);
        tick(&f, 5000);
        ROW_INT("choosing profile, brightness and tab: no host call", 0, f.host.n_log);
        ROW_BOOL("phone untouched until GO is held", true, fake_host_pristine(&f.host) && f.host.backlight == 50);
        /* short press does not start */
        sos_app_go_down(&f.app);
        tick(&f, SOS_HOLD_MS - 100);
        sos_app_go_up(&f.app);
        ROW_BOOL("a press shorter than the hold does not start", false, sos_app_signalling(&f.app));
        ROW_INT("a short press: no host call", 0, f.host.n_log);
    }
}

void test_brightness(void)
{
    test_group("brightness");
    ROW_INT("minimum is 10", 10, SOS_BRIGHTNESS_MIN);
    ROW_INT("maximum is 100", 100, SOS_BRIGHTNESS_MAX);
    ROW_INT("default is 80", 80, SOS_BRIGHTNESS_DEFAULT);
    ROW_INT("clamp(-100)", 10, sos_brightness_clamp(-100));
    ROW_INT("clamp(0)", 10, sos_brightness_clamp(0));
    ROW_INT("clamp(9)", 10, sos_brightness_clamp(9));
    ROW_INT("clamp(10)", 10, sos_brightness_clamp(10));
    ROW_INT("clamp(11)", 11, sos_brightness_clamp(11));
    ROW_INT("clamp(55)", 55, sos_brightness_clamp(55));
    ROW_INT("clamp(99)", 99, sos_brightness_clamp(99));
    ROW_INT("clamp(100)", 100, sos_brightness_clamp(100));
    ROW_INT("clamp(101)", 100, sos_brightness_clamp(101));
    ROW_INT("clamp(100000)", 100, sos_brightness_clamp(100000));

    static fix_t f;
    fix_init(&f, 47);
    ROW_INT("App starts at 80 %", 80, f.app.brightness);
    sos_app_set_brightness(&f.app, 3);
    ROW_INT("set 3 % gives 10 %", 10, f.app.brightness);
    sos_app_set_brightness(&f.app, 250);
    ROW_INT("set 250 % gives 100 %", 100, f.app.brightness);
    sos_app_set_brightness(&f.app, 10);
    hold_start(&f);
    ROW_INT("backlight while signalling at 10 %", 10, f.host.backlight);
    end_taps(&f);
    tick(&f, SOS_RETURN_MS);
    ROW_INT("previous level 47 % is back at 10 % setting", 47, f.host.backlight);

    sos_app_set_brightness(&f.app, 100);
    hold_start(&f);
    ROW_INT("backlight while signalling at 100 %", 100, f.host.backlight);
    sos_app_on_lock(&f.app);
    ROW_INT("previous level 47 % is back after a lock", 47, f.host.backlight);

    /* the setting is fixed while the signal runs */
    sos_app_set_brightness(&f.app, 60);
    hold_start(&f);
    sos_app_set_brightness(&f.app, 20);
    ROW_INT("brightness cannot change while signalling", 60, f.app.brightness);
    sos_app_on_close(&f.app);
    ROW_INT("previous level back after the App closed", 47, f.host.backlight);
    ROW_INT("the backlight was set once per signal (no per-flash switching)", 3, fake_host_count(&f.host, CALL_BACKLIGHT));

    /* a second signal restores to the level that is current then */
    f.host.backlight = 20;
    sos_app_set_brightness(&f.app, 90);
    hold_start(&f);
    sos_app_on_error(&f.app);
    ROW_INT("second signal restores the level it found (20 %)", 20, f.host.backlight);
}
