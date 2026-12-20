/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_app.h"

#include <string.h>

static void changed(sos_app_t *a)
{
    if (a->on_change) a->on_change(a->ui_ctx);
}

static void light(void *ctx, bool on, uint32_t t)
{
    sos_app_t *a = ctx;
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
    a->on_light = cfg->on_light;
    a->on_change = cfg->on_change;
    a->ui_ctx = cfg->ui_ctx;
    sos_seq_build_sos(&a->seq_sos);

    sos_player_cfg_t pc = {
        .clock = cfg->clock,
        .host = cfg->host,
        .out = light,
        .out_ctx = a,
        .unit_ms = SOS_UNIT_MS,
    };
    sos_player_init(&a->player, &pc);
}

void sos_app_set_tab(sos_app_t *a, sos_tab_t tab)
{
    if (sos_app_signalling(a) || a->tab == tab) return;
    a->tab = tab;
    changed(a);
}

void sos_app_set_profile(sos_app_t *a, sos_profile_t p)
{
    if (sos_app_signalling(a) || (unsigned)p >= SOS_PROFILE_COUNT) return;
    a->profile = p;
    changed(a);
}

void sos_app_set_brightness(sos_app_t *a, int percent)
{
    if (sos_app_signalling(a)) return;
    a->brightness = sos_brightness_clamp(percent);
    changed(a);
}

void sos_app_set_lang(sos_app_t *a, sos_lang_t l)
{
    if ((unsigned)l >= SOS_LANG_COUNT) return;
    a->lang = l;
    changed(a);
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
    return a->custom_valid ? &a->seq_custom : NULL;
}

bool sos_app_signalling(const sos_app_t *a)
{
    return sos_player_state(&a->player) != SOS_ST_IDLE;
}

/* ---- GO ---------------------------------------------------------------- */

void sos_app_go_down(sos_app_t *a)
{
    if (a->go_down) return;
    a->go_down = true;
    a->go_fired = false;
    a->go_down_ms = a->clock.now_ms(a->clock.ctx);
    a->start_refused_empty = false;
    /* A press while signalling is the stop: GO is the only stop target. */
    if (sos_app_signalling(a)) {
        (void)sos_player_stop(&a->player, SOS_STOP_GO_TAP);
        a->go_fired = true;         /* this press is used up */
        changed(a);
    }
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

static void try_start(sos_app_t *a)
{
    const sos_seq_t *q = sos_app_current_seq(a);
    if (!q) {
        a->start_refused_empty = true;
        a->last_start = SOS_START_EMPTY;
        changed(a);
        return;
    }
    a->last_start = sos_player_start(&a->player, q, a->profile, a->brightness);
    changed(a);
}

void sos_app_poll(sos_app_t *a)
{
    if (a->go_down && !a->go_fired && !sos_app_signalling(a)) {
        uint32_t held = a->clock.now_ms(a->clock.ctx) - a->go_down_ms;
        if (held >= SOS_HOLD_MS) {
            a->go_fired = true;
            try_start(a);
        }
    }
    sos_state_t before = sos_player_state(&a->player);
    sos_player_poll(&a->player);
    if (before != sos_player_state(&a->player)) changed(a);
}

/* ---- stop paths --------------------------------------------------------- */

void sos_app_on_close(sos_app_t *a)
{
    (void)sos_player_stop(&a->player, SOS_STOP_APP_CLOSED);
    changed(a);
}

void sos_app_on_lock(sos_app_t *a)
{
    (void)sos_player_stop(&a->player, SOS_STOP_LOCK);
    changed(a);
}

void sos_app_on_error(sos_app_t *a)
{
    (void)sos_player_stop(&a->player, SOS_STOP_ERROR);
    changed(a);
}
