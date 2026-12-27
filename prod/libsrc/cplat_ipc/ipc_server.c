/**
 *******************************************************************************
 *  @file           ipc_server.c
 *  @brief          汎用 IPC サーバーの待ち受け、フレームの組み立て、ワーカーによる要求の処理、停止を実装します。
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

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/crt/stdlib.h>
#include <cplat/sync/sync.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CPLAT_IPC_INTERNAL_MAX_EVENT_BATCH 32U

/* 拒否した要求のペイロードを読み捨てるときに、1 回で受け取る上限 (バイト)。 */
#define CPLAT_IPC_INTERNAL_DISCARD_CHUNK_SIZE 256U

/* ユーザーごとの最大同時接続数の既定値を求めるときに、最大同時接続数を割る値。 */
#define CPLAT_IPC_INTERNAL_DEFAULT_USER_SHARE 4U

static const cplat_timespan k_idle_sweep_slice = {0, 100000000};

typedef struct cplat_ipc_internal_handler_entry
{
    uint32_t method_id;
    uint32_t pad;
    cplat_ipc_handler_fn handler;
    void *user_context;
} cplat_ipc_internal_handler_entry;

/* 接続ごとの状態。受信中の状態は、ワーカーへ渡すまで I/O スレッドだけが操作する。 */
typedef struct cplat_ipc_internal_conn_slot
{
    cplat_ipc_internal_transport_conn *conn;
    cplat_monotonic_time last_activity_time;
    cplat_monotonic_time rx_start_time;
    uint8_t *payload;
    cplat_ipc_internal_frame_header header;
    uint8_t header_raw[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE];
    uint32_t header_got;
    uint32_t payload_got;
    int header_done;
    int prefix_checked;
    int rx_started;
    int in_use;
    int in_worker;
    int reject_status; /* 受信中の要求へ返す IPC 層の判定。CPLAT_OK 以外の間は、ペイロードを読み捨てる。 */
    int discarding;    /* 版の不一致の応答を送り、送信側を閉じた後は 1。相手が閉じるまで受信を読み捨てる。 */
    int peer_verified; /* 相手が通信してよいユーザーであることを確かめた後は 1。0 の間は、受信したデータを解釈しない。 */
    int has_received;  /* 接続してから 1 [byte] 以上を受け取った後は 1。 */
    cplat_account_id peer_user; /* 確かめた相手のユーザー。peer_verified が 0 の間は未設定。 */
} cplat_ipc_internal_conn_slot;

typedef struct cplat_ipc_internal_worker_ctx
{
    struct cplat_ipc_server *server;
    uint8_t *response_buffer;
} cplat_ipc_internal_worker_ctx;

struct cplat_ipc_server
{
    cplat_ipc_internal_resolved_endpoint resolved;
    cplat_ipc_server_options options;
    cplat_timespan idle_timeout; /**< 解決後の持続接続アイドル切断期限。 */
    cplat_timespan io_timeout;   /**< 解決後の 1 要求の送受信タイムアウト。 */
    const cplat_ipc_internal_transport_ops *ops;
    cplat_ipc_internal_transport_listener *listener;
    cplat_ipc_internal_transport_reactor *reactor;

    cplat_local_lock *lock;
    cplat_condvar *queue_cv;

    cplat_ipc_internal_handler_entry handlers[CPLAT_IPC_MAX_HANDLERS];
    size_t handler_count;

    cplat_ipc_internal_conn_slot *slots;
    uint32_t active_connections;
    uint32_t queue_head;
    uint32_t queue_tail;
    uint32_t queue_count;
    cplat_ipc_internal_conn_slot **work_queue;

    cplat_thread *io_thread;
    cplat_thread **worker_threads;
    cplat_ipc_internal_worker_ctx *worker_ctxs;

    int started;
    int stopping;
};

/**
 *  @brief          I/O スレッドとして、接続の受け付け、フレームの受信、アイドル切断を行います。
 *  @param[in]      arg スレッドの引数。
 */
static void io_loop_thread(void *arg);

/**
 *  @brief          ワーカー スレッドとして、フレームがそろった要求を処理します。
 *  @param[in]      arg スレッドの引数。
 */
static void worker_thread(void *arg);

/**
 *  @brief          受け付けた接続を空きスロットへ登録し、監視対象にします。
 *  @param[in,out]  server        対象のサーバー。
 *  @param[in]      accepted_conn 受け付けた接続。
 *
 *  @details        通信できないユーザーの接続、相手を確かめられない接続、ユーザーごとの上限を超えた接続は、スロットを使わずに閉じます。
 *                  データを受け取るまで相手を識別できない接続は、確かめる前の接続として登録します。
 */
static void handle_accept_event(cplat_ipc_server *server, cplat_ipc_internal_transport_conn *accepted_conn);

/**
 *  @brief          読み取り可能な接続からフレームを組み立て、そろったらワーカーへ渡します。
 *  @param[in,out]  server 対象のサーバー。
 *  @param[in,out]  slot   対象の接続のスロット。
 *
 *  @details        I/O スレッドが、非ブロッキングでフレームを組み立てます。
 *                  フレームがそろわない場合は、監視対象へ戻します。
 *                  確かめる前の接続は、受信したデータを解釈する前に相手を確かめます。確かめられない接続と、
 *                  ユーザーごとの上限を超えた接続は、何も送らずに閉じます。
 */
static void handle_readable_event(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot);

/**
 *  @brief          あるユーザーの接続が、ユーザーごとの上限に達しているかを判定します (ロック保持中に呼びます)。
 *  @param[in]      server    対象のサーバー。
 *  @param[in]      peer_user 判定するユーザー。
 *  @return         上限に達している場合は 1、それ以外は 0 を返します。
 *
 *  @details        `CPLAT_IPC_SCOPE_SYSTEM` だけで判定し、ほかのスコープでは常に 0 を返します。
 *                  数えるのは、相手を確かめた接続だけです。
 */
static int user_limit_reached_locked(const cplat_ipc_server *server, const cplat_account_id *peer_user);

/**
 *  @brief          受信できる分だけフレームを受信し、そろったかを返します。
 *  @param[in,out]  server       対象のサーバー。
 *  @param[in,out]  slot         対象の接続のスロット。
 *  @param[out]     complete_out フレームがそろった場合に 1 を格納する先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        失敗した接続は、呼び出し側が閉じます。
 *                  拒否した要求は、ペイロードを最後まで読み捨ててから判定の応答を送り、その判定を返します。
 *                  版だけが異なる要求は、版の不一致の応答を送って送信側を閉じ、接続を読み捨て中にします。
 *                  読み捨て中の接続は、受信したデータを解釈せずに捨て、相手が閉じたことか受信の失敗を返します。
 */
static int receive_frame_step(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot, int *complete_out);

/**
 *  @brief          そろったヘッダーを検証し、ペイロードの領域を確保します。
 *  @param[in,out]  server 対象のサーバー。
 *  @param[in,out]  slot   対象の接続のスロット。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        確保する領域は、検証済みのペイロード長だけです。
 *                  確保に失敗した場合は、ペイロードを読み捨ててから `CPLAT_ERR_OUT_OF_MEMORY` を返すよう、
 *                  拒否の判定を記録して `CPLAT_OK` を返します。
 */
static int finish_header(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot);

/**
 *  @brief          IPC 層の判定の応答 (ペイロードなし) を、待たずに送ります。
 *  @param[in,out]  server      対象のサーバー。
 *  @param[in,out]  slot        対象の接続のスロット。
 *  @param[in]      request_id  要求番号。
 *  @param[in]      method_id   メソッド ID。
 *  @param[in]      status_code 返す結果コード。
 *
 *  @details        期限なしで送ります。
 *                  送れない場合は、何もしません。
 */
static void send_ipc_result(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot, uint64_t request_id,
                            uint32_t method_id, int status_code);

/**
 *  @brief          そろった要求を処理側の関数で処理し、応答を送ります。
 *  @param[in,out]  server 対象のサーバー。
 *  @param[in]      ctx    ワーカーのコンテキスト。
 *  @param[in,out]  slot   対象の接続のスロット。
 */
static void process_request(cplat_ipc_server *server, cplat_ipc_internal_worker_ctx *ctx,
                            cplat_ipc_internal_conn_slot *slot);

/**
 *  @brief          処理を終えた接続を監視対象へ戻すか、閉じます (ロック保持中に呼びます)。
 *  @param[in,out]  server     対象のサーバー。
 *  @param[in,out]  slot       対象の接続のスロット。
 *  @param[in]      keep_alive 0 以外なら接続を使い続ける。
 *
 *  @details        失敗した接続と、停止中は閉じます。
 */
static void finish_request_locked(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot, int keep_alive);

/**
 *  @brief          接続の受信状態を初期化し、ペイロードの領域を解放します。
 *  @param[in,out]  slot 対象の接続のスロット。
 */
static void reset_rx_state(cplat_ipc_internal_conn_slot *slot);

/**
 *  @brief          フレームがそろった接続をワーカーの待ち行列へ入れます (ロック保持中に呼びます)。
 *  @param[in,out]  server 対象のサーバー。
 *  @param[in,out]  slot   対象の接続のスロット。
 */
static void enqueue_slot_locked(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot);

/**
 *  @brief          接続を閉じ、スロットを空きに戻します (ロック保持中に呼びます)。
 *  @param[in,out]  server 対象のサーバー。
 *  @param[in,out]  slot   対象の接続のスロット。
 */
static void release_slot_locked(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot);

/**
 *  @brief          アイドル期限と送受信期限を過ぎた接続を閉じます。
 *  @param[in,out]  server 対象のサーバー。
 *
 *  @details        受信中でない接続は `idle_timeout`、受信が始まったのにフレームがそろわない接続は `io_timeout` で、I/O スレッドが閉じます。
 *                  版の不一致の応答の後に読み捨て中の接続も、受信の開始から `io_timeout` で閉じます。
 *                  `CPLAT_IPC_SCOPE_SYSTEM` では、まだ何も受け取っていない接続も、`io_timeout` で閉じます。
 *                  ワーカーが処理中の接続は対象外です。
 */
static void sweep_idle_connections(cplat_ipc_server *server);

/**
 *  @brief          スレッドの終了を期限まで待ちます。
 *  @param[in,out]  thread      待つスレッドのハンドル。終了した場合は NULL にする。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        期限を過ぎた場合は、`CPLAT_ERR_TIMEOUT` を返します。
 */
static int join_thread_until(cplat_thread **thread, cplat_deadline deadline);

/**
 *  @brief          スレッドの終了後に、残った接続を閉じます。
 *  @param[in,out]  server 対象のサーバー。
 */
static void close_all_connections(cplat_ipc_server *server);

/**
 *  @brief          ワーカーの作業用バッファーを解放します。
 *  @param[in,out]  server 対象のサーバー。
 */
static void free_worker_buffers(cplat_ipc_server *server);

/**
 *  @brief          メソッド ID に対応するハンドラーを探します (ロック保持中に呼びます)。
 *  @param[in,out]  server      対象のサーバー。
 *  @param[in]      method_id   メソッド ID。
 *  @param[out]     handler_out ハンドラーの格納先。
 *  @param[out]     context_out ハンドラーのコンテキストの格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int find_handler_locked(const cplat_ipc_server *server, uint32_t method_id, cplat_ipc_handler_fn *handler_out,
                               void **context_out);

/**
 *  @brief          単調時計の現在時刻を返します。
 *  @return         単調時計の現在時刻を返します。
 */
static cplat_monotonic_time monotonic_now(void);
static int interval_elapsed(cplat_monotonic_time now, cplat_monotonic_time start, cplat_timespan interval);

/**
 *  @brief          接続を許す範囲の指定が、宛先の空間スコープと矛盾しないことを検査します。
 *  @param[in]      scope  宛先の空間スコープ。
 *  @param[in]      policy アクセス権ポリシー。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_INVALID_ARGUMENT` を返します。
 */
static int validate_access_policy(cplat_ipc_scope scope, const cplat_ipc_access_policy *policy);

/**
 *  @brief          時間の設定項目を解決し、検査します。
 *  @param[in]      setting          設定項目。NULL 不可。
 *  @param[in]      default_seconds  既定値 [s]。
 *  @param[out]     timeout_out      解決後の時間幅。NULL 不可。失敗時は変更しません。
 *  @return         成功時は CPLAT_OK、受理できない制御種別または時間幅の場合は CPLAT_ERR_INVALID_ARGUMENT を返します。
 */
static int resolve_timeout_setting(const cplat_timespan_setting *setting, int64_t default_seconds,
                                   cplat_timespan *timeout_out);

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_server_create(const cplat_ipc_endpoint *endpoint, const cplat_ipc_server_options *options,
                                          cplat_ipc_server **server_out, cplat_error *detail_out)
{
    cplat_ipc_server *server = NULL;
    cplat_ipc_internal_resolved_endpoint resolved;
    const cplat_ipc_internal_transport_ops *ops = NULL;
    int rc;

    cplat_error_clear(detail_out);

    if (server_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *server_out = NULL;

    if (endpoint == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    rc = cplat_ipc_internal_endpoint_resolve(endpoint, &resolved, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_ipc_internal_transport_get_ops(&ops, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if ((options != NULL) && (validate_access_policy(endpoint->scope, &options->access_policy) != CPLAT_OK))
    {
        cplat_error_capture_errno(detail_out, EINVAL);
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    server = (cplat_ipc_server *)cplat_calloc(1U, sizeof(*server));
    if (server == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    server->resolved = resolved;
    server->ops = ops;

    if (options != NULL)
    {
        server->options = *options;
    }

    if (server->options.worker_count == 0U)
    {
        server->options.worker_count = CPLAT_IPC_DEFAULT_WORKER_COUNT;
    }

    if (server->options.max_connections == 0U)
    {
        server->options.max_connections = CPLAT_IPC_DEFAULT_MAX_CONNECTIONS;
    }

    if (server->options.max_connections_per_user == 0U)
    {
        const uint32_t quarter = server->options.max_connections / CPLAT_IPC_INTERNAL_DEFAULT_USER_SHARE;

        server->options.max_connections_per_user = (quarter > 0U) ? quarter : 1U;
    }

    if (server->options.max_payload_size == 0U)
    {
        server->options.max_payload_size = CPLAT_IPC_DEFAULT_MAX_PAYLOAD_SIZE;
    }

    rc = resolve_timeout_setting(&server->options.idle_timeout, CPLAT_IPC_DEFAULT_IDLE_TIMEOUT_SECONDS,
                                 &server->idle_timeout);
    if (rc != CPLAT_OK)
    {
        cplat_free(server);
        return rc;
    }

    rc =
        resolve_timeout_setting(&server->options.io_timeout, CPLAT_IPC_DEFAULT_IO_TIMEOUT_SECONDS, &server->io_timeout);
    if (rc != CPLAT_OK)
    {
        cplat_free(server);
        return rc;
    }

    rc = cplat_local_lock_create(&server->lock);
    if (rc != CPLAT_OK)
    {
        cplat_free(server);
        return rc;
    }

    rc = cplat_condvar_create(&server->queue_cv);
    if (rc != CPLAT_OK)
    {
        cplat_local_lock_dispose(server->lock);
        cplat_free(server);
        return rc;
    }

    server->slots =
        (cplat_ipc_internal_conn_slot *)cplat_calloc((size_t)server->options.max_connections, sizeof(*server->slots));
    server->work_queue = (cplat_ipc_internal_conn_slot **)cplat_calloc((size_t)server->options.max_connections,
                                                                       sizeof(*server->work_queue));
    server->worker_threads =
        (cplat_thread **)cplat_calloc((size_t)server->options.worker_count, sizeof(*server->worker_threads));
    server->worker_ctxs = (cplat_ipc_internal_worker_ctx *)cplat_calloc((size_t)server->options.worker_count,
                                                                        sizeof(*server->worker_ctxs));

    if ((server->slots == NULL) || (server->work_queue == NULL) || (server->worker_threads == NULL) ||
        (server->worker_ctxs == NULL))
    {
        cplat_ipc_server_dispose(server);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    *server_out = server;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_server_register_handler(cplat_ipc_server *server, uint32_t method_id,
                                                    cplat_ipc_handler_fn handler, void *user_context)
{
    size_t i;

    if ((server == NULL) || (handler == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    if (server->started != 0)
    {
        cplat_local_lock_unlock(server->lock);
        return CPLAT_ERR_BUSY;
    }

    for (i = 0U; i < server->handler_count; ++i)
    {
        if (server->handlers[i].method_id == method_id)
        {
            cplat_local_lock_unlock(server->lock);
            return CPLAT_ERR_DUPLICATE_DEFINITION;
        }
    }

    if (server->handler_count >= CPLAT_IPC_MAX_HANDLERS)
    {
        cplat_local_lock_unlock(server->lock);
        return CPLAT_ERR_LIMIT_EXCEEDED;
    }

    server->handlers[server->handler_count].method_id = method_id;
    server->handlers[server->handler_count].handler = handler;
    server->handlers[server->handler_count].user_context = user_context;
    server->handler_count++;
    cplat_local_lock_unlock(server->lock);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_server_start(cplat_ipc_server *server, cplat_error *detail_out)
{
    uint32_t i;
    int rc;

    cplat_error_clear(detail_out);

    if (server == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    if (server->started != 0)
    {
        cplat_local_lock_unlock(server->lock);
        return CPLAT_ERR_BUSY;
    }

    server->stopping = 0;
    cplat_local_lock_unlock(server->lock);

    /* クライアントに拒否される設定の誤りに早く気付けるよう、待ち受ける前に、自身のユーザーを同じ指定と比べる。 */
    rc = cplat_ipc_internal_verify_own_user(&server->resolved, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* ワーカーの作業用バッファーは、起動時に確保し、失敗を戻り値で返す。 */
    for (i = 0U; i < server->options.worker_count; ++i)
    {
        server->worker_ctxs[i].server = server;
        server->worker_ctxs[i].response_buffer = (uint8_t *)cplat_malloc((size_t)server->options.max_payload_size);
        if (server->worker_ctxs[i].response_buffer == NULL)
        {
            free_worker_buffers(server);
            return CPLAT_ERR_OUT_OF_MEMORY;
        }
    }

    rc = server->ops->listener_open(&server->resolved, &server->options.access_policy, &server->listener, detail_out);
    if (rc != CPLAT_OK)
    {
        free_worker_buffers(server);
        return rc;
    }

    rc = server->ops->reactor_create(server->listener, server->options.max_connections, &server->reactor, detail_out);
    if (rc != CPLAT_OK)
    {
        server->ops->listener_close(server->listener);
        server->listener = NULL;
        free_worker_buffers(server);
        return rc;
    }

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());
    server->started = 1;
    cplat_local_lock_unlock(server->lock);

    for (i = 0U; i < server->options.worker_count; ++i)
    {
        rc = cplat_thread_create(&server->worker_threads[i], worker_thread, &server->worker_ctxs[i]);
        if (rc != CPLAT_OK)
        {
            /* 起動の失敗の結果コードを返すため、後始末の停止の戻り値は明示的に破棄する。 */
            (void)cplat_ipc_server_stop(server, cplat_timespan_infinity(), NULL);
            return rc;
        }
    }

    rc = cplat_thread_create(&server->io_thread, io_loop_thread, server);
    if (rc != CPLAT_OK)
    {
        /* 起動の失敗の結果コードを返すため、後始末の停止の戻り値は明示的に破棄する。 */
        (void)cplat_ipc_server_stop(server, cplat_timespan_infinity(), NULL);
        return rc;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int CPLAT_IPC_API cplat_ipc_server_stop(cplat_ipc_server *server, cplat_timespan timeout, cplat_error *detail_out)
{
    cplat_deadline deadline;
    uint32_t i;
    int rc;

    cplat_error_clear(detail_out);

    if (server == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (!cplat_timespan_is_valid_timeout(timeout))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    rc = cplat_deadline_from_timespan(&timeout, &deadline);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    if (server->started == 0)
    {
        cplat_local_lock_unlock(server->lock);
        return CPLAT_OK;
    }

    server->stopping = 1;
    cplat_condvar_broadcast(server->queue_cv);
    cplat_local_lock_unlock(server->lock);

    if (server->reactor != NULL)
    {
        server->ops->reactor_wakeup(server->reactor);
    }

    /* 期限までにスレッドが終了しない場合は、停止が未完了のまま CPLAT_ERR_TIMEOUT を返す (再度の stop を呼べる)。 */
    rc = join_thread_until(&server->io_thread, deadline);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    for (i = 0U; i < server->options.worker_count; ++i)
    {
        rc = join_thread_until(&server->worker_threads[i], deadline);
        if (rc != CPLAT_OK)
        {
            return rc;
        }
    }

    close_all_connections(server);

    if (server->reactor != NULL)
    {
        /* 取り消した入出力の完了通知を受け取るまで、リアクターを破棄しない (再度の stop で続きを受け取る)。 */
        rc = server->ops->reactor_drain(server->reactor, deadline, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        server->ops->reactor_destroy(server->reactor);
        server->reactor = NULL;
    }

    if (server->listener != NULL)
    {
        server->ops->listener_close(server->listener);
        server->listener = NULL;
    }

    free_worker_buffers(server);

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());
    server->started = 0;
    cplat_local_lock_unlock(server->lock);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void CPLAT_IPC_API cplat_ipc_server_dispose(cplat_ipc_server *server)
{
    if (server == NULL)
    {
        return;
    }

    if ((server->started != 0) && (cplat_ipc_server_stop(server, cplat_timespan_infinity(), NULL) != CPLAT_OK))
    {
        /* スレッドまたは OS が参照しうる領域を解放しないため、停止が完了しなければ何も解放しない。 */
        return;
    }

    cplat_free(server->worker_ctxs);
    cplat_free(server->worker_threads);
    cplat_free(server->work_queue);
    cplat_free(server->slots);

    if (server->queue_cv != NULL)
    {
        cplat_condvar_dispose(server->queue_cv);
    }

    if (server->lock != NULL)
    {
        cplat_local_lock_dispose(server->lock);
    }

    cplat_free(server);
}

/* Doxygen コメントは、宣言に記載 */

static void io_loop_thread(void *arg)
{
    cplat_ipc_server *server = (cplat_ipc_server *)arg;
    cplat_ipc_internal_reactor_event events[CPLAT_IPC_INTERNAL_MAX_EVENT_BATCH];

    for (;;)
    {
        size_t event_count = 0U;
        size_t i;
        int rc;

        cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

        if (server->stopping != 0)
        {
            cplat_local_lock_unlock(server->lock);
            break;
        }

        cplat_local_lock_unlock(server->lock);

        rc = server->ops->reactor_wait(server->reactor, k_idle_sweep_slice, events, CPLAT_IPC_INTERNAL_MAX_EVENT_BATCH,
                                       &event_count, NULL);
        if ((rc == CPLAT_OK) && (event_count > 0U))
        {
            for (i = 0U; i < event_count; ++i)
            {
                if (events[i].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT)
                {
                    handle_accept_event(server, events[i].accepted_conn);
                }
                else if (events[i].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE)
                {
                    handle_readable_event(server, (cplat_ipc_internal_conn_slot *)events[i].user_data);
                }
                else if (events[i].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED)
                {
                    cplat_ipc_internal_conn_slot *slot = (cplat_ipc_internal_conn_slot *)events[i].user_data;
                    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

                    if ((slot != NULL) && (slot->in_use != 0) && (slot->in_worker == 0))
                    {
                        release_slot_locked(server, slot);
                    }

                    cplat_local_lock_unlock(server->lock);
                }
            }
        }

        sweep_idle_connections(server);
    }
}

/* Doxygen コメントは、宣言に記載 */

static void worker_thread(void *arg)
{
    cplat_ipc_internal_worker_ctx *ctx = (cplat_ipc_internal_worker_ctx *)arg;
    cplat_ipc_server *server = ctx->server;

    for (;;)
    {
        cplat_ipc_internal_conn_slot *slot = NULL;

        cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

        while ((server->queue_count == 0U) && (server->stopping == 0))
        {
            cplat_condvar_wait(server->queue_cv, server->lock, cplat_timespan_infinity());
        }

        /* 直前の while は、queue_count が 0 の間は stopping が 0 以外になるまで待つため、ここでは stopping を確かめない。 */
        if (server->queue_count == 0U)
        {
            cplat_local_lock_unlock(server->lock);
            break;
        }

        slot = server->work_queue[server->queue_head];
        server->queue_head = (server->queue_head + 1U) % server->options.max_connections;
        server->queue_count--;
        cplat_local_lock_unlock(server->lock);

        process_request(server, ctx, slot);
    }
}

/* Doxygen コメントは、宣言に記載 */

static void handle_accept_event(cplat_ipc_server *server, cplat_ipc_internal_transport_conn *accepted_conn)
{
    uint32_t i;
    cplat_ipc_internal_conn_slot *free_slot = NULL;
    cplat_account_id peer_user = {CPLAT_ACCOUNT_KIND_NONE, 0U, {0U}};
    int verify_rc;

    if (accepted_conn == NULL)
    {
        return;
    }

    /* 相手の確認は OS への問い合わせを含むため、ロックの外で行う。 */
    verify_rc = cplat_ipc_internal_verify_client(server->ops, accepted_conn, &server->resolved, &peer_user, NULL);
    if ((verify_rc != CPLAT_OK) && (verify_rc != CPLAT_ERR_WOULD_BLOCK))
    {
        server->ops->conn_close(accepted_conn);
        return;
    }

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    if ((server->stopping != 0) || (server->active_connections >= server->options.max_connections) ||
        ((verify_rc == CPLAT_OK) && (user_limit_reached_locked(server, &peer_user) != 0)))
    {
        cplat_local_lock_unlock(server->lock);
        server->ops->conn_close(accepted_conn);
        return;
    }

    for (i = 0U; i < server->options.max_connections; ++i)
    {
        if (server->slots[i].in_use == 0)
        {
            free_slot = &server->slots[i];
            break;
        }
    }

    /*
     * active_connections は使用中のスロットの数と一致し、直前で max_connections 未満を確かめたため、空きスロットは
     * 必ず見つかる。この対応はスロットの扱いだけで保たれ、検査では保証しないため、NULL を使わないよう判定を残す。
     */
    if (free_slot == NULL)
    {
        cplat_local_lock_unlock(server->lock);
        server->ops->conn_close(accepted_conn);
        return;
    }

    reset_rx_state(free_slot);
    free_slot->conn = accepted_conn;
    free_slot->last_activity_time = monotonic_now();
    free_slot->in_use = 1;
    free_slot->in_worker = 0;
    free_slot->peer_verified = (verify_rc == CPLAT_OK) ? 1 : 0;
    free_slot->has_received = 0;
    free_slot->peer_user = peer_user;
    server->active_connections++;

    if (server->ops->reactor_add_conn(server->reactor, accepted_conn, free_slot, NULL) != CPLAT_OK)
    {
        release_slot_locked(server, free_slot);
    }

    cplat_local_lock_unlock(server->lock);
}

/* Doxygen コメントは、宣言に記載 */

static void handle_readable_event(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot)
{
    int complete = 0;
    int rc = CPLAT_OK;

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    if ((slot == NULL) || (slot->in_use == 0) || (slot->in_worker != 0))
    {
        cplat_local_lock_unlock(server->lock);
        return;
    }

    cplat_local_lock_unlock(server->lock);

    /*
     * 受け付けの時点で確かめられなかった相手を、データを受け取ったいま確かめる。
     * 確かめられない相手には、版の不一致などの応答も返さないよう、受信したデータを解釈する前に確かめる。
     */
    if (slot->peer_verified == 0)
    {
        cplat_account_id peer_user;

        rc = cplat_ipc_internal_verify_client(server->ops, slot->conn, &server->resolved, &peer_user, NULL);
        if (rc == CPLAT_OK)
        {
            cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

            /* 自身はまだ相手を確かめた接続に含まれないため、受け付けの時点の判定と同じ条件になる。 */
            if (user_limit_reached_locked(server, &peer_user) != 0)
            {
                rc = CPLAT_ERR_LIMIT_EXCEEDED;
            }
            else
            {
                slot->peer_user = peer_user;
                slot->peer_verified = 1;
            }

            cplat_local_lock_unlock(server->lock);
        }
    }

    if (rc == CPLAT_OK)
    {
        rc = receive_frame_step(server, slot, &complete);
    }

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    if ((rc != CPLAT_OK) || (server->stopping != 0))
    {
        release_slot_locked(server, slot);
    }
    else if (complete != 0)
    {
        slot->in_worker = 1;
        enqueue_slot_locked(server, slot);
    }
    else if (server->ops->reactor_add_conn(server->reactor, slot->conn, slot, NULL) != CPLAT_OK)
    {
        release_slot_locked(server, slot);
    }

    cplat_local_lock_unlock(server->lock);
}

/* Doxygen コメントは、宣言に記載 */

static int user_limit_reached_locked(const cplat_ipc_server *server, const cplat_account_id *peer_user)
{
    uint32_t count = 0U;
    uint32_t i;

    if (server->resolved.scope != CPLAT_IPC_SCOPE_SYSTEM)
    {
        return 0;
    }

    for (i = 0U; i < server->options.max_connections; ++i)
    {
        const cplat_ipc_internal_conn_slot *slot = &server->slots[i];

        if ((slot->in_use != 0) && (slot->peer_verified != 0) &&
            (cplat_account_id_equals(&slot->peer_user, peer_user) != 0))
        {
            count++;
        }
    }

    return (count >= server->options.max_connections_per_user) ? 1 : 0;
}

/* Doxygen コメントは、宣言に記載 */

static int receive_frame_step(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot, int *complete_out)
{
    *complete_out = 0;

    for (;;)
    {
        size_t got = 0U;
        int rc;

        if (slot->discarding != 0)
        {
            uint8_t discard_buf[CPLAT_IPC_INTERNAL_DISCARD_CHUNK_SIZE];

            /* 1 回の通知で 1 回だけ受け取り、送り続ける相手が I/O スレッドを占有しないようにする。 */
            return server->ops->conn_recv_some(slot->conn, discard_buf, sizeof(discard_buf), &got, NULL);
        }

        if (slot->header_done == 0)
        {
            rc = server->ops->conn_recv_some(slot->conn, &slot->header_raw[slot->header_got],
                                             (size_t)CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE - (size_t)slot->header_got,
                                             &got, NULL);
            if (rc != CPLAT_OK)
            {
                return rc;
            }

            if (got == 0U)
            {
                return CPLAT_OK;
            }

            slot->has_received = 1;

            if (slot->header_got == 0U)
            {
                slot->rx_start_time = monotonic_now();
                slot->rx_started = 1;
            }

            slot->header_got += (uint32_t)got;

            if ((slot->prefix_checked == 0) && (slot->header_got >= CPLAT_IPC_INTERNAL_FRAME_PREFIX_SIZE))
            {
                slot->prefix_checked = 1;
                rc = cplat_ipc_internal_frame_check_prefix(slot->header_raw);
                if (rc == CPLAT_ERR_VERSION_MISMATCH)
                {
                    /*
                     * 版だけが異なる要求には、自身の版で版の不一致を 1 つ返す。
                     * 未読のデータを残して閉じると、接続のリセットとなり、先に送った応答が相手で失われる場合がある。
                     * このため、すぐには閉じず、送信側を閉じてから、相手が閉じるまで受信を読み捨てる。
                     * 相手が閉じない場合は、受信の開始から io_timeout の経過で、見回りが閉じる。
                     * 送信側を閉じられなかった場合も、読み捨てと見回りで閉じるため、失敗は扱わない。
                     * see: https://www.rfc-editor.org/rfc/rfc2525#section-2.17
                     * see: https://learn.microsoft.com/en-us/windows/win32/winsock/graceful-shutdown-linger-options-and-socket-closure-2
                     */
                    send_ipc_result(server, slot, 0U, 0U, CPLAT_ERR_VERSION_MISMATCH);
                    (void)server->ops->conn_shutdown_send(slot->conn, NULL);
                    slot->discarding = 1;
                    continue;
                }

                if (rc != CPLAT_OK)
                {
                    return rc;
                }
            }

            if (slot->header_got < CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE)
            {
                continue;
            }

            rc = finish_header(server, slot);
            if (rc != CPLAT_OK)
            {
                return rc;
            }
        }

        if (slot->payload_got < slot->header.payload_size)
        {
            uint8_t discard_buf[CPLAT_IPC_INTERNAL_DISCARD_CHUNK_SIZE];
            uint8_t *dest = discard_buf;
            size_t want = (size_t)(slot->header.payload_size - slot->payload_got);

            if (slot->reject_status == CPLAT_OK)
            {
                dest = &slot->payload[slot->payload_got];
            }
            else if (want > sizeof(discard_buf))
            {
                want = sizeof(discard_buf);
            }

            rc = server->ops->conn_recv_some(slot->conn, dest, want, &got, NULL);
            if (rc != CPLAT_OK)
            {
                return rc;
            }

            if (got == 0U)
            {
                return CPLAT_OK;
            }

            slot->payload_got += (uint32_t)got;
        }

        if (slot->payload_got == slot->header.payload_size)
        {
            if (slot->reject_status != CPLAT_OK)
            {
                send_ipc_result(server, slot, slot->header.request_id, slot->header.method_id, slot->reject_status);
                return slot->reject_status;
            }

            *complete_out = 1;
            return CPLAT_OK;
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static int finish_header(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot)
{
    int rc;

    cplat_ipc_internal_frame_decode_header(slot->header_raw, &slot->header);
    rc = cplat_ipc_internal_frame_validate_header(&slot->header, CPLAT_IPC_INTERNAL_FRAME_KIND_REQUEST,
                                                  server->options.max_payload_size);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if (slot->header.payload_size > 0U)
    {
        slot->payload = (uint8_t *)cplat_malloc((size_t)slot->header.payload_size);
        if (slot->payload == NULL)
        {
            /*
             * 要求の受信を最後まで終えてから応答し、接続を閉じる。
             * 未読のデータを残して閉じると、Windows では接続のリセットとなり、先に送った応答が相手で失われる場合がある。
             * see: https://www.rfc-editor.org/rfc/rfc2525#section-2.17
             * see: https://learn.microsoft.com/en-us/windows/win32/winsock/graceful-shutdown-linger-options-and-socket-closure-2
             */
            slot->reject_status = CPLAT_ERR_OUT_OF_MEMORY;
        }
    }

    slot->payload_got = 0U;
    slot->header_done = 1;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void send_ipc_result(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot, uint64_t request_id,
                            uint32_t method_id, int status_code)
{
    cplat_ipc_internal_frame_header hdr;

    memset(&hdr, 0, sizeof(hdr));
    hdr.magic = CPLAT_IPC_INTERNAL_FRAME_MAGIC;
    hdr.version = CPLAT_IPC_INTERNAL_FRAME_VERSION;
    hdr.flags = CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE | CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT;
    hdr.request_id = request_id;
    hdr.method_id = method_id;
    hdr.status_code = (int32_t)status_code;

    {
        const cplat_timespan no_wait = cplat_timespan_zero();
        cplat_deadline deadline;

        /*
         * 時間幅 0 の cplat_deadline_from_timespan() は時計を読まず、失敗しない。関数の契約は時間幅 0 の成功を明示して
         * おらず、戻り値を捨てない規範もあるため、判定を残す。
         */
        if (cplat_deadline_from_timespan(&no_wait, &deadline) == CPLAT_OK)
        {
            /* 送れない場合も、呼び出し元が拒否の結果コードを返して接続を閉じる扱いは変わらないため、戻り値は明示的に破棄する。 */
            (void)cplat_ipc_internal_frame_send(server->ops, slot->conn, &hdr, NULL, deadline, NULL);
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static void process_request(cplat_ipc_server *server, cplat_ipc_internal_worker_ctx *ctx,
                            cplat_ipc_internal_conn_slot *slot)
{
    cplat_ipc_internal_frame_header resp_hdr;
    cplat_ipc_handler_fn handler = NULL;
    void *user_ctx = NULL;
    size_t resp_size = 0U;
    size_t buf_size = (size_t)server->options.max_payload_size;
    uint16_t resp_flags = CPLAT_IPC_INTERNAL_FRAME_FLAG_RESPONSE;
    int handler_rc;
    int rc;

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());
    rc = find_handler_locked(server, slot->header.method_id, &handler, &user_ctx);
    cplat_local_lock_unlock(server->lock);

    if (rc != CPLAT_OK)
    {
        /* 未登録のメソッドは、処理側を呼ばずに IPC 層の判定として返す。 */
        handler_rc = CPLAT_ERR_NOT_FOUND;
        resp_flags |= CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT;
        resp_size = 0U;
    }
    else
    {
        const void *req_ptr = (slot->header.payload_size > 0U) ? slot->payload : NULL;
        handler_rc = handler(slot->header.method_id, &slot->peer_user, req_ptr, (size_t)slot->header.payload_size,
                             ctx->response_buffer, buf_size, &resp_size, user_ctx);

        if (resp_size > buf_size)
        {
            handler_rc = CPLAT_ERR_LIMIT_EXCEEDED;
            resp_flags |= CPLAT_IPC_INTERNAL_FRAME_FLAG_IPC_RESULT;
            resp_size = 0U;
        }
    }

    memset(&resp_hdr, 0, sizeof(resp_hdr));
    resp_hdr.magic = CPLAT_IPC_INTERNAL_FRAME_MAGIC;
    resp_hdr.version = CPLAT_IPC_INTERNAL_FRAME_VERSION;
    resp_hdr.flags = resp_flags;
    resp_hdr.request_id = slot->header.request_id;
    resp_hdr.method_id = slot->header.method_id;
    resp_hdr.status_code = (int32_t)handler_rc;
    resp_hdr.payload_size = (uint32_t)resp_size;

    /* 応答の送信は、最大 io_timeout の間、ワーカーを占有する。 */
    {
        cplat_deadline deadline;
        rc = cplat_deadline_from_timespan(&server->io_timeout, &deadline);
        if (rc == CPLAT_OK)
        {
            rc = cplat_ipc_internal_frame_send(server->ops, slot->conn, &resp_hdr,
                                               (resp_size > 0U) ? ctx->response_buffer : NULL, deadline, NULL);
        }
    }

    server->ops->conn_end_waits(slot->conn);
    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());
    finish_request_locked(server, slot, (rc == CPLAT_OK) ? 1 : 0);
    cplat_local_lock_unlock(server->lock);
}

/* Doxygen コメントは、宣言に記載 */

static void finish_request_locked(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot, int keep_alive)
{
    if ((keep_alive != 0) && (server->stopping == 0))
    {
        reset_rx_state(slot);
        slot->last_activity_time = monotonic_now();
        slot->in_worker = 0;

        if (server->ops->reactor_add_conn(server->reactor, slot->conn, slot, NULL) != CPLAT_OK)
        {
            release_slot_locked(server, slot);
        }
        else
        {
            server->ops->reactor_wakeup(server->reactor);
        }
    }
    else
    {
        release_slot_locked(server, slot);
    }
}

/* Doxygen コメントは、宣言に記載 */

static void reset_rx_state(cplat_ipc_internal_conn_slot *slot)
{
    cplat_free(slot->payload);
    slot->payload = NULL;
    memset(&slot->rx_start_time, 0, sizeof(slot->rx_start_time));
    slot->rx_started = 0;
    slot->header_got = 0U;
    slot->payload_got = 0U;
    slot->header_done = 0;
    slot->prefix_checked = 0;
    slot->reject_status = CPLAT_OK;
    slot->discarding = 0;
    memset(&slot->header, 0, sizeof(slot->header));
}

/* Doxygen コメントは、宣言に記載 */

static void enqueue_slot_locked(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot)
{
    server->work_queue[server->queue_tail] = slot;
    server->queue_tail = (server->queue_tail + 1U) % server->options.max_connections;
    server->queue_count++;
    cplat_condvar_signal(server->queue_cv);
}

/* Doxygen コメントは、宣言に記載 */

static void release_slot_locked(cplat_ipc_server *server, cplat_ipc_internal_conn_slot *slot)
{
    /*
     * 使用中のスロットだけに呼ばれ、使用中のスロットは必ず接続を持つ。この保証はスロットをリアクターのスレッドだけが
     * 扱うことで成り立ち、検査では保証しないため、判定を残す。
     */
    if (slot->conn != NULL)
    {
        server->ops->conn_close(slot->conn);
        slot->conn = NULL;
    }

    reset_rx_state(slot);
    slot->in_use = 0;
    slot->in_worker = 0;
    slot->peer_verified = 0;
    slot->has_received = 0;
    memset(&slot->peer_user, 0, sizeof(slot->peer_user));

    /*
     * 使用中のスロットは active_connections に数えられているため、0 にはならない。破れた場合に符号なしの値が下回り、
     * 受け付けが止まることを防ぐため、判定を残す。
     */
    if (server->active_connections > 0U)
    {
        server->active_connections--;
    }
}

/* Doxygen コメントは、宣言に記載 */

static void sweep_idle_connections(cplat_ipc_server *server)
{
    cplat_monotonic_time now = monotonic_now();
    uint32_t i;

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    for (i = 0U; i < server->options.max_connections; ++i)
    {
        cplat_ipc_internal_conn_slot *slot = &server->slots[i];
        int expired = 0;

        if ((slot->in_use == 0) || (slot->in_worker != 0))
        {
            continue;
        }

        if (slot->rx_started != 0)
        {
            expired = interval_elapsed(now, slot->rx_start_time, server->io_timeout);
        }
        else if ((server->resolved.scope == CPLAT_IPC_SCOPE_SYSTEM) && (slot->has_received == 0))
        {
            /* 何も送らない接続で、異なるユーザーが接続の数を占有し続けないよう、短い期限を使う。 */
            expired = interval_elapsed(now, slot->last_activity_time, server->io_timeout);
        }
        else
        {
            expired = interval_elapsed(now, slot->last_activity_time, server->idle_timeout);
        }

        if (expired != 0)
        {
            server->ops->reactor_remove_conn(server->reactor, slot->conn);
            release_slot_locked(server, slot);
        }
    }

    cplat_local_lock_unlock(server->lock);
}

/* Doxygen コメントは、宣言に記載 */

static int join_thread_until(cplat_thread **thread, cplat_deadline deadline)
{
    int rc;
    cplat_timespan timeout;

    if (*thread == NULL)
    {
        return CPLAT_OK;
    }

    rc = cplat_deadline_remaining(&deadline, &timeout);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_thread_join(*thread, timeout);
    if (rc == CPLAT_OK)
    {
        *thread = NULL;
    }

    return rc;
}

/* Doxygen コメントは、宣言に記載 */

static void close_all_connections(cplat_ipc_server *server)
{
    uint32_t i;

    cplat_local_lock_lock(server->lock, cplat_timespan_infinity());

    for (i = 0U; i < server->options.max_connections; ++i)
    {
        if (server->slots[i].in_use != 0)
        {
            if (server->reactor != NULL)
            {
                server->ops->reactor_remove_conn(server->reactor, server->slots[i].conn);
            }

            release_slot_locked(server, &server->slots[i]);
        }
    }

    server->active_connections = 0U;
    server->queue_head = 0U;
    server->queue_tail = 0U;
    server->queue_count = 0U;
    cplat_local_lock_unlock(server->lock);
}

/* Doxygen コメントは、宣言に記載 */

static void free_worker_buffers(cplat_ipc_server *server)
{
    uint32_t i;

    for (i = 0U; i < server->options.worker_count; ++i)
    {
        cplat_free(server->worker_ctxs[i].response_buffer);
        server->worker_ctxs[i].response_buffer = NULL;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int find_handler_locked(const cplat_ipc_server *server, uint32_t method_id, cplat_ipc_handler_fn *handler_out,
                               void **context_out)
{
    size_t i;

    for (i = 0U; i < server->handler_count; ++i)
    {
        if (server->handlers[i].method_id == method_id)
        {
            *handler_out = server->handlers[i].handler;
            *context_out = server->handlers[i].user_context;
            return CPLAT_OK;
        }
    }

    return CPLAT_ERR_NOT_FOUND;
}

/* Doxygen コメントは、宣言に記載 */

static cplat_monotonic_time monotonic_now(void)
{
    cplat_monotonic_time now = {0};

    /* 取得に失敗した場合は 0 の時刻のまま処理を続けるため、戻り値は明示的に破棄する。 */
    (void)cplat_monotonic_time_now(&now);

    return now;
}

static int interval_elapsed(cplat_monotonic_time now, cplat_monotonic_time start, cplat_timespan interval)
{
    cplat_timespan elapsed;
    int order;

    if ((cplat_monotonic_time_difference(&now, &start, &elapsed) != CPLAT_OK) ||
        (cplat_timespan_compare(&elapsed, &interval, &order) != CPLAT_OK))
    {
        return 0;
    }

    return (order >= 0) ? 1 : 0;
}

/* Doxygen コメントは、宣言に記載 */

static int validate_access_policy(cplat_ipc_scope scope, const cplat_ipc_access_policy *policy)
{
    switch (policy->mode)
    {
    case CPLAT_IPC_ACCESS_CURRENT_USER:
        return (policy->group.kind == CPLAT_ACCOUNT_KIND_NONE) ? CPLAT_OK : CPLAT_ERR_INVALID_ARGUMENT;

    case CPLAT_IPC_ACCESS_GROUP:
        return ((scope == CPLAT_IPC_SCOPE_SYSTEM) && (policy->group.kind == CPLAT_ACCOUNT_KIND_GROUP))
                   ? CPLAT_OK
                   : CPLAT_ERR_INVALID_ARGUMENT;

    case CPLAT_IPC_ACCESS_AUTHENTICATED_USERS:
        return ((scope == CPLAT_IPC_SCOPE_SYSTEM) && (policy->group.kind == CPLAT_ACCOUNT_KIND_NONE))
                   ? CPLAT_OK
                   : CPLAT_ERR_INVALID_ARGUMENT;

    default:
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int resolve_timeout_setting(const cplat_timespan_setting *setting, int64_t default_seconds,
                                   cplat_timespan *timeout_out)
{
    cplat_timespan value;
    int rc;

    switch (setting->control)
    {
    case CPLAT_TIMESPAN_CONTROL_DEFAULT:
        rc = cplat_timespan_from_seconds(default_seconds, &value);
        if (rc != CPLAT_OK)
        {
            return rc;
        }

        *timeout_out = value;

        return CPLAT_OK;

    case CPLAT_TIMESPAN_CONTROL_VALUE:
        if (!cplat_timespan_is_valid_timeout(setting->value) || cplat_timespan_is_infinity(setting->value) ||
            cplat_timespan_is_zero(setting->value))
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        *timeout_out = setting->value;

        return CPLAT_OK;

    case CPLAT_TIMESPAN_CONTROL_DISABLED:
    default:
        return CPLAT_ERR_INVALID_ARGUMENT;
    }
}
