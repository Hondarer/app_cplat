/**
 *******************************************************************************
 *  @file           ipc_transport_unix_windows.c
 *  @brief          Windows の AF_UNIX ソケットによる、汎用 IPC 層のトランスポートを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_transport.h>

#include <cplat/base/macro.h>
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>

    #include <afunix.h>

    #include <cplat/account/account.h>
    #include <cplat/crt/stdio.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/string.h>
    #include <cplat/crt/sys/stat.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/net/byteorder.h>
    #include <cplat/sync/sync.h>
    #include <cplat/win32/win32.h>
    #include <cplat_ipc/ipc_win_security.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>

    /* AF_UNIX ソケット ファイルのリパース タグ。古い SDK では未定義のため補う。 */
    #ifndef IO_REPARSE_TAG_AF_UNIX
        #define IO_REPARSE_TAG_AF_UNIX (0x80000023L)
    #endif

struct cplat_ipc_internal_transport_conn
{
    SOCKET sock;
};

struct cplat_ipc_internal_transport_listener
{
    SOCKET sock;
    HANDLE instance_mutex;
    char address[CPLAT_IPC_INTERNAL_RESOLVED_ADDR_SIZE];
};

typedef struct cplat_ipc_internal_win_unix_entry
{
    cplat_ipc_internal_transport_conn *conn;
    void *user_data;
    int active;
    int pad;
} cplat_ipc_internal_win_unix_entry;

struct cplat_ipc_internal_transport_reactor
{
    cplat_ipc_internal_transport_listener *listener;
    cplat_local_lock *lock;
    cplat_ipc_internal_win_unix_entry *entries;
    WSAPOLLFD *poll_fds;
    cplat_ipc_internal_win_unix_entry **poll_map;
    SOCKET wakeup_read;
    SOCKET wakeup_write;
    uint32_t max_connections;
    uint32_t pad;
};

/*
 * Winsock の初期化状態。WSAStartup と WSACleanup は補助の DLL のロードとアンロードを伴うため、
 * ローダー ロックの中 (atexit の処理) で呼ぶとデッドロックのおそれがある。内部の後始末の段で
 * WSACleanup を呼ばず、プロセスの終了時に OS が回収する。
 * see: https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-wsastartup
 */
static cplat_once_flag g_wsa_once;
static int g_wsa_init_rc = CPLAT_ERR_UNKNOWN;

/**
 *  @brief          接続先へ期限まで接続を試み、接続ハンドルを返します。
 *  @param[in]      resolved    解決済みのエンドポイント。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     conn_out    接続したハンドルの格納先。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_win_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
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
static int unix_win_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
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
static int unix_win_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size,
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
static int unix_win_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity,
                                   size_t *received_out, cplat_error *detail_out);

/**
 *  @brief          送信の前に、相手が切断していないかを確かめます。
 *  @param[in]      conn 対象の接続。
 *  @return         再利用できる場合は 1、相手が切断したか想定外のデータがある場合は 0 を返します。
 *
 *  @details        受信できる EOF、または想定外の受信済みデータがあれば、接続を再利用できないと判断します。
 */
static int unix_win_conn_peer_alive(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          接続相手のユーザーの識別子として、自身の識別子を返します。
 *  @param[in]      conn       対象の接続。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        この方式は、接続と受け付けの中で相手のユーザーが自身と同じことを確かめ、異なる接続を閉じています。
 */
static int unix_win_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                       cplat_error *detail_out);

/**
 *  @brief          接続の送信側だけを閉じます。受信側は開いたままにします。
 *  @param[in]      conn       対象の接続。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_win_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out);

/**
 *  @brief          待機のために持つ資源を解放します。待機に `WSAPoll` を使い、資源を持たないため、何もしません。
 *  @param[in]      conn 対象の接続。
 */
static void unix_win_conn_end_waits(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          接続を閉じ、ハンドルを解放します。
 *  @param[in]      conn 対象の接続。
 */
static void unix_win_conn_close(cplat_ipc_internal_transport_conn *conn);

/**
 *  @brief          待ち受けを開き、同じ宛先の二重起動を排他します。
 *  @param[in]      resolved     解決済みのエンドポイント。
 *  @param[in]      policy       アクセス権ポリシー。NULL 可。
 *  @param[out]     listener_out 開いたリスナーの格納先。
 *  @param[out]     detail_out   詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_win_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved,
                                  const cplat_ipc_access_policy *policy,
                                  cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out);

/**
 *  @brief          待ち受けを閉じます。
 *  @param[in]      listener 対象のリスナー。
 */
static void unix_win_listener_close(cplat_ipc_internal_transport_listener *listener);

/**
 *  @brief          接続の監視 (リアクター) を作ります。
 *  @param[in]      listener        対象のリスナー。
 *  @param[in]      max_connections 最大同時接続数。
 *  @param[out]     reactor_out     作成したリアクターの格納先。
 *  @param[out]     detail_out      詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_win_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
                                   cplat_ipc_internal_transport_reactor **reactor_out, cplat_error *detail_out);

/**
 *  @brief          接続を監視対象に加えます。
 *  @param[in]      reactor    対象のリアクター。
 *  @param[in]      conn       対象の接続。
 *  @param[in]      user_data  登録時に渡した任意ポインター。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_win_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor,
                                     cplat_ipc_internal_transport_conn *conn, void *user_data, cplat_error *detail_out);

/**
 *  @brief          接続を監視対象から外します。
 *  @param[in]      reactor 対象のリアクター。
 *  @param[in]      conn    対象の接続。
 */
static void unix_win_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor,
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
static int unix_win_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                                 cplat_ipc_internal_reactor_event *events_out, size_t max_events,
                                 size_t *event_count_out, cplat_error *detail_out);

/**
 *  @brief          待機中のリアクターを起こします。
 *  @param[in]      reactor 対象のリアクター。
 */
static void unix_win_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          取り消した入出力の完了通知を、期限まで受け取ります。
 *  @param[in]      reactor    対象のリアクター。
 *  @param[in]      deadline   単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int unix_win_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                                  cplat_error *detail_out);

/**
 *  @brief          リアクターを破棄します。
 *  @param[in]      reactor 対象のリアクター。
 */
static void unix_win_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor);

/**
 *  @brief          Winsock を 1 回だけ初期化します。
 */
static void init_winsock_once(void);

/**
 *  @brief          Winsock を初期化済みにし、その結果を返します。
 *  @return         初期化の結果 (`CPLAT_OK` または `CPLAT_ERR_UNKNOWN`) を返します。
 */
static int ensure_winsock_ready(void);

/**
 *  @brief          ソケットを非ブロッキングにします。
 *  @param[in]      sock 対象のソケット。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_UNKNOWN` を返します。
 */
static int set_nonblocking(SOCKET sock);

/**
 *  @brief          接続したソケットの相手のプロセスが、自身と同じユーザーであることを確かめます。
 *  @param[in]      sock       接続したソケット。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         同じなら `CPLAT_OK`、メモリ確保に失敗した場合は `CPLAT_ERR_OUT_OF_MEMORY`、
 *                  相手の PID を得られない場合は `CPLAT_ERR_UNSUPPORTED`、
 *                  異なる場合や相手のユーザーを確かめられない場合は `CPLAT_ERR_PERMISSION_DENIED` を返します。
 */
static int verify_peer_user(SOCKET sock, cplat_error *detail_out);

/**
 *  @brief          AF_UNIX のアドレスを組み立てます。長すぎる場合は CPLAT_ERR_INVALID_ARGUMENT を返します。
 *  @param[in]      path     対象のパス (UTF-8)。
 *  @param[out]     addr_out 組み立てたアドレスの格納先。
 *  @param[out]     len_out  アドレス長の格納先。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int build_sockaddr_un(const char *path, SOCKADDR_UN *addr_out, int *len_out);

/**
 *  @brief          ソケット ファイルの存在と種類を確かめ、必要なら同じハンドルで削除します。
 *  @param[in]      path             対象のパス (UTF-8)。
 *  @param[in]      remove_if_socket 0 以外なら、ソケットの場合に削除する。
 *  @param[out]     exists_out       ファイルが存在した場合に 1 を格納する先。
 *  @param[out]     detail_out       詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        確認と削除の間に別のファイルへ置き換わることを防ぐため、開いたハンドルに対して処理します。
 *                  ソケット以外のファイルは削除せず、`CPLAT_ERR_BUSY` を返します。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getfileinformationbyhandleex
 *  @see            https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-setfileinformationbyhandle
 */
static int inspect_socket_file(const char *path, int remove_if_socket, int *exists_out, cplat_error *detail_out);

/**
 *  @brief          後始末として、ソケット ファイルである場合だけ削除します。
 *  @param[in]      path 対象のパス (UTF-8)。
 *
 *  @details        失敗は無視します。
 */
static void remove_socket_file(const char *path);

/**
 *  @brief          リアクターを起こすための、ループバックのソケットの対を作ります。
 *  @param[out]     read_out   読み取り側のソケットの格納先。
 *  @param[out]     write_out  書き込み側のソケットの格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int create_wakeup_pair(SOCKET *read_out, SOCKET *write_out, cplat_error *detail_out);

/**
 *  @brief          ソケットが送受信可能になるまで、期限まで待ちます。
 *  @param[in]      sock        対象のソケット。
 *  @param[in]      events      待つイベント。
 *  @param[in]      deadline    単調時計の期限。期限なしの場合は `deadline.infinite` が 1。
 *  @param[out]     detail_out  詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int wait_socket_ready(SOCKET sock, SHORT events, cplat_deadline deadline, cplat_error *detail_out);

/**
 *  @brief          子プロセスへ継承されない AF_UNIX のソケットを作ります。
 *  @return         作成したソケットを返します。失敗した場合は `INVALID_SOCKET` を返します。
 *
 *  @see            https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasocketw
 */
static SOCKET create_socket(void);

/**
 *  @brief          宛先ごとの名前付きミューテックスで、二重起動を排他します。
 *  @param[in]      address    解決済みのアドレス (UTF-8)。
 *  @param[out]     mutex_out  作成したミューテックスの格納先。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 *
 *  @details        ハンドルの存在で二重起動を排他します (所有は使いません)。
 *                  名前は、作成ユーザーの SID と解決したアドレスのハッシュから決め、DACL は作成ユーザーだけに許可します。
 *                  他のユーザーが同じ名前を先に作った場合は、`CPLAT_ERR_PERMISSION_DENIED` になります (起動の妨害は許容します)。
 *  @see            https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createmutexw
 */
static int acquire_instance_mutex(const char *address, HANDLE *mutex_out, cplat_error *detail_out);

/**
 *  @brief          バイト列の文字列を 64 ビット FNV-1a ハッシュへ加えます。
 *  @param[in]      text ハッシュに加える文字列。
 *  @param[in]      seed ハッシュの初期値。
 *  @return         加えた後のハッシュ値を返します。
 */
static uint64_t fnv1a_64_bytes(const char *text, uint64_t seed);

/**
 *  @brief          Winsock のエラーを cplat の結果コードへ変換します。
 *  @param[in]      wsa_err    Winsock のエラー値。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         対応する cplat の結果コードを返します。
 */
static int map_wsa_result(int wsa_err, cplat_error *detail_out);

static const cplat_ipc_internal_transport_ops g_unix_win_ops = {
    unix_win_client_connect,   unix_win_conn_send_all,       unix_win_conn_recv_all,      unix_win_conn_recv_some,
    unix_win_conn_peer_alive,  unix_win_conn_get_peer_user,  unix_win_conn_shutdown_send, unix_win_conn_end_waits,
    unix_win_conn_close,       unix_win_listener_open,       unix_win_listener_close,     unix_win_reactor_create,
    unix_win_reactor_add_conn, unix_win_reactor_remove_conn, unix_win_reactor_wait,       unix_win_reactor_wakeup,
    unix_win_reactor_drain,    unix_win_reactor_destroy};

/* Doxygen コメントは、宣言に記載 */

const cplat_ipc_internal_transport_ops *cplat_ipc_internal_transport_unix_windows_ops(void)
{
    return &g_unix_win_ops;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_client_connect(const cplat_ipc_internal_resolved_endpoint *resolved, cplat_deadline deadline,
                                   cplat_ipc_internal_transport_conn **conn_out, cplat_error *detail_out)
{
    SOCKADDR_UN addr;
    int addr_len = 0;
    SOCKET sock = INVALID_SOCKET;
    cplat_ipc_internal_transport_conn *conn = NULL;
    int rc;

    *conn_out = NULL;
    rc = ensure_winsock_ready();
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = build_sockaddr_un(resolved->address, &addr, &addr_len);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /*
     * Windows 10 1803+ のネイティブ AF_UNIX ソケットを使用する。
     * see: https://devblogs.microsoft.com/commandline/af_unix-comes-to-windows/
     */
    sock = create_socket();
    if (sock == INVALID_SOCKET)
    {
        return map_wsa_result(WSAGetLastError(), detail_out);
    }

    if (set_nonblocking(sock) != CPLAT_OK)
    {
        int err = WSAGetLastError();
        closesocket(sock);
        return map_wsa_result(err, detail_out);
    }

    if (connect(sock, (const struct sockaddr *)&addr, addr_len) == SOCKET_ERROR)
    {
        int err = WSAGetLastError();
        if ((err == WSAEWOULDBLOCK) || (err == WSAEINPROGRESS))
        {
            int so_err = 0;
            int so_len = (int)sizeof(so_err);

            rc = wait_socket_ready(sock, POLLWRNORM, deadline, detail_out);
            if (rc != CPLAT_OK)
            {
                closesocket(sock);
                return rc;
            }

            if (getsockopt(sock, SOL_SOCKET, SO_ERROR, (char *)&so_err, &so_len) == SOCKET_ERROR)
            {
                int get_err = WSAGetLastError();
                closesocket(sock);
                return map_wsa_result(get_err, detail_out);
            }

            if (so_err != 0)
            {
                closesocket(sock);
                return map_wsa_result(so_err, detail_out);
            }
        }
        else
        {
            closesocket(sock);
            return map_wsa_result(err, detail_out);
        }
    }

    /* 接続先のサーバーが、自身と同じユーザーのプロセスであることを確かめる。 */
    rc = verify_peer_user(sock, detail_out);
    if (rc != CPLAT_OK)
    {
        closesocket(sock);
        return rc;
    }

    conn = (cplat_ipc_internal_transport_conn *)cplat_calloc(1U, sizeof(*conn));
    if (conn == NULL)
    {
        closesocket(sock);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    conn->sock = sock;
    *conn_out = conn;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_conn_send_all(cplat_ipc_internal_transport_conn *conn, const void *buf, size_t size,
                                  cplat_deadline deadline, cplat_error *detail_out)
{
    const char *ptr = (const char *)buf;
    size_t sent = 0U;

    while (sent < size)
    {
        size_t chunk = size - sent;
        int send_len = (chunk > (size_t)INT32_MAX) ? INT32_MAX : (int)chunk;
        int n = send(conn->sock, ptr + sent, send_len, 0);
        if (n > 0)
        {
            sent += (size_t)n;
            continue;
        }

        if (n == SOCKET_ERROR)
        {
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK)
            {
                int rc = wait_socket_ready(conn->sock, POLLWRNORM, deadline, detail_out);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }

                continue;
            }

            if ((err == WSAECONNRESET) || (err == WSAECONNABORTED) || (err == WSAESHUTDOWN))
            {
                cplat_error_capture_windows_error(detail_out, (unsigned long)err);
                return CPLAT_ERR_EOF;
            }

            return map_wsa_result(err, detail_out);
        }

        return CPLAT_ERR_EOF;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_conn_recv_all(cplat_ipc_internal_transport_conn *conn, void *buf, size_t size,
                                  cplat_deadline deadline, cplat_error *detail_out)
{
    char *ptr = (char *)buf;
    size_t received = 0U;

    while (received < size)
    {
        size_t chunk = size - received;
        int recv_len = (chunk > (size_t)INT32_MAX) ? INT32_MAX : (int)chunk;
        int n = recv(conn->sock, ptr + received, recv_len, 0);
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
            int err = WSAGetLastError();
            if (err == WSAEWOULDBLOCK)
            {
                int rc = wait_socket_ready(conn->sock, POLLRDNORM, deadline, detail_out);
                if (rc != CPLAT_OK)
                {
                    return rc;
                }

                continue;
            }

            if ((err == WSAECONNRESET) || (err == WSAECONNABORTED))
            {
                cplat_error_capture_windows_error(detail_out, (unsigned long)err);
                return CPLAT_ERR_EOF;
            }

            return map_wsa_result(err, detail_out);
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_conn_recv_some(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity,
                                   size_t *received_out, cplat_error *detail_out)
{
    int recv_len = (capacity > (size_t)INT32_MAX) ? INT32_MAX : (int)capacity;
    int n;

    *received_out = 0U;
    n = recv(conn->sock, (char *)buf, recv_len, 0);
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
        int err = WSAGetLastError();
        if (err == WSAEWOULDBLOCK)
        {
            return CPLAT_OK;
        }

        if ((err == WSAECONNRESET) || (err == WSAECONNABORTED))
        {
            cplat_error_capture_windows_error(detail_out, (unsigned long)err);
            return CPLAT_ERR_EOF;
        }

        return map_wsa_result(err, detail_out);
    }
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_conn_peer_alive(cplat_ipc_internal_transport_conn *conn)
{
    char probe = 0;
    int n = recv(conn->sock, &probe, 1, MSG_PEEK);

    if (n == SOCKET_ERROR)
    {
        return (WSAGetLastError() == WSAEWOULDBLOCK) ? 1 : 0;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_conn_get_peer_user(cplat_ipc_internal_transport_conn *conn, cplat_account_id *id_out,
                                       cplat_error *detail_out)
{
    (void)conn;

    return cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, id_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_conn_shutdown_send(cplat_ipc_internal_transport_conn *conn, cplat_error *detail_out)
{
    if (shutdown(conn->sock, SD_SEND) == SOCKET_ERROR)
    {
        return map_wsa_result(WSAGetLastError(), detail_out);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_win_conn_end_waits(cplat_ipc_internal_transport_conn *conn)
{
    (void)conn;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_win_conn_close(cplat_ipc_internal_transport_conn *conn)
{
    if (conn == NULL)
    {
        return;
    }

    if (conn->sock != INVALID_SOCKET)
    {
        closesocket(conn->sock);
        conn->sock = INVALID_SOCKET;
    }

    cplat_free(conn);
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_listener_open(const cplat_ipc_internal_resolved_endpoint *resolved,
                                  const cplat_ipc_access_policy *policy,
                                  cplat_ipc_internal_transport_listener **listener_out, cplat_error *detail_out)
{
    SOCKADDR_UN addr;
    int addr_len = 0;
    SOCKET sock = INVALID_SOCKET;
    HANDLE instance_mutex = NULL;
    cplat_ipc_internal_transport_listener *listener = NULL;
    int exists = 0;
    int rc;

    *listener_out = NULL;

    if ((policy != NULL) && (policy->mode != CPLAT_IPC_ACCESS_CURRENT_USER))
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    rc = ensure_winsock_ready();
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = build_sockaddr_un(resolved->address, &addr, &addr_len);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* 同じ宛先のサーバーの二重起動は、名前付きミューテックスの存在だけで排他する (ファイルを作らない)。 */
    rc = acquire_instance_mutex(resolved->address, &instance_mutex, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_makedirs(resolved->parent_dir, detail_out);
    if (rc == CPLAT_OK)
    {
        /* 排他を得たので、残ったソケット ファイルは稼働中のサーバーのものではない。種類を確かめて削除する。 */
        rc = inspect_socket_file(resolved->address, 1, &exists, detail_out);
    }

    if (rc != CPLAT_OK)
    {
        CloseHandle(instance_mutex);
        return rc;
    }

    sock = create_socket();
    if (sock == INVALID_SOCKET)
    {
        CloseHandle(instance_mutex);
        return map_wsa_result(WSAGetLastError(), detail_out);
    }

    if ((set_nonblocking(sock) != CPLAT_OK) || (bind(sock, (const struct sockaddr *)&addr, addr_len) == SOCKET_ERROR))
    {
        int err = WSAGetLastError();
        closesocket(sock);
        CloseHandle(instance_mutex);
        return map_wsa_result(err, detail_out);
    }

    if (listen(sock, SOMAXCONN) == SOCKET_ERROR)
    {
        int err = WSAGetLastError();
        closesocket(sock);
        remove_socket_file(resolved->address);
        CloseHandle(instance_mutex);
        return map_wsa_result(err, detail_out);
    }

    listener = (cplat_ipc_internal_transport_listener *)cplat_calloc(1U, sizeof(*listener));
    if (listener == NULL)
    {
        closesocket(sock);
        remove_socket_file(resolved->address);
        CloseHandle(instance_mutex);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    listener->sock = sock;
    listener->instance_mutex = instance_mutex;
    rc = cplat_strcpy(listener->address, sizeof(listener->address), resolved->address);
    if (rc != CPLAT_OK)
    {
        cplat_free(listener);
        closesocket(sock);
        remove_socket_file(resolved->address);
        CloseHandle(instance_mutex);
        return rc;
    }

    *listener_out = listener;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_win_listener_close(cplat_ipc_internal_transport_listener *listener)
{
    if (listener == NULL)
    {
        return;
    }

    if (listener->sock != INVALID_SOCKET)
    {
        closesocket(listener->sock);
        listener->sock = INVALID_SOCKET;
    }

    if (listener->address[0] != '\0')
    {
        remove_socket_file(listener->address);
        listener->address[0] = '\0';
    }

    /* ソケット ファイルを消してから、排他を解放する。 */
    if (listener->instance_mutex != NULL)
    {
        CloseHandle(listener->instance_mutex);
        listener->instance_mutex = NULL;
    }

    cplat_free(listener);
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_reactor_create(cplat_ipc_internal_transport_listener *listener, uint32_t max_connections,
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
    reactor->wakeup_read = INVALID_SOCKET;
    reactor->wakeup_write = INVALID_SOCKET;

    rc = create_wakeup_pair(&reactor->wakeup_read, &reactor->wakeup_write, detail_out);
    if (rc != CPLAT_OK)
    {
        cplat_free(reactor);
        return rc;
    }

    rc = cplat_local_lock_create(&reactor->lock);
    if (rc != CPLAT_OK)
    {
        unix_win_reactor_destroy(reactor);
        return rc;
    }

    reactor->entries =
        (cplat_ipc_internal_win_unix_entry *)cplat_calloc((size_t)max_connections, sizeof(*reactor->entries));
    reactor->poll_fds = (WSAPOLLFD *)cplat_calloc((size_t)max_connections + 2U, sizeof(*reactor->poll_fds));
    reactor->poll_map =
        (cplat_ipc_internal_win_unix_entry **)cplat_calloc((size_t)max_connections + 2U, sizeof(*reactor->poll_map));
    if ((reactor->entries == NULL) || (reactor->poll_fds == NULL) || (reactor->poll_map == NULL))
    {
        unix_win_reactor_destroy(reactor);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    *reactor_out = reactor;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_reactor_add_conn(cplat_ipc_internal_transport_reactor *reactor,
                                     cplat_ipc_internal_transport_conn *conn, void *user_data, cplat_error *detail_out)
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

static void unix_win_reactor_remove_conn(cplat_ipc_internal_transport_reactor *reactor,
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

static int unix_win_reactor_wait(cplat_ipc_internal_transport_reactor *reactor, cplat_timespan timeout,
                                 cplat_ipc_internal_reactor_event *events_out, size_t max_events,
                                 size_t *event_count_out, cplat_error *detail_out)
{
    ULONG nfds = 0U;
    uint32_t i;
    size_t count = 0U;
    int ready;
    int32_t timeout_ms;

    *event_count_out = 0U;

    /* 不正な時間幅は、ミリ秒への変換が CPLAT_ERR_INVALID_ARGUMENT で拒否する。 */
    if (cplat_timespan_to_wait_milliseconds(&timeout, &timeout_ms) != CPLAT_OK)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    reactor->poll_fds[nfds].fd = reactor->wakeup_read;
    reactor->poll_fds[nfds].events = POLLRDNORM;
    reactor->poll_fds[nfds].revents = 0;
    reactor->poll_map[nfds] = NULL;
    nfds++;

    reactor->poll_fds[nfds].fd = reactor->listener->sock;
    reactor->poll_fds[nfds].events = POLLRDNORM;
    reactor->poll_fds[nfds].revents = 0;
    reactor->poll_map[nfds] = NULL;
    nfds++;

    cplat_local_lock_lock(reactor->lock, cplat_timespan_infinity());

    for (i = 0U; i < reactor->max_connections; ++i)
    {
        if (reactor->entries[i].active != 0)
        {
            reactor->poll_fds[nfds].fd = reactor->entries[i].conn->sock;
            reactor->poll_fds[nfds].events = POLLRDNORM;
            reactor->poll_fds[nfds].revents = 0;
            reactor->poll_map[nfds] = &reactor->entries[i];
            nfds++;
        }
    }

    cplat_local_lock_unlock(reactor->lock);

    ready = WSAPoll(reactor->poll_fds, nfds, timeout_ms);
    if (ready == SOCKET_ERROR)
    {
        return map_wsa_result(WSAGetLastError(), detail_out);
    }

    if (ready == 0)
    {
        return CPLAT_OK;
    }

    if ((reactor->poll_fds[0].revents & POLLRDNORM) != 0)
    {
        char drain[64];

        while (recv(reactor->wakeup_read, drain, (int)sizeof(drain), 0) > 0)
        {
        }
    }

    if ((reactor->poll_fds[1].revents & POLLRDNORM) != 0)
    {
        while (count < max_events)
        {
            SOCKET client_sock = accept(reactor->listener->sock, NULL, NULL);
            if (client_sock == INVALID_SOCKET)
            {
                break;
            }

            /* 受け付けたソケットを、子プロセスへ継承させない。 */
            (void)SetHandleInformation((HANDLE)client_sock, HANDLE_FLAG_INHERIT, 0U);

            if (set_nonblocking(client_sock) != CPLAT_OK)
            {
                closesocket(client_sock);
                break;
            }

            /* 接続してきたクライアントが、自身と同じユーザーのプロセスでなければ閉じる。 */
            if (verify_peer_user(client_sock, NULL) != CPLAT_OK)
            {
                closesocket(client_sock);
                continue;
            }

            {
                cplat_ipc_internal_transport_conn *accepted =
                    (cplat_ipc_internal_transport_conn *)cplat_calloc(1U, sizeof(*accepted));
                if (accepted == NULL)
                {
                    closesocket(client_sock);
                    break;
                }

                accepted->sock = client_sock;
                memset(&events_out[count], 0, sizeof(events_out[count]));
                events_out[count].kind = CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT;
                events_out[count].accepted_conn = accepted;
                count++;
            }
        }
    }

    for (ULONG idx = 2U; (idx < nfds) && (count < max_events); ++idx)
    {
        SHORT revents = reactor->poll_fds[idx].revents;
        cplat_ipc_internal_win_unix_entry *entry = reactor->poll_map[idx];
        void *user_data = NULL;
        int still_active = 0;

        if ((revents == 0) || (entry == NULL))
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

        if (((revents & (POLLERR | POLLNVAL)) != 0) || (((revents & POLLHUP) != 0) && ((revents & POLLRDNORM) == 0)))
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

static void unix_win_reactor_wakeup(cplat_ipc_internal_transport_reactor *reactor)
{
    char byte = 1;

    if ((reactor != NULL) && (reactor->wakeup_write != INVALID_SOCKET))
    {
        (void)send(reactor->wakeup_write, &byte, 1, 0);
    }
}

/* Doxygen コメントは、宣言に記載 */

static int unix_win_reactor_drain(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline,
                                  cplat_error *detail_out)
{
    /* `WSAPoll` で待機し、非同期の入出力を使わないため、受け取る完了通知はありません。 */
    (void)reactor;
    (void)deadline;
    (void)detail_out;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void unix_win_reactor_destroy(cplat_ipc_internal_transport_reactor *reactor)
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

    if (reactor->wakeup_read != INVALID_SOCKET)
    {
        closesocket(reactor->wakeup_read);
    }

    if (reactor->wakeup_write != INVALID_SOCKET)
    {
        closesocket(reactor->wakeup_write);
    }

    cplat_free(reactor);
}

/* Doxygen コメントは、宣言に記載 */

static void init_winsock_once(void)
{
    WSADATA wsa_data;

    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) == 0)
    {
        g_wsa_init_rc = CPLAT_OK;
    }
    else
    {
        g_wsa_init_rc = CPLAT_ERR_UNKNOWN;
    }
}

/* Doxygen コメントは、宣言に記載 */

static int ensure_winsock_ready(void)
{
    cplat_call_once(&g_wsa_once, init_winsock_once);
    return g_wsa_init_rc;
}

/* Doxygen コメントは、宣言に記載 */

static int set_nonblocking(SOCKET sock)
{
    u_long mode = 1U;
    if (ioctlsocket(sock, FIONBIO, &mode) == SOCKET_ERROR)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int verify_peer_user(SOCKET sock, cplat_error *detail_out)
{
    ULONG peer_pid = 0U;
    DWORD bytes = 0U;

    /*
     * SIO_AF_UNIX_GETPEERPID は Windows SDK の afunix.h に定義があるが、Microsoft の公式文書に記載のない値である。
     * 実機の調査で、両側・非ブロッキングのソケットで相手の PID を得られることを確かめた。
     * 戻りの長さ (bytes) は 0 のままの場合があるため使わない。
     * see: app/cplat/docs/ipc-manual-verification.md の「Windows の AF_UNIX の接続相手の確認」
     * see: https://github.com/microsoft/WSL/issues/4676
     *
     * 相手のユーザーを調べられなかった場合は CPLAT_ERR_UNSUPPORTED、調べた結果が別のユーザーだった場合は
     * CPLAT_ERR_PERMISSION_DENIED を返し、どちらも接続を拒否する。確認が使えない Windows の版と、その版が返す
     * エラー番号は未確認のため、エラー番号では区別しない。資源の不足などの一時的な失敗も CPLAT_ERR_UNSUPPORTED になる。
     */
    if (WSAIoctl(sock, SIO_AF_UNIX_GETPEERPID, NULL, 0U, &peer_pid, (DWORD)sizeof(peer_pid), &bytes, NULL, NULL) ==
        SOCKET_ERROR)
    {
        cplat_error_capture_windows_error(detail_out, (unsigned long)WSAGetLastError());
        return CPLAT_ERR_UNSUPPORTED;
    }

    return cplat_ipc_internal_win_verify_process_user((DWORD)peer_pid, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int build_sockaddr_un(const char *path, SOCKADDR_UN *addr_out, int *len_out)
{
    size_t path_len = strlen(path);
    if ((path_len == 0U) || (path_len >= sizeof(addr_out->sun_path)))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(addr_out, 0, sizeof(*addr_out));
    addr_out->sun_family = AF_UNIX;
    memcpy(addr_out->sun_path, path, path_len + 1U);
    *len_out = (int)sizeof(*addr_out);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int inspect_socket_file(const char *path, int remove_if_socket, int *exists_out, cplat_error *detail_out)
{
    HANDLE handle;
    FILE_ATTRIBUTE_TAG_INFO tag_info;
    DWORD desired = FILE_READ_ATTRIBUTES;

    *exists_out = 0;

    if (remove_if_socket != 0)
    {
        desired |= DELETE;
    }

    handle = CreateFileU(path, desired, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL, OPEN_EXISTING,
                         FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        DWORD err = GetLastError();
        if ((err == ERROR_FILE_NOT_FOUND) || (err == ERROR_PATH_NOT_FOUND))
        {
            return CPLAT_OK;
        }

        cplat_error_capture_windows_error(detail_out, (unsigned long)err);
        return (err == ERROR_ACCESS_DENIED) ? CPLAT_ERR_PERMISSION_DENIED : CPLAT_ERR_UNKNOWN;
    }

    memset(&tag_info, 0, sizeof(tag_info));

    if (!GetFileInformationByHandleEx(handle, FileAttributeTagInfo, &tag_info, (DWORD)sizeof(tag_info)))
    {
        DWORD err = GetLastError();
        CloseHandle(handle);
        cplat_error_capture_windows_error(detail_out, (unsigned long)err);
        return CPLAT_ERR_UNKNOWN;
    }

    if (((tag_info.FileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) == 0U) ||
        (tag_info.ReparseTag != IO_REPARSE_TAG_AF_UNIX))
    {
        CloseHandle(handle);
        *exists_out = 1;
        return CPLAT_ERR_BUSY;
    }

    *exists_out = 1;

    if (remove_if_socket != 0)
    {
        FILE_DISPOSITION_INFO disposition;
        disposition.DeleteFile = TRUE;

        if (!SetFileInformationByHandle(handle, FileDispositionInfo, &disposition, (DWORD)sizeof(disposition)))
        {
            DWORD err = GetLastError();
            CloseHandle(handle);
            cplat_error_capture_windows_error(detail_out, (unsigned long)err);
            return CPLAT_ERR_UNKNOWN;
        }
    }

    CloseHandle(handle);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void remove_socket_file(const char *path)
{
    int exists = 0;
    (void)inspect_socket_file(path, 1, &exists, NULL);
}

/* Doxygen コメントは、宣言に記載 */

static int create_wakeup_pair(SOCKET *read_out, SOCKET *write_out, cplat_error *detail_out)
{
    SOCKET listen_sock = INVALID_SOCKET;
    SOCKET write_sock = INVALID_SOCKET;
    SOCKET read_sock = INVALID_SOCKET;
    struct sockaddr_in addr;
    int addr_len = (int)sizeof(addr);

    listen_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listen_sock == INVALID_SOCKET)
    {
        return map_wsa_result(WSAGetLastError(), detail_out);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = cplat_hton32((uint32_t)INADDR_LOOPBACK);
    addr.sin_port = 0U;

    if ((bind(listen_sock, (const struct sockaddr *)&addr, addr_len) == SOCKET_ERROR) ||
        (listen(listen_sock, 1) == SOCKET_ERROR) ||
        (getsockname(listen_sock, (struct sockaddr *)&addr, &addr_len) == SOCKET_ERROR))
    {
        int err = WSAGetLastError();
        closesocket(listen_sock);
        return map_wsa_result(err, detail_out);
    }

    write_sock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (write_sock == INVALID_SOCKET)
    {
        int err = WSAGetLastError();
        closesocket(listen_sock);
        return map_wsa_result(err, detail_out);
    }

    if (connect(write_sock, (const struct sockaddr *)&addr, addr_len) == SOCKET_ERROR)
    {
        int err = WSAGetLastError();
        closesocket(write_sock);
        closesocket(listen_sock);
        return map_wsa_result(err, detail_out);
    }

    read_sock = accept(listen_sock, NULL, NULL);
    closesocket(listen_sock);

    if (read_sock == INVALID_SOCKET)
    {
        int err = WSAGetLastError();
        closesocket(write_sock);
        return map_wsa_result(err, detail_out);
    }

    (void)set_nonblocking(read_sock);
    (void)set_nonblocking(write_sock);
    *read_out = read_sock;
    *write_out = write_sock;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int wait_socket_ready(SOCKET sock, SHORT events, cplat_deadline deadline, cplat_error *detail_out)
{
    WSAPOLLFD pfd;
    int32_t wait_ms;
    int rc;

    pfd.fd = sock;
    pfd.events = events;
    pfd.revents = 0;

    /* 残り時間を求められない場合は、待たずに 1 回だけ確かめる。 */
    if (cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms) != CPLAT_OK)
    {
        wait_ms = 0;
    }

    rc = WSAPoll(&pfd, 1U, wait_ms);
    if (rc > 0)
    {
        return CPLAT_OK;
    }

    if (rc == 0)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    return map_wsa_result(WSAGetLastError(), detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static SOCKET create_socket(void)
{
    /* プロトコル情報を渡さず文字列が関与しないため、また cplat に *U 版もないため、*W を直接使う。 */
    return WSASocketW(AF_UNIX, SOCK_STREAM, 0, NULL, 0U, WSA_FLAG_NO_HANDLE_INHERIT);
}

/* Doxygen コメントは、宣言に記載 */

static int acquire_instance_mutex(const char *address, HANDLE *mutex_out, cplat_error *detail_out)
{
    char sid_text[CPLAT_ACCOUNT_ID_TEXT_SIZE];
    char name_text[64];
    wchar_t name[64];
    SECURITY_ATTRIBUTES attributes;
    PSECURITY_DESCRIPTOR descriptor = NULL;
    HANDLE mutex;
    DWORD err;
    uint64_t hash;
    int rc;

    *mutex_out = NULL;
    rc = cplat_ipc_internal_win_get_current_user_sid_string(sid_text, sizeof(sid_text), detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* SID の文字列は ASCII のため、UTF-8 のバイトごとのハッシュは、UTF-16 の文字ごとのハッシュと同じ値になる。 */
    hash = fnv1a_64_bytes(address, fnv1a_64_bytes(sid_text, 14695981039346656037ULL));

    /* 切り詰めた名前は別のミューテックスになるため、書式化と変換の切り詰めを失敗として扱う。 */
    rc = cplat_snprintf(name_text, sizeof(name_text), "Global\\cplat-ipc-%016llx", (unsigned long long)hash);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_utf8_to_wstr(name, CPLAT_COUNTOF(name), NULL, name_text);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_ipc_internal_win_make_owner_security(0, &attributes, &descriptor, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* 名前は直前でワイド文字列へ変換済みで、cplat に CreateMutexU もないため、*W を直接使う。 */
    mutex = CreateMutexW(&attributes, FALSE, name);
    err = GetLastError();
    LocalFree(descriptor);

    if (mutex == NULL)
    {
        cplat_error_capture_windows_error(detail_out, (unsigned long)err);
        return (err == ERROR_ACCESS_DENIED) ? CPLAT_ERR_PERMISSION_DENIED : CPLAT_ERR_UNKNOWN;
    }

    if (err == ERROR_ALREADY_EXISTS)
    {
        CloseHandle(mutex);
        return CPLAT_ERR_BUSY;
    }

    *mutex_out = mutex;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static uint64_t fnv1a_64_bytes(const char *text, uint64_t seed)
{
    uint64_t hash = seed;
    size_t i;

    for (i = 0U; text[i] != '\0'; ++i)
    {
        hash ^= (uint64_t)(unsigned char)text[i];
        hash *= 1099511628211ULL;
    }

    return hash;
}

/* Doxygen コメントは、宣言に記載 */

static int map_wsa_result(int wsa_err, cplat_error *detail_out)
{
    cplat_error_capture_windows_error(detail_out, (unsigned long)wsa_err);

    if ((wsa_err == WSAECONNREFUSED) || (wsa_err == ERROR_FILE_NOT_FOUND))
    {
        return CPLAT_ERR_NOT_FOUND;
    }

    if (wsa_err == WSAEACCES)
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    if (wsa_err == WSAETIMEDOUT)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    if (wsa_err == WSAEADDRINUSE)
    {
        return CPLAT_ERR_BUSY;
    }

    if (wsa_err == WSAENOBUFS)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    return CPLAT_ERR_UNKNOWN;
}

#else

typedef int cplat_ipc_internal_transport_unix_windows_unused_t;

#endif /* PLATFORM_WINDOWS */
