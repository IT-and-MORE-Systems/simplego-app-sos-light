/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Signal player: start, repeat, stop from every state.
 */
#include "tests.h"
#include "test_util.h"
#include "fake_host.h"
#include "sos_player.h"

#define MAXEV 4096
typedef struct { uint32_t t[MAXEV]; bool on[MAXEV]; int n; } rec_t;

typedef struct {
    fake_clock_t clk;
    fake_host_t  host;
    rec_t        rec;
    sos_player_t p;
    sos_seq_t    q;
} fix_t;

static void rec_out(void *ctx, bool on, uint32_t t)
{
    rec_t *r = ctx;
    if (r->n < MAXEV) { r->t[r->n] = t; r->on[r->n] = on; r->n++; }
}

static void fix_init(fix_t *f, uint32_t t0, uint8_t backlight)
{
    memset(f, 0, sizeof(*f));
    f->clk.t = t0;
    fake_host_init(&f->host, backlight);
    sos_player_cfg_t cfg = { .clock = { fake_clock_now, &f->clk },
        .host = fake_host_iface(&f->host), .out = rec_out, .out_ctx = &f->rec,
        .unit_ms = SOS_UNIT_MS };
    sos_player_init(&f->p, &cfg);
    sos_seq_build_sos(&f->q);
}

static void advance(fix_t *f, uint32_t ms)
{
    for (uint32_t i = 0; i < ms; i++) { f->clk.t++; sos_player_poll(&f->p); }
}

static int on_edges(const fix_t *f)
{
    int n = 0;
    for (int i = 0; i < f->rec.n; i++) if (f->rec.on[i]) n++;
    return n;
}

static void stop_case(const char *name, uint32_t after_ms, bool expect_level_before)
{
    static fix_t f;
    fix_init(&f, 5000, 55);
    CHECK(sos_player_start(&f.p, &f.q, SOS_PROFILE_RESERVE, 80) == SOS_START_OK);
    advance(&f, after_ms);
    char nm[128];
    snprintf(nm, sizeof nm, "stop %s: light before the stop", name);
    ROW_BOOL(nm, expect_level_before, sos_player_level(&f.p));
    int restores_before = f.host.restore_calls;
    snprintf(nm, sizeof nm, "stop %s: stop() reports a change", name);
    ROW_BOOL(nm, true, sos_player_stop(&f.p, SOS_STOP_GO_TAP));
    snprintf(nm, sizeof nm, "stop %s: light off at once", name);
    ROW_BOOL(nm, false, sos_player_level(&f.p));
    snprintf(nm, sizeof nm, "stop %s: state is idle", name);
    ROW_INT(nm, SOS_ST_IDLE, sos_player_state(&f.p));
    snprintf(nm, sizeof nm, "stop %s: restore asked exactly once", name);
    ROW_INT(nm, 1, f.host.restore_calls - restores_before);
    snprintf(nm, sizeof nm, "stop %s: phone is as before", name);
    ROW_BOOL(nm, true, fake_host_pristine(&f.host) && f.host.backlight == 55);
    int edges = f.rec.n;
    advance(&f, 5000);
    snprintf(nm, sizeof nm, "stop %s: no light edge after the stop", name);
    ROW_INT(nm, edges, f.rec.n);
}

void test_player(void)
{
    test_group("signal player");
    static fix_t f;

    /* idle */
    fix_init(&f, 1000, 55);
    ROW_INT("new player is idle", SOS_ST_IDLE, sos_player_state(&f.p));
    ROW_BOOL("stop from idle changes nothing", false, sos_player_stop(&f.p, SOS_STOP_GO_TAP));
    ROW_INT("stop from idle: no host call", 0, f.host.n_log);
    ROW_INT("stop from idle: no edge", 0, f.rec.n);
    advance(&f, 1000);
    ROW_INT("poll while idle: no edge", 0, f.rec.n);
    uint32_t t_start = f.clk.t;

    /* start */
    ROW_INT("start", SOS_START_OK, sos_player_start(&f.p, &f.q, SOS_PROFILE_NORMAL, 80));
    ROW_INT("state after start", SOS_ST_SIGNALLING, sos_player_state(&f.p));
    ROW_BOOL("light on at the moment of the start", true, sos_player_level(&f.p));
    ROW_INT("first edge time is the start time", t_start, f.rec.t[0]);
    ROW_BOOL("first edge is on", true, f.rec.on[0]);
    ROW_INT("start while signalling is refused", SOS_START_BUSY,
            sos_player_start(&f.p, &f.q, SOS_PROFILE_RESERVE, 50));
    ROW_INT("the refused start made no host call", 2, f.host.n_log);   /* awake + backlight */

    /* repeat: three passes of 30 units give 3 x 9 flashes, same pattern */
    advance(&f, 3 * 30 * 200 - 100);
    ROW_INT("three passes (minus 100 ms): flashes", 3 * 9, on_edges(&f));
    ROW_GE("completed passes", 2, f.p.repeats);
    int pat_ok = 1;
    for (int i = 0; i < 9; i++) {
        /* pass k starts at 1000 + k*6000: the nine onsets have the same offsets */
        uint32_t base[2] = { f.rec.t[0], f.rec.t[18] };
        if (f.rec.t[2 * i] - base[0] != f.rec.t[18 + 2 * i] - base[1]) pat_ok = 0;
    }
    ROW_INT("second pass repeats the first (onset offsets equal)", 1, pat_ok);
    ROW_INT("pass length: first onset of pass 2 after pass 1", 6000, f.rec.t[18] - f.rec.t[0]);

    /* stop from every state of the cycle */
    stop_case("in the first dot (50 ms)", 50, true);
    stop_case("in the first gap (300 ms)", 300, false);
    stop_case("in a dash (1500 ms)", 1500, true);
    stop_case("between two dashes (1900 ms)", 1900, false);
    stop_case("in the last dot", 23 * 200 - 100, true);
    stop_case("in the repeat gap (24 units)", 24 * 200, false);
    stop_case("exactly at a pass boundary (6000 ms)", 6000, true);
    stop_case("in the second pass (6500 ms)", 6500, true);

    /* stopping: the host's restore fails a few times, then succeeds */
    fix_init(&f, 0, 40);
    sos_player_start(&f.p, &f.q, SOS_PROFILE_RESERVE, 80);
    advance(&f, 500);
    f.host.restore_fail_times = 3;
    sos_player_stop(&f.p, SOS_STOP_ERROR);
    ROW_INT("restore failing: state is stopping", SOS_ST_STOPPING, sos_player_state(&f.p));
    ROW_BOOL("restore failing: light is already off", false, sos_player_level(&f.p));
    ROW_BOOL("second stop while stopping changes nothing", false, sos_player_stop(&f.p, SOS_STOP_GO_TAP));
    ROW_INT("start while stopping is refused", SOS_START_BUSY, sos_player_start(&f.p, &f.q, SOS_PROFILE_NORMAL, 80));
    int edges = f.rec.n;
    advance(&f, 700);
    ROW_INT("restore failing: still stopping after 700 ms", SOS_ST_STOPPING, sos_player_state(&f.p));
    advance(&f, 100);
    ROW_INT("restore succeeds on the fourth try: idle", SOS_ST_IDLE, sos_player_state(&f.p));
    ROW_INT("restore calls (3 failed, 1 ok)", 4, f.host.restore_calls);
    ROW_BOOL("restore_failed not set", false, f.p.restore_failed);
    ROW_BOOL("phone restored", true, fake_host_pristine(&f.host) && f.host.backlight == 40);
    ROW_INT("no light edge while stopping", edges, f.rec.n);

    /* the host never confirms: after the retries the player gives up and
     * flags it; the host restores by itself when the App ends */
    fix_init(&f, 0, 40);
    sos_player_start(&f.p, &f.q, SOS_PROFILE_RESERVE, 80);
    f.host.restore_fail_times = 1000;
    sos_player_stop(&f.p, SOS_STOP_ERROR);
    advance(&f, 5000);
    ROW_INT("restore never confirmed: back to idle", SOS_ST_IDLE, sos_player_state(&f.p));
    ROW_BOOL("restore_failed is flagged", true, f.p.restore_failed);
    ROW_INT("restore tried 8 times", SOS_RESTORE_RETRIES, f.host.restore_calls);
    ROW_BOOL("phone still held", false, fake_host_pristine(&f.host));
    fake_host_app_ended(&f.host);
    ROW_BOOL("host restores by itself when the App ends", true, fake_host_pristine(&f.host) && f.host.backlight == 40);

    /* start with an empty sequence */
    fix_init(&f, 0, 40);
    sos_seq_t empty = {0};
    ROW_INT("start with an empty sequence", SOS_START_EMPTY, sos_player_start(&f.p, &empty, SOS_PROFILE_NORMAL, 80));
    ROW_INT("empty start: no host call", 0, f.host.n_log);
    ROW_INT("empty start: still idle", SOS_ST_IDLE, sos_player_state(&f.p));

    /* the 32 bit clock wraps in the middle of a pass */
    fix_init(&f, 0xFFFFFF00u, 40);
    sos_player_start(&f.p, &f.q, SOS_PROFILE_NORMAL, 80);
    advance(&f, 30 * 200 - 1);
    ROW_INT("clock wrap: flashes in one pass", 9, on_edges(&f));
    int wrap_ok = 1;
    uint32_t expect_on[9] = { 0, 400, 800, 1200, 2000, 2800, 3600, 4000, 4400 };
    for (int i = 0; i < 9; i++)
        if (f.rec.t[2 * i] != 0xFFFFFF00u + expect_on[i]) wrap_ok = 0;
    ROW_INT("clock wrap: onsets at 0,400,800,1200,2000,2800,3600,4000,4400 ms", 1, wrap_ok);

    /* a poll that comes very late (a busy host): edges come in order with
     * their scheduled times and the level ends up right */
    fix_init(&f, 1000, 40);
    sos_player_start(&f.p, &f.q, SOS_PROFILE_NORMAL, 80);
    f.clk.t = 1000 + 2300;          /* in the middle of the 2nd dash (units 12..?) */
    sos_player_poll(&f.p);
    int ordered = 1;
    for (int i = 1; i < f.rec.n; i++) if ((int32_t)(f.rec.t[i] - f.rec.t[i - 1]) <= 0) ordered = 0;
    ROW_INT("late poll: edges in order", 1, ordered);
    /* unit 11 (2200..2400 ms) is in the 1st dash gap? timeline index 11 */
    ROW_BOOL("late poll: level matches the timeline at +2300 ms",
             "=.=.=.===.===.===.=.=.=......."[11] == '=', sos_player_level(&f.p));
}
