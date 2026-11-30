/**
 *******************************************************************************
 *  @file           timespan.c
 *  @brief          時間幅の構築、変換および演算を実装します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include "clock_time_internal.h"

static_assert(sizeof(cplat_timespan) == 16, "cplat: time span must be 16 bytes");
static_assert(_Alignof(cplat_timespan) == 8, "cplat: time span must be 8-byte aligned");
static_assert(offsetof(cplat_timespan, tv_sec) == 0, "cplat: time span seconds offset mismatch");
static_assert(offsetof(cplat_timespan, tv_nsec) == 8, "cplat: time span nanoseconds offset mismatch");

static int clock_timespan_to_units(const cplat_timespan *span, const uint64_t nanoseconds_per_unit,
                                   const uint64_t units_per_second, int64_t *value_out);
static int clock_timespan_combine(const cplat_timespan *left, const cplat_timespan *right, const int subtract,
                                  cplat_timespan *span_out);

static int clock_timespan_to_units(const cplat_timespan *span, const uint64_t nanoseconds_per_unit,
                                   const uint64_t units_per_second, int64_t *value_out)
{
    int64_t value;

    if (span == NULL || value_out == NULL || !cplat_internal_clock_timespan_is_normalized(span) ||
        cplat_timespan_is_infinity(*span))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    const uint64_t fraction = (uint64_t)span->tv_nsec / nanoseconds_per_unit;
    if (span->tv_sec >= 0)
    {
        if ((uint64_t)span->tv_sec > (uint64_t)INT64_MAX / units_per_second)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        value = span->tv_sec * (int64_t)units_per_second;
        if (fraction > (uint64_t)INT64_MAX - (uint64_t)value)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        value += (int64_t)fraction;
    }
    else
    {
        const uint64_t negative_limit = (uint64_t)INT64_MAX + UINT64_C(1);
        const uint64_t fractional_units = ((uint64_t)span->tv_nsec + nanoseconds_per_unit - UINT64_C(1)) /
                                          nanoseconds_per_unit;
        const uint64_t seconds_magnitude = cplat_internal_clock_magnitude(span->tv_sec);
        uint64_t magnitude;

        if (seconds_magnitude > (negative_limit + fractional_units) / units_per_second)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        magnitude = seconds_magnitude * units_per_second;
        if (magnitude < fractional_units)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        magnitude -= fractional_units;
        if (magnitude > negative_limit)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        value = magnitude == 0U ? INT64_C(0) : -(int64_t)(magnitude - UINT64_C(1)) - INT64_C(1);
    }

    *value_out = value;
    return CPLAT_OK;
}

static int clock_timespan_combine(const cplat_timespan *left, const cplat_timespan *right, const int subtract,
                                  cplat_timespan *span_out)
{
    int64_t terms[3];
    int64_t nanoseconds;
    int64_t seconds;
    unsigned int subtract_mask = 0U;
    cplat_timespan result;
    int ret;

    if (left == NULL || right == NULL || span_out == NULL ||
        !cplat_internal_clock_timespan_is_normalized(left) ||
        !cplat_internal_clock_timespan_is_normalized(right) || cplat_timespan_is_infinity(*left) ||
        cplat_timespan_is_infinity(*right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    terms[0] = left->tv_sec;
    terms[1] = right->tv_sec;
    if (subtract != 0)
    {
        nanoseconds = left->tv_nsec - right->tv_nsec;
        subtract_mask = 1U << 1U;
    }
    else
    {
        nanoseconds = left->tv_nsec + right->tv_nsec;
    }
    cplat_internal_clock_split_nanoseconds(nanoseconds, &terms[2], &nanoseconds);

    ret = cplat_internal_clock_sum_seconds(terms, subtract_mask, 3U, &seconds);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    result.tv_sec = seconds;
    result.tv_nsec = nanoseconds;
    *span_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT cplat_timespan CPLAT_API cplat_timespan_zero(void)
{
    const cplat_timespan value = {0, 0};
    return value;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT cplat_timespan CPLAT_API cplat_timespan_infinity(void)
{
    const cplat_timespan value = {0, -1};
    return value;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT bool CPLAT_API cplat_timespan_is_zero(const cplat_timespan value)
{
    return value.tv_sec == 0 && value.tv_nsec == 0;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT bool CPLAT_API cplat_timespan_is_infinity(const cplat_timespan value)
{
    return value.tv_sec == 0 && value.tv_nsec == -1;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_from_parts(const int64_t seconds, const int64_t nanoseconds,
                                                     cplat_timespan *value_out)
{
    int64_t carry;
    int64_t normalized_nanoseconds;
    int64_t terms[2];
    cplat_timespan result;
    int ret;

    if (value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    cplat_internal_clock_split_nanoseconds(nanoseconds, &carry, &normalized_nanoseconds);
    terms[0] = seconds;
    terms[1] = carry;
    ret = cplat_internal_clock_sum_seconds(terms, 0U, 2U, &result.tv_sec);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    result.tv_nsec = normalized_nanoseconds;
    *value_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_normalize(const cplat_timespan *value, cplat_timespan *value_out)
{
    if (value == NULL || value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (cplat_timespan_is_infinity(*value))
    {
        *value_out = *value;
        return CPLAT_OK;
    }
    return cplat_timespan_from_parts(value->tv_sec, value->tv_nsec, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_from_nanoseconds(const int64_t value, cplat_timespan *span_out)
{
    return cplat_timespan_from_parts(0, value, span_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_to_nanoseconds(const cplat_timespan *span, int64_t *value_out)
{
    return clock_timespan_to_units(span, UINT64_C(1), (uint64_t)CLOCK_TIME_NANOSECONDS_PER_SECOND, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_from_microseconds(const int64_t value, cplat_timespan *span_out)
{
    const int64_t microseconds_per_second = INT64_C(1000000);
    const int64_t nanoseconds_per_microsecond = INT64_C(1000);
    const int64_t seconds = value / microseconds_per_second;
    const int64_t fraction = value % microseconds_per_second;
    return cplat_timespan_from_parts(seconds, fraction * nanoseconds_per_microsecond, span_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_to_microseconds(const cplat_timespan *span, int64_t *value_out)
{
    return clock_timespan_to_units(span, UINT64_C(1000), UINT64_C(1000000), value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_from_milliseconds(const int64_t value, cplat_timespan *span_out)
{
    const int64_t milliseconds_per_second = INT64_C(1000);
    const int64_t nanoseconds_per_millisecond = INT64_C(1000000);
    const int64_t seconds = value / milliseconds_per_second;
    const int64_t fraction = value % milliseconds_per_second;
    return cplat_timespan_from_parts(seconds, fraction * nanoseconds_per_millisecond, span_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_to_milliseconds(const cplat_timespan *span, int64_t *value_out)
{
    return clock_timespan_to_units(span, UINT64_C(1000000), UINT64_C(1000), value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_from_seconds(const int64_t value, cplat_timespan *span_out)
{
    if (span_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    const cplat_timespan result = {value, 0};
    *span_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_to_seconds(const cplat_timespan *span, int64_t *value_out)
{
    return clock_timespan_to_units(span, (uint64_t)CLOCK_TIME_NANOSECONDS_PER_SECOND, UINT64_C(1), value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_add(const cplat_timespan *left, const cplat_timespan *right,
                                              cplat_timespan *span_out)
{
    return clock_timespan_combine(left, right, 0, span_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_subtract(const cplat_timespan *left, const cplat_timespan *right,
                                                   cplat_timespan *span_out)
{
    return clock_timespan_combine(left, right, 1, span_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_negate(const cplat_timespan *value, cplat_timespan *span_out)
{
    cplat_timespan result;

    if (value == NULL || span_out == NULL || !cplat_internal_clock_timespan_is_normalized(value) ||
        cplat_timespan_is_infinity(*value))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (value->tv_nsec == 0)
    {
        if (value->tv_sec == INT64_MIN)
        {
            return CPLAT_ERR_OUT_OF_RANGE;
        }
        result.tv_sec = -value->tv_sec;
        result.tv_nsec = 0;
    }
    else if (value->tv_sec >= 0)
    {
        result.tv_sec = -value->tv_sec - 1;
        result.tv_nsec = CLOCK_TIME_NANOSECONDS_PER_SECOND - value->tv_nsec;
    }
    else
    {
        result.tv_sec = -(value->tv_sec + 1);
        result.tv_nsec = CLOCK_TIME_NANOSECONDS_PER_SECOND - value->tv_nsec;
    }

    *span_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_compare(const cplat_timespan *left, const cplat_timespan *right,
                                                  int *order_out)
{
    int order;

    if (left == NULL || right == NULL || order_out == NULL ||
        !cplat_internal_clock_timespan_is_normalized(left) ||
        !cplat_internal_clock_timespan_is_normalized(right) || cplat_timespan_is_infinity(*left) ||
        cplat_timespan_is_infinity(*right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (left->tv_sec < right->tv_sec)
    {
        order = -1;
    }
    else if (left->tv_sec > right->tv_sec)
    {
        order = 1;
    }
    else if (left->tv_nsec < right->tv_nsec)
    {
        order = -1;
    }
    else if (left->tv_nsec > right->tv_nsec)
    {
        order = 1;
    }
    else
    {
        order = 0;
    }

    *order_out = order;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_equals(const cplat_timespan *left, const cplat_timespan *right,
                                                 bool *equal_out)
{
    bool equal;

    if (left == NULL || right == NULL || equal_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (!cplat_timespan_is_infinity(*left) && !cplat_internal_clock_timespan_is_normalized(left))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    if (!cplat_timespan_is_infinity(*right) && !cplat_internal_clock_timespan_is_normalized(right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    equal = left->tv_sec == right->tv_sec && left->tv_nsec == right->tv_nsec;
    *equal_out = equal;
    return CPLAT_OK;
}
