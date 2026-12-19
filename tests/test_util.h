/* SPDX-License-Identifier: AGPL-3.0-only
 * Copyright (c) 2026 IT and More Systems (SimpleGo)
 *
 * Minimal test helpers. Every ROW_* call is one line of the test table
 * (test, expected, ours, result); CHECK is a plain assertion.
 */
#ifndef TEST_UTIL_H
#define TEST_UTIL_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int g_checks;
extern int g_fails;
extern FILE *g_table;          /* markdown table, may be NULL */

void row_log(const char *name, const char *expected, const char *ours, bool ok,
             const char *file, int line);

#define CHECK(cond)                                                         \
    do {                                                                    \
        g_checks++;                                                         \
        if (!(cond)) {                                                      \
            g_fails++;                                                      \
            printf("  FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);        \
        }                                                                   \
    } while (0)

#define ROW_INT(name, expected, ours)                                       \
    do {                                                                    \
        long long e_ = (long long)(expected), o_ = (long long)(ours);       \
        char eb_[48], ob_[48];                                              \
        snprintf(eb_, sizeof eb_, "%lld", e_);                              \
        snprintf(ob_, sizeof ob_, "%lld", o_);                              \
        row_log((name), eb_, ob_, e_ == o_, __FILE__, __LINE__);            \
    } while (0)

#define ROW_STR(name, expected, ours)                                       \
    do {                                                                    \
        const char *e_ = (expected), *o_ = (ours);                          \
        row_log((name), e_, o_ ? o_ : "(null)",                             \
                o_ && strcmp(e_, o_) == 0, __FILE__, __LINE__);             \
    } while (0)

#define ROW_LE(name, limit, ours)                                           \
    do {                                                                    \
        long long l_ = (long long)(limit), o_ = (long long)(ours);          \
        char eb_[48], ob_[48];                                              \
        snprintf(eb_, sizeof eb_, "<= %lld", l_);                           \
        snprintf(ob_, sizeof ob_, "%lld", o_);                              \
        row_log((name), eb_, ob_, o_ <= l_, __FILE__, __LINE__);            \
    } while (0)

#define ROW_GE(name, limit, ours)                                           \
    do {                                                                    \
        long long l_ = (long long)(limit), o_ = (long long)(ours);          \
        char eb_[48], ob_[48];                                              \
        snprintf(eb_, sizeof eb_, ">= %lld", l_);                           \
        snprintf(ob_, sizeof ob_, "%lld", o_);                              \
        row_log((name), eb_, ob_, o_ >= l_, __FILE__, __LINE__);            \
    } while (0)

#define ROW_BOOL(name, expected, ours)                                      \
    ROW_STR((name), (expected) ? "true" : "false", (ours) ? "true" : "false")

/* a fake clock */
typedef struct { uint32_t t; } fake_clock_t;
uint32_t fake_clock_now(void *ctx);

#endif
