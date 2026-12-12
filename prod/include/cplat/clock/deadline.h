/**
 *******************************************************************************
 *  @file           deadline.h
 *  @brief          待機の期限を表す型と、期限を計算する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/08
 *  @version        1.0.0
 *
 *  時間幅から単調時刻の期限を求め、期限までの残り時間と、OS の待機に渡すミリ秒を計算します。
 *  無期限の期限と、時間幅 0 から作る待たない期限も表します。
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

#ifndef CPLAT_CLOCK_DEADLINE_H
#define CPLAT_CLOCK_DEADLINE_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/monotonic_time.h>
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
     *  @brief          待機の期限を表します。
     *
     *  無期限、時間幅 0 から作った待たない期限、単調時刻の有限の期限のいずれかを表します。
     *  値は @ref cplat_deadline_from_timespan で作ります。
     *  待たない期限は作成の時点で期限切れで、残り時間の計算でも時計を読みません。
     */
    typedef struct cplat_deadline
    {
        cplat_monotonic_time monotonic; /**< 有限の期限の単調時刻です。無期限と、待たない期限では参照しません。 */
        int32_t infinite;               /**< 無期限なら 1、それ以外は 0 です。 */
        int32_t no_wait;                /**< 待たない期限 (時間幅 0) なら 1、それ以外は 0 です。時計を読みません。 */
    } cplat_deadline;

    /**
     *  @brief          時間幅が待機の時間として有効な場合に true を返します。
     *  @param[in]      value 判定する時間幅です。
     *  @return          無期限、または `tv_sec` が 0 以上で `tv_nsec` が 0 以上 999,999,999 以下の場合は true です。
     *
     *  @par            スレッド セーフ
     *  値渡しで判定し、共有状態を変更しません。
     */
    CPLAT_EXPORT bool CPLAT_API cplat_timespan_is_valid_timeout(cplat_timespan value);

    /**
     *  @brief          待機の時間幅を、OS の待機に渡すミリ秒へ変換します。
     *  @param[in]      span 無期限、または 0 以上の正規形の時間幅です。NULL は許可しません。
     *  @param[out]     wait_ms_out 待機のミリ秒です。NULL は許可しません。
     *  @retval         CPLAT_OK 変換に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターが NULL か、時間幅が待機の時間として不正です。
     *
     *  無期限は -1 に変換します。有限の時間幅は、ミリ秒未満の端数を切り上げ、`INT32_MAX` で飽和させます。
     *  このため、0 より大きい時間幅の結果は 1 以上です。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_to_wait_milliseconds(const cplat_timespan *span, int32_t *wait_ms_out);

    /**
     *  @brief          待機の時間幅から期限を作ります。
     *  @param[in]      timeout 無期限、または 0 以上の正規形の時間幅です。NULL は許可しません。
     *  @param[out]     deadline_out 作った期限です。NULL は許可しません。
     *  @retval         CPLAT_OK 作成に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターが NULL か、時間幅が待機の時間として不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 期限の単調時刻を表現できません。
     *  @retval         その他 @ref cplat_monotonic_time_now の結果コードです。
     *
     *  無期限からは無期限の期限を作ります。時間幅 0 からは、時計を読まずに待たない期限を作ります。
     *  正の時間幅からは、現在の単調時刻に時間幅を加えた期限を作ります。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_deadline_from_timespan(const cplat_timespan *timeout,
                                                            cplat_deadline *deadline_out);

    /**
     *  @brief          期限までの残り時間を求めます。
     *  @param[in]      deadline 期限です。NULL は許可しません。
     *  @param[out]     remaining_out 残り時間です。NULL は許可しません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターが NULL か、期限の単調時刻が不正です。
     *  @retval         その他 @ref cplat_monotonic_time_now または単調時刻の演算の結果コードです。
     *
     *  無期限の期限には無期限を返します。待たない期限には、時計を読まずに 0 を返します。
     *  そのほかの有限の期限には期限までの残り時間を返し、期限を過ぎていれば 0 を返します。
     *  結果が 0 であることは、期限切れと同じです。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_deadline_remaining(const cplat_deadline *deadline, cplat_timespan *remaining_out);

    /**
     *  @brief          期限までの残り時間を、OS の待機に渡すミリ秒で求めます。
     *  @param[in]      deadline 期限です。NULL は許可しません。
     *  @param[out]     wait_ms_out 待機のミリ秒です。NULL は許可しません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターが NULL か、期限の単調時刻が不正です。
     *  @retval         その他 @ref cplat_monotonic_time_now または単調時刻の演算の結果コードです。
     *
     *  @ref cplat_deadline_remaining の結果を @ref cplat_timespan_to_wait_milliseconds で変換します。
     *  無期限の期限には -1、待たない期限と期限切れには 0、期限の前には 1 以上 `INT32_MAX` 以下を返します。
     *  結果が 0 であることは、期限切れと同じです。
     *  `INT32_MAX` より小さい上限が要る場合は、結果を上限と比べ、小さいほうを使ってください。
     *  -1 は上限を超えるものとして扱います。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_deadline_remaining_wait_milliseconds(const cplat_deadline *deadline,
                                                                          int32_t *wait_ms_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CLOCK_DEADLINE_H */
