/**
 *******************************************************************************
 *  @file           deadline.c
 *  @brief          待機の期限の作成と、残り時間の計算を実装します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/deadline.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/timespan.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static_assert(sizeof(cplat_deadline) == 24, "cplat: deadline must be 24 bytes");
static_assert(_Alignof(cplat_deadline) == 8, "cplat: deadline must be 8-byte aligned");
static_assert(offsetof(cplat_deadline, monotonic) == 0, "cplat: deadline monotonic offset mismatch");
static_assert(offsetof(cplat_deadline, infinite) == 16, "cplat: deadline infinite offset mismatch");
static_assert(offsetof(cplat_deadline, no_wait) == 20, "cplat: deadline no_wait offset mismatch");

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT bool CPLAT_API cplat_timespan_is_valid_timeout(const cplat_timespan value)
{
    if (cplat_timespan_is_infinity(value))
    {
        return true;
    }

    return value.tv_sec >= 0 && value.tv_nsec >= 0 && value.tv_nsec <= INT64_C(999999999);
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_timespan_to_wait_milliseconds(const cplat_timespan *span, int32_t *wait_ms_out)
{
    int64_t milliseconds;
    int64_t fraction_ms;

    if (span == NULL || wait_ms_out == NULL || !cplat_timespan_is_valid_timeout(*span))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* poll/WSAPoll と IOCP は整数ミリ秒単位で待ち時間を受け取る。端数を切り上げ、要求時間より早い期限切れを防ぐ。 */
    /* see: https://man7.org/linux/man-pages/man2/poll.2.html */
    /* see: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsapoll */
    /* see: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus */
    if (cplat_timespan_is_infinity(*span))
    {
        *wait_ms_out = -1;
        return CPLAT_OK;
    }

    if (span->tv_sec > (int64_t)(INT32_MAX / 1000))
    {
        *wait_ms_out = INT32_MAX;
        return CPLAT_OK;
    }

    milliseconds = span->tv_sec * INT64_C(1000);
    fraction_ms = (span->tv_nsec + INT64_C(999999)) / INT64_C(1000000);
    milliseconds += fraction_ms;
    if (milliseconds > (int64_t)INT32_MAX)
    {
        milliseconds = (int64_t)INT32_MAX;
    }

    /* 直前で INT32_MAX 以下に制限し、tv_sec と tv_nsec が 0 以上のため、int32_t へ変換できる。 */
    *wait_ms_out = (int32_t)milliseconds;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_deadline_from_timespan(const cplat_timespan *timeout, cplat_deadline *deadline_out)
{
    cplat_deadline value;
    cplat_monotonic_time now;
    int result;

    if (timeout == NULL || deadline_out == NULL || !cplat_timespan_is_valid_timeout(*timeout))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    value.monotonic.tv_sec = 0;
    value.monotonic.tv_nsec = 0;
    value.infinite = 0;
    value.no_wait = 0;

    if (cplat_timespan_is_infinity(*timeout))
    {
        value.infinite = 1;
        *deadline_out = value;
        return CPLAT_OK;
    }

    if (cplat_timespan_is_zero(*timeout))
    {
        /* 時間幅 0 は作成の時点で期限切れのため、時計を読まない。 */
        value.no_wait = 1;
        *deadline_out = value;
        return CPLAT_OK;
    }

    result = cplat_monotonic_time_now(&now);
    if (result != CPLAT_OK)
    {
        return result;
    }

    result = cplat_monotonic_time_add_timespan(&now, timeout, &value.monotonic);
    if (result != CPLAT_OK)
    {
        return result;
    }

    *deadline_out = value;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_deadline_remaining(const cplat_deadline *deadline, cplat_timespan *remaining_out)
{
    cplat_monotonic_time now;
    int order;
    int result;

    if (deadline == NULL || remaining_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite != 0)
    {
        *remaining_out = cplat_timespan_infinity();
        return CPLAT_OK;
    }

    if (deadline->no_wait != 0)
    {
        *remaining_out = cplat_timespan_zero();
        return CPLAT_OK;
    }

    result = cplat_monotonic_time_now(&now);
    if (result != CPLAT_OK)
    {
        return result;
    }

    result = cplat_monotonic_time_compare(&now, &deadline->monotonic, &order);
    if (result != CPLAT_OK)
    {
        return result;
    }

    if (order >= 0)
    {
        *remaining_out = cplat_timespan_zero();
        return CPLAT_OK;
    }

    /* compare で now < deadline を確認済みなので、この差分は有限かつ正です。 */
    return cplat_monotonic_time_difference(&deadline->monotonic, &now, remaining_out);
}

/* Doxygen コメントは、宣言に記載 */

CPLAT_EXPORT int CPLAT_API cplat_deadline_remaining_wait_milliseconds(const cplat_deadline *deadline,
                                                                      int32_t *wait_ms_out)
{
    cplat_timespan remaining;
    int result;

    if (deadline == NULL || wait_ms_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_deadline_remaining(deadline, &remaining);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return cplat_timespan_to_wait_milliseconds(&remaining, wait_ms_out);
}
