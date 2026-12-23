/**
 *******************************************************************************
 *  @file           utc_time.h
 *  @brief          UTC 時刻型、演算および RFC 3339 整形 API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/30
 *  @version        1.0.0
 *
 *  Unix/POSIX epoch からの秒とナノ秒で UTC 時刻を表します。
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

#ifndef CPLAT_CLOCK_UTC_TIME_H
#define CPLAT_CLOCK_UTC_TIME_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/cplat_export.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @ingroup CPLAT_CLOCK */
/** @{ */

/**
 *  @brief          @ref cplat_utc_time_format_rfc3339 の出力先の配列を宣言するための推奨の容量 [byte] (終端 NUL を含む) です。
 *
 *  小数秒 9 桁の変換結果に必要な最大 31 [byte] (終端 NUL を含む) を 8 [byte] 単位に切り上げた値です。\n
 *  構造体のメンバーにした場合に、後ろに続くメンバーの前に詰め物を作らず、構造体の配置を読みやすく保つためです。
 */
#define CPLAT_UTC_TIME_RFC3339_TEXT_SIZE 32U

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          UTC 時刻を表します。
     *
     *  `tv_sec` は Unix/POSIX epoch からの秒で、負値を許可します。
     *  有限値の `tv_nsec` は 0〜999,999,999 です。
     */
    typedef struct cplat_utc_time
    {
        int64_t tv_sec;  /**< Unix/POSIX epoch からの秒部です。 */
        int64_t tv_nsec; /**< ナノ秒部です。0〜999,999,999 です。 */
    } cplat_utc_time;

    /**
     *  @brief          秒とナノ秒から UTC 時刻を構築します。
     *  @param[in]      seconds Unix/POSIX epoch からの秒部です。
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
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_from_parts(int64_t seconds, int64_t nanoseconds,
                                                         cplat_utc_time *value_out);

    /**
     *  @brief          UTC 時刻を正規化します。
     *  @param[in]      value 正規化する値です。NULL は許可しません。
     *  @param[out]     value_out 正規化結果です。value と同一でも構いません。
     *  @retval         CPLAT_OK 正規化に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力または出力が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_normalize(const cplat_utc_time *value, cplat_utc_time *value_out);

    /**
     *  @brief          現在の UTC 時刻を取得します。
     *  @param[out]     value_out 取得結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         OS エラー OS の取得失敗を共通結果コードで返します。
     *
     *  時刻同期の補正を受ける実時刻を取得します。秒単位のうるう秒は表現しません。
     *  値の細かさは OS とハードウェアに依存します。Windows では、OS の時計の刻み (約 15.6 [ms]) に左右されず、1 [us] より細かい時刻を返します。
     *  失敗時は出力先を変更しません。
     *
     *  @see https://man7.org/linux/man-pages/man2/clock_gettime.2.html
     *  @see https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemtimepreciseasfiletime
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_now(cplat_utc_time *value_out);

    /**
     *  @brief          UTC 時刻へ有限時間幅を加算します。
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
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_add_timespan(const cplat_utc_time *value, const cplat_timespan *span,
                                                           cplat_utc_time *value_out);

    /**
     *  @brief          UTC 時刻から有限時間幅を減算します。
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
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_subtract_timespan(const cplat_utc_time *value, const cplat_timespan *span,
                                                                cplat_utc_time *value_out);

    /**
     *  @brief          2 つの UTC 時刻間の時間幅を求めます。
     *  @param[in]      left 終点です。NULL は許可しません。
     *  @param[in]      right 起点です。NULL は許可しません。
     *  @param[out]     span_out POSIX 秒尺度の left - right です。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターまたは不正表現です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 差を表現できません。
     *
     *  うるう秒を含む厳密な SI 経過時間ではありません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_difference(const cplat_utc_time *left, const cplat_utc_time *right,
                                                         cplat_timespan *span_out);

    /**
     *  @brief          2 つの UTC 時刻を順序比較します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     order_out left の順序です。-1、0、1 のいずれかを格納します。
     *  @retval         CPLAT_OK 比較に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターまたは不正表現です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_compare(const cplat_utc_time *left, const cplat_utc_time *right,
                                                      int *order_out);

    /**
     *  @brief          2 つの UTC 時刻が等しいか判定します。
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
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_equals(const cplat_utc_time *left, const cplat_utc_time *right,
                                                     bool *equal_out);

    /**
     *  @brief          UTC 時刻を RFC 3339 文字列へ整形します。
     *  @param[in]      value 正規形の UTC 時刻です。NULL は許可しません。
     *  @param[in]      fractional_digits 小数秒の桁数です。0〜9 を指定します。
     *  @param[out]     buffer_out null 終端文字列の格納先です。NULL は許可しません。
     *                  配列は @ref CPLAT_UTC_TIME_RFC3339_TEXT_SIZE で宣言することを推奨します。
     *  @param[in]      buffer_size buffer_out のサイズ [byte] です。終端 NUL を含めて、
     *                  小数秒 0 桁で 21 以上、1〜9 桁で 22 に桁数を加えた値以上が必要です (9 桁で 31)。
     *                  確保には @ref CPLAT_UTC_TIME_RFC3339_TEXT_SIZE を推奨します。
     *  @retval         CPLAT_OK 整形に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正時刻、または桁数が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 年を 0001〜9999 で表現できません。
     *  @retval         CPLAT_ERR_BUFFER_TOO_SMALL バッファーが不足しています。
     *
     *  小数秒の下位桁は切り捨てます。成功時に null 終端します。
     *  失敗時はバッファーを変更しません。
     *
     *  @see https://www.rfc-editor.org/rfc/rfc3339#section-5.6
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_utc_time_format_rfc3339(const cplat_utc_time *value, int fractional_digits,
                                                             char *buffer_out, size_t buffer_size);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CLOCK_UTC_TIME_H */
