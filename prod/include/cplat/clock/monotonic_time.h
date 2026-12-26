/**
 *******************************************************************************
 *  @file           monotonic_time.h
 *  @brief          単調時刻型と同型演算 API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/30
 *  @version        1.0.0
 *
 *  同一 OS 起動内で経過時間と期限を扱う単調時刻を提供します。
 *
 *  @par            スレッド セーフ
 *  関数は内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

#ifndef CPLAT_CLOCK_MONOTONIC_TIME_H
#define CPLAT_CLOCK_MONOTONIC_TIME_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/cplat_export.h>
#include <stdbool.h>
#include <stdint.h>

/** @ingroup CPLAT_CLOCK */
/** @{ */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          同一 OS 起動内の単調時刻を表します。
     *
     *  ナノ秒は 0〜999,999,999 の正規形です。秒は負値を含む int64_t 範囲です。
     *  UTC や別の OS 起動の値と置き換えてはなりません。
     */
    typedef struct cplat_monotonic_time
    {
        int64_t tv_sec;  /**< OS 起動後の秒部です。 */
        int64_t tv_nsec; /**< ナノ秒部です。0〜999,999,999 です。 */
    } cplat_monotonic_time;

    /**
     *  @brief          秒とナノ秒から単調時刻を構築します。
     *  @param[in]      seconds 秒部です。
     *  @param[in]      nanoseconds ナノ秒部です。
     *  @param[out]     value_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 正規化した秒部を表現できません。
     *
     *  秒とナノ秒を合成して正規化します。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_from_parts(int64_t seconds, int64_t nanoseconds,
                                                               cplat_monotonic_time *value_out);

    /**
     *  @brief          単調時刻を正規化します。
     *  @param[in]      value 正規化する値です。NULL は許可しません。
     *  @param[out]     value_out 正規化結果です。value と同一でも構いません。
     *  @retval         CPLAT_OK 正規化に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力または出力が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 正規化した秒部を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_normalize(const cplat_monotonic_time *value,
                                                              cplat_monotonic_time *value_out);

    /**
     *  @brief          現在の単調時刻を取得します。
     *  @param[out]     value_out 取得結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         OS エラー OS の取得失敗を共通結果コードで返します。
     *
     *  通常のスレッド待機中は進み、OS が休止として時計を止めた時間を含めない単調時刻を提供します。\n
     *  時計を止めない休止では、休止の時間も経過に含まれます。どちらになるかは、機器、OS、休止の方式によります。
     *  本関数から見分けることはできません。\n
     *  値の分解能は OS とハードウェアに依存します。失敗時は出力先を変更しません。
     *
     *  @see https://man7.org/linux/man-pages/man2/clock_gettime.2.html
     *  @see https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttimeprecise
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_now(cplat_monotonic_time *value_out);

    /**
     *  @brief          単調時刻へ有限時間幅を加算します。
     *  @param[in]      value 加算元です。NULL は許可しません。
     *  @param[in]      span 有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out 和です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_add_timespan(const cplat_monotonic_time *value,
                                                                 const cplat_timespan *span,
                                                                 cplat_monotonic_time *value_out);

    /**
     *  @brief          単調時刻から有限時間幅を減算します。
     *  @param[in]      value 被減算値です。NULL は許可しません。
     *  @param[in]      span 有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out 差です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_subtract_timespan(const cplat_monotonic_time *value,
                                                                      const cplat_timespan *span,
                                                                      cplat_monotonic_time *value_out);

    /**
     *  @brief          2 つの単調時刻間の時間幅を求めます。
     *  @param[in]      left 終点です。NULL は許可しません。
     *  @param[in]      right 起点です。NULL は許可しません。
     *  @param[out]     span_out left - right です。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターまたは不正表現です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 差を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_difference(const cplat_monotonic_time *left,
                                                               const cplat_monotonic_time *right,
                                                               cplat_timespan *span_out);

    /**
     *  @brief          2 つの単調時刻を順序比較します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     order_out left の順序です。-1、0、1 のいずれかを格納します。
     *  @retval         CPLAT_OK 比較に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターまたは不正表現です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_compare(const cplat_monotonic_time *left,
                                                            const cplat_monotonic_time *right, int *order_out);

    /**
     *  @brief          2 つの単調時刻が等しいか判定します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     equal_out 等しい場合に true を格納します。
     *  @retval         CPLAT_OK 判定に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターまたは不正表現です。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_monotonic_time_equals(const cplat_monotonic_time *left,
                                                           const cplat_monotonic_time *right, bool *equal_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CLOCK_MONOTONIC_TIME_H */
