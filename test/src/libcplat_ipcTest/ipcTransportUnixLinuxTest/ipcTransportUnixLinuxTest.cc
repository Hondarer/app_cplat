#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include "ipcTransportUnixLinuxTestSupport.h"

    #include <chrono>

// 複数のスイートが共有する通し番号の実体。宣言は ipcTransportUnixLinuxTestSupport.h にある。
std::atomic<uint32_t> g_name_seq{1U};

namespace
{

// クライアントは、接続先のサーバーの実効 uid が自身と異なる場合に CPLAT_ERR_PERMISSION_DENIED を返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportUnixLinuxTest, ClientRejectsServerWithDifferentUid)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SOL_SOCKET と SO_PEERCRED を指定した getsockopt() が 1 回呼び出されること。
    // [Pre-Assert手順] - 相手の uid を自身と異なる値にして返す。
    EXPECT_CALL(mock_socket, getsockopt(_, _, _, _, SOL_SOCKET, SO_PEERCRED, _, _))
        .WillOnce(Invoke(getsockopt_with_other_uid));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 実効 uid が異なるサーバーへの接続が拒否されること。
    EXPECT_EQ(nullptr, client_);                // [確認_異常系] - 接続ハンドルを返さないこと。
}

// サーバーは、受け付けた接続の実効 uid が自身と異なる場合に、接続を閉じて受け付けのイベントを返さないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportUnixLinuxTest, ServerRejectsClientWithDifferentUid)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    const int raw_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    ASSERT_GE(raw_fd, 0); // [状態確認] - 生のソケットを作れること。
    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    const size_t name_len = std::strlen(resolved_.address);
    std::memcpy(&addr.sun_path[1], resolved_.address, name_len);
    // [状態確認] - 生のソケットで接続できること。
    ASSERT_EQ(0, connect(raw_fd, reinterpret_cast<struct sockaddr *>(&addr),
                         static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path) + 1U + name_len)));
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SOL_SOCKET と SO_PEERCRED を指定した getsockopt() が 1 回呼び出されること。
    // [Pre-Assert手順] - 相手の uid を自身と異なる値にして返す。
    EXPECT_CALL(mock_socket, getsockopt(_, _, _, _, SOL_SOCKET, SO_PEERCRED, _, _))
        .WillOnce(Invoke(getsockopt_with_other_uid));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    char byte = 0;
    const ssize_t received = recv(raw_fd, &byte, 1U, 0);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                  // [確認_異常系] - リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);                     // [確認_異常系] - 実効 uid が異なる接続の受け付けイベントを返さないこと。
    EXPECT_EQ(0, static_cast<int>(received)); // [確認_異常系] - サーバーが接続を閉じ、クライアントが EOF を受けること。

    close(raw_fd);
}

// accept4 が失敗した場合に、受け付けのイベントを返さずに待機を終えることを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-002; uuid=9d696de9-3968-43ce-b0ed-472c47515827
TEST_F(ipcTransportUnixLinuxTest, AcceptFailureProducesNoEvent)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    const int raw_fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    ASSERT_GE(raw_fd, 0); // [状態確認] - 生のソケットを作れること。
    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    const size_t name_len = std::strlen(resolved_.address);
    std::memcpy(&addr.sun_path[1], resolved_.address, name_len);
    // [状態確認] - 生のソケットで接続できること。
    ASSERT_EQ(0, connect(raw_fd, reinterpret_cast<struct sockaddr *>(&addr),
                         static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path) + 1U + name_len)));
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SOCK_NONBLOCK と SOCK_CLOEXEC の論理和を指定した accept4() が 1 回呼び出されること。
    // [Pre-Assert手順] - EMFILE で失敗する。
    EXPECT_CALL(mock_socket, accept4(_, _, _, _, _, _, SOCK_NONBLOCK | SOCK_CLOEXEC))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, int, struct sockaddr *, socklen_t *, int)
            {
                errno = EMFILE;
                return -1;
            }));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_異常系] - accept4() が失敗しても、リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);    // [確認_異常系] - 受け付けのイベントを返さないこと。

    close(raw_fd);
}

// 受信が EINTR と部分受信を繰り返しても、指定した長さを受信し終えることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-002; uuid=9ecd473c-7d5b-48c4-a91e-592f0e6ffd2a
TEST_F(ipcTransportUnixLinuxTest, RecvAllHandlesEintrAndPartialReads)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[8] = {'0', '1', '2', '3', '4', '5', '6', '7'};
    // [状態確認] - クライアントから 8 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr));
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - recv() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 最初の呼び出しは EINTR で失敗し、以後は 1 回に最大 3 バイトだけを受信する。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, int, void *, size_t, int)
            {
                errno = EINTR;
                return static_cast<ssize_t>(-1);
            }))
        .WillRepeatedly(
            Invoke([](const char *file, const int line, const char *func, int fd, void *buf, size_t len, int flags)
                   { return delegate_real_recv(file, line, func, fd, buf, (len > 3U) ? 3U : len, flags); }));

    // Act
    char received[8] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 受信が成功すること。
    EXPECT_EQ(0, std::memcmp(payload, received, sizeof(payload))); // [確認_正常系] - 受信したデータが一致すること。
}

// 送信が部分送信を繰り返しても、指定した長さを送信し終えることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-002; uuid=9ecd473c-7d5b-48c4-a91e-592f0e6ffd2a
TEST_F(ipcTransportUnixLinuxTest, SendAllHandlesPartialWrites)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[8] = {'a', 'b', 'c', 'd', 'e', 'f', 'g', 'h'};
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が 4 回呼び出されること。
    // [Pre-Assert手順] - 1 回に最大 2 バイトだけを送信する。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _))
        .Times(4)
        .WillRepeatedly(Invoke(
            [](const char *file, const int line, const char *func, int fd, const void *buf, size_t len, int flags)
            { return delegate_real_send(file, line, func, fd, buf, (len > 2U) ? 2U : len, flags); }));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr);
    char received[8] = {};
    const int recv_rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 送信が成功すること。
    EXPECT_EQ(CPLAT_OK, recv_rc);                                  // [確認_正常系] - 受信側で全量を受信できること。
    EXPECT_EQ(0, std::memcmp(payload, received, sizeof(payload))); // [確認_正常系] - 受信したデータが一致すること。
}

// 相手が切断したことを、送信の前の確認で検出できることを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-004; uuid=759c4df6-1c38-4241-a3f1-ea5f2a1ebf21
TEST_F(ipcTransportUnixLinuxTest, PeerAliveDetectsClosedPeer)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]

    // Act
    const int alive_before = ops_->conn_peer_alive(client_);
    ops_->conn_close(server_conn_);
    server_conn_ = nullptr; // [手順] - サーバー側の接続を閉じる。
    const int alive_after = ops_->conn_peer_alive(client_);

    // Assert
    EXPECT_EQ(1, alive_before); // [確認_正常系] - 相手が接続中なら、再利用できると判断すること。
    EXPECT_EQ(0, alive_after);  // [確認_異常系] - 相手が切断した後は、再利用できないと判断すること。
}

// 同じ名前のリスナーを 2 つ開くと、2 つ目が CPLAT_ERR_BUSY になることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportUnixLinuxTest, SecondListenerWithSameNameIsBusy)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    cplat_ipc_internal_transport_listener *second = nullptr;

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &second, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, rc); // [確認_異常系] - 同じ名前の bind が CPLAT_ERR_BUSY で失敗すること。
    EXPECT_EQ(nullptr, second);    // [確認_異常系] - リスナーを返さないこと。
}

// 抽象名前空間の名前が 107 バイトを超える場合に CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
// cplat-req: id=CPLAT-IPC-CONS-002; uuid=08b7ed11-7030-4e96-ace2-d58e1e66da12
TEST_F(ipcTransportUnixLinuxTest, TooLongAbstractNameIsRejected)
{
    // Arrange
    cplat_ipc_internal_resolved_endpoint long_resolved = make_resolved();
    std::memset(long_resolved.address, 'n', 108U);
    long_resolved.address[108] = '\0';

    // Act
    const int listen_rc = ops_->listener_open(&long_resolved, nullptr, &listener_, nullptr);
    const int connect_rc = ops_->client_connect(&long_resolved, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, listen_rc);  // [確認_異常系] - リスナーが長すぎる名前を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, connect_rc); // [確認_異常系] - クライアントが長すぎる名前を拒否すること。
}

// 接続の領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、ソケットを閉じることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectConnAllocationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_linux_client_connect", 1, record);
    // [Pre-Assert確認_異常系] - unix_linux_client_connect() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int wait_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    if ((wait_rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        server_conn_ = events[0].accepted_conn; // [手順] - サーバー側で受け付けた接続を取り出す。
    }

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, client_);            // [確認_異常系] - 接続ハンドルを返さないこと。
    ASSERT_NE(nullptr, server_conn_);       // [確認_異常系] - サーバー側では接続を受け付けていること。
    // [確認_異常系] - クライアントのソケットが閉じられ、サーバー側が切断を観測すること。
    EXPECT_EQ(0, ops_->conn_peer_alive(server_conn_));
}

// リスナーの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、ソケットを閉じることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ListenerOpenListenerAllocationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_linux_listener_open", 1, record);
    // [Pre-Assert確認_異常系] - unix_linux_listener_open() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int retry_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(CPLAT_OK, retry_rc);          // [確認_異常系] - ソケットが閉じられ、同じ名前で次のリスナーを開けること。
}

// リアクターの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorCreateReactorAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_linux_reactor_create", 1, record);
    // [Pre-Assert確認_異常系] - unix_linux_reactor_create() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。
}

// リアクターの entries の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorCreateEntriesAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_linux_reactor_create", 2, record);
    // [Pre-Assert確認_異常系] - unix_linux_reactor_create() の中の cplat_calloc() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 2 回目の cplat_calloc() (entries) は NULL を返す。

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。

    // [確認_異常系] - 失敗の前後で、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(3U, record.allocated.size());
    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// リアクターの poll_fds の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorCreatePollFdsAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_linux_reactor_create", 3, record);
    // [Pre-Assert確認_異常系] - unix_linux_reactor_create() の中の cplat_calloc() が 3 回以上呼び出されること。
    // [Pre-Assert手順] - 3 回目の cplat_calloc() (poll_fds) は NULL を返す。

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。

    // [確認_異常系] - 失敗の前後で、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(3U, record.allocated.size());
    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// リアクターの poll_map の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorCreatePollMapAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_linux_reactor_create", 4, record);
    // [Pre-Assert確認_異常系] - unix_linux_reactor_create() の中の cplat_calloc() が 4 回以上呼び出されること。
    // [Pre-Assert手順] - 4 回目の cplat_calloc() (poll_map) は NULL を返す。

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。

    // [確認_異常系] - 失敗の前後で、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(3U, record.allocated.size());
    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// リアクターの排他の作成に失敗した場合に、その結果コードを返し、起床用の記述子とリアクターの領域を解放することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorCreateLockCreateFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_)).WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY));

    // [Pre-Assert確認_異常系] - unix_linux_reactor_create() の中の close() が 1 回呼び出されること (起床用の記述子)。
    EXPECT_CALL(mock_unistd, close(_, _, StrEq("unix_linux_reactor_create"), _)).Times(1);

    // [Pre-Assert確認_異常系] - unix_linux_reactor_create() の中の cplat_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("unix_linux_reactor_create"), _)).Times(1);

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 排他の作成の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。
}

// 受け付けた接続の領域の確保に失敗した場合に、受け付けのイベントを返さずに接続を閉じ、次の接続は受け付けることを確認する。
TEST_F(ipcTransportUnixLinuxTest, AcceptPeerConnAllocationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "accept_peer", 1, record);
    // [Pre-Assert確認_異常系] - accept_peer() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    const int alive = ops_->conn_peer_alive(client_);
    cplat_ipc_internal_transport_conn *second_client = nullptr;
    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &second_client, nullptr));
    size_t second_count = 0U;
    const int second_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &second_count, nullptr);
    if ((second_rc == CPLAT_OK) && (second_count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        server_conn_ = events[0].accepted_conn; // [手順] - 2 つ目の接続を取り出す。
    }

    ops_->conn_close(second_client);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_異常系] - 確保に失敗しても、リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);             // [確認_異常系] - 受け付けのイベントを返さないこと。
    EXPECT_EQ(0, alive);              // [確認_異常系] - サーバーが接続を閉じ、クライアントが切断を観測すること。
    EXPECT_EQ(CPLAT_OK, second_rc);   // [確認_正常系] - 次のリアクターの待機が成功すること。
    EXPECT_NE(nullptr, server_conn_); // [確認_正常系] - 次の接続は受け付けること。
}

// クライアントのソケットの作成に失敗した場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectSocketFailure)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - AF_UNIX を指定した socket() が 1 回呼び出されること。
    // [Pre-Assert手順] - EMFILE で失敗する。
    EXPECT_CALL(mock_socket, socket(_, _, _, AF_UNIX, _, _)).WillOnce(fail_with_errno(EMFILE));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 対応のない errno を CPLAT_ERR_UNKNOWN で返すこと。
    EXPECT_EQ(static_cast<unsigned long>(EMFILE), detail.code); // [確認_異常系] - 詳細エラーに errno を残すこと。
    EXPECT_EQ(nullptr, client_);                                // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 待ち受けのない名前へ接続した場合に、CPLAT_ERR_NOT_FOUND を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectWithoutListenerIsNotFound)
{
    // Arrange
    cplat_error detail{};

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, rc); // [確認_異常系] - 接続の拒否を CPLAT_ERR_NOT_FOUND で返すこと。

    // [確認_異常系] - 詳細エラーに ECONNREFUSED を残すこと。
    EXPECT_EQ(static_cast<unsigned long>(ECONNREFUSED), detail.code);
    EXPECT_EQ(nullptr, client_); // [確認_異常系] - 接続ハンドルを返さないこと。
}

// connect が EINPROGRESS を返した場合に、書き込み可能になるまで待ち、接続を完了することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectCompletesInProgressConnection)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 実際に接続した後、EINPROGRESS で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _))
        .WillOnce(
            Invoke([](const char *file, const int line, const char *func, int sockfd, const struct sockaddr *addr,
                      socklen_t addrlen)
                   { return connect_then_report_in_progress(file, line, func, sockfd, addr, addrlen, EINPROGRESS); }));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int wait_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    if ((wait_rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        server_conn_ = events[0].accepted_conn; // [手順] - サーバー側で受け付けた接続を取り出す。
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_正常系] - 接続が成功すること。
    EXPECT_NE(nullptr, client_);      // [確認_正常系] - 接続ハンドルを返すこと。
    EXPECT_NE(nullptr, server_conn_); // [確認_正常系] - サーバー側で接続を受け付けること。
}

// connect が EAGAIN を返した場合も、書き込み可能になるまで待ち、接続を完了することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectCompletesAfterEagain)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 実際に接続した後、EAGAIN で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _))
        .WillOnce(Invoke([](const char *file, const int line, const char *func, int sockfd, const struct sockaddr *addr,
                            socklen_t addrlen)
                         { return connect_then_report_in_progress(file, line, func, sockfd, addr, addrlen, EAGAIN); }));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);     // [確認_正常系] - 接続が成功すること。
    EXPECT_NE(nullptr, client_); // [確認_正常系] - 接続ハンドルを返すこと。
}

// connect が EINTR を返した場合に、connect を呼び直さず、書き込み可能になるまで待ち、接続を完了することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectCompletesAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - connect() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - 実際に接続した後、EINTR で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _))
        .WillOnce(Invoke([](const char *file, const int line, const char *func, int sockfd, const struct sockaddr *addr,
                            socklen_t addrlen)
                         { return connect_then_report_in_progress(file, line, func, sockfd, addr, addrlen, EINTR); }));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);     // [確認_正常系] - 接続が成功すること。
    EXPECT_NE(nullptr, client_); // [確認_正常系] - 接続ハンドルを返すこと。
}

// 接続の完了の待機で poll が EINTR を返した場合に、待機をやり直して接続を完了することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectRetriesWaitAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;
    NiceMock<Mock_poll> mock_poll;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 実際に接続した後、EINPROGRESS で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _))
        .WillOnce(
            Invoke([](const char *file, const int line, const char *func, int sockfd, const struct sockaddr *addr,
                      socklen_t addrlen)
                   { return connect_then_report_in_progress(file, line, func, sockfd, addr, addrlen, EINPROGRESS); }));

    // [Pre-Assert確認_正常系] - wait_fd_ready() の中の poll() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EINTR で失敗し、2 回目は実際の poll() を呼ぶ。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("wait_fd_ready"), _, _, _))
        .WillOnce(fail_with_errno(EINTR))
        .WillOnce(Invoke(delegate_real_poll));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);     // [確認_正常系] - 接続が成功すること。
    EXPECT_NE(nullptr, client_); // [確認_正常系] - 接続ハンドルを返すこと。
}

// 接続の完了を期限までに待てない場合に、CPLAT_ERR_TIMEOUT を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectInProgressTimesOut)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_socket;
    NiceMock<Mock_poll> mock_poll;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 接続せずに、EINPROGRESS で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _)).WillOnce(fail_with_errno(EINPROGRESS));

    // [Pre-Assert確認_異常系] - wait_fd_ready() の中の poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - 0 (期限切れ) を返す。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("wait_fd_ready"), _, _, _)).WillOnce(Return(0));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - 期限切れを CPLAT_ERR_TIMEOUT で返すこと。
    EXPECT_EQ(nullptr, client_);      // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 接続の完了の待機で poll が失敗した場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectWaitPollFailure)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_socket;
    NiceMock<Mock_poll> mock_poll;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 接続せずに、EINPROGRESS で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _)).WillOnce(fail_with_errno(EINPROGRESS));

    // [Pre-Assert確認_異常系] - wait_fd_ready() の中の poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOMEM で失敗する。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("wait_fd_ready"), _, _, _)).WillOnce(fail_with_errno(ENOMEM));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - ENOMEM を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(static_cast<unsigned long>(ENOMEM), detail.code); // [確認_異常系] - 詳細エラーに errno を残すこと。
    EXPECT_EQ(nullptr, client_);                                // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 接続の結果 (SO_ERROR) を取得できない場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectSoErrorQueryFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 実際に接続した後、EINPROGRESS で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _))
        .WillOnce(
            Invoke([](const char *file, const int line, const char *func, int sockfd, const struct sockaddr *addr,
                      socklen_t addrlen)
                   { return connect_then_report_in_progress(file, line, func, sockfd, addr, addrlen, EINPROGRESS); }));

    // [Pre-Assert確認_異常系] - SOL_SOCKET と SO_ERROR を指定した getsockopt() が 1 回呼び出されること。
    // [Pre-Assert手順] - EACCES で失敗する。
    EXPECT_CALL(mock_socket, getsockopt(_, _, _, _, SOL_SOCKET, SO_ERROR, _, _)).WillOnce(fail_with_errno(EACCES));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - EACCES を CPLAT_ERR_PERMISSION_DENIED で返すこと。
    EXPECT_EQ(nullptr, client_);                // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 接続の結果 (SO_ERROR) が失敗を示す場合に、その値を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectReportsSoError)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - connect() が 1 回呼び出されること。
    // [Pre-Assert手順] - 実際に接続した後、EINPROGRESS で -1 を返す。
    EXPECT_CALL(mock_socket, connect(_, _, _, _, _, _))
        .WillOnce(
            Invoke([](const char *file, const int line, const char *func, int sockfd, const struct sockaddr *addr,
                      socklen_t addrlen)
                   { return connect_then_report_in_progress(file, line, func, sockfd, addr, addrlen, EINPROGRESS); }));

    // [Pre-Assert確認_異常系] - SOL_SOCKET と SO_ERROR を指定した getsockopt() が 1 回呼び出されること。
    // [Pre-Assert手順] - 接続の結果に ETIMEDOUT を格納して 0 を返す。
    EXPECT_CALL(mock_socket, getsockopt(_, _, _, _, SOL_SOCKET, SO_ERROR, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, int, int, int, void *optval, socklen_t *)
            {
                *static_cast<int *>(optval) = ETIMEDOUT;
                return 0;
            }));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - ETIMEDOUT を CPLAT_ERR_TIMEOUT で返すこと。
    EXPECT_EQ(static_cast<unsigned long>(ETIMEDOUT), detail.code); // [確認_異常系] - 詳細エラーに接続の結果を残すこと。
    EXPECT_EQ(nullptr, client_);                                   // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 接続先の実効 uid を取得できない場合に、接続を拒否することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ClientConnectPeerCredQueryFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SOL_SOCKET と SO_PEERCRED を指定した getsockopt() が 1 回呼び出されること。
    // [Pre-Assert手順] - EPERM で失敗する。
    EXPECT_CALL(mock_socket, getsockopt(_, _, _, _, SOL_SOCKET, SO_PEERCRED, _, _)).WillOnce(fail_with_errno(EPERM));

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - EPERM を CPLAT_ERR_PERMISSION_DENIED で返すこと。
    EXPECT_EQ(nullptr, client_);                // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 抽象名前空間の名前が空の場合に CPLAT_ERR_INVALID_ARGUMENT を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, EmptyAbstractNameIsRejected)
{
    // Arrange
    cplat_ipc_internal_resolved_endpoint empty_resolved = make_resolved();
    empty_resolved.address[0] = '\0';

    // Act
    const int listen_rc = ops_->listener_open(&empty_resolved, nullptr, &listener_, nullptr);
    const int connect_rc = ops_->client_connect(&empty_resolved, deadline_after_2s(), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, listen_rc);  // [確認_異常系] - リスナーが空の名前を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, connect_rc); // [確認_異常系] - クライアントが空の名前を拒否すること。
}

// 送信が EINTR で中断された場合に、送信をやり直すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllRetriesAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'w', 'x', 'y', 'z'};
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EINTR で失敗し、2 回目は実際の send() を呼ぶ。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _))
        .WillOnce(fail_with_errno(EINTR))
        .WillOnce(Invoke(delegate_real_send));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr);
    char received[4] = {};
    const int recv_rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 送信が成功すること。
    EXPECT_EQ(CPLAT_OK, recv_rc);                                  // [確認_正常系] - 受信側で全量を受信できること。
    EXPECT_EQ(0, std::memcmp(payload, received, sizeof(payload))); // [確認_正常系] - 受信したデータが一致すること。
}

// 送信が EAGAIN を返した場合に、書き込み可能になるまで待って送信を続けることを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllWaitsWhenWouldBlock)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'p', 'q', 'r', 's'};
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - send() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EAGAIN で失敗し、2 回目は実際の send() を呼ぶ。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _))
        .WillOnce(fail_with_errno(EAGAIN))
        .WillOnce(Invoke(delegate_real_send));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr);
    char received[4] = {};
    const int recv_rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 送信が成功すること。
    EXPECT_EQ(CPLAT_OK, recv_rc);                                  // [確認_正常系] - 受信側で全量を受信できること。
    EXPECT_EQ(0, std::memcmp(payload, received, sizeof(payload))); // [確認_正常系] - 受信したデータが一致すること。
}

// 送信が EAGAIN を返し、期限までに書き込み可能にならない場合に、CPLAT_ERR_TIMEOUT を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllWouldBlockTimesOut)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'t', 'u', 'v', 'w'};
    NiceMock<Mock_sys_socket> mock_socket;
    NiceMock<Mock_poll> mock_poll;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - send() が 1 回呼び出されること。
    // [Pre-Assert手順] - EAGAIN で失敗する。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(EAGAIN));

    // [Pre-Assert確認_異常系] - wait_fd_ready() の中の poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - 0 (期限切れ) を返す。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("wait_fd_ready"), _, _, _)).WillOnce(Return(0));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - 期限切れを CPLAT_ERR_TIMEOUT で返すこと。
}

// 相手が閉じた接続へ送信した場合に、EPIPE を CPLAT_ERR_EOF で返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllReportsEofWhenPeerClosed)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    ops_->conn_close(server_conn_);
    server_conn_ = nullptr; // [状態] - サーバー側の接続を閉じる。
    const char payload[4] = {'a', 'b', 'c', 'd'};
    cplat_error detail{};

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 相手の切断を CPLAT_ERR_EOF で返すこと。
    EXPECT_EQ(static_cast<unsigned long>(EPIPE), detail.code); // [確認_異常系] - 詳細エラーに EPIPE を残すこと。
}

// 送信が ECONNRESET で失敗した場合に、CPLAT_ERR_EOF を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllReportsEofOnConnectionReset)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'a', 'b', 'c', 'd'};
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - send() が 1 回呼び出されること。
    // [Pre-Assert手順] - ECONNRESET で失敗する。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(ECONNRESET));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 接続のリセットを CPLAT_ERR_EOF で返すこと。

    // [確認_異常系] - 詳細エラーに ECONNRESET を残すこと。
    EXPECT_EQ(static_cast<unsigned long>(ECONNRESET), detail.code);
}

// 送信がそのほかの errno で失敗した場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllMapsOtherSendError)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'a', 'b', 'c', 'd'};
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - send() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOMEM で失敗する。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(ENOMEM));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - ENOMEM を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
}

// 送信が 0 バイトを返した場合に、CPLAT_ERR_EOF を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, SendAllReportsEofOnZeroLengthSend)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'a', 'b', 'c', 'd'};
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - send() が 1 回呼び出されること。
    // [Pre-Assert手順] - 0 を返す。
    EXPECT_CALL(mock_socket, send(_, _, _, _, _, _, _)).WillOnce(Return(0));

    // Act
    const int rc = ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 送信できなかったことを CPLAT_ERR_EOF で返すこと。
}

// 相手が閉じた接続から受信した場合に、CPLAT_ERR_EOF を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvAllReportsEofWhenPeerClosed)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    ops_->conn_close(client_);
    client_ = nullptr; // [状態] - クライアント側の接続を閉じる。

    // Act
    char received[4] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 相手の切断を CPLAT_ERR_EOF で返すこと。
}

// 受信が EAGAIN を返した場合に、読み取り可能になるまで待って受信を続けることを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvAllWaitsWhenWouldBlock)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[4] = {'k', 'l', 'm', 'n'};

    // [状態確認] - クライアントから 4 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr));
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - recv() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EAGAIN で失敗し、2 回目は実際の recv() を呼ぶ。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _))
        .WillOnce(fail_with_errno(EAGAIN))
        .WillOnce(Invoke(delegate_real_recv));

    // Act
    char received[4] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 受信が成功すること。
    EXPECT_EQ(0, std::memcmp(payload, received, sizeof(payload))); // [確認_正常系] - 受信したデータが一致すること。
}

// 期限までにデータが届かない場合に、CPLAT_ERR_TIMEOUT を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvAllTimesOutWithoutData)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]

    // Act
    char received[4] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_100ms(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - 期限切れを CPLAT_ERR_TIMEOUT で返すこと。
}

// 残り時間を求められない場合に、待ち時間 0 で 1 回だけ確かめ、CPLAT_ERR_TIMEOUT を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvAllPollsWithoutWaitWhenRemainingTimeFails)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_poll> mock_poll;

    // [状態] - cplat_deadline_remaining_wait_milliseconds() は CPLAT_ERR_OUT_OF_RANGE を返す。
    ON_CALL(mock_cplat, cplat_deadline_remaining_wait_milliseconds(_, _)).WillByDefault(Return(CPLAT_ERR_OUT_OF_RANGE));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - wait_fd_ready() の中の poll() が、待ち時間 0 で 1 回呼び出されること。
    // [Pre-Assert手順] - 実際の poll() を呼ぶ。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("wait_fd_ready"), _, _, 0)).WillOnce(Invoke(delegate_real_poll));

    // Act
    // [手順] - データが届かない接続から、期限 2 秒で受信する。
    char received[4] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    // [確認_異常系] - 期限まで待たずに確かめた結果として、CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc);
}

// 受信が ECONNRESET で失敗した場合に、CPLAT_ERR_EOF を返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvAllReportsEofOnConnectionReset)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - recv() が 1 回呼び出されること。
    // [Pre-Assert手順] - ECONNRESET で失敗する。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(ECONNRESET));

    // Act
    char received[4] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 接続のリセットを CPLAT_ERR_EOF で返すこと。

    // [確認_異常系] - 詳細エラーに ECONNRESET を残すこと。
    EXPECT_EQ(static_cast<unsigned long>(ECONNRESET), detail.code);
}

// 受信がそのほかの errno で失敗した場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvAllMapsOtherRecvError)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - recv() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOMEM で失敗する。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(ENOMEM));

    // Act
    char received[4] = {};
    const int rc = ops_->conn_recv_all(server_conn_, received, sizeof(received), deadline_after_2s(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - ENOMEM を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
}

// 待たずに受信する操作が、受信できる分のデータを返し、データがなければ 0 バイトを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvSomeReturnsAvailableData)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[3] = {'e', 'f', 'g'};

    // [状態確認] - クライアントから 3 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr));

    // [状態確認] - 送ったデータがサーバー側で読み取り可能になること。
    ASSERT_EQ(0, ops_->conn_peer_alive(server_conn_));

    // Act
    char received[8] = {};
    size_t received_len = 99U;
    const int rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &received_len, nullptr);
    size_t empty_len = 99U;
    const int empty_rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &empty_len, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                                       // [確認_正常系] - 受信が成功すること。
    EXPECT_EQ(sizeof(payload), received_len);                      // [確認_正常系] - 届いた 3 バイトを受信すること。
    EXPECT_EQ(0, std::memcmp(payload, received, sizeof(payload))); // [確認_正常系] - 受信したデータが一致すること。
    EXPECT_EQ(CPLAT_OK, empty_rc);                                 // [確認_正常系] - データがなくても成功すること。
    EXPECT_EQ(0U, empty_len); // [確認_正常系] - データがなければ 0 バイトを返すこと。
}

// 待たずに受信する操作が、相手の切断を CPLAT_ERR_EOF で返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvSomeReportsEofWhenPeerClosed)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    ops_->conn_close(client_);
    client_ = nullptr; // [状態] - クライアント側の接続を閉じる。

    // Act
    char received[4] = {};
    size_t received_len = 99U;
    const int rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &received_len, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 相手の切断を CPLAT_ERR_EOF で返すこと。
    EXPECT_EQ(0U, received_len);  // [確認_異常系] - 受信したバイト数を 0 にすること。
}

// 待たずに受信する操作が、EINTR で中断された場合に、受信をやり直すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvSomeRetriesAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    const char payload[2] = {'h', 'i'};

    // [状態確認] - クライアントから 2 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, payload, sizeof(payload), deadline_after_2s(), nullptr));

    // [状態確認] - 送ったデータがサーバー側で読み取り可能になること。
    ASSERT_EQ(0, ops_->conn_peer_alive(server_conn_));
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - recv() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EINTR で失敗し、2 回目は実際の recv() を呼ぶ。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _))
        .WillOnce(fail_with_errno(EINTR))
        .WillOnce(Invoke(delegate_real_recv));

    // Act
    char received[4] = {};
    size_t received_len = 0U;
    const int rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &received_len, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                  // [確認_正常系] - 受信が成功すること。
    EXPECT_EQ(sizeof(payload), received_len); // [確認_正常系] - 届いた 2 バイトを受信すること。
}

// 待たずに受信する操作が、ECONNRESET を CPLAT_ERR_EOF で返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvSomeReportsEofOnConnectionReset)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - recv() が 1 回呼び出されること。
    // [Pre-Assert手順] - ECONNRESET で失敗する。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(ECONNRESET));

    // Act
    char received[4] = {};
    size_t received_len = 99U;
    const int rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &received_len, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, rc); // [確認_異常系] - 接続のリセットを CPLAT_ERR_EOF で返すこと。

    // [確認_異常系] - 詳細エラーに ECONNRESET を残すこと。
    EXPECT_EQ(static_cast<unsigned long>(ECONNRESET), detail.code);
}

// 待たずに受信する操作が、そのほかの errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, RecvSomeMapsOtherRecvError)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - recv() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOMEM で失敗する。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, _)).WillOnce(fail_with_errno(ENOMEM));

    // Act
    char received[4] = {};
    size_t received_len = 99U;
    const int rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &received_len, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - ENOMEM を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
}

// 相手の確認の受信が EINTR で中断された場合に、確認をやり直すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, PeerAliveRetriesAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - MSG_PEEK と MSG_DONTWAIT の論理和を指定した recv() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EINTR で失敗し、2 回目は実際の recv() を呼ぶ。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, MSG_PEEK | MSG_DONTWAIT))
        .WillOnce(fail_with_errno(EINTR))
        .WillOnce(Invoke(delegate_real_recv));

    // Act
    const int alive = ops_->conn_peer_alive(client_);

    // Assert
    EXPECT_EQ(1, alive); // [確認_正常系] - 相手が接続中なら、再利用できると判断すること。
}

// 相手の確認の受信がエラーで失敗した場合に、再利用できないと判断することを確認する。
TEST_F(ipcTransportUnixLinuxTest, PeerAliveRejectsRecvError)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - MSG_PEEK と MSG_DONTWAIT の論理和を指定した recv() が 1 回呼び出されること。
    // [Pre-Assert手順] - ECONNRESET で失敗する。
    EXPECT_CALL(mock_socket, recv(_, _, _, _, _, _, MSG_PEEK | MSG_DONTWAIT)).WillOnce(fail_with_errno(ECONNRESET));

    // Act
    const int alive = ops_->conn_peer_alive(client_);

    // Assert
    EXPECT_EQ(0, alive); // [確認_異常系] - 受信のエラーでは、再利用できないと判断すること。
}

// 送信側だけを閉じると、相手が EOF を受け取ることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ShutdownSendDeliversEofToPeer)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]

    // Act
    const int rc = ops_->conn_shutdown_send(client_, nullptr);
    char received[4] = {};
    size_t received_len = 99U;
    const int recv_rc = ops_->conn_recv_some(server_conn_, received, sizeof(received), &received_len, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);           // [確認_正常系] - 送信側を閉じられること。
    EXPECT_EQ(CPLAT_ERR_EOF, recv_rc); // [確認_正常系] - 相手が EOF を受け取ること。
}

// 送信側を閉じる操作が失敗した場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ShutdownSendFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    NiceMock<Mock_sys_socket> mock_socket;
    cplat_error detail{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SHUT_WR を指定した shutdown() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOTCONN で失敗する。
    EXPECT_CALL(mock_socket, shutdown(_, _, _, _, SHUT_WR)).WillOnce(fail_with_errno(ENOTCONN));

    // Act
    const int rc = ops_->conn_shutdown_send(client_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 対応のない errno を CPLAT_ERR_UNKNOWN で返すこと。
    EXPECT_EQ(static_cast<unsigned long>(ENOTCONN), detail.code); // [確認_異常系] - 詳細エラーに errno を残すこと。
}

// 閉じる操作と起こす操作に NULL を渡しても、何も閉じないことを確認する。
TEST_F(ipcTransportUnixLinuxTest, CloseOperationsIgnoreNull)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, close(_, _, _, _)).Times(0); // [Pre-Assert確認_異常系] - close() が呼び出されないこと。

    // [Pre-Assert確認_異常系] - write() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, write(_, _, _, _, _, _)).Times(0);

    // Act
    ops_->conn_close(nullptr);      // [手順] - 接続を閉じる操作に NULL を渡す。
    ops_->listener_close(nullptr);  // [手順] - リスナーを閉じる操作に NULL を渡す。
    ops_->reactor_wakeup(nullptr);  // [手順] - リアクターを起こす操作に NULL を渡す。
    ops_->reactor_destroy(nullptr); // [手順] - リアクターを破棄する操作に NULL を渡す。
}

// 無効なファイル記述子とロックを持つハンドルを閉じる場合に、それらを閉じずにハンドルを解放することを確認する。
TEST_F(ipcTransportUnixLinuxTest, CloseOperationsSkipInvalidResources)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    close(ipc_transport_unix_linux_inject_conn_fd(client_));

    // [状態] - クライアントの接続のファイル記述子を無効にする。
    ipc_transport_unix_linux_inject_set_conn_fd(client_, -1);
    close(ipc_transport_unix_linux_inject_listener_fd(listener_));
    ipc_transport_unix_linux_inject_set_listener_fd(listener_, -1); // [状態] - リスナーのファイル記述子を無効にする。
    close(ipc_transport_unix_linux_inject_reactor_wakeup_fd(reactor_));

    // [状態] - リアクターの起床用のファイル記述子を無効にする。
    ipc_transport_unix_linux_inject_set_reactor_wakeup_fd(reactor_, -1);

    // [状態] - リアクターのロックを取り外して破棄する。
    cplat_local_lock_dispose(ipc_transport_unix_linux_inject_take_reactor_lock(reactor_));
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, close(_, _, _, _)).Times(0); // [Pre-Assert確認_異常系] - close() が呼び出されないこと。

    // [Pre-Assert確認_異常系] - write() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, write(_, _, _, _, _, _)).Times(0);

    // Act
    ops_->reactor_wakeup(reactor_); // [手順] - 起床用のファイル記述子のないリアクターを起こす。
    ops_->reactor_destroy(reactor_);
    reactor_ = nullptr; // [手順] - ロックと起床用のファイル記述子のないリアクターを破棄する。
    ops_->conn_close(client_);
    client_ = nullptr; // [手順] - ファイル記述子のない接続を閉じる。
    ops_->listener_close(listener_);
    listener_ = nullptr; // [手順] - ファイル記述子のないリスナーを閉じる。
}

// リスナーが、作成ユーザーだけを許すアクセス権ポリシーを受け付けることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ListenerOpenAcceptsCurrentUserPolicy)
{
    // Arrange
    cplat_ipc_access_policy policy{};
    policy.mode = CPLAT_IPC_ACCESS_CURRENT_USER;

    // Act
    const int rc = ops_->listener_open(&resolved_, &policy, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);       // [確認_正常系] - リスナーを開けること。
    EXPECT_NE(nullptr, listener_); // [確認_正常系] - リスナーを返すこと。
}

// リスナーが、作成ユーザー以外を許すアクセス権ポリシーを CPLAT_ERR_UNSUPPORTED で拒否することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ListenerOpenRejectsUnsupportedPolicy)
{
    // Arrange
    cplat_ipc_access_policy policy{};
    policy.mode = CPLAT_IPC_ACCESS_GROUP;

    // Act
    const int rc = ops_->listener_open(&resolved_, &policy, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, rc); // [確認_異常系] - 対応しないポリシーを CPLAT_ERR_UNSUPPORTED で拒否すること。
    EXPECT_EQ(nullptr, listener_);        // [確認_異常系] - リスナーを返さないこと。
}

// listen が失敗した場合に、errno を変換した結果コードを返し、ソケットを閉じることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ListenerOpenListenFailure)
{
    // Arrange
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SOMAXCONN を指定した listen() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は EADDRINUSE で失敗し、以後は実際の listen() を呼ぶ。
    EXPECT_CALL(mock_socket, listen(_, _, _, _, SOMAXCONN))
        .WillOnce(fail_with_errno(EADDRINUSE))
        .WillRepeatedly(Invoke(delegate_real_listen));

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int retry_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, rc); // [確認_異常系] - EADDRINUSE を CPLAT_ERR_BUSY で返すこと。
    EXPECT_EQ(CPLAT_OK, retry_rc); // [確認_異常系] - ソケットが閉じられ、同じ名前で次のリスナーを開けること。
}

// 起床用の eventfd を作れない場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorCreateEventfdFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_eventfd> mock_eventfd;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - EFD_NONBLOCK と EFD_CLOEXEC の論理和を指定した eventfd() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOMEM で失敗する。
    EXPECT_CALL(mock_eventfd, eventfd(_, _, _, 0U, EFD_NONBLOCK | EFD_CLOEXEC)).WillOnce(fail_with_errno(ENOMEM));

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - ENOMEM を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。
}

// 最大同時接続数まで登録したリアクターが、次の接続の登録を CPLAT_ERR_LIMIT_EXCEEDED で拒否することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorAddConnRejectsWhenFull)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));

    // [状態確認] - 最大同時接続数が 1 のリアクターを作れること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_create(listener_, 1U, &reactor_, nullptr));
    connect_pair(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    int first_tag = 1;
    int second_tag = 2;

    // Act
    const int first_rc = ops_->reactor_add_conn(reactor_, server_conn_, &first_tag, nullptr);
    const int second_rc = ops_->reactor_add_conn(reactor_, client_, &second_tag, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, first_rc); // [確認_正常系] - 1 つ目の接続を登録できること。

    // [確認_異常系] - 2 つ目の接続を CPLAT_ERR_LIMIT_EXCEEDED で拒否すること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, second_rc);
}

// 接続を監視対象から外すと、その接続だけがイベントを返さなくなることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorRemoveConnRemovesOnlyMatchingConn)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    int server_tag = 1;
    int client_tag = 2;

    // [状態確認] - サーバー側の接続を登録できること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, server_conn_, &server_tag, nullptr));

    // [状態確認] - クライアント側の接続を登録できること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, client_, &client_tag, nullptr));
    const char byte = 'x';

    // [状態確認] - クライアントから 1 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, &byte, 1U, deadline_after_2s(), nullptr));

    // [状態確認] - サーバーから 1 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(server_conn_, &byte, 1U, deadline_after_2s(), nullptr));

    // Act
    ops_->reactor_remove_conn(reactor_, client_); // [手順] - クライアント側の接続を監視対象から外す。
    ops_->reactor_remove_conn(reactor_, client_); // [手順] - 外した接続を、もう一度外す。
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - リアクターの待機が成功すること。
    ASSERT_EQ(1U, count);    // [確認_正常系] - イベントが 1 件だけ届くこと。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE,
              events[0].kind);                   // [確認_正常系] - 読み取り可能のイベントであること。
    EXPECT_EQ(&server_tag, events[0].user_data); // [確認_正常系] - 外していない接続のイベントであること。
}

// リアクターの待機が、無効な待機時間を CPLAT_ERR_INVALID_ARGUMENT で拒否することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitRejectsInvalidTimeout)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    cplat_timespan invalid{};
    invalid.tv_sec = 0;
    invalid.tv_nsec = 1000000000; // [状態] - ナノ秒部が範囲外の待機時間を用意する。

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, invalid, events, 4U, &count, nullptr);

    // Assert
    // [確認_異常系] - 無効な待機時間を CPLAT_ERR_INVALID_ARGUMENT で拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc);
}

// イベントがないまま待機時間が過ぎた場合に、イベントを返さずに成功することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitTimesOutWithoutEvents)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(10), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - リアクターの待機が成功すること。
    EXPECT_EQ(0U, count);    // [確認_正常系] - イベントを返さないこと。
}

// poll が EINTR で中断された場合に、残り時間で待ち直し、期限まで待ってからイベントを返さずに成功することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitKeepsWaitingAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_poll> mock_poll;
    int retry_timeout_ms = -2;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - unix_linux_reactor_wait() の中の poll() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は EINTR で失敗し、2 回目は待ち時間を記録して実際の poll() を呼ぶ。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, _))
        .WillOnce(fail_with_errno(EINTR))
        .WillOnce(Invoke(
            [&retry_timeout_ms](const char *file, const int line, const char *func, struct pollfd *fds, nfds_t nfds,
                                int timeout)
            {
                retry_timeout_ms = timeout;
                return delegate_real_poll(file, line, func, fds, nfds, timeout);
            }));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const auto started = std::chrono::steady_clock::now();
    const int rc = ops_->reactor_wait(reactor_, span_ms(200), events, 4U, &count, nullptr);
    const auto elapsed = std::chrono::steady_clock::now() - started;

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_正常系] - 中断されても、リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);             // [確認_正常系] - イベントを返さないこと。
    EXPECT_GT(retry_timeout_ms, 0);   // [確認_正常系] - 待ち直す poll() に、残り時間を渡すこと。
    EXPECT_LE(retry_timeout_ms, 200); // [確認_正常系] - 待ち直す時間が、最初の待機時間を超えないこと。

    // [確認_正常系] - 期限 (200 ミリ秒) の前に戻らないこと。
    EXPECT_GE(std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count(), 200);
}

// poll が EINTR で中断された後に残り時間を求められない場合に、待ち時間 0 で 1 回だけ確かめて成功することを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitPollsWithoutWaitWhenRemainingTimeFailsAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_poll> mock_poll;

    // [状態] - cplat_deadline_remaining_wait_milliseconds() は CPLAT_ERR_OUT_OF_RANGE を返す。
    ON_CALL(mock_cplat, cplat_deadline_remaining_wait_milliseconds(_, _)).WillByDefault(Return(CPLAT_ERR_OUT_OF_RANGE));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - unix_linux_reactor_wait() の中の poll() が 1 回目に EINTR で失敗すること。
    // [Pre-Assert手順] - 待ち時間 1000 ミリ秒の 1 回目は EINTR で失敗する。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, 1000)).WillOnce(fail_with_errno(EINTR));

    // [Pre-Assert確認_異常系] - 待ち直す poll() が、待ち時間 0 で 1 回呼び出されること。
    // [Pre-Assert手順] - 実際の poll() を呼ぶ。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, 0)).WillOnce(Invoke(delegate_real_poll));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);    // [確認_正常系] - イベントを返さないこと。
}

// 待機の期限を作れない場合に、poll を呼ばずに、その結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitReturnsDeadlineFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_poll> mock_poll;

    // [状態] - cplat_deadline_from_timespan() は CPLAT_ERR_UNKNOWN を返す。
    ON_CALL(mock_cplat, cplat_deadline_from_timespan(_, _)).WillByDefault(Return(CPLAT_ERR_UNKNOWN));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - unix_linux_reactor_wait() の中の poll() が呼び出されないこと。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, _)).Times(0);

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 期限の作成の失敗の結果コードを返すこと。
    EXPECT_EQ(0U, count);             // [確認_異常系] - イベントを返さないこと。
}

// poll が失敗した場合に、errno を変換した結果コードを返すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitPollFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    NiceMock<Mock_poll> mock_poll;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - unix_linux_reactor_wait() の中の poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - ENOMEM で失敗する。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, _)).WillOnce(fail_with_errno(ENOMEM));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - ENOMEM を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(0U, count);                   // [確認_異常系] - イベントを返さないこと。
}

// リアクターを起こすと、待機がイベントを返さずに終わり、起床の通知を読み捨てることを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWakeupEndsWaitAndIsDrained)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    int server_tag = 1;

    // [状態確認] - データの届いていない接続を登録できること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, server_conn_, &server_tag, nullptr));

    // Act
    ops_->reactor_wakeup(reactor_); // [手順] - リアクターを起こす。
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    size_t next_count = 99U;
    const int next_rc = ops_->reactor_wait(reactor_, span_ms(10), events, 4U, &next_count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);      // [確認_正常系] - 起こされた待機が成功すること。
    EXPECT_EQ(0U, count);         // [確認_正常系] - データの届いていない接続のイベントを返さないこと。
    EXPECT_EQ(CPLAT_OK, next_rc); // [確認_正常系] - 次の待機が成功すること。
    EXPECT_EQ(0U, next_count);    // [確認_正常系] - 起床の通知が読み捨てられ、次の待機はイベントを返さないこと。
}

// 受け付けのイベントがイベントの格納先の要素数に達した場合に、残りの受け付けを次の待機に回すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitStopsAcceptingAtMaxEvents)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]

    // [状態確認] - 1 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr));
    cplat_ipc_internal_transport_conn *second_client = nullptr;

    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &second_client, nullptr));

    // Act
    cplat_ipc_internal_reactor_event first_event{};
    size_t first_count = 0U;
    const int first_rc = ops_->reactor_wait(reactor_, span_ms(1000), &first_event, 1U, &first_count, nullptr);
    cplat_ipc_internal_reactor_event second_event{};
    size_t second_count = 0U;
    const int second_rc = ops_->reactor_wait(reactor_, span_ms(1000), &second_event, 1U, &second_count, nullptr);
    server_conn_ = (first_count == 1U) ? first_event.accepted_conn : nullptr; // [手順] - 1 つ目の接続を取り出す。
    ops_->conn_close((second_count == 1U) ? second_event.accepted_conn : nullptr);
    ops_->conn_close(second_client); // [手順] - 2 つ目の接続を閉じる。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_rc); // [確認_正常系] - 1 回目の待機が成功すること。
    EXPECT_EQ(1U, first_count);    // [確認_正常系] - 要素数の 1 件だけを返すこと。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT,
              first_event.kind);    // [確認_正常系] - 受け付けのイベントであること。
    EXPECT_EQ(CPLAT_OK, second_rc); // [確認_正常系] - 2 回目の待機が成功すること。
    EXPECT_EQ(1U, second_count);    // [確認_正常系] - 残りの受け付けを返すこと。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT,
              second_event.kind); // [確認_正常系] - 受け付けのイベントであること。
}

// 受け付けでイベントの格納先が埋まった場合に、接続のイベントを次の待機に回すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitDefersConnEventsAtMaxEvents)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    int server_tag = 1;

    // [状態確認] - サーバー側の接続を登録できること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, server_conn_, &server_tag, nullptr));
    const char byte = 'x';

    // [状態確認] - クライアントから 1 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, &byte, 1U, deadline_after_2s(), nullptr));
    cplat_ipc_internal_transport_conn *second_client = nullptr;

    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &second_client, nullptr));

    // Act
    cplat_ipc_internal_reactor_event first_event{};
    size_t first_count = 0U;
    const int first_rc = ops_->reactor_wait(reactor_, span_ms(1000), &first_event, 1U, &first_count, nullptr);
    cplat_ipc_internal_reactor_event second_event{};
    size_t second_count = 0U;
    const int second_rc = ops_->reactor_wait(reactor_, span_ms(1000), &second_event, 1U, &second_count, nullptr);
    ops_->conn_close((first_count == 1U) ? first_event.accepted_conn : nullptr);
    ops_->conn_close(second_client); // [手順] - 2 つ目の接続を閉じる。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_rc); // [確認_正常系] - 1 回目の待機が成功すること。
    EXPECT_EQ(1U, first_count);    // [確認_正常系] - 要素数の 1 件だけを返すこと。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT,
              first_event.kind);    // [確認_正常系] - 受け付けのイベントを先に返すこと。
    EXPECT_EQ(CPLAT_OK, second_rc); // [確認_正常系] - 2 回目の待機が成功すること。
    EXPECT_EQ(1U, second_count);    // [確認_正常系] - 残りのイベントを返すこと。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE,
              second_event.kind);                   // [確認_正常系] - 読み取り可能のイベントであること。
    EXPECT_EQ(&server_tag, second_event.user_data); // [確認_正常系] - 登録した接続のイベントであること。
}

// poll の間に監視対象から外された接続のイベントを返さないことを確認する。
TEST_F(ipcTransportUnixLinuxTest, ReactorWaitSkipsConnRemovedDuringPoll)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]
    connect_pair();  // [サブ手順参照 名前=ipcTransportUnixLinuxTest.connect_pair]
    int server_tag = 1;

    // [状態確認] - サーバー側の接続を登録できること。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, server_conn_, &server_tag, nullptr));
    const char byte = 'x';

    // [状態確認] - クライアントから 1 バイトを送れること。
    ASSERT_EQ(CPLAT_OK, ops_->conn_send_all(client_, &byte, 1U, deadline_after_2s(), nullptr));
    NiceMock<Mock_poll> mock_poll;
    const cplat_ipc_internal_transport_ops *ops = ops_;
    cplat_ipc_internal_transport_reactor *reactor = reactor_;
    cplat_ipc_internal_transport_conn *server_conn = server_conn_;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - unix_linux_reactor_wait() の中の poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - サーバー側の接続を監視対象から外した後、実際の poll() を呼ぶ。
    EXPECT_CALL(mock_poll, poll(_, _, StrEq("unix_linux_reactor_wait"), _, _, _))
        .WillOnce(Invoke(
            [ops, reactor, server_conn](const char *file, const int line, const char *func, struct pollfd *fds,
                                        nfds_t nfds, int timeout)
            {
                ops->reactor_remove_conn(reactor, server_conn);
                return delegate_real_poll(file, line, func, fds, nfds, timeout);
            }));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - リアクターの待機が成功すること。
    EXPECT_EQ(0U, count);    // [確認_正常系] - 監視対象から外された接続のイベントを返さないこと。
}

// 受け付けの accept4 が EINTR で中断された場合に、受け付けをやり直すことを確認する。
TEST_F(ipcTransportUnixLinuxTest, AcceptRetriesAfterEintr)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixLinuxTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr));
    NiceMock<Mock_sys_socket> mock_socket;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - SOCK_NONBLOCK と SOCK_CLOEXEC の論理和を指定した accept4() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は EINTR で失敗し、以後は実際の accept4() を呼ぶ。
    EXPECT_CALL(mock_socket, accept4(_, _, _, _, _, _, SOCK_NONBLOCK | SOCK_CLOEXEC))
        .WillOnce(fail_with_errno(EINTR))
        .WillRepeatedly(Invoke(delegate_real_accept4));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    if ((rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        server_conn_ = events[0].accepted_conn; // [手順] - サーバー側で受け付けた接続を取り出す。
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_正常系] - リアクターの待機が成功すること。
    EXPECT_EQ(1U, count);             // [確認_正常系] - 受け付けのイベントを 1 件返すこと。
    EXPECT_NE(nullptr, server_conn_); // [確認_正常系] - 受け付けた接続を返すこと。
}

/*
 * 次の条件は、到達できない (how-to-test.md「到達できない条件への対処」手順 3)。
 * - unix_linux_conn_send_all、unix_linux_conn_recv_all、unix_linux_conn_recv_some の
 *   (err == EWOULDBLOCK) と、unix_linux_conn_peer_alive の (errno == EWOULDBLOCK) が真になる分岐:
 *   Linux では EWOULDBLOCK と EAGAIN が同じ値のため、直前の (err == EAGAIN) が真になり、
 *   EWOULDBLOCK の比較は偽の場合にだけ評価される。
 * - unix_linux_reactor_wait の (entry == NULL) が真になる分岐:
 *   poll_map の 2 番目以降の要素は、直前で &reactor->entries[i] を設定しており、NULL にならない。
 *   NULL を設定するのは、poll_map の先頭の 2 つ (起床用と待ち受け) だけで、ループは 2 番目から始まる。
 */

} // namespace

#endif // PLATFORM_LINUX
