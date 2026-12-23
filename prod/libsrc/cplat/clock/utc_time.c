/**
 *******************************************************************************
 *  @file           utc_time.c
 *  @brief          UTC 時刻の取得、演算および RFC 3339 整形を実装します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/utc_time.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>

#include "clock_time_internal.h"

#if defined(PLATFORM_LINUX)
    #include <cplat/base/error_internal.h>
    #include <errno.h>
    #include <time.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_ */

static_assert(sizeof(cplat_utc_time) == 16, "cplat: UTC time must be 16 bytes");
static_assert(_Alignof(cplat_utc_time) == 8, "cplat: UTC time must be 8-byte aligned");
static_assert(offsetof(cplat_utc_time, tv_sec) == 0, "cplat: UTC seconds offset mismatch");
static_assert(offsetof(cplat_utc_time, tv_nsec) == 8, "cplat: UTC nanoseconds offset mismatch");

/* 推奨サイズは、小数秒 9 桁の RFC 3339 文字列と終端 NUL の 31 [byte] 以上とする。 */
static_assert(CPLAT_UTC_TIME_RFC3339_TEXT_SIZE >= 31U,
              "cplat: UTC RFC 3339 buffer size must hold 9 fractional digits and the terminator");

#if defined(PLATFORM_LINUX)
static_assert(sizeof(cplat_utc_time) == sizeof(struct timespec),
              "cplat: UTC time must match native timespec size on Linux x86-64");
static_assert(_Alignof(cplat_utc_time) == _Alignof(struct timespec),
              "cplat: UTC time must match native timespec alignment on Linux x86-64");
static_assert(offsetof(cplat_utc_time, tv_sec) == offsetof(struct timespec, tv_sec),
              "cplat: UTC seconds must match native timespec offset");
static_assert(offsetof(cplat_utc_time, tv_nsec) == offsetof(struct timespec, tv_nsec),
              "cplat: UTC nanoseconds must match native timespec offset");
#endif /* PLATFORM_LINUX */

static int clock_utc_time_combine(const cplat_utc_time *value, const cplat_timespan *span, const int subtract,
                                  cplat_utc_time *value_out);
static void clock_utc_time_write_digits(char *buffer, size_t *position, unsigned int value, unsigned int width);

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_from_parts(const int64_t seconds, const int64_t nanoseconds,
                                                     cplat_utc_time *value_out)
{
    int64_t carry;
    int64_t normalized_nanoseconds;
    int64_t terms[2];
    cplat_utc_time result;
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

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_normalize(const cplat_utc_time *value, cplat_utc_time *value_out)
{
    if (value == NULL || value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return cplat_utc_time_from_parts(value->tv_sec, value->tv_nsec, value_out);
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_now(cplat_utc_time *value_out)
{
    cplat_utc_time result;

    if (value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
#if defined(PLATFORM_LINUX)
    struct timespec native;

    if (clock_gettime(CLOCK_REALTIME, &native) != 0)
    {
        return cplat_internal_error_report_errno(NULL, errno);
    }

    if (native.tv_nsec < 0 || native.tv_nsec >= CLOCK_TIME_NANOSECONDS_PER_SECOND)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    result.tv_sec = (int64_t)native.tv_sec;
    result.tv_nsec = (int64_t)native.tv_nsec;
#elif defined(PLATFORM_WINDOWS)
    FILETIME file_time;
    ULARGE_INTEGER ticks;
    const uint64_t filetime_units_per_second = UINT64_C(10000000);
    const uint64_t epoch_offset_seconds = UINT64_C(11644473600);
    uint64_t seconds_since_filetime_epoch;

    /*
     * GetSystemTimeAsFileTime() は OS の時計の刻みで進むため、1 [us] より細かい時刻を返す関数で読む。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemtimepreciseasfiletime
     */
    GetSystemTimePreciseAsFileTime(&file_time);
    ticks.LowPart = file_time.dwLowDateTime;
    ticks.HighPart = file_time.dwHighDateTime;
    seconds_since_filetime_epoch = ticks.QuadPart / filetime_units_per_second;
    if (seconds_since_filetime_epoch >= epoch_offset_seconds)
    {
        result.tv_sec = (int64_t)(seconds_since_filetime_epoch - epoch_offset_seconds);
    }
    else
    {
        result.tv_sec = -(int64_t)(epoch_offset_seconds - seconds_since_filetime_epoch);
    }

    result.tv_nsec = (int64_t)((ticks.QuadPart % filetime_units_per_second) * UINT64_C(100));
#else
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */

    *value_out = result;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_add_timespan(const cplat_utc_time *value, const cplat_timespan *span,
                                                       cplat_utc_time *value_out)
{
    return clock_utc_time_combine(value, span, 0, value_out);
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_subtract_timespan(const cplat_utc_time *value, const cplat_timespan *span,
                                                            cplat_utc_time *value_out)
{
    return clock_utc_time_combine(value, span, 1, value_out);
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_difference(const cplat_utc_time *left, const cplat_utc_time *right,
                                                     cplat_timespan *span_out)
{
    int64_t terms[3];
    int64_t nanoseconds;
    cplat_timespan result;
    int ret;

    if (left == NULL || right == NULL || span_out == NULL || !cplat_internal_clock_utc_is_normalized(left) ||
        !cplat_internal_clock_utc_is_normalized(right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    terms[0] = left->tv_sec;
    terms[1] = right->tv_sec;
    nanoseconds = left->tv_nsec - right->tv_nsec;
    cplat_internal_clock_split_nanoseconds(nanoseconds, &terms[2], &nanoseconds);
    ret = cplat_internal_clock_sum_seconds(terms, 1U << 1U, 3U, &result.tv_sec);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    result.tv_nsec = nanoseconds;
    *span_out = result;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_compare(const cplat_utc_time *left, const cplat_utc_time *right,
                                                  int *order_out)
{
    int order;

    if (left == NULL || right == NULL || order_out == NULL || !cplat_internal_clock_utc_is_normalized(left) ||
        !cplat_internal_clock_utc_is_normalized(right))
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

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_equals(const cplat_utc_time *left, const cplat_utc_time *right,
                                                 bool *equal_out)
{
    bool equal;

    if (left == NULL || right == NULL || equal_out == NULL || !cplat_internal_clock_utc_is_normalized(left) ||
        !cplat_internal_clock_utc_is_normalized(right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    equal = left->tv_sec == right->tv_sec && left->tv_nsec == right->tv_nsec;
    *equal_out = equal;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_utc_time_format_rfc3339(const cplat_utc_time *value, const int fractional_digits,
                                                         char *buffer_out, const size_t buffer_size)
{
    static const int64_t earliest_rfc3339_seconds = INT64_C(-62135596800);
    static const int64_t latest_rfc3339_seconds_exclusive = INT64_C(253402300800);
    char formatted[CPLAT_UTC_TIME_RFC3339_TEXT_SIZE];
    char fractional[9];
    size_t position = 0U;
    size_t required_size;
    int year;
    int month;
    int day;
    int hour;
    int minute;
    int second;
    int ret;
    int i;

    if (value == NULL || buffer_out == NULL || !cplat_internal_clock_utc_is_normalized(value) ||
        fractional_digits < 0 || fractional_digits > 9)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (value->tv_sec < earliest_rfc3339_seconds || value->tv_sec >= latest_rfc3339_seconds_exclusive)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    ret = cplat_internal_clock_civil_from_seconds(value->tv_sec, &year, &month, &day, &hour, &minute, &second);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (year < 1 || year > 9999)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }

    required_size = (fractional_digits == 0 ? 20U : 21U + (size_t)fractional_digits) + 1U;
    if (buffer_size < required_size)
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    clock_utc_time_write_digits(formatted, &position, (unsigned int)year, 4U);
    formatted[position++] = '-';
    clock_utc_time_write_digits(formatted, &position, (unsigned int)month, 2U);
    formatted[position++] = '-';
    clock_utc_time_write_digits(formatted, &position, (unsigned int)day, 2U);
    formatted[position++] = 'T';
    clock_utc_time_write_digits(formatted, &position, (unsigned int)hour, 2U);
    formatted[position++] = ':';
    clock_utc_time_write_digits(formatted, &position, (unsigned int)minute, 2U);
    formatted[position++] = ':';
    clock_utc_time_write_digits(formatted, &position, (unsigned int)second, 2U);

    if (fractional_digits > 0)
    {
        uint64_t fractional_value = (uint64_t)value->tv_nsec;

        for (i = 8; i >= 0; i--)
        {
            fractional[i] = (char)('0' + (fractional_value % UINT64_C(10)));
            fractional_value /= UINT64_C(10);
        }

        formatted[position++] = '.';

        for (i = 0; i < fractional_digits; i++)
        {
            formatted[position++] = fractional[i];
        }
    }

    formatted[position++] = 'Z';
    formatted[position] = '\0';

    for (i = 0; i <= (int)position; i++)
    {
        buffer_out[i] = formatted[i];
    }

    return CPLAT_OK;
}

static int clock_utc_time_combine(const cplat_utc_time *value, const cplat_timespan *span, const int subtract,
                                  cplat_utc_time *value_out)
{
    int64_t terms[3];
    int64_t nanoseconds;
    int64_t seconds;
    unsigned int subtract_mask = 0U;
    cplat_utc_time result;
    int ret;

    if (value == NULL || span == NULL || value_out == NULL || !cplat_internal_clock_utc_is_normalized(value) ||
        !cplat_internal_clock_timespan_is_normalized(span) || cplat_timespan_is_infinity(*span))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    terms[0] = value->tv_sec;
    terms[1] = span->tv_sec;

    if (subtract != 0)
    {
        nanoseconds = value->tv_nsec - span->tv_nsec;
        subtract_mask = 1U << 1U;
    }
    else
    {
        nanoseconds = value->tv_nsec + span->tv_nsec;
    }

    cplat_internal_clock_split_nanoseconds(nanoseconds, &terms[2], &nanoseconds);
    ret = cplat_internal_clock_sum_seconds(terms, subtract_mask, 3U, &seconds);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    result.tv_sec = seconds;
    result.tv_nsec = nanoseconds;
    *value_out = result;

    return CPLAT_OK;
}

static void clock_utc_time_write_digits(char *buffer, size_t *position, unsigned int value, unsigned int width)
{
    unsigned int divisor = 1U;
    unsigned int i;

    for (i = 1U; i < width; i++)
    {
        divisor *= 10U;
    }

    for (i = 0U; i < width; i++)
    {
        buffer[*position] = (char)('0' + ((value / divisor) % 10U));
        *position += 1U;

        if (divisor > 1U)
        {
            divisor /= 10U;
        }
    }
}
