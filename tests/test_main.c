/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "tests.h"
#include "test_util.h"

#include <string.h>

int main(int argc, char **argv)
{
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--table") == 0 && i + 1 < argc) {
            g_table = fopen(argv[++i], "w");
            if (g_table) {
                fputs("| group | test | expected | ours | result |\n"
                      "|---|---|---|---|---|\n", g_table);
            }
        }
    }
    test_morse();
    test_timing();
    test_flash_rate();
    test_player();
    test_profiles();
    test_brightness();
    test_app();
    test_i18n();
    test_translit();
    test_end();
    test_film();
    test_saved();
    test_light();
    if (g_table) fclose(g_table);
    printf("%d checks, %d failed\n", g_checks, g_fails);
    return g_fails ? 1 : 0;
}
