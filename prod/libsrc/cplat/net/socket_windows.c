/**
 *******************************************************************************
 *  @file           socket_windows.c
 *  @brief          cplat/net/socket.h が宣言する IPv4 ソケットの生成、接続、
 *                  送受信、待機を行う API の Windows 実装を提供します。
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>
    #include <errno.h>
    #include <limits.h>
    #include <string.h>

    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/clock/deadline.h>
    #include <cplat/net/socket.h>
    #include <cplat/net/socket_internal.h>
    #include <cplat/sync/sync.h>
    #include <cplat/sync/wait_timer_windows.h>

/**
 *  @brief          Winsock を 1 回だけ初期化します。
 */
static void startup_once(void);

/**
 *  @brief          共通のエンドポイント表現を sockaddr_in へ変換します。
 *  @param[in]      endpoint 変換元のエンドポイント。
 *  @param[out]     native   変換後の sockaddr_in の格納先。
 */
static void endpoint_to_native(const cplat_ipv4_endpoint *endpoint, struct sockaddr_in *native);

/**
 *  @brief          sockaddr_in を共通のエンドポイント表現へ変換します。
 *  @param[in]      native   変換元の sockaddr_in。
 *  @param[out]     endpoint 変換後のエンドポイントの格納先。
 */
static void endpoint_from_native(const struct sockaddr_in *native, cplat_ipv4_endpoint *endpoint);

/**
 *  @brief          直前の Winsock エラーを記録します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         共通結果コードを返します。
 */
static int report_last_winsock_error(cplat_error *detail_out);

/**
 *  @brief          connect の非同期継続状態を共通結果コードへ変換します。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @param[in]      error_code WSAGetLastError() が返した値。
 *  @return         共通結果コードを返します。
 *
 *  WSAEWOULDBLOCK は一般のソケット操作では WOULD_BLOCK ですが、
 *  非ブロッキング connect では接続処理が継続中であることを表します。
 *  生の Winsock エラーは detail_out に保持し、戻り値だけを IN_PROGRESS へ正規化します。
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-connect
 */
static int report_connect_winsock_error(cplat_error *detail_out, const unsigned long error_code);

/**
 *  @brief          ソケット オプションへ整数値を設定します。
 *  @param[in]      sock       対象のソケット。
 *  @param[in]      level      オプションの階層。
 *  @param[in]      optname    オプション名。
 *  @param[in]      value      設定する値。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         共通結果コードを返します。
 */
static int set_int_option(cplat_socket sock, int level, int optname, int value, cplat_error *detail_out);

/**
 *  @brief          単一のソケットに対して WSAPoll による待機を行います。
 *  @param[in]      sock       対象のソケット。
 *  @param[in]      events     待機するイベント。
 *  @param[in]      timeout    待機時間。無期限または正規化済みの 0 以上の値です。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         共通結果コードを返します。
 */
static int wait_single(cplat_socket sock, short events, cplat_timespan timeout, cplat_error *detail_out);

static int poll_with_deadline(WSAPOLLFD *fds, ULONG count, const cplat_deadline *deadline);

/**
 *  @brief          待つソケットがない場合に、期限まで待機します。
 *  @param[in]      deadline   有限の期限。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         期限に達した場合は `CPLAT_OK`、失敗した場合は `CPLAT_ERR_*` を返します。
 */
static int sleep_until_deadline(const cplat_deadline *deadline, cplat_error *detail_out);

/** Winsock の初期化を 1 回に限定するためのフラグ。 */
static cplat_once_flag s_startup_once = {0};

/** WSAStartup() の結果。0 は成功、それ以外は Winsock エラー コード。 */
static unsigned long s_startup_error = 0UL;

/** WSAStartup() が成功したことを示す値。 */
static int s_startup_done = 0;

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_socket_startup(cplat_error *detail_out)
{
    cplat_call_once(&s_startup_once, startup_once);

    if (s_startup_done == 0)
    {
        return cplat_internal_error_report_winsock_error(detail_out, s_startup_error);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_open(const cplat_socket_kind kind, cplat_socket *sock_out, cplat_error *detail_out)
{
    int native_type;
    int startup_result;
    SOCKET native_socket;

    if (sock_out == NULL)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *sock_out = CPLAT_INVALID_SOCKET;

    if (kind == CPLAT_SOCKET_TCP)
    {
        native_type = SOCK_STREAM;
    }
    else if (kind == CPLAT_SOCKET_UDP)
    {
        native_type = SOCK_DGRAM;
    }
    else
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    startup_result = cplat_internal_socket_startup(detail_out);
    if (startup_result != CPLAT_OK)
    {
        return startup_result;
    }

    native_socket = socket(AF_INET, native_type, 0);
    if (native_socket == INVALID_SOCKET)
    {
        return report_last_winsock_error(detail_out);
    }

    *sock_out = (cplat_socket)native_socket;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_socket_close(const cplat_socket sock)
{
    cplat_error saved;

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return;
    }

    /* 解放経路で呼び出しても呼び出し前の診断情報が失われないように保存と復元を行う。 */
    cplat_error_get_last(&saved);

    /* 解放の関数であり、失敗を受けても呼び出し元が取れる行動がないため、戻り値は明示的に破棄する。 */
    (void)closesocket((SOCKET)sock);
    cplat_error_set_last(&saved);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_socket_shutdown(const cplat_socket sock)
{
    if (sock == CPLAT_INVALID_SOCKET)
    {
        return;
    }

    /* 失敗しても呼び出し側に取るべき手段がないため、戻り値は明示的に破棄する。 */
    (void)shutdown((SOCKET)sock, SD_BOTH);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_bind(const cplat_socket sock, const cplat_ipv4_endpoint *endpoint, cplat_error *detail_out)
{
    struct sockaddr_in native;

    if ((sock == CPLAT_INVALID_SOCKET) || (endpoint == NULL))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    endpoint_to_native(endpoint, &native);

    if (bind((SOCKET)sock, (const struct sockaddr *)&native, (int)sizeof(native)) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_bind_udp_exclusive(const cplat_socket sock, const cplat_ipv4_endpoint *local, cplat_error *detail_out)
{
    int ret = CPLAT_ERR_UNKNOWN;

    if ((sock == CPLAT_INVALID_SOCKET) || (local == NULL))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    /*
     * Windows では、何も指定せずに bind したソケットのアドレスとポートを、SO_REUSEADDR を付けた後のソケットが
     * 横取りできる。SO_EXCLUSIVEADDRUSE を付けると、後の bind() は SO_REUSEADDR の有無によらず失敗する。
     * Linux では、SO_REUSEADDR を付けないことが独占になるため、何も指定しない (socket_linux.c)。
     *
     * TCP の待ち受けには使わない。SO_EXCLUSIVEADDRUSE を付けた待ち受けは、受け付けた接続が残る間、
     * 同じアドレスとポートで開き直せないためである。
     *
     * see: https://learn.microsoft.com/en-us/windows/win32/winsock/using-so-reuseaddr-and-so-exclusiveaddruse
     */
    ret = set_int_option(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return cplat_socket_bind(sock, local, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_listen(const cplat_socket sock, const int backlog, cplat_error *detail_out)
{
    int native_backlog = backlog;

    if ((sock == CPLAT_INVALID_SOCKET) || (backlog < 0))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (backlog == CPLAT_SOCKET_BACKLOG_DEFAULT)
    {
        native_backlog = SOMAXCONN;
    }

    if (listen((SOCKET)sock, native_backlog) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_accept(const cplat_socket sock, cplat_ipv4_endpoint *peer_out, cplat_socket *sock_out,
                        cplat_error *detail_out)
{
    struct sockaddr_in native = {0};
    int native_len = (int)sizeof(native);
    SOCKET accepted;
    u_long blocking_mode = 0UL;

    if (sock_out == NULL)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    /* cplat_socket_open() と同じく、ほかの引数の検証より先に出力先を無効値にする。 */
    *sock_out = CPLAT_INVALID_SOCKET;

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    accepted = accept((SOCKET)sock, (struct sockaddr *)&native, &native_len);
    if (accepted == INVALID_SOCKET)
    {
        return report_last_winsock_error(detail_out);
    }

    /* accept はリスナーの WSAEventSelect 登録を引き継ぐため、新しいソケットから解除します。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsaeventselect
     */
    if (WSAEventSelect(accepted, NULL, 0) == SOCKET_ERROR)
    {
        const int saved_error = WSAGetLastError();

        /* 正規化に失敗したソケットは公開せず破棄します。 */
        (void)closesocket(accepted);
        return cplat_internal_error_report_winsock_error(detail_out, (unsigned long)saved_error);
    }

    /* WSAEventSelect の解除後、返すソケットをブロッキングへ戻します。 */
    if (ioctlsocket(accepted, FIONBIO, &blocking_mode) == SOCKET_ERROR)
    {
        const int saved_error = WSAGetLastError();

        /* 正規化に失敗したソケットは公開せず破棄します。 */
        (void)closesocket(accepted);
        return cplat_internal_error_report_winsock_error(detail_out, (unsigned long)saved_error);
    }

    if (peer_out != NULL)
    {
        endpoint_from_native(&native, peer_out);
    }

    *sock_out = (cplat_socket)accepted;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_connect(const cplat_socket sock, const cplat_ipv4_endpoint *endpoint, cplat_error *detail_out)
{
    struct sockaddr_in native;

    if ((sock == CPLAT_INVALID_SOCKET) || (endpoint == NULL))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    endpoint_to_native(endpoint, &native);

    if (connect((SOCKET)sock, (const struct sockaddr *)&native, (int)sizeof(native)) == SOCKET_ERROR)
    {
        return report_connect_winsock_error(detail_out, (unsigned long)WSAGetLastError());
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_get_pending_error(const cplat_socket sock, cplat_error *detail_out)
{
    int pending = 0;
    int pending_len = (int)sizeof(pending);

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (getsockopt((SOCKET)sock, SOL_SOCKET, SO_ERROR, (char *)&pending, &pending_len) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    if (pending != 0)
    {
        return cplat_internal_error_report_winsock_error(detail_out, (unsigned long)pending);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_get_receive_buffer_size(const cplat_socket sock, size_t *size_out, cplat_error *detail_out)
{
    int value = 0;
    int value_len = (int)sizeof(value);

    if ((sock == CPLAT_INVALID_SOCKET) || (size_out == NULL))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    /*
     * SO_RCVBUF の取得値を、補正せずにそのまま返す。
     * see: https://learn.microsoft.com/en-us/windows/win32/winsock/sol-socket-socket-options
     */
    if (getsockopt((SOCKET)sock, SOL_SOCKET, SO_RCVBUF, (char *)&value, &value_len) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    /* 負の値は大きさとして表せないため、異常として扱う。 */
    if (value < 0)
    {
        return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
    }

    *size_out = (size_t)value;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_receive_buffer_size(const cplat_socket sock, const size_t size, cplat_error *detail_out)
{
    if ((sock == CPLAT_INVALID_SOCKET) || (size == 0U) || (size > (size_t)INT_MAX))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    /*
     * SO_RCVBUF へ指定された大きさをそのまま OS へ要求する。
     * see: https://learn.microsoft.com/en-us/windows/win32/winsock/sol-socket-socket-options
     */
    return set_int_option(sock, SOL_SOCKET, SO_RCVBUF, (int)size, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_nonblocking(const cplat_socket sock, const int enable, cplat_error *detail_out)
{
    u_long mode = 0UL;

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (enable != 0)
    {
        mode = 1UL;
    }

    /*
     * Windows には fcntl(F_SETFL) 相当がないため、FIONBIO で切り替える。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-ioctlsocket
     */
    if (ioctlsocket((SOCKET)sock, (long)FIONBIO, &mode) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_reuse_address(const cplat_socket sock, const int enable, cplat_error *detail_out)
{
    int value = 0;

    if (enable != 0)
    {
        value = 1;
    }

    return set_int_option(sock, SOL_SOCKET, SO_REUSEADDR, value, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_broadcast(const cplat_socket sock, const int enable, cplat_error *detail_out)
{
    int value = 0;

    if (enable != 0)
    {
        value = 1;
    }

    return set_int_option(sock, SOL_SOCKET, SO_BROADCAST, value, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_nodelay(const cplat_socket sock, const int enable, cplat_error *detail_out)
{
    int value = 0;

    if (enable != 0)
    {
        value = 1;
    }

    return set_int_option(sock, IPPROTO_TCP, TCP_NODELAY, value, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_multicast_interface(const cplat_socket sock, const uint32_t interface_address,
                                         cplat_error *detail_out)
{
    struct in_addr value = {0};

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    memcpy(&value.S_un.S_addr, &interface_address, sizeof(value.S_un.S_addr));

    if (setsockopt((SOCKET)sock, IPPROTO_IP, IP_MULTICAST_IF, (const char *)&value, (int)sizeof(value)) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_multicast_ttl(const cplat_socket sock, const unsigned int ttl, cplat_error *detail_out)
{
    DWORD value;

    if (ttl > CPLAT_SOCKET_MULTICAST_TTL_MAX)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    value = (DWORD)ttl;
    if (setsockopt((SOCKET)sock, IPPROTO_IP, IP_MULTICAST_TTL, (const char *)&value, (int)sizeof(value)) ==
        SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_join_multicast_group(const cplat_socket sock, const uint32_t group_address,
                                      const uint32_t interface_address, cplat_error *detail_out)
{
    struct ip_mreq request = {0};

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    memcpy(&request.imr_multiaddr.S_un.S_addr, &group_address, sizeof(request.imr_multiaddr.S_un.S_addr));
    memcpy(&request.imr_interface.S_un.S_addr, &interface_address, sizeof(request.imr_interface.S_un.S_addr));

    if (setsockopt((SOCKET)sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, (const char *)&request, (int)sizeof(request)) ==
        SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_leave_multicast_group(const cplat_socket sock, const uint32_t group_address,
                                       const uint32_t interface_address, cplat_error *detail_out)
{
    struct ip_mreq request = {0};

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    memcpy(&request.imr_multiaddr.S_un.S_addr, &group_address, sizeof(request.imr_multiaddr.S_un.S_addr));
    memcpy(&request.imr_interface.S_un.S_addr, &interface_address, sizeof(request.imr_interface.S_un.S_addr));

    if (setsockopt((SOCKET)sock, IPPROTO_IP, IP_DROP_MEMBERSHIP, (const char *)&request, (int)sizeof(request)) ==
        SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_send(const cplat_socket sock, const void *buf, const size_t size, size_t *sent_out,
                      cplat_error *detail_out)
{
    int transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (sent_out == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *sent_out = 0U;

    transferred = send((SOCKET)sock, (const char *)buf, (int)size, 0);
    if (transferred == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    /* OS が要求量を超える転送量を返すことはないが、出力値を守るため異常として扱う。 */
    if ((size_t)transferred > size)
    {
        return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
    }

    *sent_out = (size_t)transferred;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_recv(const cplat_socket sock, void *buf, const size_t size, size_t *received_out,
                      cplat_error *detail_out)
{
    int transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (received_out == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *received_out = 0U;

    transferred = recv((SOCKET)sock, (char *)buf, (int)size, 0);
    if (transferred == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    /* OS が要求量を超える転送量を返すことはないが、出力値を守るため異常として扱う。 */
    if ((size_t)transferred > size)
    {
        return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
    }

    *received_out = (size_t)transferred;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_sendto(const cplat_socket sock, const void *buf, const size_t size,
                        const cplat_ipv4_endpoint *endpoint, size_t *sent_out, cplat_error *detail_out)
{
    struct sockaddr_in native;
    int transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (endpoint == NULL) || (sent_out == NULL) ||
        (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *sent_out = 0U;
    endpoint_to_native(endpoint, &native);

    transferred =
        sendto((SOCKET)sock, (const char *)buf, (int)size, 0, (const struct sockaddr *)&native, (int)sizeof(native));
    if (transferred == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    /* OS が要求量を超える転送量を返すことはないが、出力値を守るため異常として扱う。 */
    if ((size_t)transferred > size)
    {
        return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
    }

    *sent_out = (size_t)transferred;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_recvfrom(const cplat_socket sock, void *buf, const size_t size, cplat_ipv4_endpoint *peer_out,
                          size_t *received_out, cplat_error *detail_out)
{
    struct sockaddr_in native = {0};
    int native_len = (int)sizeof(native);
    int transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (received_out == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *received_out = 0U;

    transferred = recvfrom((SOCKET)sock, (char *)buf, (int)size, 0, (struct sockaddr *)&native, &native_len);
    if (transferred == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    /* OS が要求量を超える転送量を返すことはないが、出力値を守るため異常として扱う。 */
    if ((size_t)transferred > size)
    {
        return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
    }

    if (peer_out != NULL)
    {
        endpoint_from_native(&native, peer_out);
    }

    *received_out = (size_t)transferred;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_send_all(const cplat_socket sock, const void *buf, const size_t size, cplat_error *detail_out)
{
    const char *cursor = (const char *)buf;
    size_t sent = 0U;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    while (sent < size)
    {
        const size_t remaining = size - sent;
        int transferred = send((SOCKET)sock, cursor + sent, (int)remaining, 0);

        if (transferred == SOCKET_ERROR)
        {
            return report_last_winsock_error(detail_out);
        }

        if (transferred == 0)
        {
            return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
        }

        /* OS が要求量を超える転送量を返すことはないが、残量の計算を守るため異常として扱う。 */
        if ((size_t)transferred > remaining)
        {
            return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
        }

        sent += (size_t)transferred;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_recv_all(const cplat_socket sock, void *buf, const size_t size, cplat_error *detail_out)
{
    char *cursor = (char *)buf;
    size_t received = 0U;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    while (received < size)
    {
        const size_t remaining = size - received;
        int transferred = recv((SOCKET)sock, cursor + received, (int)remaining, 0);

        if (transferred == SOCKET_ERROR)
        {
            return report_last_winsock_error(detail_out);
        }

        if (transferred == 0)
        {
            return cplat_internal_error_report_errno_as(detail_out, 0, CPLAT_ERR_EOF);
        }

        /* OS が要求量を超える転送量を返すことはないが、残量の計算を守るため異常として扱う。 */
        if ((size_t)transferred > remaining)
        {
            return cplat_internal_error_report_errno_as(detail_out, EIO, CPLAT_ERR_UNKNOWN);
        }

        received += (size_t)transferred;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_wait_readable(const cplat_socket sock, const cplat_timespan timeout, cplat_error *detail_out)
{
    return wait_single(sock, (short)POLLRDNORM, timeout, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_wait_writable(const cplat_socket sock, const cplat_timespan timeout, cplat_error *detail_out)
{
    return wait_single(sock, (short)POLLWRNORM, timeout, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_wait_readable_multi(const cplat_socket *socks, const size_t count, const cplat_timespan timeout,
                                     unsigned char *ready_out, cplat_error *detail_out)
{
    WSAPOLLFD poll_fds[CPLAT_SOCKET_WAIT_MAX];
    cplat_deadline deadline;
    size_t valid_count = 0U;
    size_t index;
    int poll_result;
    int result;

    if ((socks == NULL) || (ready_out == NULL) || (count == 0U) || (count > CPLAT_SOCKET_WAIT_MAX))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, result);
    }

    /* 有効なソケットを待機対象の配列へ集約し、出力配列を初期化する。 */
    for (index = 0U; index < count; ++index)
    {
        ready_out[index] = 0U;

        if (socks[index] != CPLAT_INVALID_SOCKET)
        {
            poll_fds[valid_count].fd = (SOCKET)socks[index];
            poll_fds[valid_count].events = (short)POLLRDNORM;
            poll_fds[valid_count].revents = 0;
            ++valid_count;
        }
    }

    if (valid_count == 0U)
    {
        if (deadline.infinite != 0)
        {
            return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
        }

        /*
         * 有効なソケットがない場合も timeout だけ待つ。即座に返すと呼び出し側の
         * ポーリング ループが待機なしで回り続けるためである。
         */
        if (deadline.no_wait == 0)
        {
            result = sleep_until_deadline(&deadline, detail_out);
            if (result != CPLAT_OK)
            {
                return result;
            }
        }

        return cplat_internal_error_report_winsock_error_as(detail_out, (unsigned long)WSAETIMEDOUT, CPLAT_ERR_TIMEOUT);
    }

    poll_result = poll_with_deadline(poll_fds, (ULONG)valid_count, &deadline);
    if (poll_result == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    if (poll_result == 0)
    {
        return cplat_internal_error_report_winsock_error_as(detail_out, (unsigned long)WSAETIMEDOUT, CPLAT_ERR_TIMEOUT);
    }

    valid_count = 0U;

    /* 待機結果を走査し、イベントが検出されたソケットのフラグを立てる。 */
    for (index = 0U; index < count; ++index)
    {
        if (socks[index] != CPLAT_INVALID_SOCKET)
        {
            const short revents = poll_fds[valid_count].revents;

            if ((revents & (POLLRDNORM | POLLERR | POLLHUP | POLLNVAL)) != 0)
            {
                ready_out[index] = 1U;
            }

            ++valid_count;
        }
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static void startup_once(void)
{
    WSADATA wsa_data = {0};
    int startup_result;

    startup_result = WSAStartup(MAKEWORD(2, 2), &wsa_data);
    if (startup_result != 0)
    {
        /*
         * WSAStartup() は失敗理由を戻り値で返す。この時点では WSAGetLastError() を
         * 呼び出せないため、戻り値をそのまま記録する。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsastartup
         */
        s_startup_error = (unsigned long)startup_result;
        return;
    }

    s_startup_done = 1;
}

/* Doxygen コメントは、宣言に記載 */

static void endpoint_to_native(const cplat_ipv4_endpoint *endpoint, struct sockaddr_in *native)
{
    memset(native, 0, sizeof(*native));
    native->sin_family = AF_INET;
    memcpy(&native->sin_addr.S_un.S_addr, &endpoint->address, sizeof(native->sin_addr.S_un.S_addr));
    memcpy(&native->sin_port, &endpoint->port, sizeof(native->sin_port));
}

/* Doxygen コメントは、宣言に記載 */

static void endpoint_from_native(const struct sockaddr_in *native, cplat_ipv4_endpoint *endpoint)
{
    memset(endpoint, 0, sizeof(*endpoint));
    memcpy(&endpoint->address, &native->sin_addr.S_un.S_addr, sizeof(endpoint->address));
    memcpy(&endpoint->port, &native->sin_port, sizeof(endpoint->port));
}

/* Doxygen コメントは、宣言に記載 */

static int report_last_winsock_error(cplat_error *detail_out)
{
    return cplat_internal_error_report_winsock_error(detail_out, (unsigned long)WSAGetLastError());
}

/* Doxygen コメントは、宣言に記載 */

static int report_connect_winsock_error(cplat_error *detail_out, const unsigned long error_code)
{
    if ((error_code == (unsigned long)WSAEWOULDBLOCK) || (error_code == (unsigned long)WSAEINPROGRESS) ||
        (error_code == (unsigned long)WSAEALREADY))
    {
        return cplat_internal_error_report_winsock_error_as(detail_out, error_code, CPLAT_ERR_IN_PROGRESS);
    }

    return cplat_internal_error_report_winsock_error(detail_out, error_code);
}

/* Doxygen コメントは、宣言に記載 */

static int set_int_option(cplat_socket sock, int level, int optname, int value, cplat_error *detail_out)
{
    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (setsockopt((SOCKET)sock, level, optname, (const char *)&value, (int)sizeof(value)) == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int wait_single(cplat_socket sock, short events, cplat_timespan timeout, cplat_error *detail_out)
{
    WSAPOLLFD poll_fd;
    cplat_deadline deadline;
    int poll_result;
    int result;

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, result);
    }

    poll_fd.fd = (SOCKET)sock;
    poll_fd.events = events;
    poll_fd.revents = 0;

    poll_result = poll_with_deadline(&poll_fd, (ULONG)1, &deadline);
    if (poll_result == SOCKET_ERROR)
    {
        return report_last_winsock_error(detail_out);
    }

    /*
     * WSAPoll は相手端の正常切断でも POLLRDNORM ではなく POLLHUP のみを返す場合がある。
     * エラーや無効状態も含めて待機を解除し、呼び出し側の送受信で EOF またはエラーを検知させる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsapoll
     */
    if ((poll_result > 0) && ((poll_fd.revents & (events | POLLERR | POLLHUP | POLLNVAL)) != 0))
    {
        return cplat_internal_error_report_success(detail_out);
    }

    return cplat_internal_error_report_winsock_error_as(detail_out, (unsigned long)WSAETIMEDOUT, CPLAT_ERR_TIMEOUT);
}

static int poll_with_deadline(WSAPOLLFD *fds, ULONG count, const cplat_deadline *deadline)
{
    while (1)
    {
        int32_t wait_ms;
        int poll_timeout;
        int result;
        int poll_result;

        if (deadline->infinite != 0)
        {
            poll_timeout = -1;
        }
        else
        {
            result = cplat_deadline_remaining_wait_milliseconds(deadline, &wait_ms);
            if (result != CPLAT_OK)
            {
                WSASetLastError(WSAEFAULT);
                return SOCKET_ERROR;
            }

            poll_timeout = (int)wait_ms;
        }

        poll_result = WSAPoll(fds, count, poll_timeout);
        if (poll_result == SOCKET_ERROR)
        {
            return SOCKET_ERROR;
        }

        if (poll_result != 0 || deadline->infinite != 0)
        {
            return poll_result;
        }

        result = cplat_deadline_remaining_wait_milliseconds(deadline, &wait_ms);
        if (result != CPLAT_OK)
        {
            WSASetLastError(WSAEFAULT);
            return SOCKET_ERROR;
        }

        if (wait_ms == 0)
        {
            return 0;
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static int sleep_until_deadline(const cplat_deadline *deadline, cplat_error *detail_out)
{
    cplat_internal_wait_timer timer;
    int result;

    cplat_internal_wait_timer_init(&timer);

    /* タイマーが期限より前に起きた場合は、残り時間で待ち直す。 */
    while (1)
    {
        cplat_timespan remaining;

        result = cplat_deadline_remaining(deadline, &remaining);
        if (result != CPLAT_OK)
        {
            result = cplat_internal_error_report_errno_as(detail_out, EIO, result);
            break;
        }

        if (cplat_timespan_is_zero(remaining))
        {
            break;
        }

        if (cplat_internal_wait_timer_wait(&timer, NULL, 0U, &remaining, INFINITE) == WAIT_FAILED)
        {
            result = cplat_internal_error_report_windows_error(detail_out, (unsigned long)GetLastError());
            break;
        }
    }

    cplat_internal_wait_timer_dispose(&timer);

    return result;
}

#endif /* PLATFORM_WINDOWS */
