/**
 *******************************************************************************
 *  @file           ipc_transport.h
 *  @brief          汎用 IPC 層の内部トランスポート抽象インターフェイスを定義します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *  @version        1.0.0
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_IPC_INTERNAL_IPC_TRANSPORT_H
#define CPLAT_IPC_INTERNAL_IPC_TRANSPORT_H

#include <cplat/account/account.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/clock/deadline.h>
#include <cplat/clock/timespan.h>
#include <cplat/ipc/ipc.h>
#include <stddef.h>
#include <stdint.h>

/** @brief AF_UNIX の sun_path の容量 [byte] (終端 NUL を含む)。 */
#define CPLAT_IPC_INTERNAL_UNIX_PATH_SIZE 108U

/** @brief 抽象名前空間の AF_UNIX アドレス名の長さの上限 [byte] (終端 NUL を含まない。先頭の NUL を除く)。 */
#define CPLAT_IPC_INTERNAL_ABSTRACT_NAME_MAX_LEN (CPLAT_IPC_INTERNAL_UNIX_PATH_SIZE - 1U)

/** @brief AF_UNIX のソケット ファイルのパスの長さの上限 [byte] (終端 NUL を含まない)。 */
#define CPLAT_IPC_INTERNAL_SOCKET_PATH_MAX_LEN (CPLAT_IPC_INTERNAL_UNIX_PATH_SIZE - 1U)

/**
 *  @brief          名前付きパイプの名前の長さの上限 [文字] (決まった接頭辞を含み、終端 NUL を含まない)。
 *  @details        接頭辞は `\\.\pipe` と、続く区切りです。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/ipc/pipe-names
 */
#define CPLAT_IPC_INTERNAL_PIPE_NAME_MAX_LEN 256U

/** @brief 解決済みアドレス文字列の容量 [byte] (終端 NUL を含む)。 */
#define CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE 512U

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** @brief 解決済みエンドポイント情報。 */
    typedef struct cplat_ipc_internal_resolved_endpoint
    {
        cplat_ipc_scope scope; /**< 元の空間スコープ。 */
        cplat_account_id
            server_user; /**< SYSTEM で期待するサーバーのユーザー。ほかのスコープでは未設定で、自身のユーザーを期待する。 */
        char address
            [CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE]; /**< 抽象名かソケット ファイルのパス (Linux)、またはパイプ名 (Windows)。 */
    } cplat_ipc_internal_resolved_endpoint;

    /** @brief トランスポート接続ハンドル (OS 固有の不透明型)。 */
    typedef struct cplat_ipc_internal_transport_conn cplat_ipc_internal_transport_conn;

    /** @brief トランスポート リスナー ハンドル (OS 固有の不透明型)。 */
    typedef struct cplat_ipc_internal_transport_listener cplat_ipc_internal_transport_listener;

    /** @brief トランスポート I/O 多重化リアクター ハンドル (OS 固有の不透明型)。 */
    typedef struct cplat_ipc_internal_transport_reactor cplat_ipc_internal_transport_reactor;

    /** @brief リアクターが通知するイベント種別。 */
    typedef enum cplat_ipc_internal_reactor_event_kind
    {
        CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT = 1,   /**< 新規クライアント接続を受け付けた。 */
        CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE = 2, /**< 監視中の接続が読み取り可能になった。 */
        CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED = 3    /**< 監視中の接続が切断またはエラー状態になった。 */
    } cplat_ipc_internal_reactor_event_kind;

    /** @brief リアクター待機で返却する 1 件のイベント。 */
    typedef struct cplat_ipc_internal_reactor_event
    {
        cplat_ipc_internal_reactor_event_kind kind;       /**< イベント種別。 */
        uint32_t pad;                                     /**< 明示的アラインメント。 */
        void *user_data;                                  /**< 接続登録時に渡した任意ポインター。 */
        cplat_ipc_internal_transport_conn *accepted_conn; /**< ACCEPT イベント時の新規接続ハンドル。 */
    } cplat_ipc_internal_reactor_event;

    /**
     *  @brief          OS 別のトランスポート操作テーブル。
     *
     *  送受信と接続の各操作は、単調時計から計算した同じ期限を受け取ります。
     *  呼び出し全体の期限を 1 回だけ計算し、各段階へ渡すためです。
     *
     *  名前付きパイプのように、接続ごとに次の受け付けを開始するトランスポートの `reactor_wait` は、
     *  その開始に失敗しても利用側へ通知せず、次の `reactor_wait` の呼び出しで再開を試みます。
     *  再試行の間隔は、I/O スレッドが `reactor_wait` を呼ぶ区切りです。
     *  `reactor_drain` の開始後は、受け付けを再開しません。
     *
     *  `reactor_drain` は、I/O スレッドが終了し、リアクターへ登録したすべての接続を `conn_close` で
     *  閉じた後に呼びます。`reactor_wait` と同時には呼びません。待ち受けの受け付けを取り消し、
     *  取り消した受け付けと閉じた接続の入出力の完了通知を、期限まで受け取ります。
     *  非同期の入出力に渡した領域は、その完了通知を受け取るまで解放しません。
     *  未完了の入出力が残っていなければ `CPLAT_OK`、期限までに受け取れなければ `CPLAT_ERR_TIMEOUT`、
     *  完了通知の取得そのものが失敗した場合は対応する `CPLAT_ERR_*` を返します。
     *  `CPLAT_OK` 以外を返した後も再度呼べ、続きから受け取ります。
     *
     *  `reactor_destroy` は、`reactor_drain` が `CPLAT_OK` を返した後、または非同期の入出力を
     *  1 つも開始していないリアクターに対して呼びます。
     *
     *  `conn_get_peer_user` は、接続相手のユーザーの識別子を取得します。
     *  データを受け取るまで相手を識別できないトランスポートは、受け付けた接続からまだ 1 [byte] も
     *  受け取っていない場合に `CPLAT_ERR_WOULD_BLOCK` を返します。
     *  相手を許可するかは判断しません。判断は `cplat_ipc_internal_verify_server` と
     *  `cplat_ipc_internal_verify_client` に置きます。
     *
     *  `listener_open` は、接続を許す範囲 (`policy`) に応じた権限を、待ち受けを始める前に設定します。
     *  `policy` の組み合わせは検査済みとみなします。NULL の場合は、サーバーと同じユーザーだけに許します。
     *
     *  `conn_shutdown_send` は、接続の送信側だけを閉じ、受信側は開いたままにします。
     *  未読のデータを残して接続を閉じると、接続のリセットとなり、先に送った応答が相手で失われる場合があります。
     *  応答の後に送信側を閉じ、相手が閉じるまで受信したデータを読み捨ててから閉じるために使います。
     *  送信側だけを閉じる操作を OS が持たないトランスポートは、何もせずに `CPLAT_OK` を返します。
     *
     *  `conn_end_waits` は、`conn_send_all` と `conn_recv_all` が待機のために持つ OS の資源を解放します。
     *  1 回の要求または応答の送受信が使う資源を 1 つにまとめ、段階の間で使い回すために設けます。
     *  クライアントの公開関数から戻る前と、サーバーが 1 回の応答を送り終えた後に、接続を使い続ける場合に呼びます。
     *  接続を閉じる場合は `conn_close` が解放するため、呼ぶ必要はありません。
     *  待機のための資源を持たないトランスポートは、何もしません。
     *
     *  see: https://learn.microsoft.com/en-us/windows/win32/fileio/cancelioex-func
     *  see: https://www.rfc-editor.org/rfc/rfc2525#section-2.17
     *  see: https://learn.microsoft.com/en-us/windows/win32/winsock/graceful-shutdown-linger-options-and-socket-closure-2
     */
    typedef struct cplat_ipc_internal_transport_ops
    {
        int (*client_connect)(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                              cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out);
        int (*conn_send_all)(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
                             cplat_deadline deadline, cplat_error *detail_out);
        int (*conn_recv_all)(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size, cplat_deadline deadline,
                             cplat_error *detail_out);
        int (*conn_recv_some)(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity, size_t *received_out,
                              cplat_error *detail_out);
        int (*conn_peer_alive)(cplat_ipc_internal_transport_conn *conn);
        int (*conn_get_peer_user)(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                  cplat_error *detail_out);
        int (*conn_shutdown_send)(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out);
        void (*conn_end_waits)(cplat_ipc_internal_transport_conn *conn);
        void (*conn_close)(cplat_ipc_internal_transport_conn *conn);

        int (*listener_open)(const cplat_ipc_internal_resolved_endpoint *resolved,
                             const cplat_ipc_access_policy *policy,
                             cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out);
        void (*listener_close)(cplat_ipc_internal_transport_listener *listener);

        int (*reactor_create)(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                              cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out);
        int (*reactor_add_conn)(cplat_ipc_internal_transport_reactor *reactor, cplat_ipc_internal_transport_conn *conn,
                                void *user_data, cplat_error *detail_out);
        void (*reactor_remove_conn)(cplat_ipc_internal_transport_reactor *reactor,
                                    cplat_ipc_internal_transport_conn *conn);
        int (*reactor_wait)(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                            cplat_ipc_internal_reactor_event *events_out, size_t max_events, size_t *event_count_out,
                            cplat_error *detail_out);
        void (*reactor_wakeup)(cplat_ipc_internal_transport_reactor *reactor);
        int (*reactor_drain)(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                             cplat_error *detail_out);
        void (*reactor_destroy)(cplat_ipc_internal_transport_reactor *reactor);
    } cplat_ipc_internal_transport_ops;

    /**
     *  @brief          論理エンドポイントを検証し、OS 別の物理アドレスと、期待するサーバーのユーザーを求めます。
     *  @param[in]      endpoint     論理エンドポイント。
     *  @param[out]     resolved_out 解決した結果の格納先。
     *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
     *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
     */
    int cplat_ipc_internal_endpoint_resolve(const cplat_ipc_endpoint *endpoint,
                                            cplat_ipc_internal_resolved_endpoint *resolved_out,
                                            cplat_error *detail_out);

    /** @brief 実行中の OS のトランスポート操作テーブルを取得します。 */
    int cplat_ipc_internal_transport_get_ops(const cplat_ipc_internal_transport_ops **ops_out, cplat_error *detail_out);

    /**
     *  @brief          自身のユーザーが、期待するサーバーのユーザーであることを確かめます。
     *  @param[in]      resolved   解決済みのエンドポイント。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @retval         CPLAT_OK                    期待するユーザーです。`CPLAT_IPC_SCOPE_SYSTEM` 以外では、確かめずに返します。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED 期待するユーザーと異なります。
     *  @return         上記以外は、自身のユーザーの取得の失敗に対応する結果コードを返します。
     */
    int cplat_ipc_internal_verify_own_user(const cplat_ipc_internal_resolved_endpoint *resolved,
                                           cplat_error *detail_out);

    /**
     *  @brief          接続したサーバーが、期待するユーザーで動いていることを確かめます。
     *  @param[in]      ops        トランスポートの操作テーブル。
     *  @param[in]      conn       対象の接続。
     *  @param[in]      resolved   解決済みのエンドポイント。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @retval         CPLAT_OK                    期待するユーザーです。
     *  @retval         CPLAT_ERR_WOULD_BLOCK       データを受け取るまで相手を識別できません。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED 期待するユーザーと異なるか、識別子を取得できません。
     *  @retval         CPLAT_ERR_OUT_OF_MEMORY     メモリを確保できません。
     *
     *  クライアントは、この関数だけで接続相手を確かめます。`CPLAT_OK` 以外の場合は、相手へ何も送らないでください。
     */
    int cplat_ipc_internal_verify_server(const cplat_ipc_internal_transport_ops *ops,
                                         cplat_ipc_internal_transport_conn *conn,
                                         const cplat_ipc_internal_resolved_endpoint *resolved, cplat_error *detail_out);

    /**
     *  @brief          受け付けたクライアントのユーザーを取得し、通信してよいユーザーであることを確かめます。
     *  @param[in]      ops        トランスポートの操作テーブル。
     *  @param[in]      conn       対象の接続。
     *  @param[in]      resolved   解決済みのエンドポイント。
     *  @param[out]     peer_out   クライアントのユーザーの識別子の格納先。成功した場合だけ書き換えます。
     *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
     *  @retval         CPLAT_OK                    通信してよいユーザーです。
     *  @retval         CPLAT_ERR_WOULD_BLOCK       データを受け取るまで相手を識別できません。受け取った後に確かめ直してください。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED 通信できないユーザーか、識別子を取得できません。
     *  @retval         CPLAT_ERR_OUT_OF_MEMORY     メモリを確保できません。
     *
     *  `CPLAT_IPC_SCOPE_SYSTEM` では、接続を許すかを OS が権限で判定済みのため、識別子を取得できれば成功とします。
     *  ほかのスコープでは、自身と同じユーザーだけを許します。\n
     *  サーバーは、この関数だけで接続相手を確かめます。`CPLAT_OK` 以外の場合は、相手のデータを解釈せず、
     *  相手へ何も送らないでください。
     */
    int cplat_ipc_internal_verify_client(const cplat_ipc_internal_transport_ops *ops,
                                         cplat_ipc_internal_transport_conn *conn,
                                         const cplat_ipc_internal_resolved_endpoint *resolved,
                                         cplat_account_id *peer_out, cplat_error *detail_out);

#if defined(PLATFORM_LINUX)
    /** @brief Linux の AF_UNIX トランスポートの操作テーブルを返します。 */
    const cplat_ipc_internal_transport_ops *cplat_ipc_internal_transport_unix_linux_ops(void);
#elif defined(PLATFORM_WINDOWS)
/** @brief Windows の名前付きパイプ トランスポートの操作テーブルを返します。 */
const cplat_ipc_internal_transport_ops *cplat_ipc_internal_transport_pipe_windows_ops(void);
#endif /* PLATFORM_ */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_IPC_INTERNAL_IPC_TRANSPORT_H */
