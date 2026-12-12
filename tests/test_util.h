#ifndef RANC_TEST_UTIL_H
#define RANC_TEST_UTIL_H

#include <stdio.h>

/* Bo test toi gian. Moi file test_*.c dinh nghia main() goi RUN(...)
 * roi tra TEST_RESULT(). */

static int test_failures = 0;
static int test_checks = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        test_checks++;                                                     \
        if (!(cond)) {                                                     \
            test_failures++;                                               \
            fprintf(stderr, "  SAI %s:%d: %s\n", __FILE__, __LINE__, #cond); \
        }                                                                  \
    } while (0)

#define CHECK_EQ(a, b)                                                     \
    do {                                                                   \
        long long va_ = (long long)(a);                                    \
        long long vb_ = (long long)(b);                                    \
        test_checks++;                                                     \
        if (va_ != vb_) {                                                  \
            test_failures++;                                               \
            fprintf(stderr, "  SAI %s:%d: %s == %s (%lld != %lld)\n",      \
                    __FILE__, __LINE__, #a, #b, va_, vb_);                 \
        }                                                                  \
    } while (0)

#define RUN(fn)                                                            \
    do {                                                                   \
        int before_ = test_failures;                                       \
        fn();                                                              \
        printf("  %-40s %s\n", #fn, test_failures == before_ ? "ok" : "LOI"); \
    } while (0)

#define TEST_RESULT() (test_failures == 0 ? 0 : 1)

#endif
