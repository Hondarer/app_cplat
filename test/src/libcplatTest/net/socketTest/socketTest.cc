#include "../socketTestSupport.h"
#include "socket_windows.inject.h"

namespace
{

/* 実際の OS の UDP ソケット。スコープを抜けると閉じます。 */
class RealUdpSocket
{
  public:
    RealUdpSocket() : sock_((cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)) {}

    ~RealUdpSocket()
    {
        close();
    }

    RealUdpSocket(const RealUdpSocket &) = delete;
    RealUdpSocket &operator=(const RealUdpSocket &) = delete;

    cplat_socket get() const
    {
        return sock_;
    }

    /* 割り当て済みのポートをネットワーク バイト オーダーで返します。取得できない場合は 0 です。 */
    uint16_t port() const
    {
        struct sockaddr_in address = {};
#if defined(PLATFORM_WINDOWS)
        int length = (int)sizeof(address);
        const int ret = ::getsockname((SOCKET)sock_, (struct sockaddr *)&address, &length);
#else
        socklen_t length = (socklen_t)sizeof(address);
        const int ret = ::getsockname((int)sock_, (struct sockaddr *)&address, &length);
#endif

        return (ret == 0) ? address.sin_port : (uint16_t)0U;
    }

    void close()
    {
        if (sock_ != CPLAT_INVALID_SOCKET)
        {
#if defined(PLATFORM_WINDOWS)
            (void)::closesocket((SOCKET)sock_);
#else
            (void)::close((int)sock_);
#endif
            sock_ = CPLAT_INVALID_SOCKET;
        }
    }

  private:
    cplat_socket sock_;
};

} // namespace

class socketTest : public SocketTestBase
{
#if defined(PLATFORM_WINDOWS)
    void resetStartup() override
    {
        test_socket_windows_reset_startup();
    }
#endif /* PLATFORM_WINDOWS */
};

// ソケットの引数不正が拒否されることの確認
TEST_F(socketTest, open_rejects_invalid_arguments)
{
    // Arrange
    cplat_socket socket = kSocket;
    // 列挙範囲外の不正値を意図的に渡す (定数キャストは -Wconversion になるため変数経由)
    int invalid_kind_value = CPLAT_SOCKET_UDP + 1; // [状態] - 未定義の種別を表す値とする。

    // Pre-Assert

    // Act
    int actual_ret_null_output = cplat_socket_open(
        CPLAT_SOCKET_TCP, nullptr, nullptr); // [手順] - 出力先に nullptr を指定して cplat_socket_open() を呼び出す。
    int actual_ret_invalid_kind =
        cplat_socket_open(static_cast<cplat_socket_kind>(invalid_kind_value), &socket,
                          nullptr); // [手順] - 未定義の種別を指定して cplat_socket_open() を呼び出す。

    // Assert
    // [確認_異常系] - 出力先が nullptr の cplat_socket_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_output);
    // [確認_異常系] - 未定義の種別を指定した cplat_socket_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_kind);
    // [確認_異常系] - 不正な種別の指定時の socket が CPLAT_INVALID_SOCKET であること。
    EXPECT_EQ(CPLAT_INVALID_SOCKET, socket);
}
// [サブ手順参照 名前=socketTest.TearDown]

// ソケットが TCP と UDP の種別に応じて生成されることの確認
TEST_F(socketTest, open_returns_socket_for_each_kind)
{
    // Arrange
    cplat_socket tcp_socket = CPLAT_INVALID_SOCKET;
    cplat_socket udp_socket = CPLAT_INVALID_SOCKET;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - socket() が AF_INET、SOCK_STREAM、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から 7 を返す。
    EXPECT_CALL(mock_sys_socket_, socket(_, _, _, AF_INET, SOCK_STREAM, 0)).WillOnce(Return(7));
    // [Pre-Assert確認_正常系] - socket() が AF_INET、SOCK_DGRAM、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から 8 を返す。
    EXPECT_CALL(mock_sys_socket_, socket(_, _, _, AF_INET, SOCK_DGRAM, 0)).WillOnce(Return(8));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - socket() が AF_INET、SOCK_STREAM、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から 7 を返す。
    EXPECT_CALL(mock_winsock_, socket(_, _, _, AF_INET, SOCK_STREAM, 0)).WillOnce(Return((SOCKET)7));
    // [Pre-Assert確認_正常系] - socket() が AF_INET、SOCK_DGRAM、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から 8 を返す。
    EXPECT_CALL(mock_winsock_, socket(_, _, _, AF_INET, SOCK_DGRAM, 0)).WillOnce(Return((SOCKET)8));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - socket() から TCP に 7、UDP に 8 のハンドルを返す。

    // Act
    int actual_ret_tcp = cplat_socket_open(CPLAT_SOCKET_TCP, &tcp_socket,
                                           nullptr); // [手順] - TCP を指定して cplat_socket_open() を呼び出す。
    int actual_ret_udp = cplat_socket_open(CPLAT_SOCKET_UDP, &udp_socket,
                                           nullptr); // [手順] - UDP を指定して cplat_socket_open() を呼び出す。

    // Assert
    // [確認_正常系] - TCP を指定した cplat_socket_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_tcp);
    // [確認_正常系] - UDP を指定した cplat_socket_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_udp);
    // [確認_正常系] - tcp_socket が 7 であること。(TCP に返したハンドルであることの確認)
    EXPECT_EQ((cplat_socket)7, tcp_socket);
    // [確認_正常系] - udp_socket が 8 であること。(UDP に返したハンドルであることの確認)
    EXPECT_EQ((cplat_socket)8, udp_socket);
}
// [サブ手順参照 名前=socketTest.TearDown]

// OS のソケット生成失敗が通知されることの確認
TEST_F(socketTest, open_reports_socket_failure)
{
    // Arrange
    cplat_socket socket = kSocket;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - socket() が AF_INET、SOCK_STREAM、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から、errno に EMFILE を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, socket(_, _, _, AF_INET, SOCK_STREAM, 0))
        .WillOnce(DoAll(Assign(&errno, EMFILE), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - socket() が AF_INET、SOCK_STREAM、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - socket() から INVALID_SOCKET を返す。
    EXPECT_CALL(mock_winsock_, socket(_, _, _, AF_INET, SOCK_STREAM, 0)).WillOnce(Return(INVALID_SOCKET));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEMFILE を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEMFILE));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - socket() から、Linux では errno に EMFILE を設定して -1、Windows では INVALID_SOCKET を返し、WSAGetLastError() から WSAEMFILE を返す。

    // Act
    int actual_ret = cplat_socket_open(CPLAT_SOCKET_TCP, &socket,
                                       &detail); // [手順] - socket() が失敗する状態で cplat_socket_open() を呼び出す。

    // Assert
    // [確認_異常系] - ソケット生成失敗時の cplat_socket_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    // [確認_異常系] - ソケット生成失敗時の socket が CPLAT_INVALID_SOCKET であること。
    EXPECT_EQ(CPLAT_INVALID_SOCKET, socket);
    // 詳細エラーに実行環境に応じた OS のエラー ドメインとエラー値が記録されること。
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(EMFILE));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
#elif defined(PLATFORM_WINDOWS)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(WSAEMFILE));
    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
#endif /* PLATFORM_ */
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_WINDOWS)
// Winsock の初期化失敗がソケット生成へ伝播することの確認
TEST_F(socketTest, open_propagates_startup_failure)
{
    // Arrange
    cplat_socket socket = kSocket;
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WSAStartup() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAStartup() から WSASYSNOTREADY を返す。
    EXPECT_CALL(mock_winsock_, WSAStartup(_, _, _, _, _)).WillOnce(Return(WSASYSNOTREADY));

    // Act
    int actual_ret =
        cplat_socket_open(CPLAT_SOCKET_TCP, &socket,
                          &detail); // [手順] - Winsock の初期化が失敗する状態で cplat_socket_open() を呼び出す。

    // Assert
    // [確認_異常系] - 初期化失敗時の cplat_socket_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    // [確認_異常系] - 初期化失敗時の socket が CPLAT_INVALID_SOCKET であること。
    EXPECT_EQ(CPLAT_INVALID_SOCKET, socket);

    // 詳細エラーに Winsock ドメインと OS のエラー値が記録されること。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(WSASYSNOTREADY));

    // 詳細エラーのドメイン、結果コード、OS コードが期待値と一致すること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// Winsock のバッファー不足を初期化の詳細エラーへ変換することの確認
TEST_F(socketTest, startup_reports_winsock_buffer_exhaustion)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WSAStartup() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAStartup() から WSAENOBUFS を返す。
    EXPECT_CALL(mock_winsock_, WSAStartup(_, _, _, _, _)).WillOnce(Return(WSAENOBUFS));

    // Act
    int result = cplat_internal_socket_startup(&detail); // [手順] - Winsock を初期化する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result); // [確認_異常系] - メモリ不足を返すこと。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_OUT_OF_MEMORY, static_cast<unsigned long>(WSAENOBUFS));
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// 無効なソケットを閉じる場合に OS API が呼ばれないことの確認
TEST_F(socketTest, close_ignores_invalid_socket)
{
    // Arrange

    // Pre-Assert
    // [サブ手順参照 名前=socketTest.expectNoCloseCall]
    expectNoCloseCall();

    // Act
    cplat_socket_close(CPLAT_INVALID_SOCKET); // [手順] - 無効なソケットを指定して cplat_socket_close() を呼び出す。

    // Assert
    // [確認_正常系] - verifyExpectations() の戻り値が true であること。(無効なソケットの指定時に下位のクローズ API が呼び出されないことの確認)
    EXPECT_TRUE(verifyExpectations());
}
// [サブ手順参照 名前=socketTest.TearDown]

// 有効なソケットを閉じる場合に OS API が呼ばれることの確認
TEST_F(socketTest, close_calls_os_close)
{
    // Arrange

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - cplat_close() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_close() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_close(kSocket, _)).WillOnce(Return(CPLAT_OK));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - closesocket() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - closesocket() から 0 を返す。
    EXPECT_CALL(mock_winsock_, closesocket(_, _, _, (SOCKET)kSocket)).WillOnce(Return(0));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - cplat_close() から CPLAT_OK を返し、Windows では closesocket() から 0 を返す。

    // Act
    cplat_socket_close(kSocket); // [手順] - 有効なソケットを指定して cplat_socket_close() を呼び出す。

    // Assert
    // [確認_正常系] - verifyExpectations() の戻り値が true であること。(下位のクローズ API への呼び出し期待が満たされることの確認)
    EXPECT_TRUE(verifyExpectations());
}
// [サブ手順参照 名前=socketTest.TearDown]

// クローズが呼び出し前の直前エラーを保存および復元することの確認
TEST_F(socketTest, close_preserves_last_error)
{
    // Arrange
    const cplat_error saved = {CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN,
                               static_cast<unsigned long>(ECONNRESET)};
    cplat_error actual = {};

    cplat_error_set_last(&saved); // [状態] - 呼び出し前の直前エラーを ECONNRESET とする。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - cplat_close() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_close() から、cplat_error_set_last() で overwritten のエラー情報 (CPLAT_ERROR_DOMAIN_ERRNO、CPLAT_ERR_PERMISSION_DENIED、EACCES) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_close(kSocket, _))
        .WillOnce(
            [](int, cplat_error *)
            {
                const cplat_error overwritten = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_PERMISSION_DENIED,
                                                 static_cast<unsigned long>(EACCES)};
                cplat_error_set_last(&overwritten);
                return CPLAT_OK;
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - closesocket() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - closesocket() から、cplat_error_set_last() で overwritten のエラー情報 (CPLAT_ERROR_DOMAIN_ERRNO、CPLAT_ERR_PERMISSION_DENIED、EACCES) を設定して 0 を返す。
    EXPECT_CALL(mock_winsock_, closesocket(_, _, _, (SOCKET)kSocket))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET)
            {
                const cplat_error overwritten = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_PERMISSION_DENIED,
                                                 static_cast<unsigned long>(EACCES)};
                cplat_error_set_last(&overwritten);
                return 0;
            });
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - cplat_close() から、直前エラーを EACCES へ書き換えて CPLAT_OK を返し、Windows では closesocket() から、同じエラーを書き込んで 0 を返す。

    // Act
    cplat_socket_close(
        kSocket); // [手順] - 下位のクローズ API が直前エラーを書き換える状態で cplat_socket_close() を呼び出す。

    // Assert
    cplat_error_get_last(&actual);
    // [確認_正常系] - クローズ後の actual.domain が saved.domain と一致すること。(呼び出し前の直前エラーのドメインが残ることの確認)
    EXPECT_EQ(saved.domain, actual.domain);
    // [確認_正常系] - クローズ後の actual.result が saved.result と一致すること。(呼び出し前の直前エラーの結果コードが残ることの確認)
    EXPECT_EQ(saved.result, actual.result);
    // [確認_正常系] - クローズ後の actual.code が saved.code と一致すること。(呼び出し前の直前エラーのエラー値が残ることの確認)
    EXPECT_EQ(saved.code, actual.code);

    // Cleanup
    cplat_error_clear_last();
}
// [サブ手順参照 名前=socketTest.TearDown]

// 無効なソケットのシャットダウンが無視されることの確認
TEST_F(socketTest, shutdown_ignores_invalid_socket)
{
    // Arrange

    // Pre-Assert
    // [サブ手順参照 名前=socketTest.expectNoShutdownCall]
    expectNoShutdownCall();

    // Act
    cplat_socket_shutdown(
        CPLAT_INVALID_SOCKET); // [手順] - 無効なソケットを指定して cplat_socket_shutdown() を呼び出す。

    // Assert
    // [確認_正常系] - verifyExpectations() の戻り値が true であること。(無効なソケットの指定時に下位のシャットダウン API が呼び出されないことの確認)
    EXPECT_TRUE(verifyExpectations());
}
// [サブ手順参照 名前=socketTest.TearDown]

// 有効なソケットのシャットダウンが OS API へ委譲されることの確認
TEST_F(socketTest, shutdown_calls_os_shutdown)
{
    // Arrange

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - shutdown() が kSocket、SHUT_RDWR を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - shutdown() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, shutdown(_, _, _, (int)kSocket, SHUT_RDWR)).WillOnce(Return(0));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - shutdown() が kSocket、SD_BOTH を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - shutdown() から 0 を返す。
    EXPECT_CALL(mock_winsock_, shutdown(_, _, _, (SOCKET)kSocket, SD_BOTH)).WillOnce(Return(0));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - shutdown() から成功を表す 0 を返す。

    // Act
    cplat_socket_shutdown(kSocket); // [手順] - 有効なソケットを指定して cplat_socket_shutdown() を呼び出す。

    // Assert
    // [確認_正常系] - verifyExpectations() の戻り値が true であること。(下位のシャットダウン API への呼び出し期待が満たされることの確認)
    EXPECT_TRUE(verifyExpectations());
}
// [サブ手順参照 名前=socketTest.TearDown]

// bind、listen、connect の引数不正が拒否されることの確認
TEST_F(socketTest, connection_operations_reject_invalid_arguments)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert

    // Act
    int actual_ret_bind_socket =
        cplat_socket_bind(CPLAT_INVALID_SOCKET, &kEndpoint,
                          &detail); // [手順] - 無効なソケットを指定して cplat_socket_bind() を呼び出す。
    int actual_ret_bind_endpoint = cplat_socket_bind(
        kSocket, nullptr, &detail); // [手順] - エンドポイントに nullptr を指定して cplat_socket_bind() を呼び出す。
    int actual_ret_listen_socket = cplat_socket_listen(
        CPLAT_INVALID_SOCKET, 1, &detail); // [手順] - 無効なソケットを指定して cplat_socket_listen() を呼び出す。
    int actual_ret_listen_backlog = cplat_socket_listen(
        kSocket, -1, &detail); // [手順] - 負の待ち受け数を指定して cplat_socket_listen() を呼び出す。
    int actual_ret_connect_socket =
        cplat_socket_connect(CPLAT_INVALID_SOCKET, &kEndpoint,
                             &detail); // [手順] - 無効なソケットを指定して cplat_socket_connect() を呼び出す。
    int actual_ret_connect_endpoint = cplat_socket_connect(
        kSocket, nullptr, &detail); // [手順] - エンドポイントに nullptr を指定して cplat_socket_connect() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_bind() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_bind_socket);
    // [確認_異常系] - nullptr のエンドポイントを指定した cplat_socket_bind() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_bind_endpoint);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_listen() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_listen_socket);
    // [確認_異常系] - 負の待ち受け数を指定した cplat_socket_listen() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_listen_backlog);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_connect() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_connect_socket);
    // [確認_異常系] - nullptr のエンドポイントを指定した cplat_socket_connect() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_connect_endpoint);
}
// [サブ手順参照 名前=socketTest.TearDown]

// bind、listen、connect が成功することの確認
TEST_F(socketTest, connection_operations_succeed)
{
    // Arrange

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, bind(_, _, _, (int)kSocket, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - listen() が kSocket、SOMAXCONN を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - listen() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, listen(_, _, _, (int)kSocket, SOMAXCONN)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - listen() が kSocket、3 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - listen() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, listen(_, _, _, (int)kSocket, 3)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _)).WillOnce(Return(0));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から 0 を返す。
    EXPECT_CALL(mock_winsock_, bind(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - listen() が kSocket、SOMAXCONN を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - listen() から 0 を返す。
    EXPECT_CALL(mock_winsock_, listen(_, _, _, (SOCKET)kSocket, SOMAXCONN)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - listen() が kSocket、3 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - listen() から 0 を返す。
    EXPECT_CALL(mock_winsock_, listen(_, _, _, (SOCKET)kSocket, 3)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, connect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - bind() から 0 を返し、listen() と connect() からも成功を表す 0 を返す。

    // Act
    int actual_ret_bind = cplat_socket_bind(
        kSocket, &kEndpoint, nullptr); // [手順] - bind() が成功する状態で cplat_socket_bind() を呼び出す。
    int actual_ret_listen_default =
        cplat_socket_listen(kSocket, CPLAT_SOCKET_BACKLOG_DEFAULT,
                            nullptr); // [手順] - 待ち受け数に既定値を指定して cplat_socket_listen() を呼び出す。
    int actual_ret_listen_explicit = cplat_socket_listen(
        kSocket, 3, nullptr); // [手順] - 明示した待ち受け数を指定して cplat_socket_listen() を呼び出す。
    int actual_ret_connect = cplat_socket_connect(
        kSocket, &kEndpoint, nullptr); // [手順] - connect() が成功する状態で cplat_socket_connect() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_bind); // [確認_正常系] - cplat_socket_bind() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 既定の待ち受け数を指定した cplat_socket_listen() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_listen_default);
    // [確認_正常系] - 明示した待ち受け数を指定した cplat_socket_listen() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_listen_explicit);
    EXPECT_EQ(CPLAT_OK, actual_ret_connect); // [確認_正常系] - cplat_socket_connect() の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// bind、listen、connect の OS 失敗が通知されることの確認
TEST_F(socketTest, connection_operations_report_os_failures)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から、errno に EADDRINUSE を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, bind(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EADDRINUSE), Return(-1)));
    // [Pre-Assert確認_異常系] - listen() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - listen() から、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, listen(_, _, _, (int)kSocket, _)).WillOnce(DoAll(Assign(&errno, EIO), Return(-1)));
    // [Pre-Assert確認_異常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から、errno に ECONNREFUSED を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, ECONNREFUSED), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, bind(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - listen() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - listen() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, listen(_, _, _, (SOCKET)kSocket, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, connect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から 1 回目は WSAEADDRINUSE、2 回目は WSAENETDOWN、3 回目は WSAECONNREFUSED を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError)
        .WillOnce(Return(WSAEADDRINUSE))
        .WillOnce(Return(WSAENETDOWN))
        .WillOnce(Return(WSAECONNREFUSED));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - bind() から、Linux では errno に EADDRINUSE を設定して -1、Windows では SOCKET_ERROR を返し、listen() と connect() からも失敗を返し、それぞれ errno または WSAGetLastError() で失敗要因を通知する。

    // Act
    int actual_ret_bind = cplat_socket_bind(
        kSocket, &kEndpoint, &detail); // [手順] - bind() が失敗する状態で cplat_socket_bind() を呼び出す。
    int actual_ret_listen = cplat_socket_listen(
        kSocket, 1, &detail); // [手順] - listen() が失敗する状態で cplat_socket_listen() を呼び出す。
    int actual_ret_connect = cplat_socket_connect(
        kSocket, &kEndpoint, &detail); // [手順] - connect() が失敗する状態で cplat_socket_connect() を呼び出す。

    // Assert
    // [確認_異常系] - OS 失敗時の cplat_socket_bind() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_bind);
    // [確認_異常系] - OS 失敗時の cplat_socket_listen() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_listen);
    // [確認_異常系] - OS 失敗時の cplat_socket_connect() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_connect);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 独占する bind の引数不正が拒否されることの確認
TEST_F(socketTest, bind_udp_exclusive_rejects_invalid_arguments)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_sys_socket_, bind(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - bind() が呼び出されないこと。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - setsockopt() が呼び出されないこと。
    EXPECT_CALL(mock_winsock_, bind(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - bind() が呼び出されないこと。
#endif /* PLATFORM_ */

    // Act
    // [手順] - 無効なソケットを指定して cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret_socket = cplat_socket_bind_udp_exclusive(CPLAT_INVALID_SOCKET, &kEndpoint, nullptr);
    // [手順] - エンドポイントに nullptr を指定して cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret_local = cplat_socket_bind_udp_exclusive(kSocket, nullptr, &detail);

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_socket);
    // [確認_異常系] - nullptr を指定した cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_local);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_INVALID_ARGUMENT, static_cast<unsigned long>(EINVAL));
}
// [サブ手順参照 名前=socketTest.TearDown]

// 独占する bind が、OS ごとの指定で成功することの確認
TEST_F(socketTest, bind_udp_exclusive_succeeds)
{
    // Arrange
    testing::InSequence sequence; // [状態] - 下位の呼び出しの順序を確かめる状態とする。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - setsockopt() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, bind(_, _, _, (int)kSocket, _, _)).WillOnce(Return(0));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、SOL_SOCKET、SO_EXCLUSIVEADDRUSE、1 を表す値を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, TcpNodelayValue(1),
                                          (int)sizeof(int)))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から 0 を返す。
    EXPECT_CALL(mock_winsock_, bind(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));
#endif /* PLATFORM_ */

    // Act
    // [手順] - 下位の呼び出しが成功する状態で cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret = cplat_socket_bind_udp_exclusive(kSocket, &kEndpoint, nullptr);

    // Assert
    // [確認_正常系] - cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 独占する bind の OS 失敗が通知されることの確認
TEST_F(socketTest, bind_udp_exclusive_reports_bind_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から、errno に EADDRINUSE を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, bind(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EADDRINUSE), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、SOL_SOCKET、SO_EXCLUSIVEADDRUSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, _, _))
        .WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - bind() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - bind() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, bind(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEACCES を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEACCES));
#endif /* PLATFORM_ */

    // Act
    // [手順] - bind() が失敗する状態で cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret = cplat_socket_bind_udp_exclusive(kSocket, &kEndpoint, &detail);

    // Assert
    // [確認_異常系] - cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret);
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, actual_ret, static_cast<unsigned long>(EADDRINUSE));
#elif defined(PLATFORM_WINDOWS)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, actual_ret, static_cast<unsigned long>(WSAEACCES));
#endif /* PLATFORM_ */
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_WINDOWS)
// 独占の指定の失敗が通知され、bind しないことの確認
TEST_F(socketTest, bind_udp_exclusive_reports_option_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、SOL_SOCKET、SO_EXCLUSIVEADDRUSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, _, _))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEINVAL を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEINVAL));
    EXPECT_CALL(mock_winsock_, bind(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - bind() が呼び出されないこと。

    // Act
    // [手順] - setsockopt() が失敗する状態で cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret = cplat_socket_bind_udp_exclusive(kSocket, &kEndpoint, &detail);

    // Assert
    // [確認_異常系] - cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, actual_ret, static_cast<unsigned long>(WSAEINVAL));
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// 独占する bind で割り当てたアドレスとポートを、ほかの実ソケットが使えないことの確認
TEST_F(socketTest, bind_udp_exclusive_blocks_other_real_sockets_until_closed)
{
    // Arrange
#if defined(PLATFORM_WINDOWS)
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
#endif                                      /* PLATFORM_WINDOWS */
    RealUdpSocket first;
    RealUdpSocket shared;
    RealUdpSocket plain;
    RealUdpSocket exclusive;
    RealUdpSocket reopened;
    // [状態確認] - first.get() の戻り値が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, first.get());
    // [状態確認] - shared.get() の戻り値が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, shared.get());
    // [状態確認] - plain.get() の戻り値が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, plain.get());
    // [状態確認] - exclusive.get() の戻り値が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, exclusive.get());
    // [状態確認] - reopened.get() の戻り値が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, reopened.get());
    // [状態] - shared に、アドレスの再利用を許可する。
    // [状態確認] - cplat_socket_set_reuse_address() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_set_reuse_address(shared.get(), 1, nullptr));
    cplat_ipv4_endpoint endpoint = {cplat_ipv4_addr_loopback(), 0U, 0U}; // [状態] - ループバックのポート 0 とする。

    // Pre-Assert

    // Act
    // [手順] - ポート 0 を指定して cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret_first = cplat_socket_bind_udp_exclusive(first.get(), &endpoint, nullptr);
    endpoint.port = first.port(); // [手順] - OS が割り当てたポートを取得する。

    // Assert
    // [確認_正常系] - ポート 0 に対する cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_first);
    // [確認_正常系] - endpoint.port が 0 以外であること。(OS が空いているポートを割り当てたことの確認)
    ASSERT_NE(0U, endpoint.port);

    // Pre-Assert_2

    // Act_2
    // [手順] - アドレスの再利用を許可したソケットで、同じエンドポイントを指定して cplat_socket_bind() を呼び出す。
    const int actual_ret_shared = cplat_socket_bind(shared.get(), &endpoint, nullptr);
    // [手順] - 何も指定しないソケットで、同じエンドポイントを指定して cplat_socket_bind() を呼び出す。
    const int actual_ret_plain = cplat_socket_bind(plain.get(), &endpoint, nullptr);
    // [手順] - 同じエンドポイントを指定して cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret_exclusive = cplat_socket_bind_udp_exclusive(exclusive.get(), &endpoint, nullptr);
    first.close(); // [手順] - 先に割り当てたソケットを閉じる。
    // [手順] - 閉じた直後に、同じエンドポイントを指定して cplat_socket_bind_udp_exclusive() を呼び出す。
    const int actual_ret_reopened = cplat_socket_bind_udp_exclusive(reopened.get(), &endpoint, nullptr);

    // Assert_2
    // [確認_異常系] - 再利用を許可したソケットに対する cplat_socket_bind() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret_shared);
    // [確認_異常系] - 何も指定しないソケットに対する cplat_socket_bind() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret_plain);
    // [確認_異常系] - 使用中のエンドポイントに対する cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_OK 以外であること。
    EXPECT_NE(CPLAT_OK, actual_ret_exclusive);
    // [確認_正常系] - 閉じた直後の cplat_socket_bind_udp_exclusive() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reopened);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 非ブロッキング connect の継続状態がプラットフォーム共通の結果コードになることの確認
TEST_F(socketTest, connect_reports_in_progress_for_nonblocking_completion)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から、errno に EINPROGRESS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EINPROGRESS), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, connect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEWOULDBLOCK));
#endif /* PLATFORM_ */

    // Act
    int result = cplat_socket_connect(
        kSocket, &kEndpoint,
        &detail); // [手順] - 非ブロッキング接続が継続中の状態で cplat_socket_connect() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_connect() の戻り値が CPLAT_ERR_IN_PROGRESS であること。
    EXPECT_EQ(CPLAT_ERR_IN_PROGRESS, result);
#if defined(PLATFORM_LINUX)
    // [確認_正常系] - Linux の cplat_error_get_cause() の戻り値が CPLAT_CAUSE_IN_PROGRESS であること。
    EXPECT_EQ(CPLAT_CAUSE_IN_PROGRESS, cplat_error_get_cause(&detail));
#elif defined(PLATFORM_WINDOWS)
    // [確認_正常系] - Windows の cplat_error_get_cause() の戻り値が CPLAT_CAUSE_WOULD_BLOCK であること。(生の詳細要因であることの確認)
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&detail));
#endif /* PLATFORM_ */
}
// [サブ手順参照 名前=socketTest.TearDown]

// accept が無効な引数を拒否することの確認
TEST_F(socketTest, accept_rejects_invalid_arguments)
{
    // Arrange
    cplat_socket accepted = kSocket;

    // Pre-Assert

    // Act
    int actual_ret_socket =
        cplat_socket_accept(CPLAT_INVALID_SOCKET, nullptr, &accepted,
                            nullptr); // [手順] - 無効な待ち受けソケットを指定して cplat_socket_accept() を呼び出す。
    int actual_ret_output = cplat_socket_accept(
        kSocket, nullptr, nullptr, nullptr); // [手順] - 出力先に nullptr を指定して cplat_socket_accept() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_accept() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_socket);
    // [確認_異常系] - 出力先が nullptr の cplat_socket_accept() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_output);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 待ち受けソケットが無効な場合も、accept が出力先へ無効値を格納することの確認
TEST_F(socketTest, accept_stores_invalid_socket_when_listener_is_invalid)
{
    // Arrange
    cplat_socket accepted = kSocket; // [状態] - 出力先へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - accept() が呼び出されないこと。
    EXPECT_CALL(mock_sys_socket_, accept(_, _, _, _, _, _)).Times(0);
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - accept() が呼び出されないこと。
    EXPECT_CALL(mock_winsock_, accept(_, _, _, _, _, _)).Times(0);
#endif /* PLATFORM_ */

    // Act
    int actual_ret =
        cplat_socket_accept(CPLAT_INVALID_SOCKET, nullptr, &accepted,
                            nullptr); // [手順] - 無効な待ち受けソケットを指定して cplat_socket_accept() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_accept() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - accepted が CPLAT_INVALID_SOCKET であること。(出力先へ無効値を格納したことの確認)
    EXPECT_EQ(CPLAT_INVALID_SOCKET, accepted);
}
// [サブ手順参照 名前=socketTest.TearDown]

// accept が接続元エンドポイントと新しいソケットを返すことの確認
TEST_F(socketTest, accept_returns_peer_and_socket)
{
    // Arrange
    cplat_ipv4_endpoint peer = {};
    cplat_socket accepted = CPLAT_INVALID_SOCKET;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - accept() が kSocket を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - accept() から、address の IPv4 アドレスに cplat_ipv4_addr_loopback()、ポートに cplat_hton16() で変換した 54321U、*address_size に sizeof(*native) を設定して 8 を返す。
    EXPECT_CALL(mock_sys_socket_, accept(_, _, _, (int)kSocket, _, _))
        .WillRepeatedly(
            [](const char *, const int, const char *, int, struct sockaddr *address, socklen_t *address_size)
            {
                struct sockaddr_in *native = reinterpret_cast<struct sockaddr_in *>(address);
                native->sin_addr.s_addr = cplat_ipv4_addr_loopback();
                native->sin_port = cplat_hton16((uint16_t)54321U);
                *address_size = (socklen_t)sizeof(*native);
                return 8;
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - accept() が kSocket を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - accept() から、address の IPv4 アドレスに cplat_ipv4_addr_loopback()、ポートに cplat_hton16() で変換した 54321U、*address_size に sizeof(*native) を設定して 8 を返す。
    EXPECT_CALL(mock_winsock_, accept(_, _, _, (SOCKET)kSocket, _, _))
        .WillRepeatedly(
            [](const char *, const int, const char *, SOCKET, struct sockaddr *address, int *address_size)
            {
                SOCKADDR_IN *native = reinterpret_cast<SOCKADDR_IN *>(address);
                native->sin_addr.S_un.S_addr = cplat_ipv4_addr_loopback();
                native->sin_port = cplat_hton16((uint16_t)54321U);
                *address_size = (int)sizeof(*native);
                return (SOCKET)8;
            });
    // [Pre-Assert確認_正常系] - 受け付けたソケットのイベント登録解除が 2 回成功すること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)8, (WSAEVENT) nullptr, 0))
        .Times(2)
        .WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - 受け付けたソケットのブロッキング化が 2 回成功すること。
    // [Pre-Assert手順] - ioctlsocket() から 0 を返す。
    EXPECT_CALL(mock_winsock_, ioctlsocket(_, _, _, (SOCKET)8, FIONBIO, _))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, SOCKET, const long command, u_long *nonblocking)
            {
                EXPECT_EQ(FIONBIO, command);
                EXPECT_NE(nullptr, nonblocking);
                if (nonblocking == nullptr)
                {
                    return SOCKET_ERROR;
                }
                EXPECT_EQ(0UL, *nonblocking);
                return 0;
            });
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - accept() から、接続元のエンドポイントを出力引数に設定して新しいソケットのハンドル 8 を返す。

    // Act
    int actual_ret = cplat_socket_accept(kSocket, &peer, &accepted,
                                         nullptr); // [手順] - 接続を受け付ける状態で cplat_socket_accept() を呼び出す。
    int actual_ret_without_peer = cplat_socket_accept(
        kSocket, nullptr, &accepted,
        nullptr); // [手順] - 接続元エンドポイントの出力先に nullptr を指定して cplat_socket_accept() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_socket_accept() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 接続元エンドポイントを要求しない cplat_socket_accept() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_without_peer);
    // [確認_正常系] - accepted が 8 であること。(受け付けたソケットのハンドルであることの確認)
    EXPECT_EQ((cplat_socket)8, accepted);
    // [確認_正常系] - peer.address が cplat_ipv4_addr_loopback() であること。(接続元アドレスであることの確認)
    EXPECT_EQ(cplat_ipv4_addr_loopback(), peer.address);
    // [確認_正常系] - peer.port が 54321U を変換した cplat_hton16() の戻り値と一致すること。(接続元ポートであることの確認)
    EXPECT_EQ(cplat_hton16((uint16_t)54321U), peer.port);
}
// [サブ手順参照 名前=socketTest.TearDown]

// accept の OS 失敗が通知されることの確認
TEST_F(socketTest, accept_reports_os_failure)
{
    // Arrange
    cplat_socket accepted = kSocket;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - accept() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - accept() から、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, accept(_, _, _, (int)kSocket, _, _)).WillOnce(DoAll(Assign(&errno, EIO), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - accept() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - accept() から INVALID_SOCKET を返す。
    EXPECT_CALL(mock_winsock_, accept(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(INVALID_SOCKET));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENETDOWN を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENETDOWN));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - accept() から、Linux では errno に EIO を設定して -1、Windows では INVALID_SOCKET を返し、WSAGetLastError() から WSAENETDOWN を返す。

    // Act
    int actual_ret = cplat_socket_accept(
        kSocket, nullptr, &accepted, &detail); // [手順] - accept() が失敗する状態で cplat_socket_accept() を呼び出す。

    // Assert
    // [確認_異常系] - OS 失敗時の cplat_socket_accept() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    // [確認_異常系] - OS 失敗時の accepted が CPLAT_INVALID_SOCKET であること。
    EXPECT_EQ(CPLAT_INVALID_SOCKET, accepted);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 保留エラーの取得結果が分類されることの確認
TEST_F(socketTest, pending_error_reports_empty_pending_and_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - getsockopt() が kSocket、SOL_SOCKET、SO_ERROR を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、1 回目は value が指す int に 0 を設定して 0、2 回目は value が指す int に ECONNREFUSED を設定して 0、3 回目は errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, getsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_ERROR, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = 0;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = ECONNREFUSED;
                return 0;
            })
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - getsockopt() が kSocket、SOL_SOCKET、SO_ERROR を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、1 回目は value が指す int に 0 を設定して 0、2 回目は value が指す int に WSAECONNREFUSED を設定して 0、3 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, getsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_ERROR, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, int, int, char *value, int *)
            {
                *reinterpret_cast<int *>(value) = 0;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, int, int, char *value, int *)
            {
                *reinterpret_cast<int *>(value) = WSAECONNREFUSED;
                return 0;
            })
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENOTSOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOTSOCK));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - getsockopt() から、1 回目は保留エラーなし、2 回目は保留エラーありを出力引数に設定して 0 を返し、3 回目は取得失敗を表す -1 (Windows では SOCKET_ERROR) を返す。

    // Act
    int actual_ret_invalid = cplat_socket_get_pending_error(
        CPLAT_INVALID_SOCKET,
        &detail); // [手順] - 無効なソケットを指定して cplat_socket_get_pending_error() を呼び出す。
    int actual_ret_empty = cplat_socket_get_pending_error(
        kSocket, &detail); // [手順] - 保留エラーがない状態で cplat_socket_get_pending_error() を呼び出す。
    int actual_ret_pending = cplat_socket_get_pending_error(
        kSocket, &detail); // [手順] - 保留エラーがある状態で cplat_socket_get_pending_error() を呼び出す。
    int actual_ret_failure = cplat_socket_get_pending_error(
        kSocket, &detail); // [手順] - getsockopt() が失敗する状態で cplat_socket_get_pending_error() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_get_pending_error() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid);
    // [確認_正常系] - 保留エラーがない場合の cplat_socket_get_pending_error() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_empty);
    // [確認_異常系] - 保留エラーがある場合の cplat_socket_get_pending_error() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_pending);
    // [確認_異常系] - getsockopt() 失敗時の cplat_socket_get_pending_error() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 受信用の領域の大きさの取得結果が分類されることの確認
TEST_F(socketTest, receive_buffer_size_reports_value_zero_and_failure)
{
    // Arrange
    cplat_error detail = {};
    size_t size_valid = 0U;
    size_t size_zero = 1U;
    size_t size_negative = 1U;
    size_t size_failure = 1U;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - getsockopt() が kSocket、SOL_SOCKET、SO_RCVBUF を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、1 回目は value が指す int に 425984、2 回目は 0、3 回目は -1 を設定して 0、4 回目は errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, getsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_RCVBUF, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = 425984;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = 0;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = -1;
                return 0;
            })
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - getsockopt() が kSocket、SOL_SOCKET、SO_RCVBUF を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、1 回目は value が指す int に 425984、2 回目は 0、3 回目は -1 を設定して 0、4 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, getsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_RCVBUF, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, int, int, char *value, int *)
            {
                *reinterpret_cast<int *>(value) = 425984;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, int, int, char *value, int *)
            {
                *reinterpret_cast<int *>(value) = 0;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, int, int, char *value, int *)
            {
                *reinterpret_cast<int *>(value) = -1;
                return 0;
            })
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENOTSOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOTSOCK));
#endif /* PLATFORM_ */

    // Act
    int actual_ret_invalid_socket = cplat_socket_get_receive_buffer_size(
        CPLAT_INVALID_SOCKET, &size_valid,
        &detail); // [手順] - 無効なソケットを指定して cplat_socket_get_receive_buffer_size() を呼び出す。
    int actual_ret_null_output = cplat_socket_get_receive_buffer_size(
        kSocket, nullptr,
        &detail); // [手順] - 格納先に nullptr を指定して cplat_socket_get_receive_buffer_size() を呼び出す。
    int actual_ret_valid = cplat_socket_get_receive_buffer_size(
        kSocket, &size_valid,
        &detail); // [手順] - 正の値を取得できる状態で cplat_socket_get_receive_buffer_size() を呼び出す。
    int actual_ret_zero = cplat_socket_get_receive_buffer_size(
        kSocket, &size_zero,
        &detail); // [手順] - 0 を取得できる状態で cplat_socket_get_receive_buffer_size() を呼び出す。
    int actual_ret_negative = cplat_socket_get_receive_buffer_size(
        kSocket, &size_negative,
        &detail); // [手順] - 負の値を取得できる状態で cplat_socket_get_receive_buffer_size() を呼び出す。
    int actual_ret_failure = cplat_socket_get_receive_buffer_size(
        kSocket, &size_failure,
        &detail); // [手順] - getsockopt() が失敗する状態で cplat_socket_get_receive_buffer_size() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_get_receive_buffer_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_socket);
    // [確認_異常系] - 格納先が nullptr の cplat_socket_get_receive_buffer_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_output);
    // [確認_正常系] - 正の値を取得した cplat_socket_get_receive_buffer_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_valid);
    // [確認_正常系] - 正の値を取得した場合の size_valid が取得値そのままの 425984 であること。
    EXPECT_EQ(425984U, size_valid);
    // [確認_正常系] - 0 を取得した cplat_socket_get_receive_buffer_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_zero);
    EXPECT_EQ(0U, size_zero); // [確認_正常系] - 0 を取得した場合の size_zero が 0 であること。
    // [確認_異常系] - 負の値を取得した cplat_socket_get_receive_buffer_size() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_negative);
    EXPECT_EQ(1U, size_negative); // [確認_異常系] - 負の値を取得した場合の size_negative が変更されないこと。
    // [確認_異常系] - getsockopt() 失敗時の cplat_socket_get_receive_buffer_size() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
    EXPECT_EQ(1U, size_failure); // [確認_異常系] - getsockopt() 失敗時の size_failure が変更されないこと。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 受信用の領域の大きさの設定の成功、引数不正、OS 失敗が処理されることの確認
TEST_F(socketTest, set_receive_buffer_size_reports_success_invalid_and_failure)
{
    // Arrange
    cplat_error detail = {};
    constexpr size_t kRequestedSize = 4194304U;
    constexpr size_t kOversized = static_cast<size_t>(INT_MAX) + 1U;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_RCVBUF, _, sizeof(int)))
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, const void *value, socklen_t)
            {
                EXPECT_EQ(4194304,
                          *static_cast<const int *>(value)); // [Pre-Assert確認_正常系] - *value が 4194304 であること。
                return 0;
            })
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、SOL_SOCKET、SO_RCVBUF、sizeof(int) を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、1 回目は *value が 4194304 であることを確認して 0、2 回目は errno に EBADF を設定して -1 を返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_RCVBUF, _, (int)sizeof(int)))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, int, int, const char *value, int)
            {
                EXPECT_EQ(
                    4194304,
                    *reinterpret_cast<const int *>(value)); // [Pre-Assert確認_正常系] - *value が 4194304 であること。
                return 0;
            })
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、SOL_SOCKET、SO_RCVBUF、sizeof(int) を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、1 回目は *value が 4194304 であることを確認して 0、2 回目は SOCKET_ERROR を返す。
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENOTSOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOTSOCK));
#endif /* PLATFORM_ */

    // Act
    int actual_ret_invalid_socket = cplat_socket_set_receive_buffer_size(
        CPLAT_INVALID_SOCKET, kRequestedSize,
        &detail); // [手順] - 無効なソケットを指定して cplat_socket_set_receive_buffer_size() を呼び出す。
    int actual_ret_zero_size = cplat_socket_set_receive_buffer_size(
        kSocket, 0U, &detail); // [手順] - 大きさに 0 を指定して cplat_socket_set_receive_buffer_size() を呼び出す。
    int actual_ret_oversized = cplat_socket_set_receive_buffer_size(
        kSocket, kOversized,
        &detail); // [手順] - INT_MAX を超える大きさを指定して cplat_socket_set_receive_buffer_size() を呼び出す。
    int actual_ret_valid = cplat_socket_set_receive_buffer_size(
        kSocket, kRequestedSize,
        &detail); // [手順] - 有効な大きさを指定して setsockopt() が成功する状態で cplat_socket_set_receive_buffer_size() を呼び出す。
    int actual_ret_failure = cplat_socket_set_receive_buffer_size(
        kSocket, kRequestedSize,
        &detail); // [手順] - setsockopt() が失敗する状態で cplat_socket_set_receive_buffer_size() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_receive_buffer_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_socket);
    // [確認_異常系] - 大きさに 0 を指定した cplat_socket_set_receive_buffer_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_zero_size);
    // [確認_異常系] - INT_MAX を超える大きさを指定した cplat_socket_set_receive_buffer_size() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_oversized);
    // [確認_正常系] - 有効な大きさを設定した cplat_socket_set_receive_buffer_size() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_valid);
    // [確認_異常系] - setsockopt() 失敗時の cplat_socket_set_receive_buffer_size() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 非ブロッキング設定の引数不正と OS 失敗が処理されることの確認
TEST_F(socketTest, nonblocking_reports_invalid_and_os_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_GETFL、0 を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から、1 回目は O_RDONLY、2 回目は O_NONBLOCK、3 回目は errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_GETFL, 0))
        .WillOnce(Return(O_RDONLY))
        .WillOnce(Return(O_NONBLOCK))
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_SETFL、O_RDONLY | O_NONBLOCK を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から 0 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, O_RDONLY | O_NONBLOCK)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_SETFL、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から 0 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, 0)).WillOnce(Return(0));
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, ioctlsocket(_, _, _, (SOCKET)kSocket, FIONBIO, _))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, long, u_long *mode)
            {
                EXPECT_EQ(
                    1UL,
                    *mode); // [Pre-Assert確認_正常系] - *mode が 1UL であること。(非ブロッキング有効を表すことの確認)
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, long, u_long *mode)
            {
                EXPECT_EQ(
                    0UL,
                    *mode); // [Pre-Assert確認_正常系] - *mode が 0UL であること。(非ブロッキング無効を表すことの確認)
                return 0;
            })
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - ioctlsocket() が kSocket、FIONBIO を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - ioctlsocket() から 1 回目と 2 回目は 0、3 回目は SOCKET_ERROR を返す。
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENETDOWN を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENETDOWN));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - fcntl() から、有効化と無効化に必要なフラグと設定成功の 0 を返したのち、errno に EBADF を設定して -1 を返し、Windows では ioctlsocket() から 1 回目と 2 回目は 0、3 回目は SOCKET_ERROR を返す。

    // Act
    int actual_ret_invalid = cplat_socket_set_nonblocking(
        CPLAT_INVALID_SOCKET, 1,
        &detail); // [手順] - 無効なソケットを指定して cplat_socket_set_nonblocking() を呼び出す。
    int actual_ret_enable = cplat_socket_set_nonblocking(
        kSocket, 1, &detail); // [手順] - 非ブロッキングの有効化を指定して cplat_socket_set_nonblocking() を呼び出す。
    int actual_ret_disable = cplat_socket_set_nonblocking(
        kSocket, 0, &detail); // [手順] - 非ブロッキングの無効化を指定して cplat_socket_set_nonblocking() を呼び出す。
    int actual_ret_failure = cplat_socket_set_nonblocking(
        kSocket, 1, &detail); // [手順] - 非ブロッキング設定が失敗する状態で cplat_socket_set_nonblocking() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_nonblocking() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid);
    // [確認_正常系] - 非ブロッキングを有効にした cplat_socket_set_nonblocking() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_enable);
    // [確認_正常系] - 非ブロッキングを無効にした cplat_socket_set_nonblocking() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_disable);
    // [確認_異常系] - 非ブロッキング設定失敗時の cplat_socket_set_nonblocking() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_LINUX)
// F_SETFL の失敗が通知されることの確認
TEST_F(socketTest, nonblocking_reports_set_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_GETFL、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から、現在の設定の取得では O_RDONLY を返し、その後の設定の反映では errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_GETFL, 0)).WillOnce(Return(O_RDONLY));
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_SETFL、O_NONBLOCK を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, O_NONBLOCK))
        .WillOnce(DoAll(Assign(&errno, EIO), Return(-1)));

    // Act
    int actual_ret = cplat_socket_set_nonblocking(
        kSocket, 1, &detail); // [手順] - F_SETFL の設定が失敗する状態で cplat_socket_set_nonblocking() を呼び出す。

    // Assert
    // [確認_異常系] - F_SETFL 失敗時の cplat_socket_set_nonblocking() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_LINUX */

// ソケット オプションの設定が成功することの確認
TEST_F(socketTest, socket_options_succeed)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、SOL_SOCKET、SO_REUSEADDR を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_REUSEADDR, _, _))
        .WillOnce(Return(0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、SOL_SOCKET、SO_BROADCAST を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_BROADCAST, _, _))
        .WillOnce(Return(0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_IP、IP_MULTICAST_IF を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_MULTICAST_IF, _, _))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_IP、IP_ADD_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, _, _))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_IP、IP_DROP_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_DROP_MEMBERSHIP, _, _))
        .WillOnce(Return(0));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、SOL_SOCKET、SO_REUSEADDR を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_REUSEADDR, _, _))
        .WillOnce(Return(0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、SOL_SOCKET、SO_BROADCAST を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_BROADCAST, _, _))
        .WillOnce(Return(0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_IP、IP_MULTICAST_IF を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_MULTICAST_IF, _, _))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_IP、IP_ADD_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, _, _))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_IP、IP_DROP_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_DROP_MEMBERSHIP, _, _))
        .WillOnce(Return(0));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - setsockopt() から成功を表す 0 を返す。

    // Act
    int actual_ret_reuse = cplat_socket_set_reuse_address(
        kSocket, 1, &detail); // [手順] - アドレス再利用の有効化を指定して cplat_socket_set_reuse_address() を呼び出す。
    int actual_ret_reuse_disabled = cplat_socket_set_reuse_address(
        kSocket, 0, &detail); // [手順] - アドレス再利用の無効化を指定して cplat_socket_set_reuse_address() を呼び出す。
    int actual_ret_broadcast = cplat_socket_set_broadcast(
        kSocket, 0, &detail); // [手順] - ブロードキャストの無効化を指定して cplat_socket_set_broadcast() を呼び出す。
    int actual_ret_broadcast_enabled = cplat_socket_set_broadcast(
        kSocket, 1, &detail); // [手順] - ブロードキャストの有効化を指定して cplat_socket_set_broadcast() を呼び出す。
    int actual_ret_interface = cplat_socket_set_multicast_interface(
        kSocket, cplat_ipv4_addr_loopback(),
        &detail); // [手順] - マルチキャスト インターフェイスを指定して cplat_socket_set_multicast_interface() を呼び出す。
    int actual_ret_join = cplat_socket_join_multicast_group(
        kSocket, cplat_ipv4_addr_loopback(), CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - 参加するマルチキャスト グループを指定して cplat_socket_join_multicast_group() を呼び出す。
    int actual_ret_leave = cplat_socket_leave_multicast_group(
        kSocket, cplat_ipv4_addr_loopback(), CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - 離脱するマルチキャスト グループを指定して cplat_socket_leave_multicast_group() を呼び出す。

    // Assert
    // [確認_正常系] - アドレス再利用を有効にした cplat_socket_set_reuse_address() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reuse);
    // [確認_正常系] - アドレス再利用を無効にした cplat_socket_set_reuse_address() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reuse_disabled);
    // [確認_正常系] - ブロードキャストを無効にした cplat_socket_set_broadcast() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_broadcast);
    // [確認_正常系] - ブロードキャストを有効にした cplat_socket_set_broadcast() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_broadcast_enabled);
    // [確認_正常系] - cplat_socket_set_multicast_interface() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_interface);
    // [確認_正常系] - cplat_socket_join_multicast_group() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_join);
    // [確認_正常系] - cplat_socket_leave_multicast_group() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_leave);
}
// [サブ手順参照 名前=socketTest.TearDown]

// ソケット オプションの引数不正と OS 失敗が処理されることの確認
TEST_F(socketTest, socket_options_report_invalid_and_os_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、SOL_SOCKET、SO_REUSEADDR を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、errno に ENOPROTOOPT を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_REUSEADDR, _, _))
        .WillOnce(DoAll(Assign(&errno, ENOPROTOOPT), Return(-1)));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_MULTICAST_IF を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、errno に ENODEV を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_MULTICAST_IF, _, _))
        .WillOnce(DoAll(Assign(&errno, ENODEV), Return(-1)));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_ADD_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、errno に ENODEV を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, _, _))
        .WillOnce(DoAll(Assign(&errno, ENODEV), Return(-1)));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_DROP_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、errno に ENODEV を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_DROP_MEMBERSHIP, _, _))
        .WillOnce(DoAll(Assign(&errno, ENODEV), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、SOL_SOCKET、SO_REUSEADDR を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, SOL_SOCKET, SO_REUSEADDR, _, _))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_MULTICAST_IF を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_MULTICAST_IF, _, _))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_ADD_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_ADD_MEMBERSHIP, _, _))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_DROP_MEMBERSHIP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_DROP_MEMBERSHIP, _, _))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 4 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から 1 回目は WSAENOPROTOOPT、2 回目は WSAENETDOWN、3 回目は WSAENETDOWN、4 回目は WSAENETDOWN を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError)
        .WillOnce(Return(WSAENOPROTOOPT))
        .WillOnce(Return(WSAENETDOWN))
        .WillOnce(Return(WSAENETDOWN))
        .WillOnce(Return(WSAENETDOWN));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - setsockopt() から、Linux では errno にそれぞれの失敗要因を設定して -1、Windows では SOCKET_ERROR を返し、WSAGetLastError() からそれぞれの失敗要因を返す。

    // Act
    int actual_ret_reuse_invalid = cplat_socket_set_reuse_address(
        CPLAT_INVALID_SOCKET, 1,
        &detail); // [手順] - 無効なソケットとアドレス再利用の有効化を指定して cplat_socket_set_reuse_address() を呼び出す。
    int actual_ret_broadcast_invalid = cplat_socket_set_broadcast(
        CPLAT_INVALID_SOCKET, 1,
        &detail); // [手順] - 無効なソケットとブロードキャストの有効化を指定して cplat_socket_set_broadcast() を呼び出す。
    int actual_ret_interface_invalid = cplat_socket_set_multicast_interface(
        CPLAT_INVALID_SOCKET, CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - 無効なソケットとマルチキャスト インターフェイスを指定して cplat_socket_set_multicast_interface() を呼び出す。
    int actual_ret_join_invalid = cplat_socket_join_multicast_group(
        CPLAT_INVALID_SOCKET, cplat_ipv4_addr_loopback(), CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - 無効なソケットと参加するマルチキャスト グループを指定して cplat_socket_join_multicast_group() を呼び出す。
    int actual_ret_leave_invalid = cplat_socket_leave_multicast_group(
        CPLAT_INVALID_SOCKET, cplat_ipv4_addr_loopback(), CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - 無効なソケットと離脱するマルチキャスト グループを指定して cplat_socket_leave_multicast_group() を呼び出す。
    int actual_ret_failure = cplat_socket_set_reuse_address(
        kSocket, 1, &detail); // [手順] - オプション設定が失敗する状態で cplat_socket_set_reuse_address() を呼び出す。
    int actual_ret_interface_failure = cplat_socket_set_multicast_interface(
        kSocket, cplat_ipv4_addr_loopback(),
        &detail); // [手順] - インターフェイス設定が失敗する状態で cplat_socket_set_multicast_interface() を呼び出す。
    int actual_ret_join_failure = cplat_socket_join_multicast_group(
        kSocket, cplat_ipv4_addr_loopback(), CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - グループ参加が失敗する状態で cplat_socket_join_multicast_group() を呼び出す。
    int actual_ret_leave_failure = cplat_socket_leave_multicast_group(
        kSocket, cplat_ipv4_addr_loopback(), CPLAT_IPV4_ADDR_ANY,
        &detail); // [手順] - グループ離脱が失敗する状態で cplat_socket_leave_multicast_group() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_reuse_address() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_reuse_invalid);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_broadcast() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_broadcast_invalid);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_multicast_interface() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_interface_invalid);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_join_multicast_group() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_join_invalid);
    // [確認_異常系] - オプション設定失敗時の cplat_socket_set_reuse_address() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
    // [確認_異常系] - インターフェイス設定失敗時の cplat_socket_set_multicast_interface() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_interface_failure);
    // [確認_異常系] - グループ参加失敗時の cplat_socket_join_multicast_group() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_join_failure);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_leave_multicast_group() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_leave_invalid);
    // [確認_異常系] - グループ離脱失敗時の cplat_socket_leave_multicast_group() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_leave_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// IP_MULTICAST_TTL が UDP ソケットに指定した値を保持することの確認
TEST_F(socketTest, multicast_ttl_round_trips_on_real_udp_socket)
{
    // Arrange
#if defined(PLATFORM_WINDOWS)
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket sock = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)sock); // [状態確認] - sock が INVALID_SOCKET 以外であること。
#else
    const cplat_socket sock = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, sock); // [状態確認] - sock が CPLAT_INVALID_SOCKET 以外であること。
#endif
    const unsigned int values[] = {0U, 1U, 32U, CPLAT_SOCKET_MULTICAST_TTL_MAX};

    // Act / Assert
    for (const unsigned int ttl : values)
    {
        cplat_error detail = {};
        const int actual_ret = cplat_socket_set_multicast_ttl(sock, ttl, &detail);
        // [確認_正常系 回数=4] - cplat_socket_set_multicast_ttl() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, actual_ret);

#if defined(PLATFORM_WINDOWS)
        DWORD actual_ttl = 0U;
        int actual_len = (int)sizeof(actual_ttl);
        // [状態確認] - ::getsockopt() の戻り値が 0 であること。
        ASSERT_EQ(0, ::getsockopt((SOCKET)sock, IPPROTO_IP, IP_MULTICAST_TTL, (char *)&actual_ttl, &actual_len));
        // [確認_正常系 回数=4] - actual_ttl が ttl と一致すること。(設定した TTL を OS から読み戻せたことの確認)
        EXPECT_EQ((DWORD)ttl, actual_ttl);
        // [確認_正常系 回数=4] - actual_len が sizeof(actual_ttl) と一致すること。
        EXPECT_EQ((int)sizeof(actual_ttl), actual_len);
#else
        int actual_ttl = -1;
        socklen_t actual_len = (socklen_t)sizeof(actual_ttl);
        // [状態確認] - ::getsockopt() の戻り値が 0 であること。
        ASSERT_EQ(0, ::getsockopt((int)sock, IPPROTO_IP, IP_MULTICAST_TTL, &actual_ttl, &actual_len));
        // [確認_正常系 回数=4] - actual_ttl が ttl と一致すること。(設定した TTL を OS から読み戻せたことの確認)
        EXPECT_EQ((int)ttl, actual_ttl);
        // [確認_正常系 回数=4] - actual_len が sizeof(actual_ttl) と一致すること。
        EXPECT_EQ((socklen_t)sizeof(actual_ttl), actual_len);
#endif
    }

#if defined(PLATFORM_WINDOWS)
    EXPECT_EQ(0, ::closesocket((SOCKET)sock)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
#else
    EXPECT_EQ(0, ::close((int)sock)); // [状態確認] - ::close() の戻り値が 0 であること。
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]

// IP_MULTICAST_TTL の範囲外と無効なソケットが OS 呼び出し前に拒否されることの確認
TEST_F(socketTest, multicast_ttl_rejects_out_of_range_and_invalid_socket)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - kSocket、IPPROTO_IP、IP_MULTICAST_TTL を指定した setsockopt() の呼び出しがないこと。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_MULTICAST_TTL, _, _)).Times(0);
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - kSocket、IPPROTO_IP、IP_MULTICAST_TTL を指定した setsockopt() の呼び出しがないこと。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_MULTICAST_TTL, _, _)).Times(0);
#endif /* PLATFORM_ */

    // Act
    const int actual_ret_256 = cplat_socket_set_multicast_ttl(kSocket, 256U, &detail);
    const int actual_ret_max = cplat_socket_set_multicast_ttl(kSocket, UINT_MAX, &detail);
    const int actual_ret_invalid_socket = cplat_socket_set_multicast_ttl(CPLAT_INVALID_SOCKET, 0U, &detail);

    // Assert
    // [確認_異常系] - 256 を指定した cplat_socket_set_multicast_ttl() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_256);
    // [確認_異常系] - detail.domain が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);
    // [確認_異常系] - detail.result が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, detail.result);
    EXPECT_EQ((unsigned long)EINVAL, detail.code); // [確認_異常系] - detail.code が EINVAL であること。
    // [確認_異常系] - UINT_MAX を指定した cplat_socket_set_multicast_ttl() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_max);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_multicast_ttl() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_socket);
}
// [サブ手順参照 名前=socketTest.TearDown]

// IP_MULTICAST_TTL の OS 失敗が結果コードと詳細エラーへ記録されることの確認
TEST_F(socketTest, multicast_ttl_reports_setsockopt_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_MULTICAST_TTL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、errno に ENOPROTOOPT を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, setsockopt(_, _, _, (int)kSocket, IPPROTO_IP, IP_MULTICAST_TTL, _, _))
        .WillOnce(DoAll(Assign(&errno, ENOPROTOOPT), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_IP、IP_MULTICAST_TTL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_IP, IP_MULTICAST_TTL, _, _))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENOPROTOOPT を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOPROTOOPT));
#endif /* PLATFORM_ */

    // Act
    const int actual_ret = cplat_socket_set_multicast_ttl(kSocket, 32U, &detail);

    // Assert
    // [確認_異常系] - cplat_socket_set_multicast_ttl() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN, (unsigned long)ENOPROTOOPT);
#elif defined(PLATFORM_WINDOWS)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, (unsigned long)WSAENOPROTOOPT);
#endif /* PLATFORM_ */
}
// [サブ手順参照 名前=socketTest.TearDown]

// 受け付けたソケットがブロッキングかつ未登録であることの確認
TEST_F(socketTest, accept_from_watched_listener_returns_blocking_unregistered_socket)
{
    // Arrange
#if defined(PLATFORM_WINDOWS)
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket listener = (cplat_socket)::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    const cplat_socket client = (cplat_socket)::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)listener); // [状態確認] - listener が INVALID_SOCKET 以外であること。
    ASSERT_NE(INVALID_SOCKET, (SOCKET)client);   // [状態確認] - client が INVALID_SOCKET 以外であること。
#else
    const cplat_socket listener = (cplat_socket)::socket(AF_INET, SOCK_STREAM, 0);
    const cplat_socket client = (cplat_socket)::socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, listener); // [状態確認] - listener が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, client);   // [状態確認] - client が CPLAT_INVALID_SOCKET 以外であること。
#endif
    sockaddr_in address = {};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address.sin_port = 0;
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - listener の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)listener, (const sockaddr *)&address, (int)sizeof(address)));
#else
    // [状態確認] - listener の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)listener, (const sockaddr *)&address, (socklen_t)sizeof(address)));
#endif
#if defined(PLATFORM_WINDOWS)
    ASSERT_EQ(0, ::listen((SOCKET)listener, 1)); // [状態確認] - listener の ::listen() の戻り値が 0 であること。
#else
    ASSERT_EQ(0, ::listen((int)listener, 1)); // [状態確認] - listener の ::listen() の戻り値が 0 であること。
#endif
#if defined(PLATFORM_WINDOWS)
    int address_len = (int)sizeof(address);
    // [状態確認] - listener の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)listener, (sockaddr *)&address, &address_len));
#else
    socklen_t address_len = (socklen_t)sizeof(address);
    // [状態確認] - listener の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)listener, (sockaddr *)&address, &address_len));
#endif
    cplat_socket_watch *listener_watch = nullptr;
    cplat_socket_watch *accepted_watch = nullptr;
    cplat_error detail = {};
    // [状態] - listener を watch に登録する。
    // [状態確認] - listener を指定した cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(listener, &listener_watch, &detail));
    cplat_socket no_connection = (cplat_socket)7;

    // Pre-Assert

    // Act
    const int no_connection_result = cplat_socket_accept(listener, nullptr, &no_connection, &detail);
    // [手順] - 接続要求のない listener を指定して cplat_socket_accept() を呼び出す。

    // Assert
    // [確認_異常系] - 接続要求のない listener を指定した cplat_socket_accept() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, no_connection_result);
    // [確認_異常系] - no_connection が CPLAT_INVALID_SOCKET であること。(接続要求のないときに出力を無効にすることの確認)
    EXPECT_EQ(CPLAT_INVALID_SOCKET, no_connection);
    // [確認_異常系] - cplat_error_get_cause() の戻り値が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&detail));

    // Arrange_2
#if defined(PLATFORM_WINDOWS)
    // [状態] - client を listener へ接続する。
    // [状態確認] - client の ::connect() の戻り値が 0 であること。
    ASSERT_EQ(0, ::connect((SOCKET)client, (const sockaddr *)&address, (int)sizeof(address)));
#else
    // [状態] - client を listener へ接続する。
    // [状態確認] - client の ::connect() の戻り値が 0 であること。
    ASSERT_EQ(0, ::connect((int)client, (const sockaddr *)&address, (socklen_t)sizeof(address)));
#endif
    cplat_socket_watch *watches[] = {listener_watch};
    unsigned char ready[] = {0U};
    // [状態] - listener_watch が読み取り可能になるまで待機する。
    // [状態確認] - cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_wait_readable_multi(
                            watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready, &detail));
    ASSERT_EQ(1U, ready[0]); // [状態確認] - ready[0] が 1 であること。

    // Pre-Assert_2
#if defined(PLATFORM_WINDOWS)
    {
        testing::InSequence accept_normalization_sequence;
        EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, _, (WSAEVENT) nullptr, 0))
            .WillOnce(
                [](const char *file, const int line, const char *func, SOCKET accepted, WSAEVENT event,
                   const long network_events)
                {
                    EXPECT_EQ(nullptr, event);
                    // [Pre-Assert確認_正常系] - event が nullptr であること。
                    EXPECT_EQ(0L, network_events);
                    // [Pre-Assert確認_正常系] - network_events が 0 であること。
                    return delegate_real_WSAEventSelect(file, line, func, accepted, event, network_events);
                });
        // [Pre-Assert確認_正常系] - WSAEventSelect() が nullptr、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAEventSelect() から、渡された引数を確かめて WinSock の処理へ委譲する。
        EXPECT_CALL(mock_winsock_, ioctlsocket(_, _, _, _, FIONBIO, _))
            .WillOnce(
                [](const char *file, const int line, const char *func, SOCKET accepted, const long command,
                   u_long *nonblocking)
                {
                    EXPECT_EQ(FIONBIO, command);
                    // [Pre-Assert確認_正常系] - command が FIONBIO と一致すること。
                    EXPECT_NE(nullptr, nonblocking);
                    // [Pre-Assert確認_正常系] - nonblocking が nullptr 以外であること。
                    if (nonblocking == nullptr)
                    {
                        return SOCKET_ERROR;
                    }
                    EXPECT_EQ(0UL, *nonblocking);
                    // [Pre-Assert確認_正常系] - *nonblocking が 0 であること。
                    return delegate_real_ioctlsocket(file, line, func, accepted, command, nonblocking);
                });
        // [Pre-Assert確認_正常系] - ioctlsocket() が FIONBIO を指定して、WSAEventSelect() の後に 1 回呼び出されること。
        // [Pre-Assert手順] - ioctlsocket() から、渡された引数を確かめて WinSock の処理へ委譲する。
    }
#endif

    // Act_2
    // 受け付けに成功し、受信データが来るまで cplat_socket_recv() が戻らないことを確認します。
    cplat_socket accepted = CPLAT_INVALID_SOCKET;
    // [手順] - 接続要求のある listener を指定して cplat_socket_accept() を呼び出す。
    // [確認_正常系] - 接続要求のある listener を指定した cplat_socket_accept() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_accept(listener, nullptr, &accepted, &detail));

    // Assert_2
    ASSERT_NE(CPLAT_INVALID_SOCKET, accepted); // [確認_正常系] - accepted が CPLAT_INVALID_SOCKET 以外であること。
#if defined(PLATFORM_WINDOWS)
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_winsock_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
#endif
#if defined(PLATFORM_LINUX)
    const int accepted_flags = ::fcntl((int)accepted, F_GETFL);
    ASSERT_GE(accepted_flags, 0); // [確認_正常系] - accepted_flags が 0 以上であること。
    // [確認_正常系] - accepted_flags & O_NONBLOCK が 0 であること。(受け付けたソケットがブロッキングであることの確認)
    EXPECT_EQ(0, accepted_flags & O_NONBLOCK);
#endif

    // Act_3
    std::atomic<bool> receive_finished{false};
    std::atomic<int> receive_result{CPLAT_ERR_UNKNOWN};
    std::atomic<size_t> receive_count{0U};
    char receive_buffer = 0;
    std::thread receiver(
        [&]()
        {
            size_t count = 0U;
            receive_result.store(cplat_socket_recv(accepted, &receive_buffer, sizeof(receive_buffer), &count, nullptr),
                                 std::memory_order_release);
            receive_count.store(count, std::memory_order_release);
            receive_finished.store(true, std::memory_order_release);
        });
    std::this_thread::sleep_for(std::chrono::milliseconds(120));

    // Assert_3
    // [確認_正常系] - receive_finished が false であること。(受信データが来るまで cplat_socket_recv() が戻らないことの確認)
    EXPECT_FALSE(receive_finished.load(std::memory_order_acquire));

    // Act_4
    const char payload = 'W';
    bool client_is_open = true;
#if defined(PLATFORM_WINDOWS)
    const int sent_count = ::send((SOCKET)client, &payload, 1, 0);
#else
    const ssize_t sent_count = ::send((int)client, &payload, 1, 0);
#endif
    if (sent_count != 1)
    {
        /* 送信失敗でも相手のソケットを閉じて、ブロッキング受信スレッドを戻します。 */
#if defined(PLATFORM_WINDOWS)
        (void)::closesocket((SOCKET)client);
#else
        (void)::close((int)client);
#endif
        client_is_open = false;
    }
    receiver.join();

    // Assert_4
    EXPECT_EQ(1, sent_count); // [確認_正常系] - sent_count が 1 であること。
    // [確認_正常系] - receive_finished が true であること。
    EXPECT_TRUE(receive_finished.load(std::memory_order_acquire));
    // [確認_正常系] - receive_result が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, receive_result.load(std::memory_order_acquire));
    EXPECT_EQ(1U, receive_count.load(std::memory_order_acquire)); // [確認_正常系] - receive_count が 1 であること。
    EXPECT_EQ(payload, receive_buffer); // [確認_正常系] - receive_buffer が payload と一致すること。
    // [確認_正常系] - accepted を指定した cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。(listener の watch 登録中に受け付けたソケットが別の watch に登録できることの確認)
    EXPECT_EQ(CPLAT_OK, cplat_socket_watch_attach(accepted, &accepted_watch, &detail));

    // Act_5
    cplat_socket_watch *client_watch = nullptr;
    // [手順] - client を指定して cplat_socket_watch_attach() を呼び出す。
    // [状態確認] - client を指定した cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(client, &client_watch, &detail));
    const char frame[] = "frame";
    constexpr size_t kReceivedFrameSize = sizeof(frame) - 1U;
    char received_frame[kReceivedFrameSize] = {};
    size_t sent_frame_len = 0U;
    size_t received_frame_len = 0U;
    // [手順] - "frame" を指定して cplat_socket_watch_send_all() を呼び出す。
    // [確認_正常系] - cplat_socket_watch_send_all() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_socket_watch_send_all(client_watch, frame, sizeof(frame) - 1U, nullptr,
                                          cplat_test_timespan_from_milliseconds(10000), &sent_frame_len, &detail));

    // Assert_5
    // [確認_正常系] - sent_frame_len が sizeof(frame) - 1 と一致すること。
    EXPECT_EQ(sizeof(frame) - 1U, sent_frame_len);

    // Act_6
    // [手順] - accepted_watch を指定して cplat_socket_watch_recv_all() を呼び出す。
    // [確認_正常系] - cplat_socket_watch_recv_all() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_socket_watch_recv_all(accepted_watch, received_frame, sizeof(received_frame), nullptr,
                                          cplat_test_timespan_from_milliseconds(10000), &received_frame_len, &detail));

    // Assert_6
    // [確認_正常系] - received_frame_len が sizeof(received_frame) と一致すること。
    EXPECT_EQ(sizeof(received_frame), received_frame_len);
    // [確認_正常系] - std::memcmp() の戻り値が 0 であること。(送信した "frame" と受信した内容が一致することの確認)
    EXPECT_EQ(0, std::memcmp(frame, received_frame, sizeof(received_frame)));

    // Cleanup
    cplat_socket_watch_detach(client_watch);
    cplat_socket_watch_detach(accepted_watch);
    cplat_socket_watch_detach(listener_watch);
#if defined(PLATFORM_WINDOWS)
    EXPECT_EQ(0, ::closesocket((SOCKET)accepted)); // [状態確認] - accepted の ::closesocket() の戻り値が 0 であること。
    if (client_is_open)
    {
        EXPECT_EQ(0, ::closesocket((SOCKET)client)); // [状態確認] - client の ::closesocket() の戻り値が 0 であること。
    }
    EXPECT_EQ(0, ::closesocket((SOCKET)listener)); // [状態確認] - listener の ::closesocket() の戻り値が 0 であること。
#else
    EXPECT_EQ(0, ::close((int)accepted)); // [状態確認] - accepted の ::close() の戻り値が 0 であること。
    if (client_is_open)
    {
        EXPECT_EQ(0, ::close((int)client)); // [状態確認] - client の ::close() の戻り値が 0 であること。
    }
    EXPECT_EQ(0, ::close((int)listener)); // [状態確認] - listener の ::close() の戻り値が 0 であること。
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_WINDOWS)
// 受け付けたソケットの正規化失敗時に破棄して失敗を返すことの確認
TEST_F(socketTest, accept_closes_socket_when_normalization_fails)
{
    // Arrange
    cplat_socket accepted = (cplat_socket)7;
    cplat_error detail = {};

    // Pre-Assert
    // WSAEventSelect による登録解除が失敗した場合を検証する。
    {
        testing::InSequence sequence;
        // [Pre-Assert確認_異常系] - accept() が kSocket を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - accept() から 41 を返す。
        EXPECT_CALL(mock_winsock_, accept(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return((SOCKET)41));
        // [Pre-Assert確認_異常系] - WSAEventSelect() が 41、nullptr、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAEventSelect() から SOCKET_ERROR を返す。
        EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)41, (WSAEVENT) nullptr, 0))
            .WillOnce(Return(SOCKET_ERROR));
        // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
        // [Pre-Assert手順] - WSAGetLastError() から WSAEINVAL を返す。
        EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEINVAL));
        // [Pre-Assert確認_異常系] - closesocket() が 41 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - closesocket() から 0 を返す。
        EXPECT_CALL(mock_winsock_, closesocket(_, _, _, (SOCKET)41)).WillOnce(Return(0));
    }

    // Act
    const int event_select_result = cplat_socket_accept(kSocket, nullptr, &accepted, &detail);
    // [手順] - 登録解除が失敗する状態で cplat_socket_accept() を呼び出す。

    // Assert
    // [確認_異常系] - 登録解除が失敗した cplat_socket_accept() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, event_select_result);
    // [確認_異常系] - 登録解除が失敗した場合の accepted が CPLAT_INVALID_SOCKET であること。(失敗時に受け付けたソケットを閉じて出力を無効にすることの確認)
    EXPECT_EQ(CPLAT_INVALID_SOCKET, accepted);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_INVALID_ARGUMENT, (unsigned long)WSAEINVAL);

    // [確認_異常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_winsock_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Arrange_2
    accepted = (cplat_socket)7;

    // Pre-Assert_2
    // FIONBIO によるブロッキング化が失敗した場合を検証する。
    {
        testing::InSequence sequence;
        // [Pre-Assert確認_異常系] - accept() が kSocket を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - accept() から 42 を返す。
        EXPECT_CALL(mock_winsock_, accept(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return((SOCKET)42));
        // [Pre-Assert確認_異常系] - WSAEventSelect() が 42、nullptr、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
        EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)42, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));
        EXPECT_CALL(mock_winsock_, ioctlsocket(_, _, _, (SOCKET)42, FIONBIO, _))
            .WillOnce(
                [](const char *, const int, const char *, SOCKET, const long command, u_long *nonblocking)
                {
                    EXPECT_EQ(FIONBIO, command);
                    // [Pre-Assert確認_異常系] - command が FIONBIO と一致すること。
                    EXPECT_NE(nullptr, nonblocking);
                    // [Pre-Assert確認_異常系] - nonblocking が nullptr 以外であること。
                    if (nonblocking == nullptr)
                    {
                        return SOCKET_ERROR;
                    }
                    EXPECT_EQ(0UL, *nonblocking);
                    // [Pre-Assert確認_異常系] - *nonblocking が 0 であること。
                    return SOCKET_ERROR;
                });
        // [Pre-Assert確認_異常系] - ioctlsocket() が 42、FIONBIO を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - ioctlsocket() から SOCKET_ERROR を返す。
        // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
        // [Pre-Assert手順] - WSAGetLastError() から WSAEACCES を返す。
        EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEACCES));
        // [Pre-Assert確認_異常系] - closesocket() が 42 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - closesocket() から 0 を返す。
        EXPECT_CALL(mock_winsock_, closesocket(_, _, _, (SOCKET)42)).WillOnce(Return(0));
    }

    // Act_2
    const int ioctl_result = cplat_socket_accept(kSocket, nullptr, &accepted, &detail);
    // [手順] - ブロッキング化が失敗する状態で cplat_socket_accept() を呼び出す。

    // Assert_2
    // [確認_異常系] - ブロッキング化が失敗した cplat_socket_accept() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, ioctl_result);
    // [確認_異常系] - ブロッキング化が失敗した場合の accepted が CPLAT_INVALID_SOCKET であること。(失敗時に受け付けたソケットを閉じて出力を無効にすることの確認)
    EXPECT_EQ(CPLAT_INVALID_SOCKET, accepted);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_PERMISSION_DENIED, (unsigned long)WSAEACCES);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// TCP_NODELAY の有効化、0 以外の 1 への正規化、無効化、detail_out の nullptr、引数不正、OS 失敗が処理されることの確認
TEST_F(socketTest, socket_set_nodelay_reports_enable_disable_and_failure)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    /* 値 1 の成功 2 回の後に値 0、その後に値 1 の失敗が来る。後勝ちだと失敗期待が先の成功を取る。 */
    testing::InSequence sequence;
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_TCP、TCP_NODELAY、指す先が 1 であるポインター、sizeof(int) と等しい長さを指定して 2 回呼び出されること。(enable の 1 と -7 が TCP_NODELAY の 1 になることの確認)
    // [Pre-Assert手順] - setsockopt() から、1 回目は 0、2 回目は 0 を返す。
    EXPECT_CALL(mock_sys_socket_,
                setsockopt(_, _, _, (int)kSocket, IPPROTO_TCP, TCP_NODELAY, TcpNodelayValue(1), (socklen_t)sizeof(int)))
        .WillOnce(Return(0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_TCP、TCP_NODELAY、指す先が 0 であるポインター、sizeof(int) と等しい長さを指定して 1 回呼び出されること。(enable の 0 が TCP_NODELAY の 0 になることの確認)
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_sys_socket_,
                setsockopt(_, _, _, (int)kSocket, IPPROTO_TCP, TCP_NODELAY, TcpNodelayValue(0), (socklen_t)sizeof(int)))
        .WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_TCP、TCP_NODELAY、指す先が 1 であるポインター、sizeof(int) と等しい長さを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から、errno に ENOPROTOOPT を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_,
                setsockopt(_, _, _, (int)kSocket, IPPROTO_TCP, TCP_NODELAY, TcpNodelayValue(1), (socklen_t)sizeof(int)))
        .WillOnce(DoAll(Assign(&errno, ENOPROTOOPT), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_TCP、TCP_NODELAY、指す先が 1 であるポインター、sizeof(int) と等しい長さを指定して 2 回呼び出されること。(enable の 1 と -7 が TCP_NODELAY の 1 になることの確認)
    // [Pre-Assert手順] - setsockopt() から、1 回目は 0、2 回目は 0 を返す。
    EXPECT_CALL(mock_winsock_,
                setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_TCP, TCP_NODELAY, TcpNodelayValue(1), (int)sizeof(int)))
        .WillOnce(Return(0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setsockopt() が kSocket、IPPROTO_TCP、TCP_NODELAY、指す先が 0 であるポインター、sizeof(int) と等しい長さを指定して 1 回呼び出されること。(enable の 0 が TCP_NODELAY の 0 になることの確認)
    // [Pre-Assert手順] - setsockopt() から 0 を返す。
    EXPECT_CALL(mock_winsock_,
                setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_TCP, TCP_NODELAY, TcpNodelayValue(0), (int)sizeof(int)))
        .WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - setsockopt() が kSocket、IPPROTO_TCP、TCP_NODELAY、指す先が 1 であるポインター、sizeof(int) と等しい長さを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setsockopt() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_,
                setsockopt(_, _, _, (SOCKET)kSocket, IPPROTO_TCP, TCP_NODELAY, TcpNodelayValue(1), (int)sizeof(int)))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENOPROTOOPT を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOPROTOOPT));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - 有効化の setsockopt() は成功を表す 0 を返す。失敗時は Linux では errno に ENOPROTOOPT を設定して -1、Windows では SOCKET_ERROR を返し、WSAGetLastError() から WSAENOPROTOOPT を返す。

    // Act
    int actual_ret_invalid = cplat_socket_set_nodelay(
        CPLAT_INVALID_SOCKET, 1,
        &detail); // [手順] - 無効なソケットと TCP_NODELAY の有効化を指定して cplat_socket_set_nodelay() を呼び出す。
    int actual_ret_enable = cplat_socket_set_nodelay(
        kSocket, 1, &detail); // [手順] - enable に 1 を指定して cplat_socket_set_nodelay() を呼び出す。
    int actual_ret_nonzero = cplat_socket_set_nodelay(
        kSocket, -7,
        nullptr); // [手順] - enable に -7、detail_out に nullptr を指定して cplat_socket_set_nodelay() を呼び出す。
    int actual_ret_disable = cplat_socket_set_nodelay(
        kSocket, 0, &detail); // [手順] - enable に 0 を指定して cplat_socket_set_nodelay() を呼び出す。
    int actual_ret_failure = cplat_socket_set_nodelay(
        kSocket, 1, &detail); // [手順] - TCP_NODELAY の設定が失敗する状態で cplat_socket_set_nodelay() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_set_nodelay() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid);
    // [確認_正常系] - enable に 1 を指定した cplat_socket_set_nodelay() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_enable);
    // [確認_正常系] - enable に -7、detail_out に nullptr を指定した cplat_socket_set_nodelay() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_nonzero);
    // [確認_正常系] - enable に 0 を指定した cplat_socket_set_nodelay() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_disable);
    // [確認_異常系] - TCP_NODELAY の設定失敗時の cplat_socket_set_nodelay() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 送受信の引数不正、成功、失敗が処理されることの確認
TEST_F(socketTest, send_and_recv_report_results)
{
    // Arrange
    char buffer[4] = {};
    size_t sent = 99U;
    size_t received = 99U;
    size_t sent_failure = 99U;
    size_t received_failure = 99U;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - send() が kSocket、4U、MSG_NOSIGNAL を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から、1 回目は 3、2 回目は errno に EPIPE を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL))
        .WillOnce(Return((ssize_t)3))
        .WillOnce(DoAll(Assign(&errno, EPIPE), Return((ssize_t)-1)));
    // [Pre-Assert確認_正常系] - recv() が kSocket、4U、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - recv() から、1 回目は 2、2 回目は errno に ECONNRESET を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 4U, 0))
        .WillOnce(Return((ssize_t)2))
        .WillOnce(DoAll(Assign(&errno, ECONNRESET), Return((ssize_t)-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - send() が kSocket、4、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から 1 回目は 3、2 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 4, 0))
        .WillOnce(Return(3))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - recv() が kSocket、4、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - recv() から 1 回目は 2、2 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 4, 0))
        .WillOnce(Return(2))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 2 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から 1 回目は WSAECONNRESET、2 回目は WSAECONNRESET を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAECONNRESET)).WillOnce(Return(WSAECONNRESET));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - send() から 1 回目は送信バイト数 3、2 回目は失敗を返し、recv() から 1 回目は受信バイト数 2、2 回目は失敗を返し、それぞれ errno または WSAGetLastError() で失敗要因を通知する。

    // Act
    int actual_ret_invalid_send =
        cplat_socket_send(CPLAT_INVALID_SOCKET, buffer, sizeof(buffer), &sent,
                          &detail); // [手順] - 無効なソケットを指定して cplat_socket_send() を呼び出す。
    int actual_ret_invalid_send_buffer =
        cplat_socket_send(kSocket, nullptr, sizeof(buffer), &sent,
                          &detail); // [手順] - 送信バッファーに nullptr を指定して cplat_socket_send() を呼び出す。
    int actual_ret_invalid_send_output =
        cplat_socket_send(kSocket, buffer, sizeof(buffer), nullptr,
                          &detail); // [手順] - 送信バイト数出力先に nullptr を指定して cplat_socket_send() を呼び出す。
    int actual_ret_invalid_send_length =
        cplat_socket_send(kSocket, buffer, CPLAT_SOCKET_MAX_TRANSFER + (size_t)1U, &sent,
                          &detail); // [手順] - 最大転送量を超える送信長を指定して cplat_socket_send() を呼び出す。
    int actual_ret_invalid_recv_socket =
        cplat_socket_recv(CPLAT_INVALID_SOCKET, buffer, sizeof(buffer), &received,
                          &detail); // [手順] - 無効なソケットを指定して cplat_socket_recv() を呼び出す。
    int actual_ret_invalid_recv =
        cplat_socket_recv(kSocket, nullptr, sizeof(buffer), &received,
                          &detail); // [手順] - 受信バッファーに nullptr を指定して cplat_socket_recv() を呼び出す。
    int actual_ret_invalid_recv_output =
        cplat_socket_recv(kSocket, buffer, sizeof(buffer), nullptr,
                          &detail); // [手順] - 受信バイト数出力先に nullptr を指定して cplat_socket_recv() を呼び出す。
    int actual_ret_invalid_recv_length =
        cplat_socket_recv(kSocket, buffer, CPLAT_SOCKET_MAX_TRANSFER + (size_t)1U, &received,
                          &detail); // [手順] - 最大転送量を超える受信長を指定して cplat_socket_recv() を呼び出す。
    int actual_ret_send = cplat_socket_send(kSocket, buffer, sizeof(buffer), &sent,
                                            &detail); // [手順] - 送信が成功する状態で cplat_socket_send() を呼び出す。
    int actual_ret_recv = cplat_socket_recv(kSocket, buffer, sizeof(buffer), &received,
                                            &detail); // [手順] - 受信が成功する状態で cplat_socket_recv() を呼び出す。
    int actual_ret_send_failure =
        cplat_socket_send(kSocket, buffer, sizeof(buffer), &sent_failure,
                          &detail); // [手順] - 送信が失敗する状態で cplat_socket_send() を呼び出す。
    int actual_ret_recv_failure =
        cplat_socket_recv(kSocket, buffer, sizeof(buffer), &received_failure,
                          &detail); // [手順] - 受信が失敗する状態で cplat_socket_recv() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_send() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_send);
    // [確認_異常系] - nullptr の送信バッファーを指定した cplat_socket_send() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_send_buffer);
    // [確認_異常系] - nullptr の送信バイト数出力先を指定した cplat_socket_send() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_send_output);
    // [確認_異常系] - 最大転送量を超える長さを指定した cplat_socket_send() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_send_length);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_recv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_recv_socket);
    // [確認_異常系] - nullptr の受信バッファーを指定した cplat_socket_recv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_recv);
    // [確認_異常系] - nullptr の受信バイト数出力先を指定した cplat_socket_recv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_recv_output);
    // [確認_異常系] - 最大転送量を超える長さを指定した cplat_socket_recv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_recv_length);
    // [確認_正常系] - 送信を注入した cplat_socket_send() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_send);
    // [確認_正常系] - 受信を注入した cplat_socket_recv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv);
    // [確認_正常系] - sent が 3 であること。(下位の send() が返した送信バイト数であることの確認)
    EXPECT_EQ((size_t)3, sent);
    // [確認_正常系] - received が 2 であること。(下位の recv() が返した受信バイト数であることの確認)
    EXPECT_EQ((size_t)2, received);
    // [確認_異常系] - 送信失敗を注入した cplat_socket_send() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_send_failure);
    // [確認_異常系] - 受信失敗を注入した cplat_socket_recv() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_recv_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// sendto と recvfrom がエンドポイントを変換して送受信することの確認
TEST_F(socketTest, datagram_operations_succeed)
{
    // Arrange
    char buffer[4] = {};
    size_t transferred = 0U;
    cplat_ipv4_endpoint peer = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - sendto() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から 4 を返す。
    EXPECT_CALL(mock_sys_socket_, sendto(_, _, _, (int)kSocket, _, 4U, 0, _, _)).WillOnce(Return((ssize_t)4));
    // [Pre-Assert確認_正常系] - recvfrom() が kSocket、4U、0 を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - recvfrom() から、address の IPv4 アドレスに cplat_ipv4_addr_loopback()、ポートに kEndpoint.port を設定して 2 を返す。
    EXPECT_CALL(mock_sys_socket_, recvfrom(_, _, _, (int)kSocket, _, 4U, 0, _, _))
        .WillRepeatedly(
            [](const char *, const int, const char *, int, void *, size_t, int, struct sockaddr *address, socklen_t *)
            {
                struct sockaddr_in *native = reinterpret_cast<struct sockaddr_in *>(address);
                native->sin_addr.s_addr = cplat_ipv4_addr_loopback();
                native->sin_port = kEndpoint.port;
                return (ssize_t)2;
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - sendto() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から 4 を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 4, 0, _, _)).WillOnce(Return(4));
    // [Pre-Assert確認_正常系] - recvfrom() が kSocket、4、0 を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - recvfrom() から、address の IPv4 アドレスに cplat_ipv4_addr_loopback()、ポートに kEndpoint.port を設定して 2 を返す。
    EXPECT_CALL(mock_winsock_, recvfrom(_, _, _, (SOCKET)kSocket, _, 4, 0, _, _))
        .WillRepeatedly(
            [](const char *, const int, const char *, SOCKET, char *, int, int, struct sockaddr *address, int *)
            {
                SOCKADDR_IN *native = reinterpret_cast<SOCKADDR_IN *>(address);
                native->sin_addr.S_un.S_addr = cplat_ipv4_addr_loopback();
                native->sin_port = kEndpoint.port;
                return 2;
            });
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - sendto() から送信バイト数 4 を返し、recvfrom() から、送信元のエンドポイントを出力引数に設定して受信バイト数 2 を返す。

    // Act
    int actual_ret_send =
        cplat_socket_sendto(kSocket, buffer, sizeof(buffer), &kEndpoint, &transferred,
                            nullptr); // [手順] - 送信するデータグラムを指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_recv =
        cplat_socket_recvfrom(kSocket, buffer, sizeof(buffer), &peer, &transferred,
                              nullptr); // [手順] - データグラムを受信する状態で cplat_socket_recvfrom() を呼び出す。
    int actual_ret_recv_without_peer = cplat_socket_recvfrom(
        kSocket, buffer, sizeof(buffer), nullptr, &transferred,
        nullptr); // [手順] - 接続元エンドポイントの出力先に nullptr を指定して cplat_socket_recvfrom() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_send); // [確認_正常系] - cplat_socket_sendto() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv); // [確認_正常系] - cplat_socket_recvfrom() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 接続元エンドポイントを要求しない cplat_socket_recvfrom() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv_without_peer);
    // [確認_正常系] - transferred が 2 であること。(最後の recvfrom() が返した受信バイト数であることの確認)
    EXPECT_EQ((size_t)2, transferred);
    // [確認_正常系] - peer.address が kEndpoint.address と一致すること。(受信した接続元アドレスであることの確認)
    EXPECT_EQ(kEndpoint.address, peer.address);
    // [確認_正常系] - peer.port が kEndpoint.port と一致すること。(受信した接続元ポートであることの確認)
    EXPECT_EQ(kEndpoint.port, peer.port);
}
// [サブ手順参照 名前=socketTest.TearDown]

// sendto と recvfrom の引数不正および OS 失敗が処理されることの確認
TEST_F(socketTest, datagram_operations_report_invalid_and_os_failure)
{
    // Arrange
    char buffer[4] = {};
    size_t transferred = 0U;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - sendto() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から、errno に ENETUNREACH を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, sendto(_, _, _, (int)kSocket, _, 4U, 0, _, _))
        .WillOnce(DoAll(Assign(&errno, ENETUNREACH), Return((ssize_t)-1)));
    // [Pre-Assert確認_異常系] - recvfrom() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recvfrom() から、errno に ECONNREFUSED を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, recvfrom(_, _, _, (int)kSocket, _, 4U, 0, _, _))
        .WillOnce(DoAll(Assign(&errno, ECONNREFUSED), Return((ssize_t)-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - sendto() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 4, 0, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - recvfrom() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recvfrom() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, recvfrom(_, _, _, (SOCKET)kSocket, _, 4, 0, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 2 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から 1 回目は WSAENETUNREACH、2 回目は WSAECONNREFUSED を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENETUNREACH)).WillOnce(Return(WSAECONNREFUSED));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - sendto() から、Linux では errno に ENETUNREACH を設定して -1、Windows では SOCKET_ERROR を返し、recvfrom() からも失敗を返し、それぞれ errno または WSAGetLastError() で失敗要因を通知する。

    // Act
    int actual_ret_send_invalid_socket =
        cplat_socket_sendto(CPLAT_INVALID_SOCKET, buffer, sizeof(buffer), &kEndpoint, &transferred,
                            &detail); // [手順] - 無効なソケットを指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_send_invalid_buffer =
        cplat_socket_sendto(kSocket, nullptr, sizeof(buffer), &kEndpoint, &transferred,
                            &detail); // [手順] - 送信バッファーに nullptr を指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_send_invalid_output = cplat_socket_sendto(
        kSocket, buffer, sizeof(buffer), &kEndpoint, nullptr,
        &detail); // [手順] - 送信バイト数出力先に nullptr を指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_send_invalid_length =
        cplat_socket_sendto(kSocket, buffer, CPLAT_SOCKET_MAX_TRANSFER + (size_t)1U, &kEndpoint, &transferred,
                            &detail); // [手順] - 最大転送量を超える長さを指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_send_invalid =
        cplat_socket_sendto(kSocket, buffer, sizeof(buffer), nullptr, &transferred,
                            &detail); // [手順] - エンドポイントに nullptr を指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_recv_invalid_socket =
        cplat_socket_recvfrom(CPLAT_INVALID_SOCKET, buffer, sizeof(buffer), nullptr, &transferred,
                              &detail); // [手順] - 無効なソケットを指定して cplat_socket_recvfrom() を呼び出す。
    int actual_ret_recv_invalid_buffer = cplat_socket_recvfrom(
        kSocket, nullptr, sizeof(buffer), nullptr, &transferred,
        &detail); // [手順] - 受信バッファーに nullptr を指定して cplat_socket_recvfrom() を呼び出す。
    int actual_ret_recv_invalid_length = cplat_socket_recvfrom(
        kSocket, buffer, CPLAT_SOCKET_MAX_TRANSFER + (size_t)1U, nullptr, &transferred,
        &detail); // [手順] - 最大転送量を超える長さを指定して cplat_socket_recvfrom() を呼び出す。
    int actual_ret_recv_invalid = cplat_socket_recvfrom(
        kSocket, buffer, sizeof(buffer), nullptr, nullptr,
        &detail); // [手順] - 受信バイト数の出力先に nullptr を指定して cplat_socket_recvfrom() を呼び出す。
    int actual_ret_send_failure =
        cplat_socket_sendto(kSocket, buffer, sizeof(buffer), &kEndpoint, &transferred,
                            &detail); // [手順] - sendto() が失敗する状態で cplat_socket_sendto() を呼び出す。
    int actual_ret_recv_failure =
        cplat_socket_recvfrom(kSocket, buffer, sizeof(buffer), nullptr, &transferred,
                              &detail); // [手順] - recvfrom() が失敗する状態で cplat_socket_recvfrom() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_sendto() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_send_invalid_socket);
    // [確認_異常系] - nullptr の送信バッファーを指定した cplat_socket_sendto() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_send_invalid_buffer);
    // [確認_異常系] - nullptr の送信バイト数出力先を指定した cplat_socket_sendto() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_send_invalid_output);
    // [確認_異常系] - 最大転送量を超える長さを指定した cplat_socket_sendto() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_send_invalid_length);
    // [確認_異常系] - nullptr のエンドポイントを指定した cplat_socket_sendto() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_send_invalid);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_recvfrom() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_recv_invalid_socket);
    // [確認_異常系] - nullptr の受信バッファーを指定した cplat_socket_recvfrom() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_recv_invalid_buffer);
    // [確認_異常系] - 最大転送量を超える長さを指定した cplat_socket_recvfrom() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_recv_invalid_length);
    // [確認_異常系] - nullptr の出力先を指定した cplat_socket_recvfrom() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_recv_invalid);
    // [確認_異常系] - 失敗を注入した cplat_socket_sendto() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_send_failure);
    // [確認_異常系] - 失敗を注入した cplat_socket_recvfrom() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_recv_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// send_all の全送信、部分送信、ゼロ送信、失敗が処理されることの確認
TEST_F(socketTest, send_all_reports_results)
{
    // Arrange
    const char buffer[4] = {'a', 'b', 'c', 'd'};
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - send() が kSocket、4U、MSG_NOSIGNAL を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - send() から、1 回目は 4、2 回目は 2、3 回目は 0、4 回目は errno に EPIPE を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL))
        .WillOnce(Return((ssize_t)4))
        .WillOnce(Return((ssize_t)2))
        .WillOnce(Return((ssize_t)0))
        .WillOnce(DoAll(Assign(&errno, EPIPE), Return((ssize_t)-1)));
    // [Pre-Assert確認_正常系] - send() が kSocket、2U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 2 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 2U, MSG_NOSIGNAL)).WillOnce(Return((ssize_t)2));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - send() が kSocket、4、0 を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - send() から 1 回目は 4、2 回目は 2、3 回目は 0、4 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 4, 0))
        .WillOnce(Return(4))
        .WillOnce(Return(2))
        .WillOnce(Return(0))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - send() が kSocket、2、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 2 を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 2, 0)).WillOnce(Return(2));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAECONNRESET を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAECONNRESET));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - send() から、全量送信の 4、部分送信の 2、0 バイト送信の 0、失敗を表す -1 (Windows では SOCKET_ERROR) の順に返す。

    // Act
    int actual_ret_empty = cplat_socket_send_all(
        kSocket, buffer, 0U, &detail); // [手順] - 長さ 0 のデータを指定して cplat_socket_send_all() を呼び出す。
    int actual_ret_full =
        cplat_socket_send_all(kSocket, buffer, sizeof(buffer),
                              &detail); // [手順] - 全送信が成功する状態で cplat_socket_send_all() を呼び出す。
    int actual_ret_partial = cplat_socket_send_all(
        kSocket, buffer, sizeof(buffer), &detail); // [手順] - 部分送信になる状態で cplat_socket_send_all() を呼び出す。
    int actual_ret_zero =
        cplat_socket_send_all(kSocket, buffer, sizeof(buffer),
                              &detail); // [手順] - 0 バイト送信になる状態で cplat_socket_send_all() を呼び出す。
    int actual_ret_failure = cplat_socket_send_all(
        kSocket, buffer, sizeof(buffer), &detail); // [手順] - 送信が失敗する状態で cplat_socket_send_all() を呼び出す。
    int actual_ret_invalid =
        cplat_socket_send_all(CPLAT_INVALID_SOCKET, buffer, sizeof(buffer),
                              &detail); // [手順] - 無効なソケットを指定して cplat_socket_send_all() を呼び出す。
    int actual_ret_invalid_buffer = cplat_socket_send_all(
        kSocket, nullptr, sizeof(buffer),
        &detail); // [手順] - 送信バッファーに nullptr を指定して cplat_socket_send_all() を呼び出す。
    int actual_ret_invalid_length = cplat_socket_send_all(
        kSocket, buffer, CPLAT_SOCKET_MAX_TRANSFER + (size_t)1U,
        &detail); // [手順] - 最大転送量を超える送信長を指定して cplat_socket_send_all() を呼び出す。

    // Assert
    // [確認_正常系] - 長さ 0 を指定した cplat_socket_send_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_empty);
    // [確認_正常系] - 全量送信を注入した cplat_socket_send_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_full);
    // [確認_正常系] - 部分送信を注入した cplat_socket_send_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_partial);
    // [確認_異常系] - 0 バイト送信を注入した cplat_socket_send_all() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_zero);
    // [確認_異常系] - 送信失敗を注入した cplat_socket_send_all() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_send_all() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid);
    // [確認_異常系] - nullptr の送信バッファーを指定した cplat_socket_send_all() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_buffer);
    // [確認_異常系] - 最大転送量を超える長さを指定した cplat_socket_send_all() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_length);
}
// [サブ手順参照 名前=socketTest.TearDown]

// recv_all の全受信、部分受信、EOF、失敗が処理されることの確認
TEST_F(socketTest, recv_all_reports_results)
{
    // Arrange
    char buffer[4] = {};
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - recv() が kSocket、4U、0 を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - recv() から、1 回目は 4、2 回目は 2、3 回目は 0、4 回目は errno に ECONNRESET を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 4U, 0))
        .WillOnce(Return((ssize_t)4))
        .WillOnce(Return((ssize_t)2))
        .WillOnce(Return((ssize_t)0))
        .WillOnce(DoAll(Assign(&errno, ECONNRESET), Return((ssize_t)-1)));
    // [Pre-Assert確認_正常系] - recv() が kSocket、2U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 2 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 2U, 0)).WillOnce(Return((ssize_t)2));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - recv() が kSocket、4、0 を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - recv() から 1 回目は 4、2 回目は 2、3 回目は 0、4 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 4, 0))
        .WillOnce(Return(4))
        .WillOnce(Return(2))
        .WillOnce(Return(0))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - recv() が kSocket、2、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 2 を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 2, 0)).WillOnce(Return(2));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAECONNRESET を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAECONNRESET));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - recv() から、全量受信の 4、部分受信の 2、0 バイト受信の 0、失敗を表す -1 (Windows では SOCKET_ERROR) の順に返す。

    // Act
    int actual_ret_empty = cplat_socket_recv_all(
        kSocket, buffer, 0U, &detail); // [手順] - 長さ 0 のデータを指定して cplat_socket_recv_all() を呼び出す。
    int actual_ret_full =
        cplat_socket_recv_all(kSocket, buffer, sizeof(buffer),
                              &detail); // [手順] - 全受信が成功する状態で cplat_socket_recv_all() を呼び出す。
    int actual_ret_partial = cplat_socket_recv_all(
        kSocket, buffer, sizeof(buffer), &detail); // [手順] - 部分受信になる状態で cplat_socket_recv_all() を呼び出す。
    int actual_ret_eof = cplat_socket_recv_all(
        kSocket, buffer, sizeof(buffer), &detail); // [手順] - EOF が返される状態で cplat_socket_recv_all() を呼び出す。
    int actual_ret_failure = cplat_socket_recv_all(
        kSocket, buffer, sizeof(buffer), &detail); // [手順] - 受信が失敗する状態で cplat_socket_recv_all() を呼び出す。
    int actual_ret_invalid =
        cplat_socket_recv_all(CPLAT_INVALID_SOCKET, buffer, sizeof(buffer),
                              &detail); // [手順] - 無効なソケットを指定して cplat_socket_recv_all() を呼び出す。
    int actual_ret_invalid_buffer = cplat_socket_recv_all(
        kSocket, nullptr, sizeof(buffer),
        &detail); // [手順] - 受信バッファーに nullptr を指定して cplat_socket_recv_all() を呼び出す。
    int actual_ret_invalid_length = cplat_socket_recv_all(
        kSocket, buffer, CPLAT_SOCKET_MAX_TRANSFER + (size_t)1U,
        &detail); // [手順] - 最大転送量を超える受信長を指定して cplat_socket_recv_all() を呼び出す。

    // Assert
    // [確認_正常系] - 長さ 0 を指定した cplat_socket_recv_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_empty);
    // [確認_正常系] - 全量受信を注入した cplat_socket_recv_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_full);
    // [確認_正常系] - 部分受信を注入した cplat_socket_recv_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_partial);
    // [確認_異常系] - EOF を注入した cplat_socket_recv_all() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret_eof);
    // [確認_異常系] - 受信失敗を注入した cplat_socket_recv_all() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_recv_all() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid);
    // [確認_異常系] - nullptr の受信バッファーを指定した cplat_socket_recv_all() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_buffer);
    // [確認_異常系] - 最大転送量を超える長さを指定した cplat_socket_recv_all() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_length);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 下位 API が要求量を超える転送量を返した場合に、単発の送受信が異常を返し出力値を 0 のままにすることの確認
TEST_F(socketTest, send_and_recv_reject_transfer_exceeding_request)
{
    // Arrange
    unsigned char buffer[4] = {0U, 0U, 0U, 0U};
    cplat_ipv4_endpoint peer = {};
    size_t sent = 9U;
    size_t received = 9U;
    size_t sent_to = 9U;
    size_t received_from = 9U;
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - send() が kSocket、4U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 5 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL)).WillOnce(Return((ssize_t)5));
    // [Pre-Assert確認_異常系] - recv() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 5 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 4U, 0)).WillOnce(Return((ssize_t)5));
    // [Pre-Assert確認_異常系] - sendto() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から 5 を返す。
    EXPECT_CALL(mock_sys_socket_, sendto(_, _, _, (int)kSocket, _, 4U, 0, _, _)).WillOnce(Return((ssize_t)5));
    // [Pre-Assert確認_異常系] - recvfrom() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recvfrom() から 5 を返す。
    EXPECT_CALL(mock_sys_socket_, recvfrom(_, _, _, (int)kSocket, _, 4U, 0, _, _)).WillOnce(Return((ssize_t)5));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - send() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 5 を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 4, 0)).WillOnce(Return(5));
    // [Pre-Assert確認_異常系] - recv() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 5 を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 4, 0)).WillOnce(Return(5));
    // [Pre-Assert確認_異常系] - sendto() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から 5 を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 4, 0, _, _)).WillOnce(Return(5));
    // [Pre-Assert確認_異常系] - recvfrom() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recvfrom() から 5 を返す。
    EXPECT_CALL(mock_winsock_, recvfrom(_, _, _, (SOCKET)kSocket, _, 4, 0, _, _)).WillOnce(Return(5));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - send() から要求量を超える転送バイト数 5 を返し、recv()、sendto()、recvfrom() からも同じ値を返す。

    // Act
    int actual_ret_send =
        cplat_socket_send(kSocket, buffer, sizeof(buffer), &sent,
                          &detail); // [手順] - 送信長に 4 バイトを指定して cplat_socket_send() を呼び出す。
    int actual_ret_recv =
        cplat_socket_recv(kSocket, buffer, sizeof(buffer), &received,
                          &detail); // [手順] - 受信長に 4 バイトを指定して cplat_socket_recv() を呼び出す。
    int actual_ret_sendto = cplat_socket_sendto(
        kSocket, buffer, sizeof(buffer), &kEndpoint, &sent_to,
        &detail); // [手順] - 送信長に 4 バイトと送信先エンドポイントを指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_recvfrom =
        cplat_socket_recvfrom(kSocket, buffer, sizeof(buffer), &peer, &received_from,
                              &detail); // [手順] - 受信長に 4 バイトを指定して cplat_socket_recvfrom() を呼び出す。

    // Assert
    // [確認_異常系] - 要求量超過時の cplat_socket_send() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_send);
    EXPECT_EQ((size_t)0, sent); // [確認_異常系] - 要求量超過時の sent が 0 であること。
    // [確認_異常系] - 要求量超過時の cplat_socket_recv() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_recv);
    EXPECT_EQ((size_t)0, received); // [確認_異常系] - 要求量超過時の received が 0 であること。
    // [確認_異常系] - 要求量超過時の cplat_socket_sendto() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_sendto);
    EXPECT_EQ((size_t)0, sent_to); // [確認_異常系] - 要求量超過時の sent_to が 0 であること。
    // [確認_異常系] - 要求量超過時の cplat_socket_recvfrom() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_recvfrom);
    EXPECT_EQ((size_t)0, received_from); // [確認_異常系] - 要求量超過時の received_from が 0 であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 下位 API が残量を超える転送量を返した場合に、全量送受信が異常を返すことの確認
TEST_F(socketTest, send_all_and_recv_all_reject_transfer_exceeding_remaining)
{
    // Arrange
    unsigned char buffer[4] = {0U, 0U, 0U, 0U};
    cplat_error detail = {};

    // Pre-Assert
    // 下位の send / recv API が、4 バイトの要求ののち残量 2 バイトの要求で呼び出されること。
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - send() が kSocket、4U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 2 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL)).WillOnce(Return((ssize_t)2));
    // [Pre-Assert確認_異常系] - send() が kSocket、2U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 3 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 2U, MSG_NOSIGNAL)).WillOnce(Return((ssize_t)3));
    // [Pre-Assert確認_異常系] - recv() が kSocket、4U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 2 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 4U, 0)).WillOnce(Return((ssize_t)2));
    // [Pre-Assert確認_異常系] - recv() が kSocket、2U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 3 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 2U, 0)).WillOnce(Return((ssize_t)3));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - send() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 2 を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 4, 0)).WillOnce(Return(2));
    // [Pre-Assert確認_異常系] - send() が kSocket、2、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から 3 を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 2, 0)).WillOnce(Return(3));
    // [Pre-Assert確認_異常系] - recv() が kSocket、4、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 2 を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 4, 0)).WillOnce(Return(2));
    // [Pre-Assert確認_異常系] - recv() が kSocket、2、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 3 を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 2, 0)).WillOnce(Return(3));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - send() から 1 回目は転送バイト数 2、2 回目は残量を超える 3 を返し、recv() からも同じ順に返す。

    // Act
    int actual_ret_send_all = cplat_socket_send_all(
        kSocket, buffer, sizeof(buffer),
        &detail); // [手順] - 全量送信するデータに 4 バイトを指定して cplat_socket_send_all() を呼び出す。
    int actual_ret_recv_all = cplat_socket_recv_all(
        kSocket, buffer, sizeof(buffer),
        &detail); // [手順] - 全量受信する長さに 4 バイトを指定して cplat_socket_recv_all() を呼び出す。

    // Assert
    // [確認_異常系] - 残量超過時の cplat_socket_send_all() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_send_all);
    // [確認_異常系] - 残量超過時の cplat_socket_recv_all() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_recv_all);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 単一ソケット待機の引数不正、タイムアウト、準備完了、失敗が処理されることの確認
TEST_F(socketTest, wait_single_reports_results)
{
    // Arrange
    cplat_error detail = {};
    cplat_error timeout_detail = {};
    cplat_error not_ready_detail = {};

    // Pre-Assert
    // 下位の待機 API が 1 個のソケットとタイムアウト 0 を指定して呼び出されること。
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - poll() が 1、0 を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - poll() から、1 回目は 0、2 回目は fds->revents に 0 を設定して 1、3 回目は fds->revents に fds->events を設定して 1、4 回目は errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 0))
        .WillOnce(Return(0))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = 0;
                return 1;
            })
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = fds->events;
                return 1;
            })
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - WSAPoll() が 1、0 を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から、1 回目は 0、2 回目は fds->revents に 0 を設定して 1、3 回目は fds->revents に POLLWRNORM を設定して 1、4 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 1, 0))
        .WillOnce(Return(0))
        .WillOnce(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds->revents = 0;
                return 1;
            })
        .WillOnce(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds->revents = POLLWRNORM;
                return 1;
            })
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEBADF を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEBADF));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - poll() から 1 回目はタイムアウトの 0、2 回目と 3 回目は条件成立の 1、4 回目は失敗の -1 を返し、Windows では WSAPoll() から 0、1、1、SOCKET_ERROR の順に返す。

    // Act
    int actual_ret_invalid_socket = cplat_socket_wait_readable(
        CPLAT_INVALID_SOCKET, cplat_test_timespan_from_milliseconds(0),
        &detail); // [手順] - 無効なソケットを指定して cplat_socket_wait_readable() を呼び出す。
    int actual_ret_negative_timeout = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(-1),
        &detail); // [手順] - 負の待ち時間を指定して cplat_socket_wait_readable() を呼び出す。
    int actual_ret_timeout = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(0),
        &timeout_detail); // [手順] - 待機がタイムアウトする状態で cplat_socket_wait_readable() を呼び出す。
    int actual_ret_not_ready = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(0),
        &not_ready_detail); // [手順] - 待機イベントが一致しない状態で cplat_socket_wait_readable() を呼び出す。
    int actual_ret_ready =
        cplat_socket_wait_writable(kSocket, cplat_test_timespan_from_milliseconds(0),
                                   &detail); // [手順] - 書き込み可能な状態で cplat_socket_wait_writable() を呼び出す。
    int actual_ret_failure = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(0),
        &detail); // [手順] - 待機 API が失敗する状態で cplat_socket_wait_readable() を呼び出す。

    // Assert
    // [確認_異常系] - 無効なソケットを指定した cplat_socket_wait_readable() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_invalid_socket);
    // [確認_異常系] - 負の待ち時間を指定した cplat_socket_wait_readable() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_negative_timeout);
    // [確認_正常系] - タイムアウト時の cplat_socket_wait_readable() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_timeout);
    // [確認_正常系] - イベント不一致時の cplat_socket_wait_readable() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_not_ready);
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(timeout_detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_TIMEOUT,
                  static_cast<unsigned long>(ETIMEDOUT));
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(not_ready_detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_TIMEOUT,
                  static_cast<unsigned long>(ETIMEDOUT));
#elif defined(PLATFORM_WINDOWS)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(timeout_detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_TIMEOUT,
                  static_cast<unsigned long>(WSAETIMEDOUT));
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(not_ready_detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_TIMEOUT,
                  static_cast<unsigned long>(WSAETIMEDOUT));
#endif
    // [確認_正常系] - 準備完了時の cplat_socket_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_ready);
    // [確認_異常系] - 待機 API 失敗時の cplat_socket_wait_readable() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 複数ソケット待機の入力検証と全無効ソケット処理が行われることの確認
TEST_F(socketTest, wait_multi_rejects_invalid_and_waits_without_valid_socket)
{
    // Arrange
    const cplat_socket socks[1] = {CPLAT_INVALID_SOCKET};
    unsigned char ready[1] = {9U};
    cplat_error detail = {};
    cplat_error wait_detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // 有効なソケットがない場合に、空の poll() を同じ有限期限まで繰り返すこと。
    // Windows は WSAPoll() を呼ばずに期限まで休止するため、下位 API の期待は Linux だけで確認する。
    // [Pre-Assert確認_正常系] - poll() が nullptr、0 を指定して 1 回以上呼び出されること。(有効なソケットがなくても空の poll() で有限待機することの確認)
    // [Pre-Assert手順] - poll() から 0 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, nullptr, 0, _))
        .Times(testing::AtLeast(1))
        .WillRepeatedly(Invoke(
            [](const char *, const int, const char *, struct pollfd *, nfds_t, int timeout_ms)
            {
                EXPECT_GE(timeout_ms, 0);
                EXPECT_LE(timeout_ms, 5);
                return 0;
            }));
#endif

    // Act
    int actual_ret_null_socks = cplat_socket_wait_readable_multi(
        nullptr, 1U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - ソケット配列に nullptr を指定して cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_zero_count = cplat_socket_wait_readable_multi(
        socks, 0U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - 要素数に 0 を指定して cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_large_count = cplat_socket_wait_readable_multi(
        socks, CPLAT_SOCKET_WAIT_MAX + 1U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - 最大数を超える要素数を指定して cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_null_ready = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_from_milliseconds(0), nullptr,
        &detail); // [手順] - 結果配列に nullptr を指定して cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_negative_timeout = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_from_milliseconds(-1), ready,
        &detail); // [手順] - 負の待ち時間を指定して cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_indefinite_no_valid = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_infinity(), ready,
        &detail); // [手順] - すべてのソケットが無効な状態で無期限の cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_wait = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_from_milliseconds(5), ready,
        &wait_detail); // [手順] - すべてのソケットが無効な状態で有限の待ち時間を指定して cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_wait_without_timeout = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - すべてのソケットが無効な状態で待機時間に 0 を指定して cplat_socket_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr のソケット配列を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_socks);
    // [確認_異常系] - 要素数 0 を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_zero_count);
    // [確認_異常系] - 最大数を超える要素数を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_large_count);
    // [確認_異常系] - nullptr の結果配列を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_ready);
    // [確認_異常系] - 負の待ち時間を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_negative_timeout);
    // [確認_異常系] - 全無効ソケットを指定した無期限の cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_indefinite_no_valid);
    // [確認_正常系] - 全無効ソケットへ有限の待ち時間を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_wait);
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(wait_detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_TIMEOUT,
                  static_cast<unsigned long>(ETIMEDOUT));
#elif defined(PLATFORM_WINDOWS)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(wait_detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_TIMEOUT, static_cast<unsigned long>(WSAETIMEDOUT));
#endif
    // [確認_正常系] - 全無効ソケットで待機時間 0 を指定した cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_wait_without_timeout);
    EXPECT_EQ(0U, ready[0]); // [確認_正常系] - ready[0] が 0U であること。(無効ソケットは準備完了にならないことの確認)
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_WINDOWS)
// 有効なソケットがない待機が、高分解能タイマーを 1 つだけ使い、期限の前なら待ち直すことの確認
TEST_F(socketTest, wait_multi_without_valid_socket_uses_one_timer)
{
    // Arrange
    const cplat_socket socks[1] = {CPLAT_INVALID_SOCKET};
    unsigned char ready[1] = {9U};
    cplat_error detail = {};
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、3 ミリ秒、5 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(wait_timer_clock({0, 0, 3000000, 5000000}));
    expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    {
        testing::InSequence sequence;

        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -50000 (5 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-50000), _, _, _, _))
            .WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -20000 (残りの 2 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-20000), _, _, _, _))
            .WillOnce(Return(TRUE));
    }
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1、FALSE、INFINITE を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, INFINITE))
        .Times(2)
        .WillRepeatedly(Return(WAIT_OBJECT_0));

    // Act
    int actual_ret = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_from_milliseconds(5), ready,
        &detail); // [手順] - すべてのソケットが無効な状態で、5 ミリ秒を指定して cplat_socket_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_TIMEOUT, static_cast<unsigned long>(WSAETIMEDOUT));
}
// [サブ手順参照 名前=socketTest.TearDown]

// 有効なソケットがない待機で、時間幅 0 ならタイマーを作らないことの確認
TEST_F(socketTest, wait_multi_without_valid_socket_does_not_create_timer_for_zero_timeout)
{
    // Arrange
    const cplat_socket socks[1] = {CPLAT_INVALID_SOCKET};
    unsigned char ready[1] = {9U};
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    expect_no_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_no_timer]

    // Act
    int actual_ret = cplat_socket_wait_readable_multi(
        socks, 1U, cplat_test_timespan_zero(), ready,
        nullptr); // [手順] - すべてのソケットが無効な状態で、時間幅 0 を指定して cplat_socket_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 有効なソケットがない待機で、タイマーの作成、設定、待機のそれぞれの失敗を、OS のエラーの詳細とともに返すことの確認
TEST_F(socketTest, wait_multi_without_valid_socket_reports_timer_failures)
{
    // Arrange
    const cplat_socket socks[1] = {CPLAT_INVALID_SOCKET};
    unsigned char ready[1] = {9U};
    std::vector<int> actual_rets;
    std::vector<cplat_error> actual_details;

    // [状態] - cplat_monotonic_time_now() から常に起点の時刻を返すように既定動作を設定する。(実行が遅れても、待つ前に期限へ達しないようにするため)
    ON_CALL(mock_cplat_, cplat_monotonic_time_now(_)).WillByDefault(wait_timer_clock({0}));

    for (const WaitTimerFailureParam &failure : kWaitTimerFailures)
    {
        NiceMock<Mock_windows> mock_windows;
        cplat_error detail = {};

        // Pre-Assert
        inject_wait_timer_failure(mock_windows, failure); // [サブ手順参照 名前=waitTimer.inject_failure 回数=3]

        // Act
        actual_rets.push_back(cplat_socket_wait_readable_multi(
            socks, 1U, cplat_test_timespan_from_milliseconds(5), ready,
            &detail)); // [手順] - 5 ミリ秒を指定して cplat_socket_wait_readable_multi() を呼び出す。
        actual_details.push_back(detail);
    }

    // Assert
    for (size_t index = 0U; index < actual_rets.size(); ++index)
    {
        const WaitTimerFailureParam &failure = kWaitTimerFailures[index];

        // [確認_異常系 回数=3] - cplat_socket_wait_readable_multi() の戻り値が expected_result と一致すること。
        EXPECT_EQ(failure.expected_result, actual_rets[index]);
        // [サブ手順参照 名前=socketTest.expect_detail 回数=3]
        expect_detail(actual_details[index], CPLAT_ERROR_DOMAIN_WINDOWS, failure.expected_result,
                      static_cast<unsigned long>(failure.os_error));
    }
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// 複数ソケット待機のタイムアウト、準備完了、失敗が処理されることの確認
TEST_F(socketTest, wait_multi_reports_results)
{
    // Arrange
    const cplat_socket socks[3] = {kSocket, CPLAT_INVALID_SOCKET, (cplat_socket)8};
    unsigned char ready[3] = {9U, 9U, 9U};
    unsigned char ready_after_ready[3] = {0U, 0U, 0U};
    cplat_error detail = {};

    // Pre-Assert
    // 下位の待機 API が 2 個のソケットとタイムアウト 0 を指定して呼び出されること。
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - poll() が 2、0 を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - poll() から、1 回目は fds[0].revents に 0、fds[1].revents に POLLERR を設定して 0、2 回目は fds[0].revents に POLLIN、fds[1].revents に POLLHUP を設定して 2、3 回目は errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 2, 0))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = 0;
                fds[1].revents = POLLERR;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                fds[1].revents = POLLHUP;
                return 2;
            })
        .WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - WSAPoll() が 2、0 を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から、1 回目は fds[0].revents に 0、fds[1].revents に POLLERR を設定して 0、2 回目は fds[0].revents に POLLRDNORM、fds[1].revents に POLLHUP を設定して 2、3 回目は SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 2, 0))
        .WillOnce(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds[0].revents = 0;
                fds[1].revents = POLLERR;
                return 0;
            })
        .WillOnce(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds[0].revents = POLLRDNORM;
                fds[1].revents = POLLHUP;
                return 2;
            })
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENETDOWN を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENETDOWN));
#endif /* PLATFORM_ */
    // [Pre-Assert手順] - poll() から、一部のソケットの受信可能または非受信を出力引数に設定して 1 回目は 0、2 回目は 2、3 回目は -1 を返し、Windows では WSAPoll() から同様に設定して 0、2、SOCKET_ERROR を返す。

    // Act
    int actual_ret_timeout = cplat_socket_wait_readable_multi(
        socks, 3U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - 待機がタイムアウトする状態で cplat_socket_wait_readable_multi() を呼び出す。
    int actual_ret_ready = cplat_socket_wait_readable_multi(
        socks, 3U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - 複数ソケットが準備完了になる状態で cplat_socket_wait_readable_multi() を呼び出す。
    std::memcpy(ready_after_ready, ready, sizeof(ready_after_ready));
    int actual_ret_failure = cplat_socket_wait_readable_multi(
        socks, 3U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - 待機が失敗する状態で cplat_socket_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_正常系] - タイムアウト時の cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_timeout);
    // [確認_正常系] - 準備完了時の cplat_socket_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_ready);
    // [確認_正常系] - ready_after_ready[0] が 1U であること。(1 番目のソケットが準備完了になることの確認)
    EXPECT_EQ(1U, ready_after_ready[0]);
    // [確認_正常系] - ready_after_ready[1] が 0U であること。(無効ソケットは準備完了にならないことの確認)
    EXPECT_EQ(0U, ready_after_ready[1]);
    // [確認_正常系] - ready_after_ready[2] が 1U であること。(3 番目のソケットが準備完了になることの確認)
    EXPECT_EQ(1U, ready_after_ready[2]);
    // [確認_異常系] - 待機失敗時の cplat_socket_wait_readable_multi() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret_failure);
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_LINUX)

// 単一ソケット待機がシグナル中断後に再待機することの確認
TEST_F(socketTest, wait_single_retries_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 下位の待機 API が 1 個のソケットとタイムアウト 0 を指定して 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - poll() が 1、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - poll() から、1 回目は errno に EINTR を設定して -1、2 回目は fds->revents に fds->events を設定して条件成立の 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 0))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = fds->events;
                return 1;
            });

    // Act
    int actual_ret = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(0),
        &detail); // [手順] - 受信可能になるまでの待機のタイムアウトに 0 を指定して cplat_socket_wait_readable() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_socket_wait_readable() の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 無期限の単一ソケット待機がシグナル中断後に期限を計算せず再待機することの確認
TEST_F(socketTest, wait_single_retries_without_deadline_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 無期限待機では単調時刻が取得されないこと。
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_)).Times(0);
    // [Pre-Assert確認_正常系] - poll() が 1、-1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - poll() から、1 回目は errno に EINTR を設定して -1、2 回目は fds->revents に fds->events を設定して条件成立の 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, -1))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = fds->events;
                return 1;
            });

    // Act
    int actual_ret = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_infinity(),
        &detail); // [手順] - 無期限の受信待機として cplat_socket_wait_readable() を呼び出す。

    // Assert
    // [確認_正常系] - 無期限の cplat_socket_wait_readable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 期限付きの単一ソケット待機がシグナル中断後に残り時間で再待機することの確認
TEST_F(socketTest, wait_single_recomputes_remaining_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 単調時刻を期限の作成、最初の poll、割り込み後の poll の前に取得すること。
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - 開始時と最初の poll 前に 1 秒、中断後の poll 前に 1.04 秒を返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 40000000}), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - poll() が 1、100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 100)).WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)));
    // [Pre-Assert確認_正常系] - poll() が 1、60 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds->revents に fds->events を設定して条件成立の 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 60))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = fds->events;
                return 1;
            });

    // Act
    int actual_ret = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(100),
        &detail); // [手順] - タイムアウトに 100 ms を指定して cplat_socket_wait_readable() を呼び出す。

    // Assert
    // [確認_正常系] - タイムアウト 100 ms の cplat_socket_wait_readable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 期限付きの単一ソケット待機がシグナル中断で期限を過ぎた場合にタイムアウトとなることの確認
TEST_F(socketTest, wait_single_reports_not_ready_when_deadline_expires_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 単調時刻を期限の作成、各 poll の前、および poll タイムアウト後に取得すること。
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - 開始時と最初の poll 前に 1 秒、割り込み後と poll タイムアウト後に 1.1 秒を返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 100000000}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 100000000}), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - poll() が 1、50 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 50)).WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)));
    // [Pre-Assert確認_正常系] - poll() が 1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から 0 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 0)).WillOnce(Return(0));

    // Act
    int actual_ret = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(50),
        &detail); // [手順] - タイムアウトに 50 ms を指定して cplat_socket_wait_readable() を呼び出す。

    // Assert
    // [確認_正常系] - 期限超過後の cplat_socket_wait_readable() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 複数ソケット待機がシグナル中断後に再待機することの確認
TEST_F(socketTest, wait_multi_retries_after_interrupt)
{
    // Arrange
    const cplat_socket socks[2] = {kSocket, (cplat_socket)8};
    unsigned char ready[2] = {9U, 9U};
    cplat_error detail = {};

    // Pre-Assert
    // 下位の待機 API が 2 個のソケットとタイムアウト 0 を指定して 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - poll() が 2、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - poll() から、1 回目は errno に EINTR を設定して -1、2 回目は fds[0].revents に POLLIN、fds[1].revents に 0 を設定して 1 番目のソケットの受信可能を表す 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 2, 0))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                fds[1].revents = 0;
                return 1;
            });

    // Act
    int actual_ret = cplat_socket_wait_readable_multi(
        socks, 2U, cplat_test_timespan_from_milliseconds(0), ready,
        &detail); // [手順] - 受信可能になるまで待機するソケットを 2 個指定して cplat_socket_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - ready[0] が 1U であること。(再待機で 1 番目のソケットが準備完了になることの確認)
    EXPECT_EQ(1U, ready[0]);
    // [確認_正常系] - ready[1] が 0U であること。(2 番目のソケットは準備完了にならないことの確認)
    EXPECT_EQ(0U, ready[1]);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 接続受け付けがシグナル中断後に再試行することの確認
TEST_F(socketTest, accept_retries_after_interrupt)
{
    // Arrange
    cplat_socket accepted = CPLAT_INVALID_SOCKET;
    cplat_error detail = {};

    // Pre-Assert
    // 下位の accept API が待ち受けソケットを引数として 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - accept() が kSocket を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - accept() から、1 回目は errno に EINTR を設定して -1、2 回目は新しいソケットのハンドル 8 を返す。
    EXPECT_CALL(mock_sys_socket_, accept(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(Return(8));

    // Act
    int actual_ret = cplat_socket_accept(kSocket, nullptr, &accepted,
                                         &detail); // [手順] - 接続を受け付ける状態で cplat_socket_accept() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_socket_accept() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - accepted が 8 であること。(再試行で受け付けたソケットが返されることの確認)
    EXPECT_EQ((cplat_socket)8, accepted);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 送信と受信がシグナル中断後に再試行することの確認
TEST_F(socketTest, send_and_recv_retry_after_interrupt)
{
    // Arrange
    unsigned char buffer[4] = {0U, 0U, 0U, 0U};
    size_t sent = 0U;
    size_t received = 0U;
    cplat_error detail = {};

    // Pre-Assert
    // 下位の send API が MSG_NOSIGNAL と 4 バイトを指定して 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - send() が kSocket、4U、MSG_NOSIGNAL を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から、1 回目は errno に EINTR を設定して -1、2 回目は転送バイト数 4 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(Return((ssize_t)4));
    // [Pre-Assert確認_正常系] - recv() が kSocket、4U、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - recv() から、1 回目は errno に EINTR を設定して -1、2 回目は転送バイト数 4 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 4U, 0))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(Return((ssize_t)4));

    // Act
    int actual_ret_send =
        cplat_socket_send(kSocket, buffer, sizeof(buffer), &sent,
                          &detail); // [手順] - 送信長に 4 バイトを指定して cplat_socket_send() を呼び出す。
    int actual_ret_recv =
        cplat_socket_recv(kSocket, buffer, sizeof(buffer), &received,
                          &detail); // [手順] - 受信長に 4 バイトを指定して cplat_socket_recv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_send); // [確認_正常系] - cplat_socket_send() の戻り値が CPLAT_OK であること。
    EXPECT_EQ((size_t)4, sent);           // [確認_正常系] - 再試行後の sent が 4 であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv); // [確認_正常系] - cplat_socket_recv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ((size_t)4, received);       // [確認_正常系] - 再試行後の received が 4 であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// データグラムの送信と受信がシグナル中断後に再試行することの確認
TEST_F(socketTest, sendto_and_recvfrom_retry_after_interrupt)
{
    // Arrange
    unsigned char buffer[4] = {0U, 0U, 0U, 0U};
    cplat_ipv4_endpoint peer = {};
    size_t sent = 0U;
    size_t received = 0U;
    cplat_error detail = {};

    // Pre-Assert
    // 下位の sendto API が 4 バイトを指定して 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - sendto() が kSocket、4U、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - sendto() から、1 回目は errno に EINTR を設定して -1、2 回目は転送バイト数 4 を返す。
    EXPECT_CALL(mock_sys_socket_, sendto(_, _, _, (int)kSocket, _, 4U, 0, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(Return((ssize_t)4));
    // [Pre-Assert確認_正常系] - recvfrom() が kSocket、4U、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - recvfrom() から、1 回目は errno に EINTR を設定して -1、2 回目は転送バイト数 4 を返す。
    EXPECT_CALL(mock_sys_socket_, recvfrom(_, _, _, (int)kSocket, _, 4U, 0, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(Return((ssize_t)4));

    // Act
    int actual_ret_sendto = cplat_socket_sendto(
        kSocket, buffer, sizeof(buffer), &kEndpoint, &sent,
        &detail); // [手順] - 送信長に 4 バイトと送信先エンドポイントを指定して cplat_socket_sendto() を呼び出す。
    int actual_ret_recvfrom =
        cplat_socket_recvfrom(kSocket, buffer, sizeof(buffer), &peer, &received,
                              &detail); // [手順] - 受信長に 4 バイトを指定して cplat_socket_recvfrom() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_sendto); // [確認_正常系] - cplat_socket_sendto() の戻り値が CPLAT_OK であること。
    EXPECT_EQ((size_t)4, sent);             // [確認_正常系] - 再試行後の sent が 4 であること。
    // [確認_正常系] - cplat_socket_recvfrom() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recvfrom);
    EXPECT_EQ((size_t)4, received); // [確認_正常系] - 再試行後の received が 4 であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 全量送信と全量受信がシグナル中断後に再試行することの確認
TEST_F(socketTest, send_all_and_recv_all_retry_after_interrupt)
{
    // Arrange
    unsigned char buffer[4] = {0U, 0U, 0U, 0U};
    cplat_error detail = {};

    // Pre-Assert
    // 下位の send API が MSG_NOSIGNAL と 4 バイトを指定して 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - send() が kSocket、4U、MSG_NOSIGNAL を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から、1 回目は errno に EINTR を設定して -1、2 回目は転送バイト数 4 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(Return((ssize_t)4));
    // [Pre-Assert確認_正常系] - recv() が kSocket、4U、0 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - recv() から、1 回目は errno に EINTR を設定して -1、2 回目は転送バイト数 4 を返す。
    EXPECT_CALL(mock_sys_socket_, recv(_, _, _, (int)kSocket, _, 4U, 0))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(Return((ssize_t)4));

    // Act
    int actual_ret_send_all = cplat_socket_send_all(
        kSocket, buffer, sizeof(buffer),
        &detail); // [手順] - 全量送信するデータに 4 バイトを指定して cplat_socket_send_all() を呼び出す。
    int actual_ret_recv_all = cplat_socket_recv_all(
        kSocket, buffer, sizeof(buffer),
        &detail); // [手順] - 全量受信する長さに 4 バイトを指定して cplat_socket_recv_all() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_send_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_send_all);
    // [確認_正常系] - cplat_socket_recv_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv_all);
}
// [サブ手順参照 名前=socketTest.TearDown]

// ブロッキング接続がシグナル中断後に完了を待って成功を確定することの確認
TEST_F(socketTest, connect_completes_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 下位の connect API が 1 回だけ呼び出されること。
    // [Pre-Assert確認_正常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)));
    // [Pre-Assert確認_正常系] - poll() が 1、-1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds->revents に fds->events を設定して書き込み可能を表す 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, -1))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = fds->events;
                return 1;
            });
    // [Pre-Assert確認_正常系] - getsockopt() が kSocket、SOL_SOCKET、SO_ERROR を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、value が指す int に保留エラーなしを表す 0 を設定して 0 を返す。
    EXPECT_CALL(mock_sys_socket_, getsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_ERROR, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = 0;
                return 0;
            });

    // Act
    int actual_ret = cplat_socket_connect(
        kSocket, &kEndpoint, &detail); // [手順] - ブロッキング モードの状態で cplat_socket_connect() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 中断後の cplat_socket_connect() の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// ブロッキング接続がシグナル中断後の完了確認で保留エラーを検出することの確認
TEST_F(socketTest, connect_reports_pending_error_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 下位の connect API が 1 回だけ呼び出されること。
    // [Pre-Assert確認_異常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)));
    // [Pre-Assert確認_異常系] - poll() が 1、-1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds->revents に fds->events を設定して書き込み可能を表す 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, -1))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds->revents = fds->events;
                return 1;
            });
    // [Pre-Assert確認_異常系] - getsockopt() が kSocket、SOL_SOCKET、SO_ERROR を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getsockopt() から、value が指す int に接続拒否の保留エラー ECONNREFUSED を設定して 0 を返す。
    EXPECT_CALL(mock_sys_socket_, getsockopt(_, _, _, (int)kSocket, SOL_SOCKET, SO_ERROR, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, int, int, void *value, socklen_t *)
            {
                *static_cast<int *>(value) = ECONNREFUSED;
                return 0;
            });

    // Act
    int actual_ret = cplat_socket_connect(
        kSocket, &kEndpoint, &detail); // [手順] - ブロッキング モードの状態で cplat_socket_connect() を呼び出す。

    // Assert
    // [確認_異常系] - 保留エラーがある場合の cplat_socket_connect() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    // [サブ手順参照 名前=socketTest.expect_detail 区分=異常系]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN,
                  (unsigned long)ECONNREFUSED); // 詳細に接続拒否が記録されること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// ブロッキング接続がシグナル中断後の待機失敗を通知することの確認
TEST_F(socketTest, connect_reports_wait_failure_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 下位の connect API が 1 回だけ呼び出されること。
    // [Pre-Assert確認_異常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)));
    // [Pre-Assert確認_異常系] - poll() が 1、-1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、errno に EBADF を設定して -1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, -1)).WillOnce(DoAll(Assign(&errno, EBADF), Return(-1)));
    // [Pre-Assert確認_異常系] - getsockopt() が呼び出されないこと。
    EXPECT_CALL(mock_sys_socket_, getsockopt(_, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_socket_connect(
        kSocket, &kEndpoint, &detail); // [手順] - ブロッキング モードの状態で cplat_socket_connect() を呼び出す。

    // Assert
    // [確認_異常系] - 待機に失敗した場合の cplat_socket_connect() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    // [サブ手順参照 名前=socketTest.expect_detail 区分=異常系]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN,
                  (unsigned long)EBADF); // 詳細に待機失敗の要因が記録されること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// ブロッキング接続がシグナル中断後の待機で条件不成立となった場合にタイムアウトを通知することの確認
TEST_F(socketTest, connect_reports_timeout_when_not_writable_after_interrupt)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // 下位の connect API が 1 回だけ呼び出されること。
    // [Pre-Assert確認_異常系] - connect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - connect() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, connect(_, _, _, (int)kSocket, _, _))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)));
    // [Pre-Assert確認_異常系] - poll() が 1、-1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から条件不成立を表す 0 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, -1)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - getsockopt() が呼び出されないこと。
    EXPECT_CALL(mock_sys_socket_, getsockopt(_, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_socket_connect(
        kSocket, &kEndpoint, &detail); // [手順] - ブロッキング モードの状態で cplat_socket_connect() を呼び出す。

    // Assert
    // [確認_異常系] - 条件不成立の場合の cplat_socket_connect() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_LINUX)
// 時計失敗時に期限付き待機を開始しないことの確認
TEST_F(socketTest, clock_failure_does_not_poll)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が 1 回呼び出されること。(開始時刻を 1 回取得することの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_)).WillOnce(Return(CPLAT_ERR_UNKNOWN));
    // [Pre-Assert確認_異常系] - poll() が呼び出されないこと。(不正な期限で poll() を呼び出さないことの確認)
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, _, _)).Times(0);

    // Act
    int result = cplat_socket_wait_readable(kSocket, cplat_test_timespan_from_milliseconds(100), &detail);
    // [手順] - 時計が取得できない状態で、タイムアウトに 100 ms を指定して cplat_socket_wait_readable() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_wait_readable() の戻り値が CPLAT_OK 以外であること。(時計の取得失敗時に待機失敗を返すことの確認)
    EXPECT_NE(CPLAT_OK, result);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif

// 単一ソケット待機が POLLHUP のみで準備完了を返すことの確認
TEST_F(socketTest, wait_readable_returns_ready_on_pollhup)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - poll() が 1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から fds[0].revents に POLLHUP のみを設定して 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 0))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLHUP;
                return 1;
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - WSAPoll() が 1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から fds[0].revents に POLLHUP のみを設定して 1 を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 1, 0))
        .WillOnce(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds[0].revents = POLLHUP;
                return 1;
            });
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(0),
        &detail); // [手順] - POLLHUP のみが返る状態で cplat_socket_wait_readable() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - POLLHUP のみでも戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 単一ソケット待機が POLLERR のみで準備完了を返すことの確認
TEST_F(socketTest, wait_readable_returns_ready_on_pollerr)
{
    // Arrange
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - poll() が 1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から fds[0].revents に POLLERR のみを設定して 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, 0))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLERR;
                return 1;
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - WSAPoll() が 1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から fds[0].revents に POLLERR のみを設定して 1 を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 1, 0))
        .WillOnce(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds[0].revents = POLLERR;
                return 1;
            });
#endif /* PLATFORM_ */

    // Act
    int actual_ret = cplat_socket_wait_readable(
        kSocket, cplat_test_timespan_from_milliseconds(0),
        &detail); // [手順] - POLLERR のみが返る状態で cplat_socket_wait_readable() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - POLLERR のみでも戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 無期限待機および cplat_test_timespan_infinity() が下位の待機 API へ -1 を渡すことの確認
TEST_F(socketTest, indefinite_and_wait_forever_pass_negative_one_to_native_poll)
{
    // Arrange
    const cplat_socket socks[2] = {kSocket, (cplat_socket)8};
    unsigned char ready[2] = {0U, 0U};
    cplat_error detail = {};

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - 単一ソケットの無期限待機で poll() が 1、-1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - poll() から fds[0].revents に fds[0].events を設定して 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 1, -1))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = fds[0].events;
                return 1;
            });
    // [Pre-Assert確認_正常系] - 複数ソケットの無期限待機で poll() が 2、-1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - poll() から fds[0].revents に POLLIN、fds[1].revents に 0 を設定して 1 を返す。
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 2, -1))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                fds[1].revents = 0;
                return 1;
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - 単一ソケットの無期限待機で WSAPoll() が 1、-1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から fds[0].revents に fds[0].events を設定して 1 を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 1, -1))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds[0].revents = fds[0].events;
                return 1;
            });
    // [Pre-Assert確認_正常系] - 複数ソケットの無期限待機で WSAPoll() が 2、-1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から fds[0].revents に POLLRDNORM、fds[1].revents に 0 を設定して 1 を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 2, -1))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, LPWSAPOLLFD fds, ULONG, INT)
            {
                fds[0].revents = POLLRDNORM;
                fds[1].revents = 0;
                return 1;
            });
#endif /* PLATFORM_ */

    // Act
    int actual_ret_writable = cplat_socket_wait_writable(kSocket, cplat_test_timespan_infinity(),
                                                         &detail); // [手順] - 無期限の書き込み待機を呼び出す。
    int actual_ret_timed_forever =
        cplat_socket_wait_readable(kSocket, cplat_test_timespan_infinity(),
                                   &detail); // [手順] - cplat_test_timespan_infinity() の受信待機を呼び出す。
    int actual_ret_multi = cplat_socket_wait_readable_multi(
        socks, 2U, cplat_test_timespan_infinity(), ready, &detail); // [手順] - 無期限の複数ソケット受信待機を呼び出す。
    int actual_ret_multi_forever = cplat_socket_wait_readable_multi(
        socks, 2U, cplat_test_timespan_infinity(), ready,
        &detail); // [手順] - cplat_test_timespan_infinity() の複数ソケット受信待機を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writable);
    // [確認_正常系] - cplat_test_timespan_infinity() の受信待機が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_timed_forever);
    // [確認_正常系] - cplat_socket_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_multi);
    // [確認_正常系] - cplat_test_timespan_infinity() の複数待機が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_multi_forever);
    EXPECT_EQ(1U, ready[0]); // [確認_正常系] - ready[0] が 1U であること。
    EXPECT_EQ(0U, ready[1]); // [確認_正常系] - ready[1] が 0U であること。
}
// [サブ手順参照 名前=socketTest.TearDown]
