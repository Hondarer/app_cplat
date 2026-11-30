/**
 *  @file           cplat_test_timespan.h
 *  @brief          cplat テスト用の時間幅構築ヘルパーを提供します。
 */

#ifndef CPLAT_TEST_TIMESPAN_H
#define CPLAT_TEST_TIMESPAN_H

#include <cplat/clock/timespan.h>

#include <stdint.h>

static inline cplat_timespan cplat_test_timespan_from_milliseconds(int64_t milliseconds)
{
    cplat_timespan value;

    if (cplat_timespan_from_milliseconds(milliseconds, &value) != CPLAT_OK)
    {
        return cplat_timespan_zero();
    }

    return value;
}

static inline cplat_timespan cplat_test_timespan_zero(void)
{
    return cplat_timespan_zero();
}

static inline cplat_timespan cplat_test_timespan_infinity(void)
{
    return cplat_timespan_infinity();
}

static inline int cplat_test_timespan_equals_milliseconds(cplat_timespan value, int64_t milliseconds)
{
    cplat_timespan expected;
    bool equal = false;

    if (cplat_timespan_from_milliseconds(milliseconds, &expected) != CPLAT_OK)
    {
        return 0;
    }

    return cplat_timespan_equals(&value, &expected, &equal) == CPLAT_OK && equal;
}

#endif /* CPLAT_TEST_TIMESPAN_H */
