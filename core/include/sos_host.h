/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * The interface between SOS Light and the SimpleGo Phone host.
 *
 * Modelled on the approved App host design (broker grants): the App never
 * switches a radio, a service or the backlight itself. It asks the host for
 * a grant, and the host decides, does it and keeps the books.
 *
 * Contract (the host side, tested against a fake host in tests/):
 *
 *  1. Each request below takes one grant for the lifetime of this App's
 *     signalling session. The host remembers what it changed and what the
 *     value was before (for the backlight: the level before the first
 *     set_backlight).
 *  2. restore() gives back every grant in reverse order and puts the
 *     previous state back (background apps resumed, Wi-Fi and Bluetooth
 *     back to their previous state, the previous backlight level, normal
 *     screen timeout and automatic lock). It is idempotent: with nothing
 *     held it does nothing and returns SOS_HOST_OK.
 *  3. The host owns the restore. The App asks for it on every stop path
 *     (tap on GO, App closed, lock, error). If the App ends without asking
 *     (closed by the host, crashed, killed), the host restores by itself.
 *  4. keep_screen_awake() also holds back the host's automatic lock while
 *     the signal runs. A lock the user asks for is still a lock and ends
 *     the signal (the App gets sos_app_on_lock()).
 *  5. All calls are made from the App's UI thread and return quickly.
 */
#ifndef SOS_HOST_H
#define SOS_HOST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SOS_HOST_OK = 0,
    SOS_HOST_DENIED,     /* the broker refused the grant            */
    SOS_HOST_ERROR       /* the host could not do it                */
} sos_host_result_t;

typedef struct sos_host {
    void *ctx;
    sos_host_result_t (*suspend_background)(void *ctx);  /* background apps  */
    sos_host_result_t (*pause_wifi)(void *ctx);
    sos_host_result_t (*pause_bluetooth)(void *ctx);
    sos_host_result_t (*set_backlight)(void *ctx, uint8_t percent);
    sos_host_result_t (*keep_screen_awake)(void *ctx);
    sos_host_result_t (*restore)(void *ctx);
} sos_host_t;

/* Power profiles (product decision of 2026-12-19). They apply only while signalling. */
typedef enum {
    SOS_PROFILE_NORMAL = 0,   /* nothing is paused                              */
    SOS_PROFILE_SAVER,        /* background apps suspended, the network stays on */
    SOS_PROFILE_RESERVE,      /* Wi-Fi, Bluetooth and background apps paused;
                                 fully offline while signalling                  */
    SOS_PROFILE_COUNT
} sos_profile_t;

#define SOS_REQ_BACKGROUND  0x01u
#define SOS_REQ_WIFI        0x02u
#define SOS_REQ_BLUETOOTH   0x04u

/* Which pauses a profile asks for (the backlight and keep-awake requests are
 * made for every profile). */
unsigned sos_profile_requests(sos_profile_t p);

/* Brightness: 10 % to 100 %, default 80 %. */
#define SOS_BRIGHTNESS_MIN      10
#define SOS_BRIGHTNESS_MAX      100
#define SOS_BRIGHTNESS_DEFAULT  80
uint8_t sos_brightness_clamp(int percent);

#ifdef __cplusplus
}
#endif
#endif /* SOS_HOST_H */
