/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * What the App keeps, as one record of bytes for the host's store.
 *
 * Version 1 (until 0.1): brightness, profile, section, text.
 * Version 2: also how the signal ends (taps, lock time, own minutes).
 *
 * A record of version 1 is read and carried over. A record that cannot be
 * read (another version, a wrong length, a value that does not exist) gives
 * the defaults, and the caller leaves it where it is until the user changes
 * something.
 */
#ifndef SOS_SAVED_H
#define SOS_SAVED_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sos_app.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SOS_SAVED_VERSION   2
#define SOS_SAVED_V1_SIZE   (4u + SOS_TEXT_MAX_BYTES)
#define SOS_SAVED_SIZE      (7u + SOS_TEXT_MAX_BYTES)

typedef enum {
    SOS_SAVED_OK = 0,
    SOS_SAVED_CARRIED,      /* version 1 */
    SOS_SAVED_BAD           /* not readable: nothing was changed */
} sos_saved_result_t;

/* the App's settings as a record of SOS_SAVED_SIZE bytes; unused bytes are 0 */
void sos_saved_write(const sos_app_t *a, uint8_t out[SOS_SAVED_SIZE]);
/* a record into the App; on SOS_SAVED_BAD the App keeps what it has */
sos_saved_result_t sos_saved_read(sos_app_t *a, const void *rec, size_t n);

#ifdef __cplusplus
}
#endif
#endif /* SOS_SAVED_H */
