/**
 *******************************************************************************
 *  @file           local_time.h
 *  @brief          ローカル日時、暦演算、RFC 3339 整形 API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/30
 *  @version        1.0.0
 *
 *  UTC と年月日時分秒を保持し、必要な属性だけを OS の現在規則で補完します。
 *
 *  @par            スレッド セーフ
 *  タイム ゾーン設定を並行変更せず、同じ `cplat_local_time` を同時に更新しない場合、異なる値に対する呼び出しは並行実行できます。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

#ifndef CPLAT_CLOCK_LOCAL_TIME_H
#define CPLAT_CLOCK_LOCAL_TIME_H

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/clock/utc_time.h>
#include <cplat/cplat_export.h>
#include <assert.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/** @ingroup CPLAT_CLOCK */
/** @{ */

/**
 *  @brief          @ref cplat_local_time_format_rfc3339 の出力先の配列を宣言するための推奨サイズ [byte] です。終端 NUL を含みます。
 *
 *  小数秒 9 桁の変換結果に必要な最大 36 [byte] (終端 NUL を含む) を 8 [byte] 単位に切り上げた値です。\n
 *  構造体のメンバーにした場合に、後ろに続くメンバーの前に詰め物を作らず、構造体の配置を読みやすく保つためです。
 */
#define CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE 40U

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          重複する時刻 (時差の切り替えで同じ暦日時が 2 回現れる区間) の先後です。
     */
    typedef enum cplat_local_time_ambiguous
    {
        CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER = 0, /**< 重複する時刻の先です。 */
        CPLAT_LOCAL_TIME_AMBIGUOUS_LATER = 1    /**< 重複する時刻の後です。 */
    } cplat_local_time_ambiguous;
    static_assert(sizeof(cplat_local_time_ambiguous) == sizeof(int), "cplat_local_time_ambiguous must be int-sized");

    /**
     *  @brief          UTC とローカルの暦表現を保持する日時です。
     *
     *  先発グレゴリオ暦を使います。年の範囲は 1970〜9999 です。
     *  未計算属性は対応する `state` ビットが 0 の間、値として参照してはなりません。
     *  `state` の既知ビットは UTC 秒 0x01、年月日時分秒 0x02、UTC オフセット 0x04、
     *  実際の先後 0x08、曜日 0x10 です。それ以外のビットと `reserved` は 0 固定です。
     *  `utc.tv_nsec` は UTC 秒が未計算でも常に有効です。
     *
     *  同一オブジェクトを更新する可能性のある呼び出しは、呼び出し側で排他してください。
     */
    typedef struct cplat_local_time
    {
        cplat_utc_time utc;                   /**< UTC 秒と共有ナノ秒です。 */
        int32_t utc_offset_seconds;           /**< local - UTC の秒数です。 */
        cplat_local_time_ambiguous ambiguous; /**< 未解決時は先後の要求、解決後は実際の先後です。 */
        uint16_t year;                        /**< 1970〜9999 です。 */
        uint8_t month;                        /**< 月です。1〜12 です。 */
        uint8_t day;                          /**< 月内の日です。1〜月末です。 */
        uint8_t hour;                         /**< 時です。0〜23 です。 */
        uint8_t minute;                       /**< 分です。0〜59 です。 */
        uint8_t second;                       /**< 秒です。0〜59 です。 */
        uint8_t weekday;                      /**< 曜日です。日曜 0、月曜 1、…、土曜 6 です。 */
        int8_t is_dst;                        /**< 未計算は -1、標準時は 0、夏時間は 1 です。 */
        uint8_t state;                        /**< 計算済み属性のビット集合です。 */
        uint8_t reserved[6];                  /**< 0 固定です。 */
    } cplat_local_time;

    /**
     *  @brief          暦日時からローカル日時を構築します。
     *  @param[in]      year 年です。1970〜9999 を指定します。
     *  @param[in]      month 月です。1〜12 を指定します。
     *  @param[in]      day 日です。指定月の範囲内を指定します。
     *  @param[in]      hour 時です。0〜23 を指定します。
     *  @param[in]      minute 分です。0〜59 を指定します。
     *  @param[in]      second 秒です。0〜59 を指定します。
     *  @param[in]      nanosecond ナノ秒です。0〜999,999,999 を指定します。
     *  @param[out]     value_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 暦、ナノ秒、または出力先が不正です。
     *
     *  UTC と OS 規則依存の属性は計算しません。時差切り替えで不存在となる日時も構築します。
     *  曜日は入力しないため未計算です。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_from_civil(int year, int month, int day, int hour, int minute,
                                                           int second, int64_t nanosecond, cplat_local_time *value_out);

    /**
     *  @brief          先後の要求を指定して暦日時からローカル日時を構築します。
     *  @param[in]      year 年です。1970〜9999 を指定します。
     *  @param[in]      month 月です。1〜12 を指定します。
     *  @param[in]      day 日です。指定月の範囲内を指定します。
     *  @param[in]      hour 時です。0〜23 を指定します。
     *  @param[in]      minute 分です。0〜59 を指定します。
     *  @param[in]      second 秒です。0〜59 を指定します。
     *  @param[in]      nanosecond ナノ秒です。0〜999,999,999 を指定します。
     *  @param[in]      ambiguous 重複時刻の先後要求です。@ref CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER または
     *                  @ref CPLAT_LOCAL_TIME_AMBIGUOUS_LATER を指定します。
     *  @param[out]     value_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力または出力先が不正です。
     *
     *  先後の要求は解決まで保持します。ほかの属性は計算しません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_from_civil_with_ambiguous(int year, int month, int day, int hour,
                                                                          int minute, int second, int64_t nanosecond,
                                                                          cplat_local_time_ambiguous ambiguous,
                                                                          cplat_local_time *value_out);

    /**
     *  @brief          UTC 時刻からローカル日時を構築します。
     *  @param[in]      utc 正規形の UTC 時刻です。NULL は許可しません。
     *  @param[out]     value_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 構築に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力または出力先が不正です。
     *
     *  UTC の秒とナノ秒だけを保持し、ローカル表現を計算しません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_from_utc(const cplat_utc_time *utc, cplat_local_time *value_out);

    /**
     *  @brief          現在の UTC を保持するローカル日時を構築します。
     *  @param[out]     value_out 構築結果です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 出力先が NULL です。
     *  @retval         OS エラー OS の取得失敗を共通結果コードで返します。
     *
     *  UTC の秒とナノ秒だけを保持し、ローカル表現は計算しません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_now(cplat_local_time *value_out);

    /**
     *  @brief          ローカル年を取得します。
     *  @param[in,out]  value 年が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     year_out 年の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 年を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_year(cplat_local_time *value, int *year_out);

    /**
     *  @brief          ローカル月を取得します。
     *  @param[in,out]  value 月が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     month_out 月の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_month(cplat_local_time *value, int *month_out);

    /**
     *  @brief          月内の日を取得します。
     *  @param[in,out]  value 日が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     day_out 日の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_day(cplat_local_time *value, int *day_out);

    /**
     *  @brief          時を取得します。
     *  @param[in,out]  value 時が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     hour_out 時の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_hour(cplat_local_time *value, int *hour_out);

    /**
     *  @brief          分を取得します。
     *  @param[in,out]  value 分が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     minute_out 分の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_minute(cplat_local_time *value, int *minute_out);

    /**
     *  @brief          秒を取得します。
     *  @param[in,out]  value 秒が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     second_out 秒の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_second(cplat_local_time *value, int *second_out);

    /**
     *  @brief          曜日を取得します。日曜を 0 とします。
     *  @param[in,out]  value 曜日が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     weekday_out 曜日の格納先です。0 (日曜)〜6 (土曜) を格納します。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_weekday(cplat_local_time *value, int *weekday_out);

    /**
     *  @brief          夏時間状態を取得します。成功時は 0 または 1 です。
     *  @param[in,out]  value 夏時間状態が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     is_dst_out 夏時間なら 1、標準時なら 0 を格納します。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_is_dst(cplat_local_time *value, int *is_dst_out);

    /**
     *  @brief          重複時刻の実際の先後を取得します。
     *  @param[in,out]  value 先後が未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     ambiguous_out 先なら @ref CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER 、後なら
     *                  @ref CPLAT_LOCAL_TIME_AMBIGUOUS_LATER を格納します。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  重複しない日時は @ref CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER を格納します。失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_ambiguous(cplat_local_time *value,
                                                              cplat_local_time_ambiguous *ambiguous_out);

    /**
     *  @brief          保持するナノ秒を取得します。OS 規則を照会しません。
     *  @param[in]      value 読み取る値です。NULL は許可しません。
     *  @param[out]     nanosecond_out ナノ秒を格納します。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_nanosecond(const cplat_local_time *value, int64_t *nanosecond_out);

    /**
     *  @brief          UTC オフセットを秒単位で取得します。
     *  @param[in,out]  value オフセットが未計算なら属性を補完する値です。NULL は許可しません。
     *  @param[out]     offset_out local − UTC の秒数を格納します。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_offset_seconds(cplat_local_time *value, int32_t *offset_out);

    /**
     *  @brief          UTC 時刻を取得します。
     *  @param[in,out]  value UTC が未計算で暦日時が保持されている場合は属性を補完する値です。NULL は許可しません。
     *  @param[out]     utc_out UTC 時刻の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE UTC 時刻を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_utc(cplat_local_time *value, cplat_utc_time *utc_out);

    /**
     *  @brief          ローカルの暦日時とナノ秒をまとめて取得します。
     *  @param[in,out]  value 属性を必要時に補完する値です。NULL は許可しません。
     *  @param[out]     year_out 年の格納先です。NULL は許可しません。
     *  @param[out]     month_out 月の格納先です。NULL は許可しません。
     *  @param[out]     day_out 月内の日の格納先です。NULL は許可しません。
     *  @param[out]     hour_out 時の格納先です。NULL は許可しません。
     *  @param[out]     minute_out 分の格納先です。NULL は許可しません。
     *  @param[out]     second_out 秒の格納先です。NULL は許可しません。
     *  @param[out]     nanosecond_out ナノ秒の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 必須ポインターまたは日時が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  暦属性が未計算ならまとめて補完します。失敗時は値と全出力を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_civil(cplat_local_time *value, int *year_out, int *month_out,
                                                          int *day_out, int *hour_out, int *minute_out, int *second_out,
                                                          int64_t *nanosecond_out);

    /**
     *  @brief          すべてのローカル日時属性を補完します。
     *  @param[in,out]  value 補完する値です。NULL は許可しません。
     *  @retval         CPLAT_OK すべての属性が確定しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値が不正または不存在日時です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時または UTC 時刻を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な規則を対応範囲内で確定できません。
     *
     *  失敗時は値と既知ビットを変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_complete(cplat_local_time *value);

    /**
     *  @brief          重複時刻の先後要求を設定します。
     *  @param[in,out]  value 更新する値です。NULL は許可しません。
     *  @param[in]      ambiguous 先後の要求です。@ref CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER または
     *                  @ref CPLAT_LOCAL_TIME_AMBIGUOUS_LATER を指定します。
     *  @retval         CPLAT_OK 更新に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または要求が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 分解日時を確定できません。
     *
     *  失敗時は値と既知ビットを変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  属性の更新で @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_set_ambiguous(cplat_local_time *value,
                                                              cplat_local_time_ambiguous ambiguous);

    /**
     *  @brief          ローカル日時へ有限時間幅を加算します。
     *  @param[in]      value 入力日時です。NULL は許可しません。
     *  @param[in]      span 有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out 結果です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p value を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_add_timespan(const cplat_local_time *value, const cplat_timespan *span,
                                                             cplat_local_time *value_out);

    /**
     *  @brief          ローカル日時から有限時間幅を減算します。
     *  @param[in]      value 入力日時です。NULL は許可しません。
     *  @param[in]      span 有限時間幅です。NULL は許可しません。
     *  @param[out]     value_out 結果です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT ポインター、不正表現、または無期限です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p value を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_subtract_timespan(const cplat_local_time *value,
                                                                  const cplat_timespan *span,
                                                                  cplat_local_time *value_out);

    /**
     *  @brief          ローカル暦日時へ日数を加算します。
     *  @param[in]      value 入力日時です。NULL は許可しません。
     *  @param[in]      days 加算する暦日数です。負値は減算です。
     *  @param[out]     value_out 結果です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力日時または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果の年を 1970〜9999 で表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  時分秒とナノ秒を保ち、@p days が 0 以外の場合は UTC を未計算にします (@p days が 0 の場合は入力をそのまま複製します)。
     *  失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p value を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_add_days(const cplat_local_time *value, int64_t days,
                                                         cplat_local_time *value_out);

    /**
     *  @brief          ローカル暦日時へ月数を加算します。
     *  @param[in]      value 入力日時です。NULL は許可しません。
     *  @param[in]      months 加算する月数です。負値は減算です。
     *  @param[out]     value_out 結果です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力日時または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果の年を 1970〜9999 で表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  同じ日がない月は月末へ丸めます。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p value を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_add_months(const cplat_local_time *value, int64_t months,
                                                           cplat_local_time *value_out);

    /**
     *  @brief          ローカル暦日時へ年数を加算します。
     *  @param[in]      value 入力日時です。NULL は許可しません。
     *  @param[in]      years 加算する年数です。負値は減算です。
     *  @param[out]     value_out 結果です。入力と同一でも構いません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力日時または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 結果の年を 1970〜9999 で表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  閏日に同じ日がない年は月末へ丸めます。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p value を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_add_years(const cplat_local_time *value, int64_t years,
                                                          cplat_local_time *value_out);

    /**
     *  @brief          2 つのローカル日時間の時間幅を求めます。
     *  @param[in]      left 終点です。NULL は許可しません。
     *  @param[in]      right 起点です。NULL は許可しません。
     *  @param[out]     span_out UTC に解決した left - right です。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力が不正または不存在日時です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 差を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を確定できません。
     *
     *  入力値のキャッシュは変更しません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p left や @p right を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_difference(const cplat_local_time *left, const cplat_local_time *right,
                                                           cplat_timespan *span_out);

    /**
     *  @brief          2 つのローカル日時を UTC 瞬間で順序比較します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     order_out left の順序です。-1、0、1 のいずれかを格納します。
     *  @retval         CPLAT_OK 比較に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力が不正または不存在日時です。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を確定できません。
     *
     *  入力値のキャッシュは変更しません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p left や @p right を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_compare(const cplat_local_time *left, const cplat_local_time *right,
                                                        int *order_out);

    /**
     *  @brief          2 つのローカル日時が同じ UTC 瞬間か判定します。
     *  @param[in]      left 比較対象です。NULL は許可しません。
     *  @param[in]      right 比較対象です。NULL は許可しません。
     *  @param[out]     equal_out 同じ瞬間なら true を格納します。
     *  @retval         CPLAT_OK 判定に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力が不正または不存在日時です。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を確定できません。
     *
     *  入力値のキャッシュは変更しません。失敗時は出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ出力領域へ複数スレッドから同時に書き込まない場合、並行して呼び出せます。
     *  入力の @p left や @p right を他スレッドが同時に更新する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_equals(const cplat_local_time *left, const cplat_local_time *right,
                                                       bool *equal_out);

    /**
     *  @brief          年内通算日を 1〜365 または 366 で取得します。
     *  @param[in,out]  value 暦日時が未計算なら補完する値です。NULL は許可しません。
     *  @param[out]     day_out 年内通算日の格納先です。NULL は許可しません。
     *  @retval         CPLAT_OK 取得に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 値または出力先が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 暦日時を表現できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を利用できません。
     *
     *  失敗時は値と出力先を変更しません。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_get_day_of_year(cplat_local_time *value, int *day_out);

    /**
     *  @brief          指定月の日数を取得します。
     *  @param[in]      year 年です。1970〜9999 を指定します。
     *  @param[in]      month 月です。1〜12 を指定します。
     *  @param[out]     days_out 日数です。NULL は許可しません。
     *  @retval         CPLAT_OK 計算に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 年、月、または出力先が不正です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_calendar_days_in_month(int year, int month, int *days_out);

    /**
     *  @brief          年がうるう年か判定します。
     *  @param[in]      year 年です。1970〜9999 を指定します。
     *  @param[out]     leap_out うるう年の場合に true を格納します。
     *  @retval         CPLAT_OK 判定に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 年または出力先が不正です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。内部の可変共有状態を持たず、タイム ゾーン設定を参照しません。同じ出力領域を複数スレッドで操作する場合は、呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_calendar_is_leap_year(int year, bool *leap_out);

    /**
     *  @brief          ローカル日時を RFC 3339 文字列へ整形します。
     *  @param[in,out]  value 日時属性を必要時に補完する値です。NULL は許可しません。
     *  @param[in]      fractional_digits 小数秒の桁数です。0〜9 を指定します。
     *  @param[out]     buffer_out null 終端文字列の格納先です。NULL は許可しません。
     *                  配列は @ref CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE で宣言することを推奨します。
     *  @param[in]      buffer_size buffer_out のサイズ [byte] です。終端 NUL を含めて、
     *                  小数秒 0 桁で 26 以上、1〜9 桁で 27 に桁数を加えた値以上が必要です (9 桁で 36)。
     *                  確保には @ref CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE を推奨します。
     *  @retval         CPLAT_OK 整形に成功しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT 入力、日時、または桁数が不正です。
     *  @retval         CPLAT_ERR_OUT_OF_RANGE 年または UTC オフセットを形式化できません。
     *  @retval         CPLAT_ERR_UNSUPPORTED 必要な OS 規則を確定できません。
     *  @retval         CPLAT_ERR_BUFFER_TOO_SMALL バッファーが不足しています。
     *
     *  小数秒の下位桁を切り捨てます。曜日は計算しません。失敗時は値とバッファーを変更しません。
     *
     *  @see https://www.rfc-editor.org/rfc/rfc3339#section-5.6
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。
     *  プロセス全体のタイム ゾーン設定 (Linux の環境変数 `TZ` や `TZDIR` を含む) を並行変更せず、同じ @p value や同じ出力領域へ複数スレッドから同時にアクセスしない場合、並行して呼び出せます。
     *  未計算の属性を補完する際に @p value を書き換えるため、同じ @p value に対する操作は呼び出し側で排他してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_time_format_rfc3339(cplat_local_time *value, int fractional_digits,
                                                               char *buffer_out, size_t buffer_size);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_CLOCK_LOCAL_TIME_H */
