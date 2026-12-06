/**
 *******************************************************************************
 *  @file           wait_deadline.h
 *  @brief          待機 API が共有する単調期限の変換処理を定義します。
 *******************************************************************************
 */

#ifndef CPLAT_BASE_WAIT_DEADLINE_INTERNAL_H
#define CPLAT_BASE_WAIT_DEADLINE_INTERNAL_H

#include <stdint.h>
#include <stddef.h>

#include <cplat/base/result.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/timespan.h>

/** 待機 API 内部で使う、無期限または有限の単調期限です。 */
typedef struct cplat_internal_wait_deadline
{
    cplat_monotonic_time monotonic; /**< 有限待機の期限。無期限では参照しません。 */
    int infinite;                   /**< 無期限の場合は 1、それ以外は 0。 */
    int no_wait;                    /**< 即時確認の場合は 1、それ以外は 0。 */
} cplat_internal_wait_deadline;

/**
 *  @brief          待機時間の表現が有効か検査します。
 *  @param[in]      timeout  無期限または 0 以上の正規化済み時間幅。
 *  @return         有効なら @ref CPLAT_OK 、それ以外は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
 */
static inline int cplat_internal_wait_timeout_validate(const cplat_timespan timeout)
{
    if (cplat_timespan_is_infinity(timeout))
    {
        return CPLAT_OK;
    }

    if (timeout.tv_sec < 0 || timeout.tv_nsec < 0 || timeout.tv_nsec > INT64_C(999999999))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return CPLAT_OK;
}

/**
 *  @brief          待機時間から単調期限を作ります。
 *  @param[in]      timeout  無期限または 0 以上の正規化済み時間幅。
 *  @param[out]     deadline_out  作成した期限の格納先。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、
 *                  または時計取得の結果コードを返します。
 */
static inline int cplat_internal_wait_deadline_initialize(const cplat_timespan timeout,
                                                          cplat_internal_wait_deadline *deadline_out)
{
    cplat_internal_wait_deadline value;
    int result;

    if (deadline_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (cplat_timespan_is_infinity(timeout))
    {
        value.infinite = 1;
        value.no_wait = 0;
        value.monotonic.tv_sec = 0;
        value.monotonic.tv_nsec = 0;
        *deadline_out = value;
        return CPLAT_OK;
    }

    if (cplat_internal_wait_timeout_validate(timeout) != CPLAT_OK)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (cplat_timespan_is_zero(timeout))
    {
        value.infinite = 0;
        value.no_wait = 1;
        value.monotonic.tv_sec = 0;
        value.monotonic.tv_nsec = 0;
        *deadline_out = value;
        return CPLAT_OK;
    }

    result = cplat_monotonic_time_now(&value.monotonic);
    if (result != CPLAT_OK)
    {
        return result;
    }

    {
        cplat_monotonic_time end;
        result = cplat_monotonic_time_add_timespan(&value.monotonic, &timeout, &end);
        if (result != CPLAT_OK)
        {
            return result;
        }

        value.monotonic = end;
    }

    value.infinite = 0;
    value.no_wait = 0;
    *deadline_out = value;

    return CPLAT_OK;
}

/**
 *  @brief          単調期限までの正確な残り時間を取得します。
 *  @param[in]      deadline  単調期限。
 *  @param[out]     remaining_out  残り時間。期限到達時はゼロです。
 *  @param[out]     expired_out  期限到達済みなら 1、それ以外は 0。
 *  @return         @ref CPLAT_OK または時計取得・差分計算の結果コードを返します。
 */
static inline int cplat_internal_wait_deadline_remaining(const cplat_internal_wait_deadline *deadline,
                                                         cplat_timespan *remaining_out, int *expired_out)
{
    cplat_monotonic_time now;
    int order;
    int result;

    if (deadline == NULL || remaining_out == NULL || expired_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite != 0)
    {
        *remaining_out = cplat_timespan_infinity();
        *expired_out = 0;
        return CPLAT_OK;
    }

    if (deadline->no_wait != 0)
    {
        *remaining_out = cplat_timespan_zero();
        *expired_out = 1;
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
        *expired_out = 1;
        return CPLAT_OK;
    }

    /* compare で now < deadline を確認済みなので、この差分は有限かつ正です。 */
    result = cplat_monotonic_time_difference(&deadline->monotonic, &now, remaining_out);
    if (result == CPLAT_OK)
    {
        *expired_out = 0;
    }

    return result;
}

/**
 *  @brief          単調期限までの残り時間を OS のミリ秒単位へ切り上げます。
 *  @param[in]      deadline  期限。無期限の場合は上限値を返します。
 *  @param[in]      maximum_ms  OS へ 1 回で渡せる最大の有限ミリ秒値。
 *  @param[out]     milliseconds_out  切り上げた残り時間。上限を超える場合は @p maximum_ms 。
 *  @param[out]     expired_out  期限到達済みなら 1、それ以外は 0。
 *  @return         @ref CPLAT_OK または時計取得・差分計算の結果コードを返します。
 */
static inline int cplat_internal_wait_deadline_remaining_ms(const cplat_internal_wait_deadline *deadline,
                                                            const uint32_t maximum_ms, uint32_t *milliseconds_out,
                                                            int *expired_out)
{
    cplat_timespan remaining;
    int expired;
    int result;
    uint64_t milliseconds;

    if (deadline == NULL || milliseconds_out == NULL || expired_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_internal_wait_deadline_remaining(deadline, &remaining, &expired);
    if (result != CPLAT_OK)
    {
        return result;
    }

    if (deadline->infinite != 0)
    {
        *milliseconds_out = maximum_ms;
        *expired_out = 0;
        return CPLAT_OK;
    }

    if (expired != 0)
    {
        *milliseconds_out = 0U;
        *expired_out = 1;
        return CPLAT_OK;
    }

    if ((uint64_t)remaining.tv_sec > (uint64_t)maximum_ms / UINT64_C(1000))
    {
        milliseconds = maximum_ms;
    }
    else
    {
        milliseconds = (uint64_t)remaining.tv_sec * UINT64_C(1000);
        milliseconds += ((uint64_t)remaining.tv_nsec + UINT64_C(999999)) / UINT64_C(1000000);
        if (milliseconds > maximum_ms)
        {
            milliseconds = maximum_ms;
        }
    }

    *milliseconds_out = (uint32_t)milliseconds;
    *expired_out = 0;

    return CPLAT_OK;
}

#endif /* CPLAT_BASE_WAIT_DEADLINE_INTERNAL_H */
