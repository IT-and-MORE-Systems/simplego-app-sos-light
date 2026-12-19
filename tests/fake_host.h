/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * A fake Phone host that follows the contract in sos_host.h: it keeps the
 * books of every grant, remembers the previous values, restores them in
 * reverse order, and restores by itself when the App ends without asking.
 */
#ifndef FAKE_HOST_H
#define FAKE_HOST_H

#include <stdbool.h>
#include <stdint.h>
#include "sos_host.h"

typedef enum {
    CALL_AWAKE = 1, CALL_BACKLIGHT, CALL_BACKGROUND, CALL_WIFI, CALL_BT,
    CALL_RESTORE
} fake_call_t;

typedef struct {
    /* the phone's state */
    bool    wifi_on, bt_on, bg_running, auto_lock_held;
    uint8_t backlight;

    /* the books */
    bool    held_awake, held_backlight, held_bg, held_wifi, held_bt;
    uint8_t prev_backlight;
    bool    wifi_was, bt_was, bg_was;

    /* what was called, in order */
    fake_call_t log[32];
    int         n_log;
    int         restore_calls;       /* asked by the App         */
    int         self_restores;       /* done by the host itself  */

    /* fault injection */
    unsigned deny_mask;              /* bit per fake_call_t: return DENIED */
    int      restore_fail_times;     /* the next N restores return ERROR   */
} fake_host_t;

void fake_host_init(fake_host_t *h, uint8_t backlight_before);
sos_host_t fake_host_iface(fake_host_t *h);
/* The App ended (closed by the host, crashed, killed) without asking. */
void fake_host_app_ended(fake_host_t *h);
bool fake_host_pristine(const fake_host_t *h);   /* phone is as it was initially */
int  fake_host_count(const fake_host_t *h, fake_call_t c);

#endif
