/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 */
#include "test_util.h"

int g_checks;
int g_fails;
FILE *g_table;

static const char *current_group = "";

void test_group(const char *name) { current_group = name; }

static void md_cell(FILE *f, const char *s)
{
    for (; *s; s++) {
        if (*s == '|') fputs("\\|", f);
        else if (*s == '\n') fputc(' ', f);
        else fputc(*s, f);
    }
}

void row_log(const char *name, const char *expected, const char *ours, bool ok,
             const char *file, int line)
{
    g_checks++;
    if (!ok) {
        g_fails++;
        printf("  FAIL %s:%d: %s: expected %s, ours %s\n", file, line, name,
               expected, ours);
    }
    if (g_table) {
        fprintf(g_table, "| %s | ", current_group);
        md_cell(g_table, name);
        fputs(" | `", g_table);
        md_cell(g_table, expected);
        fputs("` | `", g_table);
        md_cell(g_table, ours);
        fprintf(g_table, "` | %s |\n", ok ? "pass" : "FAIL");
    }
}

uint32_t fake_clock_now(void *ctx)
{
    return ((fake_clock_t *)ctx)->t;
}
