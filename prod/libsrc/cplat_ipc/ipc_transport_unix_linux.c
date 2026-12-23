/**
 *******************************************************************************
 *  @file           ipc_transport_unix_linux.c
 *  @brief          Linux の抽象名前空間の AF_UNIX ソケットによる、汎用 IPC 層のトランスポートを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_transport.h>

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include <cplat/crt/stdlib.h>
    #include <cplat/sync/sync.h>
    #include <assert.h>
    #include <errno.h>
    #include <fcntl.h>
    #include <poll.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>
    #include <sys/eventfd.h>
    #include <sys/socket.h>
    #include <sys/un.h>
    #include <unistd.h>

/*
 * 非ブロックの操作が待つ必要を表す値の比較を EAGAIN だけで行うため、EWOULDBLOCK と同じ値であることを確かめる。
 * Linux では 2 つは同じ値であり、POSIX は異なる値を許すため、異なる環境ではコンパイルを止める。
 * see: https://man7.org/linux/man-pages/man3/errno.3.html
 */
static_assert(EAGAIN == EWOULDBLOCK, "EAGAIN and EWOULDBLOCK must have the same value");

struct cplat_ipc_internal_transport_conn
{
    int fd;
};

struct cplat_ipc_internal_transport_listener
{
    int fd;
    int pad;
};

typedef struct cplat_ipc_internal_linux_entry
{
    cplat_ipc_internal_transport_conn *conn;
    void *user_data;
    int active;
    int pad;
} cplat_ipc_internal_linux_entry;

struct cplat_ipc_internal_transport_reactor
{
    cplat_ipc_internal_transport_listener *listener;
    cplat_local_lock *lock;
    cplat_ipc_internal_linux_entry *entries;
    struct pollfd *poll_fds;
    cplat_ipc_internal_linux_entry **poll_map;
    uint32_t max_connections;
    int wakeup_fd;
};

/**
 *  @brief          接続先へ期限まで接続を試み、接続ハンドルを返します。
 *  @param[in]      resolved    解決済みのエンドポイント。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     conn_out    接続したハンドルの格納先。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                                     cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out);

/**
 *  @brief          期限までに、指定した長さをすべて送信します。
 *  @param[in]      conn        対象の接続。
 *  @param[in]      buf         送信するデータ。
 *  @param[in]      size        長さ [byte]。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
                                    cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          期限までに、指定した長さをすべて受信します。
 *  @param[in]      conn        対象の接続。
 *  @param[out]     buf         受信したデータの格納先。
 *  @param[in]      size        長さ [byte]。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size,
                                    cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          待たずに、受信できる分だけを受信します。
 *  @param[in]      conn         対象の接続。
 *  @param[out]     buf          受信したデータの格納先。
 *  @param[in]      capacity     バッファーの容量 [byte]。
 *  @param[out]     received_out 受信したバイト数の格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity,
                                     size_t *received_out, cplat_error *detail_out);

/**
 *  @brief          送信の前に、相手が切断していないかを確かめます。
 *  @param[in]      conn 対象の接続。
 *  @return         再利用できる場合は 1、相手が切断したか想定外のデータがある場合は 0 を返します。
 */
static int unix_linux_conn_peer_alive(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          接続の送信側だけを閉じます。受信側は開いたままにします。
 *  @param[in]      conn       対象の接続。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out);

/**
 *  @brief          待機のために持つ資源を解放します。待機に `poll` を使い、資源を持たないため、何もしません。
 *  @param[in]      conn 対象の接続。
 */
static void unix_linux_conn_end_waits(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          接続を閉じ、ハンドルを解放します。
 *  @param[in]      conn 対象の接続。
 */
static void unix_linux_conn_close(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          待ち受けを開き、同じ宛先の二重起動を排他します。
 *  @param[in]      resolved     解決済みのエンドポイント。
 *  @param[in]      policy       アクセス権ポリシー。NULL 可。
 *  @param[out]     listener_out 開いたリスナーの格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved,
                                    const cplat_ipc_access_policy *policy,
                                    cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out);

/**
 *  @brief          待ち受けを閉じます。
 *  @param[in]      listener 対象のリスナー。
 */
static void unix_linux_listener_close(cplat_ipc_internal_transport_listener *listener);

/**
 *  @brief          接続の監視 (リアクター) を作ります。
 *  @param[in]      listener        対象のリスナー。
 *  @param[in]      max_connections 最大同時接続数。
 *  @param[out]     reactor_out     作成したリアクターの格納先。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                                     cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out);

/**
 *  @brief          接続を監視対象に加えます。
 *  @param[in]      reactor    対象のリアクター。
 *  @param[in]      conn       対象の接続。
 *  @param[in]      user_data  登録時に渡した任意ポインター。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor,
                                       cplat_ipc_internal_transport_conn *conn, void *user_data,
                                       cplat_error *detail_out);

/**
 *  @brief          接続を監視対象から外します。
 *  @param[in]      reactor 対象のリアクター。
 *  @param[in]      conn    対象の接続。
 */
static void unix_linux_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor,
                                           cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          受け付けと読み取り可能のイベントを待ちます。
 *  @param[in]      reactor         対象のリアクター。
 *  @param[in]      timeout         待機時間。無期限を指定できます。
 *  @param[out]     events_out      イベントの格納先。
 *  @param[in]      max_events      @p events_out の要素数。
 *  @param[out]     event_count_out 返したイベントの件数の格納先。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                                   cplat_ipc_internal_reactor_event *events_out, size_t max_events,
                                   size_t *event_count_out, cplat_error *detail_out);

/**
 *  @brief          待機中のリアクターを起こします。
 *  @param[in]      reactor 対象のリアクター。
 */
static void unix_linux_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          取り消した入出力の完了通知を、期限まで受け取ります。
 *  @param[in]      reactor    対象のリアクター。
 *  @param[in]      deadline   単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_linux_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                                    cplat_error *detail_out);

/**
 *  @brief          リアクターを破棄します。
 *  @param[in]      reactor 対象のリアクター。
 */
static void unix_linux_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          抽象名前空間のアドレスを組み立て、アドレス長を名前の長さちょうどにそろえます。
 *  @param[in]      name     抽象名前空間の名前。
 *  @param[out]     addr_out 組み立てたアドレスの格納先。
 *  @param[out]     len_out  アドレス長の格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        `sun_path[0]` を NUL にします。
 *                  アドレス長が名前より長いと、末尾の NUL も名前の一部になり、サーバーとクライアントの名前が一致しなくなります。
 *  @see            https://man7.org/linux/man-pages/man7/unix.7.html
 */
static int build_abstract_sockaddr(const char *name, struct sockaddr_un *addr_out, socklen_t *len_out);

/**
 *  @brief          `SO_PEERCRED` で、相手の実効 uid が自身と同じであることを確かめます。
 *  @param[in]      fd 対象のファイル記述子。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @see            https://man7.org/linux/man-pages/man7/unix.7.html
 */
static int verify_peer_uid(int fd);

/**
 *  @brief          接続を 1 件受け付け、相手の実効 uid を確かめます。
 *  @param[in]      listener_fd 待ち受けのファイル記述子。
 *  @param[out]     conn_out    接続したハンドルの格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        `accept4` で、非ブロッキングと close-on-exec を、受け付けと同時に設定します。
 *                  受け付ける接続がなければ、`CPLAT_ERR_NOT_FOUND` を返します。
 *                  実効 uid が異なる相手の接続は閉じて、`CPLAT_ERR_PERMISSION_DENIED` を返します。
 *  @see            https://man7.org/linux/man-pages/man2/accept.2.html
 */
static int accept_peer(int listener_fd, cplat_ipc_internal_transport_conn **conn_out);

/**
 *  @brief          ファイル記述子が送受信可能になるまで、期限まで待ちます。
 *  @param[in]      fd          対象のファイル記述子。
 *  @param[in]      events      待つイベント。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int wait_fd_ready(int fd, short events, cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          `errno` の値を cplat の結果コードへ変換します。
 *  @param[in]      err        `errno` の値。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         対応する cplat の結果コードを返します。
 */
static int map_errno_result(int err, cplat_error *detail_out);

static const cplat_ipc_internal_transport_ops g_unix_linux_ops = {
    unix_linux_client_connect,      unix_linux_conn_send_all,   unix_linux_conn_recv_all,
    unix_linux_conn_recv_some,      unix_linux_conn_peer_alive, unix_linux_conn_shutdown_send,
    unix_linux_conn_end_waits,      unix_linux_conn_close,      unix_linux_listener_open,
    unix_linux_listener_close,      unix_linux_reactor_create,  unix_linux_reactor_add_conn,
    unix_linux_reactor_remove_conn, unix_linux_reactor_wait,    unix_linux_reactor_wakeup,
    unix_linux_reactor_drain,       unix_linux_reactor_destroy};

/* Doxygen コメントは、宣言に記載 */

const cplat_ipc_internal_transport_ops *cplat_ipc_internal_transport_unix_linux_ops(void)
{
    return &g_unix_linux_ops;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                                     cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out)
{
    struct sockaddr_un addr;
    socklen_t addr_len = 0;
    cplat_ipc_internal_transport_conn *conn = NULL;
    int fd = -1;
    int rc;

    *conn_out = NULL;
    rc = build_abstract_sockaddr(resolved->address, &addr, &addr_len);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /*
     * SOCK_NONBLOCK | SOCK_CLOEXEC により接続タイムアウト制御と子プロセスへの FD 漏洩防止を行う。
     * see: https://man7.org/linux/man-pages/man2/socket.2.html
     */
    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0)
    {
        return map_errno_result(errno, detail_out);
    }

    if (connect(fd, (const struct sockaddr *)&addr, addr_len) < 0)
    {
        int err = errno;

        /*
         * 非ブロッキングの connect は、EINTR で中断されても接続の確立を続ける。呼び直さずに、
         * EINPROGRESS と同じく書き込み可能の待機と SO_ERROR で完了を判定する。
         * see: https://man7.org/linux/man-pages/man2/connect.2.html
         */
        if ((err == EINPROGRESS) || (err == EAGAIN) || (err == EINTR))
        {
            int so_err = 0;
            socklen_t so_len = (socklen_t)sizeof(so_err);

            rc = wait_fd_ready(fd, POLLOUT, deadline, detail_out);
            if (rc != CPLAT_OK)
            {
                close(fd);
                return rc;
            }

            if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &so_err, &so_len) < 0)
            {
                int get_err = errno;
                close(fd);
                return map_errno_result(get_err, detail_out);
            }

            if (so_err != 0)
            {
                close(fd);
                return map_errno_result(so_err, detail_out);
            }
        }
        else
        {
            close(fd);
            return map_errno_result(err, detail_out);
        }
    }

    /* 接続先のサーバーが、自身と同じ実効ユーザーのプロセスであることを確かめる。 */
    rc = verify_peer_uid(fd);
    if (rc != CPLAT_OK)
    {
        close(fd);
        return rc;
    }

    conn = (cplat_ipc_internal_transport_conn *)cplat_calloc(1U, sizeof(*conn));
    if (conn == NULL)
    {
        close(fd);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    conn->fd = fd;
    *conn_out = conn;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
                                    cplat_deadline deadline, cplat_error *detail_out)
{
    const uint8_t *ptr = (const uint8_t *)buf;
    size_t sent = 0U;

    while (sent < size)
    {
        /*
         * 相手プロセス終了時に SIGPIPE で呼び出し元プロセスが落ちないよう MSG_NOSIGNAL を付与する。
         * see: https://man7.org/linux/man-pages/man2/send.2.html
         */
        ssize_t n = send(conn->fd, ptr + sent, size - sent, MSG_NOSIGNAL);
        if (n > 0)
        {
            sent += (size_t)n;
            continue;
        }

        if (n < 0)
        {
            int err = errno;
            if (err == EINTR)
            {
                continue;
            }

            if (err == EAGAIN)
            {
                int rc = wait_fd_ready(conn->fd, POLLOUT, deadline, detail_out);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }

                continue;
            }

            if ((err == EPIPE) || (err == ECONNRESET))
            {
                cplat_error_capture_errno(detail_out, err);
                return CPLAT_ERR_EOF;
            }

            return map_errno_result(err, detail_out);
        }

        return CPLAT_ERR_EOF;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size,
                                    cplat_deadline deadline, cplat_error *detail_out)
{
    uint8_t *ptr = (uint8_t *)buf;
    size_t received = 0U;

    while (received < size)
    {
        ssize_t n = recv(conn->fd, ptr + received, size - received, 0);
        if (n > 0)
        {
            received += (size_t)n;
            continue;
        }

        if (n == 0)
        {
            return CPLAT_ERR_EOF;
        }

        {
            int err = errno;
            if (err == EINTR)
            {
                continue;
            }

            if (err == EAGAIN)
            {
                int rc = wait_fd_ready(conn->fd, POLLIN, deadline, detail_out);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }

                continue;
            }

            if (err == ECONNRESET)
            {
                cplat_error_capture_errno(detail_out, err);
                return CPLAT_ERR_EOF;
            }

            return map_errno_result(err, detail_out);
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity,
                                     size_t *received_out, cplat_error *detail_out)
{
    *received_out = 0U;

    for (;;)
    {
        ssize_t n = recv(conn->fd, buf, capacity, 0);
        if (n > 0)
        {
            *received_out = (size_t)n;
            return CPLAT_OK;
        }

        if (n == 0)
        {
            return CPLAT_ERR_EOF;
        }

        {
            int err = errno;
            if (err == EINTR)
            {
                continue;
            }

            if (err == EAGAIN)
            {
                return CPLAT_OK;
            }

            if (err == ECONNRESET)
            {
                cplat_error_capture_errno(detail_out, err);
                return CPLAT_ERR_EOF;
            }

            return map_errno_result(err, detail_out);
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_conn_peer_alive(cplat_ipc_internal_transport_conn *conn)
{
    uint8_t probe = 0U;
    ssize_t n;

    /* 受信できる EOF、または想定外の受信済みデータがあれば、接続を再利用できないと判断する。 */
    do
    {
        n = recv(conn->fd, &probe, sizeof(probe), MSG_PEEK | MSG_DONTWAIT);
    } while ((n < 0) && (errno == EINTR));

    if (n < 0)
    {
        return (errno == EAGAIN) ? 1 : 0;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out)
{
    if (shutdown(conn->fd, SHUT_WR) != 0)
    {
        return map_errno_result(errno, detail_out);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_linux_conn_end_waits(cplat_ipc_internal_transport_conn *conn)
{
    (void)conn;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_linux_conn_close(cplat_ipc_internal_transport_conn *conn)
{
    if (conn == NULL)
    {
        return;
    }

    if (conn->fd >= 0)
    {
        close(conn->fd);
        conn->fd = -1;
    }

    cplat_free(conn);
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved,
                                    const cplat_ipc_access_policy *policy,
                                    cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out)
{
    struct sockaddr_un addr;
    socklen_t addr_len = 0;
    cplat_ipc_internal_transport_listener *listener = NULL;
    int fd = -1;
    int rc;

    *listener_out = NULL;

    if ((policy != NULL) && (policy->mode != CPLAT_IPC_ACCESS_CURRENT_USER))
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    rc = build_abstract_sockaddr(resolved->address, &addr, &addr_len);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0)
    {
        return map_errno_result(errno, detail_out);
    }

    /* 抽象名前空間では、同じ名前の bind が EADDRINUSE で失敗することが、二重起動の排他になる。 */
    if (bind(fd, (const struct sockaddr *)&addr, addr_len) < 0)
    {
        int err = errno;
        close(fd);
        return map_errno_result(err, detail_out);
    }

    if (listen(fd, SOMAXCONN) < 0)
    {
        int err = errno;
        close(fd);
        return map_errno_result(err, detail_out);
    }

    listener = (cplat_ipc_internal_transport_listener *)cplat_calloc(1U, sizeof(*listener));
    if (listener == NULL)
    {
        close(fd);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    listener->fd = fd;

    *listener_out = listener;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_linux_listener_close(cplat_ipc_internal_transport_listener *listener)
{
    if (listener == NULL)
    {
        return;
    }

    if (listener->fd >= 0)
    {
        close(listener->fd);
        listener->fd = -1;
    }

    cplat_free(listener);
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                                     cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out)
{
    cplat_ipc_internal_transport_reactor *reactor = NULL;
    int rc;

    *reactor_out = NULL;
    reactor = (cplat_ipc_internal_transport_reactor *)cplat_calloc(1U, sizeof(*reactor));
    if (reactor == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    reactor->listener = listener;
    reactor->max_connections = max_connections;
    reactor->wakeup_fd = eventfd(0U, EFD_NONBLOCK | EFD_CLOEXEC);
    if (reactor->wakeup_fd < 0)
    {
        int err = errno;
        cplat_free(reactor);
        return map_errno_result(err, detail_out);
    }

    rc = cplat_local_lock_create(&reactor->lock);
    if (rc != CPLAT_OK)
    {
        close(reactor->wakeup_fd);
        cplat_free(reactor);
        return rc;
    }

    reactor->entries =
        (cplat_ipc_internal_linux_entry *)cplat_calloc((size_t)max_connections, sizeof(*reactor->entries));
    reactor->poll_fds = (struct pollfd *)cplat_calloc((size_t)max_connections + 2U, sizeof(*reactor->poll_fds));
    reactor->poll_map =
        (cplat_ipc_internal_linux_entry **)cplat_calloc((size_t)max_connections + 2U, sizeof(*reactor->poll_map));
    if ((reactor->entries == NULL) || (reactor->poll_fds == NULL) || (reactor->poll_map == NULL))
    {
        unix_linux_reactor_destroy(reactor);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    *reactor_out = reactor;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor,
                                       cplat_ipc_internal_transport_conn *conn, void *user_data,
                                       cplat_error *detail_out)
{
    uint32_t i;

    (void)detail_out;
    cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

    for (i = 0U; i < reactor->max_connections; ++i)
    {
        if (reactor->entries[i].active == 0)
        {
            reactor->entries[i].conn = conn;
            reactor->entries[i].user_data = user_data;
            reactor->entries[i].active = 1;
            cplat_local_lock_unlock(reactor->lock);
            return CPLAT_OK;
        }
    }

    cplat_local_lock_unlock(reactor->lock);

    return CPLAT_ERR_LIMIT_EXCEEDED;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_linux_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor,
                                           cplat_ipc_internal_transport_conn *conn)
{
    uint32_t i;

    cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

    for (i = 0U; i < reactor->max_connections; ++i)
    {
        if ((reactor->entries[i].active != 0) && (reactor->entries[i].conn == conn))
        {
            reactor->entries[i].conn = NULL;
            reactor->entries[i].user_data = NULL;
            reactor->entries[i].active = 0;
            break;
        }
    }

    cplat_local_lock_unlock(reactor->lock);
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                                   cplat_ipc_internal_reactor_event *events_out, size_t max_events,
                                   size_t *event_count_out, cplat_error *detail_out)
{
    nfds_t nfds = 0U;
    uint32_t i;
    size_t count = 0U;
    int ready;
    int32_t timeout_ms;
    cplat_deadline deadline;
    int rc;

    /* 不正な時間幅は、ミリ秒への変換が CPLAT_ERR_INVALID_ARGUMENT で拒否する。 */
    if (cplat_timespan_to_wait_milliseconds(&timeout, &timeout_ms) != CPLAT_OK)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *event_count_out = 0U;

    /* EINTR の後に残り時間を計算し直すため、待機の前に期限を作る。 */
    rc = cplat_deadline_from_timespan(&timeout, &deadline);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    reactor->poll_fds[nfds].fd = reactor->wakeup_fd;
    reactor->poll_fds[nfds].events = POLLIN;
    reactor->poll_fds[nfds].revents = 0;
    reactor->poll_map[nfds] = NULL;
    nfds++;

    reactor->poll_fds[nfds].fd = reactor->listener->fd;
    reactor->poll_fds[nfds].events = POLLIN;
    reactor->poll_fds[nfds].revents = 0;
    reactor->poll_map[nfds] = NULL;
    nfds++;

    cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

    for (i = 0U; i < reactor->max_connections; ++i)
    {
        if (reactor->entries[i].active != 0)
        {
            reactor->poll_fds[nfds].fd = reactor->entries[i].conn->fd;
            reactor->poll_fds[nfds].events = POLLIN;
            reactor->poll_fds[nfds].revents = 0;
            reactor->poll_map[nfds] = &reactor->entries[i];
            nfds++;
        }
    }

    cplat_local_lock_unlock(reactor->lock);

    /*
     * poll は SA_RESTART でも再開されず EINTR で戻るため、期限の前に戻らないよう、残り時間で待ち直す。
     * see: https://man7.org/linux/man-pages/man7/signal.7.html
     */
    for (;;)
    {
        int err;

        ready = poll(reactor->poll_fds, nfds, timeout_ms);
        if (ready >= 0)
        {
            break;
        }

        err = errno;
        if (err != EINTR)
        {
            return map_errno_result(err, detail_out);
        }

        /* 残り時間を求められない場合は、待たずに 1 回だけ確かめる。 */
        if (cplat_deadline_remaining_wait_milliseconds(&deadline, &timeout_ms) != CPLAT_OK)
        {
            timeout_ms = 0;
        }
    }

    if (ready == 0)
    {
        return CPLAT_OK;
    }

    if ((reactor->poll_fds[0].revents & POLLIN) != 0)
    {
        uint64_t val = 0U;
        while (read(reactor->wakeup_fd, &val, sizeof(val)) > 0)
        {
        }
    }

    if ((reactor->poll_fds[1].revents & POLLIN) != 0)
    {
        while (count < max_events)
        {
            cplat_ipc_internal_transport_conn *accepted = NULL;
            int accept_rc = accept_peer(reactor->listener->fd, &accepted);

            if (accept_rc == CPLAT_ERR_NOT_FOUND)
            {
                break;
            }

            if (accept_rc != CPLAT_OK)
            {
                /* 実効ユーザーが異なる相手の接続は閉じて捨て、残りの接続の受け付けを続ける。 */
                continue;
            }

            memset(&events_out[count], 0, sizeof(events_out[count]));
            events_out[count].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT;
            events_out[count].accepted_conn = accepted;
            count++;
        }
    }

    for (nfds_t idx = 2U; (idx < nfds) && (count < max_events); ++idx)
    {
        short revents = reactor->poll_fds[idx].revents;
        cplat_ipc_internal_linux_entry *entry = reactor->poll_map[idx];
        void *user_data = NULL;
        int still_active = 0;

        /* poll_map の添字 2 以降には、直前で entries の要素を設定しており、NULL にならない (NULL は先頭の 2 つだけ)。 */
        if (revents == 0)
        {
            continue;
        }

        cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

        if (entry->active != 0)
        {
            user_data = entry->user_data;
            entry->conn = NULL;
            entry->user_data = NULL;
            entry->active = 0;
            still_active = 1;
        }

        cplat_local_lock_unlock(reactor->lock);

        if (still_active == 0)
        {
            continue;
        }

        memset(&events_out[count], 0, sizeof(events_out[count]));
        events_out[count].user_data = user_data;

        if (((revents & (POLLERR | POLLNVAL)) != 0) || (((revents & POLLHUP) != 0) && ((revents & POLLIN) == 0)))
        {
            events_out[count].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_CLOSED;
        }
        else
        {
            events_out[count].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE;
        }

        count++;
    }

    *event_count_out = count;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_linux_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor)
{
    uint64_t one = 1U;

    if ((reactor != NULL) && (reactor->wakeup_fd >= 0))
    {
        ssize_t ignored = write(reactor->wakeup_fd, &one, sizeof(one));
        (void)ignored;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int unix_linux_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                                    cplat_error *detail_out)
{
    /* 非同期の入出力を使わないため、受け取る完了通知はありません。 */
    (void)reactor;
    (void)deadline;
    (void)detail_out;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_linux_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor)
{
    if (reactor == NULL)
    {
        return;
    }

    cplat_free(reactor->poll_map);
    cplat_free(reactor->poll_fds);
    cplat_free(reactor->entries);

    if (reactor->lock != NULL)
    {
        cplat_local_lock_dispose(reactor->lock);
    }

    if (reactor->wakeup_fd >= 0)
    {
        close(reactor->wakeup_fd);
    }

    cplat_free(reactor);
}

/* Doxygen コメントは、宣言に記載 */

static int build_abstract_sockaddr(const char *name, struct sockaddr_un *addr_out, socklen_t *len_out)
{
    size_t name_len = strlen(name);
    if ((name_len == 0U) || (name_len > CPLAT_IPC_INTERNAL_ABSTRACT_NAME_MAX_LEN))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(addr_out, 0, sizeof(*addr_out));
    addr_out->sun_family = AF_UNIX;
    memcpy(&addr_out->sun_path[1], name, name_len);
    *len_out = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + 1U + name_len);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int verify_peer_uid(int fd)
{
    struct ucred cred;
    socklen_t cred_len = (socklen_t)sizeof(cred);

    memset(&cred, 0, sizeof(cred));

    if (getsockopt(fd, SOL_SOCKET, SO_PEERCRED, &cred, &cred_len) < 0)
    {
        return map_errno_result(errno, NULL);
    }

    return (cred.uid == geteuid()) ? CPLAT_OK : CPLAT_ERR_PERMISSION_DENIED;
}

/* Doxygen コメントは、宣言に記載 */

static int accept_peer(int listener_fd, cplat_ipc_internal_transport_conn **conn_out)
{
    cplat_ipc_internal_transport_conn *accepted = NULL;
    int client_fd;
    int rc;

    *conn_out = NULL;

    do
    {
        client_fd = accept4(listener_fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    } while ((client_fd < 0) && (errno == EINTR));

    if (client_fd < 0)
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    rc = verify_peer_uid(client_fd);
    if (rc != CPLAT_OK)
    {
        close(client_fd);
        return rc;
    }

    accepted = (cplat_ipc_internal_transport_conn *)cplat_calloc(1U, sizeof(*accepted));
    if (accepted == NULL)
    {
        close(client_fd);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    accepted->fd = client_fd;
    *conn_out = accepted;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int wait_fd_ready(int fd, short events, cplat_deadline deadline, cplat_error *detail_out)
{
    for (;;)
    {
        struct pollfd pfd;
        int32_t wait_ms;
        int rc;

        pfd.fd = fd;
        pfd.events = events;
        pfd.revents = 0;

        /* 残り時間を求められない場合は、待たずに 1 回だけ確かめる。 */
        if (cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms) != CPLAT_OK)
        {
            wait_ms = 0;
        }

        rc = poll(&pfd, 1U, wait_ms);
        if (rc > 0)
        {
            return CPLAT_OK;
        }

        if (rc == 0)
        {
            return CPLAT_ERR_TIMEOUT;
        }

        if (errno == EINTR)
        {
            continue;
        }

        return map_errno_result(errno, detail_out);
    }
}

/* Doxygen コメントは、宣言に記載 */

static int map_errno_result(int err, cplat_error *detail_out)
{
    cplat_error_capture_errno(detail_out, err);

    if ((err == ENOENT) || (err == ECONNREFUSED))
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    if ((err == EACCES) || (err == EPERM))
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    if (err == ETIMEDOUT)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    if ((err == EADDRINUSE) || (err == EBUSY))
    {
        return CPLAT_ERR_BUSY;
    }

    if (err == ENOMEM)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    return cplat_error_to_result(detail_out);
}

#else

typedef int cplat_ipc_internal_transport_unix_linux_unused_t;

#endif /* PLATFORM_LINUX */
