/**
 *******************************************************************************
 *  @file           security_windows.h
 *  @brief          Windows のトークンの識別子と、作成する資源のアクセス制御を扱う内部 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/24
 *  @version        1.0.0
 *
 *  トークンからの識別子の取得、資源を作成するときの DACL の構築、作成した資源の確認を 1 か所にまとめます。\n
 *  Windows 以外では、この宣言は空です。
 *
 *  @par            所有者限定で許可する主体
 *  実行ユーザー、LocalSystem、Administrators の 3 つです。\n
 *  実行ユーザーは、プロセスのトークンのユーザーです。スレッドが別のユーザーを偽装していても変わりません。\n
 *  所有者の権利 (OW) ではなく、実行ユーザーの SID を指定します。昇格したプロセスが作成した資源の所有者は
 *  Administrators になることがあり、所有者の権利では実行ユーザーを確実に含められないためです。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_ACCOUNT_SECURITY_WINDOWS_H
#define CPLAT_ACCOUNT_SECURITY_WINDOWS_H

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>

    #include <stddef.h>

    #ifdef __cplusplus
extern "C"
{
    #endif /* __cplusplus */

    /** DACL に並べる許可の最大数 (実行ユーザー、LocalSystem、Administrators、追加で許可するアカウント)。 */
    #define CPLAT_INTERNAL_SECURITY_ACE_COUNT 4U

    /**
     *  DACL を収める領域の大きさ [byte]。どの SID でも収まります。
     *  ACCESS_ALLOWED_ACE の末尾の SidStart は、SID の先頭の 4 [byte] を兼ねます。
     */
    #define CPLAT_INTERNAL_SECURITY_DACL_SIZE \
        (sizeof(ACL) + (CPLAT_INTERNAL_SECURITY_ACE_COUNT * \
                        (sizeof(ACCESS_ALLOWED_ACE) - sizeof(DWORD) + (size_t)SECURITY_MAX_SID_SIZE)))

    /**
     *  資源の作成に渡すセキュリティ属性と、それが参照する実体。
     *
     *  確保と解放は不要です。\n
     *  メンバーが同じ構造体の中を指すため、複製してはなりません。\n
     *  資源を作成する関数の呼び出しが戻るまで、有効にしておいてください。
     */
    typedef struct cplat_internal_security
    {
        SECURITY_ATTRIBUTES attributes; /**< 作成する関数へ渡す属性。descriptor を指します。ハンドルは継承しません。 */
        SECURITY_DESCRIPTOR descriptor; /**< dacl と、設定した場合は user を指します。 */
        cplat_account_id user;          /**< 実行ユーザーの識別子。 */
        union
        {
            ACL acl;                                       /**< DACL の先頭。 */
            BYTE bytes[CPLAT_INTERNAL_SECURITY_DACL_SIZE]; /**< 領域の大きさを定めます。 */
        } dacl;                                            /**< 許可する主体の一覧。 */
    } cplat_internal_security;

    /**
     *  @brief          トークンからユーザーまたはプライマリ グループの識別子を取得します。
     *  @param[in]      token      トークンのハンドル。TOKEN_QUERY の権利が要ります。
     *  @param[in]      kind       @ref CPLAT_ACCOUNT_KIND_USER または @ref CPLAT_ACCOUNT_KIND_GROUP 。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK 、SID が不正な場合は @ref CPLAT_ERR_UNKNOWN 、
     *                  または OS の失敗に対応する結果コードを返します。
     */
    int cplat_internal_account_id_from_token(HANDLE token, cplat_account_kind kind, cplat_account_id *id_out,
                                             cplat_error *detail_out);

    /**
     *  @brief          実行ユーザー (プロセスのトークンのユーザー) の識別子を取得します。
     *  @param[out]     id_out     識別子の格納先。NULL を渡してはなりません。成功した場合だけ書き換えます。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref cplat_internal_account_id_from_token と同じ結果コードを返します。
     */
    int cplat_internal_account_id_from_process(cplat_account_id *id_out, cplat_error *detail_out);

    /**
     *  @brief          所有者限定のファイルを作成するためのセキュリティ属性を組み立てます。
     *  @param[out]     security   組み立て先。NULL を渡してはなりません。失敗した場合は、作成に使ってはなりません。
     *  @param[in]      set_owner  0 以外の場合は、所有者に実行ユーザーを設定します。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK または OS の失敗に対応する結果コードを返します。
     *
     *  3 つの主体に `FILE_ALL_ACCESS` を許可し、親からの継承を止めます。\n
     *  所有者を設定しない場合、昇格したプロセスが作成したファイルの所有者は Administrators になることがあります。\n
     *  所有者を設定した場合、スレッドが別のユーザーを偽装している間の作成は、`ERROR_INVALID_OWNER` で失敗します。
     */
    int cplat_internal_security_init_owner_only_file(cplat_internal_security *security, int set_owner,
                                                     cplat_error *detail_out);

    /**
     *  @brief          所有者限定の名前付きパイプを作成するためのセキュリティ属性を組み立てます。
     *  @param[out]     security       組み立て先。NULL を渡してはなりません。失敗した場合は、作成に使ってはなりません。
     *  @param[in]      allowed_client 接続を追加で許可するアカウント。NULL の場合は追加しません。
     *  @param[out]     detail_out     エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK または OS の失敗に対応する結果コードを返します。
     *
     *  3 つの主体に `GENERIC_ALL` を許可し、所有者に実行ユーザーを設定します。\n
     *  クライアントは、パイプの所有者でサーバーのユーザーを確かめます。昇格したプロセスと LocalSystem の既定の所有者は
     *  Administrators のため、所有者を必ず設定します。\n
     *  スレッドが別のユーザーを偽装している間の作成は、`ERROR_INVALID_OWNER` で失敗します。
     *
     *  @p allowed_client には、読み書きに要る `FILE_GENERIC_READ | FILE_WRITE_DATA` だけを許可します。\n
     *  `FILE_GENERIC_WRITE` は、パイプのインスタンスを追加で作る権利 (`FILE_CREATE_PIPE_INSTANCE`) を含むため、許可しません。
     *
     *  @see            https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights
     */
    int cplat_internal_security_init_owner_only_pipe(cplat_internal_security *security,
                                                     const cplat_account_id *allowed_client, cplat_error *detail_out);

    /**
     *  @brief          昇格した子プロセスが出力を書き込むパイプのセキュリティ属性を組み立てます。
     *  @param[out]     security   組み立て先。NULL を渡してはなりません。失敗した場合は、作成に使ってはなりません。
     *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
     *  @return         @ref CPLAT_OK または OS の失敗に対応する結果コードを返します。
     *
     *  実行ユーザーと LocalSystem に `GENERIC_ALL`、Administrators に書き込みと属性の読み取りだけを許可します。\n
     *  昇格した子プロセスは、実行ユーザーと異なる管理者で動く場合があるため、Administrators の許可が要ります。
     *  パイプの内容は読ませないため、所有者限定より狭い権限にします。
     */
    int cplat_internal_security_init_elevated_output_pipe(cplat_internal_security *security, cplat_error *detail_out);

    /**
     *  @brief          開いたファイルが所有者限定であることを確かめます。
     *  @param[in]      file        確かめるファイルのハンドル。READ_CONTROL の権利が要ります。
     *  @param[in]      check_owner 0 以外の場合は、所有者が実行ユーザーであることも確かめます。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
     *  @retval         CPLAT_OK                    所有者限定です。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED 所有者限定ではありません。
     *  @retval         CPLAT_ERR_UNSUPPORTED       DACL がありません (FAT など、権限を保持できないファイル システム)。
     *  @return         上記以外は、OS の失敗に対応する結果コードを返します。
     *
     *  DACL が親から継承せず、許可の対象が所有者限定で許可する 3 つの主体だけである場合に、所有者限定とします。\n
     *  拒否の指定は、アクセスできる範囲を広げないため、対象を問いません。
     */
    int cplat_internal_security_verify_owner_only(HANDLE file, int check_owner, cplat_error *detail_out);

    #ifdef __cplusplus
}
    #endif /* __cplusplus */

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_ACCOUNT_SECURITY_WINDOWS_H */
