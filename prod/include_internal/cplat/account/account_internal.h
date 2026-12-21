/**
 *******************************************************************************
 *  @file           account_internal.h
 *  @brief          cplat account モジュールの内部の共有宣言を定義します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  起動用のトークンの内部の構造 (セッション向けの印を含む) と、OS ごとの実装の間で共有する関数を宣言します。\n
 *  OS に依存しない識別子の変換を宣言します。\n
 *  これらの変換は OS の関数を呼ばないため、ほかのモジュールの単体テストが
 *  `account_id.c` を取り込んで使えます。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_ACCOUNT_ACCOUNT_INTERNAL_H
#define CPLAT_ACCOUNT_ACCOUNT_INTERNAL_H

#include <cplat/account/account.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/session/session_id.h>

#include <stddef.h>
#include <stdint.h>

#if defined(PLATFORM_LINUX)
    #include <sys/types.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_ */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** 起動用のトークンの実体。公開ヘッダーでは内容を公開しません。 */
    struct cplat_account_token
    {
#if defined(PLATFORM_LINUX)
        uid_t uid;          /**< ユーザーの uid。 */
        gid_t gid;          /**< 主グループの gid。 */
        gid_t *groups;      /**< 補助グループ。確保した配列。 */
        size_t group_count; /**< groups の要素数。 */
        char *name;         /**< USER と LOGNAME の値。 */
        char *home;         /**< HOME の値。 */
        char *shell;        /**< SHELL の値。 */
        char **session_env; /**< セッションの環境変数 (KEY=VALUE、NULL 終端)。なければ NULL。 */
#elif defined(PLATFORM_WINDOWS)
    HANDLE handle; /**< 主トークン。 */
#endif /* PLATFORM_ */

        int session_bound;              /**< 0 以外: セッション向けのトークン。 */
        cplat_session_id bound_session; /**< session_bound が 0 以外の場合の対象のセッション。 */
        uint32_t pad;                   /**< 構造体の末尾の境界合わせ。使いません。 */
    };

    /**
     *  @brief          4 [byte] の数値 (uid または gid) から識別子を作ります。
     *  @param[in]      number 数値。
     *  @param[in]      kind   識別子の種別。USER または GROUP。
     *  @param[out]     id_out 識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @return         @ref CPLAT_OK または @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  `size` は 4、`value` の先頭 4 [byte] はホストのバイト順の数値、残りは 0 になります。
     */
    int cplat_internal_account_id_from_number(uint32_t number, cplat_account_kind kind, cplat_account_id *id_out);

    /**
     *  @brief          識別子から 4 [byte] の数値 (uid または gid) を取り出します。
     *  @param[in]      id         識別子。NULL を渡してはなりません。
     *  @param[out]     number_out 数値の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @return         @ref CPLAT_OK または @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  `kind` が USER と GROUP 以外、または `size` が 4 以外の場合は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     */
    int cplat_internal_account_id_to_number(const cplat_account_id *id, uint32_t *number_out);

    /**
     *  @brief          SID のバイト列から識別子を作ります。
     *  @param[in]      sid       SID のバイト列。NULL を渡してはなりません。
     *  @param[in]      sid_size  @p sid の長さ [byte]。
     *  @param[in]      kind      識別子の種別。USER または GROUP。
     *  @param[out]     id_out    識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @return         @ref CPLAT_OK または @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
     *
     *  OS の関数を使わず、版が 1、副権限の数が 1 以上 15 以下、長さが `8 + 4 * 副権限の数` であることを
     *  確かめます。
     */
    int cplat_internal_account_id_from_sid_bytes(const void *sid, size_t sid_size, cplat_account_kind kind,
                                                 cplat_account_id *id_out);

#if defined(PLATFORM_LINUX)
    /**
     *  @brief          uid から起動用のトークンを作ります。
     *  @param[in]      uid        ユーザーの uid。
     *  @param[out]     token_out  トークンの格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_NOT_FOUND 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_LIMIT_EXCEEDED 、errno に対応する結果コードのいずれかを返します。
     *
     *  `cplat_account_token_from_id` の本体です (account_token_linux.c)。\n
     *  成功時は @ref cplat_account_token_dispose で破棄してください。
     */
    int cplat_internal_account_token_create_from_uid(uid_t uid, cplat_account_token **token_out,
                                                     cplat_error *detail_out);
#elif defined(PLATFORM_WINDOWS)
/**
     *  @brief          主トークンのハンドルを所有するトークンを作ります。
     *  @param[in]      handle    主トークンのハンドル。
     *  @param[out]     token_out トークンの格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY の
     *                  いずれかを返します。
     *
     *  失敗した場合、ハンドルは閉じません。呼び出し側が閉じてください (account_token_windows.c)。
     */
int cplat_internal_account_token_adopt(HANDLE handle, cplat_account_token **token_out);

/**
     *  @brief          LSA でパスワードによるログオンを行い、主トークンを得ます。
     *  @param[in]      name       アカウントの名前 (UTF-8)。書式は `cplat_account_token_windows_logon` と同じ。
     *  @param[in]      password   パスワード (UTF-8)。
     *  @param[in]      logon_sid  NULL でなければ、トークンのグループへ加えるログオン SID。
     *  @param[out]     handle_out 主トークンのハンドルの格納先。検証の後に NULL を格納します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します (account_lsa_windows.c)。
     */
int cplat_internal_account_lsa_logon_password(const char *name, const char *password, PSID logon_sid,
                                              HANDLE *handle_out, cplat_error *detail_out);

/**
     *  @brief          LSA で S4U ログオンを行い、主トークンを得ます。
     *  @param[in]      id         ユーザーの識別子。
     *  @param[in]      logon_sid  NULL でなければ、トークンのグループへ加えるログオン SID。
     *  @param[out]     handle_out 主トークンのハンドルの格納先。検証の後に NULL を格納します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します (account_lsa_windows.c)。
     */
int cplat_internal_account_lsa_logon_s4u(const cplat_account_id *id, PSID logon_sid, HANDLE *handle_out,
                                         cplat_error *detail_out);
#endif /* PLATFORM_ */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_ACCOUNT_ACCOUNT_INTERNAL_H */
