/**
 *******************************************************************************
 *  @file           ipc_client.c
 *  @brief          汎用 IPC の単発接続と持続接続のクライアントを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_protocol.h>
#include <cplat_ipc/ipc_transport.h>

#include <cplat/crt/stdlib.h>
#include <cplat/sync/sync.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct cplat_ipc_client
{
    cplat_ipc_internal_resolved_endpoint resolved;
    const cplat_ipc_internal_transport_ops *ops;
    cplat_ipc_internal_transport_conn *conn;
    cplat_local_lock *lock;
    uint64_t next_request_id;
};

/**
 *  @brief          タイムアウト指定が、待機規約で許される値かを検証します。
 *  @param[in]      timeout 待機時間。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int validate_timeout(cplat_timespan timeout);

/**
 *  @brief          要求と応答のバッファーの指定を検証します。
 *  @param[in]      request_data      要求ペイロード。
 *  @param[in]      request_size      要求ペイロード長 [byte]。
 *  @param[in]      response_buffer   応答ペイロードの格納先。
 *  @param[in]      response_size     @p response_buffer の容量 [byte]。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int validate_call_args(const void *request_data, size_t request_size, void *response_buffer,
                              size_t response_size);

/**
 *  @brief          サーバーへ接続し、相手が自身と同じユーザーであることを確かめます。
 *  @param[in]      ops        トランスポートの操作テーブル。
 *  @param[in]      resolved   解決済みのエンドポイント。
 *  @param[in]      deadline   単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     conn_out   接続の格納先。成功した場合だけ書き換えます。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        相手を確かめられない場合は、接続を閉じて `CPLAT_ERR_PERMISSION_DENIED` を返します。
 *                  確認を省かないよう、接続するすべての処理がこの関数を使います。
 */
static int connect_to_peer(const cplat_ipc_internal_transport_ops *ops,
                           const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                           cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out);

/**
 *  @brief          1 回の要求と応答を行い、接続を再利用できるかを @p reusable_out へ格納します。
 *  @param[in]      ops               トランスポートの操作テーブル。
 *  @param[in]      conn              対象の接続。
 *  @param[in]      request_id        要求番号。
 *  @param[in]      method_id         メソッド ID。
 *  @param[in]      request_data      要求ペイロード。
 *  @param[in]      request_size      要求ペイロード長 [byte]。
 *  @param[out]     response_buffer   応答ペイロードの格納先。
 *  @param[in]      response_size     @p response_buffer の容量 [byte]。
 *  @param[out]     response_size_out 応答ペイロード長 [byte] の格納先。
 *  @param[out]     status_out        処理側の結果コードの格納先。NULL 可。
 *  @param[in]      deadline          単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     reusable_out      接続を再利用できる場合に 1 を格納する先。
 *  @param[out]     detail_out        詳細エラーの格納先。NULL 可。
 *  @return         IPC 層の結果 (`CPLAT_OK` または `CPLAT_ERR_*`) を返します。処理側の結果は @p status_out へ格納します。
 *
 *  @details        接続を再利用できるのは、正しいフレームの応答を受け取った場合だけです。
 */
static int exchange(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                    uint64_t request_id, uint32_t method_id, const void *request_data, size_t request_size,
                    void *response_buffer, size_t response_size, size_t *response_size_out, int *status_out,
                    cplat_deadline deadline, int *reusable_out, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_call(const cplat_ipc_endpoint *endpoint, uint32_t method_id, const void *request_data,
                                 size_t request_size, void *response_buffer, size_t response_size,
                                 size_t *response_size_out, int *status_out, cplat_timespan timeout,
                                 cplat_error *detail_out)
{
    cplat_ipc_internal_resolved_endpoint resolved;
    const cplat_ipc_internal_transport_ops *ops = NULL;
    cplat_ipc_internal_transport_conn *conn = NULL;
    cplat_deadline deadline;
    int reusable = 0;
    int rc;

    cplat_error_clear(detail_out);

    if (response_size_out != NULL)
    {
        *response_size_out = 0U;
    }

    if ((endpoint == NULL) || (validate_timeout(timeout) != CPLAT_OK))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    rc = validate_call_args(request_data, request_size, response_buffer, response_size);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* 呼び出し全体の期限を 1 回だけ計算し、接続、送信、受信の各段階へ渡す。 */
    rc = cplat_deadline_from_timespan(&timeout, &deadline);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_ipc_internal_endpoint_resolve(endpoint, &resolved, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_ipc_internal_transport_get_ops(resolved.backend, &ops, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = connect_to_peer(ops, &resolved, deadline, &conn, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = exchange(ops, conn, 1U, method_id, request_data, request_size, response_buffer, response_size,
                  response_size_out, status_out, deadline, &reusable, detail_out);
    ops->conn_close(conn);

    return rc;
}

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_client_open(const cplat_ipc_endpoint *endpoint, cplat_timespan timeout,
                                        cplat_ipc_client **client_out, cplat_error *detail_out)
{
    cplat_ipc_client *client = NULL;
    cplat_deadline deadline;
    int rc;

    cplat_error_clear(detail_out);

    if (client_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *client_out = NULL;

    if ((endpoint == NULL) || (validate_timeout(timeout) != CPLAT_OK))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    rc = cplat_deadline_from_timespan(&timeout, &deadline);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    client = (cplat_ipc_client *)cplat_calloc(1U, sizeof(*client));
    if (client == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    rc = cplat_ipc_internal_endpoint_resolve(endpoint, &client->resolved, detail_out);
    if (rc == CPLAT_OK)
    {
        rc = cplat_ipc_internal_transport_get_ops(client->resolved.backend, &client->ops, detail_out);
    }

    if (rc != CPLAT_OK)
    {
        cplat_free(client);
        return rc;
    }

    rc = cplat_local_lock_create(&client->lock);
    if (rc != CPLAT_OK)
    {
        cplat_free(client);
        return rc;
    }

    rc = connect_to_peer(client->ops, &client->resolved, deadline, &client->conn, detail_out);
    if (rc != CPLAT_OK)
    {
        cplat_local_lock_dispose(client->lock);
        cplat_free(client);
        return rc;
    }

    client->next_request_id = 1U;
    *client_out = client;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_client_call(cplat_ipc_client *client, uint32_t method_id, const void *request_data,
                                        size_t request_size, void *response_buffer, size_t response_size,
                                        size_t *response_size_out, int *status_out, cplat_timespan timeout,
                                        cplat_error *detail_out)
{
    cplat_deadline deadline;
    int reusable = 0;
    int rc;

    cplat_error_clear(detail_out);

    if (response_size_out != NULL)
    {
        *response_size_out = 0U;
    }

    if ((client == NULL) || (validate_timeout(timeout) != CPLAT_OK))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    rc = validate_call_args(request_data, request_size, response_buffer, response_size);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_deadline_from_timespan(&timeout, &deadline);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    cplat_local_lock_lock(client->lock, cplat_timespan_infinity());

    /* 接続が生きているように見えても、送信の前に相手の切断を確かめ、切断されていれば接続し直す。 */
    if ((client->conn != NULL) && (client->ops->conn_peer_alive(client->conn) == 0))
    {
        client->ops->conn_close(client->conn);
        client->conn = NULL;
    }

    if (client->conn == NULL)
    {
        rc = connect_to_peer(client->ops, &client->resolved, deadline, &client->conn, detail_out);
        if (rc != CPLAT_OK)
        {
            cplat_local_lock_unlock(client->lock);
            return rc;
        }

        client->next_request_id = 1U;
    }

    rc = exchange(client->ops, client->conn, client->next_request_id, method_id, request_data, request_size,
                  response_buffer, response_size, response_size_out, status_out, deadline, &reusable, detail_out);
    client->next_request_id++;

    /* IPC 層の失敗で終わった接続は、要求と応答がずれる原因になるため閉じる。失敗した要求は再送しない。 */
    if (reusable == 0)
    {
        client->ops->conn_close(client->conn);
        client->conn = NULL;
    }
    else
    {
        client->ops->conn_end_waits(client->conn);
    }

    cplat_local_lock_unlock(client->lock);

    return rc;
}

/* Doxygen コメントは、宣言に記載 */

void CPLAT_IPC_API cplat_ipc_client_close(cplat_ipc_client *client)
{
    if (client == NULL)
    {
        return;
    }

    if ((client->ops != NULL) && (client->conn != NULL))
    {
        client->ops->conn_close(client->conn);
    }

    if (client->lock != NULL)
    {
        cplat_local_lock_dispose(client->lock);
    }

    cplat_free(client);
}

/* Doxygen コメントは、宣言に記載 */

static int validate_timeout(cplat_timespan timeout)
{
    if (cplat_timespan_is_valid_timeout(timeout))
    {
        return CPLAT_OK;
    }

    return CPLAT_ERR_INVALID_ARGUMENT;
}

/* Doxygen コメントは、宣言に記載 */

static int validate_call_args(const void *request_data, size_t request_size, void *response_buffer,
                              size_t response_size)
{
    if ((request_size > 0U) && (request_data == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if ((response_size > 0U) && (response_buffer == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (request_size > CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE)
    {
        return CPLAT_ERR_LIMIT_EXCEEDED;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int connect_to_peer(const cplat_ipc_internal_transport_ops *ops,
                           const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                           cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out)
{
    cplat_ipc_internal_transport_conn *conn = NULL;
    int rc;

    rc = ops->client_connect(resolved, deadline, &conn, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_ipc_internal_verify_peer(ops, conn, detail_out);
    if (rc != CPLAT_OK)
    {
        ops->conn_close(conn);

        /* クライアントは要求を送るまで何も受け取らないため、後で確かめ直さず、確かめられない相手として扱う。 */
        return (rc == CPLAT_ERR_WOULD_BLOCK) ? CPLAT_ERR_PERMISSION_DENIED : rc;
    }

    *conn_out = conn;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int exchange(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                    uint64_t request_id, uint32_t method_id, const void *request_data, size_t request_size,
                    void *response_buffer, size_t response_size, size_t *response_size_out, int *status_out,
                    cplat_deadline deadline, int *reusable_out, cplat_error *detail_out)
{
    cplat_ipc_internal_frame_header req_hdr;
    cplat_ipc_internal_frame_header resp_hdr;
    int rc;

    *reusable_out = 0;

    req_hdr.magic = CPLAT_IPC_INTERNAL_FRAME_MAGIC;
    req_hdr.version = CPLAT_IPC_INTERNAL_FRAME_VERSION;
    req_hdr.flags = CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST;
    req_hdr.request_id = request_id;
    req_hdr.method_id = method_id;
    req_hdr.status_code = CPLAT_OK;
    req_hdr.payload_size = (uint32_t)request_size;
    req_hdr.reserved = 0U;

    rc = cplat_ipc_internal_frame_send(ops, conn, &req_hdr, request_data, deadline, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    memset(&resp_hdr, 0, sizeof(resp_hdr));
    rc = cplat_ipc_internal_frame_recv_response(ops, conn, request_id, method_id, CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE,
                                                &resp_hdr, response_buffer, response_size, deadline, detail_out);
    if (rc == CPLAT_ERR_BUFFER_TOO_SMALL)
    {
        *reusable_out = 1;

        if (response_size_out != NULL)
        {
            *response_size_out = (size_t)resp_hdr.payload_size;
        }

        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    if (rc != CPLAT_OK)
    {
        return rc;
    }

    *reusable_out = 1;

    if (response_size_out != NULL)
    {
        *response_size_out = (size_t)resp_hdr.payload_size;
    }

    /* サーバーの IPC 層が処理側を呼ばずに返した判定は、関数の戻り値として返す。 */
    if ((resp_hdr.flags & CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT) != 0U)
    {
        if (resp_hdr.status_code == CPLAT_OK)
        {
            *reusable_out = 0;
            return CPLAT_ERR_CORRUPT_DATA;
        }

        return (int)resp_hdr.status_code;
    }

    if (status_out != NULL)
    {
        *status_out = (int)resp_hdr.status_code;
    }

    return CPLAT_OK;
}
