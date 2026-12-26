/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The end of the signal: two or three taps, how far apart, and the time in
 * which no touch does anything.
 */
#include "tests.h"
#include "test_util.h"
#include "fake_host.h"
#include "sos_app.h"

typedef struct {
    fake_clock_t clk;
    fake_host_t  host;
    sos_app_t    app;
} fix_t;

static void tick(fix_t *f, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) { f->clk.t++; sos_app_poll(&f->app); }
}

/* longer ways in steps of 10 ms, as the page's timer does them */
static void run(fix_t *f, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i += 10) { f->clk.t += 10; sos_app_poll(&f->app); }
}

/* a running signal, right at its first flash */
static void begin(fix_t *f, uint32_t t0, int taps, int lock, int own)
{
    memset(f, 0, sizeof(*f));
    f->clk.t = t0;
    fake_host_init(&f->host, 50);
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &f->clk }, .host = fake_host_iface(&f->host) };
    sos_app_init(&f->app, &cfg);
    sos_app_set_end(&f->app, taps, lock, own);
    sos_app_go_down(&f->app);
    tick(f, SOS_HOLD_MS);
    sos_app_go_up(&f->app);
    tick(f, SOS_PART_MS + SOS_DARK_MS);
    CHECK(sos_app_signalling(&f->app) && f->app.flashed && f->app.first_ms == f->clk.t);
}

static bool on(const fix_t *f) { return sos_app_signalling(&f->app); }
static void touch(fix_t *f) { sos_app_touch(&f->app, f->clk.t); }

void test_end(void)
{
    static fix_t f;
    test_group("the end: taps");
    begin(&f, 5000, 2, SOS_LOCK_OFF, 25);
    touch(&f); tick(&f, 450); touch(&f);
    ROW_BOOL("double tap, 450 ms apart: ends", false, on(&f));
    ROW_INT("the reason is the taps", SOS_STOP_TAP, f.app.player.stop_reason);

    begin(&f, 5000, 2, SOS_LOCK_OFF, 25);
    touch(&f); tick(&f, 451); touch(&f);
    ROW_BOOL("double tap, 451 ms apart: goes on", true, on(&f));
    tick(&f, 450); touch(&f);
    ROW_BOOL("the late touch counts as a new first one", false, on(&f));

    begin(&f, 5000, 2, SOS_LOCK_OFF, 25);
    for (int i = 0; i < 20; i++) { touch(&f); tick(&f, 600); }
    ROW_BOOL("20 single touches: goes on", true, on(&f));

    begin(&f, 5000, 3, SOS_LOCK_OFF, 25);
    touch(&f); tick(&f, 200); touch(&f);
    ROW_BOOL("triple tap: two touches do nothing", true, on(&f));
    tick(&f, 1000);
    touch(&f); tick(&f, 450); touch(&f); tick(&f, 450); touch(&f);
    ROW_BOOL("triple tap, 450 ms apart each: ends", false, on(&f));
    begin(&f, 5000, 3, SOS_LOCK_OFF, 25);
    touch(&f); tick(&f, 100); touch(&f); tick(&f, 451); touch(&f);
    ROW_BOOL("triple tap, the third too late: goes on", true, on(&f));
    tick(&f, 100); touch(&f); tick(&f, 100); touch(&f);
    ROW_BOOL("the late one is the first of the next three", false, on(&f));

    begin(&f, 0xFFFFFFFFu - 2100u, 2, SOS_LOCK_OFF, 25);
    while (f.clk.t != 0xFFFFFFFFu - 100u) tick(&f, 1);
    touch(&f); tick(&f, 300); touch(&f);
    ROW_BOOL("a double tap across the clock's wrap: ends", false, on(&f));

    /* dark before the first flash: the taps count already */
    memset(&f, 0, sizeof f);
    f.clk.t = 100;
    fake_host_init(&f.host, 50);
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &f.clk }, .host = fake_host_iface(&f.host) };
    sos_app_init(&f.app, &cfg);
    sos_app_go_down(&f.app); tick(&f, SOS_HOLD_MS); sos_app_go_up(&f.app);
    touch(&f); tick(&f, 100); touch(&f);
    ROW_INT("touches while the page parts do nothing", SOS_PH_PARTING, f.app.phase);
    tick(&f, SOS_PART_MS);
    touch(&f); tick(&f, 100); touch(&f);
    ROW_BOOL("a double tap before the first flash: no flash comes", false, f.app.flashed || on(&f));

    test_group("the end: no touch ends it for a time");
    begin(&f, 5000, 2, 1, 25);
    ROW_INT("1 minute is set", 1, sos_app_lock_minutes(&f.app));
    for (int i = 0; i < 590; i++) { touch(&f); run(&f, 100); }
    ROW_BOOL("590 touches in 59 s: goes on", true, on(&f));
    while (f.clk.t - f.app.first_ms < 59900) run(&f, 10);
    touch(&f);
    while (f.clk.t - f.app.first_ms < 60000) tick(&f, 1);
    touch(&f);
    ROW_BOOL("the last touch in the time and the first after it are no double tap", true, on(&f));
    ROW_INT("the time counts from the first flash", 60000, (long long)(f.clk.t - f.app.first_ms));
    tick(&f, 200); touch(&f);
    ROW_BOOL("the second touch after it ends the signal", false, on(&f));

    begin(&f, 5000, 2, 1, 25);
    run(&f, 200000);
    ROW_BOOL("after the time the signal goes on by itself", true, on(&f));
    touch(&f); tick(&f, 100); touch(&f);
    ROW_BOOL("and the double tap ends it", false, on(&f));

    begin(&f, 5000, 3, SOS_LOCK_OWN, 2);
    ROW_INT("own time: 2 minutes", 2, sos_app_lock_minutes(&f.app));
    run(&f, 119000);
    for (int i = 0; i < 3; i++) { touch(&f); tick(&f, 100); }
    ROW_BOOL("a triple tap after 119 s: goes on", true, on(&f));
    run(&f, 2000);
    for (int i = 0; i < 3; i++) { touch(&f); tick(&f, 100); }
    ROW_BOOL("a triple tap after 121 s: ends", false, on(&f));

    /* the clock's wrap inside the time */
    begin(&f, 0xFFFFFFFFu - 30000u, 2, 1, 25);
    run(&f, 50000);
    ROW_BOOL("the clock has wrapped", true, f.clk.t < 100000u);
    touch(&f); tick(&f, 100); touch(&f);
    ROW_BOOL("50 s, over the clock's wrap: still no end", true, on(&f));
    run(&f, 11000);
    touch(&f); tick(&f, 100); touch(&f);
    ROW_BOOL("61 s, over the clock's wrap: ends", false, on(&f));

    /* the time is over for good: a signal of 50 days is not locked again */
    begin(&f, 5000, 2, 15, 25);
    run(&f, 15 * 60000);
    f.app.first_ms = f.clk.t - 5000;            /* the clock came round */
    touch(&f); tick(&f, 100); touch(&f);
    ROW_BOOL("the clock came round once: the time does not begin again", false, on(&f));

    test_group("the end: settings");
    memset(&f, 0, sizeof f);
    fake_host_init(&f.host, 50);
    sos_app_init(&f.app, &cfg);
    ROW_INT("default: double tap", 2, f.app.end_taps);
    ROW_INT("default: no lock time", 0, sos_app_lock_minutes(&f.app));
    static const int locks[] = { 0, 1, 5, 15 };
    for (unsigned i = 0; i < 4; i++) {
        sos_app_set_end(&f.app, 3, locks[i], 25);
        ROW_INT("a lock time that is offered", locks[i], sos_app_lock_minutes(&f.app));
    }
    sos_app_set_end(&f.app, 3, SOS_LOCK_OWN, 120);
    ROW_INT("own minutes: 120", 120, sos_app_lock_minutes(&f.app));
    sos_app_set_end(&f.app, 3, SOS_LOCK_OWN, 121);
    sos_app_set_end(&f.app, 3, SOS_LOCK_OWN, 0);
    sos_app_set_end(&f.app, 3, 7, 25);
    sos_app_set_end(&f.app, 1, 5, 25);
    sos_app_set_end(&f.app, 4, 5, 25);
    ROW_INT("values that do not exist change nothing", 120, sos_app_lock_minutes(&f.app));
    ROW_INT("  nor the taps", 3, f.app.end_taps);
}
