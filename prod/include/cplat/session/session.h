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
 *  @ref cplat_session_token_open_user と、Windows 専用の `<cplat/session/session_windows.h>` に宣言する
 *  3 関数 (`cplat_session_windows_token_logon()`、`cplat_session_windows_token_from_id()`、
 *  `cplat_session_windows_token_open_elevated()`) が返すトークンは、対象のセッション向けの印 (セッション番号) を
 *  持ちます。\n
 *  @ref cplat_session_process_start は、対象のセッション向けでないトークン (`cplat_account_token_*` で得たものや
 *  別のセッション向けのもの) を受け付けません。\n
 *  Windows でセッション向けのトークンを取得するには、呼び出し元に `SeTcbPrivilege` が必要です。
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

/** @brief 起動先のユーザーのプロファイルと環境変数を用意しない。 */
#define CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT 0x00000001U

    /** @brief セッション上でのプロセスの起動オプション。 */
    typedef struct cplat_session_process_options
    {
        cplat_session_id session_id; /**< 起動先のセッション。 */
        unsigned int flags;          /**< CPLAT_SESSION_PROCESS_FLAG_* の論理和。 */
        unsigned int pad;            /**< アラインメントを明示するパディング。0 を指定する。 */
        const cplat_account_token
            *token;          /**< 起動するユーザーのトークン。対象のセッション向けに取得したもの。 */
        const char *desktop; /**< Windows: デスクトップ名。NULL は "winsta0\\default"。Linux: NULL を指定する。 */
        cplat_process_options
            process; /**< 引数、環境変数、作業ディレクトリ、標準入出力。identity 全体はゼロのままにする。 */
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
     *  @brief          セッションにログイン中のユーザーの通常のトークンを取得します。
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
     *  Windows で昇格したトークンを取得する場合は、`<cplat/session/session_windows.h>` の
     *  `cplat_session_windows_token_open_elevated()` を使用してください。
     *
     *  @par            OS の差
     *  - Linux: セッションのユーザーのトークンに、セッションの環境変数を持たせて返します。
     *  - Windows: `WTSQueryUserToken()` で得たトークンをそのまま返します。
     *
     *  @par            必要な権限
     *  - Windows: 呼び出し元に `SeTcbPrivilege` が必要です (LocalSystem のサービスなど)。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_token_open_user(const cplat_session_id *session_id,
                                                             cplat_account_token **token_out, cplat_error *detail_out);

    /**
     *  @brief          セッション上でプロセスを起動します。
     *  @param[in]      options     起動オプション。NULL を渡してはなりません。
     *  @param[out]     process_out 起動したプロセス ハンドルの格納先。NULL を渡してはなりません。
     *                              検証の後、処理を始める前に NULL を格納します。
     *  @param[out]     stage_out   失敗した段階の格納先。NULL 可。成功した場合は
     *                  @ref CPLAT_PROCESS_START_STAGE_NONE を格納します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時および OS の関数の失敗以外の結果では空の値を格納します。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_UNSUPPORTED 、
     *                  @ref CPLAT_ERR_NOT_FOUND 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、その他の OS の失敗に対応する結果コードの
     *                  いずれかを返します。
     *
     *  @p options または @p process_out が NULL、`session_id` が空または形式不正、`token` が NULL、
     *  `process.identity` 全体がゼロでない、`pad` が 0 でない、`flags` に未定義のビットがある、
     *  Linux で `desktop` が NULL でない場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  対象のセッション向けでないトークン (`cplat_account_token_*` で得たもの、別のセッション向けのもの) の場合は
     *  @ref CPLAT_ERR_PERMISSION_DENIED を返します。段階は @ref CPLAT_PROCESS_START_STAGE_PREPARE です。\n
     *  `process` の `identity` 以外の項目の検査、起動の失敗の戻り値と段階は、@ref cplat_process_start と同じです。\n
     *  両 OS とも @ref cplat_session_token_open_user で得たトークンを使えます。
     *  Windows では、`<cplat/session/session_windows.h>` の 3 関数で得たトークンも使えます。\n
     *
     *  @par            OS の差
     *  - Linux: トークンのユーザーへ ID を切り替え、セッションの環境変数を加えて起動します。
     *    加える環境変数は、`HOME`、`USER`、`LOGNAME`、`SHELL` と、トークンが持つ `XDG_SESSION_ID`、
     *    `XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS`、`DISPLAY` (logind から得られた場合だけ) です。
     *    @ref CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT を指定した場合は、いずれも加えません。\n
     *    `WAYLAND_DISPLAY` と `XAUTHORITY` は logind から得られないため加えません。
     *    GUI の表示に必要な環境変数が不足する場合は、利用側が `env_overrides` で指定してください。\n
     *    Oracle Linux 9.9 (systemd 252) の GNOME で確認した結果は次のとおりです。
     *    Xorg のセッションでは、`DISPLAY` の指定が必要で、`XAUTHORITY` は不要でした。
     *    Wayland のセッションでは、追加の指定なしで表示できました。
     *  - Windows: `CreateProcessAsUserW()` で起動します。
     *    `lpDesktop` に `desktop` (NULL は `winsta0\default`) を指定します。
     *
     *  @par            必要な権限
     *  - Linux: root、または `CAP_SETUID` と `CAP_SETGID` が必要です。
     *  - Windows: 呼び出し元に「プロセス レベル トークンの置き換え」(`SeAssignPrimaryTokenPrivilege`) の
     *    特権が必要です (LocalSystem のサービスなど)。必要な特権がない場合は
     *    @ref CPLAT_ERR_PERMISSION_DENIED を返します。別のユーザーとして起動するだけで、
     *    セッションを指定しない場合は、`<cplat/runtime/process_windows.h>` の
     *    `cplat_process_windows_start_with_logon()` を管理者または一般ユーザーのプロセスから使えます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  同じトークンに対する破棄とほかの操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_session_process_start(const cplat_session_process_options *options,
                                                           cplat_process **process_out,
                                                           cplat_process_start_stage *stage_out,
                                                           cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_SESSION_SESSION_H */
