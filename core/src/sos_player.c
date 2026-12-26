/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_player.h"

#include <string.h>

unsigned sos_profile_requests(sos_profile_t p)
{
    switch (p) {
    case SOS_PROFILE_SAVER:
        return SOS_REQ_BACKGROUND;
    case SOS_PROFILE_RESERVE:
        return SOS_REQ_BACKGROUND | SOS_REQ_WIFI | SOS_REQ_BLUETOOTH;
    case SOS_PROFILE_NORMAL:
    default:
        return 0;
    }
}

uint8_t sos_brightness_clamp(int percent)
{
    if (percent < SOS_BRIGHTNESS_MIN) return SOS_BRIGHTNESS_MIN;
    if (percent > SOS_BRIGHTNESS_MAX) return SOS_BRIGHTNESS_MAX;
    return (uint8_t)percent;
}

static uint32_t now(const sos_player_t *p)
{
    return p->cfg.clock.now_ms(p->cfg.clock.ctx);
}

static bool reached(uint32_t t, uint32_t deadline)
{
    return (int32_t)(t - deadline) >= 0;     /* safe across the 32 bit wrap */
}

static void set_level(sos_player_t *p, bool on, uint32_t t)
{
    if (p->level == on) return;
    p->level = on;
    if (p->cfg.out) p->cfg.out(p->cfg.out_ctx, on, t);
}

void sos_player_init(sos_player_t *p, const sos_player_cfg_t *cfg)
{
    memset(p, 0, sizeof(*p));
    p->cfg = *cfg;
    if (p->cfg.unit_ms < SOS_UNIT_MS_MIN) p->cfg.unit_ms = SOS_UNIT_MS_MIN;
    p->state = SOS_ST_IDLE;
}

sos_start_result_t sos_player_start(sos_player_t *p, const sos_seq_t *seq,
                                    sos_profile_t profile, uint8_t brightness)
{
    if (p->state != SOS_ST_IDLE) return SOS_START_BUSY;
    if (!seq || (seq->n == 0 && !seq->steady)) return SOS_START_EMPTY;

    const sos_host_t *h = &p->cfg.host;
    p->power_degraded = false;
    p->restore_failed = false;
    p->repeats = 0;

    /* The screen must stay on and carry the chosen level, or no signal is
     * possible: failing here ends the start and gives everything back. */
    if (h->keep_screen_awake(h->ctx) != SOS_HOST_OK ||
        h->set_backlight(h->ctx, sos_brightness_clamp(brightness)) != SOS_HOST_OK) {
        (void)h->restore(h->ctx);
        return SOS_START_HOST_ERROR;
    }
    /* The pauses only save power. If the host refuses one, the signal is
     * more important: go on and remember it. */
    unsigned req = sos_profile_requests(profile);
    if ((req & SOS_REQ_BACKGROUND) && h->suspend_background(h->ctx) != SOS_HOST_OK)
        p->power_degraded = true;
    if ((req & SOS_REQ_WIFI) && h->pause_wifi(h->ctx) != SOS_HOST_OK)
        p->power_degraded = true;
    if ((req & SOS_REQ_BLUETOOTH) && h->pause_bluetooth(h->ctx) != SOS_HOST_OK)
        p->power_degraded = true;

    p->seq = *seq;
    p->idx = 0;
    p->stop_reason = SOS_STOP_NONE;
    p->state = SOS_ST_SIGNALLING;
    uint32_t t = now(p);
    p->level = false;
    p->lead = p->cfg.lead_ms != 0 && !p->seq.steady;
    if (p->seq.steady) {
        p->edge_ms = t;                             /* nobody reads it */
        set_level(p, true, t);
    } else if (p->lead) {
        p->edge_ms = t + p->cfg.lead_ms;            /* poll goes on from there */
    } else {
        p->edge_ms = t + SOS_SEG_UNITS(p->seq.seg[0]) * p->cfg.unit_ms;
        set_level(p, true, t);
    }
    return SOS_START_OK;
}

static void try_restore(sos_player_t *p, uint32_t t)
{
    if (p->cfg.host.restore(p->cfg.host.ctx) == SOS_HOST_OK) {
        p->state = SOS_ST_IDLE;
        return;
    }
    p->retries++;
    if (p->retries >= SOS_RESTORE_RETRIES) {
        /* The host restores by itself when the App ends (contract rule 3). */
        p->restore_failed = true;
        p->state = SOS_ST_IDLE;
        return;
    }
    p->retry_ms = t + SOS_RESTORE_RETRY_MS;
}

bool sos_player_stop(sos_player_t *p, sos_stop_reason_t why)
{
    if (p->state != SOS_ST_SIGNALLING) return false;   /* idle: nothing held;
                                                          stopping: under way */
    uint32_t t = now(p);
    p->stop_reason = why;
    p->state = SOS_ST_STOPPING;     /* before the light goes off: no next edge */
    set_level(p, false, t);
    p->retries = 0;
    try_restore(p, t);
    return true;
}

void sos_player_poll(sos_player_t *p)
{
    uint32_t t = now(p);
    if (p->state == SOS_ST_SIGNALLING) {
        while (!p->seq.steady && reached(t, p->edge_ms)) {
            uint32_t at = p->edge_ms;
            if (p->lead) {
                p->lead = false;                    /* the first segment begins */
                p->edge_ms = at + SOS_SEG_UNITS(p->seq.seg[0]) * p->cfg.unit_ms;
                set_level(p, true, at);
                continue;
            }
            p->idx++;
            if (p->idx > p->seq.n) {
                p->idx = 0;
                p->repeats++;
            }
            bool on;
            unsigned units;
            if (p->idx < p->seq.n) {
                uint8_t s = p->seq.seg[p->idx];
                on = SOS_SEG_IS_ON(s);
                units = SOS_SEG_UNITS(s);
            } else {
                on = false;                       /* the repeat gap */
                units = p->seq.repeat_units;
            }
            p->edge_ms = at + units * p->cfg.unit_ms;
            set_level(p, on, at);
        }
    } else if (p->state == SOS_ST_STOPPING) {
        if (reached(t, p->retry_ms)) try_restore(p, t);
    }
}

bool sos_player_next_edge(const sos_player_t *p, uint32_t *t_ms, bool *on)
{
    if (p->state != SOS_ST_SIGNALLING || p->seq.steady) return false;
    *t_ms = p->edge_ms;
    if (p->lead) {
        *on = true;
        return true;
    }
    /* the segment after the current one, as sos_player_poll takes it */
    unsigned i = p->idx + 1;
    if (i > p->seq.n) i = 0;
    *on = i < p->seq.n && SOS_SEG_IS_ON(p->seq.seg[i]);
    return true;
}

sos_state_t sos_player_state(const sos_player_t *p) { return p->state; }
bool sos_player_level(const sos_player_t *p) { return p->level; }
