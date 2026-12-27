#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #define _HAS_STD_BYTE 0
    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <cplat/base/result.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/runtime/process.h>
    #include <cplat_ipc/ipc_transport.h>

    #include "../../cplat_test_wait_timer.h"
    #include "../cplat_ipc_test_alloc_inject.h"
    #include "../cplat_ipc_test_peer_inject.h"

    #include <algorithm>
    #include <atomic>
    #include <chrono>
    #include <cstdio>
    #include <memory>
    #include <mutex>
    #include <string>
    #include <vector>

using testing::_;
using testing::AnyNumber;
using testing::AtLeast;
using testing::DoAll;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

namespace
{

std::atomic<uint32_t> g_pipe_seq{1U};

// 完了通知を取り出せずに期限が切れた場合の GetQueuedCompletionStatus の結果を返す。
BOOL gqcs_timed_out(const char *, const int, const char *, HANDLE, LPDWORD, PULONG_PTR, LPOVERLAPPED *overlapped, DWORD)
{
    *overlapped = NULL;
    SetLastError(WAIT_TIMEOUT);

    return FALSE;
}

// ConnectNamedPipe の前にクライアントが接続済みだった場合の結果 (ERROR_PIPE_CONNECTED) を返す。
BOOL connect_named_pipe_already_connected(const char *, const int, const char *, HANDLE, LPOVERLAPPED)
{
    SetLastError(ERROR_PIPE_CONNECTED);
    return FALSE;
}

// 完了通知の投入の失敗を返す。
BOOL post_completion_fails(const char *, const int, const char *, HANDLE, DWORD, ULONG_PTR, LPOVERLAPPED)
{
    SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
}

cplat_timespan span_ms(int64_t milliseconds)
{
    cplat_timespan value{};
    EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(milliseconds, &value));

    return value;
}

cplat_deadline deadline_after_ms(int64_t milliseconds)
{
    cplat_deadline deadline{};
    const cplat_timespan timeout = span_ms(milliseconds);
    EXPECT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    return deadline;
}

class ipcTransportPipeTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        ops_ = cplat_ipc_internal_transport_pipe_windows_ops();
        resolved_.scope = CPLAT_IPC_SCOPE_CUSTOM;
        std::snprintf(resolved_.address, sizeof(resolved_.address), "\\\\.\\pipe\\cplat-ipc-transport-test-%u-%u",
                      static_cast<unsigned>(cplat_process_get_pid()), static_cast<unsigned>(g_pipe_seq.fetch_add(1U)));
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
            // 取り消した入出力の完了通知を受け取ってから破棄する。
            EXPECT_EQ(CPLAT_OK, ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr));
            ops_->reactor_destroy(reactor_);
        }

        if (listener_ != nullptr)
        {
            ops_->listener_close(listener_);
        }
    }

    // リスナーとリアクターを開く。
    // [サブ手順 名前=ipcTransportPipeTest.open_listener]
    void open_listener()
    {
        // [状態確認] - 名前付きパイプのリスナーを開けること。
        ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));

        // [状態確認] - リアクターを作れること (接続の受け付けを開始する)。
        ASSERT_EQ(CPLAT_OK, ops_->reactor_create(listener_, 8U, &reactor_, nullptr));
    }

    // [サブ手順終了]

    // クライアントを接続し、サーバー側で受け付けた接続をリアクターで監視する。
    // [サブ手順 名前=ipcTransportPipeTest.connect_and_watch]
    void connect_and_watch()
    {
        // [状態確認] - クライアントが接続できること。
        ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
        cplat_ipc_internal_reactor_event events[4];
        size_t count = 0U;

        // [状態確認] - リアクターの待機が成功すること。
        ASSERT_EQ(CPLAT_OK, ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr));
        ASSERT_EQ(1U, count); // [状態確認] - イベントが 1 件届くこと。
        ASSERT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT,
                  events[0].kind); // [状態確認] - 受け付けのイベントであること。
        server_conn_ = events[0].accepted_conn;

        // [状態確認] - 受け付けた接続をリアクターで監視できること (読み込みを投入する)。
        ASSERT_EQ(CPLAT_OK, ops_->reactor_add_conn(reactor_, server_conn_, nullptr, nullptr));
    }

    // [サブ手順終了]

    // 受け付けの再開に失敗した後の回復を観測した結果。
    struct RecoveryResult
    {
        int first_wait_rc = CPLAT_ERR_UNKNOWN;
        size_t first_count = 99U;
        int stalled_connect_rc = CPLAT_ERR_UNKNOWN;
        int resume_wait_rc = CPLAT_ERR_UNKNOWN;
        size_t resume_count = 99U;
        int second_connect_rc = CPLAT_ERR_UNKNOWN;
        int second_wait_rc = CPLAT_ERR_UNKNOWN;
        size_t second_count = 0U;
        bool second_accepted = false;
        int send_rc = CPLAT_ERR_UNKNOWN;
        int recv_rc = CPLAT_ERR_UNKNOWN;
        char received = 0;
    };

    // 接続済みの client_ を受け付けたときに、次の受け付けの開始が失敗する前提で、次を順に観測する。
    // 受け付けが止まっている間は接続できないこと、次の reactor_wait で受け付けを再開して 2 つ目の接続を
    // 受け付けること、1 つ目の接続を維持していること。
    void observe_accept_recovery(RecoveryResult &result)
    {
        cplat_ipc_internal_reactor_event events[4];

        result.first_wait_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &result.first_count, nullptr);
        if ((result.first_wait_rc == CPLAT_OK) && (result.first_count == 1U) &&
            (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
        {
            server_conn_ = events[0].accepted_conn;
        }

        cplat_ipc_internal_transport_conn *stalled_client = nullptr;
        result.stalled_connect_rc = ops_->client_connect(&resolved_, deadline_after_ms(100), &stalled_client, nullptr);

        if (stalled_client != nullptr)
        {
            ops_->conn_close(stalled_client);
        }

        result.resume_wait_rc = ops_->reactor_wait(reactor_, span_ms(10), events, 4U, &result.resume_count, nullptr);

        cplat_ipc_internal_transport_conn *second_client = nullptr;
        result.second_connect_rc = ops_->client_connect(&resolved_, deadline_after_ms(2000), &second_client, nullptr);
        result.second_wait_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &result.second_count, nullptr);
        if ((result.second_wait_rc == CPLAT_OK) && (result.second_count == 1U) &&
            (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
        {
            result.second_accepted = true;
            ops_->conn_close(events[0].accepted_conn);
        }

        if (second_client != nullptr)
        {
            ops_->conn_close(second_client);
        }

        const char ping = 'p';
        result.send_rc = ops_->conn_send_all(client_, &ping, 1U, deadline_after_ms(1000), nullptr);

        if (server_conn_ != nullptr)
        {
            result.recv_rc = ops_->conn_recv_all(server_conn_, &result.received, 1U, deadline_after_ms(1000), nullptr);
        }
    }

    const cplat_ipc_internal_transport_ops *ops_ = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved_{};
    cplat_ipc_internal_transport_listener *listener_ = nullptr;
    cplat_ipc_internal_transport_reactor *reactor_ = nullptr;
    cplat_ipc_internal_transport_conn *client_ = nullptr;
    cplat_ipc_internal_transport_conn *server_conn_ = nullptr;
};

// 期限を過ぎた受信は、入出力を取り消し、完了を待ってから戻ることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, TimedOutReadWaitsForCancelledIoBeforeReturning)
{
    // Arrange
    // [状態確認] - 名前付きパイプのリスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));

    // [状態確認] - リアクターを作れること (接続の受け付けを開始する)。
    ASSERT_EQ(CPLAT_OK, ops_->reactor_create(listener_, 8U, &reactor_, nullptr));

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    {
        InSequence seq;

        // [Pre-Assert確認_異常系] - WaitForMultipleObjects() が 1 回以上呼び出されること。
        EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, _, _, FALSE, _)).Times(AtLeast(1));

        // [Pre-Assert確認_異常系] - WaitForMultipleObjects() の後に CancelIoEx() が 1 回呼び出されること。
        // [Pre-Assert手順] - 実際に入出力を取り消す。
        EXPECT_CALL(mock_windows, CancelIoEx(_, _, _, _, _)).WillOnce(Invoke(delegate_real_CancelIoEx));

        // [Pre-Assert確認_異常系] - CancelIoEx() の後に、完了を待つ指定 (TRUE) の GetOverlappedResult() が 1 回呼び出されること。
        // [Pre-Assert手順] - 実際に取り消した入出力の完了を待つ。
        EXPECT_CALL(mock_windows, GetOverlappedResult(_, _, _, _, _, _, TRUE))
            .WillOnce(Invoke(delegate_real_GetOverlappedResult));
    }

    // Act
    char buf[4] = {};
    const int rc = ops_->conn_recv_all(client_, buf, sizeof(buf), deadline_after_ms(50), nullptr);

    // Assert
    // [確認_異常系] - 取り消した入出力の完了を待ってから CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc);
}

// 期限のある入出力の待機が、イベントを先、タイマーを最後に並べて待ち、送受信の間で 1 つのタイマーを使い回し、
// conn_end_waits が閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, WaitsReuseOneTimerUntilConnEndWaits)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE timer = nullptr;
    int closed_count = 0;
    std::vector<HANDLE> last_handles;

    // [状態] - CloseHandle() で、作ったタイマーを閉じた回数を数え、OS の処理へ委譲するように既定動作を設定する。
    ON_CALL(mock_windows, CloseHandle(_, _, _, _))
        .WillByDefault(
            [&timer, &closed_count](const char *file, const int line, const char *func, HANDLE handle)
            {
                closed_count += ((timer != nullptr) && (handle == timer)) ? 1 : 0;
                return delegate_real_CloseHandle(file, line, func, handle);
            });
    // [状態] - WaitForMultipleObjects() で、時間を待つ場合の最後のハンドルを記録し、OS の処理へ委譲するように既定動作を設定する。
    ON_CALL(mock_windows, WaitForMultipleObjects(_, _, _, _, _, _, _))
        .WillByDefault(
            [&last_handles](const char *file, const int line, const char *func, DWORD count, const HANDLE *handles,
                            BOOL wait_all, DWORD wait_ms)
            {
                if (count == 2U)
                {
                    last_handles.push_back(handles[1]);
                }

                return delegate_real_WaitForMultipleObjects(file, line, func, count, handles, wait_all, wait_ms);
            });

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_deadline_remaining() が 4 回呼び出されること。(受信ごとに、待つ前と、時間が過ぎた後で 1 回ずつであることの確認)
    // [Pre-Assert手順] - cplat_deadline_remaining() から、残り時間 10 ミリ秒と 0 を、受信ごとに順に設定して CPLAT_OK を返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
    EXPECT_CALL(mock_cplat, cplat_deadline_remaining(_, _))
        .WillOnce(DoAll(SetArgPointee<1>(span_ms(10)), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<1>(span_ms(0)), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<1>(span_ms(10)), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<1>(span_ms(0)), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - CreateWaitableTimerExW() が、名前なし、高分解能の指定、必要なアクセス権だけを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateWaitableTimerExW() から、OS が作ったタイマーを記録して返す。
    EXPECT_CALL(mock_windows, CreateWaitableTimerExW(_, _, _, nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                                     kWaitTimerAccess))
        .WillOnce(
            [&timer](const char *file, const int line, const char *func, LPSECURITY_ATTRIBUTES attributes, LPCWSTR name,
                     DWORD flags, DWORD access)
            {
                timer = delegate_real_CreateWaitableTimerExW(file, line, func, attributes, name, flags, access);
                return timer;
            });

    // Act
    char buf[4] = {};
    const int first_rc = ops_->conn_recv_all(client_, buf, sizeof(buf), deadline_after_ms(10),
                                             nullptr); // [手順] - 届かないデータを 10 ミリ秒待つ。
    const int second_rc = ops_->conn_recv_all(client_, buf, sizeof(buf), deadline_after_ms(10),
                                              nullptr); // [手順] - もう一度、10 ミリ秒待つ。
    const int closed_before = closed_count;
    ops_->conn_end_waits(client_); // [手順] - 待機の資源を解放する。
    const int closed_after = closed_count;

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, first_rc);  // [確認_異常系] - 1 回目の受信が CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, second_rc); // [確認_異常系] - 2 回目の受信が CPLAT_ERR_TIMEOUT を返すこと。
    // [確認_正常系] - 時間を待つ待機が、受信ごとに 1 回ずつの 2 回であること。
    ASSERT_EQ(2U, last_handles.size());
    // [確認_正常系] - 時間を待つ待機の最後のハンドルが、すべて同じタイマーであること。
    EXPECT_EQ(std::vector<HANDLE>(last_handles.size(), timer), last_handles);
    EXPECT_EQ(0, closed_before); // [確認_正常系] - conn_end_waits() の前は、タイマーを閉じていないこと。
    EXPECT_EQ(1, closed_after);  // [確認_正常系] - conn_end_waits() が、タイマーを 1 回だけ閉じること。
}

// 時間幅 0 の受信で、タイマーを作らないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, ZeroTimeoutReadDoesNotCreateTimer)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    expect_no_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_no_timer]

    // Act
    char buf[4] = {};
    const int rc = ops_->conn_recv_all(client_, buf, sizeof(buf), deadline_after_ms(0),
                                       nullptr); // [手順] - 届かないデータの受信を、時間幅 0 で呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc); // [確認_異常系] - CPLAT_ERR_TIMEOUT を返すこと。
}

// タイマーの作成、設定、待機のそれぞれの失敗で、入出力を取り消し、完了を待ってから、OS のエラーを返すことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, TimerFailureCancelsIoAndReportsOsError)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_windows> mock_windows;
    std::vector<int> actual_rets;
    std::vector<cplat_error> actual_details;

    for (const WaitTimerFailureParam &failure : kWaitTimerFailures)
    {
        cplat_error detail = {};
        char buf[4] = {};

        // Pre-Assert
        // [Pre-Assert確認_正常系 回数=3] - CloseHandle() が任意の回数呼び出されること。(入出力の完了を待つイベントを閉じるため)
        EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(AnyNumber());
        inject_wait_timer_failure(mock_windows, failure); // [サブ手順参照 名前=waitTimer.inject_failure 回数=3]
        {
            InSequence seq;

            // [Pre-Assert確認_異常系 回数=3] - CancelIoEx() が 1 回呼び出されること。
            // [Pre-Assert手順] - 実際に入出力を取り消す。
            EXPECT_CALL(mock_windows, CancelIoEx(_, _, _, _, _)).WillOnce(Invoke(delegate_real_CancelIoEx));

            // [Pre-Assert確認_異常系 回数=3] - CancelIoEx() の後に、完了を待つ指定 (TRUE) の GetOverlappedResult() が 1 回呼び出されること。
            // [Pre-Assert手順] - 実際に取り消した入出力の完了を待つ。
            EXPECT_CALL(mock_windows, GetOverlappedResult(_, _, _, _, _, _, TRUE))
                .WillOnce(Invoke(delegate_real_GetOverlappedResult));
        }

        // Act
        actual_rets.push_back(ops_->conn_recv_all(client_, buf, sizeof(buf), deadline_after_ms(1000),
                                                  &detail)); // [手順] - 届かないデータの受信を、期限 1 秒で呼び出す。
        actual_details.push_back(detail);
        ops_->conn_end_waits(client_); // [手順] - 待機の資源を解放する。

        // [確認_正常系 回数=3] - VerifyAndClearExpectations() の戻り値が true であること。(段階ごとの呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_windows));
    }

    // Assert
    for (size_t index = 0U; index < actual_rets.size(); ++index)
    {
        const WaitTimerFailureParam &failure = kWaitTimerFailures[index];

        // [確認_異常系 回数=3] - 受信の戻り値が expected_result と一致すること。
        EXPECT_EQ(failure.expected_result, actual_rets[index]);
        // [確認_異常系 回数=3] - detail.code が OS のエラーと一致すること。
        EXPECT_EQ(static_cast<unsigned long>(failure.os_error), actual_details[index].code);
    }
}

// 読み込みの完了通知が届いていない接続を閉じても、その時点では解放せず、reactor_drain が完了通知を受け取って
// 1 回だけ解放することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, DrainReleasesClosedConnectionAfterCancelledRead)
{
    // Arrange
    open_listener();     // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]
    connect_and_watch(); // [サブ手順参照 名前=ipcTransportPipeTest.connect_and_watch]
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;
    record_free(mock_cplat, record);
    void *const conn_ptr = server_conn_;

    // Act
    ops_->conn_close(server_conn_);
    server_conn_ = nullptr; // [手順] - 読み込みの完了通知が届いていない接続を閉じる。
    const size_t freed_after_close = record.freed_count(conn_ptr);
    const int rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    const size_t freed_after_drain = record.freed_count(conn_ptr);

    // Assert
    EXPECT_EQ(0U, freed_after_close); // [確認_正常系] - 閉じた時点では、接続の領域を解放しないこと。
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_正常系] - 取り消した入出力の完了通知をすべて受け取れること。
    EXPECT_EQ(1U, freed_after_drain); // [確認_正常系] - reactor_drain() の中で、接続の領域を 1 回だけ解放すること。
}

// 受け付けの待ちが残るリアクターで、reactor_drain が取り消した受け付けの完了を受け取り、2 回目も成功し、
// 破棄の後に同じ名前でリスナーを開けることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, DrainWaitsForCancelledAccept)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // Act
    const int first_rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    const int second_rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    ops_->reactor_destroy(reactor_);
    reactor_ = nullptr; // [手順] - リアクターを破棄する。
    cplat_ipc_internal_transport_listener *reopened = nullptr;
    const int reopen_rc = ops_->listener_open(&resolved_, nullptr, &reopened, nullptr);

    if (reopened != nullptr)
    {
        ops_->listener_close(reopened); // [手順] - 開き直したリスナーを閉じる。
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, first_rc);  // [確認_正常系] - 取り消した受け付けの完了通知を受け取れること。
    EXPECT_EQ(CPLAT_OK, second_rc); // [確認_正常系] - 2 回目の reactor_drain() も成功すること。
    EXPECT_EQ(CPLAT_OK, reopen_rc); // [確認_正常系] - 受け付けのパイプが閉じられ、同じ名前でリスナーを開けること。
}

// 完了通知の待ちが期限切れになると、reactor_drain が CPLAT_ERR_TIMEOUT を返して接続を解放せず、
// 2 回目の reactor_drain で続きを受け取って接続を解放することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, DrainTimesOutThenResumes)
{
    // Arrange
    open_listener();     // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]
    connect_and_watch(); // [サブ手順参照 名前=ipcTransportPipeTest.connect_and_watch]
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;
    record_free(mock_cplat, record);
    NiceMock<Mock_windows> mock_windows;
    void *const conn_ptr = server_conn_;
    ops_->conn_close(server_conn_);
    server_conn_ = nullptr; // [手順] - 読み込みの完了通知が届いていない接続を閉じる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetQueuedCompletionStatus() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は完了通知を取り出せずに期限切れ (WAIT_TIMEOUT) を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_windows, GetQueuedCompletionStatus(_, _, _, _, _, _, _, _))
        .WillOnce(Invoke(gqcs_timed_out))
        .WillRepeatedly(Invoke(delegate_real_GetQueuedCompletionStatus));

    // Act
    const int first_rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    const size_t freed_after_first = record.freed_count(conn_ptr);
    const int second_rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    const size_t freed_after_second = record.freed_count(conn_ptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, first_rc); // [確認_異常系] - 期限までに受け取れなければ CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(0U, freed_after_first);       // [確認_異常系] - 期限切れの時点では、接続の領域を解放しないこと。
    EXPECT_EQ(CPLAT_OK, second_rc);         // [確認_正常系] - 2 回目の reactor_drain() で続きを受け取れること。

    // [確認_正常系] - 2 回目の reactor_drain() で、接続の領域を 1 回だけ解放すること。
    EXPECT_EQ(1U, freed_after_second);
}

// 接続の領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、接続ハンドルを返さないことを確認する。
TEST_F(ipcTransportPipeTest, ClientConnectConnAllocationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "pipe_win_client_connect", 1, record);

    // [Pre-Assert確認_異常系] - pipe_win_client_connect() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, client_);            // [確認_異常系] - 接続ハンドルを返さないこと。
}

// 最初のインスタンスの作成に失敗した場合に、その結果コードをそのまま返し、リスナーを返さないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportPipeTest, ListenerOpenReturnsPipeCreationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 所有者限定と最初のインスタンスを指定した cplat_named_pipe_create() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_BUSY、2 回目は CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat,
                cplat_named_pipe_create(StrEq(resolved_.address),
                                        CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE, _, _, _))
        .WillOnce(Return(CPLAT_ERR_BUSY))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY));

    // Act
    const int busy_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int memory_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_rc); // [確認_異常系] - 稼働中を表す CPLAT_ERR_BUSY をそのまま返すこと。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY,
              memory_rc);          // [確認_異常系] - ほかの失敗の結果コードを、BUSY に変えずに返すこと。
    EXPECT_EQ(nullptr, listener_); // [確認_異常系] - リスナーを返さないこと。
}

// 同じアドレスのリスナーが開いている間は、2 つ目のリスナーを CPLAT_ERR_BUSY で拒否し、閉じた後は開けることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportPipeTest, SecondListenerIsBusyUntilFirstIsClosed)
{
    // Arrange
    cplat_ipc_internal_transport_listener *first = nullptr;
    // [状態確認] - 1 つ目のリスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &first, nullptr));

    // Act
    const int busy_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const cplat_ipc_internal_transport_listener *busy_listener = listener_;
    ops_->listener_close(first); // [手順] - 1 つ目のリスナーを閉じる。
    const int reopen_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_rc); // [確認_異常系] - 1 つ目が開いている間は、CPLAT_ERR_BUSY を返すこと。
    EXPECT_EQ(nullptr, busy_listener);  // [確認_異常系] - 2 つ目のリスナーを返さないこと。
    EXPECT_EQ(CPLAT_OK, reopen_rc);     // [確認_正常系] - 1 つ目を閉じた後は、同じアドレスで開けること。
}

// 受け付けた側は、データを受け取るまで相手を問い合わせず、受け取った後に接続した側のユーザーを取得できること、
// 接続した側は、接続の直後に取得できることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcTransportPipeTest, PeerUserIsAvailableToAcceptedSideAfterFirstByte)
{
    // Arrange
    open_listener();     // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]
    connect_and_watch(); // [サブ手順参照 名前=ipcTransportPipeTest.connect_and_watch]
    const cplat_account_id self = self_user_id();
    cplat_account_id server_id{};
    cplat_account_id early_id{};
    cplat_account_id client_id{};
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 種別に CPLAT_ACCOUNT_KIND_USER を指定した cplat_named_pipe_get_peer_account() が 2 回だけ呼び出されること。
    // [Pre-Assert手順] - 実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_named_pipe_get_peer_account(_, CPLAT_ACCOUNT_KIND_USER, _, _))
        .Times(2)
        .WillRepeatedly(Invoke(delegate_real_cplat_named_pipe_get_peer_account));

    // Act
    const int server_rc = ops_->conn_get_peer_user(client_, &server_id, nullptr);
    const int early_rc = ops_->conn_get_peer_user(server_conn_, &early_id, nullptr);
    const char ping = 'p';
    const int send_rc = ops_->conn_send_all(client_, &ping, 1U, deadline_after_ms(1000), nullptr);
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    // [手順] - 受け付けた側が、読み取り可能のイベントを受け取る。
    const int wait_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    const int client_rc = ops_->conn_get_peer_user(server_conn_, &client_id, nullptr);
    char received = 0;
    size_t received_size = 0U;
    const int recv_rc = ops_->conn_recv_some(server_conn_, &received, 1U, &received_size, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, server_rc); // [確認_正常系] - 接続した側が、サーバーのユーザーを取得できること。
    // [確認_正常系] - サーバーのユーザーが、自身のユーザーと一致すること。
    EXPECT_NE(0, cplat_account_id_equals(&self, &server_id));
    // [確認_異常系] - 受け付けた側は、データを受け取るまで CPLAT_ERR_WOULD_BLOCK を返すこと。
    EXPECT_EQ(CPLAT_ERR_WOULD_BLOCK, early_rc);
    EXPECT_EQ(CPLAT_OK, send_rc); // [確認_正常系] - 接続した側が送信できること。
    EXPECT_EQ(CPLAT_OK, wait_rc); // [確認_正常系] - リアクターの待機が成功すること。
    ASSERT_EQ(1U, count);         // [確認_正常系] - イベントが 1 件届くこと。
    // [確認_正常系] - 読み取り可能のイベントであること。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_REACTOR_EVENT_READABLE, events[0].kind);
    EXPECT_EQ(CPLAT_OK, client_rc); // [確認_正常系] - 受け付けた側が、クライアントのユーザーを取得できること。
    // [確認_正常系] - クライアントのユーザーが、自身のユーザーと一致すること。
    EXPECT_NE(0, cplat_account_id_equals(&self, &client_id));
    EXPECT_EQ(CPLAT_OK, recv_rc); // [確認_正常系] - 相手を取得した後も、受信できること。
    EXPECT_EQ(1U, received_size); // [確認_正常系] - 1 バイトを受け取ること。
    EXPECT_EQ('p', received);     // [確認_正常系] - 送ったデータを受け取ること。
}

// 接続相手の取得の結果を、許可の判断をせずにそのまま返すことを確認する。
TEST_F(ipcTransportPipeTest, PeerUserReturnsResultOfPublicFunction)
{
    // Arrange
    open_listener();     // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]
    connect_and_watch(); // [サブ手順参照 名前=ipcTransportPipeTest.connect_and_watch]
    const cplat_account_id other = other_user_id();
    cplat_account_id id{};
    cplat_error detail{};
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 渡した格納先を指定した cplat_named_pipe_get_peer_account() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は異なるユーザーの識別子を返し、2 回目は CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_named_pipe_get_peer_account(_, CPLAT_ACCOUNT_KIND_USER, &id, &detail))
        .WillOnce(DoAll(SetArgPointee<2>(other), Return(CPLAT_OK)))
        .WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));

    // Act
    const int other_rc = ops_->conn_get_peer_user(client_, &id, &detail);
    const bool is_other = (cplat_account_id_equals(&other, &id) != 0);
    const int failure_rc = ops_->conn_get_peer_user(client_, &id, &detail);

    // Assert
    EXPECT_EQ(CPLAT_OK, other_rc);                      // [確認_正常系] - 異なるユーザーでも、取得した結果を返すこと。
    EXPECT_TRUE(is_other);                              // [確認_正常系] - 取得した識別子を返すこと。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, failure_rc); // [確認_異常系] - 取得の失敗の結果コードを返すこと。
}

// リスナーの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、最初のインスタンスを閉じることを確認する。
TEST_F(ipcTransportPipeTest, ListenerOpenListenerAllocationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "pipe_win_listener_open", 1, record);

    // [Pre-Assert確認_異常系] - pipe_win_listener_open() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);
    const int retry_rc = ops_->listener_open(&resolved_, nullptr, &listener_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(CPLAT_OK, retry_rc); // [確認_異常系] - 最初のインスタンスが閉じられ、同じ名前で次のリスナーを開けること。
}

// リアクターの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返すことを確認する。
TEST_F(ipcTransportPipeTest, ReactorCreateReactorAllocationFailure)
{
    // Arrange
    // [状態確認] - 名前付きパイプのリスナーを開けること。
    ASSERT_EQ(CPLAT_OK, ops_->listener_open(&resolved_, nullptr, &listener_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "pipe_win_reactor_create", 1, record);

    // [Pre-Assert確認_異常系] - pipe_win_reactor_create() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    const int rc = ops_->reactor_create(listener_, 8U, &reactor_, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, reactor_);           // [確認_異常系] - リアクターを返さないこと。
}

// 受け付けた接続の領域の確保に失敗した場合に、受け付けのイベントを返さずに接続を閉じ、
// 次の接続は受け付けることを確認する。
TEST_F(ipcTransportPipeTest, ReactorWaitConnAllocationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "pipe_win_reactor_wait", 1, record);

    // [Pre-Assert確認_異常系] - pipe_win_reactor_wait() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す。

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 99U;
    const int rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    const int alive = ops_->conn_peer_alive(client_);
    cplat_ipc_internal_transport_conn *second_client = nullptr;

    // [状態確認] - 2 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &second_client, nullptr));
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
    EXPECT_NE(nullptr, server_conn_); // [確認_正常系] - 次の接続を受け付けること。
}

// 次の受け付けのパイプのインスタンスの作成に失敗すると受け付けが止まり、次の reactor_wait で再開して
// その後の接続を受け付け、既存の接続は維持することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, AcceptResumesAfterPipeInstanceCreationFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - 1 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 所有者限定だけを指定した cplat_named_pipe_create() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_named_pipe_create(StrEq(resolved_.address), CPLAT_NAMED_PIPE_OWNER_ONLY, _, _, _))
        .Times(AtLeast(2))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(Invoke(delegate_real_cplat_named_pipe_create));

    // Act
    RecoveryResult result;
    observe_accept_recovery(result);

    // Assert
    EXPECT_EQ(CPLAT_OK, result.first_wait_rc);               // [確認_正常系] - 1 つ目の接続の待機が成功すること。
    EXPECT_EQ(1U, result.first_count);                       // [確認_正常系] - 1 つ目の接続を受け付けること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result.stalled_connect_rc); // [確認_異常系] - 受け付けが止まり、接続できないこと。
    EXPECT_EQ(CPLAT_OK, result.resume_wait_rc);              // [確認_異常系] - 再開を試みる待機が成功すること。
    EXPECT_EQ(0U, result.resume_count);            // [確認_異常系] - 再開を試みる待機はイベントを返さないこと。
    EXPECT_EQ(CPLAT_OK, result.second_connect_rc); // [確認_正常系] - 再開の後は接続できること。
    EXPECT_TRUE(result.second_accepted);           // [確認_正常系] - 再開の後の接続を受け付けること。
    EXPECT_EQ(CPLAT_OK, result.send_rc);           // [確認_正常系] - 1 つ目の接続で送信できること。
    EXPECT_EQ(CPLAT_OK, result.recv_rc);           // [確認_正常系] - 1 つ目の接続を維持し、受信できること。
    EXPECT_EQ('p', result.received);               // [確認_正常系] - 送ったデータを受け取ること。
}

// 接続済みのパイプの完了通知の投入 (PostQueuedCompletionStatus) に失敗すると受け付けが止まり、
// 次の reactor_wait で再開してその後の接続を受け付け、既存の接続は維持することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, AcceptResumesAfterCompletionPostFailure)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - 1 つ目のクライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ConnectNamedPipe() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は接続済み (ERROR_PIPE_CONNECTED) を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_windows, ConnectNamedPipe(_, _, _, _, _))
        .Times(AtLeast(2))
        .WillOnce(Invoke(connect_named_pipe_already_connected))
        .WillRepeatedly(Invoke(delegate_real_ConnectNamedPipe));

    // [Pre-Assert確認_異常系] - PostQueuedCompletionStatus() が 1 回呼び出されること。
    // [Pre-Assert手順] - 失敗 (FALSE) を返す。
    EXPECT_CALL(mock_windows, PostQueuedCompletionStatus(_, _, _, _, _, _, _)).WillOnce(Invoke(post_completion_fails));

    // Act
    RecoveryResult result;
    observe_accept_recovery(result);

    // Assert
    EXPECT_EQ(CPLAT_OK, result.first_wait_rc);               // [確認_正常系] - 1 つ目の接続の待機が成功すること。
    EXPECT_EQ(1U, result.first_count);                       // [確認_正常系] - 1 つ目の接続を受け付けること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result.stalled_connect_rc); // [確認_異常系] - 受け付けが止まり、接続できないこと。
    EXPECT_EQ(CPLAT_OK, result.resume_wait_rc);              // [確認_異常系] - 再開を試みる待機が成功すること。
    EXPECT_EQ(0U, result.resume_count);            // [確認_異常系] - 再開を試みる待機はイベントを返さないこと。
    EXPECT_EQ(CPLAT_OK, result.second_connect_rc); // [確認_正常系] - 再開の後は接続できること。
    EXPECT_TRUE(result.second_accepted);           // [確認_正常系] - 再開の後の接続を受け付けること。
    EXPECT_EQ(CPLAT_OK, result.send_rc);           // [確認_正常系] - 1 つ目の接続で送信できること。
    EXPECT_EQ(CPLAT_OK, result.recv_rc);           // [確認_正常系] - 1 つ目の接続を維持し、受信できること。
    EXPECT_EQ('p', result.received);               // [確認_正常系] - 送ったデータを受け取ること。
}

// 受け付けに失敗したパイプを、次のパイプを作り終えるまで開いたままにし、宛先の名前を空けないこと、
// リアクターの破棄で閉じることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcTransportPipeTest, AcceptFailureKeepsNameUntilNextPipeIsCreated)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    ops_->conn_close(client_);
    client_ = nullptr; // [状態] - クライアントを閉じ、名前を保つハンドルを、受け付け中のパイプだけにする。
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    AllocationRecord record;
    std::vector<int> probe_rcs;
    const std::string address = resolved_.address;

    // 宛先の名前で、最初のインスタンスを作れるかを確かめる。名前が空いていれば CPLAT_OK になる。
    const auto probe_name = [&address]()
    {
        HANDLE pipe = INVALID_HANDLE_VALUE;
        const int rc = delegate_real_cplat_named_pipe_create(
            address.c_str(), CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE, nullptr, &pipe, nullptr);

        if (rc == CPLAT_OK)
        {
            CloseHandle(pipe);
        }

        return rc;
    };

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "pipe_win_reactor_wait", 1, record);
    // [Pre-Assert確認_異常系] - pipe_win_reactor_wait() の中の cplat_calloc() が呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() は NULL を返す (受け付けの完了が失敗した場合は、呼び出されない)。

    // [Pre-Assert確認_異常系] - cplat_named_pipe_create() が 2 回呼び出されること。
    // [Pre-Assert手順] - どちらも、呼び出された時点で名前が空いているかを記録する。1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、2 回目は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_named_pipe_create(StrEq(resolved_.address), CPLAT_NAMED_PIPE_OWNER_ONLY, _, _, _))
        .WillOnce(
            [&probe_rcs, &probe_name](const char *, uint32_t, const cplat_account_id *, HANDLE *, cplat_error *)
            {
                probe_rcs.push_back(probe_name());
                return CPLAT_ERR_OUT_OF_MEMORY;
            })
        .WillOnce(
            [&probe_rcs, &probe_name](const char *name, uint32_t flags, const cplat_account_id *allowed_client,
                                      HANDLE *pipe_out, cplat_error *detail_out)
            {
                probe_rcs.push_back(probe_name());
                return delegate_real_cplat_named_pipe_create(name, flags, allowed_client, pipe_out, detail_out);
            });

    // [Pre-Assert確認_異常系] - 受け付けに失敗したパイプを、DisconnectNamedPipe() で 1 回切断すること。
    // [Pre-Assert手順] - 実際に切断する。
    EXPECT_CALL(mock_windows, DisconnectNamedPipe(_, _, _, _)).WillOnce(Invoke(delegate_real_DisconnectNamedPipe));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t failed_count = 99U;
    size_t resumed_count = 99U;
    const int failed_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &failed_count, nullptr);
    const int stalled_probe_rc = probe_name(); // [手順] - 次のパイプを作れない間に、名前が空いているかを確かめる。
    const int resumed_rc = ops_->reactor_wait(reactor_, span_ms(10), events, 4U, &resumed_count, nullptr);
    const int drain_rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    ops_->reactor_destroy(reactor_);
    reactor_ = nullptr;
    ops_->listener_close(listener_);
    listener_ = nullptr;                      // [手順] - リアクターとリスナーを閉じる。
    const int closed_probe_rc = probe_name(); // [手順] - 閉じ終えた後に、名前が空いているかを確かめる。

    // Assert
    EXPECT_EQ(CPLAT_OK, failed_rc);  // [確認_異常系] - 受け付けに失敗しても、リアクターの待機は成功すること。
    EXPECT_EQ(0U, failed_count);     // [確認_異常系] - 受け付けのイベントを返さないこと。
    EXPECT_EQ(CPLAT_OK, resumed_rc); // [確認_正常系] - 受け付けを再開する待機が成功すること。
    EXPECT_EQ(0U, resumed_count);    // [確認_正常系] - 再開する待機はイベントを返さないこと。
    EXPECT_EQ(CPLAT_OK, drain_rc);   // [確認_正常系] - リアクターを止められること。
    // [確認_異常系] - 次のパイプを作る 2 回とも、名前が空いていないこと。
    EXPECT_EQ((std::vector<int>{CPLAT_ERR_BUSY, CPLAT_ERR_BUSY}), probe_rcs);
    EXPECT_EQ(CPLAT_ERR_BUSY, stalled_probe_rc); // [確認_異常系] - 次のパイプを作れない間も、名前が空かないこと。
    EXPECT_EQ(CPLAT_OK, closed_probe_rc);        // [確認_正常系] - 閉じ終えた後は、名前が空くこと。
}

// 受け付けが止まっている状態で reactor_drain を開始すると、受け付けを再開せずに期限内に完了することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcTransportPipeTest, DrainDoesNotResumeStalledAccept)
{
    // Arrange
    open_listener(); // [サブ手順参照 名前=ipcTransportPipeTest.open_listener]

    // [状態確認] - クライアントが接続できること。
    ASSERT_EQ(CPLAT_OK, ops_->client_connect(&resolved_, deadline_after_ms(2000), &client_, nullptr));
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_named_pipe_create() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat, cplat_named_pipe_create(_, _, _, _, _)).WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY));

    // Act
    cplat_ipc_internal_reactor_event events[4];
    size_t count = 0U;
    const int wait_rc = ops_->reactor_wait(reactor_, span_ms(1000), events, 4U, &count, nullptr);
    if ((wait_rc == CPLAT_OK) && (count == 1U) && (events[0].kind == CPLAT_IPC_INTERNAL_REACTOR_EVENT_ACCEPT))
    {
        server_conn_ = events[0].accepted_conn; // [手順] - 受け付けた接続を取り出す。
    }

    const auto start = std::chrono::steady_clock::now();
    const int drain_rc = ops_->reactor_drain(reactor_, deadline_after_ms(2000), nullptr);
    const auto elapsed =
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_rc);  // [確認_正常系] - 接続の待機が成功すること。
    EXPECT_EQ(1U, count);          // [確認_正常系] - 接続を受け付けること (次の受け付けの開始は失敗する)。
    EXPECT_EQ(CPLAT_OK, drain_rc); // [確認_異常系] - 受け付けを再開せずに、reactor_drain() が完了すること。
    EXPECT_LT(elapsed, 2000);      // [確認_異常系] - 期限 (2000 ミリ秒) の内に完了すること。
}

} // namespace

#endif // PLATFORM_WINDOWS
