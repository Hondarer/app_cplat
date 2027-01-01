/**
 *  @file           cplat_test_timespan.h
 *  @brief          cplat テスト用の時間幅構築ヘルパーを提供します。
 */

#ifndef CPLAT_TEST_TIMESPAN_H
#define CPLAT_TEST_TIMESPAN_H

#include <cplat/clock/timespan.h>

#include <stdint.h>

/*
 * これらのヘルパーは cplat の関数を呼ばずに値を組み立てる。
 * mock_cplat をリンクしたテストでは cplat_timespan_from_milliseconds などもモックになるため、
 * Truly() の判定の中から呼ぶと、gmock が保持中の排他を取り直そうとして止まる。
 */

static inline cplat_timespan cplat_test_timespan_from_milliseconds(int64_t milliseconds)
{
    cplat_timespan value;
    int64_t seconds = milliseconds / 1000;
    int64_t remainder = milliseconds % 1000;

    if (remainder < 0)
    {
        seconds -= 1;
        remainder += 1000;
    }

    value.tv_sec = seconds;
    value.tv_nsec = remainder * 1000000;

    return value;
}

static inline cplat_timespan cplat_test_timespan_zero(void)
{
    cplat_timespan value;

    value.tv_sec = 0;
    value.tv_nsec = 0;

    return value;
}

static inline cplat_timespan cplat_test_timespan_infinity(void)
{
    cplat_timespan value;

    value.tv_sec = 0;
    value.tv_nsec = -1;

    return value;
}

static inline int cplat_test_timespan_equals_milliseconds(cplat_timespan value, int64_t milliseconds)
{
    const cplat_timespan expected = cplat_test_timespan_from_milliseconds(milliseconds);

    return value.tv_sec == expected.tv_sec && value.tv_nsec == expected.tv_nsec;
}

static inline int cplat_test_timespan_is_infinity(cplat_timespan value)
{
    return value.tv_sec == 0 && value.tv_nsec == -1;
}

#endif /* CPLAT_TEST_TIMESPAN_H */
