/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * German letters that are not in the ITU table: sent as AE, OE, UE, SS (also
 * upper case); the note under the field; the hint that names a refused
 * character.
 */
#include "tests.h"
#include "test_util.h"
#include "fake_host.h"
#include "sos_app.h"
#include "sos_i18n.h"
#include "sos_morse.h"

#include <stdlib.h>
#include <string.h>

/* one pass of q with its repeat gap as a unit string: '=' on, '.' off */
static void timeline(const sos_seq_t *q, char *out)
{
    for (unsigned i = 0; i < q->n; i++)
        for (unsigned u = 0; u < SOS_SEG_UNITS(q->seg[i]); u++) *out++ = SOS_SEG_IS_ON(q->seg[i]) ? '=' : '.';
    for (unsigned u = 0; u < q->repeat_units; u++) *out++ = '.';
    *out = 0;
}

static void same_as(const char *name, const char *text, const char *as)
{
    sos_seq_t a, b;
    char ta[2048], tb[2048];
    sos_text_status_t sa = sos_seq_build_text(&a, text);
    sos_text_status_t sb = sos_seq_build_text(&b, as);
    ROW_INT(name, SOS_TEXT_OK, sa);
    if (sa != SOS_TEXT_OK || sb != SOS_TEXT_OK) return;
    timeline(&a, ta);
    timeline(&b, tb);
    char nm[160];
    snprintf(nm, sizeof nm, "%s: the same lights as the letters", name);
    ROW_STR(nm, tb, ta);
}

/* shortest onset interval (ms) and most onsets in any 1 s window over 3 passes */
static void flash(const sos_seq_t *q, uint32_t *min_ms, int *max_in_s)
{
    uint32_t on[3000];
    int n = 0;
    uint32_t t = 0;
    for (int pass = 0; pass < 3; pass++) {
        for (unsigned i = 0; i < q->n; i++) {
            if (SOS_SEG_IS_ON(q->seg[i]) && n < 3000) on[n++] = t;
            t += SOS_SEG_UNITS(q->seg[i]) * SOS_UNIT_MS;
        }
        t += q->repeat_units * SOS_UNIT_MS;
    }
    *min_ms = 0xFFFFFFFFu;
    *max_in_s = 0;
    for (int i = 1; i < n; i++)
        if (on[i] - on[i - 1] < *min_ms) *min_ms = on[i] - on[i - 1];
    for (int i = 0; i < n; i++) {
        int c = 0;
        for (int j = i; j < n && on[j] - on[i] < 1000; j++) c++;
        if (c > *max_in_s) *max_in_s = c;
    }
}

void test_translit(void)
{
    test_group("transliteration");

    ROW_STR("ä is sent as", "AE", sos_translit(0xE4));
    ROW_STR("Ä is sent as", "AE", sos_translit(0xC4));
    ROW_STR("ö is sent as", "OE", sos_translit(0xF6));
    ROW_STR("Ö is sent as", "OE", sos_translit(0xD6));
    ROW_STR("ü is sent as", "UE", sos_translit(0xFC));
    ROW_STR("Ü is sent as", "UE", sos_translit(0xDC));
    ROW_STR("ß is sent as", "SS", sos_translit(0xDF));
    ROW_STR("capital sharp s is sent as", "SS", sos_translit(0x1E9E));
    ROW_BOOL("a plain letter is not transliterated", true, sos_translit('A') == NULL);
    ROW_BOOL("é stays a table character, not transliterated", true, sos_translit(0xE9) == NULL);
    ROW_BOOL("å is still refused", false, sos_char_ok(0xE5));
    ROW_BOOL("ñ is still refused", false, sos_char_ok(0xF1));
    ROW_BOOL("ä is accepted as input", true, sos_char_ok(0xE4));
    ROW_BOOL("ß is accepted as input", true, sos_char_ok(0xDF));
    ROW_BOOL("the ITU lookup of ä stays empty (the table is the table)", true, sos_morse_lookup(0xE4) == NULL);

    same_as("ä", "\xC3\xA4", "AE");
    same_as("Ä", "\xC3\x84", "AE");
    same_as("ö", "\xC3\xB6", "OE");
    same_as("Ö", "\xC3\x96", "OE");
    same_as("ü", "\xC3\xBC", "UE");
    same_as("Ü", "\xC3\x9C", "UE");
    same_as("ß", "\xC3\x9F", "SS");
    same_as("ẞ", "\xE1\xBA\x9E", "SS");
    same_as("Grüße", "Gr\xC3\xBC\xC3\x9F" "e", "GRUESSE");
    same_as("MÄDCHEN ÖL", "M\xC3\x84" "DCHEN \xC3\x96L", "MAEDCHEN OEL");
    same_as("SOS Fähre", "SOS F\xC3\xA4hre", "SOS FAEHRE");

    sos_seq_t q;
    char tl[2048];
    sos_seq_build_text(&q, "\xC3\xA4");
    timeline(&q, tl);
    ROW_STR("ä timeline (A, letter gap, E, repeat gap)", "=.===...=..............", tl);

    sos_text_check_t c = sos_text_check("\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F");
    ROW_INT("äöüß: status", SOS_TEXT_OK, c.status);
    ROW_INT("äöüß: 4 characters", 4, (long long)c.chars);
    c = sos_text_check("Gr\xC3\xBC!");
    ROW_INT("a refused character after ü is still found", SOS_TEXT_BAD_CHAR, c.status);
    ROW_INT("it is the '!'", '!', c.cp);
    ROW_INT("å is a refused character in a text", SOS_TEXT_BAD_CHAR, sos_text_check("\xC3\xA5").status);

    /* the longest case: 64 characters of ß (12 segments each, as the full stop) */
    char t[SOS_TEXT_MAX_BYTES + 8];
    for (int i = 0; i < 64; i++) { t[2 * i] = (char)0xC3; t[2 * i + 1] = (char)0x9F; }
    t[128] = 0;
    ROW_INT("64 x ß builds", SOS_TEXT_OK, sos_seq_build_text(&q, t));
    ROW_INT("64 x ß: segments", 767, q.n);
    for (int i = 0; i < 64; i++) { t[2 * i] = (char)0xC3; t[2 * i + 1] = (char)0xB6; }
    ROW_INT("64 x ö builds", SOS_TEXT_OK, sos_seq_build_text(&q, t));

    /* the flash rate holds for every transliterated letter, alone and in a row */
    const char *cases[] = { "\xC3\xA4", "\xC3\xB6", "\xC3\xBC", "\xC3\x9F", "\xC3\xA4\xC3\xA4\xC3\xA4", "\xC3\x9F\xC3\x9F",
                            "\xC3\xBC \xC3\xBC", "E\xC3\xA4" "E", "\xC3\x9F" "5" };
    uint32_t worst_min = 0xFFFFFFFFu;
    int worst_n = 0;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        CHECK(sos_seq_build_text(&q, cases[i]) == SOS_TEXT_OK);
        uint32_t m;
        int n;
        flash(&q, &m, &n);
        if (m < worst_min) worst_min = m;
        if (n > worst_n) worst_n = n;
    }
    ROW_GE("umlauts: shortest onset interval (ms)", 400, worst_min);
    ROW_LE("umlauts: most flashes in any 1 s window", 3, worst_n);

    /* the list for the note under the field */
    uint32_t cps[4];
    ROW_INT("no umlaut: empty list", 0, (long long)sos_translit_chars("HELLO", cps, 4));
    ROW_INT("one ä twice: one entry", 1, (long long)sos_translit_chars("\xC3\xA4x\xC3\xA4", cps, 4));
    ROW_INT("that entry is ä", 0xE4, cps[0]);
    ROW_INT("ö then ü: two entries", 2, (long long)sos_translit_chars("\xC3\xB6 \xC3\xBC", cps, 4));
    ROW_INT("in order of first appearance (ö first)", 0xF6, cps[0]);
    ROW_INT("the list stops at its limit", 2, (long long)sos_translit_chars("\xC3\xA4\xC3\xB6\xC3\xBC\xC3\x9F", cps, 2));

    /* the input filter takes them */
    fake_clock_t clk = {0};
    sos_host_t nohost = {0};
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &clk }, .host = nohost };
    static sos_app_t app;
    sos_app_init(&app, &cfg);
    ROW_INT("filter: ä accepted", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "\xC3\xA4", 0));
    ROW_INT("filter: ß accepted", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "\xC3\x9F", 1));
    ROW_INT("filter: Ü accepted", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "\xC3\x9C", 2));
    ROW_BOOL("no hint for them", false, app.hint_refused);
    ROW_INT("set_text with ä is sendable", SOS_TEXT_OK, sos_app_set_text(&app, "\xC3\xA4"));
    ROW_BOOL("the controller can send it", true, app.custom_valid);

    /* the hint names the refused character */
    char buf[96];
    sos_app_filter_insert(&app, "!", 0);
    ROW_STR("hint names '!'", "!", app.refused_ch);
    sos_fmt(buf, sizeof buf, sos_tr(SOS_LANG_EN, SOS_T_REFUSED_CHAR), app.refused_ch, NULL);
    ROW_STR("hint EN", "\"!\" has no Morse code", buf);
    sos_fmt(buf, sizeof buf, sos_tr(SOS_LANG_DE, SOS_T_REFUSED_CHAR), app.refused_ch, NULL);
    ROW_STR("hint DE", "\xE2\x80\x9E!\xE2\x80\x9C hat keinen Morsecode", buf);
    sos_app_filter_insert(&app, "\xE2\x82\xAC", 0);
    ROW_STR("hint names a three-byte character (euro sign)", "\xE2\x82\xAC", app.refused_ch);
    sos_app_filter_insert(&app, "\xC3\xA5", 0);
    ROW_STR("hint names å", "\xC3\xA5", app.refused_ch);
    sos_app_filter_insert(&app, "OK!", 0);
    ROW_STR("a paste: the hint names the refused character, not the paste", "!", app.refused_ch);

    /* the note under the field */
    sos_fmt(buf, sizeof buf, sos_tr(SOS_LANG_EN, SOS_T_TRANSLIT_NOTE), "\xC3\xA4", "AE");
    ROW_STR("note EN", "\xC3\xA4 is sent as AE", buf);
    sos_fmt(buf, sizeof buf, sos_tr(SOS_LANG_DE, SOS_T_TRANSLIT_NOTE), "\xC3\xA4", "AE");
    ROW_STR("note DE", "\xC3\xA4 wird als AE gesendet", buf);

    /* the template filler is safe */
    char small[8];
    sos_fmt(small, sizeof small, "\"%s\" has no Morse code", "!", NULL);
    ROW_STR("a template that does not fit is cut and terminated", "\"!\" has", small);
    sos_fmt(small, sizeof small, "%s%s", "abcdef", "ghijkl");
    ROW_STR("two arguments that do not fit are cut", "abcdefg", small);
    sos_fmt(buf, sizeof buf, "100%% %d %s", "x", NULL);
    ROW_STR("other % sequences are left as they are", "100%% %d x", buf);
}
