/**
 *******************************************************************************
 *  @file           clock_time_internal.h
 *  @brief          新しい時計型の内部演算とローカル日時解決を宣言します。
 *
 *  本ヘッダーは clock モジュール内のソースだけが参照します。
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

#ifndef CLOCK_TIME_INTERNAL_PRIVATE_H
#define CLOCK_TIME_INTERNAL_PRIVATE_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/local_time.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/utc_time.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CLOCK_TIME_NANOSECONDS_PER_SECOND (INT64_C(1000000000))
#define CLOCK_LOCAL_STATE_UTC             (0x01U)
#define CLOCK_LOCAL_STATE_CIVIL           (0x02U)
#define CLOCK_LOCAL_STATE_OFFSET          (0x04U)
#define CLOCK_LOCAL_STATE_AMBIGUOUS       (0x08U)
#define CLOCK_LOCAL_STATE_WEEKDAY         (0x10U)
#define CLOCK_LOCAL_STATE_ALL             (0x1fU)

typedef struct cplat_internal_clock_local_resolution
{
    int64_t utc_seconds;
    int32_t utc_offset_seconds;
    int32_t year;
    cplat_local_time_ambiguous ambiguous;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    int8_t is_dst;
    uint8_t padding[6];
} cplat_internal_clock_local_resolution;

/* 先後の値が列挙子のいずれかであることを判定する。enum の型にも範囲外の値が入り得るため、境界で検証する。 */
static inline bool cplat_internal_clock_local_ambiguous_is_valid(const cplat_local_time_ambiguous value)
{
    return value == CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER || value == CPLAT_LOCAL_TIME_AMBIGUOUS_LATER;
}

static inline uint64_t cplat_internal_clock_magnitude(const int64_t value)
{
    if (value < 0)
    {
        return (uint64_t)(-(value + 1)) + UINT64_C(1);
    }

    return (uint64_t)value;
}

static inline bool cplat_internal_clock_timespan_is_normalized(const cplat_timespan *value)
{
    return value != NULL && value->tv_nsec >= 0 && value->tv_nsec < CLOCK_TIME_NANOSECONDS_PER_SECOND;
}

static inline bool cplat_internal_clock_monotonic_is_normalized(const cplat_monotonic_time *value)
{
    return value != NULL && value->tv_nsec >= 0 && value->tv_nsec < CLOCK_TIME_NANOSECONDS_PER_SECOND;
}

static inline bool cplat_internal_clock_utc_is_normalized(const cplat_utc_time *value)
{
    return value != NULL && value->tv_nsec >= 0 && value->tv_nsec < CLOCK_TIME_NANOSECONDS_PER_SECOND;
}

/* 数項の秒を符号付きオーバーフローなしに合成し、表現可能な最終値を返す。 */
static inline int cplat_internal_clock_sum_seconds(const int64_t *values, const unsigned int subtract_mask,
                                                   const size_t count, int64_t *seconds_out)
{
    uint64_t positive[5] = {0U, 0U, 0U, 0U, 0U};
    uint64_t negative[5] = {0U, 0U, 0U, 0U, 0U};
    uint64_t positive_sum = 0U;
    uint64_t negative_sum = 0U;
    const uint64_t negative_limit = (uint64_t)INT64_MAX + UINT64_C(1);
    size_t i;
    size_t j;

    if (values == NULL || seconds_out == NULL || count > 5U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    for (i = 0U; i < count; i++)
    {
        const bool is_negative = (values[i] < 0) != ((subtract_mask & (1U << i)) != 0U);
        if (is_negative)
        {
            negative[i] = cplat_internal_clock_magnitude(values[i]);
        }
        else
        {
            positive[i] = cplat_internal_clock_magnitude(values[i]);
        }
    }

    for (i = 0U; i < count; i++)
    {
        for (j = 0U; j < count; j++)
        {
            const uint64_t cancel = positive[i] < negative[j] ? positive[i] : negative[j];
            positive[i] -= cancel;
            negative[j] -= cancel;
        }
    }

    for (i = 0U; i < count; i++)
    {
        if (positive[i] > (uint64_t)INT64_MAX - positive_sum || negative[i] > negative_limit - negative_sum)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }

        positive_sum += positive[i];
        negative_sum += negative[i];
    }

    if (negative_sum != 0U)
    {
        *seconds_out = -(int64_t)(negative_sum - UINT64_C(1)) - INT64_C(1);
    }
    else
    {
        *seconds_out = (int64_t)positive_sum;
    }

    return CPLAT_OK;
}

static inline void cplat_internal_clock_split_nanoseconds(const int64_t value, int64_t *carry_out,
                                                          int64_t *nanoseconds_out)
{
    int64_t carry = value / CLOCK_TIME_NANOSECONDS_PER_SECOND;
    int64_t nanoseconds = value % CLOCK_TIME_NANOSECONDS_PER_SECOND;

    if (nanoseconds < 0)
    {
        carry -= INT64_C(1);
        nanoseconds += CLOCK_TIME_NANOSECONDS_PER_SECOND;
    }

    *carry_out = carry;
    *nanoseconds_out = nanoseconds;
}

/* OS ごとの既存タイムゾーン規則で、Civil/UTC の対応全体を解決する。 */
int cplat_internal_clock_local_resolve(const int year, const int month, const int day, const int hour, const int minute,
                                       const int second, const int64_t nanosecond, const int has_utc,
                                       const int64_t known_utc_seconds,
                                       const cplat_local_time_ambiguous ambiguous_request,
                                       cplat_internal_clock_local_resolution *resolution_out);

/* Unix epoch からの日数と先発グレゴリオ暦を相互変換する。 */
int cplat_internal_clock_days_from_civil(const int year, const int month, const int day, int64_t *days_out);
int cplat_internal_clock_civil_from_seconds(const int64_t seconds, int *year_out, int *month_out, int *day_out,
                                            int *hour_out, int *minute_out, int *second_out);
int cplat_internal_clock_days_in_month(const int year, const int month, int *days_out);
int cplat_internal_clock_is_leap_year(const int year, bool *leap_out);

#endif /* CLOCK_TIME_INTERNAL_PRIVATE_H */
