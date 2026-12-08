#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #define _HAS_STD_BYTE 0
    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_winsock.h>

    #include <afunix.h>
    #include <cplat/base/result.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/runtime/process.h>
    #include <cplat/ipc/ipc.h>
    #include <cplat_ipc/ipc_transport.h>

    #include "../cplat_ipc_test_alloc_inject.h"

    #include <algorithm>
    #include <atomic>
    #include <cstring>
    #include <filesystem>
    #include <memory>
    #include <mutex>
    #include <string>
    #include <vector>

using testing::_;
using testing::AnyNumber;
using testing::AtLeast;
using testing::Invoke;
using testing::NiceMock;
using testing::StrEq;

namespace
{

std::atomic<uint32_t> g_seq{1U};

cplat_timespan span_ms(int64_t milliseconds)
{
    cplat_timespan value{};
    EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(milliseconds, &value));

    return value;
}

// 呼び出しの期限を、現在から 2 秒後にする。
cplat_deadline deadline_after_2s()
{
    cplat_deadline deadline{};
    const cplat_timespan timeout = span_ms(2000);
    EXPECT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    return deadline;
}

// SIO_AF_UNIX_GETPEERPID の結果として、System プロセスの PID 4 を返す。
int getpeerpid_returns_system(const char *, const int, const char *, SOCKET, DWORD, LPVOID, DWORD, LPVOID out_buffer,
                              DWORD, LPDWORD bytes_returned, LPWSAOVERLAPPED, LPWSAOVERLAPPED_COMPLETION_ROUTINE)
{
    *static_cast<ULONG *>(out_buffer) = 4U;
    *bytes_returned = 0U;

    return 0;
}

// SIO_AF_UNIX_GETPEERPID の失敗を返す。
int getpeerpid_fails(const char *, const int, const char *, SOCKET, DWORD, LPVOID, DWORD, LPVOID, DWORD, LPDWORD,
                     LPWSAOVERLAPPED, LPWSAOVERLAPPED_COMPLETION_ROUTINE)
{
    WSASetLastError(WSAEOPNOTSUPP);
    return SOCKET_ERROR;
}

class ipcTransportUnixWindowsTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        ops_ = cplat_ipc_internal_transport_unix_windows_ops();
        const uint32_t id = g_seq.fetch_add(1U);
        const std::filesystem::path base =
            std::filesystem::temp_directory_path() /
            ("pos_uw_" + std::to_string(cplat_process_get_pid()) + "_" + std::to_string(id));
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        base_dir_ = base.string();
        instance_ = "uw" + std::to_string(id);

        cplat_ipc_endpoint ep{};
        ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
        ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = "t";
        ep.custom_dir = base_dir_.c_str();
        ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved_, nullptr));
    }

    void TearDown() override
    {
        if (client_ != nullptr)
        {
            ops_->conn_close(client_);
        }

        if (server_conn_ != nullptr)
        {
            ops_->conn_close(server_conn_);
        }

        if (reactor_ != nullptr)
        {
            ops_->reactor_destroy(reactor_);
        }

        if (listener_ != nullptr)
        {
            ops_->listener_close(listener_);
        }

        std::error_code ec;
        std::filesystem::remove_all(base_dir_, ec);
    }

    // リスナーとリアクターを開く。
    // [サブ手順 名前=ipcTransportUnixWindowsTest.open_listener]
    void open_listener()
    {
        // [状態確認] - リスナーを開けること。
        ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));

        // [状態確認] - リアクターを作れること。
        ASSERT_EQ(CPLAT_OK, ops_->reactor_create(listener_, 8U, &reactor_, nullptr));
    }

    // [サブ手順終了]

    // リアクターを 1 回待ち、受け付けのイベントがあれば、受け付けた接続を server_conn_ へ取り出す。
    // 待機の結果とイベントの数を返す。
    int wait_accept(size_t *count_out)
    {
        cplat_ipc_internal_reactor_event events[4];
        size_t count = 0U;
        const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
        if ((rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
        {
            server_conn_ = events[0].accepted_conn;
        }

        *count_out = count;

        return rc;
    }

    const cplat_ipc_internal_transport_ops *ops_ = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved_{};
    std::string base_dir_;
    std::string instance_;
    cplat_ipc_internal_transport_listener *listener_ = nullptr;
    cplat_ipc_internal_transport_reactor *reactor_ = nullptr;
    cplat_ipc_internal_transport_conn *client_ = nullptr;
    cplat_ipc_internal_transport_conn *server_conn_ = nullptr;
};

// クライアントは、接続先のサーバーが別のユーザーのプロセスの場合は CPLAT_ERR_PERMISSION_DENIED で、
// 接続相手の PID を得られない場合は CPLAT_ERR_UNSUPPORTED で、接続を拒否することを確認する。
// pos-req: id=POS-IPC-FUNC-004; uuid=21dd1a57-0e06-4ec1-9d5f-ee91940e0706
TEST_F(ipcTransportUnixWindowsTest, ClientRejectsServerOfDifferentUser)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixWindowsTest.open_listener]
    NiceMock<Mock_winsock> mock_winsock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SIO_AF_UNIX_GETPEERPID を指定した WSAIoctl() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は System プロセスの PID 4 を返し、2 回目は失敗 (SOCKET_ERROR) を返す。
    EXPECT_CALL(mock_winsock, WSAIoctl(_, _, _, _, SIO_AF_UNIX_GETPEERPID, _, _, _, _, _, _, _))
        .WillOnce(Invoke(getpeerpid_returns_system))
        .WillOnce(Invoke(getpeerpid_fails));

    // Act
    cplat_ipc_internal_transport_conn *first_conn = nullptr;
    const int first_rc = ops_->client_connect(&resolved_, deadline_after_2s(), &first_conn, nullptr);
    cplat_ipc_internal_transport_conn *second_conn = nullptr;
    const int second_rc = ops_->client_connect(&resolved_, deadline_after_2s(), &second_conn, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, first_rc); // [確認_異常系] - 別のユーザーのサーバーへの接続を拒否すること。
    EXPECT_EQ(nullptr, first_conn);                   // [確認_異常系] - 接続ハンドルを返さないこと。

    // [確認_異常系] - 接続相手の PID を得られない接続を CPLAT_ERR_UNSUPPORTED で拒否すること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, second_rc);
    EXPECT_EQ(nullptr, second_conn); // [確認_異常系] - 接続ハンドルを返さないこと。
}

// クライアントは、接続相手の PID を得られない場合に、CPLAT_ERR_UNSUPPORTED で接続を拒否し、
// 詳細エラーに WSA のエラー番号を残すことを確認する。
// pos-req: id=POS-IPC-FUNC-004; uuid=21dd1a57-0e06-4ec1-9d5f-ee91940e0706
TEST_F(ipcTransportUnixWindowsTest, ClientReportsUnsupportedWhenPeerPidIsUnavailable)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixWindowsTest.open_listener]
    NiceMock<Mock_winsock> mock_winsock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SIO_AF_UNIX_GETPEERPID を指定した WSAIoctl() が 1 回呼び出されること。
    // [Pre-Assert手順] - 失敗 (SOCKET_ERROR、WSAEOPNOTSUPP) を返す。
    EXPECT_CALL(mock_winsock, WSAIoctl(_, _, _, _, SIO_AF_UNIX_GETPEERPID, _, _, _, _, _, _, _))
        .WillOnce(Invoke(getpeerpid_fails));

    // Act
    cplat_error detail{};
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, rc); // [確認_異常系] - 接続を CPLAT_ERR_UNSUPPORTED で拒否すること。
    EXPECT_EQ(nullptr, client_);          // [確認_異常系] - 接続ハンドルを返さないこと。

    // [確認_異常系] - 詳細エラーに WSA のエラー番号 (WSAEOPNOTSUPP) が残ること。
    EXPECT_EQ(static_cast<unsigned long>(WSAEOPNOTSUPP), detail.code);
}

// サーバーは、接続相手の PID を得られない接続を閉じた後も、次の接続を受け付けることを確認する。
// pos-req: id=POS-IPC-FUNC-004; uuid=21dd1a57-0e06-4ec1-9d5f-ee91940e0706
TEST_F(ipcTransportUnixWindowsTest, ServerKeepsAcceptingAfterPeerPidIsUnavailable)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixWindowsTest.open_listener]
    cplat_ipc_internal_transport_conn *rejected_client = nullptr;

    // [状態確認] - 1 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &rejected_client, nullptr));
    NiceMock<Mock_winsock> mock_winsock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SIO_AF_UNIX_GETPEERPID を指定した WSAIoctl() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は失敗 (SOCKET_ERROR、WSAEOPNOTSUPP) を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_winsock, WSAIoctl(_, _, _, _, SIO_AF_UNIX_GETPEERPID, _, _, _, _, _, _, _))
        .WillOnce(Invoke(getpeerpid_fails))
        .WillRepeatedly(Invoke(delegate_real_WSAIoctl));

    // Act
    size_t rejected_count = 99U;
    const int rejected_rc = wait_accept(&rejected_count);
    const int rejected_alive = ops_->conn_peer_alive(rejected_client);
    ops_->conn_close(rejected_client); // [手順] - 拒否された 1 つ目のクライアントを閉じる。

    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr));
    size_t accepted_count = 0U;
    const int accepted_rc = wait_accept(&accepted_count);

    // Assert
    EXPECT_EQ(CPLAT_OK, rejected_rc); // [確認_異常系] - リアクターの待機は成功すること。
    EXPECT_EQ(0U, rejected_count);    // [確認_異常系] - 拒否した接続の受け付けイベントを返さないこと。
    EXPECT_EQ(0, rejected_alive);     // [確認_異常系] - 接続を閉じ、クライアントが切断を観測すること。
    EXPECT_EQ(CPLAT_OK, accepted_rc); // [確認_正常系] - 次のリアクターの待機が成功すること。
    EXPECT_EQ(1U, accepted_count);    // [確認_正常系] - 次の接続の受け付けイベントを返すこと。
    EXPECT_NE(nullptr, server_conn_); // [確認_正常系] - 次の接続を受け付けること。
}

// サーバーは、接続してきたクライアントが別のユーザーのプロセスの場合、または接続相手の PID を得られない場合に、
// 接続を閉じて受け付けのイベントを返さないことを確認する。
// pos-req: id=POS-IPC-FUNC-004; uuid=21dd1a57-0e06-4ec1-9d5f-ee91940e0706
TEST_F(ipcTransportUnixWindowsTest, ServerRejectsClientOfDifferentUser)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixWindowsTest.open_listener]

    // [状態確認] - 1 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr));
    cplat_ipc_internal_transport_conn *second_client = nullptr;

    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &second_client, nullptr));
    NiceMock<Mock_winsock> mock_winsock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SIO_AF_UNIX_GETPEERPID を指定した WSAIoctl() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は System プロセスの PID 4 を返し、2 回目は失敗 (SOCKET_ERROR) を返す。
    EXPECT_CALL(mock_winsock, WSAIoctl(_, _, _, _, SIO_AF_UNIX_GETPEERPID, _, _, _, _, _, _, _))
        .WillOnce(Invoke(getpeerpid_returns_system))
        .WillOnce(Invoke(getpeerpid_fails));

    // Act
    size_t count = 99U;
    const int rc = wait_accept(&count);
    const int first_alive = ops_->conn_peer_alive(client_);
    const int second_alive = ops_->conn_peer_alive(second_client);
    ops_->conn_close(second_client);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_異常系] - リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);    // [確認_異常系] - 拒否した接続の受け付けイベントを返さないこと。

    // [確認_異常系] - 別のユーザーのクライアントの接続を閉じ、クライアントが切断を観測すること。
    EXPECT_EQ(0, first_alive);

    // [確認_異常系] - 確かめられないクライアントの接続を閉じ、クライアントが切断を観測すること。
    EXPECT_EQ(0, second_alive);
}

// 接続の領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、ソケットを閉じることを確認する。
TEST_F(ipcTransportUnixWindowsTest, ClientConnectConnAllocationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixWindowsTest.open_listener]
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_client_connect", 1, record);

    // [Pre-Assert確認_異常系] - unix_win_client_connect() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr);
    size_t count = 0U;
    (void)wait_accept(&count); // [手順] - サーバー側で受け付けた接続を取り出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, client_);            // [確認_異常系] - 接続ハンドルを返さないこと。
    ASSERT_NE(nullptr, server_conn_);       // [確認_異常系] - サーバー側では接続を受け付けていること。

    // [確認_異常系] - クライアントのソケットが閉じられ、サーバー側が切断を観測すること。
    EXPECT_EQ(0, ops_->conn_peer_alive(server_conn_));
}

// リスナーの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、ソケット、ソケット ファイル、
// 名前付きミューテックスを解放することを確認する。
TEST_F(ipcTransportUnixWindowsTest, ListenerOpenListenerAllocationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_listener_open", 1, record);

    // [Pre-Assert確認_異常系] - unix_win_listener_open() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int retry_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(CPLAT_OK, retry_rc);          // [確認_異常系] - 資源が解放され、同じ宛先で次のリスナーを開けること。
}

// リアクターの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返すことを確認する。
TEST_F(ipcTransportUnixWindowsTest, ReactorCreateReactorAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_reactor_create", 1, record);

    // [Pre-Assert確認_異常系] - unix_win_reactor_create() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。
}

// リアクターの entries の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcTransportUnixWindowsTest, ReactorCreateEntriesAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_reactor_create", 2, record);

    // [Pre-Assert確認_異常系] - unix_win_reactor_create() の中の cplat_calloc() が 2 回以上呼び出されること。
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
TEST_F(ipcTransportUnixWindowsTest, ReactorCreatePollFdsAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_reactor_create", 3, record);

    // [Pre-Assert確認_異常系] - unix_win_reactor_create() の中の cplat_calloc() が 3 回以上呼び出されること。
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
TEST_F(ipcTransportUnixWindowsTest, ReactorCreatePollMapAllocationFailure)
{
    // Arrange
    // [状態確認] - リスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_reactor_create", 4, record);

    // [Pre-Assert確認_異常系] - unix_win_reactor_create() の中の cplat_calloc() が 4 回以上呼び出されること。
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

// 受け付けた接続の領域の確保に失敗した場合に、受け付けのイベントを返さずに接続を閉じ、
// 次の待機で次の接続を受け付けることを確認する。
TEST_F(ipcTransportUnixWindowsTest, ReactorWaitConnAllocationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportUnixWindowsTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &client_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "unix_win_reactor_wait", 1, record);

    // [Pre-Assert確認_異常系] - unix_win_reactor_wait() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    size_t count = 99U;
    const int rc = wait_accept(&count);
    const int alive = ops_->conn_peer_alive(client_);
    cplat_ipc_internal_transport_conn *second_client = nullptr;

    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_2s(), &second_client, nullptr));
    size_t second_count = 0U;
    const int second_rc = wait_accept(&second_count);
    ops_->conn_close(second_client);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_異常系] - 確保に失敗しても、リアクターの待機は成功すること。
    EXPECT_EQ(0U, count);             // [確認_異常系] - 受け付けのイベントを返さないこと。
    EXPECT_EQ(0, alive);              // [確認_異常系] - サーバーが接続を閉じ、クライアントが切断を観測すること。
    EXPECT_EQ(CPLAT_OK, second_rc);   // [確認_正常系] - 次のリアクターの待機が成功すること。
    EXPECT_NE(nullptr, server_conn_); // [確認_正常系] - 次の接続を受け付けること。
}

// 名前の解決が、107 バイトのソケットのパスを受け付け、108 バイトのパスを、ディレクトリを作る前に
// CPLAT_ERR_INVALID_ARGUMENT で拒否することを確認する。
TEST_F(ipcTransportUnixWindowsTest, TooLongSocketPathIsRejectedBeforeMakedirs)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const std::string suffix = "/t.sock";

    // [状態確認] - 固定のディレクトリと接尾辞の長さが、107 バイトより短いこと。
    ASSERT_LT(base_dir_.size() + 1U + suffix.size(), 107U);

    // [手順] - ディレクトリを延ばし、ソケットのパスの長さを 107 バイトと 108 バイトにする。
    const std::string exact_dir = base_dir_ + "/" + std::string(107U - base_dir_.size() - 1U - suffix.size(), 'd');
    const std::string over_dir = exact_dir + "d";
    cplat_ipc_endpoint ep{};
    ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
    ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
    ep.namespace_name = "cplat-ipc";
    ep.instance_name = instance_.c_str();
    ep.target_name = "t";
    cplat_ipc_internal_resolved_endpoint exact_resolved{};
    cplat_ipc_internal_resolved_endpoint over_resolved{};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_makedirs() が呼び出されないこと。
    EXPECT_CALL(mock_cplat, cplat_makedirs(_, _)).Times(0);

    // Act
    ep.custom_dir = exact_dir.c_str();
    const int exact_rc = cplat_ipc_internal_endpoint_resolve(&ep, &exact_resolved, nullptr);
    ep.custom_dir = over_dir.c_str();
    const int over_rc = cplat_ipc_internal_endpoint_resolve(&ep, &over_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, exact_rc);                        // [確認_正常系] - 107 バイトのパスを受け付けること。
    EXPECT_EQ(107U, std::strlen(exact_resolved.address)); // [確認_正常系] - 解決したパスが 107 バイトであること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_rc);       // [確認_異常系] - 108 バイトのパスを拒否すること。
}

/*
 * 次の条件は、到達できない (how-to-test.md「到達できない条件への対処」手順 3)。
 * - prod/libsrc/cplat_ipc/ipc_endpoint.c の resolve_unix_socket_path の、custom_dir を base_dir へ写す
 *   cplat_snprintf() と、base_dir を parent_dir へ写す cplat_snprintf() が CPLAT_OK 以外を返す分岐:
 *   直前の strlen() の検査で、写す文字列が宛先に収まることを確かめているため、書式化は失敗しない。
 *   戻り値の検査は、戻り値を捨てない規範のために残している。
 */

} // namespace

#endif // PLATFORM_WINDOWS
