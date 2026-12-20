/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The App controller: everything the screen needs, without any drawing.
 * Tabs, the custom text and its input filter, brightness, power profile,
 * the GO gestures (hold starts, tap stops) and the stop paths.
 */
#ifndef SOS_APP_H
#define SOS_APP_H

#include "sos_i18n.h"
#include "sos_player.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SOS_HOLD_MS 1000u     /* hold GO this long to start the signal */

typedef enum { SOS_TAB_SOS = 0, SOS_TAB_CUSTOM } sos_tab_t;

typedef enum {
    SOS_FILTER_ACCEPT = 0,
    SOS_FILTER_BAD_CHAR,     /* refused, show the hint */
    SOS_FILTER_TOO_LONG,     /* refused, the counter shows why */
    SOS_FILTER_BAD_UTF8
} sos_filter_t;

typedef struct {
    sos_player_t   player;
    sos_clock_t    clock;
    sos_lang_t     lang;
    sos_tab_t      tab;
    sos_profile_t  profile;
    uint8_t        brightness;
    char           text[SOS_TEXT_MAX_BYTES];
    size_t         text_chars;
    bool           hint_refused;      /* the refused-character hint is shown */
    char           refused_ch[5];     /* the refused character (UTF-8), for the hint */
    sos_seq_t      seq_sos;
    sos_seq_t      seq_custom;
    bool           custom_valid;      /* seq_custom holds a sendable text    */

    /* GO gesture */
    bool           go_down;
    bool           go_fired;          /* this press already started the signal */
    uint32_t       go_down_ms;

    bool           start_refused_empty; /* a start on an empty custom text    */
    sos_start_result_t last_start;

    /* the UI hooks (all optional) */
    void (*on_light)(void *ctx, bool on, uint32_t t_ms);
    void (*on_change)(void *ctx);
    void *ui_ctx;
} sos_app_t;

typedef struct {
    sos_clock_t clock;
    sos_host_t  host;
    sos_lang_t  lang;
    void (*on_light)(void *ctx, bool on, uint32_t t_ms);
    void (*on_change)(void *ctx);
    void *ui_ctx;
} sos_app_cfg_t;

void sos_app_init(sos_app_t *a, const sos_app_cfg_t *cfg);

/* settings (they never touch the host: the profile and the brightness are
 * only requested when a signal starts) */
void sos_app_set_tab(sos_app_t *a, sos_tab_t tab);
void sos_app_set_profile(sos_app_t *a, sos_profile_t p);
void sos_app_set_brightness(sos_app_t *a, int percent);
void sos_app_set_lang(sos_app_t *a, sos_lang_t l);

/* The text field. sos_app_filter_insert is the input filter: call it with
 * the text that is about to be inserted and the characters already in the
 * field. On refusal nothing may be inserted, and the hint is switched on
 * (BAD_CHAR). A later accepted insert switches the hint off again. */
sos_filter_t sos_app_filter_insert(sos_app_t *a, const char *ins, size_t chars_now);
/* The field's whole text after an edit. Returns the check status. */
sos_text_status_t sos_app_set_text(sos_app_t *a, const char *text);

/* The sequence that GO would send now (SOS tab or custom tab), or NULL. */
const sos_seq_t *sos_app_current_seq(const sos_app_t *a);

/* GO */
void sos_app_go_down(sos_app_t *a);
void sos_app_go_up(sos_app_t *a);
unsigned sos_app_go_progress(const sos_app_t *a);   /* 0..1000 while holding */

/* the stop paths other than GO's tap */
void sos_app_on_close(sos_app_t *a);
void sos_app_on_lock(sos_app_t *a);
void sos_app_on_error(sos_app_t *a);

/* periodic: reads the clock, runs the player */
void sos_app_poll(sos_app_t *a);

bool sos_app_signalling(const sos_app_t *a);   /* signalling or stopping */

#ifdef __cplusplus
}
#endif
#endif /* SOS_APP_H */
