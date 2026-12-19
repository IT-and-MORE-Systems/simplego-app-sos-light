/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Flash rate limit (photosensitivity): at most 2.5 flashes per second on
 * average, never more than 3 in any one second.
 */
#include "tests.h"
#include "test_util.h"
#include "sos_morse.h"
#include "sos_player.h"

#define MAXEV 20000
typedef struct {
    uint32_t on_t[MAXEV];     /* onset times */
    int n_on;
} onsets_t;

static void out(void *ctx, bool on, uint32_t t)
{
    onsets_t *o = ctx;
    if (on && o->n_on < MAXEV) o->on_t[o->n_on++] = t;
}

static sos_host_result_t ok0(void *c) { (void)c; return SOS_HOST_OK; }
static sos_host_result_t ok1(void *c, uint8_t p) { (void)c; (void)p; return SOS_HOST_OK; }

typedef struct {
    uint32_t min_interval;
    int      max_in_second;
    double   max_rate;       /* flashes per second over any 4 s window with >=2 */
    int      n;
} stats_t;

static stats_t run(const sos_seq_t *q, uint32_t requested_unit_ms, int passes)
{
    fake_clock_t clk = { 12345 };
    static onsets_t o;
    o.n_on = 0;
    sos_player_cfg_t cfg = { .clock = { fake_clock_now, &clk },
        .host = { NULL, ok0, ok0, ok0, ok1, ok0, ok0 },
        .out = out, .out_ctx = &o, .unit_ms = requested_unit_ms };
    static sos_player_t p;
    sos_player_init(&p, &cfg);
    (void)sos_player_start(&p, q, SOS_PROFILE_NORMAL, 80);
    unsigned pass_units = sos_seq_units(q) + q->repeat_units;
    uint32_t end = clk.t + (uint32_t)passes * pass_units * SOS_UNIT_MS;
    while ((int32_t)(clk.t - end) < 0) { clk.t += 7; sos_player_poll(&p); }
    sos_player_stop(&p, SOS_STOP_GO_TAP);

    stats_t s = { 0xFFFFFFFFu, 0, 0.0, o.n_on };
    for (int i = 1; i < o.n_on; i++) {
        uint32_t d = o.on_t[i] - o.on_t[i - 1];
        if (d < s.min_interval) s.min_interval = d;
    }
    for (int i = 0; i < o.n_on; i++) {
        int c = 0;
        for (int j = i; j < o.n_on && o.on_t[j] - o.on_t[i] < 1000; j++) c++;
        if (c > s.max_in_second) s.max_in_second = c;
    }
    for (int i = 0; i + 1 < o.n_on; i++) {
        /* rate between two onsets i and k, k-i flashes over their span */
        for (int k = i + 1; k < o.n_on && o.on_t[k] - o.on_t[i] <= 4000; k++) {
            double r = (double)(k - i) * 1000.0 / (double)(o.on_t[k] - o.on_t[i]);
            if (r > s.max_rate) s.max_rate = r;
        }
    }
    return s;
}

void test_flash_rate(void)
{
    test_group("flash rate");

    ROW_INT("unit is 200 ms", 200, SOS_UNIT_MS);
    ROW_INT("hard lower limit of the unit is 200 ms", 200, SOS_UNIT_MS_MIN);
    ROW_INT("one dot and one gap at the lower limit: flashes per second x10",
            25, 10 * 1000 / (2 * (int)SOS_UNIT_MS_MIN));

    sos_seq_t q;
    stats_t s;

    sos_seq_build_sos(&q);
    s = run(&q, SOS_UNIT_MS, 4);
    ROW_GE("SOS: shortest onset interval (ms)", 400, s.min_interval);
    ROW_LE("SOS: most flashes in any 1 s window", 3, s.max_in_second);
    ROW_LE("SOS: highest flash rate (per second x100)", 250, (long long)(s.max_rate * 100 + 0.5));

    /* a unit shorter than the limit is clamped: 50 ms, 1 ms and 0 behave as 200 ms */
    uint32_t reqs[] = { 50, 1, 0, 199 };
    for (unsigned i = 0; i < 4; i++) {
        char nm[96];
        s = run(&q, reqs[i], 3);
        snprintf(nm, sizeof nm, "SOS with a requested unit of %u ms: shortest onset interval", (unsigned)reqs[i]);
        ROW_GE(nm, 400, s.min_interval);
    }
    s = run(&q, 400, 3);
    ROW_GE("a slower unit (400 ms) is allowed: shortest interval", 800, s.min_interval);

    /* every character on its own, and the worst texts */
    const char *chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,:?'-/()\"=+@";
    int worst_second = 0;
    uint32_t worst_interval = 0xFFFFFFFFu;
    double worst_rate = 0;
    int runs = 0;
    for (const char *c = chars; *c; c++) {
        char t[4] = { *c, *c, 0, 0 };            /* the character twice */
        char one[2] = { *c, 0 };
        const char *texts[2] = { one, t };
        for (int k = 0; k < 2; k++) {
            CHECK(sos_seq_build_text(&q, texts[k]) == SOS_TEXT_OK);
            s = run(&q, SOS_UNIT_MS, 3);
            if (s.max_in_second > worst_second) worst_second = s.max_in_second;
            if (s.n > 1 && s.min_interval < worst_interval) worst_interval = s.min_interval;
            if (s.max_rate > worst_rate) worst_rate = s.max_rate;
            runs++;
        }
    }
    ROW_INT("every character, alone and doubled: runs", 98, runs);
    ROW_GE("every character: shortest onset interval (ms)", 400, worst_interval);
    ROW_LE("every character: most flashes in any 1 s window", 3, worst_second);
    ROW_LE("every character: highest flash rate (per second x100)", 250, (long long)(worst_rate * 100 + 0.5));

    const char *bad_cases[] = {
        "5555555555", "HHHHHHHH", "SSSSSSSS", "0 0 0 0", "EEEEEEEEEEEE",
        "55 55 55 55 55 55", "4444444444444444444444444444444444444444444444444444444444444444",
        "ABCDEFGHIJKLMNOPQRSTUVWXYZ 0123456789 .,:?'-/()\"=+@"
    };
    worst_second = 0; worst_interval = 0xFFFFFFFFu; worst_rate = 0;
    for (unsigned i = 0; i < sizeof bad_cases / sizeof bad_cases[0]; i++) {
        CHECK(sos_seq_build_text(&q, bad_cases[i]) == SOS_TEXT_OK);
        s = run(&q, SOS_UNIT_MS, 3);
        if (s.max_in_second > worst_second) worst_second = s.max_in_second;
        if (s.min_interval < worst_interval) worst_interval = s.min_interval;
        if (s.max_rate > worst_rate) worst_rate = s.max_rate;
    }
    ROW_GE("dense texts (all dots, 64 characters, full alphabet): shortest interval (ms)", 400, worst_interval);
    ROW_LE("dense texts: most flashes in any 1 s window", 3, worst_second);
    ROW_LE("dense texts: highest flash rate (per second x100)", 250, (long long)(worst_rate * 100 + 0.5));

    /* the pass boundary: the last mark of one pass to the first of the next */
    sos_seq_build_text(&q, "5");
    s = run(&q, SOS_UNIT_MS, 5);
    ROW_GE("repeat boundary of '5': interval between passes (ms)", 400, s.min_interval);
}
