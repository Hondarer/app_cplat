/**
 *******************************************************************************
 *  @file           account_token_windows.h
 *  @brief          Windows 専用の、名前とパスワードで起動用のトークンを取得する公開 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/20
 *  @version        1.0.0
 *
 *  Windows 専用の API です。呼び出し元は `#if defined(PLATFORM_WINDOWS)` の中でのみ使用してください。\n
 *  名前とパスワードでログオンし、起動用のトークン (@ref cplat_account_token) を取得します。
 *
 *  @par            所有権
 *  トークンは、取得した呼び出し側が所有し、不要になった時点で
 *  @ref cplat_account_token_dispose で破棄します。\n
 *  トークンを `cplat_process_start()` などへ渡した後も、所有権は呼び出し側にあります。\n
 *  同じトークンを複数の起動に使えます。\n
 *  同じトークンに対する破棄とほかの操作は、呼び出し側で直列化してください。
 *
 *  @par            必要な権限
 *  トークンの取得には特別な権限は不要です。\n
 *  取得したトークンを @ref cplat_process_start へ渡して子プロセスを起動する場合は、呼び出し元に
 *  「プロセス レベル トークンの置き換え」(`SeAssignPrimaryTokenPrivilege`) の特権が必要です。
 *  通常の設定では、LocalSystem のサービスが該当します。必要な特権がない場合は
 *  @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
 *  管理者として実行したプロセスまたは一般ユーザーのプロセスから起動する場合は、トークンを取得せずに、
 *  `<cplat/runtime/process_windows.h>` の `cplat_process_windows_start_with_logon()` を使用してください。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_ACCOUNT_ACCOUNT_TOKEN_WINDOWS_H
#define CPLAT_ACCOUNT_ACCOUNT_TOKEN_WINDOWS_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/account/account_token.h>
    #include <cplat/base/error.h>
    #include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_ACCOUNT
 *  @{
 */

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /**
     *  @brief          名前とパスワードでログオンし、起動用のトークンを取得します。
     *  @param[in]      name       アカウントの名前 (UTF-8)。NULL および空文字は渡してはなりません。
     *                             書式は `ドメイン\名前`、`名前@ドメイン` (UPN)、`名前` のいずれかです。
     *  @param[in]      password   パスワード (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     token_out  トークンの格納先。NULL を渡してはなりません。
     *                             検証の後、処理を始める前に NULL を格納します。
     *                             成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  @ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  その他の OS の失敗に対応する結果コードのいずれかを返します。
     *
     *  @p name が NULL または空、@p password が NULL、@p token_out が NULL の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  @p name が `ドメイン\名前` の形でドメイン名またはユーザー名が空の場合も
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  資格情報が正しくない場合 (`ERROR_LOGON_FAILURE`) は @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  @p name を次の順でユーザー名とドメイン名に分け、
     *  `LogonUserW(user, domain, password, LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT, ...)`
     *  を呼びます。
     *  -# バックスラッシュを含む場合は、最初のバックスラッシュより前をドメイン名、後ろをユーザー名にします。
     *  -# `@` を含む場合は、全体をユーザー名 (UPN) とし、ドメイン名は NULL にします。
     *  -# どちらも含まない場合は、ユーザー名とし、ドメイン名を `.` (ローカルのアカウント データベース)
     *     にします。
     *
     *  UTF-16 へ変換したパスワードは、使用後に `cplat_secure_zero()` で消去してから解放します。
     *
     *  @par            必要な権限
     *  トークンの取得には特別な権限は不要です。取得したトークンでの起動には特権が必要です
     *  (ファイルの先頭の「必要な権限」を参照してください)。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_token_windows_logon(const char *name, const char *password,
                                                                 cplat_account_token **token_out,
                                                                 cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

/** @} */

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_ACCOUNT_ACCOUNT_TOKEN_WINDOWS_H */
