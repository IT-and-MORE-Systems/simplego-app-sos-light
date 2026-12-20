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
    SOS_T_LIGHT_ONLY,
    SOS_T_STOP_HINT,
    SOS_T_REFUSED_CHAR,     /* template: names the character, one %s */
    /* additions that the briefing table does not have (reported) */
    SOS_T_CUSTOM_PLACEHOLDER,
    SOS_T_TRANSLIT_NOTE,    /* template: "ä is sent as AE", two %s */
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
