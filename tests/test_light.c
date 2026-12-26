/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The flashlight: from a tap or GO to the light, that nothing changes it, and
 * every way it ends.
 */
#include "tests.h"
#include <stdlib.h>
#include "test_util.h"
#include "fake_host.h"
#include "sos_app.h"
#include "sos_film.h"
#include "sos_saved.h"

typedef struct {
    fake_clock_t clk;
    fake_host_t  host;
    sos_app_t    app;
    int          edges;         /* changes of the light */
    bool         on;
    uint32_t     edge_ms;
    int          phases;
    sos_phase_t  phase[8];
} fix_t;

static void light_cb(void *ctx, bool on, uint32_t t)
{
    fix_t *f = ctx;
    f->edges++;
    f->on = on;
    f->edge_ms = t;
}

static void phase_cb(void *ctx, sos_phase_t ph)
{
    fix_t *f = ctx;
    if (f->phases < 8) f->phase[f->phases] = ph;
    f->phases++;
}

static void fresh(fix_t *f, uint32_t t0)
{
    memset(f, 0, sizeof(*f));
    f->clk.t = t0;
    fake_host_init(&f->host, 50);
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &f->clk }, .host = fake_host_iface(&f->host),
                          .on_light = light_cb, .ui_ctx = f };
    sos_app_init(&f->app, &cfg);
    f->app.on_phase = phase_cb;
}

static void run(fix_t *f, uint32_t ms, uint32_t every)
{
    for (uint32_t i = 0; i < ms; i += every) { f->clk.t += every; sos_app_poll(&f->app); }
}

/* the light is on, after a tap in its own section */
static void lit(fix_t *f, uint32_t t0, int taps, int lock)
{
    fresh(f, t0);
    sos_app_set_tab(&f->app, SOS_TAB_LIGHT);
    sos_app_set_end(&f->app, taps, lock, 25);
    CHECK(sos_app_light(&f->app, 0));
    run(f, SOS_PART_MS, 1);
    CHECK(f->on && f->app.phase == SOS_PH_SIGNAL);
}

static void touches(fix_t *f, int n)
{
    for (int i = 0; i < n; i++) { sos_app_touch(&f->app, f->clk.t); run(f, 150, 10); }
}

/* the light is off, the host was asked once, everything is as before */
static void ended(fix_t *f, const char *how, sos_stop_reason_t why)
{
    char nm[96];
    snprintf(nm, sizeof nm, "%s: the light goes off, once", how);
    ROW_BOOL(nm, true, !f->on && f->edges == 2);
    snprintf(nm, sizeof nm, "%s: the reason", how);
    ROW_INT(nm, why, f->app.player.stop_reason);
    snprintf(nm, sizeof nm, "%s: the host was asked to restore, once", how);
    ROW_INT(nm, 1, fake_host_count(&f->host, CALL_RESTORE));
    snprintf(nm, sizeof nm, "%s: the Phone is as before", how);
    ROW_BOOL(nm, true, fake_host_pristine(&f->host));
    run(f, SOS_RETURN_MS + 100, 10);
    snprintf(nm, sizeof nm, "%s: then the page, section Flashlight", how);
    ROW_BOOL(nm, true, f->app.phase == SOS_PH_PAGE && f->app.tab == SOS_TAB_LIGHT && !sos_app_busy(&f->app));
}

void test_light(void)
{
    static fix_t f;
    uint32_t t;
    bool on;

    test_group("flashlight: numbers that are kept");
    ROW_INT("SOS", 0, SOS_TAB_SOS);
    ROW_INT("Custom Morse", 1, SOS_TAB_CUSTOM);
    ROW_INT("Flashlight", 2, SOS_TAB_LIGHT);

    test_group("flashlight: on");
    fresh(&f, 5000);
    ROW_BOOL("a tap on the name from another section", true, sos_app_light(&f.app, SOS_OPEN_MS));
    ROW_INT("  the section is chosen", SOS_TAB_LIGHT, f.app.tab);
    ROW_BOOL("  a second tap does nothing", false, sos_app_light(&f.app, SOS_OPEN_MS));
    run(&f, SOS_OPEN_MS - 1, 1);
    ROW_INT("  219 ms: the page still slides over", SOS_PH_OPENING, f.app.phase);
    run(&f, 1, 1);
    ROW_INT("  220 ms: it parts", SOS_PH_PARTING, f.app.phase);
    run(&f, SOS_PART_MS - 1, 1);
    ROW_INT("  779 ms: no light yet, the host was not asked", 0, f.edges + f.host.n_log);
    run(&f, 1, 1);
    ROW_BOOL("  780 ms: the light is on, without a dark pause", true, f.on && f.edges == 1 && f.edge_ms == f.clk.t);
    ROW_INT("  the set brightness", 80, f.host.backlight);
    ROW_BOOL("  the automatic lock waits", true, f.host.auto_lock_held);
    ROW_INT("  the phases: opening, parting, light", 3, f.phases);
    ROW_BOOL("  the player has no next edge", false, sos_player_next_edge(&f.app.player, &t, &on));

    fresh(&f, 5000);
    (void)sos_app_light(&f.app, SOS_OPEN_MS);
    run(&f, 231, 33);
    run(&f, 561, 33);
    ROW_LE("a slow page (33 ms a step) is not late by more than a step", 33, f.edge_ms - 5780);

    lit(&f, 5000, 2, SOS_LOCK_OFF);
    ROW_INT("a tap in the section itself: 560 ms", 5560, f.edge_ms);
    ROW_BOOL("  not GO's doing: no gold in its line", false, f.app.by_go);

    fresh(&f, 5000);
    sos_app_set_tab(&f.app, SOS_TAB_LIGHT);
    ROW_BOOL("the section alone makes no light", true, f.app.phase == SOS_PH_PAGE && f.edges == 0);
    sos_app_go_down(&f.app);
    run(&f, SOS_HOLD_MS, 1);
    ROW_INT("GO held for a second: the page parts", SOS_PH_PARTING, f.app.phase);
    ROW_BOOL("  GO's doing", true, f.app.by_go);
    sos_app_go_up(&f.app);
    run(&f, SOS_PART_MS, 1);
    ROW_BOOL("  and the light is on", true, f.on);

    fresh(&f, 5000);
    sos_app_go_down(&f.app);
    run(&f, 500, 10);
    (void)sos_app_light(&f.app, 0);
    run(&f, 3000, 10);
    touches(&f, 2);
    run(&f, 2000, 10);
    ROW_BOOL("a finger that stays on GO starts nothing after it", true, f.app.phase == SOS_PH_PAGE && f.edges == 2);

    test_group("flashlight: nothing changes it");
    lit(&f, 0xFFFFFFFFu - 3600000u, 2, SOS_LOCK_OFF);      /* the clock wraps on the way */
    run(&f, 3u * 3600000u, 50);
    ROW_BOOL("3 hours, over the clock's wrap: still on", true, f.on && sos_app_signalling(&f.app));
    ROW_INT("  changes of the light since it came on", 0, f.edges - 1);
    ROW_INT("  the host was not asked for anything more", 2, f.host.n_log);
    touches(&f, 1);
    run(&f, 1000, 10);
    ROW_BOOL("  one touch does nothing", true, f.on);
    touches(&f, 2);
    ended(&f, "after 3 hours a double tap", SOS_STOP_TAP);

    test_group("flashlight: every way it ends");
    lit(&f, 5000, 2, SOS_LOCK_OFF);
    run(&f, 1000, 10);
    touches(&f, 2);
    ended(&f, "double tap", SOS_STOP_TAP);

    lit(&f, 5000, 3, SOS_LOCK_OFF);
    touches(&f, 2);
    ROW_BOOL("triple tap set: two do nothing", true, f.on);
    run(&f, 1000, 10);
    touches(&f, 3);
    ended(&f, "triple tap", SOS_STOP_TAP);

    lit(&f, 5000, 2, 1);
    ROW_INT("the lock time counts from the moment it is on", f.edge_ms, f.app.first_ms);
    while (f.clk.t - f.edge_ms < 59000) touches(&f, 2);
    ROW_BOOL("within the lock time no touch ends it", true, f.on);
    while (f.clk.t - f.edge_ms < 60000) run(&f, 10, 1);
    touches(&f, 2);
    ended(&f, "after the lock time a double tap", SOS_STOP_TAP);

    lit(&f, 5000, 2, 15);
    sos_app_on_close(&f.app);
    ended(&f, "closed, in the lock time", SOS_STOP_APP_CLOSED);
    lit(&f, 5000, 2, 15);
    sos_app_on_lock(&f.app);
    ended(&f, "the Phone's lock", SOS_STOP_LOCK);
    lit(&f, 5000, 2, SOS_LOCK_OFF);
    sos_app_on_error(&f.app);
    ended(&f, "an error", SOS_STOP_ERROR);

    /* on the way there */
    static const uint32_t at[3] = { 100, 300, 700 };
    for (int i = 0; i < 3; i++) {
        char nm[96];
        fresh(&f, 5000);
        (void)sos_app_light(&f.app, SOS_OPEN_MS);
        run(&f, at[i], 10);
        if (i == 1) sos_app_on_lock(&f.app);
        else sos_app_on_close(&f.app);
        run(&f, 3000, 10);
        snprintf(nm, sizeof nm, "gone after %u ms, before the light: no light, nothing asked", (unsigned)at[i]);
        ROW_BOOL(nm, true, f.edges == 0 && f.host.n_log == 0 && f.app.phase == SOS_PH_PAGE);
    }

    test_group("flashlight: the power profile and the host");
    lit(&f, 5000, 2, SOS_LOCK_OFF);
    touches(&f, 2);
    ROW_INT("Normal pauses nothing: awake, backlight, restore", 3, f.host.n_log);
    fresh(&f, 5000);
    sos_app_set_profile(&f.app, SOS_PROFILE_RESERVE);
    (void)sos_app_light(&f.app, 0);
    run(&f, SOS_PART_MS, 1);
    ROW_BOOL("Reserve pauses radios and background apps", true, !f.host.wifi_on && !f.host.bt_on && !f.host.bg_running);
    touches(&f, 2);
    ended(&f, "Reserve", SOS_STOP_TAP);

    fresh(&f, 5000);
    f.host.deny_mask = 1u << CALL_BACKLIGHT;
    (void)sos_app_light(&f.app, 0);
    run(&f, SOS_PART_MS, 1);
    ROW_BOOL("no backlight: no light, the page comes back", true, f.edges == 0 && f.app.phase == SOS_PH_RETURN);
    ROW_BOOL("  and everything is given back", true, fake_host_pristine(&f.host));

    lit(&f, 5000, 2, SOS_LOCK_OFF);
    f.host.restore_fail_times = 2;
    touches(&f, 2);
    run(&f, 1000, 10);
    ROW_INT("a restore that fails is asked for again", 3, fake_host_count(&f.host, CALL_RESTORE));
    ROW_BOOL("  until it is done", true, fake_host_pristine(&f.host));

    test_group("flashlight: the lamp on the page");
    static const struct { int b; unsigned rest, mid, lit, max; uint32_t row; unsigned glow; } k[] = {
        { 10, 210, 51, 0, 0, 0xCEB058, 77 }, { 40, 230, 256, 20, 0, 0xE3D185, 154 },
        { 80, 256, 256, 256, 0, 0xFFFCC1, 256 }, { 100, 256, 256, 256, 256, 0xFFFCC1, 256 } };
    for (unsigned i = 0; i < 4; i++) {
        sos_lamp_view_t v;
        char nm[96];
        sos_lamp_steady((uint8_t)k[i].b, &v);
        snprintf(nm, sizeof nm, "%d %%: star, half, lit, full", k[i].b);
        ROW_BOOL(nm, true, abs((int)v.glass.rest - (int)k[i].rest) <= 1 && abs((int)v.glass.mid - (int)k[i].mid) <= 1 &&
                           abs((int)v.glass.lit - (int)k[i].lit) <= 1 && abs((int)v.glass.max - (int)k[i].max) <= 1);
        snprintf(nm, sizeof nm, "%d %%: the line's colour", k[i].b);
        ROW_INT(nm, k[i].row, v.row);
        snprintf(nm, sizeof nm, "%d %%: its soft light", k[i].b);
        ROW_LE(nm, 1, abs((int)v.row_glow - (int)k[i].glow));
        ROW_INT("  no single element", -1, v.lit);
    }

    test_group("flashlight: kept");
    static uint8_t rec[SOS_SAVED_SIZE];
    fresh(&f, 5000);
    sos_app_set_tab(&f.app, SOS_TAB_LIGHT);
    sos_saved_write(&f.app, rec);
    ROW_INT("the section is stored as 2", 2, rec[3]);
    fresh(&f, 5000);
    ROW_INT("and read", SOS_SAVED_OK, sos_saved_read(&f.app, rec, sizeof rec));
    ROW_INT("  the App opens there", SOS_TAB_LIGHT, f.app.tab);
    ROW_BOOL("  without light", true, f.app.phase == SOS_PH_PAGE && f.edges == 0);
    rec[3] = 1;
    fresh(&f, 5000);
    (void)sos_saved_read(&f.app, rec, sizeof rec);
    ROW_INT("a stored Custom Morse opens Custom Morse", SOS_TAB_CUSTOM, f.app.tab);
}
