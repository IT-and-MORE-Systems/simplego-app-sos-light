/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Signal player: a state machine (idle, signalling, stopping) driven by an
 * injected clock. It emits "light on / light off" edges with timestamps,
 * repeats until stopped, and asks the host for the power profile on start
 * and for the restore on every stop path. A steady light goes the same way:
 * on at the start, no edge until it is stopped.
 */
#ifndef SOS_PLAYER_H
#define SOS_PLAYER_H

#include <stdbool.h>
#include <stdint.h>

#include "sos_host.h"
#include "sos_morse.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    SOS_ST_IDLE = 0,
    SOS_ST_SIGNALLING,
    SOS_ST_STOPPING        /* light is off, waiting for the host's restore */
} sos_state_t;

typedef enum {
    SOS_STOP_NONE = 0,
    SOS_STOP_TAP,          /* the taps on the screen: the only stop the user can do */
    SOS_STOP_APP_CLOSED,
    SOS_STOP_LOCK,
    SOS_STOP_ERROR
} sos_stop_reason_t;

typedef enum {
    SOS_START_OK = 0,
    SOS_START_BUSY,        /* already signalling or stopping            */
    SOS_START_EMPTY,       /* nothing to send                           */
    SOS_START_HOST_ERROR   /* backlight or keep-awake grant failed; the
                              host was asked to restore, nothing signals */
} sos_start_result_t;

typedef struct {
    uint32_t (*now_ms)(void *ctx);
    void *ctx;
} sos_clock_t;

/* Called on every change of the light, with the scheduled time of the edge. */
typedef void (*sos_output_fn)(void *ctx, bool on, uint32_t t_ms);

#define SOS_RESTORE_RETRY_MS   250u
#define SOS_RESTORE_RETRIES    8u

typedef struct {
    sos_clock_t   clock;
    sos_host_t    host;
    sos_output_fn out;
    void         *out_ctx;
    uint32_t      unit_ms;       /* clamped to SOS_UNIT_MS_MIN or more */
    uint32_t      lead_ms;       /* dark from the start to the first light; a
                                    steady one is on at once                */
} sos_player_cfg_t;

typedef struct {
    sos_player_cfg_t cfg;
    sos_state_t      state;
    sos_seq_t        seq;
    unsigned         idx;            /* 0..seq.n; seq.n is the repeat gap   */
    bool             lead;           /* dark before the first light         */
    uint32_t         edge_ms;        /* when the current segment ends       */
    bool             level;          /* light on                            */
    sos_stop_reason_t stop_reason;
    uint32_t         retry_ms;
    unsigned         retries;
    bool             power_degraded; /* a pause was refused; signalling went on */
    bool             restore_failed; /* the host never confirmed the restore    */
    uint32_t         repeats;        /* completed passes of the sequence        */
} sos_player_t;

void sos_player_init(sos_player_t *p, const sos_player_cfg_t *cfg);

sos_start_result_t sos_player_start(sos_player_t *p, const sos_seq_t *seq,
                                    sos_profile_t profile, uint8_t brightness);

/* Stop from any state. Returns true if it changed anything. The light goes
 * off at once; the host is asked to restore. */
bool sos_player_stop(sos_player_t *p, sos_stop_reason_t why);

/* Call regularly (every few ms). Reads the injected clock. */
void sos_player_poll(sos_player_t *p);

/* The next change of the light, as scheduled: its time and the level then.
 * False unless signalling, and for a steady light: it has none. A host with a precise switch arms it with this;
 * sos_player_poll still follows the sequence. */
bool sos_player_next_edge(const sos_player_t *p, uint32_t *t_ms, bool *on);

sos_state_t sos_player_state(const sos_player_t *p);
bool        sos_player_level(const sos_player_t *p);

#ifdef __cplusplus
}
#endif
#endif /* SOS_PLAYER_H */
