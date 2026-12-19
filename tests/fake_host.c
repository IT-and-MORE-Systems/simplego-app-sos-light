/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "fake_host.h"

#include <string.h>

static void logc(fake_host_t *h, fake_call_t c)
{
    if (h->n_log < (int)(sizeof(h->log) / sizeof(h->log[0]))) h->log[h->n_log++] = c;
}

static bool denied(const fake_host_t *h, fake_call_t c)
{
    return (h->deny_mask >> c) & 1u;
}

static sos_host_result_t f_awake(void *ctx)
{
    fake_host_t *h = ctx;
    logc(h, CALL_AWAKE);
    if (denied(h, CALL_AWAKE)) return SOS_HOST_DENIED;
    h->held_awake = true;
    h->auto_lock_held = true;
    return SOS_HOST_OK;
}

static sos_host_result_t f_backlight(void *ctx, uint8_t pct)
{
    fake_host_t *h = ctx;
    logc(h, CALL_BACKLIGHT);
    if (denied(h, CALL_BACKLIGHT)) return SOS_HOST_DENIED;
    if (!h->held_backlight) {
        h->prev_backlight = h->backlight;       /* remembered on first use */
        h->held_backlight = true;
    }
    h->backlight = pct;
    return SOS_HOST_OK;
}

static sos_host_result_t f_bg(void *ctx)
{
    fake_host_t *h = ctx;
    logc(h, CALL_BACKGROUND);
    if (denied(h, CALL_BACKGROUND)) return SOS_HOST_DENIED;
    if (!h->held_bg) { h->bg_was = h->bg_running; h->held_bg = true; }
    h->bg_running = false;
    return SOS_HOST_OK;
}

static sos_host_result_t f_wifi(void *ctx)
{
    fake_host_t *h = ctx;
    logc(h, CALL_WIFI);
    if (denied(h, CALL_WIFI)) return SOS_HOST_DENIED;
    if (!h->held_wifi) { h->wifi_was = h->wifi_on; h->held_wifi = true; }
    h->wifi_on = false;
    return SOS_HOST_OK;
}

static sos_host_result_t f_bt(void *ctx)
{
    fake_host_t *h = ctx;
    logc(h, CALL_BT);
    if (denied(h, CALL_BT)) return SOS_HOST_DENIED;
    if (!h->held_bt) { h->bt_was = h->bt_on; h->held_bt = true; }
    h->bt_on = false;
    return SOS_HOST_OK;
}

/* the host's own restore: reverse order, idempotent */
static void do_restore(fake_host_t *h)
{
    if (h->held_bt)        { h->bt_on = h->bt_was;        h->held_bt = false; }
    if (h->held_wifi)      { h->wifi_on = h->wifi_was;    h->held_wifi = false; }
    if (h->held_bg)        { h->bg_running = h->bg_was;   h->held_bg = false; }
    if (h->held_backlight) { h->backlight = h->prev_backlight; h->held_backlight = false; }
    if (h->held_awake)     { h->auto_lock_held = false;   h->held_awake = false; }
}

static sos_host_result_t f_restore(void *ctx)
{
    fake_host_t *h = ctx;
    logc(h, CALL_RESTORE);
    h->restore_calls++;
    if (h->restore_fail_times > 0) {
        h->restore_fail_times--;
        return SOS_HOST_ERROR;
    }
    do_restore(h);
    return SOS_HOST_OK;
}

void fake_host_init(fake_host_t *h, uint8_t backlight_before)
{
    memset(h, 0, sizeof(*h));
    h->wifi_on = true;
    h->bt_on = true;
    h->bg_running = true;
    h->backlight = backlight_before;
}

sos_host_t fake_host_iface(fake_host_t *h)
{
    sos_host_t i = {
        .ctx = h,
        .suspend_background = f_bg,
        .pause_wifi = f_wifi,
        .pause_bluetooth = f_bt,
        .set_backlight = f_backlight,
        .keep_screen_awake = f_awake,
        .restore = f_restore,
    };
    return i;
}

void fake_host_app_ended(fake_host_t *h)
{
    if (h->held_awake || h->held_backlight || h->held_bg || h->held_wifi || h->held_bt) {
        do_restore(h);
        h->self_restores++;
    }
}

bool fake_host_pristine(const fake_host_t *h)
{
    return h->wifi_on && h->bt_on && h->bg_running && !h->auto_lock_held &&
           !h->held_awake && !h->held_backlight && !h->held_bg &&
           !h->held_wifi && !h->held_bt;
}

int fake_host_count(const fake_host_t *h, fake_call_t c)
{
    int n = 0;
    for (int i = 0; i < h->n_log; i++) if (h->log[i] == c) n++;
    return n;
}
