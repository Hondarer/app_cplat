/**
 *******************************************************************************
 *  @file           monotonic_time.c
 *  @brief          単調時刻の取得と演算を実装します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/timespan.h>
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

static_assert(sizeof(cplat_monotonic_time) == 16, "cplat: monotonic time must be 16 bytes");
static_assert(_Alignof(cplat_monotonic_time) == 8, "cplat: monotonic time must be 8-byte aligned");
static_assert(offsetof(cplat_monotonic_time, tv_sec) == 0, "cplat: monotonic seconds offset mismatch");
static_assert(offsetof(cplat_monotonic_time, tv_nsec) == 8, "cplat: monotonic nanoseconds offset mismatch");

#if defined(PLATFORM_LINUX)
static_assert(sizeof(cplat_monotonic_time) == sizeof(struct timespec),
              "cplat: monotonic time must match native timespec size on Linux x86-64");
static_assert(_Alignof(cplat_monotonic_time) == _Alignof(struct timespec),
              "cplat: monotonic time must match native timespec alignment on Linux x86-64");
static_assert(offsetof(cplat_monotonic_time, tv_sec) == offsetof(struct timespec, tv_sec),
              "cplat: monotonic seconds must match native timespec offset");
static_assert(offsetof(cplat_monotonic_time, tv_nsec) == offsetof(struct timespec, tv_nsec),
              "cplat: monotonic nanoseconds must match native timespec offset");
#endif /* PLATFORM_LINUX */

static int clock_monotonic_time_combine(const cplat_monotonic_time *value, const cplat_timespan *span,
                                        const int subtract, cplat_monotonic_time *value_out);

static int clock_monotonic_time_combine(const cplat_monotonic_time *value, const cplat_timespan *span,
                                        const int subtract, cplat_monotonic_time *value_out)
{
    int64_t terms[3];
    int64_t nanoseconds;
    int64_t seconds;
    unsigned int subtract_mask = 0U;
    cplat_monotonic_time result;
    int ret;

    if (value == NULL || span == NULL || value_out == NULL ||
        !cplat_internal_clock_monotonic_is_normalized(value) ||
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

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_from_parts(const int64_t seconds, const int64_t nanoseconds,
                                                           cplat_monotonic_time *value_out)
{
    int64_t carry;
    int64_t normalized_nanoseconds;
    int64_t terms[2];
    cplat_monotonic_time result;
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

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_normalize(const cplat_monotonic_time *value,
                                                          cplat_monotonic_time *value_out)
{
    if (value == NULL || value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
    return cplat_monotonic_time_from_parts(value->tv_sec, value->tv_nsec, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_now(cplat_monotonic_time *value_out)
{
    cplat_monotonic_time result;

    if (value_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
#if defined(PLATFORM_LINUX)
    struct timespec native;

    if (clock_gettime(CLOCK_MONOTONIC, &native) != 0)
    {
        return cplat_internal_error_report_errno(NULL, errno);
    }
    if (native.tv_sec < 0 || native.tv_nsec < 0 || native.tv_nsec >= CLOCK_TIME_NANOSECONDS_PER_SECOND)
    {
        return CPLAT_ERR_OUT_OF_RANGE;
    }
    result.tv_sec = (int64_t)native.tv_sec;
    result.tv_nsec = (int64_t)native.tv_nsec;
#elif defined(PLATFORM_WINDOWS)
    typedef VOID(WINAPI *clock_query_unbiased_interrupt_time_precise_fn)(PULONGLONG);
    HMODULE realtime_api = LoadLibraryW(L"api-ms-win-core-realtime-l1-1-1.dll");
    FARPROC symbol;
    clock_query_unbiased_interrupt_time_precise_fn query_time;
    ULONGLONG ticks = 0U;

    /* Windows 10 / Windows Server 2016 以降の休止を除く高精度時計を動的に確認する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttimeprecise
     */
    if (realtime_api == NULL)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }
    symbol = GetProcAddress(realtime_api, "QueryUnbiasedInterruptTimePrecise");
    if (symbol == NULL)
    {
        (void)FreeLibrary(realtime_api);
        return CPLAT_ERR_UNSUPPORTED;
    }
    query_time = (clock_query_unbiased_interrupt_time_precise_fn)(void *)symbol;
    query_time(&ticks);
    result.tv_sec = (int64_t)(ticks / UINT64_C(10000000));
    result.tv_nsec = (int64_t)((ticks % UINT64_C(10000000)) * UINT64_C(100));
    (void)FreeLibrary(realtime_api);
#else
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */

    *value_out = result;
    return CPLAT_OK;
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_add_timespan(const cplat_monotonic_time *value,
                                                             const cplat_timespan *span,
                                                             cplat_monotonic_time *value_out)
{
    return clock_monotonic_time_combine(value, span, 0, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_subtract_timespan(const cplat_monotonic_time *value,
                                                                  const cplat_timespan *span,
                                                                  cplat_monotonic_time *value_out)
{
    return clock_monotonic_time_combine(value, span, 1, value_out);
}

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_difference(const cplat_monotonic_time *left,
                                                           const cplat_monotonic_time *right,
                                                           cplat_timespan *span_out)
{
    int64_t terms[3];
    int64_t nanoseconds;
    cplat_timespan result;
    int ret;

    if (left == NULL || right == NULL || span_out == NULL ||
        !cplat_internal_clock_monotonic_is_normalized(left) ||
        !cplat_internal_clock_monotonic_is_normalized(right))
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

/* Doxygen コメントは、ヘッダーに記載 */

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_compare(const cplat_monotonic_time *left,
                                                        const cplat_monotonic_time *right, int *order_out)
{
    int order;

    if (left == NULL || right == NULL || order_out == NULL ||
        !cplat_internal_clock_monotonic_is_normalized(left) ||
        !cplat_internal_clock_monotonic_is_normalized(right))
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

CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_equals(const cplat_monotonic_time *left,
                                                       const cplat_monotonic_time *right, bool *equal_out)
{
    bool equal;

    if (left == NULL || right == NULL || equal_out == NULL ||
        !cplat_internal_clock_monotonic_is_normalized(left) ||
        !cplat_internal_clock_monotonic_is_normalized(right))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    equal = left->tv_sec == right->tv_sec && left->tv_nsec == right->tv_nsec;
    *equal_out = equal;
    return CPLAT_OK;
}
