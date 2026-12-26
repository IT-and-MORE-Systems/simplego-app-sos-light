/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "sos_saved.h"

#include <string.h>

/* version 1: version, brightness, profile, tab, text (SOS_TEXT_MAX_BYTES)
 * version 2: version, brightness, profile, tab, taps, lock, own minutes, text
 * The tab is sos_tab_t; version 1 had no flashlight. */

void sos_saved_write(const sos_app_t *a, uint8_t out[SOS_SAVED_SIZE])
{
    memset(out, 0, SOS_SAVED_SIZE);
    out[0] = SOS_SAVED_VERSION;
    out[1] = a->brightness;
    out[2] = (uint8_t)a->profile;
    out[3] = (uint8_t)a->tab;
    out[4] = a->end_taps;
    out[5] = a->end_lock;
    out[6] = a->end_own_min;
    memcpy(out + 7, a->text, strlen(a->text));
}

sos_saved_result_t sos_saved_read(sos_app_t *a, const void *rec, size_t n)
{
    const uint8_t *r = rec;
    if (!r || n < 4) return SOS_SAVED_BAD;
    bool v1 = r[0] == 1 && n == SOS_SAVED_V1_SIZE;
    if (!v1 && !(r[0] == SOS_SAVED_VERSION && n == SOS_SAVED_SIZE)) return SOS_SAVED_BAD;
    if (r[1] < SOS_BRIGHTNESS_MIN || r[1] > SOS_BRIGHTNESS_MAX || r[2] >= SOS_PROFILE_COUNT ||
        r[3] > (v1 ? SOS_TAB_CUSTOM : SOS_TAB_LIGHT)) return SOS_SAVED_BAD;
    if (!v1 && !sos_end_valid(r[4], r[5], r[6])) return SOS_SAVED_BAD;
    const char *text = (const char *)r + (v1 ? 4 : 7);
    if (!memchr(text, 0, SOS_TEXT_MAX_BYTES)) return SOS_SAVED_BAD;
    sos_text_status_t st = sos_text_check(text).status;
    if (st != SOS_TEXT_OK && st != SOS_TEXT_EMPTY) return SOS_SAVED_BAD;

    sos_app_set_brightness(a, r[1]);
    sos_app_set_profile(a, (sos_profile_t)r[2]);
    sos_app_set_tab(a, (sos_tab_t)r[3]);
    if (!v1) sos_app_set_end(a, r[4], r[5], r[6]);
    (void)sos_app_set_text(a, text);
    return v1 ? SOS_SAVED_CARRIED : SOS_SAVED_OK;
}
