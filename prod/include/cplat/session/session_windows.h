/**
 *******************************************************************************
 *  @file           session_windows.h
 *  @brief          Windows 専用の、ログイン セッション向けのトークン取得 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/20
 *  @version        1.0.0
 *
 *  Windows 専用の API です。呼び出し元は `#if defined(PLATFORM_WINDOWS)` の中でのみ使用してください。\n
 *  対象のセッション向けの別ユーザーのトークン (パスワードによるログオン、S4U ログオン) と、
 *  ログイン中のユーザーの昇格したトークンの取得を提供します。
 *
 *  @par            必要な権限
 *  本ヘッダーの各関数は、呼び出し元に `SeTcbPrivilege` が必要です (LocalSystem のサービスなど)。
 *
 *  @par            昇格したトークンでの起動に関する注意
 *  `cplat_session_windows_token_open_elevated()` が返す昇格したトークンを使って
 *  @ref cplat_session_process_start で起動すると、UAC の確認画面を経ずに管理者権限で GUI が起動します。\n
 *  対話中のユーザーが自プロセスを昇格する操作 (`cplat_elevated_process_*`) とは用途が異なります。\n
 *  呼び出し元が必要な特権を持つ信頼できるコードであることを前提にしてください。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SESSION_SESSION_WINDOWS_H
#define CPLAT_SESSION_SESSION_WINDOWS_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/account/account.h>
    #include <cplat/account/account_token.h>
    #include <cplat/base/error.h>
    #include <cplat/cplat_export.h>
    #include <cplat/session/session_id.h>

/**
 *  @ingroup        CPLAT_SESSION
 *  @{
 */

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /**
     *  @brief          名前とパスワードでログオンし、セッション向けのトークンを取得します。
     *  @param[in]      session_id  対象のセッション。NULL を渡してはなりません。
     *  @param[in]      name        アカウントの名前 (UTF-8)。NULL および空文字は渡してはなりません。
     *                              書式は `ドメイン\名前`、`名前@ドメイン` (UPN)、`名前` のいずれかです。
     *  @param[in]      password    パスワード (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     token_out   トークンの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *                              成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_INVALID_ENCODING 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  引数が NULL または空の場合、@p session_id が形式不正の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  対象のセッションのログオン SID を加えたトークンを、パスワードによるログオンで得ます。\n
     *  成功時は @ref cplat_session_process_start へ渡せます。
     *
     *  @par            必要な権限
     *  呼び出し元に `SeTcbPrivilege` が必要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_windows_token_logon(const cplat_session_id *session_id, const char *name,
                                                                 const char *password, cplat_account_token **token_out,
                                                                 cplat_error *detail_out);

    /**
     *  @brief          ユーザーの識別子から、パスワードなしでセッション向けのトークンを取得します。
     *  @param[in]      session_id  対象のセッション。NULL を渡してはなりません。
     *  @param[in]      id          ユーザーの識別子。NULL を渡してはなりません。
     *                              @ref CPLAT_ACCOUNT_KIND_USER 以外の識別子は受け付けません。
     *  @param[out]     token_out   トークンの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *                              成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  その他の OS の失敗に対応する結果コードのいずれかを返します。
     *
     *  引数が NULL の場合、@p session_id が空または形式不正の場合、@p id の `kind` が
     *  @ref CPLAT_ACCOUNT_KIND_USER 以外の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  対象のセッションのログオン SID を加えたトークンを、S4U ログオンで得ます。\n
     *  パスワードを持たないため、別の機器のネットワーク共有は使えません。
     *  DPAPI と EFS は、同じユーザーが先にパスワードでログオンしていれば使える場合がありますが、
     *  再起動の直後は失敗します。\n
     *  成功時は @ref cplat_session_process_start へ渡せます。
     *
     *  @par            必要な権限
     *  呼び出し元に `SeTcbPrivilege` が必要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_windows_token_from_id(const cplat_session_id *session_id,
                                                                   const cplat_account_id *id,
                                                                   cplat_account_token **token_out,
                                                                   cplat_error *detail_out);

    /**
     *  @brief          セッションにログイン中のユーザーの、管理者権限へ昇格したトークンを取得します。
     *  @param[in]      session_id  対象のセッション。NULL を渡してはなりません。
     *  @param[out]     token_out   トークンの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *                              成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p session_id が NULL・空・形式不正、@p token_out が NULL の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  `WTSQueryUserToken()` で得たトークンが UAC で制限されている場合は、リンク先の昇格版を
     *  主トークンに複製して返します。すでに昇格している場合は元のトークンをそのまま返します。\n
     *  昇格版を持たないトークン (一般ユーザーなど) の場合は、制限付きのトークンを返さずに
     *  @ref CPLAT_ERR_NOT_FOUND を返します。\n
     *  このトークンで起動すると、UAC の確認画面を経ずに管理者権限で GUI が起動します。
     *  対話中のユーザーが自プロセスを昇格する操作とは用途が異なります。
     *
     *  @par            必要な権限
     *  呼び出し元に `SeTcbPrivilege` が必要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_windows_token_open_elevated(const cplat_session_id *session_id,
                                                                         cplat_account_token **token_out,
                                                                         cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

/** @} */

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_SESSION_SESSION_WINDOWS_H */
