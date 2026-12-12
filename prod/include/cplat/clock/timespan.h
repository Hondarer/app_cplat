/**
 *******************************************************************************
 *  @file           timespan.h
 *  @brief          有限時間幅と無期限を表す型および演算 API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/30
 *  @version        1.0.0
 *
 *  秒とナノ秒で時間幅を表し、構築、正規化、整数単位への変換、演算を提供します。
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

#ifndef CPLAT_CLOCK_TIMESPAN_H
#define CPLAT_CLOCK_TIMESPAN_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>

/** @ingroup CPLAT_CLOCK */
/** @{ */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          有限時間幅または無期限を表します。
     *
     *  有限値は `tv_nsec` が 0 以上 999,999,999 以下の正規形で保持します。
     *  無期限は `tv_sec == 0` かつ `tv_nsec == -1` で表します。
     */
    typedef struct cplat_timespan
    {
        int64_t tv_sec;  /**< 時間幅の秒部です。 */
        int64_t tv_nsec; /**< 時間幅のナノ秒部です。有限値では 0〜999,999,999 です。 */
    } cplat_timespan;

    /**
     *  @brief          設定の時間項目が、何を指定しているかを表します。
     *
     *  ゼロ初期化した値は @ref CPLAT_TIMESPAN_CONTROL_DEFAULT になります。
     *  どの値を受理するかは、この型を使う設定項目ごとに定めます。
     */
    typedef enum cplat_timespan_control
    {
        CPLAT_TIMESPAN_CONTROL_DEFAULT = 0, /**< 利用先が定める既定値を使用します。 */
        CPLAT_TIMESPAN_CONTROL_VALUE = 1,   /**< `cplat_timespan_setting.value` の時間幅を使用します。 */
        CPLAT_TIMESPAN_CONTROL_DISABLED = 2 /**< 機能を無効にします。無効の意味を持つ項目だけが受理します。 */
    } cplat_timespan_control;
    static_assert(sizeof(cplat_timespan_control) == sizeof(int), "cplat_timespan_control must be int-sized");

    /**
     *  @brief          設定の時間項目を、制御種別と時間幅の組で表します。
     *
     *  `control` が @ref CPLAT_TIMESPAN_CONTROL_VALUE の場合だけ `value` を使用します。
     *  ほかの制御種別では `value` を参照しません。
     *  ゼロ初期化した値は「既定値を使用」を表し、時間幅 0 の指定とは区別します。
     *  時間幅 0 や特別な数値に、既定値や無効の意味を持たせないでください。
     */
    typedef struct cplat_timespan_setting
    {
        cplat_timespan value;           /**< 時間幅です。`control` が VALUE の場合だけ使用します。 */
        cplat_timespan_control control; /**< 制御種別です。 */
        uint32_t _pad;                  /**< 8 [byte] アラインメント用の明示パディングです。値は参照しません。 */
    } cplat_timespan_setting;

    /**
     *  @brief          ゼロ時間幅を返します。
     *  @return          `tv_sec == 0` かつ `tv_nsec == 0` の値です。
     *
     *  @par            スレッド セーフ
     *  内部共有状態を使わず、並行して呼び出せます。
     */
    CPLAT_EXPORT cplat_timespan CPLAT_API cplat_timespan_zero(void);

    /**
     *  @brief          無期限を返します。
     *  @return          無期限の予約表現 (`tv_sec == 0`、`tv_nsec == -1`) です。
     *
     *  @par            スレッド セーフ
     *  内部共有状態を使わず、並行して呼び出せます。
     */
    CPLAT_EXPORT cplat_timespan CPLAT_API cplat_timespan_infinity(void);

    /**
     *  @brief          正確にゼロを表す場合に true を返します。
     *  @param[in]      value 判定する値です。
     *  @return          `tv_sec == 0` かつ `tv_nsec == 0` の場合は true です。
     *
     *  @par            スレッド セーフ
     *  値渡しで判定し、共有状態を変更しません。
     */
    CPLAT_EXPORT bool CPLAT_API cplat_timespan_is_zero(cplat_timespan value);

    /**
     *  @brief          無期限の予約表現を持つ場合に true を返します。
     *  @param[in]      value 判定する値です。
     *  @return          `tv_sec == 0` かつ `tv_nsec == -1` の場合は true です。
     *
     *  @par            スレッド セーフ
     *  値渡しで判定し、共有状態を変更しません。
     */
    CPLAT_EXPORT bool CPLAT_API cplat_timespan_is_infinity(cplat_timespan value);

    /**
     *  @brief          秒とナノ秒から有限時間幅を構築します。
     *  @param[in]      seconds 秒部です。
     *  @param[in]      nanoseconds ナノ秒部です。秒部との合成後に正規化します。
     *  @param[out]     value_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 正規化した結果を表現できません。
     *
     *  入力を数値として扱います。たとえば (0, -1) は有限の -1 ナノ秒です。
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_from_parts(int64_t seconds, int64_t nanoseconds,
                                                         cplat_timespan *value_out);

    /**
     *  @brief          時間幅を正規化します。
     *  @param[in]      value 正規化する値です。NULL は許可しません。
     *  @param[out]     value_out 正規化結果です。value と同一でも構いません。
     *  @retval         CPLAT_OK 正規化に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力または出力が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  既存値の無期限表現は維持します。それ以外は有限値として正規化します。
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_normalize(const cplat_timespan *value, cplat_timespan *value_out);

    /**
     *  @brief          整数ナノ秒から時間幅を構築します。
     *  @param[in]      value ナノ秒数です。
     *  @param[out]     span_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_from_nanoseconds(int64_t value, cplat_timespan *span_out);

    /**
     *  @brief          時間幅を整数ナノ秒へ変換します。
     *  @param[in]      span 正規形の有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out ナノ秒数です。NULL は許可しません。
     *  @retval         CPLAT_OK 変換に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を int64_t で表現できません。
     *
     *  ナノ秒未満の端数はありません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_to_nanoseconds(const cplat_timespan *span, int64_t *value_out);

    /**
     *  @brief          整数マイクロ秒から時間幅を構築します。
     *  @param[in]      value マイクロ秒数です。
     *  @param[out]     span_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_from_microseconds(int64_t value, cplat_timespan *span_out);

    /**
     *  @brief          時間幅を整数マイクロ秒へ変換します。
     *  @param[in]      span 正規形の有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out マイクロ秒数です。NULL は許可しません。
     *  @retval         CPLAT_OK 変換に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を int64_t で表現できません。
     *
     *  マイクロ秒未満は 0 方向へ切り捨てます。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_to_microseconds(const cplat_timespan *span, int64_t *value_out);

    /**
     *  @brief          整数ミリ秒から時間幅を構築します。
     *  @param[in]      value ミリ秒数です。
     *  @param[out]     span_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_from_milliseconds(int64_t value, cplat_timespan *span_out);

    /**
     *  @brief          時間幅を整数ミリ秒へ変換します。
     *  @param[in]      span 正規形の有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out ミリ秒数です。NULL は許可しません。
     *  @retval         CPLAT_OK 変換に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を int64_t で表現できません。
     *
     *  ミリ秒未満は 0 方向へ切り捨てます。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_to_milliseconds(const cplat_timespan *span, int64_t *value_out);

    /**
     *  @brief          整数秒から時間幅を構築します。
     *  @param[in]      value 秒数です。
     *  @param[out]     span_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_from_seconds(int64_t value, cplat_timespan *span_out);

    /**
     *  @brief          時間幅を整数秒へ変換します。
     *  @param[in]      span 正規形の有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out 秒数です。NULL は許可しません。
     *  @retval         CPLAT_OK 変換に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を int64_t で表現できません。
     *
     *  秒未満は 0 方向へ切り捨てます。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_to_seconds(const cplat_timespan *span, int64_t *value_out);

    /**
     *  @brief          2 つの有限時間幅を加算します。
     *  @param[in]      left 左辺です。NULL は許可しません。
     *  @param[in]      right 右辺です。NULL は許可しません。
     *  @param[out]     span_out 和です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_add(const cplat_timespan *left, const cplat_timespan *right,
                                                  cplat_timespan *span_out);

    /**
     *  @brief          2 つの有限時間幅を減算します。
     *  @param[in]      left 被減算値です。NULL は許可しません。
     *  @param[in]      right 減算値です。NULL は許可しません。
     *  @param[out]     span_out 差です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_subtract(const cplat_timespan *left, const cplat_timespan *right,
                                                       cplat_timespan *span_out);

    /**
     *  @brief          有限時間幅の符号を反転します。
     *  @param[in]      value 符号を反転する値です。NULL は許可しません。
     *  @param[out]     span_out 反転結果です。value と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_negate(const cplat_timespan *value, cplat_timespan *span_out);

    /**
     *  @brief          2 つの有限時間幅を順序比較します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     order_out left の順序です。-1、0、1 のいずれかを格納します。
     *  @retval         CPLAT_OK 比較に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_compare(const cplat_timespan *left, const cplat_timespan *right,
                                                      int *order_out);

    /**
     *  @brief          2 つの時間幅が等しいか判定します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     equal_out 等しい場合に true を格納します。
     *  @retval         CPLAT_OK 判定に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインターまたは不正表現です。
     *
     *  無期限同士は等しく、無期限と有限値は等しくありません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持ちません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_timespan_equals(const cplat_timespan *left, const cplat_timespan *right,
                                                     bool *equal_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CLOCK_TIMESPAN_H */
