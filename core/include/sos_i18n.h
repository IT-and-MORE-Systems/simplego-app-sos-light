/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * English and German texts of the App (UTF-8).
 */
#ifndef SOS_I18N_H
#define SOS_I18N_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { SOS_LANG_EN = 0, SOS_LANG_DE, SOS_LANG_COUNT } sos_lang_t;

typedef enum {
    SOS_T_TITLE = 0,
    SOS_T_READY,
    SOS_T_NO_INTERNET,
    SOS_T_TAB_SOS,
    SOS_T_TAB_LIGHT,
    SOS_T_TAB_CUSTOM,
    SOS_T_BRIGHTNESS,
    SOS_T_POWER_PROFILE,
    SOS_T_PROFILE_NORMAL,
    SOS_T_PROFILE_NORMAL_LINE,
    SOS_T_PROFILE_SAVER,
    SOS_T_PROFILE_SAVER_LINE,
    SOS_T_PROFILE_RESERVE,
    SOS_T_PROFILE_RESERVE_LINE,
    SOS_T_RESERVE_OFFLINE_NOTE,
    SOS_T_HOLD_GO,          /* "Hold GO to signal": GO is set in gold by the UI */
    SOS_T_HOLD_LIGHT,       /* the same line in the section Flashlight */
    SOS_T_LIGHT_ONLY,
    SOS_T_REFUSED_CHAR,     /* template: names the character, one %s */
    /* additions that the briefing table does not have (reported) */
    SOS_T_CUSTOM_PLACEHOLDER,
    SOS_T_TRANSLIT_NOTE,    /* template: "ä is sent as AE", two %s */
    /* how the signal ends */
    SOS_T_END_TITLE,
    SOS_T_END_WITH,
    SOS_T_END_DOUBLE,
    SOS_T_END_TRIPLE,
    SOS_T_END_LOCK,
    SOS_T_END_OFF,
    SOS_T_END_15,           /* the last of "Off 1 5 15 min": it names the unit */
    SOS_T_END_OWN,
    SOS_T_END_MIN,          /* the unit beside the large number */
    SOS_T_END_LINE_DOUBLE,  /* the line on the page, no lock time */
    SOS_T_END_LINE_TRIPLE,
    SOS_T_END_LINE_DOUBLE_AFTER,    /* templates: the minutes, one %s */
    SOS_T_END_LINE_TRIPLE_AFTER,
    SOS_T_END_NOTE_DOUBLE,  /* the sentence in the panel */
    SOS_T_END_NOTE_TRIPLE,
    SOS_T_END_NOTE_DOUBLE_1,        /* one minute */
    SOS_T_END_NOTE_TRIPLE_1,
    SOS_T_END_NOTE_DOUBLE_N,        /* templates: the minutes, one %s */
    SOS_T_END_NOTE_TRIPLE_N,
    SOS_T_COUNT
} sos_text_id_t;

const char *sos_tr(sos_lang_t lang, sos_text_id_t id);
const char *sos_text_key(sos_text_id_t id);    /* "title", "ready", ... */

/* Fill a template: the first %s becomes a, the second b (either may be
 * NULL). Nothing else in the template is interpreted. The result is always
 * terminated and cut to fit n bytes (n > 0). */
void sos_fmt(char *out, size_t n, const char *tpl, const char *a, const char *b);

#ifdef __cplusplus
}
#endif
#endif /* SOS_I18N_H */
