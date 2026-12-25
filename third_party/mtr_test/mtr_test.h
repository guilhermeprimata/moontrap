#ifndef MD_TEST_H
#define MD_TEST_H

#include <stdio.h>
#include <stdlib.h>

static int g_md_tests_run = 0;
static int g_md_tests_failed = 0;

#define MD_TEST(name) static void name(void)
#define MD_RUN_TEST(name) do { \
    g_md_tests_run++; \
    name(); \
    printf("[PASS] %s\n", #name); \
} while (0)

#define MD_ASSERT_TRUE(cond) do { \
    if (!(cond)) { \
        fprintf(stderr, "[FAIL] %s:%d: assertion failed: %s\n", __FILE__, __LINE__, #cond); \
        g_md_tests_failed++; \
        return; \
    } \
} while (0)

#define MD_ASSERT_EQ_INT(a, b) do { \
    long long _va = (long long)(a); \
    long long _vb = (long long)(b); \
    if (_va != _vb) { \
        fprintf(stderr, "[FAIL] %s:%d: %s (%lld) != %s (%lld)\n", \
                __FILE__, __LINE__, #a, _va, #b, _vb); \
        g_md_tests_failed++; \
        return; \
    } \
} while (0)

#define MD_TEST_SUMMARY() do { \
    printf("=== %d run, %d failed ===\n", g_md_tests_run, g_md_tests_failed); \
    return g_md_tests_failed ? 1 : 0; \
} while (0)

#endif /* MD_TEST_H */
