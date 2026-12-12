/**
 *******************************************************************************
 *  @file           session.h
 *  @brief          ログイン セッションの列挙、トークンの取得、セッション上でのプロセスの起動を扱う公開 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  Windows の Remote Desktop Services のセッションと、Linux の systemd-logind のセッションを扱います。\n
 *  セッションの列挙、アクティブなコンソールのセッションの取得、セッションのユーザーのトークンの取得、
 *  セッション上でのプロセスの起動を提供します。
 *
 *  @par            セッション向けのトークン
 *  `cplat_session_token_*` が返すトークンは、対象のセッション向けの印 (セッション番号) を持ちます。\n
 *  @ref cplat_session_process_start は、対象のセッション向けでないトークンを受け付けません。
 *
 *  @par            セキュリティ上の注意
 *  別ユーザーのプロセスがデスクトップに描画している間、同じデスクトップのプロセスの間の分離は弱くなります。\n
 *  ウィンドウ メッセージやクリップボードで互いに操作できます。\n
 *  Windows で昇格したトークンを使った起動は、UAC の確認画面を出さずに管理者権限の GUI を起動します。\n
 *  どちらも、呼び出し元が必要な特権を持つ信頼できるコードであることを前提にしてください。
 *
 *  @par            自プロセスの昇格との違い
 *  自プロセスの昇格 (`cplat_elevated_process_*`) は、呼び出し元が対話中のユーザーで、UAC の
 *  確認画面を経ます。\n
 *  本ヘッダーの API は、サービスなどがユーザーのセッションへ代わりに起動する用途で、目的が異なります。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SESSION_SESSION_H
#define CPLAT_SESSION_SESSION_H

#include <cplat/account/account.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/cplat_export.h>
#include <cplat/runtime/process.h>
#include <cplat/session/session_id.h>

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

/**
 *  @ingroup        CPLAT_SESSION
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** @brief セッションの状態。 */
    typedef enum cplat_session_state
    {
        CPLAT_SESSION_STATE_ACTIVE = 1, /**< ユーザーがいて、画面が前面にある。 */
        CPLAT_SESSION_STATE_DISCONNECTED =
            2,                           /**< ユーザーがいて、画面が前面にない (切断中、ほかのセッションが前面)。 */
        CPLAT_SESSION_STATE_NO_USER = 3, /**< ユーザーがいない (ログオン前の画面など)。 */
        CPLAT_SESSION_STATE_OTHER = 4    /**< 上記以外 (接続中、終了処理中など)。 */
    } cplat_session_state;
    static_assert(sizeof(cplat_session_state) == sizeof(int), "cplat_session_state must be int-sized");

/** @brief リモートからのセッション。 */
#define CPLAT_SESSION_FLAG_REMOTE 0x00000001U

    /** @brief 列挙したセッションの情報。 */
    typedef struct cplat_session_info
    {
        cplat_session_id session_id; /**< セッション識別子。 */
        cplat_session_state state;   /**< セッションの状態。 */
        uint32_t flags;              /**< CPLAT_SESSION_FLAG_* の論理和。 */
        cplat_account_id user;       /**< ログイン中のユーザー。いない場合は kind が NONE。 */
    } cplat_session_info;

    /** @brief セッションのユーザーのトークンの昇格の指定。 */
    typedef enum cplat_session_token_elevation
    {
        CPLAT_SESSION_TOKEN_ELEVATION_LIMITED = 1, /**< セッションのユーザーの通常のトークン。 */
        CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED = 2 /**< 管理者権限へ昇格したトークン (Windows の UAC)。 */
    } cplat_session_token_elevation;
    static_assert(sizeof(cplat_session_token_elevation) == sizeof(int),
                  "cplat_session_token_elevation must be int-sized");

/** @brief 起動先のユーザーのプロファイルと環境変数を用意しない。 */
#define CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT 0x00000001U

    /** @brief セッション上でのプロセスの起動オプション。 */
    typedef struct cplat_session_process_options
    {
        cplat_session_id session_id; /**< 起動先のセッション。 */
        unsigned int flags;          /**< CPLAT_SESSION_PROCESS_FLAG_* の論理和。 */
        unsigned int pad;            /**< アラインメントを明示するパディング。0 を指定する。 */
        const cplat_account_token
            *token;          /**< 起動するユーザーのトークン。cplat_session_token_* で同じセッション向けに得たもの。 */
        const char *desktop; /**< Windows: デスクトップ名。NULL は "winsta0\\default"。Linux: NULL を指定する。 */
        cplat_process_options
            process; /**< 引数、環境変数、作業ディレクトリ、標準入出力。identity はゼロのままにする。 */
    } cplat_session_process_options;

    /**
     *  @brief          ログイン セッションを列挙します。
     *  @param[out]     sessions_out 情報の格納先。@p capacity が 0 の場合に限り NULL 可。
     *  @param[in]      capacity     @p sessions_out の要素数。
     *  @param[out]     count_out    対象のセッションの総数の格納先。NULL を渡してはなりません。
     *  @param[out]     detail_out   エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_OUT_OF_MEMORY 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p count_out が NULL、@p capacity が 0 でないのに @p sessions_out が NULL の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  @p count_out には、対象のセッションの総数を格納します。\n
     *  @p capacity が総数より小さい場合は、@p capacity 件を格納して @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
     *  このとき @p count_out には総数を格納します。\n
     *  ユーザーの識別子を得られないセッション (名前の検索の失敗など) は、`user` の `kind` を
     *  @ref CPLAT_ACCOUNT_KIND_NONE にして含めます。
     *
     *  @par            OS の差
     *  - Linux: `sd_get_sessions()` の各 ID について、`sd_session_get_class()` が `user` のものを対象にします。
     *    `greeter` は @ref CPLAT_SESSION_STATE_NO_USER として含め、ほかのクラス (`manager` など) は含めません。
     *    ユーザーは `sd_session_get_uid()`、状態は `sd_session_get_state()`
     *    (`active` は ACTIVE、`online` は DISCONNECTED、ほかは OTHER)、リモートは `sd_session_is_remote()` で得ます。
     *    ID が 64 [byte] に収まらないセッションは含めません。
     *  - Windows: `WTSEnumerateSessionsW()` の各セッションのうち、状態が `WTSListen` でないものを対象にします。
     *    ユーザーは `WTSQuerySessionInformationW()` の `WTSUserName` と `WTSDomainName` を得て、
     *    `cplat_account_lookup_name()` で識別子にします。ユーザー名が空のセッションは
     *    @ref CPLAT_SESSION_STATE_NO_USER です。
     *    状態は `WTSActive` が ACTIVE、`WTSDisconnected` が DISCONNECTED、ほかは OTHER です。
     *    リモートは `WTSClientProtocolType` が 0 以外です。OS が確保した領域は `WTSFreeMemory()` で解放します。
     *
     *  @par            必要な権限
     *  特別な権限は不要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_enumerate(cplat_session_info *sessions_out, size_t capacity,
                                                       size_t *count_out, cplat_error *detail_out);

    /**
     *  @brief          アクティブなコンソールのセッションを取得します。
     *  @param[out]     session_id_out アクティブなコンソールのセッションの識別子の格納先。
     *                                 NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out     エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  アクティブなコンソールのセッションがない場合は @ref CPLAT_ERR_NOT_FOUND を返します。
     *
     *  @par            OS の差
     *  - Linux: `sd_seat_get_active("seat0", ...)` で得ます。
     *  - Windows: `WTSGetActiveConsoleSessionId()` で得ます。`0xFFFFFFFF` は @ref CPLAT_ERR_NOT_FOUND です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_get_active_console(cplat_session_id *session_id_out,
                                                                cplat_error *detail_out);

    /**
     *  @brief          セッションのユーザーのトークンを取得します。
     *  @param[in]      session_id  対象のセッション。NULL を渡してはなりません。
     *  @param[in]      elevation   昇格の指定。
     *  @param[out]     token_out   トークンの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *                              成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_NOT_FOUND 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  その他の OS の失敗に対応する結果コードのいずれかを返します。
     *
     *  @p session_id が NULL・空・形式不正、@p token_out が NULL、@p elevation が未定義の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            OS の差
     *  - Linux: LIMITED は、セッションのユーザーのトークンに、セッションの環境変数を持たせて返します。
     *    ELEVATED は @ref CPLAT_ERR_UNSUPPORTED です。
     *  - Windows: `WTSQueryUserToken()` で得ます。ELEVATED は、UAC で権限を絞ったトークンの
     *    昇格版を主トークンにして返します。
     *
     *  @par            必要な権限
     *  - Windows: 呼び出し元に `SeTcbPrivilege` が必要です。
     *    ELEVATED のトークンで起動したプロセスは、UAC の確認画面なしで管理者権限になります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_token_open_user(const cplat_session_id *session_id,
                                                             cplat_session_token_elevation elevation,
                                                             cplat_account_token **token_out, cplat_error *detail_out);

    /**
     *  @brief          名前とパスワードでログオンし、セッション向けのトークンを取得します。
     *  @param[in]      session_id  対象のセッション。NULL を渡してはなりません。
     *  @param[in]      name        アカウントの名前 (UTF-8)。NULL および空文字は渡してはなりません。
     *  @param[in]      password    パスワード (UTF-8)。NULL を渡してはなりません。
     *  @param[out]     token_out   トークンの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *                              成功した場合は、@ref cplat_account_token_dispose で破棄してください。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  引数が NULL または空の場合、@p session_id が形式不正の場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            OS の差
     *  - Linux: @ref CPLAT_ERR_UNSUPPORTED を返します。
     *  - Windows: 対象のセッションのログオン SID を加えたトークンを、パスワードによるログオンで得ます。
     *
     *  @par            必要な権限
     *  - Windows: 呼び出し元に `SeTcbPrivilege` が必要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_token_logon(const cplat_session_id *session_id, const char *name,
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
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  引数が NULL の場合、@p session_id が空または形式不正の場合、@p id の `kind` が @ref CPLAT_ACCOUNT_KIND_USER 以外の場合は、両 OS とも
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  @par            OS の差
     *  - Linux: 引数の検証の後、@ref CPLAT_ERR_UNSUPPORTED を返します。
     *  - Windows: 対象のセッションのログオン SID を加えたトークンを、S4U ログオンで得ます。
     *    S4U ログオンの制約は @ref cplat_account_token_from_id と同じです。
     *
     *  @par            必要な権限
     *  - Windows: 呼び出し元に `SeTcbPrivilege` が必要です。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_token_from_id(const cplat_session_id *session_id,
                                                           const cplat_account_id *id, cplat_account_token **token_out,
                                                           cplat_error *detail_out);

    /**
     *  @brief          セッション上でプロセスを起動します。
     *  @param[in]      options     起動オプション。NULL を渡してはなりません。
     *  @param[out]     process_out 起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p options または @p process_out が NULL、`session_id` が空または形式不正、`token` が NULL、`process.identity` がゼロでない、
     *  `pad` が 0 でない、`flags` に未定義のビットがある、Linux で `desktop` が NULL でない場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  対象のセッション向けでないトークン (`cplat_account_token_*` で得たもの、別のセッション向けのもの) の場合は
     *  @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  `process.argv` の検証は @ref cplat_process_start と同じです。\n
     *  既定では、起動先のユーザーのプロファイルと環境変数を用意します。
     *  @ref CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT で無効にできます。
     *
     *  @par            OS の差
     *  - Linux: トークンのユーザーへ ID を切り替え、セッションの環境変数を加えて起動します。
     *    加える環境変数は、`HOME`、`USER`、`LOGNAME`、`SHELL` と、トークンが持つ `XDG_SESSION_ID`、
     *    `XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS`、`DISPLAY` (logind から得られた場合だけ) です。
     *    @ref CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT を指定した場合は、いずれも加えません。\n
     *    `WAYLAND_DISPLAY` と `XAUTHORITY` は logind から得られないため加えません。
     *    Wayland のセッションや、`XAUTHORITY` が必要な X11 のセッションで GUI を起動する場合は、
     *    利用側が `env_overrides` で指定してください。
     *  - Windows: `CreateProcessAsUserW()` だけで起動します
     *    (`CreateProcessWithTokenW()` は、呼び出し元のセッションで起動するため使いません)。
     *    `lpDesktop` に `desktop` (NULL は `winsta0\default`) を指定します。
     *
     *  @par            必要な権限
     *  - Linux: root、または `CAP_SETUID` と `CAP_SETGID` が必要です。
     *  - Windows: 呼び出し元に `SeAssignPrimaryTokenPrivilege` などが必要です。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  同じトークンに対する破棄とほかの操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_process_start(const cplat_session_process_options *options,
                                                           cplat_process **process_out, cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_SESSION_SESSION_H */
