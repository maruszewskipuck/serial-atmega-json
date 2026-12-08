/**
 * @file test_framework.h
 * @brief Minimal, zero-dependency C unit testing harness for host firmware tests.
 */
#ifndef TEST_FRAMEWORK_H
#define TEST_FRAMEWORK_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

static int tf_total_tests = 0;
static int tf_failed_tests = 0;
static int tf_current_failed = 0;

#define TEST_CASE(name) static void name(void)

#define RUN_TEST(fn)                                                           \
    do {                                                                       \
        tf_total_tests++;                                                      \
        tf_current_failed = 0;                                                 \
        fn();                                                                  \
        if (tf_current_failed) {                                               \
            tf_failed_tests++;                                                 \
            fprintf(stderr, "[FAIL] %s\n", #fn);                               \
        } else {                                                               \
            printf("[PASS] %s\n", #fn);                                        \
        }                                                                      \
    } while (0)

#define TF_FAIL(fmt, ...)                                                      \
    do {                                                                       \
        fprintf(stderr, "  %s:%d: " fmt "\n", __FILE__, __LINE__,              \
                ##__VA_ARGS__);                                                \
        tf_current_failed = 1;                                                 \
        return;                                                                \
    } while (0)

#define ASSERT_TRUE(cond)                                                      \
    do {                                                                       \
        if (!(cond)) {                                                         \
            TF_FAIL("ASSERT_TRUE failed: %s", #cond);                          \
        }                                                                      \
    } while (0)

#define ASSERT_FALSE(cond)                                                     \
    do {                                                                       \
        if ((cond)) {                                                          \
            TF_FAIL("ASSERT_FALSE failed: %s", #cond);                         \
        }                                                                      \
    } while (0)

#define ASSERT_EQ_INT(expected, actual)                                        \
    do {                                                                       \
        long long _e = (long long)(expected);                                  \
        long long _a = (long long)(actual);                                    \
        if (_e != _a) {                                                        \
            TF_FAIL("ASSERT_EQ_INT failed: expected %lld, got %lld (%s)", _e,  \
                    _a, #actual);                                              \
        }                                                                      \
    } while (0)

#define ASSERT_EQ_UINT(expected, actual)                                       \
    do {                                                                       \
        unsigned long long _e = (unsigned long long)(expected);                \
        unsigned long long _a = (unsigned long long)(actual);                  \
        if (_e != _a) {                                                        \
            TF_FAIL("ASSERT_EQ_UINT failed: expected 0x%llX, got 0x%llX (%s)", \
                    _e, _a, #actual);                                          \
        }                                                                      \
    } while (0)

#define ASSERT_EQ_U8(expected, actual)                                         \
    do {                                                                       \
        uint8_t _e = (uint8_t)(expected);                                      \
        uint8_t _a = (uint8_t)(actual);                                        \
        if (_e != _a) {                                                        \
            TF_FAIL("ASSERT_EQ_U8 failed: expected '%c' (0x%02X), got '%c' "   \
                    "(0x%02X) (%s)",                                           \
                    (_e >= 32U && _e < 127U) ? (int)_e : '?', (unsigned)_e,    \
                    (_a >= 32U && _a < 127U) ? (int)_a : '?', (unsigned)_a,    \
                    #actual);                                                  \
        }                                                                      \
    } while (0)

#define ASSERT_EQ_CHAR(expected, actual) ASSERT_EQ_U8((expected), (actual))

#define ASSERT_STR_EQ(expected, actual)                                        \
    do {                                                                       \
        const char *_e = (expected);                                           \
        const char *_a = (actual);                                             \
        if (!_e || !_a || strcmp(_e, _a) != 0) {                               \
            TF_FAIL("ASSERT_STR_EQ failed: expected \"%s\", got \"%s\"",       \
                    _e ? _e : "(null)", _a ? _a : "(null)");                   \
        }                                                                      \
    } while (0)

#define ASSERT_STR_CONTAINS(haystack, needle)                                  \
    do {                                                                       \
        const char *_h = (haystack);                                           \
        const char *_n = (needle);                                             \
        if (!_h || !_n || strstr(_h, _n) == NULL) {                            \
            TF_FAIL("ASSERT_STR_CONTAINS failed: \"%s\" not found in \"%s\"",  \
                    _n ? _n : "(null)", _h ? _h : "(null)");                   \
        }                                                                      \
    } while (0)

#define ASSERT_STR_NOT_CONTAINS(haystack, needle)                              \
    do {                                                                       \
        const char *_h = (haystack);                                           \
        const char *_n = (needle);                                             \
        if (!_h || !_n || strstr(_h, _n) != NULL) {                            \
            TF_FAIL("ASSERT_STR_NOT_CONTAINS failed: \"%s\" unexpectedly "     \
                    "found in \"%s\"",                                         \
                    _n ? _n : "(null)", _h ? _h : "(null)");                   \
        }                                                                      \
    } while (0)

#define TEST_SUMMARY(suite_name)                                               \
    do {                                                                       \
        printf("----------------------------------------\n");                  \
        printf("%s: %d/%d passed\n", (suite_name),                             \
               tf_total_tests - tf_failed_tests, tf_total_tests);              \
        return tf_failed_tests ? 1 : 0;                                        \
    } while (0)

#endif /* TEST_FRAMEWORK_H */
