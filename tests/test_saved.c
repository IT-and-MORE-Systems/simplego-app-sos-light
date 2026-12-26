/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * What the App keeps: version 1 carried over, version 2, damaged records.
 */
#include "tests.h"
#include "test_util.h"
#include "fake_host.h"
#include "sos_saved.h"

/* version 1 as the App of Apps 16 wrote it */
typedef struct {
    uint8_t version, brightness, profile, tab;
    char text[SOS_TEXT_MAX_BYTES];
} v1_t;

static void fresh(sos_app_t *a)
{
    static fake_clock_t clk;
    static fake_host_t host;
    fake_host_init(&host, 50);
    sos_app_cfg_t cfg = { .clock = { fake_clock_now, &clk }, .host = fake_host_iface(&host) };
    sos_app_init(a, &cfg);
}

static bool is_default(const sos_app_t *a)
{
    static sos_app_t d;
    uint8_t x[SOS_SAVED_SIZE], y[SOS_SAVED_SIZE];
    fresh(&d);
    sos_saved_write(a, x);
    sos_saved_write(&d, y);
    return memcmp(x, y, sizeof x) == 0;
}

void test_saved(void)
{
    static sos_app_t a;
    static uint8_t rec[SOS_SAVED_SIZE + 8], again[SOS_SAVED_SIZE];

    test_group("saved: version 1");
    v1_t v1 = { .version = 1, .brightness = 35, .profile = SOS_PROFILE_RESERVE, .tab = SOS_TAB_CUSTOM };
    strcpy(v1.text, "Gr\xC3\xBC\xC3\x9F" "e 73");
    ROW_INT("a record of version 1 has the size the App knows", SOS_SAVED_V1_SIZE, sizeof(v1));
    fresh(&a);
    ROW_INT("version 1 is carried over", SOS_SAVED_CARRIED, sos_saved_read(&a, &v1, sizeof v1));
    ROW_INT("  brightness", 35, a.brightness);
    ROW_INT("  profile", SOS_PROFILE_RESERVE, a.profile);
    ROW_INT("  section", SOS_TAB_CUSTOM, a.tab);
    ROW_STR("  text", "Gr\xC3\xBC\xC3\x9F" "e 73", a.text);
    ROW_BOOL("  the text can be sent", true, a.custom_valid);
    ROW_INT("  the end is the default: double tap", 2, a.end_taps);
    ROW_INT("  no lock time", 0, sos_app_lock_minutes(&a));

    v1.tab = 2;                         /* version 1 had two sections */
    fresh(&a);
    ROW_INT("version 1 with a section it did not have: refused", SOS_SAVED_BAD, sos_saved_read(&a, &v1, sizeof v1));
    v1.tab = SOS_TAB_CUSTOM;
    fresh(&a);
    (void)sos_saved_read(&a, &v1, sizeof v1);

    test_group("saved: version 2");
    sos_app_set_end(&a, 3, SOS_LOCK_OWN, 77);
    sos_saved_write(&a, rec);
    ROW_INT("version 2 is written", 2, rec[0]);
    fresh(&a);
    ROW_INT("version 2 is read", SOS_SAVED_OK, sos_saved_read(&a, rec, SOS_SAVED_SIZE));
    ROW_INT("  brightness", 35, a.brightness);
    ROW_STR("  text", "Gr\xC3\xBC\xC3\x9F" "e 73", a.text);
    ROW_INT("  taps", 3, a.end_taps);
    ROW_INT("  own minutes", 77, sos_app_lock_minutes(&a));
    sos_saved_write(&a, again);
    ROW_INT("  the same record again", 0, memcmp(rec, again, sizeof again));

    test_group("saved: records that cannot be read");
    struct { const char *name; int at; uint8_t v; size_t n; } bad[] = {
        { "version 3", 0, 3, SOS_SAVED_SIZE },
        { "version 0", 0, 0, SOS_SAVED_SIZE },
        { "one byte short", 0, 2, SOS_SAVED_SIZE - 1 },
        { "one byte long", 0, 2, SOS_SAVED_SIZE + 1 },
        { "version 2 in the size of version 1", 0, 2, SOS_SAVED_V1_SIZE },
        { "version 1 in the size of version 2", 0, 1, SOS_SAVED_SIZE },
        { "empty", 0, 2, 0 },
        { "brightness 0", 1, 0, SOS_SAVED_SIZE },
        { "brightness 101", 1, 101, SOS_SAVED_SIZE },
        { "profile 3", 2, 3, SOS_SAVED_SIZE },
        { "section 3", 3, 3, SOS_SAVED_SIZE },
        { "one tap", 4, 1, SOS_SAVED_SIZE },
        { "a lock time of 7 minutes", 5, 7, SOS_SAVED_SIZE },
        { "own minutes 0", 6, 0, SOS_SAVED_SIZE },
        { "own minutes 121", 6, 121, SOS_SAVED_SIZE },
        { "a text without a Morse code", 7, '!', SOS_SAVED_SIZE },
        { "a text that is no UTF-8", 7, 0xFF, SOS_SAVED_SIZE },
    };
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; i++) {
        uint8_t keep = rec[bad[i].at];
        char nm[96];
        rec[bad[i].at] = bad[i].v;
        fresh(&a);
        snprintf(nm, sizeof nm, "%s: refused", bad[i].name);
        ROW_INT(nm, SOS_SAVED_BAD, sos_saved_read(&a, rec, bad[i].n));
        snprintf(nm, sizeof nm, "%s: the App keeps its defaults", bad[i].name);
        ROW_BOOL(nm, true, is_default(&a));
        rec[bad[i].at] = keep;
    }
    memset(rec + 7, 'E', SOS_TEXT_MAX_BYTES);
    fresh(&a);
    ROW_INT("a text without an end: refused", SOS_SAVED_BAD, sos_saved_read(&a, rec, SOS_SAVED_SIZE));
}
