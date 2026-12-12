/**
 *******************************************************************************
 *  @file           account_token.h
 *  @brief          別ユーザーとして子プロセスを起動するための起動用のトークンを扱う公開 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  起動用のトークンは、別ユーザーとしてプロセスを起動するための資格です。\n
 *  Windows ではアクセス トークン、Linux では uid、gid、補助グループの組です。\n
 *  トークンは、パスワードによるログオン (Windows のみ) または識別子 (@ref cplat_account_id)
 *  から取得します。
 *
 *  @par            所有権
 *  トークンは、取得した呼び出し側が所有し、不要になった時点で
 *  @ref cplat_account_token_dispose で破棄します。\n
 *  トークンを `cplat_process_start()` などへ渡した後も、所有権は呼び出し側にあります。\n
 *  同じトークンを複数の起動に使えます。\n
 *  同じトークンに対する破棄とほかの操作は、呼び出し側で直列化してください。
 *
 *  @par            S4U ログオンの制約
 *  Windows の @ref cplat_account_token_from_id が得るトークンは、パスワードなしの S4U ログオンによるため、
 *  ネットワーク資源、ユーザーごとの暗号化 (DPAPI)、暗号化ファイル システム (EFS) へのアクセスに
 *  制約があります。
 *
 *  @par            提供しない機能
 *  スレッド単位の偽装、現在のプロセスのトークンの複製、ログオンの種別 (バッチ、サービス) の指定は
 *  提供しません。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_ACCOUNT_ACCOUNT_TOKEN_H
#define CPLAT_ACCOUNT_ACCOUNT_TOKEN_H

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_ACCOUNT
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** @brief 起動用のトークンです。内容は非公開です。 */
    typedef struct cplat_account_token cplat_account_token;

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
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_INVALID_ENCODING 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p name が NULL または空、@p password が NULL、@p token_out が NULL の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  Windows で @p name が `ドメイン\名前` の形でドメイン名またはユーザー名が空の場合も
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  資格情報が正しくない場合 (`ERROR_LOGON_FAILURE`) は @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  @ref CPLAT_ERR_UNSUPPORTED は Linux だけが返します。\n
     *  @ref CPLAT_ERR_INVALID_ENCODING は Windows だけが返します。
     *
     *  @par            OS の差
     *  - Linux: 提供しません。引数の検証の後、@ref CPLAT_ERR_UNSUPPORTED を返します。
     *  - Windows: @p name を次の順でユーザー名とドメイン名に分け、
     *    `LogonUserW(user, domain, password, LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT, ...)`
     *    を呼びます。
     *    -# `\` を含む場合は、最初の `\` より前をドメイン名、後ろをユーザー名にします。
     *    -# `@` を含む場合は、全体をユーザー名 (UPN) とし、ドメイン名は NULL にします。
     *    -# どちらも含まない場合は、ユーザー名とし、ドメイン名を `.` (ローカルのアカウント データベース)
     *       にします。
     *
     *    UTF-16 へ変換したパスワードは、使用後に `cplat_secure_zero()` で消去してから解放します。
     *
     *  @par            必要な権限
     *  特別な権限は不要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_token_logon(const char *name, const char *password,
                                                         cplat_account_token **token_out, cplat_error *detail_out);

    /**
     *  @brief          ユーザーの識別子から、パスワードなしで起動用のトークンを取得します。
     *  @param[in]      id         ユーザーの識別子。NULL を渡してはなりません。
     *                             @ref CPLAT_ACCOUNT_KIND_USER 以外の識別子は受け付けません。
     *  @param[out]     token_out  トークンの格納先。NULL を渡してはなりません。
     *                             検証の後、処理を始める前に NULL を格納します。
     *                             成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_LIMIT_EXCEEDED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p id が NULL、@p token_out が NULL、@p id が不正な識別子 (`kind` が USER 以外、
     *  Linux で `size` が 4 以外、Windows で SID として不正) の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  該当するユーザーがない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
     *
     *  @par            OS の差
     *  - Linux: `getpwuid_r()` で名前、主グループ、ホーム ディレクトリ、シェルを得て、
     *    `getgrouplist()` で補助グループを得ます。
     *    補助グループの配列は要素数 32 から始め、足りない場合は必要な要素数で確保し直して 1 回だけ再試行します。
     *    得た値はトークンへ複製します。この時点では特権は要りません (起動の時点で要ります)。
     *  - Windows: S4U ログオンでトークンを得ます。
     *    ローカルのアカウントは MSV1_0 パッケージ、ドメインのアカウントは Kerberos パッケージを使います。
     *    パスワードを持たないため、「S4U ログオンの制約」に注意してください。
     *
     *  @par            必要な権限
     *  - Linux: 特別な権限は不要です。
     *  - Windows: 呼び出し元に `SeTcbPrivilege` が必要です (LocalSystem のサービスなど)。
     *    権限がない場合は @ref CPLAT_ERR_PERMISSION_DENIED を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_token_from_id(const cplat_account_id *id, cplat_account_token **token_out,
                                                           cplat_error *detail_out);

    /**
     *  @brief          トークンのユーザーの識別子を取得します。
     *  @param[in]      token      トークン。NULL を渡してはなりません。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、その他の OS の失敗に対応する
     *                  結果コードのいずれかを返します。
     *
     *  識別子の種別は @ref CPLAT_ACCOUNT_KIND_USER です。
     *
     *  @par            OS の差
     *  - Linux: トークンの uid を返します。
     *  - Windows: `GetTokenInformation(TokenUser)` の SID を返します。
     *
     *  @par            必要な権限
     *  特別な権限は不要です。
     *
     *  @par            スレッド セーフ
     *  同じトークンに対する破棄とほかの操作は、呼び出し側で直列化してください。\n
     *  読み取りだけの操作は、同時に呼び出せます。
     */
    CPLAT_EXPORT int CPLAT_API cplat_account_token_get_id(const cplat_account_token *token, cplat_account_id *id_out,
                                                          cplat_error *detail_out);

    /**
     *  @brief          トークンを破棄します。
     *  @param[in]      token 破棄するトークン。NULL を渡した場合は何もしません。
     *
     *  - Linux: 複製した領域とトークンを解放します。
     *  - Windows: トークンのハンドルを `CloseHandle()` で閉じ、トークンを解放します。
     *
     *  破棄したトークンを使ってはなりません。
     *
     *  @par            スレッド セーフ
     *  同じトークンに対する破棄とほかの操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_account_token_dispose(cplat_account_token *token);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_ACCOUNT_ACCOUNT_TOKEN_H */
