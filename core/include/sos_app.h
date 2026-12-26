/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The App controller: everything the screen needs, without any drawing.
 * Sections, the custom text and its input filter, brightness, power profile,
 * how the signal ends, GO (a hold starts), the flashlight, the taps that end
 * the light and the other stop paths.
 */
#ifndef SOS_APP_H
#define SOS_APP_H

#include "sos_i18n.h"
#include "sos_player.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SOS_HOLD_MS     1000u   /* hold GO this long to start the signal */
#define SOS_OPEN_MS     220u    /* the flashlight from another section: the page slides over first */
#define SOS_PART_MS     560u    /* then the page parts */
#define SOS_DARK_MS     400u    /* then it is dark, then the first flash; not before the flashlight */
#define SOS_RETURN_MS   760u    /* after the signal the page comes back */

/* The end of the signal and of the flashlight: two or three taps anywhere on
 * the screen, each at most SOS_TAP_GAP_MS after the one before. For a chosen
 * time from the first light on no touch does anything. */
#define SOS_TAP_GAP_MS      450u
#define SOS_TAPS_DEFAULT    2
#define SOS_LOCK_OFF        0       /* end_lock in minutes: 0, 1, 5, 15, or ... */
#define SOS_LOCK_OWN        255     /* ... the user's own minutes, end_own_min */
#define SOS_OWN_MIN         1
#define SOS_OWN_MAX         120
#define SOS_OWN_DEFAULT     25

/* where the page is on its way to the signal and back */
typedef enum {
    SOS_PH_PAGE = 0,
    SOS_PH_OPENING,         /* SOS_OPEN_MS: a tap on "Flashlight", the page is on its way there */
    SOS_PH_PARTING,         /* SOS_PART_MS: the page parts */
    SOS_PH_SIGNAL,          /* the lamp: dark for SOS_DARK_MS, then the signal; or the flashlight, at once */
    SOS_PH_RETURN           /* SOS_RETURN_MS: the page comes back */
} sos_phase_t;

/* The sections. The numbers are kept in the App's record (sos_saved.h) and
 * never change; the order on the page is the UI's. */
typedef enum { SOS_TAB_SOS = 0, SOS_TAB_CUSTOM = 1, SOS_TAB_LIGHT = 2 } sos_tab_t;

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
    sos_seq_t      seq_light;         /* the flashlight: steady */
    bool           custom_valid;      /* seq_custom holds a sendable text    */

    /* how the signal ends */
    uint8_t        end_taps;          /* 2 or 3 */
    uint8_t        end_lock;          /* SOS_LOCK_OFF, 1, 5, 15 or SOS_LOCK_OWN */
    uint8_t        end_own_min;       /* SOS_OWN_MIN..SOS_OWN_MAX */

    sos_phase_t    phase;
    uint32_t       phase_ms;          /* when it began */
    uint32_t       open_ms;           /* how long SOS_PH_OPENING takes */
    bool           by_go;             /* GO started this one, not a tap on the flashlight */
    bool           flashed;           /* the first light was there ... */
    uint32_t       first_ms;          /* ... at this time */
    bool           lock_over;         /* the lock time has run out */
    uint8_t        taps;              /* taps counted so far, and the last one's time */
    uint32_t       tap_ms;

    /* GO gesture */
    bool           go_down;
    bool           go_fired;          /* this press already started the signal */
    uint32_t       go_down_ms;

    bool           start_refused_empty; /* a start on an empty custom text    */
    sos_start_result_t last_start;

    /* the UI hooks (all optional) */
    void (*on_light)(void *ctx, bool on, uint32_t t_ms);
    void (*on_change)(void *ctx);
    void (*on_phase)(void *ctx, sos_phase_t phase);     /* a new phase begins now */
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
/* how the signal ends; values that do not exist change nothing */
bool sos_end_valid(int taps, int lock, int own_min);
void sos_app_set_end(sos_app_t *a, int taps, int lock, int own_min);
unsigned sos_app_lock_minutes(const sos_app_t *a);      /* 0: none */

/* The text field. sos_app_filter_insert is the input filter: call it with
 * the text that is about to be inserted and the characters already in the
 * field. On refusal nothing may be inserted, and the hint is switched on
 * (BAD_CHAR). A later accepted insert switches the hint off again. */
sos_filter_t sos_app_filter_insert(sos_app_t *a, const char *ins, size_t chars_now);
/* The field's whole text after an edit. Returns the check status. */
sos_text_status_t sos_app_set_text(sos_app_t *a, const char *text);

/* What GO would send now in this section, or NULL. */
const sos_seq_t *sos_app_current_seq(const sos_app_t *a);

/* GO: a hold starts the signal; during it GO does nothing */
void sos_app_go_down(sos_app_t *a);
void sos_app_go_up(sos_app_t *a);
unsigned sos_app_go_progress(const sos_app_t *a);   /* 0..1000 while holding */

/* A tap on "Flashlight" or on its lamp: that section, and its light. The page
 * parts after wait_ms (it is still on its way there), 0: at once. False: not
 * now, the page takes no input. */
bool sos_app_light(sos_app_t *a, uint32_t wait_ms);

/* a touch anywhere on the screen while it shines, at t_ms of the clock */
void sos_app_touch(sos_app_t *a, uint32_t t_ms);

/* the stop paths other than the taps */
void sos_app_on_close(sos_app_t *a);
void sos_app_on_lock(sos_app_t *a);
void sos_app_on_error(sos_app_t *a);

/* periodic: reads the clock, runs the player */
void sos_app_poll(sos_app_t *a);

bool sos_app_signalling(const sos_app_t *a);   /* signalling or stopping */
/* on the way to the signal, in it, or on the way back: the page takes no input */
bool sos_app_busy(const sos_app_t *a);
unsigned sos_app_phase_ms(const sos_app_t *a);  /* ms since the phase began */

#ifdef __cplusplus
}
#endif
#endif /* SOS_APP_H */
