#include "../socketTestSupport.h"

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/error_internal.h>

namespace
{
unsigned long startup_error = 0UL;
}

extern "C" int cplat_internal_socket_startup(cplat_error *detail_out)
{
    if (startup_error != 0UL)
    {
        return cplat_internal_error_report_winsock_error(detail_out, startup_error);
    }
    return cplat_internal_error_report_success(detail_out);
}
#endif /* PLATFORM_WINDOWS */

class socketWatchTest : public SocketTestBase
{
#if defined(PLATFORM_WINDOWS)
  protected:
    /* 実体のないイベントを使う登録を、通知のない状態で待機できるようにする。 */
    // [サブ手順 名前=socketWatchTest.useSilentFakeEvents]
    void useSilentFakeEvents()
    {
        // [状態] - WSAResetEvent() から TRUE を返すように既定動作を設定する。
        ON_CALL(mock_winsock_, WSAResetEvent(_, _, _, _)).WillByDefault(Return(TRUE));
        // [状態] - WSASetEvent() から TRUE を返すように既定動作を設定する。
        ON_CALL(mock_winsock_, WSASetEvent(_, _, _, _)).WillByDefault(Return(TRUE));
        // [状態] - WSAWaitForMultipleEvents() から WSA_WAIT_TIMEOUT を返すように既定動作を設定する。
        ON_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, _, _, _, _, _))
            .WillByDefault(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)));
    }
    // [サブ手順終了]

    NiceMock<Mock_windows> mock_windows_;

  private:
    void resetStartup() override
    {
        startup_error = 0UL;
    }
#endif /* PLATFORM_WINDOWS */
};

#if defined(PLATFORM_WINDOWS)
// Winsock の初期化失敗の結果コードを、待機の解除のオブジェクトの生成がそのまま返すことの確認
TEST_F(socketWatchTest, wait_cancel_create_propagates_startup_result)
{
    // Arrange
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_socket_wait_cancel *cancel = reinterpret_cast<cplat_socket_wait_cancel *>(static_cast<uintptr_t>(0x1000U));
    cplat_error detail = {};

    startup_error = WSAENOBUFS; // [状態] - 初期化がバッファー不足で失敗する。

    // Act
    int actual_ret = cplat_socket_wait_cancel_create(
        &cancel, &detail); // [手順] - Winsock の初期化が失敗する状態で cplat_socket_wait_cancel_create() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が WSAENOBUFS に対応する CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, cancel); // [確認_異常系] - cancel が nullptr であること。
    // 詳細エラーに Winsock ドメインと、戻り値と同じ結果コードと、OS のエラー値が記録されること。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_OUT_OF_MEMORY, static_cast<unsigned long>(WSAENOBUFS));
}
// [サブ手順参照 名前=socketTest.TearDown]

// Winsock の初期化失敗の結果コードを、ソケットの登録がそのまま返すことの確認
TEST_F(socketWatchTest, watch_attach_propagates_startup_result)
{
    // Arrange
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_socket_watch *watch = reinterpret_cast<cplat_socket_watch *>(static_cast<uintptr_t>(0x1000U));
    cplat_error detail = {};

    startup_error = WSAENOBUFS; // [状態] - 初期化がバッファー不足で失敗する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WSAEventSelect() が呼び出されないこと。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_socket_watch_attach(
        kSocket, &watch, &detail); // [手順] - Winsock の初期化が失敗する状態で cplat_socket_watch_attach() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が WSAENOBUFS に対応する CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, watch); // [確認_異常系] - watch が nullptr であること。
    // 詳細エラーに Winsock ドメインと、戻り値と同じ結果コードと、OS のエラー値が記録されること。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_OUT_OF_MEMORY, static_cast<unsigned long>(WSAENOBUFS));
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */
// ソケットが無効な場合も、watch_attach が出力先へ NULL を格納することの確認
TEST_F(socketWatchTest, watch_attach_stores_null_when_socket_is_invalid)
{
    // Arrange
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_socket_watch *watch = reinterpret_cast<cplat_socket_watch *>(static_cast<uintptr_t>(0x1000U));

    // Pre-Assert

    // Act
    int actual_ret = cplat_socket_watch_attach(
        CPLAT_INVALID_SOCKET, &watch,
        nullptr); // [手順] - 無効なソケットを指定して cplat_socket_watch_attach() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_watch_attach() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, watch); // [確認_異常系] - watch が nullptr であること。(出力先へ NULL を格納したことの確認)
}
// [サブ手順参照 名前=socketTest.TearDown]

// 解除の事前通知、リセット、待機中の通知、期限まで待つ動作の確認
TEST_F(socketWatchTest, watch_cancel_is_persistent_resettable_and_interrupts_waiters)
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
    cplat_socket_watch *watch = nullptr;
    cplat_socket_wait_cancel *cancel = nullptr;
    cplat_error detail = {};
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(sock, &watch, &detail));
    ASSERT_NE(nullptr, watch); // [状態確認] - watch が nullptr 以外であること。
    // [状態確認] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&cancel, &detail));
    ASSERT_NE(nullptr, cancel); // [状態確認] - cancel が nullptr 以外であること。
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {1U};

    // Act / Assert: 待機より前の通知は保持され、解除を優先して結果配列を 0 にします。
    // [確認_正常系] - 待機前の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_signal(cancel, &detail));
    // [確認_異常系] - 通知済みの状態の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, cplat_socket_watch_wait_readable_multi(
                                      watches, 1U, cancel, cplat_test_timespan_infinity(), ready, &detail));
    // [確認_異常系] - 解除された待機の ready[0] が 0 であること。(解除を優先して結果配列を 0 にしたことの確認)
    EXPECT_EQ(0U, ready[0]);

    // リセット後は通知が解除され、指定した期限より早く戻りません。
    // [確認_正常系] - cplat_socket_wait_cancel_reset() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_reset(cancel, &detail));
    const auto timeout_started = std::chrono::steady_clock::now();
    // [確認_異常系] - リセット後の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, cplat_socket_watch_wait_readable_multi(
                                     watches, 1U, cancel, cplat_test_timespan_from_milliseconds(120), ready, &detail));
    const auto timeout_elapsed = std::chrono::steady_clock::now() - timeout_started;
    // [確認_正常系] - 期限待ちの経過時間 (ミリ秒) が 110 以上であること。(指定した期限より早く戻らないことの確認)
    EXPECT_GE(std::chrono::duration_cast<std::chrono::milliseconds>(timeout_elapsed).count(), 110);

    // 別スレッドの通知は、30 秒の待機を期限の前に解除します。
    std::atomic<int> wait_result{CPLAT_ERR_UNKNOWN};
    std::atomic<bool> wait_started{false};
    std::thread waiter(
        [&]()
        {
            unsigned char thread_ready[] = {1U};
            wait_started.store(true, std::memory_order_release);
            wait_result.store(cplat_socket_watch_wait_readable_multi(watches, 1U, cancel,
                                                                     cplat_test_timespan_from_milliseconds(30000),
                                                                     thread_ready, nullptr),
                              std::memory_order_release);
        });
    while (!wait_started.load(std::memory_order_acquire))
    {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    const int signal_result = cplat_socket_wait_cancel_signal(cancel, &detail);
    waiter.join();
    // [確認_正常系] - 待機中の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signal_result);
    // [確認_異常系] - 別スレッドの待機結果 wait_result が CPLAT_ERR_CANCELED であること。(別スレッドからの通知で、30 秒の待機が期限の前に解除されたことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, wait_result.load(std::memory_order_acquire));

    // 後片付け
    cplat_socket_wait_cancel_dispose(cancel);
    cplat_socket_watch_detach(watch);
#if defined(PLATFORM_WINDOWS)
    EXPECT_EQ(0, ::closesocket((SOCKET)sock)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
#else
    EXPECT_EQ(0, ::close((int)sock)); // [状態確認] - ::close() の戻り値が 0 であること。
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]

// 登録前からあるデータと複数登録の選択が受信待機で検出されることの確認
TEST_F(socketWatchTest, watch_readable_multi_detects_queued_data_for_matching_watch)
{
    // Arrange
#if defined(PLATFORM_WINDOWS)
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket receiver_a = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const cplat_socket receiver_b = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const cplat_socket sender = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)receiver_a); // [状態確認] - receiver_a が INVALID_SOCKET 以外であること。
    ASSERT_NE(INVALID_SOCKET, (SOCKET)receiver_b); // [状態確認] - receiver_b が INVALID_SOCKET 以外であること。
    ASSERT_NE(INVALID_SOCKET, (SOCKET)sender);     // [状態確認] - sender が INVALID_SOCKET 以外であること。
#else
    const cplat_socket receiver_a = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    const cplat_socket receiver_b = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    const cplat_socket sender = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, receiver_a); // [状態確認] - receiver_a が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, receiver_b); // [状態確認] - receiver_b が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, sender);     // [状態確認] - sender が CPLAT_INVALID_SOCKET 以外であること。
#endif
    sockaddr_in address_a = {};
    sockaddr_in address_b = {};
    address_a.sin_family = AF_INET;
    address_a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address_a.sin_port = 0;
    address_b.sin_family = AF_INET;
    address_b.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address_b.sin_port = 0;
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)receiver_a, (const sockaddr *)&address_a, (int)sizeof(address_a)));
    // [状態確認] - ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)receiver_b, (const sockaddr *)&address_b, (int)sizeof(address_b)));
    int address_len = (int)sizeof(address_a);
#else
    // [状態確認] - ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)receiver_a, (const sockaddr *)&address_a, (socklen_t)sizeof(address_a)));
    // [状態確認] - ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)receiver_b, (const sockaddr *)&address_b, (socklen_t)sizeof(address_b)));
    socklen_t address_len = (socklen_t)sizeof(address_a);
#endif
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)receiver_a, (sockaddr *)&address_a, &address_len));
    address_len = (int)sizeof(address_b);
#else
    // [状態確認] - ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)receiver_a, (sockaddr *)&address_a, &address_len));
    address_len = (socklen_t)sizeof(address_b);
#endif
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)receiver_b, (sockaddr *)&address_b, &address_len));
#else
    // [状態確認] - ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)receiver_b, (sockaddr *)&address_b, &address_len));
#endif

    const char first_data = 'A';
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - ::sendto() の戻り値が 1 であること。
    ASSERT_EQ(1, ::sendto((SOCKET)sender, &first_data, 1, 0, (const sockaddr *)&address_a, (int)sizeof(address_a)));
#else
    // [状態確認] - ::sendto() の戻り値が 1 であること。
    ASSERT_EQ(1, ::sendto((int)sender, &first_data, 1, 0, (const sockaddr *)&address_a, (socklen_t)sizeof(address_a)));
#endif
    cplat_socket_watch *watch_a = nullptr;
    cplat_socket_watch *watch_b = nullptr;
    cplat_error detail = {};
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(receiver_a, &watch_a, &detail));
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(receiver_b, &watch_b, &detail));
    cplat_socket_watch *watches[] = {watch_a, watch_b};
    unsigned char ready[] = {0U, 0U};

    // Act / Assert: 登録前に到着したデータは最初の待機で検出され、対応する要素だけが 1 になります。
    // [確認_正常系] - 登録前にデータが到着した状態の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_wait_readable_multi(
                            watches, 2U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready, &detail));
    // [確認_正常系] - ready[0] が 1 であること。(データが到着した登録が受信可能として通知されたことの確認)
    EXPECT_EQ(1U, ready[0]);
    // [確認_正常系] - ready[1] が 0 であること。(データが到着していない登録が通知されないことの確認)
    EXPECT_EQ(0U, ready[1]);
    char received = 0;
    size_t received_len = 0U;
    // [確認_正常系] - cplat_socket_recv() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_recv(receiver_a, &received, sizeof(received), &received_len, &detail));
    EXPECT_EQ(first_data, received); // [確認_正常系] - received が first_data と一致すること。
    EXPECT_EQ(1U, received_len);     // [確認_正常系] - received_len が 1 であること。
    received_len = 9U;
    const int would_block_result = cplat_socket_recv(receiver_a, &received, sizeof(received), &received_len, &detail);
    // [確認_異常系] - データを読み切った後の cplat_socket_recv() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, would_block_result);
    // [確認_異常系] - cplat_error_get_cause() の戻り値が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&detail));
    EXPECT_EQ(0U, received_len); // [確認_異常系] - received_len が 0 であること。

    // 2 つ目の登録にだけデータを送ると、その登録だけが受信可能になります。
    const char second_data = 'B';
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - ::sendto() の戻り値が 1 であること。
    ASSERT_EQ(1, ::sendto((SOCKET)sender, &second_data, 1, 0, (const sockaddr *)&address_b, (int)sizeof(address_b)));
#else
    // [状態確認] - ::sendto() の戻り値が 1 であること。
    ASSERT_EQ(1, ::sendto((int)sender, &second_data, 1, 0, (const sockaddr *)&address_b, (socklen_t)sizeof(address_b)));
#endif
    ready[0] = 1U;
    ready[1] = 0U;
    // [確認_正常系] - 2 つ目の登録へデータを送った後の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_wait_readable_multi(
                            watches, 2U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready, &detail));
    // [確認_正常系] - ready[0] が 0 であること。(データを読み出した登録が通知されないことの確認)
    EXPECT_EQ(0U, ready[0]);
    // [確認_正常系] - ready[1] が 1 であること。(データを送った 2 つ目の登録だけが受信可能として通知されたことの確認)
    EXPECT_EQ(1U, ready[1]);

    cplat_socket_watch_detach(watch_b);
    cplat_socket_watch_detach(watch_a);
#if defined(PLATFORM_WINDOWS)
    EXPECT_EQ(0, ::closesocket((SOCKET)sender));     // [状態確認] - ::closesocket() の戻り値が 0 であること。
    EXPECT_EQ(0, ::closesocket((SOCKET)receiver_b)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
    EXPECT_EQ(0, ::closesocket((SOCKET)receiver_a)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
#else
    EXPECT_EQ(0, ::close((int)sender));     // [状態確認] - ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)receiver_b)); // [状態確認] - ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)receiver_a)); // [状態確認] - ::close() の戻り値が 0 であること。
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]

// 全量受信と全量送信が途中解除を返し、処理済みバイト数を保つことの確認
TEST_F(socketWatchTest, watch_transfer_all_preserves_partial_counts_on_cancel)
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
    // [状態確認] - ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)listener, (const sockaddr *)&address, (int)sizeof(address)));
    ASSERT_EQ(0, ::listen((SOCKET)listener, 1)); // [状態確認] - ::listen() の戻り値が 0 であること。
    int address_len = (int)sizeof(address);
    // [状態確認] - ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)listener, (sockaddr *)&address, &address_len));
    // [状態確認] - ::connect() の戻り値が 0 であること。
    ASSERT_EQ(0, ::connect((SOCKET)client, (const sockaddr *)&address, (int)sizeof(address)));
    const cplat_socket accepted = (cplat_socket)::accept((SOCKET)listener, nullptr, nullptr);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)accepted); // [状態確認] - accepted が INVALID_SOCKET 以外であること。
#else
    // [状態確認] - ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)listener, (const sockaddr *)&address, (socklen_t)sizeof(address)));
    ASSERT_EQ(0, ::listen((int)listener, 1)); // [状態確認] - ::listen() の戻り値が 0 であること。
    socklen_t address_len = (socklen_t)sizeof(address);
    // [状態確認] - ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)listener, (sockaddr *)&address, &address_len));
    // [状態確認] - ::connect() の戻り値が 0 であること。
    ASSERT_EQ(0, ::connect((int)client, (const sockaddr *)&address, (socklen_t)sizeof(address)));
    const cplat_socket accepted = (cplat_socket)::accept((int)listener, nullptr, nullptr);
    ASSERT_NE(CPLAT_INVALID_SOCKET, accepted); // [状態確認] - accepted が CPLAT_INVALID_SOCKET 以外であること。
#endif

    cplat_socket_watch *client_watch = nullptr;
    cplat_socket_watch *accepted_watch = nullptr;
    cplat_socket_wait_cancel *cancel = nullptr;
    cplat_error detail = {};
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(client, &client_watch, &detail));
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(accepted, &accepted_watch, &detail));
    // [状態確認] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&cancel, &detail));

    const char prefix[] = "ab";
    size_t sent_prefix = 0U;
    // [状態確認] - cplat_socket_watch_send_all() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_socket_watch_send_all(client_watch, prefix, sizeof(prefix) - 1U, nullptr,
                                          cplat_test_timespan_from_milliseconds(10000), &sent_prefix, &detail));
    ASSERT_EQ(sizeof(prefix) - 1U, sent_prefix); // [状態確認] - sent_prefix が sizeof(prefix) - 1U と一致すること。
    char received_frame[4] = {};
    std::atomic<bool> receive_started{false};
    std::atomic<int> receive_result{CPLAT_ERR_UNKNOWN};
    std::atomic<size_t> received_count{0U};
    cplat_error receive_detail = {};
    std::thread receiver(
        [&]()
        {
            size_t count = 0U;
            receive_started.store(true, std::memory_order_release);
            const int result =
                cplat_socket_watch_recv_all(accepted_watch, received_frame, sizeof(received_frame), cancel,
                                            cplat_test_timespan_from_milliseconds(30000), &count, &receive_detail);
            received_count.store(count, std::memory_order_release);
            receive_result.store(result, std::memory_order_release);
        });
    while (!receive_started.load(std::memory_order_acquire))
    {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    // [確認_正常系] - cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_socket_wait_cancel_signal(cancel, &detail));
    receiver.join();

    // Assert: フレーム先頭を受けた後の解除で部分長を返します。
    // [確認_異常系] - 別スレッドの cplat_socket_watch_recv_all() の結果 receive_result が CPLAT_ERR_CANCELED であること。(30 秒の待機が期限の前に解除されたことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, receive_result.load(std::memory_order_acquire));
    // [確認_異常系] - 解除された cplat_socket_watch_recv_all() の received_count が 2 であること。(フレーム先頭の 2 バイトを受けた部分長を返したことの確認)
    EXPECT_EQ(2U, received_count.load(std::memory_order_acquire));
    EXPECT_EQ('a', received_frame[0]); // [確認_正常系] - received_frame[0] が 'a' であること。
    EXPECT_EQ('b', received_frame[1]); // [確認_正常系] - received_frame[1] が 'b' であること。
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(receive_detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_CANCELED, (unsigned long)ECANCELED);
#else
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(receive_detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_CANCELED, (unsigned long)WSA_E_CANCELLED);
#endif

    // [確認_正常系] - cplat_socket_wait_cancel_reset() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_reset(cancel, &detail));
    const char suffix[] = "cd";
    size_t sent_suffix = 0U;
    // [確認_正常系] - 解除後の cplat_socket_watch_send_all() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_socket_watch_send_all(client_watch, suffix, sizeof(suffix) - 1U, nullptr,
                                          cplat_test_timespan_from_milliseconds(10000), &sent_suffix, &detail));
    EXPECT_EQ(sizeof(suffix) - 1U, sent_suffix); // [確認_正常系] - sent_suffix が sizeof(suffix) - 1U と一致すること。
    size_t resumed_count = 0U;
    // [確認_正常系] - 解除後の cplat_socket_watch_recv_all() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_socket_watch_recv_all(accepted_watch, received_frame + 2, 2U, nullptr,
                                          cplat_test_timespan_from_milliseconds(10000), &resumed_count, &detail));
    EXPECT_EQ(2U, resumed_count);      // [確認_正常系] - resumed_count が 2 であること。
    EXPECT_EQ('c', received_frame[2]); // [確認_正常系] - received_frame[2] が 'c' であること。
    EXPECT_EQ('d', received_frame[3]); // [確認_正常系] - received_frame[3] が 'd' であること。

    // Pre-Assert_2
    // 送信を一部だけ成功させて待機へ進め、解除までの送信済み量を記録します。
    const char send_payload[] = "abcdef";
    cplat_socket_watch *send_watch = client_watch;
#if defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &send_watch, &detail));
    const cplat_socket send_sock = kSocket;
#else
    const cplat_socket send_sock = client;
#endif
    std::atomic<int> send_calls{0};
#if defined(PLATFORM_LINUX)
    std::atomic<bool> poll_wait_started{false};
#endif
    std::atomic<bool> cancel_requested{false};
    const size_t expected_partial_count = 2U;
#if defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - send() が send_sock、sizeof(send_payload) - 1U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から、send_calls に 1 を加算して 2 を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)send_sock, _, (int)(sizeof(send_payload) - 1U), 0))
        .WillOnce(
            [&](const char *, const int, const char *, SOCKET, const char *, int, int)
            {
                send_calls.fetch_add(1, std::memory_order_release);
                return 2;
            });
    // [Pre-Assert確認_正常系] - send() が send_sock、sizeof(send_payload) - 3U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から、send_calls に 1 を加算して SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)send_sock, _, (int)(sizeof(send_payload) - 3U), 0))
        .WillOnce(
            [&](const char *, const int, const char *, SOCKET, const char *, int, int)
            {
                send_calls.fetch_add(1, std::memory_order_release);
                return SOCKET_ERROR;
            });
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEWOULDBLOCK));
#else
    // [Pre-Assert確認_正常系] - send() が send_sock、sizeof(send_payload) - 1U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から、send_calls に 1 を加算して 2 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)send_sock, _, sizeof(send_payload) - 1U, MSG_NOSIGNAL))
        .WillOnce(
            [&](const char *, const int, const char *, int, const void *, size_t, int)
            {
                send_calls.fetch_add(1, std::memory_order_release);
                return (ssize_t)2;
            });
    // [Pre-Assert確認_正常系] - send() が send_sock、sizeof(send_payload) - 3U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から、errno に EAGAIN を設定し、send_calls に 1 を加算して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, send(_, _, _, (int)send_sock, _, sizeof(send_payload) - 3U, MSG_NOSIGNAL))
        .WillOnce(
            [&](const char *, const int, const char *, int, const void *, size_t, int)
            {
                errno = EAGAIN;
                send_calls.fetch_add(1, std::memory_order_release);
                return (ssize_t)-1;
            });
    EXPECT_CALL(mock_poll_, poll(_, _, _, _, 2, 50))
        .WillOnce(
            [&](const char *, const int, const char *, struct pollfd *fds, nfds_t count, int)
            {
                EXPECT_EQ(2U, count);
                // [Pre-Assert確認_正常系] - count が 2 であること。
                EXPECT_EQ(POLLIN, fds[0].events);
                // [Pre-Assert確認_正常系] - fds[0].events が POLLIN であること。
                EXPECT_EQ(POLLOUT, fds[1].events);
                // [Pre-Assert確認_正常系] - fds[1].events が POLLOUT であること。
                poll_wait_started.store(true, std::memory_order_release);
                while (!cancel_requested.load(std::memory_order_acquire))
                {
                    std::this_thread::yield();
                }
                fds[0].revents = POLLIN;
                return 1;
            });
    // [Pre-Assert確認_正常系] - poll() が 2、50 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、cancel_requested が true になるまで待機した後、fds[0].revents に POLLIN を設定して 1 を返す。
#endif
    std::atomic<bool> send_started{false};
    std::atomic<int> send_result{CPLAT_ERR_UNKNOWN};
    std::atomic<size_t> sent_count{0U};
    cplat_error send_detail = {};
    std::thread sender(
        [&]()
        {
            size_t count = 0U;
            send_started.store(true, std::memory_order_release);
            const int result = cplat_socket_watch_send_all(send_watch, send_payload, sizeof(send_payload) - 1U, cancel,
                                                           cplat_test_timespan_infinity(), &count, &send_detail);
            sent_count.store(count, std::memory_order_release);
            send_result.store(result, std::memory_order_release);
        });
    while (!send_started.load(std::memory_order_acquire) || send_calls.load(std::memory_order_acquire) < 2)
    {
        std::this_thread::yield();
    }
#if defined(PLATFORM_LINUX)
    while (!poll_wait_started.load(std::memory_order_acquire))
    {
        std::this_thread::yield();
    }
#endif
    // [確認_正常系] - cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_socket_wait_cancel_signal(cancel, &detail));
    cancel_requested.store(true, std::memory_order_release);
    sender.join();

    // Assert
    // [確認_異常系] - 別スレッドの cplat_socket_watch_send_all() の結果 send_result が CPLAT_ERR_CANCELED であること。(無期限の待機が解除されたことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, send_result.load(std::memory_order_acquire));
    // [確認_異常系] - sent_count が expected_partial_count と一致すること。(解除までに送信済みの 2 バイトを保つことの確認)
    EXPECT_EQ(expected_partial_count, sent_count.load(std::memory_order_acquire));
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(send_detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_CANCELED, (unsigned long)ECANCELED);
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_sys_socket_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_sys_socket_));
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_poll_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_poll_));
#else
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(send_detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_CANCELED, (unsigned long)WSA_E_CANCELLED);
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_winsock_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Pre-Assert_3
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、nullptr、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));

    // Act_3
    cplat_socket_watch_detach(send_watch); // [手順] - cplat_socket_watch_detach() を呼び出す。

    // Assert_3
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(登録の解除で WSAEventSelect() の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
#endif

    cplat_socket_wait_cancel_dispose(cancel);
    cplat_socket_watch_detach(accepted_watch);
    cplat_socket_watch_detach(client_watch);
#if defined(PLATFORM_WINDOWS)
    EXPECT_EQ(0, ::closesocket((SOCKET)accepted)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
    EXPECT_EQ(0, ::closesocket((SOCKET)client));   // [状態確認] - ::closesocket() の戻り値が 0 であること。
    EXPECT_EQ(0, ::closesocket((SOCKET)listener)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
#else
    EXPECT_EQ(0, ::close((int)accepted)); // [状態確認] - ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)client));   // [状態確認] - ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)listener)); // [状態確認] - ::close() の戻り値が 0 であること。
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_LINUX)
// eventfd の生成失敗が出力を無効のままにして返ることの確認
TEST_F(socketWatchTest, watch_cancel_reports_eventfd_creation_failure)
{
    // Arrange
    cplat_socket_wait_cancel *cancel = (cplat_socket_wait_cancel *)1;
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - eventfd() が 0、EFD_NONBLOCK | EFD_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - eventfd() から、errno に EMFILE を設定して -1 を返す。
    EXPECT_CALL(mock_eventfd_, eventfd(_, _, _, 0U, EFD_NONBLOCK | EFD_CLOEXEC))
        .WillOnce(DoAll(Assign(&errno, EMFILE), Return(-1)));

    // Act
    const int actual_ret = cplat_socket_wait_cancel_create(&cancel, &detail);

    // Assert
    // [確認_異常系] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    // [確認_異常系] - cancel が nullptr であること。(生成失敗時に出力を無効のままにすることの確認)
    EXPECT_EQ(nullptr, cancel);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN, (unsigned long)EMFILE);
}
// [サブ手順参照 名前=socketTest.TearDown]

// eventfd への通知失敗後も原子的な通知状態で待機を解除することの確認
TEST_F(socketWatchTest, watch_cancel_signal_failure_is_detected_by_finite_poll)
{
    // Arrange
    const cplat_socket sock = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, sock); // [状態確認] - sock が CPLAT_INVALID_SOCKET 以外であること。
    cplat_socket_watch *watch = nullptr;
    cplat_socket_wait_cancel *cancel = nullptr;
    cplat_error detail = {};
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(sock, &watch, &detail));
    // [状態確認] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&cancel, &detail));
    cplat_socket_watch *watches[] = {watch};
    std::atomic<int> wait_result{CPLAT_ERR_UNKNOWN};
    std::atomic<bool> wait_started{false};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - write() が sizeof(uint64_t) を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - write() から、1 回目は errno に EAGAIN を設定して -1、2 回目は errno に EINTR を設定して -1、3 回目は errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_unistd_, write(_, _, _, _, _, sizeof(uint64_t)))
        .WillOnce(DoAll(Assign(&errno, EAGAIN), Return((ssize_t)-1)))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return((ssize_t)-1)))
        .WillOnce(DoAll(Assign(&errno, EIO), Return((ssize_t)-1)));

    // Act
    std::thread waiter(
        [&]()
        {
            unsigned char ready[] = {1U};
            wait_started.store(true, std::memory_order_release);
            wait_result.store(cplat_socket_watch_wait_readable_multi(watches, 1U, cancel,
                                                                     cplat_test_timespan_infinity(), ready, nullptr),
                              std::memory_order_release);
        });
    while (!wait_started.load(std::memory_order_acquire))
    {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    const int signal_result_eagain = cplat_socket_wait_cancel_signal(cancel, &detail);
    const int signal_result_eintr = cplat_socket_wait_cancel_signal(cancel, &detail);
    const int signal_result_eio = cplat_socket_wait_cancel_signal(cancel, &detail);
    waiter.join();

    // Assert
    // [確認_正常系] - write() が EAGAIN で失敗した状態の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signal_result_eagain);
    // [確認_正常系] - write() が EINTR で失敗した状態の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signal_result_eintr);
    // [確認_正常系] - write() が EIO で失敗した状態の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signal_result_eio);
    // [確認_異常系] - 別スレッドの cplat_socket_watch_wait_readable_multi() の結果 wait_result が CPLAT_ERR_CANCELED であること。(write() の失敗後も有限の待機で解除を検出したことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, wait_result.load(std::memory_order_acquire));
    // [確認_正常系] - cplat_socket_wait_cancel_reset() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_socket_wait_cancel_reset(cancel, &detail));
    cplat_socket_wait_cancel_dispose(cancel);
    cplat_socket_watch_detach(watch);
    EXPECT_EQ(0, ::close((int)sock)); // [状態確認] - ::close() の戻り値が 0 であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// fcntl による既存モードの取得または非ブロッキング化が失敗した場合に登録を返さないことの確認
TEST_F(socketWatchTest, watch_attach_reports_fcntl_failures)
{
    // Arrange
    cplat_socket_watch *watch = (cplat_socket_watch *)1;
    cplat_error detail = {};

    // Pre-Assert
    // F_GETFL の失敗
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_GETFL、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_GETFL, 0)).WillOnce(DoAll(Assign(&errno, EIO), Return(-1)));
    // [Pre-Assert確認_異常系] - kSocket、F_SETFL を指定した fcntl() の呼び出しがないこと。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, _)).Times(0);

    // Act
    const int get_flags_result = cplat_socket_watch_attach(kSocket, &watch, &detail);

    // Assert
    // [確認_異常系] - F_GETFL が失敗した cplat_socket_watch_attach() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, get_flags_result);
    EXPECT_EQ(nullptr, watch); // [確認_異常系] - F_GETFL が失敗した場合の watch が nullptr であること。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN, (unsigned long)EIO);

    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_fcntl_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_fcntl_));

    // Arrange_2
    watch = (cplat_socket_watch *)1;
    detail = {};

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - fcntl() が kSocket、F_GETFL、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から O_RDONLY を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_GETFL, 0)).WillOnce(Return(O_RDONLY));
    // [Pre-Assert確認_異常系] - fcntl() が kSocket、F_SETFL、O_RDONLY | O_NONBLOCK を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から、errno に EACCES を設定して -1 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, O_RDONLY | O_NONBLOCK))
        .WillOnce(DoAll(Assign(&errno, EACCES), Return(-1)));

    // Act_2
    const int set_flags_result = cplat_socket_watch_attach(kSocket, &watch, &detail);

    // Assert_2
    // [確認_異常系] - F_SETFL が失敗した cplat_socket_watch_attach() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, set_flags_result);
    EXPECT_EQ(nullptr, watch); // [確認_異常系] - F_SETFL が失敗した場合の watch が nullptr であること。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_PERMISSION_DENIED, (unsigned long)EACCES);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// 待機の解除オブジェクトのイベント生成失敗が返ることの確認
TEST_F(socketWatchTest, watch_cancel_reports_event_creation_failure)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    cplat_socket_wait_cancel *cancel = (cplat_socket_wait_cancel *)1;
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WSACreateEvent() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSACreateEvent() から WSA_INVALID_EVENT を返す。
    EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _)).WillOnce(Return(WSA_INVALID_EVENT));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENOBUFS を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOBUFS));

    // Act
    const int actual_ret = cplat_socket_wait_cancel_create(&cancel, &detail);

    // Assert
    // [確認_異常系] - イベント生成が失敗した cplat_socket_wait_cancel_create() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, cancel); // [確認_異常系] - イベント生成が失敗した場合の cancel が nullptr であること。
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_OUT_OF_MEMORY, (unsigned long)WSAENOBUFS);
}
// [サブ手順参照 名前=socketTest.TearDown]

// WSASetEvent の失敗後も原子的な通知状態で待機を解除することの確認
TEST_F(socketWatchTest, watch_cancel_signal_failure_is_detected_by_finite_wait)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket sock = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)sock); // [状態確認] - sock が INVALID_SOCKET 以外であること。
    cplat_socket_watch *watch = nullptr;
    cplat_socket_wait_cancel *cancel = nullptr;
    cplat_error detail = {};
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(sock, &watch, &detail));
    // [状態確認] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&cancel, &detail));
    cplat_socket_watch *watches[] = {watch};
    std::atomic<int> wait_result{CPLAT_ERR_UNKNOWN};
    std::atomic<bool> wait_started{false};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WSASetEvent() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSASetEvent() から FALSE を返す。
    EXPECT_CALL(mock_winsock_, WSASetEvent(_, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEINVAL を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEINVAL));

    // Act
    std::thread waiter(
        [&]()
        {
            unsigned char ready[] = {1U};
            wait_started.store(true, std::memory_order_release);
            wait_result.store(cplat_socket_watch_wait_readable_multi(watches, 1U, cancel,
                                                                     cplat_test_timespan_infinity(), ready, nullptr),
                              std::memory_order_release);
        });
    while (!wait_started.load(std::memory_order_acquire))
    {
        std::this_thread::yield();
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    const int signal_result = cplat_socket_wait_cancel_signal(cancel, &detail);
    waiter.join();

    // Assert
    // [確認_正常系] - WSASetEvent() が失敗した状態の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signal_result);
    // [確認_異常系] - 別スレッドの cplat_socket_watch_wait_readable_multi() の結果 wait_result が CPLAT_ERR_CANCELED であること。(WSASetEvent() の失敗後も有限の待機で解除を検出したことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, wait_result.load(std::memory_order_acquire));
    // [確認_正常系] - cplat_socket_wait_cancel_reset() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, cplat_socket_wait_cancel_reset(cancel, &detail));
    cplat_socket_wait_cancel_dispose(cancel);
    cplat_socket_watch_detach(watch);
    EXPECT_EQ(0, ::closesocket((SOCKET)sock)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// watch 登録の各イベント生成段階で失敗すると準備済みのイベントを回収することの確認
TEST_F(socketWatchTest, watch_attach_cleans_up_each_event_creation_failure)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket sock = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)sock); // [状態確認] - sock が INVALID_SOCKET 以外であること。

    // Act / Assert
    for (int failed_stage = 1; failed_stage <= 3; ++failed_stage)
    {
        // [確認_正常系 回数=3] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(前の段階の呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
        cplat_socket_watch *watch = (cplat_socket_watch *)1;
        cplat_error detail = {};
        int create_calls = 0;
        // Pre-Assert
        // [Pre-Assert確認_異常系 回数=3] - WSACreateEvent() が failed_stage 回呼び出されること。
        // [Pre-Assert手順] - WSACreateEvent() から、failed_stage 回目は WSA_INVALID_EVENT を返し、それ以外は WinSock の処理へ委譲する。
        EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _))
            .Times(failed_stage)
            .WillRepeatedly(
                [&](const char *file, const int line, const char *func)
                {
                    ++create_calls;
                    if (create_calls == failed_stage)
                    {
                        return (WSAEVENT)WSA_INVALID_EVENT;
                    }
                    return delegate_real_WSACreateEvent(file, line, func);
                });
        // [Pre-Assert確認_異常系 回数=3] - WSAGetLastError() が 1 回呼び出されること。
        // [Pre-Assert手順] - WSAGetLastError() から WSAENOBUFS を返す。
        EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAENOBUFS));
        if (failed_stage > 1)
        {
            // [Pre-Assert確認_異常系 回数=2] - WSACloseEvent() が failed_stage - 1 回呼び出されること。
            // [Pre-Assert手順] - WSACloseEvent() から WinSock の処理へ委譲する。
            EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, _))
                .Times(failed_stage - 1)
                .WillRepeatedly([](const char *file, const int line, const char *func, WSAEVENT event)
                                { return delegate_real_WSACloseEvent(file, line, func, event); });
        }
        // [Pre-Assert確認_異常系 回数=3] - sock を指定した WSAEventSelect() の呼び出しがないこと。
        EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)sock, _, _)).Times(0);

        // Act
        const int actual_ret = cplat_socket_watch_attach(sock, &watch, &detail);

        // Assert
        // [確認_異常系 回数=3] - cplat_socket_watch_attach() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
        EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
        EXPECT_EQ(nullptr, watch); // [確認_異常系 回数=3] - watch が nullptr であること。
        // [確認_異常系 回数=3] - detail.result が CPLAT_ERR_OUT_OF_MEMORY であること。
        EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, detail.result);
        // [確認_異常系 回数=3] - detail.code が WSAENOBUFS であること。
        EXPECT_EQ((unsigned long)WSAENOBUFS, detail.code);
        // [確認_異常系 回数=3] - create_calls が failed_stage と一致すること。(失敗させた段階までイベントを生成したことの確認)
        EXPECT_EQ(failed_stage, create_calls);
    }

    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(最後の段階の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
    // Arrange_2
    cplat_socket_watch *watch = (cplat_socket_watch *)1;
    cplat_error detail = {};

    // Pre-Assert_2
    // [Pre-Assert確認_異常系] - WSACreateEvent() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSACreateEvent() から WinSock の処理へ委譲する。
    EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _))
        .Times(3)
        .WillRepeatedly([](const char *file, const int line, const char *func)
                        { return delegate_real_WSACreateEvent(file, line, func); });
    // [Pre-Assert確認_異常系] - WSAEventSelect() が sock、FD_READ | FD_ACCEPT | FD_CLOSE | FD_WRITE | FD_CONNECT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_,
                WSAEventSelect(_, _, _, (SOCKET)sock, _, FD_READ | FD_ACCEPT | FD_CLOSE | FD_WRITE | FD_CONNECT))
        .WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEINVAL を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError).WillOnce(Return(WSAEINVAL));
    // [Pre-Assert確認_異常系] - WSACloseEvent() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSACloseEvent() から WinSock の処理へ委譲する。
    EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, _))
        .Times(3)
        .WillRepeatedly([](const char *file, const int line, const char *func, WSAEVENT event)
                        { return delegate_real_WSACloseEvent(file, line, func, event); });
    // Act_2
    const int registration_result = cplat_socket_watch_attach(sock, &watch, &detail);

    // Assert_2
    // [確認_異常系] - WSAEventSelect() が失敗した cplat_socket_watch_attach() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, registration_result);
    EXPECT_EQ(nullptr, watch); // [確認_異常系] - WSAEventSelect() が失敗した場合の watch が nullptr であること。
    // [確認_異常系] - detail.result が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, detail.result);
    EXPECT_EQ((unsigned long)WSAEINVAL, detail.code); // [確認_異常系] - detail.code が WSAEINVAL であること。

    EXPECT_EQ(0, ::closesocket((SOCKET)sock)); // [状態確認] - ::closesocket() の戻り値が 0 であること。
}
// [サブ手順参照 名前=socketTest.TearDown]

// 待機 API の失敗と WSAEnumNetworkEvents() の失敗が両方向へ保持されることの確認
TEST_F(socketWatchTest, watch_wait_propagates_wait_and_enumeration_failures)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));

    // Arrange_2
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, &detail));
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {1U};

    // Pre-Assert_2
    // WSAWaitForMultipleEvents() の失敗
    // [Pre-Assert確認_異常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から WSA_WAIT_FAILED を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .WillOnce(Return(WSA_WAIT_FAILED));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENETDOWN を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAENETDOWN));

    // Act_2
    const int wait_failure = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready, &detail);

    // Assert_2
    // [確認_異常系] - 待機が失敗した cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, wait_failure);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, (unsigned long)WSAENETDOWN);

    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(待機の失敗に対する呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Arrange_3
    detail = {};

    // Pre-Assert_3
    // 列挙失敗を保存し、後続の送信待機では再列挙しない。
    // [Pre-Assert確認_異常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から、1 回目は WSA_WAIT_EVENT_0、2 回目は WSA_WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .Times(2)
        .WillOnce(Return(WSA_WAIT_EVENT_0))
        .WillOnce(Return(WSA_WAIT_TIMEOUT));
    // [Pre-Assert確認_異常系] - WSAEnumNetworkEvents() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEnumNetworkEvents() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, WSAEnumNetworkEvents(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAENETDOWN を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAENETDOWN));
    // [Pre-Assert確認_異常系] - WSASetEvent() が 2 回呼び出されること。
    // [Pre-Assert手順] - WSASetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSASetEvent(_, _, _, _)).Times(2).WillRepeatedly(Return(TRUE));

    // Assert_3
    // 受信側に保存した列挙エラーを返します。
    // [確認_異常系] - 列挙が失敗した受信側の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              cplat_socket_watch_wait_readable_multi(watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000),
                                                     ready, &detail));
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, (unsigned long)WSAENETDOWN);

    // Assert_4
    // 送信側も同じエラーを受け、列挙を繰り返しません。
    detail = {};
    // [確認_異常系] - 保存した列挙エラーを受けた送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_ERR_UNKNOWN であること。(列挙を繰り返さずに同じエラーを返すことの確認)
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              cplat_socket_watch_wait_writable(watch, nullptr, cplat_test_timespan_from_milliseconds(10000), &detail));
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, (unsigned long)WSAENETDOWN);
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(列挙の失敗に対する呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Pre-Assert_5
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、nullptr、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));

    // Act_5
    cplat_socket_watch_detach(watch); // [手順] - cplat_socket_watch_detach() を呼び出す。

    // Assert_5
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(登録の解除で WSAEventSelect() の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
}
// [サブ手順参照 名前=socketTest.TearDown]

// FD_WRITE だけの通知で受信待機が起床しないことの確認
TEST_F(socketWatchTest, watch_read_wait_ignores_write_only_notification)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const WSAEVENT shared_event = reinterpret_cast<WSAEVENT>(static_cast<uintptr_t>(0x101U));
    const WSAEVENT read_event = reinterpret_cast<WSAEVENT>(static_cast<uintptr_t>(0x102U));
    const WSAEVENT write_event = reinterpret_cast<WSAEVENT>(static_cast<uintptr_t>(0x103U));
    int zero_timeout_calls = 0;
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WSACreateEvent() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSACreateEvent() から、1 回目は shared_event、2 回目は read_event、3 回目は write_event を返す。
    EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _))
        .Times(3)
        .WillOnce(Return(shared_event))
        .WillOnce(Return(read_event))
        .WillOnce(Return(write_event));
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、shared_event を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, shared_event, _)).WillOnce(Return(0));

    // Arrange_2
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, &detail));

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から、1 回目は WSA_WAIT_EVENT_0、以降は WSA_WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .Times(AnyNumber())
        .WillRepeatedly(
            [&](const char *, const int, const char *, const DWORD, const WSAEVENT *events, const BOOL, const DWORD,
                const BOOL) -> DWORD
            {
                EXPECT_EQ(shared_event, events[0]);
                ++zero_timeout_calls;
                return (zero_timeout_calls == 1) ? static_cast<DWORD>(WSA_WAIT_EVENT_0)
                                                 : static_cast<DWORD>(WSA_WAIT_TIMEOUT);
            });
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 3U、FALSE、50U を指定して任意の回数呼び出されること。(待つイベントとタイマーを、内部の確認の間隔で待つことの確認)
    // [Pre-Assert手順] - WaitForMultipleObjects() から、末尾のタイマーを milliseconds の間待ち、通知された場合は末尾の添字、それ以外は WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, 3U, _, FALSE, 50U))
        .Times(AnyNumber())
        .WillRepeatedly(
            [&](const char *file, const int line, const char *func, const DWORD count, const HANDLE *handles,
                const BOOL, const DWORD milliseconds) -> DWORD
            {
                EXPECT_EQ(read_event, handles[0]);
                EXPECT_EQ(shared_event, handles[1]);
                return (delegate_real_WaitForSingleObject(file, line, func, handles[count - 1U], milliseconds) ==
                        WAIT_OBJECT_0)
                           ? (WAIT_OBJECT_0 + count - 1U)
                           : static_cast<DWORD>(WAIT_TIMEOUT);
            });
    // [Pre-Assert確認_正常系] - WSAEnumNetworkEvents() が kSocket、shared_event を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEnumNetworkEvents() から、events->lNetworkEvents に FD_WRITE を設定して 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEnumNetworkEvents(_, _, _, (SOCKET)kSocket, shared_event, _))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, WSAEVENT, LPWSANETWORKEVENTS events)
            {
                events->lNetworkEvents = FD_WRITE;
                return 0;
            });
    // [Pre-Assert確認_正常系] - WSASetEvent() が write_event を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSASetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSASetEvent(_, _, _, write_event)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - WSAResetEvent() が read_event を指定して 1 回以上呼び出されること。
    // [Pre-Assert手順] - WSAResetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSAResetEvent(_, _, _, read_event))
        .Times(testing::AtLeast(1))
        .WillRepeatedly(Return(TRUE));

    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、0、80 ミリ秒を順に返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(wait_timer_clock({0, 0, 0, 80000000}));

    // Act_2
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {1U};
    const auto started = std::chrono::steady_clock::now();
    const int actual_ret = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(80), ready, &detail);
    const auto elapsed = std::chrono::steady_clock::now() - started;

    // Assert_2
    // [確認_異常系] - FD_WRITE だけが通知された状態の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。(受信の待機イベントを待ち続けて期限で戻ることの確認)
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    EXPECT_EQ(0U, ready[0]); // [確認_異常系] - ready[0] が 0 であること。
    // [確認_正常系] - 期限待ちの経過時間 (ミリ秒) が 0 より大きいこと。
    EXPECT_GT(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), 0);
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(待機中の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Pre-Assert_3
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、nullptr、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - WSACloseEvent() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSACloseEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, _)).Times(3).WillRepeatedly(Return(TRUE));

    // Act_3
    cplat_socket_watch_detach(watch); // [手順] - cplat_socket_watch_detach() を呼び出す。

    // Assert_3
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(登録の解除で WSAEventSelect() と WSACloseEvent() の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
}
// [サブ手順参照 名前=socketTest.TearDown]

// 最大登録数の受信待機と方向別待機が、タイマーを加えても上限内のハンドルの数を使うことの確認
TEST_F(socketWatchTest, watch_wait_uses_bounded_event_arrays)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    cplat_socket_watch *watches[CPLAT_SOCKET_WATCH_WAIT_MAX] = {};
    unsigned char ready[CPLAT_SOCKET_WATCH_WAIT_MAX] = {};
    cplat_socket_wait_cancel *cancel = nullptr;
    cplat_error detail = {};
    uintptr_t next_event_id = 0x1000U;
    int cancel_read_count = 0;
    int no_cancel_read_count = 0;
    int writable_cancel_count = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WSACreateEvent() が 3 * CPLAT_SOCKET_WATCH_WAIT_MAX + 1 回呼び出されること。
    // [Pre-Assert手順] - WSACreateEvent() から、next_event_id を 1 ずつ増やした値を WSAEVENT として返す。
    EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _))
        .Times(3 * CPLAT_SOCKET_WATCH_WAIT_MAX + 1)
        .WillRepeatedly([&](const char *, const int, const char *)
                        { return reinterpret_cast<WSAEVENT>(next_event_id++); });
    // [Pre-Assert確認_正常系] - WSAEventSelect() が 2 * CPLAT_SOCKET_WATCH_WAIT_MAX 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, _, _, _))
        .Times(2 * CPLAT_SOCKET_WATCH_WAIT_MAX)
        .WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - WSAResetEvent() が任意の回数呼び出されること。
    // [Pre-Assert手順] - WSAResetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSAResetEvent(_, _, _, _)).Times(AnyNumber()).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - WSACloseEvent() が 3 * CPLAT_SOCKET_WATCH_WAIT_MAX + 1 回呼び出されること。
    // [Pre-Assert手順] - WSACloseEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, _))
        .Times(3 * CPLAT_SOCKET_WATCH_WAIT_MAX + 1)
        .WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から WSA_WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .Times(AnyNumber())
        .WillRepeatedly(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が FALSE、50U を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、タイマーを除く待機数が 2 * CPLAT_SOCKET_WATCH_WAIT_MAX + 1、2 * CPLAT_SOCKET_WATCH_WAIT_MAX、3 の呼び出しでは待機数ごとの回数を数え、末尾のタイマーを milliseconds の間待って、通知された場合は末尾の添字、それ以外は WAIT_TIMEOUT を返す。それ以外の待機数では WAIT_FAILED を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, _, _, FALSE, 50U))
        .Times(AnyNumber())
        .WillRepeatedly(
            [&](const char *file, const int line, const char *func, const DWORD count, const HANDLE *handles,
                const BOOL, const DWORD milliseconds) -> DWORD
            {
                const DWORD event_count = count - 1U;

                if (event_count == 2U * CPLAT_SOCKET_WATCH_WAIT_MAX + 1U)
                {
                    ++cancel_read_count;
                }
                else if (event_count == 2U * CPLAT_SOCKET_WATCH_WAIT_MAX)
                {
                    ++no_cancel_read_count;
                }
                else if (event_count == 3U)
                {
                    ++writable_cancel_count;
                }
                else
                {
                    ADD_FAILURE() << "unexpected WaitForMultipleObjects count=" << count;
                    return WAIT_FAILED;
                }
                return (delegate_real_WaitForSingleObject(file, line, func, handles[event_count], milliseconds) ==
                        WAIT_OBJECT_0)
                           ? (WAIT_OBJECT_0 + event_count)
                           : static_cast<DWORD>(WAIT_TIMEOUT);
            });
    // [Pre-Assert確認_異常系] - send() が 0x400U、1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)0x400U, _, 1, 0)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEWOULDBLOCK));

    // Arrange_2
    const char send_buffer[] = "x";

    for (size_t index = 0U; index < CPLAT_SOCKET_WATCH_WAIT_MAX; ++index)
    {
        const cplat_socket sock = (cplat_socket)(0x400U + index);
        // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(sock, &watches[index], &detail));
    }
    // [状態確認] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&cancel, &detail));
    size_t sent = 0U;
    // [状態確認] - cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    ASSERT_EQ(CPLAT_ERR_WOULD_BLOCK, cplat_socket_watch_send(watches[0], send_buffer, 1U, &sent, &detail));
    EXPECT_EQ(0U, sent); // [状態確認] - sent が 0 であること。

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 12 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、待機ごとに、開始の時刻を 3 回と、その 60 ミリ秒後の時刻を 1 回返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(12)
        .WillRepeatedly(wait_timer_clock(
            {0, 0, 0, 60000000, 60000000, 60000000, 60000000, 120000000, 120000000, 120000000, 120000000, 180000000}));

    // Act_2
    const int read_with_cancel = cplat_socket_watch_wait_readable_multi(
        watches, CPLAT_SOCKET_WATCH_WAIT_MAX, cancel, cplat_test_timespan_from_milliseconds(60), ready, &detail);
    const int read_without_cancel = cplat_socket_watch_wait_readable_multi(
        watches, CPLAT_SOCKET_WATCH_WAIT_MAX, nullptr, cplat_test_timespan_from_milliseconds(60), ready, &detail);
    const int write_with_cancel =
        cplat_socket_watch_wait_writable(watches[0], cancel, cplat_test_timespan_from_milliseconds(60), &detail);

    // Assert_2
    // [確認_異常系] - 解除ありの cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, read_with_cancel);
    // [確認_異常系] - 解除なしの cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, read_without_cancel);
    // [確認_異常系] - 解除ありの cplat_socket_watch_wait_writable() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, write_with_cancel);
    // [確認_正常系] - cancel_read_count が 0 より大きいこと。(解除ありの受信待機で 2 * CPLAT_SOCKET_WATCH_WAIT_MAX + 1 個のイベントを待ったことの確認)
    EXPECT_GT(cancel_read_count, 0);
    // [確認_正常系] - no_cancel_read_count が 0 より大きいこと。(解除なしの受信待機で 2 * CPLAT_SOCKET_WATCH_WAIT_MAX 個のイベントを待ったことの確認)
    EXPECT_GT(no_cancel_read_count, 0);
    // [確認_正常系] - writable_cancel_count が 0 より大きいこと。(解除ありの送信待機で 3 個のイベントを待ったことの確認)
    EXPECT_GT(writable_cancel_count, 0);

    // Act_3
    cplat_socket_wait_cancel_dispose(cancel); // [手順] - cplat_socket_wait_cancel_dispose() を呼び出す。
    for (size_t index = 0U; index < CPLAT_SOCKET_WATCH_WAIT_MAX; ++index)
    {
        cplat_socket_watch_detach(watches[index]); // [手順] - cplat_socket_watch_detach() を呼び出す。
    }

    // Assert_3
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(イベントの生成と解放が上限内の個数で行われ、呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
}
// [サブ手順参照 名前=socketTest.TearDown]

// 期限のある待機が、イベントを先、タイマーを最後に並べ、期限までの時間をタイマーに、見回りの間隔を待機の関数に渡すことの確認
TEST_F(socketWatchTest, watch_wait_combines_deadline_timer_and_interval)
{
    // Arrange
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    unsigned char ready[] = {1U};
    std::vector<std::vector<HANDLE>> actual_handles;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [サブ手順参照 名前=socketWatchTest.useSilentFakeEvents]
    useSilentFakeEvents();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    cplat_socket_watch *watches[] = {watch};
    const HANDLE shared_event = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x2000U));
    const HANDLE read_event = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x2001U));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 6 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、0、50、50、80 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(6)
        .WillRepeatedly(wait_timer_clock({0, 0, 0, 50000000, 50000000, 80000000}));
    expect_one_wait_timer(mock_windows_); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    {
        testing::InSequence sequence;

        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -800000 (80 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows_, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-800000), _, _, _, _))
            .WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -300000 (残りの 30 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows_, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-300000), _, _, _, _))
            .WillOnce(Return(TRUE));
    }
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 3U、FALSE、50U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、待つハンドルを記録し、1 回目は WAIT_TIMEOUT、2 回目は末尾のタイマーの添字を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, 3U, _, FALSE, 50U))
        .Times(2)
        .WillRepeatedly(
            [&actual_handles](const char *, const int, const char *, DWORD count, const HANDLE *handles, BOOL,
                              DWORD) -> DWORD
            {
                actual_handles.emplace_back(handles, handles + count);
                return (actual_handles.size() == 1U) ? static_cast<DWORD>(WAIT_TIMEOUT) : (WAIT_OBJECT_0 + count - 1U);
            });
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(80), ready,
        &detail); // [手順] - 期限 80 ミリ秒を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_TIMEOUT, (unsigned long)WSAETIMEDOUT);
    // [確認_正常系] - actual_handles の 2 回の内容が、受信のイベント、共有のイベント、タイマーの順であること。
    EXPECT_EQ((std::vector<std::vector<HANDLE>>(2U, {read_event, shared_event, kFakeWaitTimer})), actual_handles);

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 無期限、時間幅 0、すでにデータが届いている待機で、タイマーを作らないことの確認
TEST_F(socketWatchTest, watch_wait_does_not_create_timer_without_waiting_for_deadline)
{
    // Arrange
    cplat_socket_watch *watch = nullptr;
    cplat_socket_wait_cancel *cancel = nullptr;
    const WSAEVENT cancel_event = reinterpret_cast<WSAEVENT>(static_cast<uintptr_t>(0x3000U));
    unsigned char ready_zero[] = {1U};
    unsigned char ready_arrived[] = {0U};
    unsigned char ready_infinite[] = {1U};
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [サブ手順参照 名前=socketWatchTest.useSilentFakeEvents]
    useSilentFakeEvents();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WSACreateEvent() が 1 回呼び出されること。(解除のオブジェクトの生成であることの確認)
    // [Pre-Assert手順] - WSACreateEvent() から cancel_event を返す。
    EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _)).WillOnce(Return(cancel_event));

    // Arrange_2
    // [状態確認] - cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&cancel, nullptr));
    cplat_socket_watch *watches[] = {watch};

    // Pre-Assert_2
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();
    // [Pre-Assert確認_正常系] - WSACloseEvent() が cancel_event を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSACloseEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, cancel_event)).WillOnce(Return(TRUE));
    expect_no_wait_timer(mock_windows_); // [サブ手順参照 名前=waitTimer.expect_no_timer]
    // [Pre-Assert確認_正常系] - WSAPoll() が 1U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 1U, 0)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から、2 回目 (データが届いている待機) は WSA_WAIT_EVENT_0、それ以外は WSA_WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .Times(3)
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)))
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_EVENT_0)))
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)));
    // [Pre-Assert確認_正常系] - WSAEnumNetworkEvents() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEnumNetworkEvents() から、events->lNetworkEvents に FD_READ を設定して 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEnumNetworkEvents(_, _, _, (SOCKET)kSocket, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, WSAEVENT, LPWSANETWORKEVENTS events)
            {
                events->lNetworkEvents = FD_READ;
                return 0;
            });
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 3U、FALSE、50U を指定して 1 回呼び出されること。(無期限の待機が、解除と登録のイベントだけを内部の確認の間隔で待つことの確認)
    // [Pre-Assert手順] - WaitForMultipleObjects() から、解除を通知して WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, 3U, _, FALSE, 50U))
        .WillOnce(
            [cancel](const char *, const int, const char *, DWORD, const HANDLE *, BOOL, DWORD) -> DWORD
            {
                (void)cplat_socket_wait_cancel_signal(cancel, nullptr);
                return WAIT_OBJECT_0;
            });

    // Act_2
    const int actual_ret_zero = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_zero(), ready_zero,
        nullptr); // [手順] - 時間幅 0 を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。
    const int actual_ret_arrived = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready_arrived,
        nullptr); // [手順] - データが届いている状態で、期限 10 秒を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。
    const int actual_ret_infinite = cplat_socket_watch_wait_readable_multi(
        watches, 1U, cancel, cplat_test_timespan_infinity(), ready_infinite,
        nullptr); // [手順] - 無期限を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。

    // Assert_2
    // [確認_異常系] - 時間幅 0 の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_zero);
    // [確認_正常系] - データが届いている場合の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_arrived);
    EXPECT_EQ(1U, ready_arrived[0]); // [確認_正常系] - ready_arrived[0] が 1 であること。
    // [確認_異常系] - 無期限の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret_infinite);

    // Cleanup
    cplat_socket_wait_cancel_dispose(cancel);
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 待つ登録も解除のオブジェクトもない待機が、タイマーだけを待つことの確認
TEST_F(socketWatchTest, watch_wait_without_registration_waits_on_timer_only)
{
    // Arrange
    cplat_socket_watch *watches[] = {nullptr};
    unsigned char ready[] = {1U};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、0、10 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(wait_timer_clock({0, 0, 0, 10000000}));
    expect_one_wait_timer(mock_windows_); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -100000 (10 ミリ秒) を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
    EXPECT_CALL(mock_windows_, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-100000), _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1U、FALSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, _)).WillOnce(Return(WAIT_OBJECT_0));

    // Act
    const int actual_ret = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10), ready,
        nullptr); // [手順] - 登録がない状態で、期限 10 ミリ秒を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
}
// [サブ手順参照 名前=socketTest.TearDown]

// データの到着と時間切れが同時の場合に、成功を返すことの確認
TEST_F(socketWatchTest, watch_wait_prefers_arrival_over_deadline)
{
    // Arrange
    cplat_socket_watch *watch = nullptr;
    unsigned char ready[] = {0U};
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [サブ手順参照 名前=socketWatchTest.useSilentFakeEvents]
    useSilentFakeEvents();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    cplat_socket_watch *watches[] = {watch};

    // Pre-Assert
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、0 を返した後は、期限を過ぎた 1 秒を返す。
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。(到着の後に期限を確かめないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(3)
        .WillRepeatedly(wait_timer_clock({0, 0, 0, 1000000000}));
    expect_one_wait_timer(mock_windows_); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    // [Pre-Assert確認_正常系] - SetWaitableTimer() が kFakeWaitTimer を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
    EXPECT_CALL(mock_windows_, SetWaitableTimer(_, _, _, kFakeWaitTimer, _, _, _, _, _)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 3U を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、時間が過ぎたことを示す末尾のタイマーの添字を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, 3U, _, _, _)).WillOnce(Return(WAIT_OBJECT_0 + 2U));
    // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から、1 回目は WSA_WAIT_TIMEOUT、2 回目は WSA_WAIT_EVENT_0 を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .Times(2)
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)))
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_EVENT_0)));
    // [Pre-Assert確認_正常系] - WSAEnumNetworkEvents() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEnumNetworkEvents() から、events->lNetworkEvents に FD_READ を設定して 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEnumNetworkEvents(_, _, _, (SOCKET)kSocket, _, _))
        .WillOnce(
            [](const char *, const int, const char *, SOCKET, WSAEVENT, LPWSANETWORKEVENTS events)
            {
                events->lNetworkEvents = FD_READ;
                return 0;
            });
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10), ready,
        nullptr); // [手順] - 期限 10 ミリ秒を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_EQ(1U, ready[0]); // [確認_正常系] - ready[0] が 1 であること。

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 全量の受信が、2 回の待機で 1 つのタイマーを使い回すことの確認
TEST_F(socketWatchTest, watch_recv_all_reuses_one_timer_across_waits)
{
    // Arrange
    cplat_socket_watch *watch = nullptr;
    char buffer[2] = {0};
    size_t received = 0U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [サブ手順参照 名前=socketWatchTest.useSilentFakeEvents]
    useSilentFakeEvents();
    // [状態] - WSAGetLastError() から WSAEWOULDBLOCK を返すように既定動作を設定する。
    ON_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillByDefault(Return(WSAEWOULDBLOCK));
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - recv() が kSocket を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - recv() から、1 回目と 3 回目は SOCKET_ERROR、2 回目と 4 回目は 1 を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, _, 0))
        .Times(4)
        .WillOnce(Return(SOCKET_ERROR))
        .WillOnce(Return(1))
        .WillOnce(Return(SOCKET_ERROR))
        .WillOnce(Return(1));
    expect_one_wait_timer(mock_windows_); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    // [Pre-Assert確認_正常系] - SetWaitableTimer() が kFakeWaitTimer を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
    EXPECT_CALL(mock_windows_, SetWaitableTimer(_, _, _, kFakeWaitTimer, _, _, _, _, _))
        .Times(2)
        .WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 3U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、共有のイベントの添字を返す。
    EXPECT_CALL(mock_windows_, WaitForMultipleObjects(_, _, _, 3U, _, _, _))
        .Times(2)
        .WillRepeatedly(Return(WAIT_OBJECT_0 + 1U));
    // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から、1 回目と 3 回目は WSA_WAIT_TIMEOUT、2 回目と 4 回目は WSA_WAIT_EVENT_0 を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .Times(4)
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)))
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_EVENT_0)))
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_TIMEOUT)))
        .WillOnce(Return(static_cast<DWORD>(WSA_WAIT_EVENT_0)));
    // [Pre-Assert確認_正常系] - WSAEnumNetworkEvents() が kSocket を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WSAEnumNetworkEvents() から、events->lNetworkEvents に FD_READ を設定して 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEnumNetworkEvents(_, _, _, (SOCKET)kSocket, _, _))
        .Times(2)
        .WillRepeatedly(
            [](const char *, const int, const char *, SOCKET, WSAEVENT, LPWSANETWORKEVENTS events)
            {
                events->lNetworkEvents = FD_READ;
                return 0;
            });
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_recv_all(
        watch, buffer, sizeof(buffer), nullptr, cplat_test_timespan_from_milliseconds(10000), &received,
        nullptr); // [手順] - 期限 10 秒を指定して cplat_socket_watch_recv_all() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_watch_recv_all() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_EQ(2U, received); // [確認_正常系] - received が 2 であること。

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// タイマーの作成、設定、待機のそれぞれの失敗を、OS のエラーの詳細とともに返し、タイマーを残さないことの確認
TEST_F(socketWatchTest, watch_wait_reports_timer_failures)
{
    // Arrange
    cplat_socket_watch *watch = nullptr;
    unsigned char ready[] = {1U};
    std::vector<int> actual_rets;
    std::vector<cplat_error> actual_details;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [サブ手順参照 名前=socketWatchTest.useSilentFakeEvents]
    useSilentFakeEvents();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    cplat_socket_watch *watches[] = {watch};

    for (const WaitTimerFailureParam &failure : kWaitTimerFailures)
    {
        cplat_error detail = {};

        // Pre-Assert
        inject_wait_timer_failure(mock_windows_, failure); // [サブ手順参照 名前=waitTimer.inject_failure 回数=3]

        // Act
        actual_rets.push_back(cplat_socket_watch_wait_readable_multi(
            watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready,
            &detail)); // [手順] - 期限 1 秒を指定して cplat_socket_watch_wait_readable_multi() を呼び出す。
        actual_details.push_back(detail);

        // [確認_正常系 回数=3] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(段階ごとの呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_windows_));
    }

    // Assert
    for (size_t index = 0U; index < actual_rets.size(); ++index)
    {
        const WaitTimerFailureParam &failure = kWaitTimerFailures[index];

        // [確認_異常系 回数=3] - cplat_socket_watch_wait_readable_multi() の戻り値が expected_result と一致すること。
        EXPECT_EQ(failure.expected_result, actual_rets[index]);
        // [サブ手順参照 名前=socketTest.expect_detail 回数=3]
        expect_detail(actual_details[index], CPLAT_ERROR_DOMAIN_WINDOWS, failure.expected_result,
                      static_cast<unsigned long>(failure.os_error));
    }

    // Pre-Assert_2
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act_2
    cplat_socket_watch_detach(watch); // [手順] - cplat_socket_watch_detach() を呼び出す。

    // Assert_2
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(登録の解除の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));
}
// [サブ手順参照 名前=socketTest.TearDown]

namespace
{

/* 方向別の待機の競合を障壁で固定するため、Winsock のイベントを試験側で模擬します。
 * 製品のソースに差し込み口を設けず、mock の呼び出しの中で待ち合わせて順序を決めます。
 * 呼び出しの記録と障壁は、スレッドごとに設定する待機の役割で区別します。
 */
enum class watch_role
{
    MAIN,
    READER,
    WRITER,
    PROBE
};

thread_local watch_role s_current_watch_role = watch_role::MAIN;

enum class simulated_call_kind
{
    ZERO_WAIT,
    BLOCKING_WAIT,
    ENUMERATE,
    SET_EVENT,
    RESET_EVENT,
    SEND,
    FINISHED
};

enum class simulated_gate
{
    BEFORE_BLOCKING_WAIT,
    ZERO_WAIT,
    ENUMERATE
};

struct simulated_call
{
    simulated_call_kind kind = simulated_call_kind::FINISHED;
    watch_role role = watch_role::MAIN;
    WSAEVENT event = nullptr;
    std::vector<WSAEVENT> events;
    DWORD timeout_ms = 0U;
    DWORD result = WSA_WAIT_TIMEOUT;
    bool returned = false;
    bool timed_out = false;
    long network_events = 0;
};

using simulated_calls = std::vector<simulated_call>;

struct watch_events
{
    WSAEVENT shared = nullptr;
    WSAEVENT read = nullptr;
    WSAEVENT write = nullptr;
};

/* 製品の 50 [ms] の内部間隔を超えて待ち、失われた起床を時間切れの記録として検出します。 */
constexpr DWORD kSimulatedWaitGuardMs = 10000U;
constexpr auto kSynchronizationLimit = std::chrono::seconds(10);

class winsock_event_simulator
{
  public:
    winsock_event_simulator(Mock_winsock &mock_winsock, Mock_windows &mock_windows, const bool honor_timeout)
        : honor_timeout_(honor_timeout)
    {
        ON_CALL(mock_winsock, WSACreateEvent(_, _, _))
            .WillByDefault([this](const char *, const int, const char *) { return create_event(); });
        ON_CALL(mock_winsock, WSACloseEvent(_, _, _, _)).WillByDefault(Return(TRUE));
        ON_CALL(mock_winsock, WSAEventSelect(_, _, _, _, _, _))
            .WillByDefault(
                [this](const char *, const int, const char *, SOCKET, WSAEVENT event, long)
                {
                    select_event(event);
                    return 0;
                });
        ON_CALL(mock_winsock, WSASetEvent(_, _, _, _))
            .WillByDefault(
                [this](const char *, const int, const char *, WSAEVENT event)
                {
                    change_event(simulated_call_kind::SET_EVENT, event, true);
                    return TRUE;
                });
        ON_CALL(mock_winsock, WSAResetEvent(_, _, _, _))
            .WillByDefault(
                [this](const char *, const int, const char *, WSAEVENT event)
                {
                    change_event(simulated_call_kind::RESET_EVENT, event, false);
                    return TRUE;
                });
        ON_CALL(mock_winsock, WSAWaitForMultipleEvents(_, _, _, _, _, _, _, _))
            .WillByDefault([this](const char *, const int, const char *, const DWORD count, const WSAEVENT *events,
                                  const BOOL, const DWORD timeout_ms, const BOOL)
                           { return wait_events(count, events, timeout_ms); });
        ON_CALL(mock_winsock, WSAEnumNetworkEvents(_, _, _, _, _, _))
            .WillByDefault([this](const char *, const int, const char *, SOCKET, WSAEVENT event,
                                  LPWSANETWORKEVENTS network_events) { return enumerate(event, network_events); });
        ON_CALL(mock_winsock, WSAGetLastError(_, _, _)).WillByDefault(Return(WSAEWOULDBLOCK));
        ON_CALL(mock_windows, CreateWaitableTimerExW(_, _, _, _, _, _, _))
            .WillByDefault([this](const char *, const int, const char *, LPSECURITY_ATTRIBUTES, LPCWSTR, DWORD, DWORD)
                           { return create_timer(); });
        ON_CALL(mock_windows, SetWaitableTimer(_, _, _, _, _, _, _, _, _))
            .WillByDefault([this](const char *, const int, const char *, HANDLE timer, const LARGE_INTEGER *due_time,
                                  LONG, PTIMERAPCROUTINE, LPVOID, BOOL) { return set_timer(timer, *due_time); });
        ON_CALL(mock_windows, CloseHandle(_, _, _, _))
            .WillByDefault(
                [this](const char *file, const int line, const char *func, HANDLE handle)
                { return close_timer(handle) ? TRUE : delegate_real_CloseHandle(file, line, func, handle); });
        ON_CALL(mock_windows, WaitForMultipleObjects(_, _, _, _, _, _, _))
            .WillByDefault([this](const char *, const int, const char *, const DWORD count, const HANDLE *handles,
                                  const BOOL, const DWORD interval_ms)
                           { return wait_handles(count, handles, interval_ms); });
    }

    /* 登録は E_s、E_r、E_w の順にイベントを生成するため、直近の 3 個を返します。 */
    watch_events latest_watch_events()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        watch_events events;
        const size_t count = created_.size();

        if (count >= 3U)
        {
            events.shared = created_[count - 3U];
            events.read = created_[count - 2U];
            events.write = created_[count - 1U];
        }

        return events;
    }

    /* OS が E_s へネットワーク イベントを記録した状態を作ります。 */
    void inject(const long network_events)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        pending_network_events_ |= network_events;
        signaled_[shared_] = true;
        changed_.notify_all();
    }

    /* 障壁は 1 回だけ働きます。同じ障壁を再び置く場合も、前回の到着を消してから置きます。 */
    void arm(const simulated_gate gate, const watch_role role)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        gate_state &state = gates_[std::make_pair(gate, role)];

        state.armed = true;
        state.arrived = false;
        state.released = false;
    }

    bool wait_arrived(const simulated_gate gate, const watch_role role)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        gate_state &state = gates_[std::make_pair(gate, role)];

        return changed_.wait_for(lock, kSynchronizationLimit, [&]() { return state.arrived; });
    }

    void release(const simulated_gate gate, const watch_role role)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        gates_[std::make_pair(gate, role)].released = true;
        changed_.notify_all();
    }

    /* 失敗時に止まったスレッドを回収するため、すべての障壁を開けます。 */
    void open_all_gates()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        gates_opened_ = true;
        changed_.notify_all();
    }

    size_t mark()
    {
        std::lock_guard<std::mutex> lock(mutex_);

        return calls_.size();
    }

    bool wait_until(const std::function<bool(const simulated_calls &)> &predicate)
    {
        std::unique_lock<std::mutex> lock(mutex_);

        return changed_.wait_for(lock, kSynchronizationLimit, [&]() { return predicate(calls_); });
    }

    simulated_calls snapshot()
    {
        std::lock_guard<std::mutex> lock(mutex_);

        return calls_;
    }

    void record(const simulated_call_kind kind)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        simulated_call call;

        call.kind = kind;
        call.role = s_current_watch_role;
        call.returned = true;
        calls_.push_back(call);
        changed_.notify_all();
    }

  private:
    struct gate_state
    {
        bool armed = false;
        bool arrived = false;
        bool released = false;
    };

    WSAEVENT create_event()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const WSAEVENT event = reinterpret_cast<WSAEVENT>(static_cast<uintptr_t>(0x1000U + created_.size()));

        created_.push_back(event);
        signaled_[event] = false;

        return event;
    }

    void select_event(const WSAEVENT event)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        if (event != nullptr)
        {
            shared_ = event;
        }
    }

    void change_event(const simulated_call_kind kind, const WSAEVENT event, const bool signaled)
    {
        std::lock_guard<std::mutex> lock(mutex_);
        simulated_call call;

        call.kind = kind;
        call.role = s_current_watch_role;
        call.event = event;
        call.returned = true;
        signaled_[event] = signaled;
        calls_.push_back(call);
        changed_.notify_all();
    }

    HANDLE create_timer()
    {
        std::lock_guard<std::mutex> lock(mutex_);
        const HANDLE timer = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x9000U + created_timer_count_));

        ++created_timer_count_;
        timer_due_ms_[timer] = 0U;

        return timer;
    }

    /* 相対時間 (100 ナノ秒単位の負の値) を、切り上げたミリ秒で記録します。 */
    BOOL set_timer(const HANDLE timer, const LARGE_INTEGER due_time)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        timer_due_ms_[timer] = static_cast<DWORD>((-due_time.QuadPart + 9999) / 10000);

        return TRUE;
    }

    bool close_timer(const HANDLE handle)
    {
        std::lock_guard<std::mutex> lock(mutex_);

        return timer_due_ms_.erase(handle) != 0U;
    }

    /* 末尾のタイマーを除いたイベントの待機として模擬し、見回りの間隔より先に時間が過ぎた場合はタイマーの添字を返します。 */
    DWORD wait_handles(const DWORD count, const HANDLE *handles, const DWORD interval_ms)
    {
        DWORD event_count = count;
        DWORD limit_ms = interval_ms;
        bool timer_first = false;

        {
            std::lock_guard<std::mutex> lock(mutex_);
            const auto timer = timer_due_ms_.find(handles[count - 1U]);

            if (timer != timer_due_ms_.end())
            {
                --event_count;
                if (timer->second <= interval_ms)
                {
                    limit_ms = timer->second;
                    timer_first = true;
                }
            }
        }

        const DWORD result = wait_events(event_count, handles, limit_ms);

        return (result == WSA_WAIT_TIMEOUT && timer_first) ? (WAIT_OBJECT_0 + event_count) : result;
    }

    DWORD wait_events(const DWORD count, const WSAEVENT *events, const DWORD timeout_ms)
    {
        const watch_role role = s_current_watch_role;

        pass_gate(timeout_ms == 0U ? simulated_gate::ZERO_WAIT : simulated_gate::BEFORE_BLOCKING_WAIT, role);

        std::unique_lock<std::mutex> lock(mutex_);
        simulated_call call;
        const size_t index = calls_.size();

        call.kind = timeout_ms == 0U ? simulated_call_kind::ZERO_WAIT : simulated_call_kind::BLOCKING_WAIT;
        call.role = role;
        call.events.assign(events, events + count);
        call.timeout_ms = timeout_ms;
        calls_.push_back(call);
        changed_.notify_all();

        DWORD result = first_signaled_locked(count, events);

        if (result == WSA_WAIT_TIMEOUT && timeout_ms != 0U)
        {
            const DWORD limit_ms = honor_timeout_ ? timeout_ms : kSimulatedWaitGuardMs;
            const bool woke = changed_.wait_for(lock, std::chrono::milliseconds(limit_ms), [&]()
                                                { return first_signaled_locked(count, events) != WSA_WAIT_TIMEOUT; });

            result = woke ? first_signaled_locked(count, events) : WSA_WAIT_TIMEOUT;
            calls_[index].timed_out = !woke;
        }

        calls_[index].result = result;
        calls_[index].returned = true;
        changed_.notify_all();

        return result;
    }

    /* WSAEnumNetworkEvents と同じく、記録の取り出しと E_s のリセットを 1 回の呼び出しで行います。 */
    int enumerate(const WSAEVENT event, LPWSANETWORKEVENTS network_events)
    {
        const watch_role role = s_current_watch_role;

        pass_gate(simulated_gate::ENUMERATE, role);

        std::lock_guard<std::mutex> lock(mutex_);
        simulated_call call;

        std::memset(network_events, 0, sizeof(*network_events));
        network_events->lNetworkEvents = pending_network_events_;
        pending_network_events_ = 0;
        signaled_[event] = false;
        call.kind = simulated_call_kind::ENUMERATE;
        call.role = role;
        call.event = event;
        call.network_events = network_events->lNetworkEvents;
        call.returned = true;
        calls_.push_back(call);
        changed_.notify_all();

        return 0;
    }

    void pass_gate(const simulated_gate gate, const watch_role role)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        gate_state &state = gates_[std::make_pair(gate, role)];

        if (gates_opened_ || !state.armed)
        {
            return;
        }

        state.armed = false;
        state.arrived = true;
        changed_.notify_all();
        changed_.wait(lock, [&]() { return state.released || gates_opened_; });
        state.released = false;
    }

    DWORD first_signaled_locked(const DWORD count, const WSAEVENT *events)
    {
        for (DWORD index = 0U; index < count; ++index)
        {
            if (signaled_[events[index]])
            {
                return WSA_WAIT_EVENT_0 + index;
            }
        }

        return WSA_WAIT_TIMEOUT;
    }

    const bool honor_timeout_;
    std::mutex mutex_;
    std::condition_variable changed_;
    std::vector<WSAEVENT> created_;
    std::map<WSAEVENT, bool> signaled_;
    std::map<HANDLE, DWORD> timer_due_ms_;
    uintptr_t created_timer_count_ = 0U;
    std::map<std::pair<simulated_gate, watch_role>, gate_state> gates_;
    bool gates_opened_ = false;
    WSAEVENT shared_ = nullptr;
    long pending_network_events_ = 0;
    simulated_calls calls_;
};

/* 待機のスレッドを役割付きで起動し、テストの途中で失敗しても障壁と解除で回収します。 */
class watch_thread_group
{
  public:
    watch_thread_group(winsock_event_simulator &simulator, std::vector<cplat_socket_wait_cancel *> cancels)
        : simulator_(simulator), cancels_(std::move(cancels))
    {
    }

    ~watch_thread_group()
    {
        bool running = false;

        for (const std::thread &thread : threads_)
        {
            running = running || thread.joinable();
        }
        if (running)
        {
            simulator_.open_all_gates();
            for (cplat_socket_wait_cancel *cancel : cancels_)
            {
                /* 回収のための通知で、有効なオブジェクトでは常に成功します。 */
                (void)cplat_socket_wait_cancel_signal(cancel, nullptr);
            }
        }
        join_all();
    }

    watch_thread_group(const watch_thread_group &) = delete;
    watch_thread_group &operator=(const watch_thread_group &) = delete;

    void start(const watch_role role, std::function<void()> body)
    {
        threads_.emplace_back(
            [this, role, body]()
            {
                s_current_watch_role = role;
                body();
                simulator_.record(simulated_call_kind::FINISHED);
            });
    }

    void join_all()
    {
        for (std::thread &thread : threads_)
        {
            if (thread.joinable())
            {
                thread.join();
            }
        }
    }

  private:
    winsock_event_simulator &simulator_;
    std::vector<cplat_socket_wait_cancel *> cancels_;
    std::vector<std::thread> threads_;
};

size_t count_calls(const simulated_calls &calls, const simulated_call_kind kind, const watch_role role,
                   const size_t from = 0U)
{
    size_t count = 0U;

    for (size_t index = from; index < calls.size(); ++index)
    {
        if (calls[index].kind == kind && calls[index].role == role)
        {
            ++count;
        }
    }

    return count;
}

size_t count_event_calls(const simulated_calls &calls, const simulated_call_kind kind, const watch_role role,
                         const WSAEVENT event, const size_t from = 0U)
{
    size_t count = 0U;

    for (size_t index = from; index < calls.size(); ++index)
    {
        if (calls[index].kind == kind && calls[index].role == role && calls[index].event == event)
        {
            ++count;
        }
    }

    return count;
}

/* 見つからない場合は calls.size() を返します。 */
size_t find_call(const simulated_calls &calls, const simulated_call_kind kind, const watch_role role,
                 const size_t from = 0U)
{
    for (size_t index = from; index < calls.size(); ++index)
    {
        if (calls[index].kind == kind && calls[index].role == role)
        {
            return index;
        }
    }

    return calls.size();
}

size_t find_event_call(const simulated_calls &calls, const simulated_call_kind kind, const watch_role role,
                       const WSAEVENT event, const size_t from = 0U)
{
    for (size_t index = from; index < calls.size(); ++index)
    {
        if (calls[index].kind == kind && calls[index].role == role && calls[index].event == event)
        {
            return index;
        }
    }

    return calls.size();
}

bool is_blocked(const simulated_calls &calls, const watch_role role)
{
    for (size_t index = calls.size(); index > 0U; --index)
    {
        const simulated_call &call = calls[index - 1U];

        if (call.kind == simulated_call_kind::BLOCKING_WAIT && call.role == role)
        {
            return !call.returned;
        }
    }

    return false;
}

bool has_finished(const simulated_calls &calls, const watch_role role, const size_t from = 0U)
{
    return find_call(calls, simulated_call_kind::FINISHED, role, from) < calls.size();
}

size_t count_guard_timeouts(const simulated_calls &calls)
{
    size_t count = 0U;

    for (const simulated_call &call : calls)
    {
        if (call.kind == simulated_call_kind::BLOCKING_WAIT && call.returned && call.timed_out)
        {
            ++count;
        }
    }

    return count;
}

/* 最初の待機を起こしたイベントを返します。待機がない場合と時間切れの場合は nullptr を返します。 */
WSAEVENT first_woken_event(const simulated_calls &calls, const watch_role role, const size_t from = 0U)
{
    const size_t index = find_call(calls, simulated_call_kind::BLOCKING_WAIT, role, from);

    if (index >= calls.size() || !calls[index].returned || calls[index].result == WSA_WAIT_TIMEOUT)
    {
        return nullptr;
    }

    const DWORD offset = calls[index].result - WSA_WAIT_EVENT_0;

    return offset < calls[index].events.size() ? calls[index].events[offset] : nullptr;
}

/* 最初の列挙が返したネットワーク イベントを返します。列挙がない場合は -1 を返します。 */
long first_network_events(const simulated_calls &calls, const watch_role role, const size_t from = 0U)
{
    const size_t index = find_call(calls, simulated_call_kind::ENUMERATE, role, from);

    return index < calls.size() ? calls[index].network_events : -1L;
}

/* 列挙のあとに、同じ役割の待機が始まって戻っていないことを判定します。 */
bool is_blocked_after_enumeration(const simulated_calls &calls, const watch_role role, const size_t from)
{
    const size_t enumeration = find_call(calls, simulated_call_kind::ENUMERATE, role, from);

    return enumeration < calls.size() &&
           find_call(calls, simulated_call_kind::BLOCKING_WAIT, role, enumeration) < calls.size() &&
           is_blocked(calls, role);
}

} // namespace

// 送信側が E_w をリセットして待機の直前で止まる間に受信側が FD_WRITE を取得しても、送信側が E_w で起床することの確認
TEST_F(socketWatchTest, watch_writer_wakes_by_write_event_set_by_reader)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    cplat_socket_wait_cancel *reader_cancel = nullptr;
    cplat_socket_wait_cancel *writer_cancel = nullptr;
    // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
    // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {0U};
    const char payload[] = "x";
    size_t sent = 0U;
    std::atomic<int> actual_ret_writer{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_reader{CPLAT_ERR_UNKNOWN};
    watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0)).WillOnce(Return(SOCKET_ERROR));

    // Act
    const int actual_ret_send = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    simulator.arm(simulated_gate::BEFORE_BLOCKING_WAIT,
                  watch_role::WRITER); // [手順] - 送信側の待機の直前に障壁を置く。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
    // [状態確認] - 送信側の待機の直前の障壁を待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::BEFORE_BLOCKING_WAIT, watch_role::WRITER));
    simulator.inject(FD_WRITE); // [手順] - E_s へ FD_WRITE を通知する。
    threads.start(watch_role::READER,
                  [&]()
                  {
                      actual_ret_reader.store(cplat_socket_watch_wait_readable_multi(
                          watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), ready, nullptr));
                  }); // [手順] - 受信側のスレッドで cplat_socket_watch_wait_readable_multi() を呼び出す。
    // [状態確認] - 受信側の列挙の後の再待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until([](const simulated_calls &calls)
                                     { return is_blocked_after_enumeration(calls, watch_role::READER, 0U); }));
    simulator.release(simulated_gate::BEFORE_BLOCKING_WAIT, watch_role::WRITER); // [手順] - 送信側の待機を開始させる。
    // [状態確認] - 送信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return has_finished(calls, watch_role::WRITER); }));
    const simulated_calls calls = simulator.snapshot(); // [手順] - 受信側の待機中に呼び出しの記録を取り出す。
    const int actual_ret_signal = cplat_socket_wait_cancel_signal(
        reader_cancel,
        nullptr);       // [手順] - 受信側の解除のオブジェクトを指定して cplat_socket_wait_cancel_signal() を呼び出す。
    threads.join_all(); // [手順] - 両方のスレッドの終了を待つ。

    // Assert
    // [確認_正常系] - cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send);
    // [確認_正常系] - 送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writer.load());
    // [確認_正常系] - 受信側の first_network_events() の戻り値が FD_WRITE であること。(受信側が FD_WRITE を取得したことの確認)
    EXPECT_EQ(FD_WRITE, first_network_events(calls, watch_role::READER));
    // [確認_正常系] - 受信側が E_w を設定した回数を数える count_event_calls() の戻り値が 1 であること。
    EXPECT_EQ(1U, count_event_calls(calls, simulated_call_kind::SET_EVENT, watch_role::READER, events.write));
    // [確認_正常系] - 受信側が E_w をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::READER, events.write));
    // [確認_正常系] - 送信側が E_r をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::WRITER, events.read));
    // [確認_正常系] - 送信側の待機を数える count_calls() の戻り値が 1 であること。
    EXPECT_EQ(1U, count_calls(calls, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER));
    // [確認_正常系] - 送信側の first_woken_event() の戻り値が events.write と一致すること。(待機の開始直後に E_w で起床したことの確認)
    EXPECT_EQ(events.write, first_woken_event(calls, watch_role::WRITER));
    // [確認_正常系] - 送信側の列挙を数える count_calls() の戻り値が 0 であること。(受信側が保存した送信可能で戻ったことの確認)
    EXPECT_EQ(0U, count_calls(calls, simulated_call_kind::ENUMERATE, watch_role::WRITER));
    // [確認_正常系] - 受信側の is_blocked() の戻り値が true であること。(受信側が FD_WRITE の取得の後に再び待機したことの確認)
    EXPECT_TRUE(is_blocked(calls, watch_role::READER));
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls));
    // [確認_正常系] - cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_signal);
    // [確認_正常系] - 受信側の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret_reader.load());

    // Cleanup
    cplat_socket_watch_detach(watch);
    cplat_socket_wait_cancel_dispose(writer_cancel);
    cplat_socket_wait_cancel_dispose(reader_cancel);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 受信側が E_r をリセットして待機の直前で止まる間に送信側が FD_READ または FD_ACCEPT を取得しても、受信側が E_r で起床することの確認
TEST_F(socketWatchTest, watch_reader_wakes_by_read_event_set_by_writer)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    const long notifications[] = {FD_READ, FD_ACCEPT}; // [状態] - 受信側の通知として FD_READ と FD_ACCEPT を用意する。
    const char payload[] = "x";
    int actual_ret_send[2] = {0};
    int actual_ret_reader[2] = {0};
    int actual_ret_writer[2] = {0};
    int actual_ret_signal[2] = {0};
    unsigned char ready[2] = {0U};
    watch_events events[2];
    simulated_calls calls[2];

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0)).Times(2).WillRepeatedly(Return(SOCKET_ERROR));

    // Act
    for (size_t index = 0U; index < 2U; ++index)
    {
        cplat_socket_wait_cancel *reader_cancel = nullptr;
        cplat_socket_wait_cancel *writer_cancel = nullptr;
        // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
        // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
        cplat_socket_watch *watch = nullptr;
        // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
        events[index] = simulator.latest_watch_events(); // [手順] - 登録の E_s、E_r、E_w を取り出す。
        const size_t from = simulator.mark();            // [手順] - この反復の呼び出しの記録の開始位置を控える。
        cplat_socket_watch *watches[] = {watch};
        unsigned char ready_once[] = {0U};
        size_t sent = 0U;
        std::atomic<int> reader_ret{CPLAT_ERR_UNKNOWN};
        std::atomic<int> writer_ret{CPLAT_ERR_UNKNOWN};
        {
            watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

            actual_ret_send[index] = cplat_socket_watch_send(
                watch, payload, 1U, &sent,
                nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
            simulator.arm(simulated_gate::BEFORE_BLOCKING_WAIT,
                          watch_role::READER); // [手順] - 受信側の待機の直前に障壁を置く。
            threads.start(
                watch_role::READER,
                [&]()
                {
                    reader_ret.store(cplat_socket_watch_wait_readable_multi(
                        watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), ready_once, nullptr));
                }); // [手順] - 受信側のスレッドで cplat_socket_watch_wait_readable_multi() を呼び出す。
            // [状態確認] - 受信側の待機の直前の障壁を待つ simulator.wait_arrived() の戻り値が true であること。
            ASSERT_TRUE(simulator.wait_arrived(simulated_gate::BEFORE_BLOCKING_WAIT, watch_role::READER));
            simulator.inject(notifications[index]); // [手順] - E_s へ FD_READ または FD_ACCEPT を通知する。
            threads.start(watch_role::WRITER,
                          [&]()
                          {
                              writer_ret.store(cplat_socket_watch_wait_writable(
                                  watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                          }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
            // [状態確認] - 送信側の列挙の後の再待機を待つ simulator.wait_until() の戻り値が true であること。
            ASSERT_TRUE(
                simulator.wait_until([from](const simulated_calls &recorded)
                                     { return is_blocked_after_enumeration(recorded, watch_role::WRITER, from); }));
            simulator.release(simulated_gate::BEFORE_BLOCKING_WAIT,
                              watch_role::READER); // [手順] - 受信側の待機を開始させる。
            // [状態確認] - 受信側の終了を待つ simulator.wait_until() の戻り値が true であること。
            ASSERT_TRUE(simulator.wait_until([from](const simulated_calls &recorded)
                                             { return has_finished(recorded, watch_role::READER, from); }));
            const simulated_calls recorded =
                simulator.snapshot(); // [手順] - 送信側の待機中に呼び出しの記録を取り出す。
            calls[index].assign(recorded.begin() + static_cast<std::ptrdiff_t>(from),
                                recorded.end()); // [手順] - この反復の記録だけを残す。
            actual_ret_signal[index] = cplat_socket_wait_cancel_signal(
                writer_cancel,
                nullptr); // [手順] - 送信側の解除のオブジェクトを指定して cplat_socket_wait_cancel_signal() を呼び出す。
            threads.join_all(); // [手順] - 両方のスレッドの終了を待つ。
        }
        actual_ret_reader[index] = reader_ret.load(); // [手順] - 受信側の戻り値を残す。
        actual_ret_writer[index] = writer_ret.load(); // [手順] - 送信側の戻り値を残す。
        ready[index] = ready_once[0];                 // [手順] - 受信側の受信可能の出力を残す。
        cplat_socket_watch_detach(watch);             // [手順] - この反復の登録を cplat_socket_watch_detach() で解く。
        cplat_socket_wait_cancel_dispose(
            writer_cancel); // [手順] - 送信側の解除のオブジェクトを cplat_socket_wait_cancel_dispose() で解放する。
        cplat_socket_wait_cancel_dispose(
            reader_cancel); // [手順] - 受信側の解除のオブジェクトを cplat_socket_wait_cancel_dispose() で解放する。
    }

    // Assert
    for (size_t index = 0U; index < 2U; ++index)
    {
        // [確認_正常系 回数=2] - actual_ret_send[index] が CPLAT_ERR_WOULD_BLOCK であること。
        EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send[index]);
        // [確認_正常系 回数=2] - 送信側の first_network_events() の戻り値が notifications[index] と一致すること。(送信側が受信側の通知を取得したことの確認)
        EXPECT_EQ(notifications[index], first_network_events(calls[index], watch_role::WRITER));
        // [確認_正常系 回数=2] - 送信側が E_r を設定した回数を数える count_event_calls() の戻り値が 1 であること。
        EXPECT_EQ(1U, count_event_calls(calls[index], simulated_call_kind::SET_EVENT, watch_role::WRITER,
                                        events[index].read));
        // [確認_正常系 回数=2] - 送信側が E_r をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
        EXPECT_EQ(0U, count_event_calls(calls[index], simulated_call_kind::RESET_EVENT, watch_role::WRITER,
                                        events[index].read));
        // [確認_正常系 回数=2] - 受信側が E_w をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
        EXPECT_EQ(0U, count_event_calls(calls[index], simulated_call_kind::RESET_EVENT, watch_role::READER,
                                        events[index].write));
        // [確認_正常系 回数=2] - actual_ret_reader[index] が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret_reader[index]);
        // [確認_正常系 回数=2] - ready[index] が 1 であること。(送信側が pending を消費しないことの確認)
        EXPECT_EQ(1U, ready[index]);
        // [確認_正常系 回数=2] - 受信側の待機を数える count_calls() の戻り値が 1 であること。
        EXPECT_EQ(1U, count_calls(calls[index], simulated_call_kind::BLOCKING_WAIT, watch_role::READER));
        // [確認_正常系 回数=2] - 受信側の first_woken_event() の戻り値が events[index].read と一致すること。(待機の開始直後に E_r で起床したことの確認)
        EXPECT_EQ(events[index].read, first_woken_event(calls[index], watch_role::READER));
        // [確認_正常系 回数=2] - 受信側の列挙を数える count_calls() の戻り値が 0 であること。(送信側が保存した受信の通知で戻ったことの確認)
        EXPECT_EQ(0U, count_calls(calls[index], simulated_call_kind::ENUMERATE, watch_role::READER));
        // [確認_正常系 回数=2] - 送信側の is_blocked() の戻り値が true であること。(送信側が通知の取得の後に再び待機したことの確認)
        EXPECT_TRUE(is_blocked(calls[index], watch_role::WRITER));
        // [確認_正常系 回数=2] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
        EXPECT_EQ(0U, count_guard_timeouts(calls[index]));
        // [確認_正常系 回数=2] - actual_ret_signal[index] が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret_signal[index]);
        // [確認_正常系 回数=2] - actual_ret_writer[index] が CPLAT_ERR_CANCELED であること。
        EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret_writer[index]);
    }
}
// [サブ手順参照 名前=socketTest.TearDown]

// 一方の方向だけが待機して他方向の通知を取得した後に、他方向が待機を始めても通知を失わないことの確認
TEST_F(socketWatchTest, watch_later_direction_uses_notification_taken_by_other_direction)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    cplat_socket_wait_cancel *reader_cancel = nullptr;
    cplat_socket_wait_cancel *writer_cancel = nullptr;
    // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
    // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    cplat_socket_watch *watches[] = {watch};
    unsigned char reader_ready[] = {0U};
    unsigned char later_ready[] = {0U};
    const char payload[] = "x";
    size_t sent = 0U;
    std::atomic<int> actual_ret_reader{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_writer{CPLAT_ERR_UNKNOWN};
    watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0)).Times(2).WillRepeatedly(Return(SOCKET_ERROR));

    // Act
    const int actual_ret_send_first = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    threads.start(
        watch_role::READER,
        [&]()
        {
            actual_ret_reader.store(cplat_socket_watch_wait_readable_multi(
                watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), reader_ready, nullptr));
        }); // [手順] - 受信側のスレッドで cplat_socket_watch_wait_readable_multi() を呼び出す。
    // [状態確認] - 受信側の待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return is_blocked(calls, watch_role::READER); }));
    const size_t from_write = simulator.mark(); // [手順] - FD_WRITE の通知の前の記録の位置を控える。
    simulator.inject(FD_WRITE);                 // [手順] - E_s へ FD_WRITE を通知する。
    // [状態確認] - 受信側の列挙の後の再待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until([from_write](const simulated_calls &calls)
                                     { return is_blocked_after_enumeration(calls, watch_role::READER, from_write); }));
    // [手順] - 受信側が FD_WRITE を取得した後に、送信側として cplat_socket_watch_wait_writable() を呼び出す。
    const int actual_ret_writer_later =
        cplat_socket_watch_wait_writable(watch, nullptr, cplat_test_timespan_from_milliseconds(10000), nullptr);
    const simulated_calls calls_write = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。
    const int actual_ret_signal_reader = cplat_socket_wait_cancel_signal(
        reader_cancel,
        nullptr); // [手順] - 受信側の解除のオブジェクトを指定して cplat_socket_wait_cancel_signal() を呼び出す。
    // [状態確認] - 受信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return has_finished(calls, watch_role::READER); }));

    // Assert
    // [確認_正常系] - 1 回目の cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send_first);
    // [確認_正常系] - 受信側の first_network_events() の戻り値が FD_WRITE であること。(受信側が他方向の通知を取得したことの確認)
    EXPECT_EQ(FD_WRITE, first_network_events(calls_write, watch_role::READER, from_write));
    // [確認_正常系] - 受信側が E_w を設定した回数を数える count_event_calls() の戻り値が 1 であること。
    EXPECT_EQ(1U, count_event_calls(calls_write, simulated_call_kind::SET_EVENT, watch_role::READER, events.write,
                                    from_write));
    // [確認_正常系] - 後から待機を始めた cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writer_later);
    // [確認_正常系] - 後から始めた送信側の待機を数える count_calls() の戻り値が 0 であること。(ロック内の状態の確認で待たずに戻ったことの確認)
    EXPECT_EQ(0U, count_calls(calls_write, simulated_call_kind::BLOCKING_WAIT, watch_role::MAIN, from_write));
    // [確認_正常系] - 後から始めた送信側の列挙を数える count_calls() の戻り値が 0 であること。
    EXPECT_EQ(0U, count_calls(calls_write, simulated_call_kind::ENUMERATE, watch_role::MAIN, from_write));
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls_write));
    // [確認_正常系] - 受信側の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_signal_reader);
    // [確認_正常系] - 受信側の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret_reader.load());

    // Act_2
    const int actual_ret_send_second = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して、もう一度 cplat_socket_watch_send() を呼び出す。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
    // [状態確認] - 送信側の待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return is_blocked(calls, watch_role::WRITER); }));
    const size_t from_read = simulator.mark(); // [手順] - FD_READ の通知の前の記録の位置を控える。
    simulator.inject(FD_READ);                 // [手順] - E_s へ FD_READ を通知する。
    // [状態確認] - 送信側の列挙の後の再待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until([from_read](const simulated_calls &calls)
                                     { return is_blocked_after_enumeration(calls, watch_role::WRITER, from_read); }));
    const int actual_ret_reader_later = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), later_ready, nullptr);
    const simulated_calls calls_read = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。
    const int actual_ret_signal_writer = cplat_socket_wait_cancel_signal(
        writer_cancel,
        nullptr);       // [手順] - 送信側の解除のオブジェクトを指定して cplat_socket_wait_cancel_signal() を呼び出す。
    threads.join_all(); // [手順] - スレッドの終了を待つ。

    // Assert_2
    // [確認_正常系] - 2 回目の cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send_second);
    // [確認_正常系] - 送信側の first_network_events() の戻り値が FD_READ であること。(送信側が他方向の通知を取得したことの確認)
    EXPECT_EQ(FD_READ, first_network_events(calls_read, watch_role::WRITER, from_read));
    // [確認_正常系] - 送信側が E_r を設定した回数を数える count_event_calls() の戻り値が 1 であること。
    EXPECT_EQ(
        1U, count_event_calls(calls_read, simulated_call_kind::SET_EVENT, watch_role::WRITER, events.read, from_read));
    // [確認_正常系] - 後から待機を始めた cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reader_later);
    EXPECT_EQ(1U, later_ready[0]); // [確認_正常系] - later_ready[0] が 1 であること。
    // [確認_正常系] - 後から始めた受信側の待機を数える count_calls() の戻り値が 0 であること。(ロック内の状態の確認で待たずに戻ったことの確認)
    EXPECT_EQ(0U, count_calls(calls_read, simulated_call_kind::BLOCKING_WAIT, watch_role::MAIN, from_read));
    // [確認_正常系] - 後から始めた受信側の列挙を数える count_calls() の戻り値が 0 であること。
    EXPECT_EQ(0U, count_calls(calls_read, simulated_call_kind::ENUMERATE, watch_role::MAIN, from_read));
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls_read));
    // [確認_正常系] - 送信側の cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_signal_writer);
    // [確認_正常系] - 送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret_writer.load());

    // Cleanup
    cplat_socket_watch_detach(watch);
    cplat_socket_wait_cancel_dispose(writer_cancel);
    cplat_socket_wait_cancel_dispose(reader_cancel);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 両方向が E_s で起床し、後続側の列挙が空になる順でも、後続側が待機を続けることの確認
TEST_F(socketWatchTest, watch_follower_keeps_waiting_after_empty_enumeration)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    cplat_socket_wait_cancel *reader_cancel = nullptr;
    cplat_socket_wait_cancel *writer_cancel = nullptr;
    // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
    // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {0U};
    const char payload[] = "x";
    size_t sent = 0U;
    std::atomic<int> actual_ret_reader{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_writer{CPLAT_ERR_UNKNOWN};
    watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0)).WillOnce(Return(SOCKET_ERROR));

    // Act
    const int actual_ret_send = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    threads.start(watch_role::READER,
                  [&]()
                  {
                      actual_ret_reader.store(cplat_socket_watch_wait_readable_multi(
                          watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), ready, nullptr));
                  }); // [手順] - 受信側のスレッドで cplat_socket_watch_wait_readable_multi() を呼び出す。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
    // [状態確認] - 両方向の待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until(
        [](const simulated_calls &calls)
        { return is_blocked(calls, watch_role::READER) && is_blocked(calls, watch_role::WRITER); }));
    const size_t from = simulator.mark();                         // [手順] - 通知の前の記録の位置を控える。
    simulator.arm(simulated_gate::ZERO_WAIT, watch_role::READER); // [手順] - 受信側の E_s の確認に障壁を置く。
    simulator.arm(simulated_gate::ZERO_WAIT, watch_role::WRITER); // [手順] - 送信側の E_s の確認に障壁を置く。
    simulator.arm(simulated_gate::ENUMERATE, watch_role::READER); // [手順] - 受信側の列挙に障壁を置く。
    simulator.inject(FD_READ);                                    // [手順] - E_s へ FD_READ を通知する。
    // [状態確認] - 受信側が E_s で起床したことを待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::ZERO_WAIT, watch_role::READER));
    // [状態確認] - 送信側が E_s で起床したことを待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::ZERO_WAIT, watch_role::WRITER));
    simulator.release(simulated_gate::ZERO_WAIT, watch_role::READER); // [手順] - 受信側に E_s を確認させる。
    // [状態確認] - 受信側の列挙の障壁を待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::ENUMERATE, watch_role::READER));
    simulator.release(simulated_gate::ZERO_WAIT,
                      watch_role::WRITER); // [手順] - 受信側の列挙の前に、送信側に E_s を確認させる。
    ASSERT_TRUE(simulator.wait_until(
        [from](const simulated_calls &calls)
        {
            const size_t index = find_call(calls, simulated_call_kind::ZERO_WAIT, watch_role::WRITER, from);
            return index < calls.size() && calls[index].returned;
        })); // [状態確認] - 送信側の E_s の確認を待つ simulator.wait_until() の戻り値が true であること。
    simulator.release(simulated_gate::ENUMERATE, watch_role::READER); // [手順] - 受信側の列挙を進める。
    ASSERT_TRUE(simulator.wait_until(
        [from](const simulated_calls &calls)
        {
            return has_finished(calls, watch_role::READER, from) &&
                   count_calls(calls, simulated_call_kind::ENUMERATE, watch_role::WRITER, from) == 1U &&
                   is_blocked(calls, watch_role::WRITER);
        })); // [状態確認] - 受信側の終了と送信側の再待機を待つ simulator.wait_until() の戻り値が true であること。
    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // [手順] - 送信側が待機を続ける間、100 [ms] 待つ。
    const simulated_calls calls = simulator.snapshot();          // [手順] - 送信側の待機中に呼び出しの記録を取り出す。
    const int actual_ret_signal = cplat_socket_wait_cancel_signal(
        writer_cancel,
        nullptr);       // [手順] - 送信側の解除のオブジェクトを指定して cplat_socket_wait_cancel_signal() を呼び出す。
    threads.join_all(); // [手順] - 両方のスレッドの終了を待つ。

    // Assert
    const size_t writer_zero_wait = find_call(calls, simulated_call_kind::ZERO_WAIT, watch_role::WRITER, from);
    const size_t reader_enumeration = find_call(calls, simulated_call_kind::ENUMERATE, watch_role::READER, from);
    const size_t writer_enumeration = find_call(calls, simulated_call_kind::ENUMERATE, watch_role::WRITER, from);
    const size_t writer_wait = find_call(calls, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER, from);
    const bool writer_wait_found = writer_wait < calls.size();
    const bool writer_waits_own_events = writer_wait_found && calls[writer_wait].events.size() == 3U &&
                                         calls[writer_wait].events[1] == events.write &&
                                         calls[writer_wait].events[2] == events.shared;
    // [確認_正常系] - cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send);
    ASSERT_LT(writer_zero_wait, calls.size()); // [確認_正常系] - writer_zero_wait が calls.size() より小さいこと。
    // [確認_正常系] - calls[writer_zero_wait].result が WSA_WAIT_EVENT_0 であること。(送信側も E_s の通知を観測したことの確認)
    EXPECT_EQ(WSA_WAIT_EVENT_0, calls[writer_zero_wait].result);
    // [確認_正常系] - writer_zero_wait が reader_enumeration より小さいこと。(送信側の確認が受信側の列挙より前であることの確認)
    EXPECT_LT(writer_zero_wait, reader_enumeration);
    // [確認_正常系] - reader_enumeration が writer_enumeration より小さいこと。(列挙がロックで直列化されたことの確認)
    ASSERT_LT(reader_enumeration, writer_enumeration);
    ASSERT_LT(writer_enumeration, calls.size()); // [確認_正常系] - writer_enumeration が calls.size() より小さいこと。
    // [確認_正常系] - calls[reader_enumeration].network_events が FD_READ であること。
    EXPECT_EQ(FD_READ, calls[reader_enumeration].network_events);
    // [確認_正常系] - calls[writer_enumeration].network_events が 0 であること。(後続側の列挙が空であることの確認)
    EXPECT_EQ(0, calls[writer_enumeration].network_events);
    // [確認_正常系] - 受信側の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reader.load());
    EXPECT_EQ(1U, ready[0]); // [確認_正常系] - ready[0] が 1 であること。
    // [確認_正常系] - 送信側が E_w をリセットした回数を数える count_event_calls() の戻り値が 1 であること。(空の列挙の後に自分のイベントをリセットしたことの確認)
    EXPECT_EQ(1U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::WRITER, events.write, from));
    // [確認_正常系] - 送信側が E_r をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::WRITER, events.read));
    // [確認_正常系] - 通知の後の送信側の待機を数える count_calls() の戻り値が 1 であること。(空回りせずに待機を続けたことの確認)
    EXPECT_EQ(1U, count_calls(calls, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER, from));
    // [確認_正常系] - writer_waits_own_events が true であること。(送信側が解除、E_w、E_s を待ち続けたことの確認)
    EXPECT_TRUE(writer_waits_own_events);
    // [確認_正常系] - 送信側の is_blocked() の戻り値が true であること。
    EXPECT_TRUE(is_blocked(calls, watch_role::WRITER));
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls));
    // [確認_正常系] - cplat_socket_wait_cancel_signal() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_signal);
    // [確認_正常系] - 送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret_writer.load());

    // Cleanup
    cplat_socket_watch_detach(watch);
    cplat_socket_wait_cancel_dispose(writer_cancel);
    cplat_socket_wait_cancel_dispose(reader_cancel);
}
// [サブ手順参照 名前=socketTest.TearDown]

// FD_READ だけの通知で、送信の待機がタイムアウト 0 の即時起床を反復しないことの確認
TEST_F(socketWatchTest, watch_write_wait_ignores_read_only_notification)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      true); // [状態] - Winsock のイベントを模擬し、待機は指定の時間で時間切れにする。
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    const char payload[] = "x";
    size_t sent = 0U;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 8 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0 を 3 回、50 と 100 ミリ秒を 2 回ずつ、120 ミリ秒を 1 回、順に返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(8)
        .WillRepeatedly(wait_timer_clock({0, 0, 0, 50000000, 50000000, 100000000, 100000000, 120000000}));

    // Act
    const int actual_ret_send = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    const size_t from = simulator.mark(); // [手順] - 通知の前の記録の位置を控える。
    simulator.inject(FD_READ);            // [手順] - E_s へ FD_READ を通知する。
    const int actual_ret_wait = cplat_socket_watch_wait_writable(
        watch, nullptr, cplat_test_timespan_from_milliseconds(120),
        nullptr); // [手順] - 120 [ms] を指定して cplat_socket_watch_wait_writable() を呼び出す。
    const simulated_calls calls = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。

    // Assert
    size_t blocking_waits = 0U;
    bool waits_own_events = true;
    bool waits_with_positive_timeout = true;
    bool waits_until_timeout = true;
    for (size_t index = from; index < calls.size(); ++index)
    {
        const simulated_call &call = calls[index];
        if (call.kind != simulated_call_kind::BLOCKING_WAIT)
        {
            continue;
        }
        ++blocking_waits;
        waits_own_events = waits_own_events && call.events.size() == 2U && call.events[0] == events.write &&
                           call.events[1] == events.shared;
        waits_with_positive_timeout = waits_with_positive_timeout && call.timeout_ms > 0U && call.timeout_ms <= 50U;
        waits_until_timeout = waits_until_timeout && call.timed_out;
    }
    const size_t zero_waits = count_calls(calls, simulated_call_kind::ZERO_WAIT, watch_role::MAIN, from);
    // [確認_正常系] - cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send);
    // [確認_正常系] - cplat_socket_watch_wait_writable() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_wait);
    // [確認_正常系] - 列挙を数える count_calls() の戻り値が 1 であること。(新しい通知のない E_s を列挙し直さないことの確認)
    EXPECT_EQ(1U, count_calls(calls, simulated_call_kind::ENUMERATE, watch_role::MAIN, from));
    // [確認_正常系] - first_network_events() の戻り値が FD_READ であること。
    EXPECT_EQ(FD_READ, first_network_events(calls, watch_role::MAIN, from));
    // [確認_正常系] - E_r を設定した回数を数える count_event_calls() の戻り値が 1 であること。
    EXPECT_EQ(1U, count_event_calls(calls, simulated_call_kind::SET_EVENT, watch_role::MAIN, events.read, from));
    // [確認_正常系] - E_w を設定した回数を数える count_event_calls() の戻り値が 0 であること。
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::SET_EVENT, watch_role::MAIN, events.write, from));
    // [確認_正常系] - E_r をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::MAIN, events.read, from));
    // [確認_正常系] - E_w をリセットした回数を数える count_event_calls() の戻り値が zero_waits と一致すること。(各反復の条件確認で自分のイベントだけをリセットしたことの確認)
    EXPECT_EQ(zero_waits,
              count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::MAIN, events.write, from));
    EXPECT_GE(blocking_waits, 1U); // [確認_正常系] - blocking_waits が 1 以上であること。
    // [確認_正常系] - blocking_waits が 5 以下であること。(120 [ms] の待機を最大 50 [ms] ずつに分けた回数で、即時起床の反復がないことの確認)
    EXPECT_LE(blocking_waits, 5U);
    // [確認_正常系] - zero_waits が blocking_waits + 1 と一致すること。(E_s の確認が反復ごとに 1 回だけであることの確認)
    EXPECT_EQ(blocking_waits + 1U, zero_waits);
    // [確認_正常系] - waits_own_events が true であること。(待機の対象が E_w と E_s だけであることの確認)
    EXPECT_TRUE(waits_own_events);
    // [確認_正常系] - waits_with_positive_timeout が true であること。(待機の時間が 0 でなく 50 [ms] 以下であることの確認)
    EXPECT_TRUE(waits_with_positive_timeout);
    // [確認_正常系] - waits_until_timeout が true であること。(どの待機もイベントで即時に起床しなかったことの確認)
    EXPECT_TRUE(waits_until_timeout);

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 全方向の列挙と状態の更新が同じ登録のロックの中で行われ、各方向が相手のイベントをリセットしないことの確認
TEST_F(socketWatchTest, watch_enumeration_and_state_update_share_watch_lock)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    cplat_socket_wait_cancel *reader_cancel = nullptr;
    cplat_socket_wait_cancel *writer_cancel = nullptr;
    // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
    // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {0U};
    const char payload[] = "x";
    size_t sent = 0U;
    size_t probe_sent = 0U;
    std::atomic<int> actual_ret_reader{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_writer{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_probe{CPLAT_ERR_UNKNOWN};
    watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - send() から 1 回目は SOCKET_ERROR、2 回目は呼び出しを記録して 1 を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0))
        .WillOnce(Return(SOCKET_ERROR))
        .WillOnce(
            [&](const char *, const int, const char *, SOCKET, const char *, int, int)
            {
                simulator.record(simulated_call_kind::SEND);
                return 1;
            });

    // Act
    const int actual_ret_send = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    threads.start(watch_role::READER,
                  [&]()
                  {
                      actual_ret_reader.store(cplat_socket_watch_wait_readable_multi(
                          watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), ready, nullptr));
                  }); // [手順] - 受信側のスレッドで cplat_socket_watch_wait_readable_multi() を呼び出す。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
    // [状態確認] - 両方向の待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until(
        [](const simulated_calls &calls)
        { return is_blocked(calls, watch_role::READER) && is_blocked(calls, watch_role::WRITER); }));
    const size_t from = simulator.mark();                         // [手順] - 通知の前の記録の位置を控える。
    simulator.arm(simulated_gate::ZERO_WAIT, watch_role::WRITER); // [手順] - 送信側の E_s の確認に障壁を置く。
    simulator.arm(simulated_gate::ENUMERATE, watch_role::READER); // [手順] - 受信側の列挙に障壁を置く。
    simulator.inject(FD_READ | FD_WRITE);                         // [手順] - E_s へ FD_READ と FD_WRITE を通知する。
    // [状態確認] - 受信側の列挙の障壁を待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::ENUMERATE, watch_role::READER));
    // [状態確認] - 送信側の E_s の確認の障壁を待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::ZERO_WAIT, watch_role::WRITER));
    threads.start(
        watch_role::PROBE,
        [&]()
        {
            actual_ret_probe.store(cplat_socket_watch_send(watch, payload, 1U, &probe_sent, nullptr));
        }); // [手順] - 受信側が列挙の中で止まっている間に、別のスレッドで cplat_socket_watch_send() を呼び出す。
    std::this_thread::sleep_for(
        std::chrono::milliseconds(100)); // [手順] - 送信の関数が登録のロックへ達するまで、100 [ms] 待つ。
    const simulated_calls calls_during_enumeration =
        simulator.snapshot();                                         // [手順] - 列挙の途中の呼び出しの記録を取り出す。
    simulator.release(simulated_gate::ENUMERATE, watch_role::READER); // [手順] - 受信側の列挙を進める。
    // [状態確認] - 受信側と送信の関数の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until(
        [](const simulated_calls &calls)
        { return has_finished(calls, watch_role::READER) && has_finished(calls, watch_role::PROBE); }));
    simulator.release(simulated_gate::ZERO_WAIT, watch_role::WRITER); // [手順] - 送信側に E_s を確認させる。
    // [状態確認] - 送信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return has_finished(calls, watch_role::WRITER); }));
    threads.join_all();                                 // [手順] - すべてのスレッドの終了を待つ。
    const simulated_calls calls = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。

    // Assert
    const size_t reader_enumeration = find_call(calls, simulated_call_kind::ENUMERATE, watch_role::READER, from);
    const size_t read_set =
        find_event_call(calls, simulated_call_kind::SET_EVENT, watch_role::READER, events.read, from);
    const size_t write_set =
        find_event_call(calls, simulated_call_kind::SET_EVENT, watch_role::READER, events.write, from);
    const size_t probe_send = find_call(calls, simulated_call_kind::SEND, watch_role::PROBE, from);
    // [確認_正常系] - 1 回目の cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send);
    // [確認_正常系] - 列挙の途中の送信を数える count_calls() の戻り値が 0 であること。(列挙の間は登録のロックで送信の関数が待たされたことの確認)
    EXPECT_EQ(0U, count_calls(calls_during_enumeration, simulated_call_kind::SEND, watch_role::PROBE, from));
    ASSERT_LT(reader_enumeration, calls.size()); // [確認_正常系] - reader_enumeration が calls.size() より小さいこと。
    // [確認_正常系] - calls[reader_enumeration].network_events が FD_READ | FD_WRITE であること。(全方向の通知を 1 回で列挙したことの確認)
    EXPECT_EQ(FD_READ | FD_WRITE, calls[reader_enumeration].network_events);
    EXPECT_LT(reader_enumeration, read_set);  // [確認_正常系] - reader_enumeration が read_set より小さいこと。
    EXPECT_LT(reader_enumeration, write_set); // [確認_正常系] - reader_enumeration が write_set より小さいこと。
    // [確認_正常系] - read_set が probe_send より小さいこと。(E_r の設定までをロックの中で終えたことの確認)
    EXPECT_LT(read_set, probe_send);
    // [確認_正常系] - write_set が probe_send より小さいこと。(E_w の設定までをロックの中で終えたことの確認)
    EXPECT_LT(write_set, probe_send);
    EXPECT_LT(probe_send, calls.size()); // [確認_正常系] - probe_send が calls.size() より小さいこと。
    // [確認_正常系] - 別のスレッドの cplat_socket_watch_send() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_probe.load());
    EXPECT_EQ(1U, probe_sent); // [確認_正常系] - probe_sent が 1 であること。
    // [確認_正常系] - 受信側の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reader.load());
    EXPECT_EQ(1U, ready[0]); // [確認_正常系] - ready[0] が 1 であること。
    // [確認_正常系] - 送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writer.load());
    // [確認_正常系] - 送信側の列挙を数える count_calls() の戻り値が 0 であること。(受信側の列挙で保存した送信可能で戻ったことの確認)
    EXPECT_EQ(0U, count_calls(calls, simulated_call_kind::ENUMERATE, watch_role::WRITER, from));
    // [確認_正常系] - 受信側が E_r をリセットした回数を数える count_event_calls() の戻り値が 1 以上であること。
    EXPECT_GE(count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::READER, events.read), 1U);
    // [確認_正常系] - 送信側が E_w をリセットした回数を数える count_event_calls() の戻り値が 1 以上であること。
    EXPECT_GE(count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::WRITER, events.write), 1U);
    // [確認_正常系] - 受信側が E_w をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::READER, events.write));
    // [確認_正常系] - 送信側が E_r をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(相手のイベントをリセットしないことの確認)
    EXPECT_EQ(0U, count_event_calls(calls, simulated_call_kind::RESET_EVENT, watch_role::WRITER, events.read));
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls));

    // Cleanup
    cplat_socket_watch_detach(watch);
    cplat_socket_wait_cancel_dispose(writer_cancel);
    cplat_socket_wait_cancel_dispose(reader_cancel);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 両方向の待機の開始後に FD_CLOSE だけを通知し、先行側が取得した後に後続側を再開しても、両方が終了を検出することの確認
TEST_F(socketWatchTest, watch_close_notification_reaches_both_directions)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    cplat_socket_wait_cancel *reader_cancel = nullptr;
    cplat_socket_wait_cancel *writer_cancel = nullptr;
    // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
    // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready[] = {0U};
    unsigned char ready_again[] = {0U};
    const char payload[] = "x";
    size_t sent = 0U;
    std::atomic<int> actual_ret_reader{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_writer{CPLAT_ERR_UNKNOWN};
    watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - send() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0)).WillOnce(Return(SOCKET_ERROR));

    // Act
    const int actual_ret_send = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    threads.start(watch_role::READER,
                  [&]()
                  {
                      actual_ret_reader.store(cplat_socket_watch_wait_readable_multi(
                          watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), ready, nullptr));
                  }); // [手順] - 受信側のスレッドで cplat_socket_watch_wait_readable_multi() を呼び出す。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
    // [状態確認] - 両方向の待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until(
        [](const simulated_calls &calls)
        { return is_blocked(calls, watch_role::READER) && is_blocked(calls, watch_role::WRITER); }));
    const size_t from = simulator.mark();                         // [手順] - 通知の前の記録の位置を控える。
    simulator.arm(simulated_gate::ZERO_WAIT, watch_role::WRITER); // [手順] - 送信側の E_s の確認に障壁を置く。
    simulator.inject(FD_CLOSE);                                   // [手順] - E_s へ FD_CLOSE だけを通知する。
    // [状態確認] - 送信側の E_s の確認の障壁を待つ simulator.wait_arrived() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_arrived(simulated_gate::ZERO_WAIT, watch_role::WRITER));
    // [状態確認] - 先行側の受信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until([from](const simulated_calls &calls)
                                     { return has_finished(calls, watch_role::READER, from); }));
    simulator.release(simulated_gate::ZERO_WAIT, watch_role::WRITER); // [手順] - 後続側の送信側を再開させる。
    // [状態確認] - 後続側の送信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until([from](const simulated_calls &calls)
                                     { return has_finished(calls, watch_role::WRITER, from); }));
    threads.join_all();                                 // [手順] - 両方のスレッドの終了を待つ。
    const simulated_calls calls = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。

    // Assert
    const size_t writer_zero_wait = find_call(calls, simulated_call_kind::ZERO_WAIT, watch_role::WRITER, from);
    // [確認_正常系] - cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send);
    // [確認_正常系] - 先行側の first_network_events() の戻り値が FD_CLOSE であること。
    EXPECT_EQ(FD_CLOSE, first_network_events(calls, watch_role::READER, from));
    // [確認_正常系] - 先行側が E_r を設定した回数を数える count_event_calls() の戻り値が 1 であること。
    EXPECT_EQ(1U, count_event_calls(calls, simulated_call_kind::SET_EVENT, watch_role::READER, events.read, from));
    // [確認_正常系] - 先行側が E_w を設定した回数を数える count_event_calls() の戻り値が 1 であること。(終了を両方向へ通知したことの確認)
    EXPECT_EQ(1U, count_event_calls(calls, simulated_call_kind::SET_EVENT, watch_role::READER, events.write, from));
    // [確認_正常系] - 先行側の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reader.load());
    EXPECT_EQ(1U, ready[0]);                   // [確認_正常系] - ready[0] が 1 であること。
    ASSERT_LT(writer_zero_wait, calls.size()); // [確認_正常系] - writer_zero_wait が calls.size() より小さいこと。
    // [確認_正常系] - calls[writer_zero_wait].result が WSA_WAIT_TIMEOUT であること。(後続側の再開時には E_s の通知が取得済みであることの確認)
    EXPECT_EQ(static_cast<DWORD>(WSA_WAIT_TIMEOUT), calls[writer_zero_wait].result);
    // [確認_正常系] - 後続側の列挙を数える count_calls() の戻り値が 0 であること。
    EXPECT_EQ(0U, count_calls(calls, simulated_call_kind::ENUMERATE, watch_role::WRITER, from));
    // [確認_正常系] - 再開後の後続側の待機を数える count_calls() の戻り値が 0 であること。(保存した終了の状態で戻ったことの確認)
    EXPECT_EQ(0U, count_calls(calls, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER, from));
    // [確認_正常系] - 後続側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writer.load());
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls));

    // Act_2
    const size_t from_again = simulator.mark(); // [手順] - 再度の待機の前の記録の位置を控える。
    const int actual_ret_read_again = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready_again,
        nullptr); // [手順] - 終了の取得後に、もう一度 cplat_socket_watch_wait_readable_multi() を呼び出す。
    const int actual_ret_write_again = cplat_socket_watch_wait_writable(
        watch, nullptr, cplat_test_timespan_from_milliseconds(10000),
        nullptr); // [手順] - 終了の取得後に、もう一度 cplat_socket_watch_wait_writable() を呼び出す。
    const simulated_calls calls_again = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。

    // Assert_2
    // [確認_正常系] - 再度の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_read_again);
    EXPECT_EQ(1U, ready_again[0]); // [確認_正常系] - ready_again[0] が 1 であること。
    // [確認_正常系] - 再度の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_write_again);
    // [確認_正常系] - 再度の待機の中の待機を数える count_calls() の戻り値が 0 であること。(終了の状態を片方の確認で消費しないことの確認)
    EXPECT_EQ(0U, count_calls(calls_again, simulated_call_kind::BLOCKING_WAIT, watch_role::MAIN, from_again));

    // Cleanup
    cplat_socket_watch_detach(watch);
    cplat_socket_wait_cancel_dispose(writer_cancel);
    cplat_socket_wait_cancel_dispose(reader_cancel);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 受信の通知の取得後の一部の受信と、送信の WSAEWOULDBLOCK と FD_WRITE の取得の前後で、状態と世代を更新して再び待機することの確認
TEST_F(socketWatchTest, watch_waits_rearm_after_partial_receive_and_write_generation_update)
{
    // Arrange
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    winsock_event_simulator simulator(mock_winsock_, mock_windows_,
                                      false); // [状態] - Winsock のイベントを模擬し、障壁で待機を止められるようにする。
    cplat_socket_wait_cancel *reader_cancel = nullptr;
    cplat_socket_wait_cancel *writer_cancel = nullptr;
    // [状態確認] - 受信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&reader_cancel, nullptr));
    // [状態確認] - 送信側の cplat_socket_wait_cancel_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_wait_cancel_create(&writer_cancel, nullptr));
    cplat_socket_watch *watch = nullptr;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    const watch_events events = simulator.latest_watch_events(); // [状態] - 登録の E_s、E_r、E_w を取り出す。
    cplat_socket_watch *watches[] = {watch};
    unsigned char ready_first[] = {0U};
    unsigned char ready_second[] = {0U};
    char receive_buffer[4] = {0};
    size_t received = 0U;
    const char payload[] = "x";
    size_t sent = 0U;
    size_t from_race = 0U;
    bool writer_finished_in_send = false;
    std::atomic<int> actual_ret_reader{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_writer_first{CPLAT_ERR_UNKNOWN};
    std::atomic<int> actual_ret_writer_second{CPLAT_ERR_UNKNOWN};
    watch_thread_group threads(simulator, {reader_cancel, writer_cancel});

    // Pre-Assert
    // [状態] - 疑似ソケットの受信だけを Winsock のモックへ渡す。
    ON_CALL(mock_cplat_, cplat_socket_recv(kSocket, _, _, _, _))
        .WillByDefault([this](cplat_socket sock, void *buffer, size_t size, size_t *received_out, cplat_error *)
                       {
                           int count = mock_winsock_.recv(__FILE__, __LINE__, __func__, (SOCKET)sock,
                                                          static_cast<char *>(buffer), static_cast<int>(size), 0);
                           *received_out = static_cast<size_t>(count);
                           return CPLAT_OK;
                       });
    // [Pre-Assert確認_正常系] - recv() が kSocket と 4 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - recv() から 1 を返す。
    EXPECT_CALL(mock_winsock_, recv(_, _, _, (SOCKET)kSocket, _, 4, 0)).WillOnce(Return(1));

    // Act
    simulator.inject(FD_READ); // [手順] - E_s へ FD_READ を通知する。
    const int actual_ret_read_first = cplat_socket_watch_wait_readable_multi(
        watches, 1U, nullptr, cplat_test_timespan_from_milliseconds(10000), ready_first,
        nullptr); // [手順] - FD_READ の通知を取得する cplat_socket_watch_wait_readable_multi() を呼び出す。
    const int actual_ret_recv =
        cplat_socket_recv(kSocket, receive_buffer, sizeof(receive_buffer), &received,
                          nullptr); // [手順] - 4 [byte] のうち 1 [byte] だけを受信する cplat_socket_recv() を呼び出す。
    const size_t from_read = simulator.mark(); // [手順] - 再度の受信の待機の前の記録の位置を控える。
    threads.start(
        watch_role::READER,
        [&]()
        {
            actual_ret_reader.store(cplat_socket_watch_wait_readable_multi(
                watches, 1U, reader_cancel, cplat_test_timespan_from_milliseconds(10000), ready_second, nullptr));
        }); // [手順] - 受信側のスレッドで、もう一度 cplat_socket_watch_wait_readable_multi() を呼び出す。
    // [状態確認] - 受信側の再待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return is_blocked(calls, watch_role::READER); }));
    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // [手順] - 受信側が待機を続ける間、100 [ms] 待つ。
    const simulated_calls calls_before_notification =
        simulator.snapshot();  // [手順] - 次の通知の前の呼び出しの記録を取り出す。
    simulator.inject(FD_READ); // [手順] - 受信の関数の呼び出しで再開した FD_READ を E_s へ通知する。
    // [状態確認] - 受信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return has_finished(calls, watch_role::READER); }));
    const simulated_calls calls_read = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。

    // Assert
    const size_t read_reset = find_event_call(calls_before_notification, simulated_call_kind::RESET_EVENT,
                                              watch_role::READER, events.read, from_read);
    const size_t read_wait =
        find_call(calls_before_notification, simulated_call_kind::BLOCKING_WAIT, watch_role::READER, from_read);
    // [確認_正常系] - 1 回目の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_read_first);
    EXPECT_EQ(1U, ready_first[0]);        // [確認_正常系] - ready_first[0] が 1 であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv); // [確認_正常系] - cplat_socket_recv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, received);              // [確認_正常系] - received が 1 であること。
    // [確認_正常系] - read_reset が read_wait より小さいこと。(取得済みの通知の後に残った E_r を待機の前にリセットしたことの確認)
    EXPECT_LT(read_reset, read_wait);
    // [確認_正常系] - 次の通知の前の受信側の待機を数える count_calls() の戻り値が 1 であること。(消費した通知で空回りしないことの確認)
    EXPECT_EQ(
        1U, count_calls(calls_before_notification, simulated_call_kind::BLOCKING_WAIT, watch_role::READER, from_read));
    // [確認_正常系] - 次の通知の前の受信側の is_blocked() の戻り値が true であること。
    EXPECT_TRUE(is_blocked(calls_before_notification, watch_role::READER));
    // [確認_正常系] - 2 回目の cplat_socket_watch_wait_readable_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_reader.load());
    EXPECT_EQ(1U, ready_second[0]); // [確認_正常系] - ready_second[0] が 1 であること。
    // [確認_正常系] - 受信側の first_woken_event() の戻り値が events.shared と一致すること。(再開した通知で起床したことの確認)
    EXPECT_EQ(events.shared, first_woken_event(calls_read, watch_role::READER, from_read));
    // [確認_正常系] - 2 回目の受信側の列挙を数える count_calls() の戻り値が 1 であること。
    EXPECT_EQ(1U, count_calls(calls_read, simulated_call_kind::ENUMERATE, watch_role::READER, from_read));

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - send() が kSocket と 1 を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - send() から 1 回目と 2 回目は SOCKET_ERROR を返し、3 回目は E_s へ FD_WRITE を通知して送信側の待機の終了を待ってから SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, send(_, _, _, (SOCKET)kSocket, _, 1, 0))
        .WillOnce(Return(SOCKET_ERROR))
        .WillOnce(Return(SOCKET_ERROR))
        .WillOnce(
            [&](const char *, const int, const char *, SOCKET, const char *, int, int)
            {
                simulator.inject(FD_WRITE);
                writer_finished_in_send = simulator.wait_until(
                    [&](const simulated_calls &calls) { return has_finished(calls, watch_role::WRITER, from_race); });
                return SOCKET_ERROR;
            });

    // Act_2
    const int actual_ret_send_first = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - WSAEWOULDBLOCK で失敗する送信を指定して cplat_socket_watch_send() を呼び出す。
    const size_t from_write = simulator.mark(); // [手順] - 送信の待機の前の記録の位置を控える。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer_first.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで cplat_socket_watch_wait_writable() を呼び出す。
    // [状態確認] - 送信側の待機を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(
        simulator.wait_until([](const simulated_calls &calls) { return is_blocked(calls, watch_role::WRITER); }));
    simulator.inject(FD_WRITE); // [手順] - WSAEWOULDBLOCK の後の FD_WRITE を E_s へ通知する。
    // [状態確認] - 送信側の終了を待つ simulator.wait_until() の戻り値が true であること。
    ASSERT_TRUE(simulator.wait_until([from_write](const simulated_calls &calls)
                                     { return has_finished(calls, watch_role::WRITER, from_write); }));
    const simulated_calls calls_write = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。

    // Assert_2
    // [確認_正常系] - 1 回目の cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send_first);
    // [確認_正常系] - 送信側の待機を数える count_calls() の戻り値が 1 であること。(WSAEWOULDBLOCK の後は送信可能を解除して待機したことの確認)
    EXPECT_EQ(1U, count_calls(calls_write, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER, from_write));
    // [確認_正常系] - 送信側の first_network_events() の戻り値が FD_WRITE であること。
    EXPECT_EQ(FD_WRITE, first_network_events(calls_write, watch_role::WRITER, from_write));
    // [確認_正常系] - 1 回目の送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writer_first.load());

    // Act_3
    const size_t from_rewait = simulator.mark(); // [手順] - 再度の送信の前の記録の位置を控える。
    const int actual_ret_send_second = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - FD_WRITE の取得の後に、WSAEWOULDBLOCK で失敗する cplat_socket_watch_send() を呼び出す。
    threads.start(watch_role::WRITER,
                  [&]()
                  {
                      actual_ret_writer_second.store(cplat_socket_watch_wait_writable(
                          watch, writer_cancel, cplat_test_timespan_from_milliseconds(10000), nullptr));
                  }); // [手順] - 送信側のスレッドで、もう一度 cplat_socket_watch_wait_writable() を呼び出す。
    ASSERT_TRUE(simulator.wait_until(
        [from_rewait](const simulated_calls &calls)
        {
            return find_call(calls, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER, from_rewait) <
                       calls.size() &&
                   is_blocked(calls, watch_role::WRITER);
        })); // [状態確認] - 送信側の再待機を待つ simulator.wait_until() の戻り値が true であること。
    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // [手順] - 送信側が待機を続ける間、100 [ms] 待つ。
    const simulated_calls calls_rewait = simulator.snapshot();   // [手順] - 再待機の間の呼び出しの記録を取り出す。
    from_race = simulator.mark(); // [手順] - 送信の途中の FD_WRITE の前の記録の位置を控える。
    const int actual_ret_send_third = cplat_socket_watch_send(
        watch, payload, 1U, &sent,
        nullptr); // [手順] - 送信の途中で FD_WRITE が取得される cplat_socket_watch_send() を呼び出す。
    const int actual_ret_write_after_race = cplat_socket_watch_wait_writable(
        watch, nullptr, cplat_test_timespan_from_milliseconds(10000),
        nullptr); // [手順] - 送信の途中で FD_WRITE が取得された後に cplat_socket_watch_wait_writable() を呼び出す。
    const simulated_calls calls_race = simulator.snapshot(); // [手順] - 呼び出しの記録を取り出す。
    threads.join_all();                                      // [手順] - すべてのスレッドの終了を待つ。

    // Assert_3
    // [確認_正常系] - 2 回目の cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send_second);
    // [確認_正常系] - 2 回目の送信で E_w をリセットした回数を数える count_event_calls() の戻り値が 1 であること。(世代が変わらない WSAEWOULDBLOCK で送信可能を解除したことの確認)
    EXPECT_EQ(1U, count_event_calls(calls_rewait, simulated_call_kind::RESET_EVENT, watch_role::MAIN, events.write,
                                    from_rewait));
    // [確認_正常系] - 再待機の間の送信側の待機を数える count_calls() の戻り値が 1 であること。(古い FD_WRITE の後でも再び待機したことの確認)
    EXPECT_EQ(1U, count_calls(calls_rewait, simulated_call_kind::BLOCKING_WAIT, watch_role::WRITER, from_rewait));
    // [確認_正常系] - 再待機の間の送信側の is_blocked() の戻り値が true であること。
    EXPECT_TRUE(is_blocked(calls_rewait, watch_role::WRITER));
    // [確認_正常系] - 3 回目の cplat_socket_watch_send() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret_send_third);
    // [確認_正常系] - writer_finished_in_send が true であること。(送信の途中で送信側が FD_WRITE を取得したことの確認)
    EXPECT_TRUE(writer_finished_in_send);
    // [確認_正常系] - 2 回目の送信側の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_writer_second.load());
    // [確認_正常系] - 3 回目の送信で E_w をリセットした回数を数える count_event_calls() の戻り値が 0 であること。(世代が変わったため新しい通知を残したことの確認)
    EXPECT_EQ(
        0U, count_event_calls(calls_race, simulated_call_kind::RESET_EVENT, watch_role::MAIN, events.write, from_race));
    // [確認_正常系] - 3 回目の送信の後の cplat_socket_watch_wait_writable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_write_after_race);
    // [確認_正常系] - 3 回目の送信の後の待機を数える count_calls() の戻り値が 0 であること。(送信可能を保持したため待たずに戻ったことの確認)
    EXPECT_EQ(0U, count_calls(calls_race, simulated_call_kind::BLOCKING_WAIT, watch_role::MAIN, from_race));
    // [確認_正常系] - count_guard_timeouts() の戻り値が 0 であること。(起床を失って時間切れになった待機がないことの確認)
    EXPECT_EQ(0U, count_guard_timeouts(calls_race));

    // Cleanup
    cplat_socket_watch_detach(watch);
    cplat_socket_wait_cancel_dispose(writer_cancel);
    cplat_socket_wait_cancel_dispose(reader_cancel);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// 登録済み UDP ソケットの送信待ちを結果コードで区別することの確認
TEST_F(socketWatchTest, watch_sendto_returns_would_block)
{
    // Arrange
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    const char payload[] = "x";
    size_t sent = 1U;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - fcntl() が kSocket、F_GETFL、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から 0 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_GETFL, (intptr_t)0)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fcntl() が kSocket、F_SETFL、O_NONBLOCK を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から 0 を返す。
    EXPECT_CALL(mock_fcntl_, fcntl(_, _, _, (int)kSocket, F_SETFL, (intptr_t)O_NONBLOCK)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - sendto() が kSocket、1、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から、errno に EAGAIN を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, sendto(_, _, _, (int)kSocket, _, 1U, MSG_NOSIGNAL, _, _))
        .WillOnce(DoAll(Assign(&errno, EAGAIN), Return((ssize_t)-1)));
#elif defined(PLATFORM_WINDOWS)
    uintptr_t next_event_id = 0x2000U;
    // [Pre-Assert確認_正常系] - WSACreateEvent() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSACreateEvent() から、呼び出しごとに異なるイベントの値を返す。
    EXPECT_CALL(mock_winsock_, WSACreateEvent(_, _, _))
        .Times(3)
        .WillRepeatedly([&](const char *, const int, const char *)
                        { return reinterpret_cast<WSAEVENT>(next_event_id++); });
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - sendto() が kSocket、1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 1, 0, _, _)).WillOnce(Return(SOCKET_ERROR));
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEWOULDBLOCK));
    // [Pre-Assert確認_正常系] - WSAResetEvent() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAResetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSAResetEvent(_, _, _, _)).WillOnce(Return(TRUE));
#endif /* PLATFORM_ */

    // Act
    // [手順] - kSocket を指定して cplat_socket_watch_attach() を呼び出す。
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, &detail));
    const int result = cplat_socket_watch_sendto(watch, payload, 1U, &kEndpoint, &sent, &detail);
    // [手順] - 送信待ちの状態で cplat_socket_watch_sendto() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_watch_sendto() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。(送信キュー満杯の OS エラーを結果コードで区別することの確認)
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, result);
    EXPECT_EQ(0U, sent); // [確認_異常系] - sent が 0 であること。
    // [確認_異常系] - cplat_error_get_cause() の戻り値が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&detail));

    // Pre-Assert_2
#if defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、nullptr、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - WSACloseEvent() が 3 回呼び出されること。
    // [Pre-Assert手順] - WSACloseEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSACloseEvent(_, _, _, _)).Times(3).WillRepeatedly(Return(TRUE));
#endif /* PLATFORM_WINDOWS */

    // Act_2
    cplat_socket_watch_detach(watch); // [手順] - cplat_socket_watch_detach() を呼び出す。

    // Assert_2
#if defined(PLATFORM_LINUX)
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_fcntl_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_fcntl_));
#endif /* PLATFORM_LINUX */
    // [確認_正常系] - verifyExpectations() の戻り値が true であること。(下位の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(verifyExpectations());
}
// [サブ手順参照 名前=socketTest.TearDown]

// 1 回の呼び出しで、各データグラムをそれぞれの送信先へ同じ内容と順序で送ることの確認
TEST_F(socketWatchTest, watch_sendto_multi_sends_each_datagram_to_its_endpoint)
{
    // Arrange
#if defined(PLATFORM_WINDOWS)
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket receiver_a = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const cplat_socket receiver_b = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    const cplat_socket sender = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)receiver_a); // [状態確認] - receiver_a が INVALID_SOCKET 以外であること。
    ASSERT_NE(INVALID_SOCKET, (SOCKET)receiver_b); // [状態確認] - receiver_b が INVALID_SOCKET 以外であること。
    ASSERT_NE(INVALID_SOCKET, (SOCKET)sender);     // [状態確認] - sender が INVALID_SOCKET 以外であること。
#else
    const cplat_socket receiver_a = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    const cplat_socket receiver_b = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    const cplat_socket sender = (cplat_socket)::socket(AF_INET, SOCK_DGRAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, receiver_a); // [状態確認] - receiver_a が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, receiver_b); // [状態確認] - receiver_b が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, sender);     // [状態確認] - sender が CPLAT_INVALID_SOCKET 以外であること。
#endif
    sockaddr_in address_a = {};
    sockaddr_in address_b = {};
    address_a.sin_family = AF_INET;
    address_a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    address_b.sin_family = AF_INET;
    address_b.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - receiver_a の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)receiver_a, (const sockaddr *)&address_a, (int)sizeof(address_a)));
    // [状態確認] - receiver_b の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)receiver_b, (const sockaddr *)&address_b, (int)sizeof(address_b)));
    int address_len = (int)sizeof(address_a);
    // [状態確認] - receiver_a の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)receiver_a, (sockaddr *)&address_a, &address_len));
    address_len = (int)sizeof(address_b);
    // [状態確認] - receiver_b の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)receiver_b, (sockaddr *)&address_b, &address_len));
#else
    // [状態確認] - receiver_a の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)receiver_a, (const sockaddr *)&address_a, (socklen_t)sizeof(address_a)));
    // [状態確認] - receiver_b の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)receiver_b, (const sockaddr *)&address_b, (socklen_t)sizeof(address_b)));
    socklen_t address_len = (socklen_t)sizeof(address_a);
    // [状態確認] - receiver_a の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)receiver_a, (sockaddr *)&address_a, &address_len));
    address_len = (socklen_t)sizeof(address_b);
    // [状態確認] - receiver_b の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)receiver_b, (sockaddr *)&address_b, &address_len));
#endif
    const cplat_ipv4_endpoint endpoint_a = {(uint32_t)address_a.sin_addr.s_addr, (uint16_t)address_a.sin_port, 0U};
    const cplat_ipv4_endpoint endpoint_b = {(uint32_t)address_b.sin_addr.s_addr, (uint16_t)address_b.sin_port, 0U};
    const cplat_socket_datagram datagrams[] = {
        {"A", 1U, &endpoint_a},
        {"BB", 2U, &endpoint_b},
        {"CCC", 3U, &endpoint_a},
    }; // [状態] - receiver_a へ "A"、receiver_b へ "BB"、receiver_a へ "CCC" を送る 3 個のデータグラムを用意する。
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 0U;
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(sender, &watch, &detail));

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, (int)sender, _, 3U, MSG_NOSIGNAL))
        .Times(1); // [Pre-Assert確認_正常系] - sendmmsg() が sender、3U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)sender, _, _, 0, _, _))
        .Times(3); // [Pre-Assert確認_正常系] - sendto() が sender、0 を指定して 3 回呼び出されること。
#endif /* PLATFORM_ */

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 3U, &sent_count,
        &detail); // [手順] - 3 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。
    char received_a_first[4] = {};
    char received_b[4] = {};
    char received_a_second[4] = {};
    size_t received_a_first_len = 0U;
    size_t received_b_len = 0U;
    size_t received_a_second_len = 0U;
    const int actual_ret_recv_a_first =
        cplat_socket_recv(receiver_a, received_a_first, sizeof(received_a_first), &received_a_first_len,
                          nullptr); // [手順] - receiver_a で 1 個目のデータグラムを cplat_socket_recv() で受信する。
    const int actual_ret_recv_b =
        cplat_socket_recv(receiver_b, received_b, sizeof(received_b), &received_b_len,
                          nullptr); // [手順] - receiver_b でデータグラムを cplat_socket_recv() で受信する。
    const int actual_ret_recv_a_second =
        cplat_socket_recv(receiver_a, received_a_second, sizeof(received_a_second), &received_a_second_len,
                          nullptr); // [手順] - receiver_a で 2 個目のデータグラムを cplat_socket_recv() で受信する。

    // Assert
    // [確認_正常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_EQ(3U, sent_count); // [確認_正常系] - sent_count が 3 であること。
    // [確認_正常系] - receiver_a の 1 回目の cplat_socket_recv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv_a_first);
    EXPECT_EQ(1U, received_a_first_len); // [確認_正常系] - received_a_first_len が 1 であること。
    EXPECT_STREQ("A", received_a_first); // [確認_正常系] - received_a_first が "A" であること。
    // [確認_正常系] - receiver_b の cplat_socket_recv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv_b);
    EXPECT_EQ(2U, received_b_len);  // [確認_正常系] - received_b_len が 2 であること。
    EXPECT_STREQ("BB", received_b); // [確認_正常系] - received_b が "BB" であること。
    // [確認_正常系] - receiver_a の 2 回目の cplat_socket_recv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_recv_a_second);
    EXPECT_EQ(3U, received_a_second_len); // [確認_正常系] - received_a_second_len が 3 であること。
    // [確認_正常系] - received_a_second が "CCC" であること。(同じ送信先へのデータグラムが送った順に届いたことの確認)
    EXPECT_STREQ("CCC", received_a_second);

    // Cleanup
    cplat_socket_watch_detach(watch);
#if defined(PLATFORM_WINDOWS)
    (void)::closesocket((SOCKET)sender);
    (void)::closesocket((SOCKET)receiver_b);
    (void)::closesocket((SOCKET)receiver_a);
#else
    (void)::close((int)sender);
    (void)::close((int)receiver_b);
    (void)::close((int)receiver_a);
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]

// 不正な引数で、OS の送信を呼ばずに CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
TEST_F(socketWatchTest, watch_sendto_multi_rejects_invalid_arguments)
{
    // Arrange
    const char payload[] = "x";
    const cplat_socket_datagram valid[] = {{payload, 1U, &kEndpoint}};
    const cplat_socket_datagram null_buf[] = {
        {payload, 1U, &kEndpoint}, {nullptr, 1U, &kEndpoint}}; // [状態] - 2 個目の buf が nullptr の配列を用意する。
    const cplat_socket_datagram null_endpoint[] = {
        {payload, 1U, &kEndpoint}, {payload, 1U, nullptr}}; // [状態] - 2 個目の endpoint が nullptr の配列を用意する。
    const cplat_socket_datagram too_long[] = {
        {payload, 1U, &kEndpoint},
        {payload, CPLAT_SOCKET_MAX_TRANSFER + 1U,
         &kEndpoint}}; // [状態] - 2 個目の len が CPLAT_SOCKET_MAX_TRANSFER + 1 の配列を用意する。
    cplat_socket_datagram
        over_max[CPLAT_SOCKET_SENDTO_MULTI_MAX +
                 1U]; // [状態] - 正しいデータグラムを CPLAT_SOCKET_SENDTO_MULTI_MAX + 1 個並べた配列を用意する。
    for (cplat_socket_datagram &datagram : over_max)
    {
        datagram = valid[0];
    }
    cplat_socket_watch *watch = nullptr;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));
    size_t sent_null_watch = 9U;
    size_t sent_null_datagrams = 9U;
    size_t sent_zero_count = 9U;
    size_t sent_over_max = 9U;
    size_t sent_null_buf = 9U;
    size_t sent_null_endpoint = 9U;
    size_t sent_too_long = 9U;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sendmmsg() が呼び出されないこと。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sendto() が呼び出されないこと。
#endif /* PLATFORM_ */
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret_null_watch = cplat_socket_watch_sendto_multi(
        nullptr, valid, 1U, &sent_null_watch,
        nullptr); // [手順] - watch に nullptr を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_null_datagrams = cplat_socket_watch_sendto_multi(
        watch, nullptr, 1U, &sent_null_datagrams,
        nullptr); // [手順] - datagrams に nullptr を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_null_sent = cplat_socket_watch_sendto_multi(
        watch, valid, 1U, nullptr,
        nullptr); // [手順] - sent_count_out に nullptr を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_zero_count = cplat_socket_watch_sendto_multi(
        watch, valid, 0U, &sent_zero_count,
        nullptr); // [手順] - count に 0 を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_over_max = cplat_socket_watch_sendto_multi(
        watch, over_max, CPLAT_SOCKET_SENDTO_MULTI_MAX + 1U, &sent_over_max,
        nullptr); // [手順] - count に CPLAT_SOCKET_SENDTO_MULTI_MAX + 1 を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_null_buf = cplat_socket_watch_sendto_multi(
        watch, null_buf, 2U, &sent_null_buf,
        nullptr); // [手順] - null_buf を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_null_endpoint = cplat_socket_watch_sendto_multi(
        watch, null_endpoint, 2U, &sent_null_endpoint,
        nullptr); // [手順] - null_endpoint を指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_too_long = cplat_socket_watch_sendto_multi(
        watch, too_long, 2U, &sent_too_long,
        nullptr); // [手順] - too_long を指定して cplat_socket_watch_sendto_multi() を呼び出す。

    // Assert
    // [確認_異常系] - watch が nullptr の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_watch);
    EXPECT_EQ(0U, sent_null_watch); // [確認_異常系] - sent_null_watch が 0 であること。
    // [確認_異常系] - datagrams が nullptr の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_datagrams);
    EXPECT_EQ(0U, sent_null_datagrams); // [確認_異常系] - sent_null_datagrams が 0 であること。
    // [確認_異常系] - sent_count_out が nullptr の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_sent);
    // [確認_異常系] - count が 0 の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_zero_count);
    EXPECT_EQ(0U, sent_zero_count); // [確認_異常系] - sent_zero_count が 0 であること。
    // [確認_異常系] - count が最大を超える cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_over_max);
    EXPECT_EQ(0U, sent_over_max); // [確認_異常系] - sent_over_max が 0 であること。
    // [確認_異常系] - null_buf の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_buf);
    EXPECT_EQ(0U, sent_null_buf); // [確認_異常系] - sent_null_buf が 0 であること。
    // [確認_異常系] - null_endpoint の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_endpoint);
    EXPECT_EQ(0U, sent_null_endpoint); // [確認_異常系] - sent_null_endpoint が 0 であること。
    // [確認_異常系] - too_long の cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_too_long);
    EXPECT_EQ(0U, sent_too_long); // [確認_異常系] - sent_too_long が 0 であること。

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 先頭のデータグラムで送信の空きがない場合に CPLAT_ERR_WOULD_BLOCK を返すことの確認
TEST_F(socketWatchTest, watch_sendto_multi_returns_would_block_when_first_blocks)
{
    // Arrange
    const cplat_socket_datagram datagrams[] = {{"a", 1U, &kEndpoint}, {"bb", 2U, &kEndpoint}};
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 9U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - sendmmsg() が kSocket、2U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendmmsg() から errno に EAGAIN を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, (int)kSocket, _, 2U, MSG_NOSIGNAL))
        .WillOnce(DoAll(Assign(&errno, EAGAIN), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - sendto() が kSocket、1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 1, 0, _, _)).WillOnce(Return(SOCKET_ERROR));
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 2, 0, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - 2 を指定した sendto() の呼び出しがないこと。
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEWOULDBLOCK));
    // [Pre-Assert確認_異常系] - WSAResetEvent() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAResetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSAResetEvent(_, _, _, _)).WillOnce(Return(TRUE));
#endif /* PLATFORM_ */
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 2U, &sent_count,
        &detail); // [手順] - 2 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, actual_ret);
    EXPECT_EQ(0U, sent_count); // [確認_異常系] - sent_count が 0 であること。
    // [確認_異常系] - cplat_error_get_cause() の戻り値が CPLAT_CAUSE_WOULD_BLOCK であること。
    EXPECT_EQ(CPLAT_CAUSE_WOULD_BLOCK, cplat_error_get_cause(&detail));

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 先頭のデータグラムの送信が OS の失敗の場合に、対応する結果コードと OS のエラーを返すことの確認
TEST_F(socketWatchTest, watch_sendto_multi_reports_first_error)
{
    // Arrange
    const cplat_socket_datagram datagrams[] = {{"a", 1U, &kEndpoint}, {"bb", 2U, &kEndpoint}};
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 9U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - sendmmsg() が kSocket、2U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendmmsg() から errno に EACCES を設定して -1 を返す。
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, (int)kSocket, _, 2U, MSG_NOSIGNAL))
        .WillOnce(DoAll(Assign(&errno, EACCES), Return(-1)));
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - sendto() が kSocket、1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 1, 0, _, _)).WillOnce(Return(SOCKET_ERROR));
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 2, 0, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - 2 を指定した sendto() の呼び出しがないこと。
    // [Pre-Assert確認_異常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEACCES を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEACCES));
#endif /* PLATFORM_ */
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 2U, &sent_count,
        &detail); // [手順] - 2 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(0U, sent_count); // [確認_異常系] - sent_count が 0 であること。
#if defined(PLATFORM_LINUX)
    // [サブ手順参照 名前=socketTest.expect_detail 区分=異常系]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_PERMISSION_DENIED, (unsigned long)EACCES);
#elif defined(PLATFORM_WINDOWS)
    // [サブ手順参照 名前=socketTest.expect_detail 区分=異常系]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_PERMISSION_DENIED, (unsigned long)WSAEACCES);
#endif /* PLATFORM_ */

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

#if defined(PLATFORM_LINUX)
// sendmmsg() が要求より少ない数を返した場合に、送れた数を返すことの確認
TEST_F(socketWatchTest, watch_sendto_multi_returns_partial_count)
{
    // Arrange
    const char payload[] = "abcd";
    const cplat_socket_datagram datagrams[] = {
        {payload, 1U, &kEndpoint}, {payload, 2U, &kEndpoint}, {payload, 3U, &kEndpoint}, {payload, 4U, &kEndpoint}};
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 9U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, (int)kSocket, _, 4U, MSG_NOSIGNAL))
        .WillOnce(
            [](const char *, const int, const char *, int, struct mmsghdr *messages, unsigned int, int)
            {
                EXPECT_EQ(
                    sizeof(sockaddr_in),
                    (size_t)messages[3]
                        .msg_hdr
                        .msg_namelen); // [Pre-Assert確認_正常系] - messages[3].msg_hdr.msg_namelen が sizeof(sockaddr_in) と一致すること。
                EXPECT_EQ(
                    1U, (size_t)messages[3]
                            .msg_hdr
                            .msg_iovlen); // [Pre-Assert確認_正常系] - messages[3].msg_hdr.msg_iovlen が 1 であること。
                EXPECT_EQ(
                    4U,
                    messages[3]
                        .msg_hdr.msg_iov[0]
                        .iov_len); // [Pre-Assert確認_正常系] - messages[3].msg_hdr.msg_iov[0].iov_len が 4 であること。
                messages[0].msg_len = 1U;
                messages[1].msg_len = 2U;
                return 2;
            }); // [Pre-Assert確認_正常系] - sendmmsg() が kSocket、4U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - sendmmsg() から、先頭の 2 個の msg_len に 1 と 2 を設定して 2 を返す。
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 4U, &sent_count,
        &detail); // [手順] - 4 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - sent_count が 2 であること。(sendmmsg() が送れたと返した数であることの確認)
    EXPECT_EQ(2U, sent_count);

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// 全量を送れなかったデータグラムの手前までを、送れた数とすることの確認
TEST_F(socketWatchTest, watch_sendto_multi_counts_only_full_datagrams)
{
    // Arrange
    const char payload[] = "abc";
    const cplat_socket_datagram datagrams[] = {
        {payload, 1U, &kEndpoint}, {payload, 2U, &kEndpoint}, {payload, 3U, &kEndpoint}};
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 9U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sendmmsg() が kSocket、3U、MSG_NOSIGNAL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendmmsg() から、先頭の 2 個の msg_len に 1 と 1 を設定して 2 を返す。
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, (int)kSocket, _, 3U, MSG_NOSIGNAL))
        .WillOnce(
            [](const char *, const int, const char *, int, struct mmsghdr *messages, unsigned int, int)
            {
                messages[0].msg_len = 1U;
                messages[1].msg_len = 1U;
                return 2;
            });
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 3U, &sent_count,
        &detail); // [手順] - 3 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - sent_count が 1 であること。(2 個目は 2 バイト中 1 バイトだけのため数えないことの確認)
    EXPECT_EQ(1U, sent_count);

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]

// sendmmsg() が EINTR で失敗した場合に、呼び直すことの確認
TEST_F(socketWatchTest, watch_sendto_multi_retries_after_interrupt)
{
    // Arrange
    const cplat_socket_datagram datagrams[] = {{"a", 1U, &kEndpoint}, {"bb", 2U, &kEndpoint}};
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 9U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sendmmsg() が kSocket、2U、MSG_NOSIGNAL を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目の sendmmsg() から errno に EINTR を設定して -1 を返す。
    // [Pre-Assert手順] - 2 回目の sendmmsg() から、2 個の msg_len に 1 と 2 を設定して 2 を返す。
    EXPECT_CALL(mock_sys_socket_, sendmmsg(_, _, _, (int)kSocket, _, 2U, MSG_NOSIGNAL))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(
            [](const char *, const int, const char *, int, struct mmsghdr *messages, unsigned int, int)
            {
                messages[0].msg_len = 1U;
                messages[1].msg_len = 2U;
                return 2;
            });
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 2U, &sent_count,
        &detail); // [手順] - 2 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_EQ(2U, sent_count); // [確認_正常系] - sent_count が 2 であること。

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// 2 個目の送信が失敗した場合に、そこで止めて送れた数を返し、送信の空きなしを記録することの確認
TEST_F(socketWatchTest, watch_sendto_multi_stops_at_failed_datagram)
{
    // Arrange
    const cplat_socket_datagram datagrams[] = {{"a", 1U, &kEndpoint}, {"bb", 2U, &kEndpoint}, {"ccc", 3U, &kEndpoint}};
    cplat_socket_watch *watch = nullptr;
    cplat_error detail = {};
    size_t sent_count = 9U;
    // [サブ手順参照 名前=socketTest.expectMockWatchAttach]
    expectMockWatchAttach();
    // [状態確認] - cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &watch, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sendto() が kSocket、1、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から 1 を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 1, 0, _, _)).WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - sendto() が kSocket、2、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sendto() から SOCKET_ERROR を返す。
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 2, 0, _, _)).WillOnce(Return(SOCKET_ERROR));
    EXPECT_CALL(mock_winsock_, sendto(_, _, _, (SOCKET)kSocket, _, 3, 0, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - 3 を指定した sendto() の呼び出しがないこと。
    // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
    EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEWOULDBLOCK));
    // [Pre-Assert確認_正常系] - WSAResetEvent() が 2 回呼び出されること。
    // [Pre-Assert手順] - WSAResetEvent() から TRUE を返す。
    EXPECT_CALL(mock_winsock_, WSAResetEvent(_, _, _, _)).Times(2).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1U、FALSE、0U、FALSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAWaitForMultipleEvents() から WSA_WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
        .WillOnce(Return(WSA_WAIT_TIMEOUT));
    // [Pre-Assert確認_正常系] - WSAPoll() が 1U、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAPoll() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAPoll(_, _, _, _, 1U, 0)).WillOnce(Return(0));
    // [サブ手順参照 名前=socketTest.expectMockWatchDetach]
    expectMockWatchDetach();

    // Act
    const int actual_ret = cplat_socket_watch_sendto_multi(
        watch, datagrams, 3U, &sent_count,
        &detail); // [手順] - 3 個のデータグラムを指定して cplat_socket_watch_sendto_multi() を呼び出す。
    const int actual_ret_writable = cplat_socket_watch_wait_writable(
        watch, nullptr, cplat_test_timespan_zero(),
        nullptr); // [手順] - cplat_test_timespan_zero() を指定して cplat_socket_watch_wait_writable() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_socket_watch_sendto_multi() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_EQ(1U, sent_count); // [確認_正常系] - sent_count が 1 であること。
    // [確認_正常系] - detail.result が CPLAT_OK であること。(途中で止めた理由を返さないことの確認)
    EXPECT_EQ(CPLAT_OK, detail.result);
    // [確認_正常系] - cplat_socket_watch_wait_writable() の戻り値が CPLAT_ERR_TIMEOUT であること。(WSAEWOULDBLOCK で送信の空きなしを記録したことの確認)
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_writable);

    // Cleanup
    cplat_socket_watch_detach(watch);
}
// [サブ手順参照 名前=socketTest.TearDown]
#endif /* PLATFORM_WINDOWS */

// 登録済みのソケットで非ブロッキング接続の完了と拒否理由を取得することの確認
TEST_F(socketWatchTest, watch_connect_reports_success_and_connection_refused)
{
    // Arrange
#if defined(PLATFORM_WINDOWS)
    RealWinsockSession winsock_session;
    ASSERT_TRUE(winsock_session.started()); // [状態確認] - winsock_session.started() の戻り値が true であること。
    const cplat_socket listener = (cplat_socket)::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)listener); // [状態確認] - listener が INVALID_SOCKET 以外であること。
#else
    const cplat_socket listener = (cplat_socket)::socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, listener); // [状態確認] - listener が CPLAT_INVALID_SOCKET 以外であること。
#endif
    sockaddr_in listening_address = {};
    listening_address.sin_family = AF_INET;
    listening_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    listening_address.sin_port = 0;
#if defined(PLATFORM_WINDOWS)
    // [状態確認] - listener の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((SOCKET)listener, (const sockaddr *)&listening_address, (int)sizeof(listening_address)));
    ASSERT_EQ(0, ::listen((SOCKET)listener, 1)); // [状態確認] - listener の ::listen() の戻り値が 0 であること。
    int address_len = (int)sizeof(listening_address);
    // [状態確認] - listener の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((SOCKET)listener, (sockaddr *)&listening_address, &address_len));
#else
    // [状態確認] - listener の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)listener, (const sockaddr *)&listening_address, (socklen_t)sizeof(listening_address)));
    ASSERT_EQ(0, ::listen((int)listener, 1)); // [状態確認] - listener の ::listen() の戻り値が 0 であること。
    socklen_t address_len = (socklen_t)sizeof(listening_address);
    // [状態確認] - listener の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)listener, (sockaddr *)&listening_address, &address_len));
#endif
    cplat_ipv4_endpoint listening_endpoint = {cplat_ipv4_addr_loopback(), listening_address.sin_port, 0U};
#if defined(PLATFORM_WINDOWS)
    const cplat_socket client = (cplat_socket)::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)client); // [状態確認] - client が INVALID_SOCKET 以外であること。
#else
    const cplat_socket client = (cplat_socket)::socket(AF_INET, SOCK_STREAM, 0);
    ASSERT_NE(CPLAT_INVALID_SOCKET, client); // [状態確認] - client が CPLAT_INVALID_SOCKET 以外であること。
#endif
    cplat_socket_watch *client_watch = nullptr;
    cplat_error detail = {};
    // [状態] - client を watch に登録する。
    // [状態確認] - client を指定した cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(client, &client_watch, &detail));

    // Pre-Assert

    // Act
    // 待ち受け中のローカル ポートへの非ブロッキング接続が成功する。

    // Assert
    // [確認_正常系] - 待ち受け中のローカル ポートを指定した cplat_socket_watch_connect() の戻り値が CPLAT_OK であること。(非ブロッキング接続が成功することの確認)
    EXPECT_EQ(CPLAT_OK, cplat_socket_watch_connect(client_watch, &listening_endpoint, nullptr,
                                                   cplat_test_timespan_from_milliseconds(10000), &detail));

    // Arrange_2
#if defined(PLATFORM_WINDOWS)
    const cplat_socket accepted = (cplat_socket)::accept((SOCKET)listener, nullptr, nullptr);
    ASSERT_NE(INVALID_SOCKET, (SOCKET)accepted); // [状態確認] - accepted が INVALID_SOCKET 以外であること。
#else
    const cplat_socket accepted = (cplat_socket)::accept((int)listener, nullptr, nullptr);
    ASSERT_NE(CPLAT_INVALID_SOCKET, accepted); // [状態確認] - accepted が CPLAT_INVALID_SOCKET 以外であること。
#endif

#if defined(PLATFORM_WINDOWS)
    // Windows の接続拒否は、FD_CONNECT の OS エラーを mock で決定的に注入します。
    cplat_socket_watch *refused_watch = nullptr;

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(0));

    // Act_2
    // [手順] - kSocket を指定して cplat_socket_watch_attach() を呼び出す。
    // [状態確認] - kSocket を指定した cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(kSocket, &refused_watch, &detail));

    // Pre-Assert_3
    {
        testing::InSequence sequence;
        // [Pre-Assert確認_異常系] - connect() が kSocket を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - connect() から SOCKET_ERROR を返す。
        EXPECT_CALL(mock_winsock_, connect(_, _, _, (SOCKET)kSocket, _, _)).WillOnce(Return(SOCKET_ERROR));
        // [Pre-Assert確認_正常系] - WSAGetLastError() が 1 回呼び出されること。
        // [Pre-Assert手順] - WSAGetLastError() から WSAEWOULDBLOCK を返す。
        EXPECT_CALL(mock_winsock_, WSAGetLastError(_, _, _)).WillOnce(Return(WSAEWOULDBLOCK));
        // [Pre-Assert確認_正常系] - WSAWaitForMultipleEvents() が 1、FALSE、0、FALSE を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAWaitForMultipleEvents() から WSA_WAIT_EVENT_0 を返す。
        EXPECT_CALL(mock_winsock_, WSAWaitForMultipleEvents(_, _, _, 1U, _, FALSE, 0U, FALSE))
            .WillOnce(Return(WSA_WAIT_EVENT_0));
        // [Pre-Assert確認_正常系] - WSAEnumNetworkEvents() が kSocket を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - WSAEnumNetworkEvents() から、events に FD_CONNECT と WSAECONNREFUSED を設定して 0 を返す。
        EXPECT_CALL(mock_winsock_, WSAEnumNetworkEvents(_, _, _, (SOCKET)kSocket, _, _))
            .WillOnce(
                [](const char *, const int, const char *, SOCKET, WSAEVENT, LPWSANETWORKEVENTS events)
                {
                    events->lNetworkEvents = FD_CONNECT;
                    events->iErrorCode[FD_CONNECT_BIT] = WSAECONNREFUSED;
                    return 0;
                });
    }

    // Act_3
    const int refused_result = cplat_socket_watch_connect(refused_watch, &kEndpoint, nullptr,
                                                          cplat_test_timespan_from_milliseconds(10000), &detail);
    // [手順] - 接続拒否を注入した watch を指定して cplat_socket_watch_connect() を呼び出す。

    // Assert_3
    // [確認_異常系] - 接続拒否を注入した cplat_socket_watch_connect() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, refused_result);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, (unsigned long)WSAECONNREFUSED);
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(mock_winsock_ の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Pre-Assert_4
    // [Pre-Assert確認_正常系] - WSAEventSelect() が kSocket、nullptr、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WSAEventSelect() から 0 を返す。
    EXPECT_CALL(mock_winsock_, WSAEventSelect(_, _, _, (SOCKET)kSocket, (WSAEVENT) nullptr, 0)).WillOnce(Return(0));

    // Act_4
    cplat_socket_watch_detach(refused_watch);
    // [手順] - cplat_socket_watch_detach() を呼び出す。

    // Assert_4
    // [確認_正常系] - Mock::VerifyAndClearExpectations() の戻り値が true であること。(登録の解除で WSAEventSelect() の呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(Mock::VerifyAndClearExpectations(&mock_winsock_));

    // Cleanup
#else
    // Linux は閉じたローカル ポートへの接続で拒否理由を実ソケットから取得します。
    const cplat_socket reservation = (cplat_socket)::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    ASSERT_NE(CPLAT_INVALID_SOCKET, reservation); // [状態確認] - reservation が CPLAT_INVALID_SOCKET 以外であること。
    sockaddr_in refused_address = {};
    refused_address.sin_family = AF_INET;
    refused_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    refused_address.sin_port = 0;
    // [状態確認] - reservation の ::bind() の戻り値が 0 であること。
    ASSERT_EQ(0, ::bind((int)reservation, (const sockaddr *)&refused_address, (socklen_t)sizeof(refused_address)));
    address_len = (socklen_t)sizeof(refused_address);
    // [状態確認] - reservation の ::getsockname() の戻り値が 0 であること。
    ASSERT_EQ(0, ::getsockname((int)reservation, (sockaddr *)&refused_address, &address_len));
    EXPECT_EQ(0, ::close((int)reservation)); // [状態確認] - reservation の ::close() の戻り値が 0 であること。
    const cplat_socket refused_client = (cplat_socket)::socket(AF_INET, SOCK_STREAM, 0);
    // [状態確認] - refused_client が CPLAT_INVALID_SOCKET 以外であること。
    ASSERT_NE(CPLAT_INVALID_SOCKET, refused_client);
    cplat_ipv4_endpoint refused_endpoint = {cplat_ipv4_addr_loopback(), refused_address.sin_port, 0U};
    cplat_socket_watch *refused_watch = nullptr;
    // [状態] - refused_client を watch に登録する。
    // [状態確認] - refused_client を指定した cplat_socket_watch_attach() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_socket_watch_attach(refused_client, &refused_watch, &detail));

    // Act_2
    const int refused_result = cplat_socket_watch_connect(refused_watch, &refused_endpoint, nullptr,
                                                          cplat_test_timespan_from_milliseconds(10000), &detail);
    // [手順] - 閉じたローカル ポートを指定して cplat_socket_watch_connect() を呼び出す。

    // Assert_2
    // [確認_異常系] - 閉じたローカル ポートを指定した cplat_socket_watch_connect() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, refused_result);
    // [サブ手順参照 名前=socketTest.expect_detail]
    expect_detail(detail, CPLAT_ERROR_DOMAIN_SOCKET_ERRNO, CPLAT_ERR_UNKNOWN, (unsigned long)ECONNREFUSED);

    // Cleanup
    cplat_socket_watch_detach(refused_watch);
#endif
    cplat_socket_watch_detach(client_watch);
#if defined(PLATFORM_WINDOWS)
    EXPECT_EQ(0, ::closesocket((SOCKET)accepted)); // [状態確認] - accepted の ::closesocket() の戻り値が 0 であること。
    EXPECT_EQ(0, ::closesocket((SOCKET)client));   // [状態確認] - client の ::closesocket() の戻り値が 0 であること。
    EXPECT_EQ(0, ::closesocket((SOCKET)listener)); // [状態確認] - listener の ::closesocket() の戻り値が 0 であること。
#else
    EXPECT_EQ(0, ::close((int)refused_client)); // [状態確認] - refused_client の ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)accepted));       // [状態確認] - accepted の ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)client));         // [状態確認] - client の ::close() の戻り値が 0 であること。
    EXPECT_EQ(0, ::close((int)listener));       // [状態確認] - listener の ::close() の戻り値が 0 であること。
#endif
}
// [サブ手順参照 名前=socketTest.TearDown]
