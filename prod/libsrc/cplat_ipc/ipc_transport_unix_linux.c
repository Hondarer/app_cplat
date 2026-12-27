/**
 *******************************************************************************
 *  @file           ipc_transport_unix_linux.c
 *  @brief          Linux の AF_UNIX ソケットによる、汎用 IPC 層のトランスポートを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  `CPLAT_IPC_SCOPE_USER` と `CPLAT_IPC_SCOPE_CUSTOM` では、抽象名前空間のソケットを使います。\n
 *  `CPLAT_IPC_SCOPE_SYSTEM` では、接続を許す範囲を OS の権限で制御するため、`/run` の下のソケット ファイルを使います。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_transport.h>

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include <cplat/base/error.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/string.h>
    #include <cplat/net/socket_linux.h>
    #include <cplat/sync/sync.h>
    #include <assert.h>
    #include <errno.h>
    #include <fcntl.h>
    #include <poll.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>
    #include <sys/eventfd.h>
    #include <sys/file.h>
    #include <sys/socket.h>
    #include <sys/stat.h>
    #include <sys/types.h>
    #include <sys/un.h>
    #include <unistd.h>

/*
 * 非ブロックの操作が待つ必要を表す値の比較を EAGAIN だけで行うため、EWOULDBLOCK と同じ値であることを確かめる。
 * Linux では 2 つは同じ値であり、POSIX は異なる値を許すため、異なる環境ではコンパイルを止める。
 * see: https://man7.org/linux/man-pages/man3/errno.3.html
 */
static_assert(EAGAIN == EWOULDBLOCK, "EAGAIN and EWOULDBLOCK must have the same value");

/** 共通サービス空間の、ソケット ファイルの上にあるディレクトリの数 (名前空間、インスタンス、宛先)。 */
    #define SYSTEM_DIR_LEVELS 3U

/** 共通サービス空間の、二重起動を防ぐロック ファイルの名前。ソケット ファイルと同じディレクトリに置く。 */
    #define SYSTEM_LOCK_FILE_NAME "lock"

/** 共通サービス空間のディレクトリの権限。 */
    #define SYSTEM_DIR_MODE ((mode_t)0755)

/** 共通サービス空間のロック ファイルの権限。 */
    #define SYSTEM_LOCK_MODE ((mode_t)0600)

struct cplat_ipc_internal_transport_conn
{
    int fd;
};

struct cplat_ipc_internal_transport_listener
{
    int fd;
    int lock_fd; /* 二重起動を防ぐロック。使わない宛先では -1 */
    char socket_path
        [CPLAT_IPC_INTERNAL_UNIX_PATH_SIZE]; /* 停止のときに消すソケット ファイル。使わない宛先では空文字列 */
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
 *  @brief          接続相手の実効ユーザーの識別子を取得します。
 *  @param[in]      conn       対象の接続。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        接続した側と受け付けた側のどちらでも、接続の直後から取得できます。
 */
static int unix_linux_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                         cplat_error *detail_out);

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
 *  @brief          ソケット ファイルのパスから、アドレスを組み立てます。
 *  @param[in]      path     ソケット ファイルのパス。
 *  @param[out]     addr_out 組み立てたアドレスの格納先。
 *  @param[out]     len_out  アドレス長の格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int build_path_sockaddr(const char *path, struct sockaddr_un *addr_out, socklen_t *len_out);

/**
 *  @brief          空間スコープに応じて、アドレスを組み立てます。
 *  @param[in]      resolved 解決済みのエンドポイント。
 *  @param[out]     addr_out 組み立てたアドレスの格納先。
 *  @param[out]     len_out  アドレス長の格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int build_sockaddr(const cplat_ipc_internal_resolved_endpoint *resolved, struct sockaddr_un *addr_out,
                          socklen_t *len_out);

/**
 *  @brief          共通サービス空間の待ち受けの場所を用意し、二重起動を排他します。
 *  @param[in,out]  listener    対象のリスナー。取得したロックと、ソケット ファイルのパスを格納します。
 *  @param[in]      socket_path ソケット ファイルのパス。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        ディレクトリの確認、ロックの取得、前回の異常終了で残ったソケット ファイルの削除を、この順に行います。
 *                  ロックを取れた場合だけ、残っているソケット ファイルを使うサーバーがいないと判断できます。
 */
static int prepare_system_location(cplat_ipc_internal_transport_listener *listener, const char *socket_path,
                                   cplat_error *detail_out);

/**
 *  @brief          共通サービス空間のディレクトリを、上から順に用意して確かめます。
 *  @param[in]      socket_path ソケット ファイルのパス。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        下のディレクトリを操作する前に上のディレクトリを確かめるため、ほかのユーザーが途中の
 *                  ディレクトリを差し替えることはできません。
 */
static int prepare_system_dirs(const char *socket_path, cplat_error *detail_out);

/**
 *  @brief          ディレクトリを 1 つ用意し、ほかのユーザーが変更できないことを確かめます。
 *  @param[in]      path       ディレクトリのパス。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @retval         CPLAT_OK                    安全なディレクトリです。
 *  @retval         CPLAT_ERR_NOT_FOUND         ディレクトリがありません (root 以外の場合だけ返します)。
 *  @retval         CPLAT_ERR_PERMISSION_DENIED ディレクトリではないか、所有者か権限が安全ではありません。
 *  @return         上記以外は、OS の失敗に対応する結果コードを返します。
 *
 *  @details        root の場合は、ディレクトリがなければ 0755 で作ります。すでにあれば、権限を変えずに使います。
 */
static int prepare_system_dir(const char *path, cplat_error *detail_out);

/**
 *  @brief          接続を許す範囲に応じて、ソケット ファイルのグループと権限を設定します。
 *  @param[in]      socket_path ソケット ファイルのパス。
 *  @param[in]      policy      アクセス権ポリシー。NULL 可。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int apply_socket_policy(const char *socket_path, const cplat_ipc_access_policy *policy, cplat_error *detail_out);

/**
 *  @brief          接続を 1 件受け付けます。
 *  @param[in]      listener_fd 待ち受けのファイル記述子。
 *  @param[out]     conn_out    接続したハンドルの格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        `accept4` で、非ブロッキングと close-on-exec を、受け付けと同時に設定します。
 *                  受け付ける接続がなければ、`CPLAT_ERR_NOT_FOUND` を返します。
 *                  相手は確かめません。利用側が `cplat_ipc_internal_verify_client` で確かめます。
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
    unix_linux_client_connect,     unix_linux_conn_send_all,       unix_linux_conn_recv_all,
    unix_linux_conn_recv_some,     unix_linux_conn_peer_alive,     unix_linux_conn_get_peer_user,
    unix_linux_conn_shutdown_send, unix_linux_conn_end_waits,      unix_linux_conn_close,
    unix_linux_listener_open,      unix_linux_listener_close,      unix_linux_reactor_create,
    unix_linux_reactor_add_conn,   unix_linux_reactor_remove_conn, unix_linux_reactor_wait,
    unix_linux_reactor_wakeup,     unix_linux_reactor_drain,       unix_linux_reactor_destroy};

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
    rc = build_sockaddr(resolved, &addr, &addr_len);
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

static int unix_linux_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                         cplat_error *detail_out)
{
    return cplat_socket_linux_get_peer_account((cplat_socket)conn->fd, CPLAT_ACCOUNT_KIND_USER, id_out, detail_out);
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
    int rc;

    *listener_out = NULL;

    rc = build_sockaddr(resolved, &addr, &addr_len);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    listener = (cplat_ipc_internal_transport_listener *)cplat_calloc(1U, sizeof(*listener));
    if (listener == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    listener->fd = -1;
    listener->lock_fd = -1;

    if (resolved->scope == CPLAT_IPC_SCOPE_SYSTEM)
    {
        rc = prepare_system_location(listener, resolved->address, detail_out);
        if (rc != CPLAT_OK)
        {
            unix_linux_listener_close(listener);
            return rc;
        }
    }

    listener->fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (listener->fd < 0)
    {
        rc = map_errno_result(errno, detail_out);
        unix_linux_listener_close(listener);
        return rc;
    }

    /* 抽象名前空間では、同じ名前の bind が EADDRINUSE で失敗することが、二重起動の排他になる。 */
    if (bind(listener->fd, (const struct sockaddr *)&addr, addr_len) < 0)
    {
        rc = map_errno_result(errno, detail_out);
        unix_linux_listener_close(listener);
        return rc;
    }

    /* 待ち受けを始める前は接続できないため、権限を設定するまでの間に、許していないユーザーが接続することはない。 */
    if (resolved->scope == CPLAT_IPC_SCOPE_SYSTEM)
    {
        rc = apply_socket_policy(listener->socket_path, policy, detail_out);
        if (rc != CPLAT_OK)
        {
            unix_linux_listener_close(listener);
            return rc;
        }
    }

    if (listen(listener->fd, SOMAXCONN) < 0)
    {
        rc = map_errno_result(errno, detail_out);
        unix_linux_listener_close(listener);
        return rc;
    }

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

    /*
     * 次に起動したサーバーのソケット ファイルを消さないよう、ロックを持ったまま消す。
     * 消せずに残っても、次の起動がロックを取った後に消すため、失敗は扱わない。
     */
    if (listener->socket_path[0] != '\0')
    {
        (void)unlink(listener->socket_path);
    }

    if (listener->fd >= 0)
    {
        close(listener->fd);
        listener->fd = -1;
    }

    /*
     * ロック ファイルは消さない。消すと、消す前に開いた別のサーバーが、名前のないファイルのロックを取り、
     * 新しいファイルのロックを取ったサーバーと同時に動く場合がある。
     */
    if (listener->lock_fd >= 0)
    {
        close(listener->lock_fd);
        listener->lock_fd = -1;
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
                /* メモリを確保できなかった接続は閉じて捨て、残りの接続の受け付けを続ける。 */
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

static int build_path_sockaddr(const char *path, struct sockaddr_un *addr_out, socklen_t *len_out)
{
    size_t path_len = strlen(path);
    if ((path_len == 0U) || (path_len > CPLAT_IPC_INTERNAL_SOCKET_PATH_MAX_LEN))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(addr_out, 0, sizeof(*addr_out));
    addr_out->sun_family = AF_UNIX;
    memcpy(addr_out->sun_path, path, path_len);
    *len_out = (socklen_t)(offsetof(struct sockaddr_un, sun_path) + path_len + 1U);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int build_sockaddr(const cplat_ipc_internal_resolved_endpoint *resolved, struct sockaddr_un *addr_out,
                          socklen_t *len_out)
{
    if (resolved->scope == CPLAT_IPC_SCOPE_SYSTEM)
    {
        return build_path_sockaddr(resolved->address, addr_out, len_out);
    }

    return build_abstract_sockaddr(resolved->address, addr_out, len_out);
}

/* Doxygen コメントは、宣言に記載 */

static int prepare_system_location(cplat_ipc_internal_transport_listener *listener, const char *socket_path,
                                   cplat_error *detail_out)
{
    char lock_path[CPLAT_IPC_INTERNAL_UNIX_PATH_SIZE];
    char *file_name;
    int rc;

    rc = cplat_strcpy(lock_path, sizeof(lock_path), socket_path);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    file_name = strrchr(lock_path, '/');
    if (file_name == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    file_name++;
    rc = cplat_strcpy(file_name, sizeof(lock_path) - (size_t)(file_name - lock_path), SYSTEM_LOCK_FILE_NAME);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = prepare_system_dirs(socket_path, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    listener->lock_fd = open(lock_path, O_RDWR | O_CREAT | O_NOFOLLOW | O_CLOEXEC, SYSTEM_LOCK_MODE);
    if (listener->lock_fd < 0)
    {
        return map_errno_result(errno, detail_out);
    }

    /*
     * プロセスが強制終了した場合も、OS がロックを外すため、残ったロック ファイルは次の起動を妨げない。
     * see: https://man7.org/linux/man-pages/man2/flock.2.html
     */
    if (flock(listener->lock_fd, LOCK_EX | LOCK_NB) < 0)
    {
        const int err = errno;

        if (err == EAGAIN)
        {
            cplat_error_capture_errno(detail_out, err);
            return CPLAT_ERR_BUSY;
        }

        return map_errno_result(err, detail_out);
    }

    if ((unlink(socket_path) < 0) && (errno != ENOENT))
    {
        return map_errno_result(errno, detail_out);
    }

    /* ここから後の失敗と停止では、自身のソケット ファイルを消す。 */
    return cplat_strcpy(listener->socket_path, sizeof(listener->socket_path), socket_path);
}

/* Doxygen コメントは、宣言に記載 */

static int prepare_system_dirs(const char *socket_path, cplat_error *detail_out)
{
    char dir[CPLAT_IPC_INTERNAL_UNIX_PATH_SIZE];
    size_t dir_ends[SYSTEM_DIR_LEVELS];
    size_t level = SYSTEM_DIR_LEVELS;
    size_t i = strlen(socket_path);

    /* ソケット ファイルのパスの末尾から、各ディレクトリの終わりの位置を求める。 */
    while ((i > 0U) && (level > 0U))
    {
        i--;

        if (socket_path[i] == '/')
        {
            level--;
            dir_ends[level] = i;
        }
    }

    if (level > 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    for (level = 0U; level < SYSTEM_DIR_LEVELS; ++level)
    {
        int rc;

        memcpy(dir, socket_path, dir_ends[level]);
        dir[dir_ends[level]] = '\0';

        rc = prepare_system_dir(dir, detail_out);
        if (rc != CPLAT_OK)
        {
            return rc;
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int prepare_system_dir(const char *path, cplat_error *detail_out)
{
    const uid_t self = geteuid();
    struct stat status;
    int created = 0;
    int dir_fd;
    int rc = CPLAT_OK;

    if (self == 0U)
    {
        if (mkdir(path, SYSTEM_DIR_MODE) == 0)
        {
            created = 1;
        }
        else if (errno != EEXIST)
        {
            return map_errno_result(errno, detail_out);
        }
    }

    dir_fd = open(path, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
    if (dir_fd < 0)
    {
        const int err = errno;

        /*
         * シンボリック リンクと、ディレクトリ以外のファイルは、安全な宛先ではないものとして扱う。
         * see: https://man7.org/linux/man-pages/man2/open.2.html
         */
        if ((err == ELOOP) || (err == ENOTDIR))
        {
            cplat_error_capture_errno(detail_out, err);
            return CPLAT_ERR_PERMISSION_DENIED;
        }

        return map_errno_result(err, detail_out);
    }

    /* mkdir の権限は umask で狭まり、ほかのユーザーが宛先へたどり着けなくなるため、作ったディレクトリに設定し直す。 */
    if ((created != 0) && (fchmod(dir_fd, SYSTEM_DIR_MODE) < 0))
    {
        rc = map_errno_result(errno, detail_out);
    }
    else if (fstat(dir_fd, &status) < 0)
    {
        rc = map_errno_result(errno, detail_out);
    }
    else if (((status.st_uid != 0U) && (status.st_uid != self)) || ((status.st_mode & (S_IWGRP | S_IWOTH)) != 0U))
    {
        cplat_error_capture_errno(detail_out, EACCES);
        rc = CPLAT_ERR_PERMISSION_DENIED;
    }

    close(dir_fd);

    return rc;
}

/* Doxygen コメントは、宣言に記載 */

static int apply_socket_policy(const char *socket_path, const cplat_ipc_access_policy *policy, cplat_error *detail_out)
{
    const cplat_ipc_access_mode access_mode = (policy != NULL) ? policy->mode : CPLAT_IPC_ACCESS_CURRENT_USER;
    mode_t file_mode = (mode_t)0600;

    if (access_mode == CPLAT_IPC_ACCESS_GROUP)
    {
        gid_t group;

        /* Linux の識別子の値は、ホストのバイト順の gid である。 */
        if (policy->group.size != sizeof(group))
        {
            cplat_error_capture_errno(detail_out, EINVAL);
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        memcpy(&group, policy->group.value, sizeof(group));

        if (chown(socket_path, (uid_t)-1, group) < 0)
        {
            return map_errno_result(errno, detail_out);
        }

        file_mode = (mode_t)0660;
    }
    else if (access_mode == CPLAT_IPC_ACCESS_AUTHENTICATED_USERS)
    {
        file_mode = (mode_t)0666;
    }

    /*
     * ソケット ファイルへの接続には、書き込みの権限が要る。bind が作るファイルの権限は umask で変わるため、設定し直す。
     * see: https://man7.org/linux/man-pages/man7/unix.7.html
     */
    if (chmod(socket_path, file_mode) < 0)
    {
        return map_errno_result(errno, detail_out);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int accept_peer(int listener_fd, cplat_ipc_internal_transport_conn **conn_out)
{
    cplat_ipc_internal_transport_conn *accepted = NULL;
    int client_fd;

    *conn_out = NULL;

    do
    {
        client_fd = accept4(listener_fd, NULL, NULL, SOCK_NONBLOCK | SOCK_CLOEXEC);
    } while ((client_fd < 0) && (errno == EINTR));

    if (client_fd < 0)
    {
        return CPLAT_ERR_NOT_FOUND;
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
