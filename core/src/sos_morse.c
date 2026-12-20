/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_morse.h"

#include <string.h>

/* ITU-R M.1677-1, Annex 1, Part I, section 1.1: letters (with the accented
 * e), figures, punctuation marks and the multiplication sign (which is sent
 * as X). The prosigns (understood, error, wait, ...) are not text and are
 * not in this table. Keys are upper case; sos_morse_lookup folds case. */
typedef struct {
    uint32_t    cp;
    const char *code;
} entry_t;

static const entry_t k_table[] = {
    /* letters */
    {'A', ".-"},   {'B', "-..."}, {'C', "-.-."}, {'D', "-.."},  {'E', "."},
    {'F', "..-."}, {'G', "--."},  {'H', "...."}, {'I', ".."},   {'J', ".---"},
    {'K', "-.-"},  {'L', ".-.."}, {'M', "--"},   {'N', "-."},   {'O', "---"},
    {'P', ".--."}, {'Q', "--.-"}, {'R', ".-."},  {'S', "..."},  {'T', "-"},
    {'U', "..-"},  {'V', "...-"}, {'W', ".--"},  {'X', "-..-"}, {'Y', "-.--"},
    {'Z', "--.."},
    {0x00C9, "..-.."},             /* E acute (accented e) */
    /* figures */
    {'1', ".----"}, {'2', "..---"}, {'3', "...--"}, {'4', "....-"},
    {'5', "....."}, {'6', "-...."}, {'7', "--..."}, {'8', "---.."},
    {'9', "----."}, {'0', "-----"},
    /* punctuation marks and miscellaneous signs */
    {'.',  ".-.-.-"},  /* full stop            */
    {',',  "--..--"},  /* comma                */
    {':',  "---..."},  /* colon                */
    {'?',  "..--.."},  /* question mark        */
    {'\'', ".----."},  /* apostrophe           */
    {'-',  "-....-"},  /* hyphen, dash         */
    {'/',  "-..-."},   /* fraction bar         */
    {'(',  "-.--."},   /* left bracket         */
    {')',  "-.--.-"},  /* right bracket        */
    {'"',  ".-..-."},  /* inverted commas      */
    {'=',  "-...-"},   /* double hyphen        */
    {'+',  ".-.-."},   /* cross, addition sign */
    {0x00D7, "-..-"},  /* multiplication sign: the signal of X */
    {'@',  ".--.-."},  /* commercial at        */
};

#define N_TABLE (sizeof(k_table) / sizeof(k_table[0]))

static uint32_t fold(uint32_t cp)
{
    if (cp >= 'a' && cp <= 'z') return cp - 'a' + 'A';
    if (cp == 0x00E9) return 0x00C9;       /* e acute */
    return cp;
}

const char *sos_morse_lookup(uint32_t cp)
{
    cp = fold(cp);
    for (size_t i = 0; i < N_TABLE; i++)
        if (k_table[i].cp == cp) return k_table[i].code;
    return NULL;
}

/* German letters that are not in the ITU table are sent as the two letters
 * they are written as: ae, oe, ue, ss (upper and lower case alike). */
const char *sos_translit(uint32_t cp)
{
    switch (cp) {
    case 0x00E4: case 0x00C4: return "AE";
    case 0x00F6: case 0x00D6: return "OE";
    case 0x00FC: case 0x00DC: return "UE";
    case 0x00DF: case 0x1E9E: return "SS";
    default: return NULL;
    }
}

size_t sos_translit_chars(const char *utf8, uint32_t *cps, size_t max)
{
    size_t len = utf8 ? strlen(utf8) : 0, pos = 0, n = 0;
    while (pos < len && n < max) {
        uint32_t cp;
        if (sos_utf8_next(utf8, len, &pos, &cp) != 0) break;
        if (!sos_translit(cp)) continue;
        bool seen = false;
        for (size_t i = 0; i < n; i++)
            if (cps[i] == cp) seen = true;
        if (!seen) cps[n++] = cp;
    }
    return n;
}

bool sos_char_ok(uint32_t cp)
{
    return cp == ' ' || sos_morse_lookup(cp) != NULL || sos_translit(cp) != NULL;
}

int sos_utf8_next(const char *s, size_t len, size_t *pos, uint32_t *cp)
{
    size_t i = *pos;
    if (i >= len) return -1;
    unsigned char c = (unsigned char)s[i];
    uint32_t v;
    size_t n;
    if (c < 0x80) { v = c; n = 1; }
    else if ((c & 0xE0) == 0xC0) { v = c & 0x1Fu; n = 2; }
    else if ((c & 0xF0) == 0xE0) { v = c & 0x0Fu; n = 3; }
    else if ((c & 0xF8) == 0xF0) { v = c & 0x07u; n = 4; }
    else return -1;
    if (i + n > len) return -1;
    for (size_t k = 1; k < n; k++) {
        unsigned char d = (unsigned char)s[i + k];
        if ((d & 0xC0) != 0x80) return -1;
        v = (v << 6) | (d & 0x3Fu);
    }
    /* overlong forms, surrogates and out-of-range values are invalid */
    if ((n == 2 && v < 0x80u) || (n == 3 && v < 0x800u) ||
        (n == 4 && v < 0x10000u) || v > 0x10FFFFu ||
        (v >= 0xD800u && v <= 0xDFFFu))
        return -1;
    *pos = i + n;
    *cp = v;
    return 0;
}

sos_text_check_t sos_text_check(const char *utf8)
{
    sos_text_check_t r = { SOS_TEXT_OK, 0, 0, 0 };
    size_t len = utf8 ? strlen(utf8) : 0;
    size_t pos = 0;
    size_t marks = 0;
    while (pos < len) {
        size_t at = pos;
        uint32_t cp;
        if (sos_utf8_next(utf8, len, &pos, &cp) != 0) {
            r.status = SOS_TEXT_BAD_UTF8;
            r.offset = at;
            return r;
        }
        r.chars++;
        if (r.chars > SOS_TEXT_MAX_CHARS) {
            r.status = SOS_TEXT_TOO_LONG;
            r.offset = at;
            return r;
        }
        if (cp == ' ') continue;
        if (sos_morse_lookup(cp) == NULL && sos_translit(cp) == NULL) {
            r.status = SOS_TEXT_BAD_CHAR;
            r.offset = at;
            r.cp = cp;
            return r;
        }
        marks++;
    }
    if (marks == 0) r.status = SOS_TEXT_EMPTY;
    return r;
}

/* ---- sequences ---------------------------------------------------------- */

static bool emit(sos_seq_t *q, bool on, unsigned units)
{
    if (q->n >= SOS_SEQ_MAX_SEGS || units == 0 || units > 0x7Fu) return false;
    q->seg[q->n++] = (uint8_t)((on ? SOS_SEG_ON : 0u) | units);
    return true;
}

static bool emit_code(sos_seq_t *q, const char *code)
{
    for (const char *p = code; *p; p++) {
        if (p != code && !emit(q, false, SOS_GAP_MARK_UNITS)) return false;
        if (!emit(q, true, *p == '-' ? SOS_DASH_UNITS : SOS_DOT_UNITS))
            return false;
    }
    return true;
}

void sos_seq_build_sos(sos_seq_t *q)
{
    memset(q, 0, sizeof(*q));
    /* the prosign is one character: all gaps inside it are mark gaps */
    (void)emit_code(q, "...---...");
    q->repeat_units = SOS_REPEAT_SOS_UNITS;
}

sos_text_status_t sos_seq_build_text(sos_seq_t *q, const char *utf8)
{
    memset(q, 0, sizeof(*q));
    sos_text_check_t c = sos_text_check(utf8);
    if (c.status != SOS_TEXT_OK) return c.status;

    size_t len = strlen(utf8);
    size_t pos = 0;
    unsigned pending = 0;          /* gap to put before the next character */
    while (pos < len) {
        uint32_t cp;
        (void)sos_utf8_next(utf8, len, &pos, &cp);
        if (cp == ' ') {
            if (pending) pending = SOS_GAP_WORD_UNITS;   /* spaces collapse */
            continue;
        }
        /* a character is one code, or two letters with a letter gap */
        const char *tl = sos_translit(cp);
        char two[2] = { 0, 0 };
        size_t k = 0, nk = tl ? 2 : 1;
        if (tl) { two[0] = tl[0]; two[1] = tl[1]; }
        for (; k < nk; k++) {
            const char *code = tl ? sos_morse_lookup((uint32_t)(unsigned char)two[k])
                                  : sos_morse_lookup(cp);
            if (pending && !emit(q, false, pending)) goto overflow;
            if (!emit_code(q, code)) goto overflow;
            pending = SOS_GAP_LETTER_UNITS;
        }
    }
    q->repeat_units = SOS_REPEAT_CUSTOM_UNITS;
    return SOS_TEXT_OK;
overflow:
    memset(q, 0, sizeof(*q));
    return SOS_TEXT_TOO_LONG;
}

unsigned sos_seq_units(const sos_seq_t *q)
{
    unsigned t = 0;
    for (unsigned i = 0; i < q->n; i++) t += SOS_SEG_UNITS(q->seg[i]);
    return t;
}
