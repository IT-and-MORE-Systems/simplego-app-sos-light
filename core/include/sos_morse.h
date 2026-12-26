/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Morse encoder: ITU-R M.1677-1 table, timing in units, the SOS prosign.
 * Plain C11, no allocation, no platform headers.
 */
#ifndef SOS_MORSE_H
#define SOS_MORSE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Timing (ITU-R M.1677-1 Annex 1 section 2), in units */
#define SOS_DOT_UNITS          1
#define SOS_DASH_UNITS         3
#define SOS_GAP_MARK_UNITS     1   /* inside a character */
#define SOS_GAP_LETTER_UNITS   3   /* between letters    */
#define SOS_GAP_WORD_UNITS     7   /* between words      */
#define SOS_REPEAT_SOS_UNITS   7   /* between repeats of SOS */
#define SOS_REPEAT_CUSTOM_UNITS 14 /* between repeats of a custom text */

/* One unit is 200 ms. Fixed in this version (no speed control).
 * SOS_UNIT_MS_MIN is the hard lower limit: the shortest possible
 * "on" + "off" pair is two units, so a unit of 200 ms gives at most
 * 2.5 flashes per second (photosensitivity; never above 3 per second). */
#define SOS_UNIT_MS            200u
#define SOS_UNIT_MS_MIN        200u
#define SOS_MAX_FLASHES_PER_SEC_X10 25u   /* 2.5 per second, times 10 */

/* Custom text */
#define SOS_TEXT_MAX_CHARS     64
#define SOS_TEXT_MAX_BYTES     (SOS_TEXT_MAX_CHARS * 4 + 1)

/* A sequence is a list of segments: bit 7 = on, bits 0..6 = units.
 * Worst case per character: 6 marks + 5 mark gaps + 1 letter gap (the full
 * stop; the sharp s is as long: two S with a letter gap between). */
#define SOS_SEG_ON             0x80u
#define SOS_SEG_UNITS(s)       ((unsigned)((s) & 0x7Fu))
#define SOS_SEG_IS_ON(s)       (((s) & SOS_SEG_ON) != 0u)
#define SOS_SEQ_MAX_SEGS       800

typedef struct {
    uint8_t  seg[SOS_SEQ_MAX_SEGS];
    uint16_t n;              /* number of segments; the last one is a mark */
    uint8_t  repeat_units;   /* silence between two repeats                */
    bool     steady;         /* one light without an end: nothing above is read */
} sos_seq_t;

typedef enum {
    SOS_TEXT_OK = 0,
    SOS_TEXT_EMPTY,          /* nothing to send (empty or only spaces)     */
    SOS_TEXT_TOO_LONG,       /* more than SOS_TEXT_MAX_CHARS characters    */
    SOS_TEXT_BAD_CHAR,       /* a character without a Morse code           */
    SOS_TEXT_BAD_UTF8        /* not valid UTF-8                            */
} sos_text_status_t;

typedef struct {
    sos_text_status_t status;
    size_t   offset;         /* byte offset of the offending character     */
    uint32_t cp;             /* its code point (BAD_CHAR)                  */
    size_t   chars;          /* characters counted so far                  */
} sos_text_check_t;

/* Morse pattern of one code point as ".-" text, or NULL if it has no code
 * in the ITU table (the umlauts have none: see sos_translit).
 * Letters are case-insensitive. The space has no pattern (it is a word gap). */
const char *sos_morse_lookup(uint32_t cp);

/* The letters that are sent as two: a, o, u with umlaut and the sharp s, in
 * both cases, as "AE", "OE", "UE", "SS". NULL for every other code point. */
const char *sos_translit(uint32_t cp);

/* The distinct transliterated characters of a text, in order of first
 * appearance (at most max); returns how many. For the note under the field. */
size_t sos_translit_chars(const char *utf8, uint32_t *cps, size_t max);

/* Decode one UTF-8 character at s[*pos]; advances *pos. 0 on success. */
int sos_utf8_next(const char *s, size_t len, size_t *pos, uint32_t *cp);

/* Check a text against the table and the length limit. Never modifies it.
 * A character without a code is reported, never dropped. */
sos_text_check_t sos_text_check(const char *utf8);

/* Is this one character acceptable as input (table character, a letter that
 * is transliterated, or a space)? */
bool sos_char_ok(uint32_t cp);

/* The distress prosign ...---... as one character (no letter gaps). */
void sos_seq_build_sos(sos_seq_t *q);

/* A custom text. Runs of spaces count as one word gap, leading and trailing
 * spaces are ignored. Returns the check status; q is only valid on OK. */
sos_text_status_t sos_seq_build_text(sos_seq_t *q, const char *utf8);

/* Total length of one pass of q (without the repeat gap), in units. */
unsigned sos_seq_units(const sos_seq_t *q);

#ifdef __cplusplus
}
#endif
#endif /* SOS_MORSE_H */
