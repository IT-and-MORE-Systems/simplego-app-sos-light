/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_app.h"

#include <string.h>

static void changed(sos_app_t *a)
{
    if (a->on_change) a->on_change(a->ui_ctx);
}

static void enter(sos_app_t *a, sos_phase_t ph)
{
    a->phase = ph;
    a->phase_ms = a->clock.now_ms(a->clock.ctx);
    if (a->on_phase) a->on_phase(a->ui_ctx, ph);
}

static void light(void *ctx, bool on, uint32_t t)
{
    sos_app_t *a = ctx;
    if (on && !a->flashed) {            /* the lock time counts from here */
        a->flashed = true;
        a->first_ms = t;
    }
    if (a->on_light) a->on_light(a->ui_ctx, on, t);
}

void sos_app_init(sos_app_t *a, const sos_app_cfg_t *cfg)
{
    memset(a, 0, sizeof(*a));
    a->clock = cfg->clock;
    a->lang = cfg->lang;
    a->tab = SOS_TAB_SOS;
    a->profile = SOS_PROFILE_NORMAL;
    a->brightness = SOS_BRIGHTNESS_DEFAULT;
    a->end_taps = SOS_TAPS_DEFAULT;
    a->end_lock = SOS_LOCK_OFF;
    a->end_own_min = SOS_OWN_DEFAULT;
    a->on_light = cfg->on_light;
    a->on_change = cfg->on_change;
    a->ui_ctx = cfg->ui_ctx;
    sos_seq_build_sos(&a->seq_sos);
    a->seq_light.steady = true;

    sos_player_cfg_t pc = {
        .clock = cfg->clock,
        .host = cfg->host,
        .out = light,
        .out_ctx = a,
        .unit_ms = SOS_UNIT_MS,
        .lead_ms = SOS_DARK_MS,
    };
    sos_player_init(&a->player, &pc);
}

void sos_app_set_tab(sos_app_t *a, sos_tab_t tab)
{
    if (sos_app_busy(a) || a->tab == tab || (unsigned)tab > SOS_TAB_LIGHT) return;
    a->tab = tab;
    changed(a);
}

void sos_app_set_profile(sos_app_t *a, sos_profile_t p)
{
    if (sos_app_busy(a) || (unsigned)p >= SOS_PROFILE_COUNT) return;
    a->profile = p;
    changed(a);
}

void sos_app_set_brightness(sos_app_t *a, int percent)
{
    if (sos_app_busy(a)) return;
    a->brightness = sos_brightness_clamp(percent);
    changed(a);
}

void sos_app_set_lang(sos_app_t *a, sos_lang_t l)
{
    if ((unsigned)l >= SOS_LANG_COUNT) return;
    a->lang = l;
    changed(a);
}

bool sos_end_valid(int taps, int lock, int own_min)
{
    return (taps == 2 || taps == 3) &&
           (lock == SOS_LOCK_OFF || lock == 1 || lock == 5 || lock == 15 || lock == SOS_LOCK_OWN) &&
           own_min >= SOS_OWN_MIN && own_min <= SOS_OWN_MAX;
}

void sos_app_set_end(sos_app_t *a, int taps, int lock, int own_min)
{
    if (sos_app_busy(a) || !sos_end_valid(taps, lock, own_min)) return;
    a->end_taps = (uint8_t)taps;
    a->end_lock = (uint8_t)lock;
    a->end_own_min = (uint8_t)own_min;
    changed(a);
}

unsigned sos_app_lock_minutes(const sos_app_t *a)
{
    return a->end_lock == SOS_LOCK_OWN ? a->end_own_min : a->end_lock;
}

sos_filter_t sos_app_filter_insert(sos_app_t *a, const char *ins, size_t chars_now)
{
    size_t len = strlen(ins);
    size_t pos = 0;
    size_t n = 0;
    while (pos < len) {
        uint32_t cp;
        size_t at = pos;
        if (sos_utf8_next(ins, len, &pos, &cp) != 0) return SOS_FILTER_BAD_UTF8;
        if (!sos_char_ok(cp)) {
            size_t clen = pos - at;           /* the hint names the character */
            memcpy(a->refused_ch, ins + at, clen);
            a->refused_ch[clen] = 0;
            a->hint_refused = true;           /* visible, never silent */
            changed(a);
            return SOS_FILTER_BAD_CHAR;
        }
        n++;
    }
    if (chars_now + n > SOS_TEXT_MAX_CHARS) return SOS_FILTER_TOO_LONG;
    if (a->hint_refused) {
        a->hint_refused = false;
        changed(a);
    }
    return SOS_FILTER_ACCEPT;
}

sos_text_status_t sos_app_set_text(sos_app_t *a, const char *text)
{
    sos_text_check_t c = sos_text_check(text);
    a->custom_valid = false;
    a->start_refused_empty = false;      /* typing answers the amber frame */
    if (c.status == SOS_TEXT_OK || c.status == SOS_TEXT_EMPTY) {
        size_t len = strlen(text);
        memcpy(a->text, text, len + 1);
        a->text_chars = c.chars;
        if (c.status == SOS_TEXT_OK) {
            a->custom_valid =
                sos_seq_build_text(&a->seq_custom, a->text) == SOS_TEXT_OK;
        } else {
            memset(&a->seq_custom, 0, sizeof(a->seq_custom));
        }
    }
    changed(a);
    return c.status;
}

const sos_seq_t *sos_app_current_seq(const sos_app_t *a)
{
    if (a->tab == SOS_TAB_SOS) return &a->seq_sos;
    if (a->tab == SOS_TAB_LIGHT) return &a->seq_light;
    return a->custom_valid ? &a->seq_custom : NULL;
}

bool sos_app_signalling(const sos_app_t *a)
{
    return sos_player_state(&a->player) != SOS_ST_IDLE;
}

bool sos_app_busy(const sos_app_t *a)
{
    return a->phase != SOS_PH_PAGE || sos_app_signalling(a);
}

unsigned sos_app_phase_ms(const sos_app_t *a)
{
    return a->clock.now_ms(a->clock.ctx) - a->phase_ms;
}

/* ---- GO: a hold starts the signal ---------------------------------------- */

void sos_app_go_down(sos_app_t *a)
{
    if (a->go_down) return;
    a->go_down = true;
    a->go_fired = sos_app_busy(a);      /* on the way or signalling: GO does nothing */
    a->go_down_ms = a->clock.now_ms(a->clock.ctx);
    a->start_refused_empty = false;
}

void sos_app_go_up(sos_app_t *a)
{
    a->go_down = false;
    a->go_fired = false;
    changed(a);
}

unsigned sos_app_go_progress(const sos_app_t *a)
{
    if (!a->go_down || a->go_fired) return 0;
    uint32_t held = a->clock.now_ms(a->clock.ctx) - a->go_down_ms;
    if (held >= SOS_HOLD_MS) return SOS_HOLD_MS;
    return (unsigned)held;
}

/* the hold is over: the page parts, if there is something to send */
static void begin(sos_app_t *a)
{
    if (!sos_app_current_seq(a)) {
        a->start_refused_empty = true;
        a->last_start = SOS_START_EMPTY;
        changed(a);
        return;
    }
    a->by_go = true;
    enter(a, SOS_PH_PARTING);
    changed(a);
}

bool sos_app_light(sos_app_t *a, uint32_t wait_ms)
{
    if (sos_app_busy(a)) return false;
    a->tab = SOS_TAB_LIGHT;
    a->start_refused_empty = false;
    a->go_fired = a->go_down;           /* a press of GO that is under way does nothing more */
    a->by_go = false;
    a->open_ms = wait_ms;
    enter(a, wait_ms ? SOS_PH_OPENING : SOS_PH_PARTING);
    changed(a);
    return true;
}

/* the page has parted: the lamp */
static void start(sos_app_t *a)
{
    a->flashed = false;
    a->lock_over = false;
    a->taps = 0;
    a->last_start = sos_player_start(&a->player, sos_app_current_seq(a), a->profile, a->brightness);
    enter(a, a->last_start == SOS_START_OK ? SOS_PH_SIGNAL : SOS_PH_RETURN);
    changed(a);
}

/* No touch does anything while this is true. Latched when the time has run
 * out: a signal that goes on past the clock's wrap is not locked again. */
static bool locked(sos_app_t *a, uint32_t t)
{
    unsigned min = sos_app_lock_minutes(a);
    if (!min || a->lock_over) return false;
    if (!a->flashed) return true;
    int32_t gone = (int32_t)(t - a->first_ms);      /* up to 120 min: far from the wrap */
    if (gone < 0 || (uint32_t)gone < min * 60000u) return true;
    a->lock_over = true;
    return false;
}

static void stop(sos_app_t *a, sos_stop_reason_t why, sos_phase_t next)
{
    a->taps = 0;
    (void)sos_player_stop(&a->player, why);
    if (a->phase != SOS_PH_PAGE) enter(a, next);
    changed(a);
}

void sos_app_touch(sos_app_t *a, uint32_t t_ms)
{
    if (a->phase != SOS_PH_SIGNAL || sos_player_state(&a->player) != SOS_ST_SIGNALLING) return;
    if (locked(a, t_ms)) {
        a->taps = 0;
        return;
    }
    if (a->taps && t_ms - a->tap_ms > SOS_TAP_GAP_MS) a->taps = 0;      /* too late: a new first one */
    a->taps++;
    a->tap_ms = t_ms;
    if (a->taps >= a->end_taps) stop(a, SOS_STOP_TAP, SOS_PH_RETURN);
}

void sos_app_poll(sos_app_t *a)
{
    uint32_t t = a->clock.now_ms(a->clock.ctx);
    if (a->go_down && !a->go_fired && !sos_app_busy(a) && t - a->go_down_ms >= SOS_HOLD_MS) {
        a->go_fired = true;
        begin(a);
    }
    if (a->phase == SOS_PH_OPENING && t - a->phase_ms >= a->open_ms) {
        uint32_t due = a->phase_ms + a->open_ms;
        enter(a, SOS_PH_PARTING);
        a->phase_ms = due;              /* a late step does not make the way longer */
    }
    if (a->phase == SOS_PH_PARTING && t - a->phase_ms >= SOS_PART_MS) start(a);
    sos_state_t before = sos_player_state(&a->player);
    sos_player_poll(&a->player);
    if (a->phase == SOS_PH_SIGNAL) (void)locked(a, t);
    if (a->phase == SOS_PH_RETURN && t - a->phase_ms >= SOS_RETURN_MS && !sos_app_signalling(a)) {
        enter(a, SOS_PH_PAGE);
        changed(a);
    }
    if (before != sos_player_state(&a->player)) changed(a);
}

/* ---- stop paths --------------------------------------------------------- */

void sos_app_on_close(sos_app_t *a) { stop(a, SOS_STOP_APP_CLOSED, SOS_PH_PAGE); }
void sos_app_on_lock(sos_app_t *a) { stop(a, SOS_STOP_LOCK, SOS_PH_PAGE); }
void sos_app_on_error(sos_app_t *a) { stop(a, SOS_STOP_ERROR, SOS_PH_RETURN); }
