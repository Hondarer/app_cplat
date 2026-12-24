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
#include <cplat/base/platform.h>
#include <cplat/crt/path.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/string.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CPLAT_IPC_INTERNAL_DEFAULT_NAMESPACE "cplat-ipc"
#define CPLAT_IPC_INTERNAL_DEFAULT_INSTANCE  "default"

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

#if defined(PLATFORM_LINUX)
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
 *                  USER: cplat-ipc-u\<euid\>-\<ns\>-\<inst\>-\<target\>、CUSTOM: cplat-ipc-c-\<hash\>-\<ns\>-\<target\> です。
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
 *  @details        USER: \<ns\>-u-\<hash\>-\<inst\>-\<target\>、CUSTOM: \<ns\>-c-\<hash\>-\<target\> です。
 *                  USER のハッシュは、呼び出し側のユーザーの一時ディレクトリのパスから求めます。
 *                  名前が格納先に収まらない場合は、`CPLAT_ERR_BUFFER_TOO_SMALL` で失敗します。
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

    cplat_error_clear(detail_out);

    if ((endpoint == NULL) || (resolved_out == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(resolved_out, 0, sizeof(*resolved_out));

    if (endpoint->scope == CPLAT_IPC_SCOPE_SYSTEM)
    {
        /* 共通サービス空間の異ユーザー権限実装は次フェーズ対象のため未サポートとする。 */
        return CPLAT_ERR_UNSUPPORTED;
    }

    if ((endpoint->scope != CPLAT_IPC_SCOPE_USER) && (endpoint->scope != CPLAT_IPC_SCOPE_CUSTOM))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ns = ((endpoint->namespace_name != NULL) && (endpoint->namespace_name[0] != '\0'))
             ? endpoint->namespace_name
             : CPLAT_IPC_INTERNAL_DEFAULT_NAMESPACE;
    inst = ((endpoint->instance_name != NULL) && (endpoint->instance_name[0] != '\0'))
               ? endpoint->instance_name
               : CPLAT_IPC_INTERNAL_DEFAULT_INSTANCE;

    if (!is_valid_token(ns) || !is_valid_token(inst) || !is_valid_token(endpoint->target_name))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if ((endpoint->scope == CPLAT_IPC_SCOPE_CUSTOM) &&
        ((endpoint->custom_dir == NULL) || (endpoint->custom_dir[0] == '\0')))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    resolved_out->scope = endpoint->scope;

#if defined(PLATFORM_LINUX)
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

int cplat_ipc_internal_verify_peer(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                                   cplat_error *detail_out)
{
    cplat_account_id self;
    cplat_account_id peer;
    int rc;

    /*
     * 0 で初期化した識別子どうしは等しいと判定されるため、両方の取得が成功した場合だけ比べる。
     * どちらかを取得できない場合は、同じユーザーと確かめられないため、異なるユーザーと同じく拒否する。
     */
    rc = cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &self, detail_out);
    if (rc == CPLAT_OK)
    {
        rc = ops->conn_get_peer_user(conn, &peer, detail_out);
        if (rc == CPLAT_ERR_WOULD_BLOCK)
        {
            return rc;
        }
    }

    if (rc == CPLAT_ERR_OUT_OF_MEMORY)
    {
        return rc;
    }

    if ((rc != CPLAT_OK) || (cplat_account_id_equals(&self, &peer) == 0))
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    return CPLAT_OK;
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

#if defined(PLATFORM_LINUX)

/* Doxygen コメントは、宣言に記載 */

static int resolve_abstract_name(const cplat_ipc_endpoint *endpoint, const char *ns, const char *inst,
                                 cplat_ipc_internal_resolved_endpoint *resolved_out, cplat_error *detail_out)
{
    int rc;

    if (endpoint->scope == CPLAT_IPC_SCOPE_CUSTOM)
    {
        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address), "cplat-ipc-c-%016llx-%s-%s",
                            (unsigned long long)hash_dir(endpoint->custom_dir), ns, endpoint->target_name);
    }
    else
    {
        cplat_account_id user_id;
        char user_text[CPLAT_ACCOUNT_ID_TEXT_SIZE];

        rc = cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &user_id, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        rc = cplat_account_id_to_string(user_text, sizeof(user_text), &user_id);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address), "cplat-ipc-u%s-%s-%s-%s", user_text,
                            ns, inst, endpoint->target_name);
    }

    if ((rc != CPLAT_OK) || (strlen(resolved_out->address) > CPLAT_IPC_INTERNAL_ABSTRACT_NAME_MAX_LEN))
    {
        resolved_out->address[0] = '\0';
        return CPLAT_ERR_INVALID_ARGUMENT;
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
        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address), "\\\\.\\pipe\\%s-c-%016llx-%s", ns,
                            (unsigned long long)hash_dir(endpoint->custom_dir), endpoint->target_name);
    }
    else
    {
        char temp_dir[CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE];

        rc = cplat_path_get_temp_dir(temp_dir, sizeof(temp_dir), detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        rc = cplat_snprintf(resolved_out->address, sizeof(resolved_out->address), "\\\\.\\pipe\\%s-u-%016llx-%s-%s", ns,
                            (unsigned long long)hash_dir(temp_dir), inst, endpoint->target_name);
    }

    return (rc == CPLAT_OK) ? CPLAT_OK : CPLAT_ERR_BUFFER_TOO_SMALL;
}

#endif /* PLATFORM_ */
