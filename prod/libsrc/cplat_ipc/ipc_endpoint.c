/**
 *******************************************************************************
 *  @file           ipc_endpoint.c
 *  @brief          論理エンドポイントを検証し、OS ごとの物理アドレスへ解決します。接続相手の確認も行います。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_transport.h>

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/string.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CPLAT_IPC_INTERNAL_DEFAULT_NAMESPACE "cplat-ipc"
#define CPLAT_IPC_INTERNAL_DEFAULT_INSTANCE  "default"

/**
 *  抽象名前空間の名前とパイプの名前の、要素の区切り文字。書式文字列に連結するため、`%` は使えない。
 *  名前空間、インスタンス名、宛先名に使えない文字とし、違う組が同じ名前にならないようにする。
 */
#define CPLAT_IPC_INTERNAL_NAME_SEPARATOR "."

/** 共通サービス空間で、指定がない場合に期待するサーバーのユーザーの文字列表現。 */
#if defined(PLATFORM_WINDOWS)
    /* LocalSystem。see: https://learn.microsoft.com/en-us/windows/win32/secauthz/well-known-sids */
    #define CPLAT_IPC_INTERNAL_DEFAULT_SERVER_USER "S-1-5-18"
#else
    /* root */
    #define CPLAT_IPC_INTERNAL_DEFAULT_SERVER_USER "0"
#endif /* PLATFORM_WINDOWS */

/**
 *  @brief          引数の誤りを詳細エラーへ記録します。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_ERR_INVALID_ARGUMENT` を返します。
 */
static int report_invalid_argument(cplat_error *detail_out);

/**
 *  @brief          識別子が空でなく、`[A-Za-z0-9_-]` だけで構成されているかを判定します。
 *  @param[in]      value 検証する識別子。
 *  @return         有効な識別子なら 1、そうでなければ 0 を返します。
 */
static int is_valid_token(const char *value);

/**
 *  @brief          ディレクトリのパスの 64 ビット FNV-1a ハッシュを計算します。
 *  @param[in]      dir ハッシュを計算するパス (UTF-8)。
 *  @return         64 ビット FNV-1a ハッシュ値を返します。
 *
 *  @details        Windows では、バックスラッシュを `/` とみなして計算し、区切り文字だけが異なるパスを同じ値にします。
 *                  大文字と小文字の違いと、末尾の区切り文字の有無は、異なる値になります。
 */
static uint64_t hash_dir(const char *dir);

/**
 *  @brief          期待するサーバーのユーザーを求めます。
 *  @param[in]      endpoint        論理エンドポイント。
 *  @param[out]     server_user_out 期待するユーザーの格納先。`CPLAT_IPC_SCOPE_SYSTEM` 以外では、未設定にします。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int resolve_server_user(const cplat_ipc_endpoint *endpoint, cplat_account_id *server_user_out);

/**
 *  @brief          自身の実効ユーザーの識別子を文字列で取得します。
 *  @param[out]     text_out   文字列の格納先。
 *  @param[in]      text_size  @p text_out の容量 [byte]。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int own_user_text(char *text_out, size_t text_size, cplat_error *detail_out);

/**
 *  @brief          自身の実効ユーザーの識別子を取得します。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int own_user(cplat_account_id *id_out, cplat_error *detail_out);

/**
 *  @brief          接続相手の確認で、ユーザーの取得の失敗を、呼び出し元へ返す結果コードに置き換えます。
 *  @param[in]      result ユーザーの取得の結果コード。
 *  @return         `CPLAT_ERR_WOULD_BLOCK` と `CPLAT_ERR_OUT_OF_MEMORY` はそのまま、ほかは `CPLAT_ERR_PERMISSION_DENIED` を返します。
 *
 *  @details        ユーザーを取得できない場合は、許してよい相手と確かめられないため、異なるユーザーと同じく拒否します。
 */
static int unidentified_result(int result);

#if defined(PLATFORM_LINUX)
/**
 *  @brief          Linux の共通サービス空間の、ソケット ファイルのパスを解決します。
 *  @param[in]      endpoint     論理エンドポイント。
 *  @param[in]      ns           名前空間。
 *  @param[in]      inst         インスタンス名。
 *  @param[out]     resolved_out 解決したエンドポイントの格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        パスは /run/\<ns\>/\<inst\>/\<target\>/socket です。
 *                  抽象名前空間のソケットには権限を設定できず、だれでも名前を先に使えるため、ソケット ファイルを使います。
 *                  上限 (終端の NUL を除く 107 [byte]) を超える場合は、`CPLAT_ERR_INVALID_ARGUMENT` で失敗します。
 *  @see            https://man7.org/linux/man-pages/man7/unix.7.html
 */
static int resolve_socket_path(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                               cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out);

/**
 *  @brief          Linux の抽象名前空間の名前を解決します。長すぎる場合は CPLAT_ERR_INVALID_ARGUMENT を返します。
 *  @param[in]      endpoint     論理エンドポイント。
 *  @param[in]      ns           名前空間。
 *  @param[in]      inst         インスタンス名。
 *  @param[out]     resolved_out 解決したエンドポイントの格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        Linux の AF_UNIX は抽象名前空間を使い、ディレクトリとファイルを作りません。
 *                  USER: cplat-ipc-u\<euid\>.\<ns\>.\<inst\>.\<target\>、CUSTOM: cplat-ipc-c-\<hash\>.\<ns\>.\<inst\>.\<target\> です。
 *                  名前が上限 (先頭の NUL を除く 107 [byte]) を超える場合は、`CPLAT_ERR_INVALID_ARGUMENT` で失敗します。
 *                  USER の実効 uid の取得に失敗した場合は、その結果コードを返します。
 *  @see            https://man7.org/linux/man-pages/man7/unix.7.html
 */
static int resolve_abstract_name(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                                 cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out);
#elif defined(PLATFORM_WINDOWS)
/**
 *  @brief          Windows の名前付きパイプの名前を解決します。
 *  @param[in]      endpoint     論理エンドポイント。
 *  @param[in]      ns           名前空間。
 *  @param[in]      inst         インスタンス名。
 *  @param[out]     resolved_out 解決したエンドポイントの格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        USER: \<ns\>.u.\<SID\>.\<inst\>.\<target\>、CUSTOM: \<ns\>.c.\<hash\>.\<inst\>.\<target\>、
 *                  SYSTEM: \<ns\>.s.\<inst\>.\<target\> です。
 *                  USER の SID は、呼び出し側の実効ユーザーです。環境変数とログオンによらず、ユーザーだけで名前が決まります。
 *                  名前が上限 (先頭の `\\.\pipe` と、続く区切りを含む 256 文字) を超える場合は、`CPLAT_ERR_INVALID_ARGUMENT` で失敗します。
 *                  USER の実効ユーザーの取得に失敗した場合は、その結果コードを返します。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/ipc/pipe-names
 */
static int resolve_pipe_name(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                             cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out);
#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_endpoint_resolve(const cplat_ipc_endpoint *endpoint,
                                        cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out)
{
    const char *ns;
    const char *inst;
    int rc;

    cplat_error_clear(detail_out);

    if ((endpoint == NULL) || (resolved_out == NULL))
    {
        return report_invalid_argument(detail_out);
    }

    memset(resolved_out, 0, sizeof(*resolved_out));

    if ((endpoint->scope != CPLAT_IPC_SCOPE_USER) && (endpoint->scope != CPLAT_IPC_SCOPE_SYSTEM) &&
        (endpoint->scope != CPLAT_IPC_SCOPE_CUSTOM))
    {
        return report_invalid_argument(detail_out);
    }

    ns = ((endpoint->namespace_name != NULL) && (endpoint->namespace_name[0] != '\0'))
             ? endpoint->namespace_name
             : CPLAT_IPC_INTERNAL_DEFAULT_NAMESPACE;
    inst = ((endpoint->instance_name != NULL) && (endpoint->instance_name[0] != '\0'))
               ? endpoint->instance_name
               : CPLAT_IPC_INTERNAL_DEFAULT_INSTANCE;

    if (!is_valid_token(ns) || !is_valid_token(inst) || !is_valid_token(endpoint->target_name))
    {
        return report_invalid_argument(detail_out);
    }

    if ((endpoint->scope == CPLAT_IPC_SCOPE_CUSTOM) &&
        ((endpoint->custom_dir == NULL) || (endpoint->custom_dir[0] == '\0')))
    {
        return report_invalid_argument(detail_out);
    }

    rc = resolve_server_user(endpoint, &resolved_out->server_user);
    if (rc != CPLAT_OK)
    {
        return report_invalid_argument(detail_out);
    }

    resolved_out->scope = endpoint->scope;

#if defined(PLATFORM_LINUX)
    if (endpoint->scope == CPLAT_IPC_SCOPE_SYSTEM)
    {
        return resolve_socket_path(endpoint, ns, inst, resolved_out, detail_out);
    }

    return resolve_abstract_name(endpoint, ns, inst, resolved_out, detail_out);
#elif defined(PLATFORM_WINDOWS)
    return resolve_pipe_name(endpoint, ns, inst, resolved_out, detail_out);
#else  /* !PLATFORM_LINUX && !PLATFORM_WINDOWS */
    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_transport_get_ops(const cplat_ipc_internal_transport_ops **ops_out, cplat_error *detail_out)
{
    cplat_error_clear(detail_out);

    if (ops_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

#if defined(PLATFORM_LINUX)
    *ops_out = cplat_ipc_internal_transport_unix_linux_ops();

    return CPLAT_OK;
#elif defined(PLATFORM_WINDOWS)
    *ops_out = cplat_ipc_internal_transport_pipe_windows_ops();

    return CPLAT_OK;
#else  /* !PLATFORM_LINUX && !PLATFORM_WINDOWS */
    *ops_out = NULL;

    return CPLAT_ERR_UNSUPPORTED;
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_verify_own_user(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_error *detail_out)
{
    cplat_account_id self;
    int rc;

    cplat_error_clear(detail_out);

    if (resolved->scope != CPLAT_IPC_SCOPE_SYSTEM)
    {
        return CPLAT_OK;
    }

    rc = own_user(&self, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if (cplat_account_id_equals(&self, &resolved->server_user) == 0)
    {
        cplat_error_capture_errno(detail_out, EACCES);
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_verify_server(const cplat_ipc_internal_transport_ops *ops,
                                     cplat_ipc_internal_transport_conn *conn,
                                     const cplat_ipc_internal_resolved_endpoint *resolved, cplat_error *detail_out)
{
    cplat_account_id expected = resolved->server_user;
    cplat_account_id peer;
    int rc = CPLAT_OK;

    /* 0 で初期化した識別子どうしは等しいと判定されるため、両方の取得が成功した場合だけ比べる。 */
    if (resolved->scope != CPLAT_IPC_SCOPE_SYSTEM)
    {
        rc = own_user(&expected, detail_out);
    }

    if (rc == CPLAT_OK)
    {
        rc = ops->conn_get_peer_user(conn, &peer, detail_out);
    }

    if (rc != CPLAT_OK)
    {
        return unidentified_result(rc);
    }

    return (cplat_account_id_equals(&expected, &peer) != 0) ? CPLAT_OK : CPLAT_ERR_PERMISSION_DENIED;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_verify_client(const cplat_ipc_internal_transport_ops *ops,
                                     cplat_ipc_internal_transport_conn *conn,
                                     const cplat_ipc_internal_resolved_endpoint *resolved, cplat_account_id *peer_out,
                                     cplat_error *detail_out)
{
    cplat_account_id self;
    cplat_account_id peer;
    int rc = CPLAT_OK;

    memset(&self, 0, sizeof(self));
    memset(&peer, 0, sizeof(peer));

    /* 0 で初期化した識別子どうしは等しいと判定されるため、両方の取得が成功した場合だけ比べる。 */
    if (resolved->scope != CPLAT_IPC_SCOPE_SYSTEM)
    {
        rc = own_user(&self, detail_out);
    }

    if (rc == CPLAT_OK)
    {
        rc = ops->conn_get_peer_user(conn, &peer, detail_out);
    }

    if (rc != CPLAT_OK)
    {
        return unidentified_result(rc);
    }

    /* 共通サービス空間では、接続を許すかを、OS がソケット ファイルまたはパイプの権限で判定済みである。 */
    if ((resolved->scope != CPLAT_IPC_SCOPE_SYSTEM) && (cplat_account_id_equals(&self, &peer) == 0))
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    *peer_out = peer;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int report_invalid_argument(cplat_error *detail_out)
{
    cplat_error_capture_errno(detail_out, EINVAL);

    return CPLAT_ERR_INVALID_ARGUMENT;
}

/* Doxygen コメントは、宣言に記載 */

static int is_valid_token(const char *value)
{
    size_t i;

    if ((value == NULL) || (value[0] == '\0'))
    {
        return 0;
    }

    for (i = 0U; value[i] != '\0'; ++i)
    {
        char ch = value[i];
        int is_alpha = ((ch >= 'a') && (ch <= 'z')) || ((ch >= 'A') && (ch <= 'Z'));
        int is_digit = (ch >= '0') && (ch <= '9');
        int is_sym = (ch == '-') || (ch == '_');

        if (!is_alpha && !is_digit && !is_sym)
        {
            return 0;
        }
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static uint64_t hash_dir(const char *dir)
{
    uint64_t hash = 14695981039346656037ULL;
    size_t i;

    for (i = 0U; dir[i] != '\0'; ++i)
    {
        char ch = dir[i];

#if defined(PLATFORM_WINDOWS)
        /* UTF-8 の 2 バイト目以降に 0x5C は現れないため、バイト単位で置き換えられる。 */
        if (ch == '\\')
        {
            ch = '/';
        }
#endif /* PLATFORM_WINDOWS */

        hash ^= (uint64_t)(unsigned char)ch;
        hash *= 1099511628211ULL;
    }

    return hash;
}

/* Doxygen コメントは、宣言に記載 */

static int resolve_server_user(const cplat_ipc_endpoint *endpoint, cplat_account_id *server_user_out)
{
    if (endpoint->scope != CPLAT_IPC_SCOPE_SYSTEM)
    {
        return (endpoint->server_user.kind == CPLAT_ACCOUNT_KIND_NONE) ? CPLAT_OK : CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (endpoint->server_user.kind == CPLAT_ACCOUNT_KIND_NONE)
    {
        return cplat_account_id_from_string(server_user_out, CPLAT_IPC_INTERNAL_DEFAULT_SERVER_USER,
                                            CPLAT_ACCOUNT_KIND_USER);
    }

    if (endpoint->server_user.kind != CPLAT_ACCOUNT_KIND_USER)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *server_user_out = endpoint->server_user;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int own_user_text(char *text_out, size_t text_size, cplat_error *detail_out)
{
    cplat_account_id user;
    int rc;

    rc = own_user(&user, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    return cplat_account_id_to_string(text_out, text_size, &user);
}

/* Doxygen コメントは、宣言に記載 */

static int own_user(cplat_account_id *id_out, cplat_error *detail_out)
{
    return cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, id_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int unidentified_result(int result)
{
    if ((result == CPLAT_ERR_WOULD_BLOCK) || (result == CPLAT_ERR_OUT_OF_MEMORY))
    {
        return result;
    }

    return CPLAT_ERR_PERMISSION_DENIED;
}

#if defined(PLATFORM_LINUX)

/* Doxygen コメントは、宣言に記載 */

static int resolve_socket_path(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                               cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out)
{
    const int rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address), "/run/%s/%s/%s/socket", ns,
                                  inst, endpoint->target_name);

    if ((rc != CPLAT_OK) || (strlen(resolved_out->address) > CPLAT_IPC_INTERNAL_SOCKET_PATH_MAX_LEN))
    {
        resolved_out->address[0] = '\0';
        return report_invalid_argument(detail_out);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int resolve_abstract_name(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                                 cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out)
{
    int rc;

    if (endpoint->scope == CPLAT_IPC_SCOPE_CUSTOM)
    {
        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address),
                            "cplat-ipc-c-%016llx" CPLAT_IPC_INTERNAL_NAME_SEPARATOR
                            "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s",
                            (unsigned long long)hash_dir(endpoint->custom_dir), ns, inst, endpoint->target_name);
    }
    else
    {
        char user_text[CPLAT_ACCOUNT_ID_TEXT_SIZE];

        rc = own_user_text(user_text, sizeof(user_text), detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address),
                            "cplat-ipc-u%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR
                            "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s",
                            user_text, ns, inst, endpoint->target_name);
    }

    if ((rc != CPLAT_OK) || (strlen(resolved_out->address) > CPLAT_IPC_INTERNAL_ABSTRACT_NAME_MAX_LEN))
    {
        resolved_out->address[0] = '\0';
        return report_invalid_argument(detail_out);
    }

    return CPLAT_OK;
}

#elif defined(PLATFORM_WINDOWS)

/* Doxygen コメントは、宣言に記載 */

static int resolve_pipe_name(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                             cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out)
{
    int rc;

    if (endpoint->scope == CPLAT_IPC_SCOPE_CUSTOM)
    {
        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address),
                            "\\\\.\\pipe\\%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "c" CPLAT_IPC_INTERNAL_NAME_SEPARATOR
                            "%016llx" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s",
                            ns, (unsigned long long)hash_dir(endpoint->custom_dir), inst, endpoint->target_name);
    }
    else if (endpoint->scope == CPLAT_IPC_SCOPE_SYSTEM)
    {
        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address),
                            "\\\\.\\pipe\\%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR
                            "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s",
                            ns, inst, endpoint->target_name);
    }
    else
    {
        char user_text[CPLAT_ACCOUNT_ID_TEXT_SIZE];

        rc = own_user_text(user_text, sizeof(user_text), detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address),
                            "\\\\.\\pipe\\%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "u" CPLAT_IPC_INTERNAL_NAME_SEPARATOR
                            "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s" CPLAT_IPC_INTERNAL_NAME_SEPARATOR "%s",
                            ns, user_text, inst, endpoint->target_name);
    }

    /* 名前に使えるのは ASCII だけのため、バイト数は文字数と等しい。 */
    if ((rc != CPLAT_OK) || (strlen(resolved_out->address) > CPLAT_IPC_INTERNAL_PIPE_NAME_MAX_LEN))
    {
        resolved_out->address[0] = '\0';
        return report_invalid_argument(detail_out);
    }

    return CPLAT_OK;
}

#endif /* PLATFORM_ */
