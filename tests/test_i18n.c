/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Every text, English and German, against the briefing's text table.
 */
#include "tests.h"
#include "test_util.h"
#include "sos_i18n.h"

#include <stdlib.h>

#ifndef SOS_VECTOR_DIR
#error SOS_VECTOR_DIR must point at tests/vectors
#endif

void test_i18n(void)
{
    test_group("texts");
    FILE *f = fopen(SOS_VECTOR_DIR "/texts.tsv", "r");
    CHECK(f != NULL);
    if (!f) return;
    char line[512];
    int n = 0;
    while (fgets(line, sizeof line, f)) {
        if (line[0] == '#' || line[0] == '\n') continue;
        size_t len = strlen(line);
        while (len && (line[len - 1] == '\n' || line[len - 1] == '\r')) line[--len] = 0;
        char *key = line;
        char *en = strchr(key, '\t');
        CHECK(en != NULL);
        if (!en) continue;
        *en++ = 0;
        char *de = strchr(en, '\t');
        CHECK(de != NULL);
        if (!de) continue;
        *de++ = 0;
        int found = -1;
        for (int i = 0; i < SOS_T_COUNT; i++)
            if (strcmp(sos_text_key((sos_text_id_t)i), key) == 0) found = i;
        char nm[96];
        snprintf(nm, sizeof nm, "key '%s' exists", key);
        ROW_BOOL(nm, true, found >= 0);
        if (found < 0) continue;
        snprintf(nm, sizeof nm, "%s EN", key);
        ROW_STR(nm, en, sos_tr(SOS_LANG_EN, (sos_text_id_t)found));
        snprintf(nm, sizeof nm, "%s DE", key);
        ROW_STR(nm, de, sos_tr(SOS_LANG_DE, (sos_text_id_t)found));
        n++;
    }
    fclose(f);
    ROW_INT("texts in the briefing table", 18, n);
    int empty = 0;
    for (int i = 0; i < SOS_T_COUNT; i++) {
        if (!sos_tr(SOS_LANG_EN, (sos_text_id_t)i)[0]) empty++;
        if (!sos_tr(SOS_LANG_DE, (sos_text_id_t)i)[0]) empty++;
    }
    ROW_INT("no empty text in either language", 0, empty);
    ROW_INT("texts in the build: the 18 of the briefing and 2 additions", 20, SOS_T_COUNT);
}
