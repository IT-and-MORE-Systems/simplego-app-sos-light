/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The lamp on the page: the film's times against its table, the set
 * strength against its formula, the ruler and GO.
 */
#include "tests.h"
#include "test_util.h"
#include "sos_film.h"

#include <math.h>

static sos_film_at_t at(const sos_marks_t *m, uint32_t t)
{
    sos_film_at_t a;
    sos_film_at(m, t, &a);
    return a;
}

static void step(sos_lamp_t *l, uint32_t *t, uint32_t ms, const sos_marks_t *m, bool run, unsigned go, uint8_t b,
                 sos_lamp_view_t *v)
{
    for (uint32_t i = 0; i < ms; i += 5) { *t += 5; sos_lamp_step(l, *t, m, run, go, b, v); }
}

/* the page's formula, as page-2.html has it */
static void glass(double l, double r, int b, double w[4])
{
    double low = b < 80 ? (b - 10) / 70.0 : 1.0;
    double p = b <= 80 ? 0.10 + 0.90 * pow(low, 0.85) : 1 + (b - 80) / 20.0;
    double z = l * p;
    w[0] = fmax(r, fmin(1, l * 1.2)) * (0.82 + 0.18 * low);
    w[1] = fmin(1, z * 2);
    w[2] = fmax(0, fmin(1, z * 2 - 1));
    w[3] = fmax(0, fmin(1, z - 1));
}

void test_film(void)
{
    test_group("the film's times");
    sos_seq_t q;
    static sos_marks_t m;
    sos_seq_build_sos(&q);
    sos_marks_of(&m, &q);
    ROW_INT("SOS has nine elements", 9, m.n);
    ROW_INT("the fourth is a dash", 3, m.units[3]);
    ROW_INT("at rest until 1000 ms", SOS_ONE, at(&m, 1000).rest);
    ROW_INT("half dim at 1160 ms", SOS_ONE / 2, at(&m, 1160).rest);
    ROW_INT("dim at 1320 ms", 0, at(&m, 1320).rest);
    ROW_INT("the first dot begins at 1320 ms", 0, at(&m, 1321).lit);
    ROW_INT("half lit after 40 ms", SOS_ONE / 2, at(&m, 1360).level);
    ROW_INT("lit after 80 ms", SOS_ONE, at(&m, 1400).level);
    ROW_INT("lit until 80 ms before the dot's end", SOS_ONE, at(&m, 1560).level);
    ROW_INT("half gone 40 ms before the dot's end", SOS_ONE / 2, at(&m, 1600).level);
    ROW_INT("the dot takes 320 ms", -1, at(&m, 1640).lit);
    ROW_INT("dark for 320 ms", -1, at(&m, 1959).lit);
    ROW_INT("then the second dot", 1, at(&m, 1961).lit);
    ROW_INT("the first dash begins after three dots and three gaps", 3, at(&m, 1320 + 6 * 320 + 1).lit);
    ROW_INT("the dash is lit 80 ms before its end", SOS_ONE, at(&m, 1320 + 6 * 320 + 960 - 80).level);
    ROW_INT("the dash takes 960 ms", -1, at(&m, 1320 + 6 * 320 + 960).lit);
    uint32_t last = 1320 + (6 + 3 * 3 + 8) * 320;
    ROW_INT("the last dot goes out", -1, at(&m, last).lit);
    ROW_INT("half back at rest 160 ms later", SOS_ONE / 2, at(&m, last + 160).rest);
    ROW_INT("at rest 320 ms later", SOS_ONE, at(&m, last + 320).rest);
    ROW_INT("the pass ends after 1600 ms at rest", (long long)last + 320 + 1600, sos_film_length(&m));
    int one = 0;
    for (uint32_t t = 0; t < sos_film_length(&m); t++) {
        sos_film_at_t a = at(&m, t);
        if (a.lit >= 0 && a.rest) one++;
    }
    ROW_INT("no element is lit while the row is at rest", 0, one);
    static sos_marks_t none;
    ROW_INT("nothing to play: at rest", SOS_ONE, at(&none, 5000).rest);

    test_group("the set strength");
    double worst = 0;
    for (int b = 10; b <= 100; b++) {
        double low = b < 80 ? (b - 10) / 70.0 : 1.0;
        double p = b <= 80 ? 0.10 + 0.90 * pow(low, 0.85) : 1 + (b - 80) / 20.0;
        worst = fmax(worst, fabs(p - sos_strength_power((uint8_t)b) / (double)SOS_ONE));
        worst = fmax(worst, fabs(low - sos_strength_low((uint8_t)b) / (double)SOS_ONE));
    }
    ROW_LE("91 values against the formula, error in 1/1000", 1, (long long)(worst * 1000 + 0.999));
    ROW_INT("80 % is the film: strength 1", SOS_ONE, sos_strength_power(80));
    ROW_INT("100 %: strength 2", 2 * SOS_ONE, sos_strength_power(100));
    ROW_INT("a lit element at 80 %", 0xFFFCC1, sos_mix(SOS_ROW_LIT_LOW, SOS_ROW_LIT, sos_strength_low(80)));
    ROW_INT("a lit element at 10 %", 0xCEB058, sos_mix(SOS_ROW_LIT_LOW, SOS_ROW_LIT, sos_strength_low(10)));

    test_group("the lamp on the page");
    static sos_lamp_t l;
    sos_lamp_view_t v;
    uint32_t t = 0xFFFFFFFFu - 3000u;               /* over the clock's wrap */
    sos_lamp_init(&l);
    sos_lamp_step(&l, t, &m, true, 0, 80, &v);
    ROW_INT("at rest: the row", SOS_ROW_REST, v.row);
    ROW_INT("at rest: the star", 256, v.glass.rest);
    ROW_INT("at rest: no light", 0, v.glass.mid);
    step(&l, &t, 1320, &m, true, 0, 80, &v);
    ROW_INT("1320 ms: the row is dim", SOS_ROW_DIM, v.row);
    ROW_INT("1320 ms: the star is out", 0, v.glass.rest);
    step(&l, &t, 100, &m, true, 0, 80, &v);
    ROW_INT("the first dot is lit", 0, v.lit);
    ROW_INT("  in the lit colour", SOS_ROW_LIT, v.lit_colour);
    ROW_INT("  with its soft light", 256, v.lit_glow);
    ROW_INT("  the lens fully lit", 256, v.glass.lit);
    ROW_INT("  and not more than the film", 0, v.glass.max);
    step(&l, &t, 640, &m, true, 0, 30, &v);
    ROW_INT("at 30 %: the lens does not reach lit", 0, v.glass.lit);
    ROW_INT("  mid is", (long long)(256 * 2 * (0.10 + 0.90 * pow(20 / 70.0, 0.85)) + 0.5), v.glass.mid);

    /* the page may not play: back to rest from where it was, without a jump */
    sos_lamp_view_t w = v;
    int jump = 0;
    for (int i = 0; i < 80; i++) {
        t += 5;
        sos_lamp_step(&l, t, &m, false, 0, 30, &v);
        if (abs(v.glass.mid - w.glass.mid) > 40 || abs(v.glass.rest - w.glass.rest) > 40) jump++;
        w = v;
    }
    ROW_INT("a stop goes back to rest without a jump", 0, jump);
    ROW_INT("  the row is at rest", SOS_ROW_REST, v.row);
    step(&l, &t, 20000, &m, false, 0, 30, &v);
    ROW_BOOL("  and stays there", true, sos_lamp_same(&v, &w));
    step(&l, &t, 1000, &m, true, 0, 80, &v);
    ROW_INT("allowed again: the film from its beginning", SOS_ROW_REST, v.row);
    step(&l, &t, 160, &m, true, 0, 80, &v);
    ROW_BOOL("  it goes dim after 1000 ms", true, v.row != SOS_ROW_REST && v.row != SOS_ROW_DIM);

    test_group("the ruler");
    for (int run = 0; run < 2; run++) {              /* also where the page does not play */
        sos_lamp_init(&l);
        sos_lamp_step(&l, t, &m, run, 0, 80, &v);
        step(&l, &t, 1500, &m, run, 0, 80, &v);
        sos_lamp_ruler(&l, t, true);
        step(&l, &t, 120, &m, run, 0, 80, &v);
        ROW_INT("120 ms after the touch: the set strength", 256, v.glass.lit);
        step(&l, &t, 400, &m, run, 0, 80, &v);
        ROW_INT("  the whole row is lit", SOS_ROW_LIT, v.row);
        ROW_INT("  with its soft light", 256, v.row_glow);
        double err = 0;
        for (int b = 10; b <= 100; b++) {
            double g[4];
            t += 5;
            sos_lamp_step(&l, t, &m, run, 0, (uint8_t)b, &v);
            glass(1, 1, b, g);
            err = fmax(err, fabs(v.glass.rest - 256 * g[0]));
            err = fmax(err, fabs(v.glass.mid - 256 * g[1]));
            err = fmax(err, fabs(v.glass.lit - 256 * g[2]));
            err = fmax(err, fabs(v.glass.max - 256 * g[3]));
        }
        ROW_LE("  follows at once at 10 to 100 %, error of 256", 1, (long long)(err + 0.4));
        ROW_INT("  100 %: the glass is full", 256, v.glass.max);
        sos_lamp_ruler(&l, t, false);
        step(&l, &t, 895, &m, run, 0, 100, &v);
        ROW_INT("895 ms after the finger is gone: still there", 256, v.glass.max);
        step(&l, &t, 215, &m, run, 0, 100, &v);
        ROW_BOOL("then it goes back", true, v.glass.max < 200 && v.row != SOS_ROW_LIT);
        step(&l, &t, 215, &m, run, 0, 100, &v);
        ROW_INT("420 ms later: at rest", 0, v.glass.mid);
        ROW_INT("  the row too", SOS_ROW_REST, v.row);
        step(&l, &t, 995, &m, run, 0, 100, &v);
        ROW_INT("  for 1000 ms", SOS_ROW_REST, v.row);
        step(&l, &t, 325, &m, run, 0, 100, &v);
        ROW_INT(run ? "then the film begins" : "without the film it stays", run ? SOS_ROW_DIM : SOS_ROW_REST, v.row);
    }

    test_group("GO is held");
    sos_lamp_init(&l);
    sos_lamp_step(&l, t, &m, false, 1, 80, &v);
    ROW_INT("the beginning: nearly nothing", 0, v.glass.mid);
    sos_lamp_step(&l, t, &m, false, 500, 80, &v);
    ROW_INT("half the time: a quarter of the light", 128, v.glass.mid);
    ROW_INT("  the row stays at rest", SOS_ROW_REST, v.row);
    sos_lamp_step(&l, t, &m, false, 1000, 80, &v);
    ROW_INT("the end at 80 %: lit", 256, v.glass.lit);
    ROW_INT("  not more", 0, v.glass.max);
    sos_lamp_step(&l, t, &m, false, 1000, 100, &v);
    ROW_INT("the end at 100 %: full", 256, v.glass.max);
    sos_lamp_step(&l, t, &m, false, 1000, 10, &v);
    ROW_INT("the end at 10 %: a small glow", 51, v.glass.mid);
    ROW_INT("  golden: the star stays under it", 210, v.glass.rest);
    step(&l, &t, 150, &m, true, 0, 80, &v);
    ROW_BOOL("let go: it goes back", true, v.glass.mid > 0 && v.glass.lit < 128);
    step(&l, &t, 155, &m, true, 0, 80, &v);
    ROW_INT("  in 300 ms", 0, v.glass.mid);

    test_group("the curves");
    ROW_INT("begin", 0, sos_ease(0));
    ROW_INT("end", SOS_ONE, sos_ease(SOS_ONE));
    ROW_BOOL("a slide is far after a quarter of its time", true, sos_ease_slide(256) > 600);
    int back = 0;
    for (int i = 1; i <= SOS_ONE; i++)
        back += sos_ease(i) < sos_ease(i - 1) || sos_ease_slide(i) < sos_ease_slide(i - 1) ||
                sos_ease_grow(i) < sos_ease_grow(i - 1);
    ROW_INT("no curve goes back", 0, back);
}
