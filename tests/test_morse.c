/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Morse table against the ITU-R M.1677-1 vector file, refused characters,
 * text checks and input filter.
 */
#include "tests.h"
#include "test_util.h"
#include "sos_app.h"
#include "sos_morse.h"

#include <stdlib.h>

#ifndef SOS_VECTOR_DIR
#error SOS_VECTOR_DIR must point at tests/vectors
#endif

static void utf8_encode(uint32_t cp, char *out)
{
    if (cp < 0x80) { out[0] = (char)cp; out[1] = 0; }
    else if (cp < 0x800) { out[0] = (char)(0xC0 | (cp >> 6)); out[1] = (char)(0x80 | (cp & 0x3F)); out[2] = 0; }
    else if (cp < 0x10000) { out[0] = (char)(0xE0 | (cp >> 12)); out[1] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[2] = (char)(0x80 | (cp & 0x3F)); out[3] = 0; }
    else { out[0] = (char)(0xF0 | (cp >> 18)); out[1] = (char)(0x80 | ((cp >> 12) & 0x3F)); out[2] = (char)(0x80 | ((cp >> 6) & 0x3F)); out[3] = (char)(0x80 | (cp & 0x3F)); out[4] = 0; }
}

/* the vector's pattern ". - . ." -> ".-.." */
static void squash(const char *s, char *out)
{
    for (; *s && *s != '\n' && *s != '\r'; s++)
        if (*s == '.' || *s == '-') *out++ = *s;
    *out = 0;
}

void test_morse(void)
{
    test_group("morse table");
    FILE *f = fopen(SOS_VECTOR_DIR "/itu_m1677_1.txt", "r");
    CHECK(f != NULL);
    if (!f) return;
    char line[128];
    int n_vec = 0;
    unsigned long expected_cps = 0;      /* code points that must have a code */
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' && line[1] == ' ') continue;
        if (line[0] == '\n' || line[0] == '\r' || line[0] == 0) continue;
        size_t pos = 0, len = strlen(line);
        uint32_t cp;
        CHECK(sos_utf8_next(line, len, &pos, &cp) == 0);
        char want[16];
        squash(line + pos, want);
        char name[64], u[8];
        utf8_encode(cp, u);
        snprintf(name, sizeof name, "U+%04X '%s'", (unsigned)cp, u);
        ROW_STR(name, want, sos_morse_lookup(cp));
        n_vec++;
        expected_cps++;
        /* letters answer in both cases */
        if (cp >= 'a' && cp <= 'z') {
            snprintf(name, sizeof name, "U+%04X '%c' upper case", (unsigned)cp, (char)(cp - 32));
            ROW_STR(name, want, sos_morse_lookup(cp - 32));
            expected_cps++;
        }
        if (cp == 0xE9) {
            ROW_STR("U+00C9 'É' upper case", want, sos_morse_lookup(0xC9));
            expected_cps++;
        }
    }
    fclose(f);
    ROW_INT("vector file entries (26 letters, é, 10 figures, 14 signs)", 51, n_vec);

    /* nothing else has a code: scan the whole Latin-1 and Latin Extended
     * range and a few more */
    unsigned long have = 0;
    for (uint32_t cp = 0; cp < 0x3000; cp++)
        if (sos_morse_lookup(cp)) have++;
    ROW_INT("code points with a code, not one more than the table", (long long)expected_cps, (long long)have);

    /* refused characters */
    test_group("refused characters");
    f = fopen(SOS_VECTOR_DIR "/refused.txt", "r");
    CHECK(f != NULL);
    if (!f) return;
    int n_ref = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' && line[1] == ' ') continue;
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
        if (!len) continue;
        size_t pos = 0;
        uint32_t cp;
        CHECK(sos_utf8_next(line, len, &pos, &cp) == 0 && pos == len);
        char name[96];
        snprintf(name, sizeof name, "'%s' (U+%04X) has no code", line, (unsigned)cp);
        ROW_BOOL(name, false, sos_morse_lookup(cp) != NULL);
        sos_text_check_t c = sos_text_check(line);
        snprintf(name, sizeof name, "text '%s' is refused, not dropped", line);
        ROW_INT(name, SOS_TEXT_BAD_CHAR, c.status);
        n_ref++;
    }
    fclose(f);
    CHECK(n_ref >= 25);

    /* a refused character inside a text is found, never skipped */
    test_group("text check");
    sos_text_check_t c = sos_text_check("HELP! NOW");
    ROW_INT("'HELP! NOW': status", SOS_TEXT_BAD_CHAR, c.status);
    ROW_INT("'HELP! NOW': offset of the '!'", 4, (long long)c.offset);
    ROW_INT("'HELP! NOW': code point", '!', c.cp);
    c = sos_text_check("Gr\xC3\xA5" "e");              /* Gråe: å has no code and no transliteration */
    ROW_INT("'Gråe': first refused is å, at byte 2", 2, (long long)c.offset);
    ROW_INT("'Gråe': status", SOS_TEXT_BAD_CHAR, c.status);
    ROW_INT("'SOS 123': status", SOS_TEXT_OK, sos_text_check("SOS 123").status);
    ROW_INT("empty text", SOS_TEXT_EMPTY, sos_text_check("").status);
    ROW_INT("only spaces", SOS_TEXT_EMPTY, sos_text_check("   ").status);
    ROW_INT("broken UTF-8 (lone 0xC3)", SOS_TEXT_BAD_UTF8, sos_text_check("A\xC3").status);
    ROW_INT("overlong UTF-8 (C0 80)", SOS_TEXT_BAD_UTF8, sos_text_check("\xC0\x80").status);
    ROW_INT("surrogate in UTF-8 (ED A0 80)", SOS_TEXT_BAD_UTF8, sos_text_check("\xED\xA0\x80").status);

    char t[SOS_TEXT_MAX_BYTES + 8];
    memset(t, 'A', 64); t[64] = 0;
    ROW_INT("64 characters are allowed", SOS_TEXT_OK, sos_text_check(t).status);
    t[64] = 'A'; t[65] = 0;
    c = sos_text_check(t);
    ROW_INT("65 characters are too long", SOS_TEXT_TOO_LONG, c.status);
    /* é counts as one character, not two bytes */
    for (int i = 0; i < 32; i++) { t[2 * i] = (char)0xC3; t[2 * i + 1] = (char)0xA9; }
    t[64] = 0;
    ROW_INT("32 x é (64 bytes, 32 characters)", SOS_TEXT_OK, sos_text_check(t).status);
    for (int i = 0; i < 64; i++) { t[2 * i] = (char)0xC3; t[2 * i + 1] = (char)0xA9; }
    t[128] = 0;
    ROW_INT("64 x é (128 bytes, 64 characters)", SOS_TEXT_OK, sos_text_check(t).status);

    /* the input filter */
    test_group("input filter");
    fake_clock_t clk = {0};
    sos_host_t nohost = {0};
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &clk }, .host = nohost };
    static sos_app_t app;
    sos_app_init(&app, &cfg);
    ROW_INT("accept 'A'", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "A", 0));
    ROW_BOOL("hint off after accept", false, app.hint_refused);
    ROW_INT("refuse '!'", SOS_FILTER_BAD_CHAR, sos_app_filter_insert(&app, "!", 1));
    ROW_BOOL("hint on after refusal", true, app.hint_refused);
    ROW_INT("paste 'OK!' is refused as a whole", SOS_FILTER_BAD_CHAR, sos_app_filter_insert(&app, "OK!", 1));
    ROW_INT("accept 'B' clears the hint", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "B", 1));
    ROW_BOOL("hint off again", false, app.hint_refused);
    ROW_INT("65th character is refused", SOS_FILTER_TOO_LONG, sos_app_filter_insert(&app, "A", 64));
    ROW_INT("a 64 character paste into an empty field", SOS_FILTER_ACCEPT,
            sos_app_filter_insert(&app, "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", 0));
    ROW_INT("the same paste after one character", SOS_FILTER_TOO_LONG,
            sos_app_filter_insert(&app, "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA", 1));
    ROW_INT("space is accepted", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, " ", 3));
    ROW_INT("é is accepted", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "\xC3\xA9", 3));
    ROW_INT("ä is accepted (sent as AE)", SOS_FILTER_ACCEPT, sos_app_filter_insert(&app, "\xC3\xA4", 3));
    ROW_INT("å is refused (no code, no transliteration)", SOS_FILTER_BAD_CHAR, sos_app_filter_insert(&app, "\xC3\xA5", 3));
    ROW_INT("broken UTF-8", SOS_FILTER_BAD_UTF8, sos_app_filter_insert(&app, "\xC3", 3));
}
