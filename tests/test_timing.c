/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Timing unit by unit. Expected timelines are written by hand as strings:
 * '=' is one unit of light, '.' one unit of dark.
 */
#include "tests.h"
#include "test_util.h"
#include "sos_morse.h"
#include "sos_player.h"

#include <stdlib.h>

#define MAXEV 4096
typedef struct {
    uint32_t t[MAXEV];
    bool on[MAXEV];
    int n;
} rec_t;

static void rec_out(void *ctx, bool on, uint32_t t)
{
    rec_t *r = ctx;
    if (r->n < MAXEV) { r->t[r->n] = t; r->on[r->n] = on; r->n++; }
}

static uint32_t nohost_ok_calls;
static sos_host_result_t ok0(void *c) { (void)c; nohost_ok_calls++; return SOS_HOST_OK; }
static sos_host_result_t ok1(void *c, uint8_t p) { (void)c; (void)p; nohost_ok_calls++; return SOS_HOST_OK; }

static sos_host_t okhost(void)
{
    sos_host_t h = { NULL, ok0, ok0, ok0, ok1, ok0, ok0 };
    return h;
}

/* seq to a timeline string of one pass, with its repeat gap */
static void seq_timeline(const sos_seq_t *q, char *out)
{
    for (unsigned i = 0; i < q->n; i++)
        for (unsigned u = 0; u < SOS_SEG_UNITS(q->seg[i]); u++)
            *out++ = SOS_SEG_IS_ON(q->seg[i]) ? '=' : '.';
    for (unsigned u = 0; u < q->repeat_units; u++) *out++ = '.';
    *out = 0;
}

/* run the player for `cycles` passes against a hand-written timeline:
 * level at the middle of every unit, and the exact edge times */
static void check_player_timeline(const char *name, const sos_seq_t *q,
                                  const char *timeline, int cycles)
{
    fake_clock_t clk = { 1000 };
    rec_t rec = {0};
    sos_player_cfg_t cfg = { .clock = { fake_clock_now, &clk }, .host = okhost(),
                             .out = rec_out, .out_ctx = &rec, .unit_ms = SOS_UNIT_MS };
    static sos_player_t p;
    sos_player_init(&p, &cfg);
    CHECK(sos_player_start(&p, q, SOS_PROFILE_NORMAL, 80) == SOS_START_OK);

    size_t len = strlen(timeline);
    size_t total = len * (size_t)cycles;
    int bad = 0;
    for (size_t k = 0; k < total; k++) {
        clk.t = 1000 + (uint32_t)(k * SOS_UNIT_MS) + SOS_UNIT_MS / 2;
        sos_player_poll(&p);
        bool want = timeline[k % len] == '=';
        if (sos_player_level(&p) != want) bad++;
    }
    char nm[160];
    snprintf(nm, sizeof nm, "%s: level in the middle of each of %lu units", name, (unsigned long)total);
    ROW_INT(nm, 0, bad);

    /* exact edges: every change in the timeline */
    int want_n = 0, mism = 0;
    bool prev = false;
    for (size_t k = 0; k < total; k++) {
        bool on = timeline[k % len] == '=';
        if (on != prev) {
            uint32_t want_t = 1000 + (uint32_t)(k * SOS_UNIT_MS);
            if (want_n >= rec.n || rec.t[want_n] != want_t || rec.on[want_n] != on) mism++;
            want_n++;
            prev = on;
        }
    }
    snprintf(nm, sizeof nm, "%s: edge times (200 ms grid)", name);
    ROW_INT(nm, 0, mism);
    snprintf(nm, sizeof nm, "%s: number of edges", name);
    ROW_INT(nm, want_n, rec.n);
}

static void check_seq(const char *name, const char *text, const char *timeline)
{
    sos_seq_t q;
    char got[SOS_SEQ_MAX_SEGS * 4];
    sos_text_status_t st = sos_seq_build_text(&q, text);
    char nm[160];
    snprintf(nm, sizeof nm, "%s: builds", name);
    ROW_INT(nm, SOS_TEXT_OK, st);
    if (st != SOS_TEXT_OK) return;
    seq_timeline(&q, got);
    snprintf(nm, sizeof nm, "%s: timeline", name);
    ROW_STR(nm, timeline, got);
}

void test_timing(void)
{
    test_group("timing");
    sos_seq_t q;

    /* SOS prosign: 3 dots, 3 dashes, 3 dots, ONE continuous run with a unit
     * between all marks (no letter gaps inside), then 7 units of dark. */
    sos_seq_build_sos(&q);
    char got[256];
    seq_timeline(&q, got);
    ROW_STR("SOS sequence", "=.=.=.===.===.===.=.=.=.......", got);
    ROW_INT("SOS: marks and gaps (segments)", 17, q.n);
    ROW_INT("SOS: one pass without the repeat gap, units", 23, sos_seq_units(&q));
    ROW_INT("SOS: repeat gap, units", 7, q.repeat_units);
    ROW_INT("SOS: one pass + gap in milliseconds", 30 * 200, (30) * (int)SOS_UNIT_MS);
    check_player_timeline("SOS player", &q, "=.=.=.===.===.===.=.=.=.......", 3);

    /* custom texts */
    check_seq("E", "E", "=" "..............");
    check_seq("T", "T", "===" "..............");
    check_seq("A (.-)", "A", "=.===" "..............");
    check_seq("lower case a", "a", "=.===" "..............");
    check_seq("EE: letter gap 3", "EE", "=...=" "..............");
    check_seq("E E: word gap 7", "E E", "=.......=" "..............");
    check_seq("E   E: spaces collapse", "E   E", "=.......=" "..............");
    check_seq("' E E ': outer spaces ignored", " E E ", "=.......=" "..............");
    check_seq("AB E", "AB E", "=.===...===.=.=.=......." "=" "..............");
    check_seq("SOS typed as letters (letter gaps)", "SOS",
              "=.=.=" "..." "===.===.===" "..." "=.=.=" "..............");
    check_seq("5 (.....)", "5", "=.=.=.=.=" "..............");
    check_seq("0 (-----)", "0", "===.===.===.===.===" "..............");
    check_seq("? (..--..)", "?", "=.=.===.===.=.=" "..............");
    check_seq("@ (.--.-.)", "@", "=.===.===.=.===.=" "..............");
    check_seq("é (..-..)", "\xC3\xA9", "=.=.===.=.=" "..............");
    check_seq("digits then letter, no space", "1A", "=.===.===.===.===" "..." "=.===" "..............");

    ROW_INT("custom: repeat gap, units", 14, (sos_seq_build_text(&q, "A"), q.repeat_units));

    sos_seq_build_text(&q, "AB E");
    seq_timeline(&q, got);
    check_player_timeline("'AB E' player", &q, got, 3);

    sos_seq_build_text(&q, "HELP");
    seq_timeline(&q, got);
    check_player_timeline("'HELP' player", &q, got, 2);

    /* a refused text builds nothing */
    ROW_INT("text with '!' does not build", SOS_TEXT_BAD_CHAR, sos_seq_build_text(&q, "A!"));
    ROW_INT("the failed build left an empty sequence", 0, q.n);
    ROW_INT("empty text does not build", SOS_TEXT_EMPTY, sos_seq_build_text(&q, ""));

    /* the longest message fits the segment buffer: 64 times the longest
     * code (6 marks) */
    char t[80];
    memset(t, '.', 64); t[64] = 0;          /* 64 full stops: .-.-.- each */
    ROW_INT("64 full stops build", SOS_TEXT_OK, sos_seq_build_text(&q, t));
    ROW_LE("64 full stops: segments within the buffer", SOS_SEQ_MAX_SEGS, q.n);
    ROW_INT("64 full stops: segments", 64 * 11 + 63, q.n);
    memset(t, '0', 64);
    ROW_INT("64 zeros build", SOS_TEXT_OK, sos_seq_build_text(&q, t));
    (void)nohost_ok_calls;
}
