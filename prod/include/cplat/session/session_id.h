/**
 *******************************************************************************
 *  @file           session_id.h
 *  @brief          ログイン セッションの識別子を扱う公開 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  ログイン セッションの識別子を、OS に依存しない値型 @ref cplat_session_id で扱います。\n
 *  Windows の Remote Desktop Services のセッションと、Linux の systemd-logind のセッションを
 *  同じ型で表します。
 *
 *  @par            識別子の内容
 *  `text` は NUL 終端の文字列です。\n
 *  Windows は 10 進のセッション番号、Linux は logind のセッション ID です。\n
 *  識別子は値型であり、代入でコピーできます。確保と解放は不要です。\n
 *  文字列への変換関数は設けません。`text` をそのまま読めます。
 *
 *  @par            64 [byte] に収まらないセッション ID
 *  logind はセッション ID の長さに上限を設けていません (空でない英数字であることだけを検査します)。\n
 *  64 [byte] に収まらない ID のセッションは、列挙の結果に含めません。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SESSION_SESSION_ID_H
#define CPLAT_SESSION_SESSION_ID_H

#include <cplat/base/platform.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_SESSION
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

/** @brief セッション識別子の文字列を収める配列の大きさ [byte]。 */
#define CPLAT_SESSION_ID_TEXT_SIZE 64U

    /** @brief ログイン セッションの識別子。 */
    typedef struct cplat_session_id
    {
        char text
            [CPLAT_SESSION_ID_TEXT_SIZE]; /**< NUL 終端の識別子。Windows は 10 進のセッション番号、Linux は logind のセッション ID。 */
    } cplat_session_id;

    /**
     *  @brief          文字列からセッション識別子を作ります。
     *  @param[out]     id_out 識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[in]      text   識別子の文字列。空でない英数字 (`0-9A-Za-z`) だけの文字列です。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE の
     *                  いずれかを返します。
     *
     *  @p id_out が NULL、@p text が NULL、空、英数字以外の文字を含む場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  英数字だけで 63 文字を超える場合は @ref CPLAT_ERR_OUT_OF_RANGE を返します。\n
     *  成功した場合、`text` の終端より後ろは 0 で埋めます。\n
     *  OS の形式 (Windows の 10 進のセッション番号など) の検査は行いません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_id_from_string(cplat_session_id *id_out, const char *text);

    /**
     *  @brief          2 つのセッション識別子が等しいかを返します。
     *  @param[in]      left  識別子。NULL 可。
     *  @param[in]      right 識別子。NULL 可。
     *  @return         `text` が文字列として等しければ 1 を返します。それ以外と、どちらかが NULL の場合は
     *                  0 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_id_equals(const cplat_session_id *left, const cplat_session_id *right);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_SESSION_SESSION_ID_H */
