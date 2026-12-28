/**
 *******************************************************************************
 *  @file           socket_linux.c
 *  @brief          cplat/net/socket.h が宣言する IPv4 ソケットの生成、接続、
 *                  送受信、待機を行う API の Linux 実装を提供します。
 *
 *  cplat/net/socket_linux.h が宣言する、ローカル ソケットの接続相手を識別する API も実装します。
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#if defined(PLATFORM_LINUX)

    #include <errno.h>
    #include <fcntl.h>
    #include <limits.h>
    #include <netinet/in.h>
    #include <netinet/tcp.h>
    #include <poll.h>
    #include <string.h>
    #include <sys/socket.h>
    #include <unistd.h>

    #include <cplat/account/account_internal.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/clock/deadline.h>
    #include <cplat/crt/unistd.h>
    #include <cplat/net/socket.h>
    #include <cplat/net/socket_linux.h>
    #include <cplat/sync/sync.h>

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
 *  @brief          ソケットの階層 (`SOL_SOCKET`) のオプションから整数値を取得します。
 *  @param[in]      sock       対象のソケット。
 *  @param[in]      optname    オプション名。
 *  @param[out]     value_out  取得した値の格納先。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         共通結果コードを返します。
 */
static int get_int_option(cplat_socket sock, int optname, int *value_out, cplat_error *detail_out);

/**
 *  @brief          シグナルによる中断を吸収して poll を実行します。
 *  @param[in,out]  fds        poll へ渡す記述子の配列。
 *  @param[in]      count      @p fds の要素数。
 *  @param[in]      deadline   有限または無期限の単調期限。
 *  @return         poll の戻り値を返します。失敗した場合は負値を返し、errno を保持します。
 *
 *  中断された場合は、単調時刻から残り時間を再計算して待機を継続します。
 *  要求した時間より早く復帰しないため、シグナルの配信によって呼び出し側の
 *  タイムアウト判定が変化しません。
 */
static int poll_with_deadline(struct pollfd *fds, nfds_t count, const cplat_deadline *deadline);

/**
 *  @brief          単一のソケットに対して poll による待機を行います。
 *  @param[in]      sock       対象のソケット。
 *  @param[in]      events     待機するイベント。
 *  @param[in]      timeout    待機時間。無期限または正規化済みの 0 以上の値です。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         共通結果コードを返します。
 */
static int wait_single(cplat_socket sock, short events, cplat_timespan timeout, cplat_error *detail_out);

/**
 *  @brief          シグナルによる中断を吸収して accept を実行します。
 *  @param[in]      fd       待ち受けソケットの記述子。
 *  @param[out]     addr     接続元アドレスの格納先。
 *  @param[in,out]  addr_len @p addr のバイト数。復帰時に実際の長さが格納されます。
 *  @return         accept の戻り値を返します。失敗した場合は負値を返し、errno を保持します。
 */
static int retry_accept(int fd, struct sockaddr *addr, socklen_t *addr_len);

/**
 *  @brief          SIGPIPE とシグナルによる中断を吸収して send を実行します。
 *  @param[in]      fd   対象のソケットの記述子。
 *  @param[in]      buf  送信するデータ。
 *  @param[in]      size @p buf のバイト数。
 *  @return         send の戻り値を返します。失敗した場合は負値を返し、errno を保持します。
 */
static ssize_t retry_send(int fd, const void *buf, size_t size);

/**
 *  @brief          シグナルによる中断を吸収して recv を実行します。
 *  @param[in]      fd   対象のソケットの記述子。
 *  @param[out]     buf  受信したデータの格納先。
 *  @param[in]      size @p buf のバイト数。
 *  @return         recv の戻り値を返します。失敗した場合は負値を返し、errno を保持します。
 */
static ssize_t retry_recv(int fd, void *buf, size_t size);

/**
 *  @brief          シグナルによる中断を吸収して sendto を実行します。
 *  @param[in]      fd       対象のソケットの記述子。
 *  @param[in]      buf      送信するデータ。
 *  @param[in]      size     @p buf のバイト数。
 *  @param[in]      addr     送信先アドレス。
 *  @param[in]      addr_len @p addr のバイト数。
 *  @return         sendto の戻り値を返します。失敗した場合は負値を返し、errno を保持します。
 */
static ssize_t retry_sendto(int fd, const void *buf, size_t size, const struct sockaddr *addr, socklen_t addr_len);

/**
 *  @brief          シグナルによる中断を吸収して recvfrom を実行します。
 *  @param[in]      fd       対象のソケットの記述子。
 *  @param[out]     buf      受信したデータの格納先。
 *  @param[in]      size     @p buf のバイト数。
 *  @param[out]     addr     送信元アドレスの格納先。
 *  @param[in,out]  addr_len @p addr のバイト数。復帰時に実際の長さが格納されます。
 *  @return         recvfrom の戻り値を返します。失敗した場合は負値を返し、errno を保持します。
 */
static ssize_t retry_recvfrom(int fd, void *buf, size_t size, struct sockaddr *addr, socklen_t *addr_len);

/**
 *  @brief          中断された接続確立の完了を待機します。
 *  @param[in]      sock       対象のソケット。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         共通結果コードを返します。
 */
static int wait_connect_completion(cplat_socket sock, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_open(const cplat_socket_kind kind, cplat_socket *sock_out, cplat_error *detail_out)
{
    int native_type;
    int native_socket;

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

    native_socket = socket(AF_INET, native_type, 0);
    if (native_socket < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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

    /*
     * cplat_close() は TLS の直前エラーを更新するため、解放経路で呼び出しても
     * 呼び出し前の診断情報が失われないように保存と復元を行う。
     */
    cplat_error_get_last(&saved);

    /*
     * EINTR で復帰した場合も再試行しない。Linux では中断された時点で記述子が
     * 解放済みであり、呼び直すと別スレッドが再利用した記述子を閉じうる。
     * 解放の関数であり、失敗を受けても呼び出し元が取れる行動がないため、戻り値は明示的に破棄する。
     * see: https://man7.org/linux/man-pages/man2/close.2.html
     */
    (void)cplat_close((int)sock, NULL);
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
    (void)shutdown((int)sock, SHUT_RDWR);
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

    if (bind((int)sock, (const struct sockaddr *)&native, (socklen_t)sizeof(native)) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_bind_udp_exclusive(const cplat_socket sock, const cplat_ipv4_endpoint *local, cplat_error *detail_out)
{
    /*
     * Linux の UDP では、両方のソケットが SO_REUSEADDR を付けた場合だけ、同じアドレスとポートを共有できる。
     * 片方が付けなければ後の bind() は EADDRINUSE になるため、何も指定せずに bind すると独占になる。
     * Windows では何も指定しないと横取りされるため、SO_EXCLUSIVEADDRUSE を付ける (socket_windows.c)。
     *
     * TCP の待ち受けには使わない。SO_REUSEADDR を付けない待ち受けは、受け付けた接続が TIME_WAIT で残る間、
     * 同じアドレスとポートで開き直せないためである。
     *
     * see: https://man7.org/linux/man-pages/man7/socket.7.html
     */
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

    if (listen((int)sock, native_backlog) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_accept(const cplat_socket sock, cplat_ipv4_endpoint *peer_out, cplat_socket *sock_out,
                        cplat_error *detail_out)
{
    struct sockaddr_in native = {0};
    socklen_t native_len = (socklen_t)sizeof(native);
    int accepted;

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

    /* Linux の accept はリスナーの O_NONBLOCK を受け付けたソケットへ引き継ぎません。
     * see: https://man7.org/linux/man-pages/man2/accept.2.html
     */
    accepted = retry_accept((int)sock, (struct sockaddr *)&native, &native_len);
    if (accepted < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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

    if (connect((int)sock, (const struct sockaddr *)&native, (socklen_t)sizeof(native)) != 0)
    {
        if (errno == EINPROGRESS)
        {
            return cplat_internal_error_report_socket_errno_as(detail_out, errno, CPLAT_ERR_IN_PROGRESS);
        }

        if (errno != EINTR)
        {
            return cplat_internal_error_report_socket_errno(detail_out, errno);
        }

        /*
         * シグナルで中断された接続確立は非同期に継続する。connect を呼び直すと
         * EALREADY または EISCONN になるため、書き込み可能になるまで待機し、
         * SO_ERROR で結果を確認する。
         * see: https://man7.org/linux/man-pages/man2/connect.2.html
         */
        return wait_connect_completion(sock, detail_out);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_get_pending_error(const cplat_socket sock, cplat_error *detail_out)
{
    int pending = 0;
    socklen_t pending_len = (socklen_t)sizeof(pending);

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (getsockopt((int)sock, SOL_SOCKET, SO_ERROR, &pending, &pending_len) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    if (pending != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, pending);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_get_receive_buffer_size(const cplat_socket sock, size_t *size_out, cplat_error *detail_out)
{
    int value = 0;
    socklen_t value_len = (socklen_t)sizeof(value);

    if ((sock == CPLAT_INVALID_SOCKET) || (size_out == NULL))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    /*
     * Linux の SO_RCVBUF の取得値は、設定値の 2 倍 (管理情報の分を含む) になる。
     * 本関数は、補正せずに取得値をそのまま返す。
     * see: https://man7.org/linux/man-pages/man7/socket.7.html
     */
    if (getsockopt((int)sock, SOL_SOCKET, SO_RCVBUF, &value, &value_len) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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
     * Linux は SO_RCVBUF の設定値を 2 倍にして保持し、net.core.rmem_max で切り詰める。
     * 本関数は指定された大きさをそのまま OS へ要求する。
     * see: https://man7.org/linux/man-pages/man7/socket.7.html
     */
    return set_int_option(sock, SOL_SOCKET, SO_RCVBUF, (int)size, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_nonblocking(const cplat_socket sock, const int enable, cplat_error *detail_out)
{
    int flags;
    int updated;

    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    flags = fcntl((int)sock, F_GETFL, 0);
    if (flags < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    if (enable != 0)
    {
        updated = flags | O_NONBLOCK;
    }
    else
    {
        updated = flags & ~O_NONBLOCK;
    }

    if (fcntl((int)sock, F_SETFL, updated) < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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

    memcpy(&value.s_addr, &interface_address, sizeof(value.s_addr));

    if (setsockopt((int)sock, IPPROTO_IP, IP_MULTICAST_IF, &value, (socklen_t)sizeof(value)) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_set_multicast_ttl(const cplat_socket sock, const unsigned int ttl, cplat_error *detail_out)
{
    if (ttl > CPLAT_SOCKET_MULTICAST_TTL_MAX)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    return set_int_option(sock, IPPROTO_IP, IP_MULTICAST_TTL, (int)ttl, detail_out);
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

    memcpy(&request.imr_multiaddr.s_addr, &group_address, sizeof(request.imr_multiaddr.s_addr));
    memcpy(&request.imr_interface.s_addr, &interface_address, sizeof(request.imr_interface.s_addr));

    if (setsockopt((int)sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, &request, (socklen_t)sizeof(request)) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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

    memcpy(&request.imr_multiaddr.s_addr, &group_address, sizeof(request.imr_multiaddr.s_addr));
    memcpy(&request.imr_interface.s_addr, &interface_address, sizeof(request.imr_interface.s_addr));

    if (setsockopt((int)sock, IPPROTO_IP, IP_DROP_MEMBERSHIP, &request, (socklen_t)sizeof(request)) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_send(const cplat_socket sock, const void *buf, const size_t size, size_t *sent_out,
                      cplat_error *detail_out)
{
    ssize_t transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (sent_out == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *sent_out = 0U;

    transferred = retry_send((int)sock, buf, size);
    if (transferred < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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
    ssize_t transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (received_out == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *received_out = 0U;

    transferred = retry_recv((int)sock, buf, size);
    if (transferred < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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
    ssize_t transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (endpoint == NULL) || (sent_out == NULL) ||
        (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *sent_out = 0U;
    endpoint_to_native(endpoint, &native);

    transferred = retry_sendto((int)sock, buf, size, (const struct sockaddr *)&native, (socklen_t)sizeof(native));
    if (transferred < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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
    socklen_t native_len = (socklen_t)sizeof(native);
    ssize_t transferred;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (received_out == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    *received_out = 0U;

    transferred = retry_recvfrom((int)sock, buf, size, (struct sockaddr *)&native, &native_len);
    if (transferred < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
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
    const uint8_t *cursor = (const uint8_t *)buf;
    size_t sent = 0U;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    while (sent < size)
    {
        const size_t remaining = size - sent;
        const ssize_t transferred = retry_send((int)sock, cursor + sent, remaining);

        if (transferred < 0)
        {
            return cplat_internal_error_report_socket_errno(detail_out, errno);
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
    uint8_t *cursor = (uint8_t *)buf;
    size_t received = 0U;

    if ((sock == CPLAT_INVALID_SOCKET) || (buf == NULL) || (size > CPLAT_SOCKET_MAX_TRANSFER))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    while (received < size)
    {
        const size_t remaining = size - received;
        const ssize_t transferred = retry_recv((int)sock, cursor + received, remaining);

        if (transferred < 0)
        {
            return cplat_internal_error_report_socket_errno(detail_out, errno);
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
    return wait_single(sock, (short)POLLIN, timeout, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_wait_writable(const cplat_socket sock, const cplat_timespan timeout, cplat_error *detail_out)
{
    return wait_single(sock, (short)POLLOUT, timeout, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_wait_readable_multi(const cplat_socket *socks, const size_t count, const cplat_timespan timeout,
                                     unsigned char *ready_out, cplat_error *detail_out)
{
    struct pollfd poll_fds[CPLAT_SOCKET_WAIT_MAX];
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
            poll_fds[valid_count].fd = (int)socks[index];
            poll_fds[valid_count].events = (short)POLLIN;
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

        /* 有効なソケットがない場合は同じ期限まで poll して、呼び出し側の空回りを防ぎます。 */
        poll_result = poll_with_deadline(NULL, 0U, &deadline);
        if (poll_result < 0)
        {
            return cplat_internal_error_report_socket_errno(detail_out, errno);
        }

        return cplat_internal_error_report_socket_errno_as(detail_out, ETIMEDOUT, CPLAT_ERR_TIMEOUT);
    }

    poll_result = poll_with_deadline(poll_fds, (nfds_t)valid_count, &deadline);
    if (poll_result < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    if (poll_result == 0)
    {
        return cplat_internal_error_report_socket_errno_as(detail_out, ETIMEDOUT, CPLAT_ERR_TIMEOUT);
    }

    valid_count = 0U;

    /* 待機結果を走査し、イベントが検出されたソケットのフラグを立てる。 */
    for (index = 0U; index < count; ++index)
    {
        if (socks[index] != CPLAT_INVALID_SOCKET)
        {
            const short revents = poll_fds[valid_count].revents;

            if ((revents & (POLLIN | POLLERR | POLLHUP | POLLNVAL)) != 0)
            {
                ready_out[index] = 1U;
            }

            ++valid_count;
        }
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_socket_linux_get_peer_account(const cplat_socket sock, const cplat_account_kind kind,
                                        cplat_account_id *id_out, cplat_error *detail_out)
{
    struct ucred credential;
    socklen_t credential_len = (socklen_t)sizeof(credential);
    int domain = 0;
    int listening = 0;
    uint32_t number;
    int ret;

    if (sock == CPLAT_INVALID_SOCKET || id_out == NULL ||
        (kind != CPLAT_ACCOUNT_KIND_USER && kind != CPLAT_ACCOUNT_KIND_GROUP))
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    /*
     * SO_PEERCRED は、相手の資格を持たないソケットでも成功を返す。IPv4 などのソケットと、接続していない AF_UNIX の
     * ソケットでは uid と gid が -1、待ち受けの AF_UNIX のソケットでは待ち受けた自身の uid と gid になる。
     * 待ち受けのソケットを相手と取り違えないよう、種類と状態を先に確かめる。
     * see: https://man7.org/linux/man-pages/man7/unix.7.html
     * see: https://man7.org/linux/man-pages/man7/socket.7.html
     */
    ret = get_int_option(sock, SO_DOMAIN, &domain, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (domain != AF_UNIX)
    {
        return cplat_internal_error_report_errno_as(detail_out, EOPNOTSUPP, CPLAT_ERR_UNSUPPORTED);
    }

    ret = get_int_option(sock, SO_ACCEPTCONN, &listening, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (listening != 0)
    {
        return cplat_internal_error_report_errno(detail_out, ENOTCONN);
    }

    if (getsockopt((int)sock, SOL_SOCKET, SO_PEERCRED, &credential, &credential_len) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    if (credential.uid == (uid_t)-1 || credential.gid == (gid_t)-1)
    {
        return cplat_internal_error_report_errno(detail_out, ENOTCONN);
    }

    number = (kind == CPLAT_ACCOUNT_KIND_USER) ? (uint32_t)credential.uid : (uint32_t)credential.gid;

    ret = cplat_internal_account_id_from_number(number, kind, id_out);
    if (ret != CPLAT_OK)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, ret);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static void endpoint_to_native(const cplat_ipv4_endpoint *endpoint, struct sockaddr_in *native)
{
    memset(native, 0, sizeof(*native));
    native->sin_family = AF_INET;
    memcpy(&native->sin_addr.s_addr, &endpoint->address, sizeof(native->sin_addr.s_addr));
    memcpy(&native->sin_port, &endpoint->port, sizeof(native->sin_port));
}

/* Doxygen コメントは、宣言に記載 */

static void endpoint_from_native(const struct sockaddr_in *native, cplat_ipv4_endpoint *endpoint)
{
    memset(endpoint, 0, sizeof(*endpoint));
    memcpy(&endpoint->address, &native->sin_addr.s_addr, sizeof(endpoint->address));
    memcpy(&endpoint->port, &native->sin_port, sizeof(endpoint->port));
}

/* Doxygen コメントは、宣言に記載 */

static int set_int_option(cplat_socket sock, int level, int optname, int value, cplat_error *detail_out)
{
    if (sock == CPLAT_INVALID_SOCKET)
    {
        return cplat_internal_error_report_errno_as(detail_out, EINVAL, CPLAT_ERR_INVALID_ARGUMENT);
    }

    if (setsockopt((int)sock, level, optname, &value, (socklen_t)sizeof(value)) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int get_int_option(cplat_socket sock, int optname, int *value_out, cplat_error *detail_out)
{
    socklen_t value_len = (socklen_t)sizeof(*value_out);

    if (getsockopt((int)sock, SOL_SOCKET, optname, value_out, &value_len) != 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int poll_with_deadline(struct pollfd *fds, nfds_t count, const cplat_deadline *deadline)
{
    for (;;)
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
                errno = EIO;
                return -1;
            }

            poll_timeout = (int)wait_ms;
        }

        poll_result = poll(fds, count, poll_timeout);
        if (poll_result < 0 && errno == EINTR)
        {
            continue;
        }

        if (poll_result != 0 || deadline->infinite != 0)
        {
            return poll_result;
        }

        result = cplat_deadline_remaining_wait_milliseconds(deadline, &wait_ms);
        if (result != CPLAT_OK)
        {
            errno = EIO;
            return -1;
        }

        if (wait_ms == 0)
        {
            return 0;
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static int wait_single(cplat_socket sock, short events, cplat_timespan timeout, cplat_error *detail_out)
{
    struct pollfd poll_fd;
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

    poll_fd.fd = (int)sock;
    poll_fd.events = events;
    poll_fd.revents = 0;

    poll_result = poll_with_deadline(&poll_fd, (nfds_t)1, &deadline);
    if (poll_result < 0)
    {
        return cplat_internal_error_report_socket_errno(detail_out, errno);
    }

    /*
     * poll は要求イベントに加えて POLLERR・POLLHUP・POLLNVAL を revents へ設定する。
     * これらでも待機を解除し、呼び出し側の送受信で EOF またはエラーを検知させる。
     * see: https://man7.org/linux/man-pages/man2/poll.2.html
     */
    if ((poll_result > 0) && ((poll_fd.revents & (events | POLLERR | POLLHUP | POLLNVAL)) != 0))
    {
        return cplat_internal_error_report_success(detail_out);
    }

    return cplat_internal_error_report_socket_errno_as(detail_out, ETIMEDOUT, CPLAT_ERR_TIMEOUT);
}

/* Doxygen コメントは、宣言に記載 */

static int retry_accept(int fd, struct sockaddr *addr, socklen_t *addr_len)
{
    int accepted;

    do
    {
        accepted = accept(fd, addr, addr_len);
    } while ((accepted < 0) && (errno == EINTR));

    return accepted;
}

/* Doxygen コメントは、宣言に記載 */

static ssize_t retry_send(int fd, const void *buf, size_t size)
{
    ssize_t transferred;

    do
    {
        /*
         * MSG_NOSIGNAL はプロセス全体の設定を変更せず、この送信による SIGPIPE だけを抑制する。
         * EPIPE は従来どおり返される。
         * see: https://man7.org/linux/man-pages/man2/send.2.html
         */
        transferred = send(fd, buf, size, MSG_NOSIGNAL);
    } while ((transferred < 0) && (errno == EINTR));

    return transferred;
}

/* Doxygen コメントは、宣言に記載 */

static ssize_t retry_recv(int fd, void *buf, size_t size)
{
    ssize_t transferred;

    do
    {
        transferred = recv(fd, buf, size, 0);
    } while ((transferred < 0) && (errno == EINTR));

    return transferred;
}

/* Doxygen コメントは、宣言に記載 */

static ssize_t retry_sendto(int fd, const void *buf, size_t size, const struct sockaddr *addr, socklen_t addr_len)
{
    ssize_t transferred;

    do
    {
        transferred = sendto(fd, buf, size, 0, addr, addr_len);
    } while ((transferred < 0) && (errno == EINTR));

    return transferred;
}

/* Doxygen コメントは、宣言に記載 */

static ssize_t retry_recvfrom(int fd, void *buf, size_t size, struct sockaddr *addr, socklen_t *addr_len)
{
    ssize_t transferred;

    do
    {
        transferred = recvfrom(fd, buf, size, 0, addr, addr_len);
    } while ((transferred < 0) && (errno == EINTR));

    return transferred;
}

/* Doxygen コメントは、宣言に記載 */

static int wait_connect_completion(cplat_socket sock, cplat_error *detail_out)
{
    const int wait_result = cplat_socket_wait_writable(sock, cplat_timespan_infinity(), detail_out);

    if (wait_result != CPLAT_OK)
    {
        return wait_result;
    }

    return cplat_socket_get_pending_error(sock, detail_out);
}

#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif /* PLATFORM_ */
