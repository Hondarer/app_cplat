#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_protocol.h>
#include <cplat_ipc/ipc_transport.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>
#include <mock_cplat.h>

#include "../cplat_ipc_test_alloc_inject.h"
#include "../cplat_ipc_test_peer_inject.h"
#include "ipc_server.inject.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

using testing::_;
using testing::AnyNumber;
using testing::AtLeast;
using testing::DoDefault;
using testing::Eq;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

namespace
{

constexpr uint32_t kMethodEcho = 0x1001U;

std::atomic<uint32_t> g_seq{1U};

// 差し替えた reactor_drain が委ねる、実際の操作テーブル。
const cplat_ipc_internal_transport_ops *g_real_ops = nullptr;

// 差し替えた reactor_drain の呼び出し回数。
std::atomic<int> g_drain_calls{0};

// 差し替えた conn_recv_some でサーバーが受け取ったバイト数の累計。
std::atomic<size_t> g_server_received{0U};

// サーバーが最初の接続を閉じた時点の g_server_received。閉じる前は SIZE_MAX。
std::atomic<size_t> g_received_at_first_close{SIZE_MAX};

// counting_echo_handler の呼び出し回数。
std::atomic<int> g_handler_calls{0};

// 見回りの計算を失敗させるテストの idle_timeout [ms]。接続してから計算を失敗させるまでに実行が遅れても、期限を過ぎない長さにする。
constexpr int64_t kIdleSweepTimeoutMs = 10000;

// 版 1 の要求ヘッダー (24 バイト): magic "CPIC"、version 1、flags 要求。
const uint8_t kV1RequestHeader[24] = {0x43U, 0x50U, 0x49U, 0x43U, 0x00U, 0x01U, 0x00U, 0x01U};

cplat_timespan span_ms(int64_t milliseconds)
{
    cplat_timespan value{};
    EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(milliseconds, &value));

    return value;
}

int echo_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data, size_t request_size,
                 void *response_buffer, size_t response_size, size_t *response_size_out, void *user_context)
{
    (void)method_id;
    (void)peer_user;
    (void)user_context;

    if (request_size > response_size)
    {
        *response_size_out = 0U;
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    if ((request_size > 0U) && (request_data != nullptr))
    {
        std::memcpy(response_buffer, request_data, request_size);
    }

    *response_size_out = request_size;

    return CPLAT_OK;
}

// 呼び出し回数を数えてから、echo_handler へ委ねる。
int counting_echo_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                          size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out,
                          void *user_context)
{
    g_handler_calls.fetch_add(1);

    return echo_handler(method_id, peer_user, request_data, request_size, response_buffer, response_size,
                        response_size_out, user_context);
}

// 経過時間 [ms] を返す。
int64_t elapsed_ms_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

// 要求が成功するか、limit_ms [ms] が過ぎるまで、20 [ms] ごとに要求を繰り返し、最後の結果コードを返す。
// 期限切れの要求もサーバーが後から処理するため、1 回の要求の期限を短くすると、実行の遅れで処理側の呼び出しが 2 回になる。
// 接続の枠が空いていない場合は、サーバーがすぐに切断するため、期限を長くしても、次の要求までの時間は延びない。
int call_until_ok(const cplat_ipc_endpoint &ep, int64_t limit_ms)
{
    const auto start = std::chrono::steady_clock::now();
    int rc = CPLAT_ERR_TIMEOUT;

    while (elapsed_ms_since(start) < limit_ms)
    {
        char response[16] = {};
        size_t response_len = 0U;
        rc = cplat_ipc_call(&ep, kMethodEcho, "x", 1U, response, sizeof(response), &response_len, nullptr,
                            span_ms(10000), nullptr);
        if (rc == CPLAT_OK)
        {
            break;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    return rc;
}

// 時間幅が expected と等しいかを返す。
bool same_span(const cplat_timespan *span, const cplat_timespan &expected)
{
    return (span != nullptr) && (span->tv_sec == expected.tv_sec) && (span->tv_nsec == expected.tv_nsec);
}

// 接続が相手に閉じられるか、limit_ms [ms] が過ぎるまで、20 [ms] ごとに確かめ、最後の conn_peer_alive の結果を返す。
int wait_until_peer_closed(const cplat_ipc_internal_transport_ops *ops, cplat_ipc_internal_transport_conn *conn,
                           int64_t limit_ms)
{
    const auto start = std::chrono::steady_clock::now();
    int alive = ops->conn_peer_alive(conn);

    while ((alive != 0) && (elapsed_ms_since(start) < limit_ms))
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        alive = ops->conn_peer_alive(conn);
    }

    return alive;
}

// start から limit_ms [ms] が過ぎ、さらに count が増えるまで待つ。count が増えるのを待つ上限は 10 秒とする。
// 上限までに増えた場合は true を返す。
bool wait_until_counted_after(std::chrono::steady_clock::time_point start, int64_t limit_ms,
                              const std::atomic<int> &count)
{
    std::this_thread::sleep_until(start + std::chrono::milliseconds(limit_ms));

    const int count_at_limit = count.load();
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);

    while (count.load() == count_at_limit)
    {
        if (std::chrono::steady_clock::now() >= limit)
        {
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(20));
    }

    return true;
}

// 1 回目は期限切れを返し、2 回目以降は実際の reactor_drain へ委ねる。
int drain_timeout_once(cplat_ipc_internal_transport_reactor *reactor, cplat_deadline deadline, cplat_error *detail_out)
{
    if (g_drain_calls.fetch_add(1) == 0)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    return g_real_ops->reactor_drain(reactor, deadline, detail_out);
}

// 受け取ったバイト数を数えてから、実際の conn_recv_some の結果を返す。
int recv_some_counting(cplat_ipc_internal_transport_conn *conn, void *buf, size_t capacity, size_t *received_out,
                       cplat_error *detail_out)
{
    const int rc = g_real_ops->conn_recv_some(conn, buf, capacity, received_out, detail_out);
    if (rc == CPLAT_OK)
    {
        g_server_received.fetch_add(*received_out);
    }

    return rc;
}

// 最初に閉じた時点の受信バイト数を記録してから、実際の conn_close へ委ねる。
void close_recording(cplat_ipc_internal_transport_conn *conn)
{
    size_t expected = SIZE_MAX;
    (void)g_received_at_first_close.compare_exchange_strong(expected, g_server_received.load());
    g_real_ops->conn_close(conn);
}

class ipcServerTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        const uint32_t pid = cplat_process_get_pid();
        std::filesystem::path base =
            std::filesystem::temp_directory_path() / ("cplat_ipc_s_" + std::to_string(pid) + "_" + std::to_string(id));
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        base_dir_ = base.string();
        instance_ = "s" + std::to_string(id);
        g_drain_calls.store(0);
        g_server_received.store(0U);
        g_received_at_first_close.store(SIZE_MAX);
        g_handler_calls.store(0);
    }

    void TearDown() override
    {
        std::error_code ec;
        std::filesystem::remove_all(base_dir_, ec);
    }

    cplat_ipc_endpoint make_endpoint(const char *target) const
    {
        cplat_ipc_endpoint ep{};
        ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = target;
        ep.custom_dir = base_dir_.c_str();

        return ep;
    }

    std::string base_dir_;
    std::string instance_;
};

} // namespace

// 取り消した入出力の完了を期限までに確認できない場合に、停止が CPLAT_ERR_TIMEOUT を返し、再度の停止で完了することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcServerTest, StopReturnsTimeoutWhileDrainIsIncompleteThenCompletes)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("drain");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&g_real_ops, nullptr));
    cplat_ipc_internal_transport_ops drain_ops = *g_real_ops;
    drain_ops.reactor_drain = drain_timeout_once;
    const cplat_ipc_internal_transport_ops *original_ops = ipc_server_inject_swap_ops(
        server, &drain_ops); // [手順] - reactor_drain が 1 回目に期限切れを返す操作テーブルへ差し替える。

    // Act
    const int first_rc = cplat_ipc_server_stop(server, span_ms(10000), nullptr);
    const int second_rc = cplat_ipc_server_stop(server, span_ms(10000), nullptr);

    // Assert
    // [確認_異常系] - 完了通知を受け取れない間は、停止が CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, first_rc);
    EXPECT_EQ(CPLAT_OK, second_rc);     // [確認_正常系] - 再度の停止が、続きを受け取って成功すること。
    EXPECT_EQ(2, g_drain_calls.load()); // [確認_正常系] - 再度の停止が reactor_drain を呼び直すこと。

    // Act_2
    (void)ipc_server_inject_swap_ops(server, original_ops); // [手順] - 実際の操作テーブルへ戻す。

    // Assert_2
    EXPECT_EQ(CPLAT_OK,
              cplat_ipc_server_start(server, nullptr)); // [確認_正常系] - 停止の完了後に、再び起動できること。

    cplat_ipc_server_dispose(server);
}

// サーバーの領域の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返すことを確認する。
TEST_F(ipcServerTest, ServerCreateServerAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "cplat_ipc_server_create", 1, record);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_calloc() (サーバー) は NULL を返す。

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。
}

// サーバーの slots の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateSlotsAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "cplat_ipc_server_create", 2, record);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_calloc() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 2 回目の cplat_calloc() (slots) は NULL を返す。

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。

    // [確認_異常系] - サーバーと、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(4U, record.allocated.size());

    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// サーバーの work_queue の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateWorkQueueAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "cplat_ipc_server_create", 3, record);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_calloc() が 3 回以上呼び出されること。
    // [Pre-Assert手順] - 3 回目の cplat_calloc() (work_queue) は NULL を返す。

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。

    // [確認_異常系] - サーバーと、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(4U, record.allocated.size());

    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// サーバーの worker_threads の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateWorkerThreadsAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "cplat_ipc_server_create", 4, record);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_calloc() が 4 回以上呼び出されること。
    // [Pre-Assert手順] - 4 回目の cplat_calloc() (worker_threads) は NULL を返す。

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。

    // [確認_異常系] - サーバーと、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(4U, record.allocated.size());

    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// サーバーの worker_ctxs の確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、確保済みの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateWorkerCtxsAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_calloc(mock_cplat, "cplat_ipc_server_create", 5, record);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_calloc() が 5 回以上呼び出されること。
    // [Pre-Assert手順] - 5 回目の cplat_calloc() (worker_ctxs) は NULL を返す。

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。

    // [確認_異常系] - サーバーと、ほかの 3 つの cplat_calloc() が成功していること。
    EXPECT_EQ(4U, record.allocated.size());

    // [確認_異常系] - 成功した cplat_calloc() の領域が、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// ワーカーの応答バッファーの確保に失敗した場合に、CPLAT_ERR_OUT_OF_MEMORY を返し、リスナーを開かずに後始末することを確認する。
TEST_F(ipcServerTest, ServerStartResponseBufferAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server_options options{};
    options.worker_count = 2U;
    cplat_ipc_server *server = nullptr;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_malloc(mock_cplat, "cplat_ipc_server_start", 2, record);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_start() の中の cplat_malloc() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 2 回目の cplat_malloc() (2 つ目のワーカーの応答バッファー) は NULL を返す。

    // Act
    const int rc = cplat_ipc_server_start(server, nullptr);
    size_t allocated_at_failure = 0U;

    {
        std::lock_guard<std::mutex> lock(record.mutex);
        allocated_at_failure = record.allocated.size();
    }

    cplat_ipc_server *other = nullptr;

    // [状態確認] - 別のサーバーを生成できること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &other, nullptr));
    const int other_rc = cplat_ipc_server_start(other, nullptr);
    cplat_ipc_server_dispose(other); // [手順] - 別のサーバーを停止して破棄する。
    const int retry_rc = cplat_ipc_server_start(server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。

    // [確認_異常系] - 失敗の前に、1 つ目のワーカーの応答バッファーが確保されていること。
    EXPECT_EQ(1U, allocated_at_failure);

    // [確認_異常系] - リスナーを開いていないため、同じエンドポイントで別のサーバーを起動できること。
    EXPECT_EQ(CPLAT_OK, other_rc);
    EXPECT_EQ(CPLAT_OK, retry_rc); // [確認_正常系] - 次の起動が成功すること。

    cplat_ipc_server_dispose(server);

    // [確認_異常系] - 確保した応答バッファーが、それぞれ 1 回ずつ解放されること。
    EXPECT_TRUE(all_allocations_freed_once(record));
}

// 要求のペイロードの確保に失敗した場合に、ペイロードを読み捨ててからクライアントへ CPLAT_ERR_OUT_OF_MEMORY を返し、接続の枠を解放することを確認する。
TEST_F(ipcServerTest, FinishHeaderPayloadAllocationFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("oom");
    cplat_ipc_server_options options{};
    options.max_connections = 1U;
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&g_real_ops, nullptr));
    cplat_ipc_internal_transport_ops counting_ops = *g_real_ops;
    counting_ops.conn_recv_some = recv_some_counting;
    counting_ops.conn_close = close_recording;
    (void)ipc_server_inject_swap_ops(
        server, &counting_ops); // [手順] - サーバーの受信バイト数と、最初に閉じた時点の受信バイト数を記録する。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Pre-Assert
    fail_nth_malloc(mock_cplat, "finish_header", 1, record);

    // [Pre-Assert確認_異常系] - finish_header() の中の cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_malloc() (要求のペイロード) は NULL を返す。

    // Act
    const std::vector<char> large_request(1000U, 'x'); // 読み捨ての 1 回の上限 (256 バイト) を超える長さ。
    const char request[] = "payload";
    char response[16] = {};
    size_t response_len = 0U;
    const int rc = cplat_ipc_call(&ep, kMethodEcho, large_request.data(), large_request.size(), response,
                                  sizeof(response), &response_len, nullptr, span_ms(10000), nullptr);
    const int retry_rc = cplat_ipc_call(&ep, kMethodEcho, request, sizeof(request), response, sizeof(response),
                                        &response_len, nullptr, span_ms(10000), nullptr);

    // Assert
    // [確認_異常系] - サーバーの確保の失敗を、IPC 層の結果 CPLAT_ERR_OUT_OF_MEMORY で返すこと。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc);

    // [確認_異常系] - サーバーが、要求を最後まで受け取ってから閉じること。
    EXPECT_EQ(CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE + large_request.size(), g_received_at_first_close.load());
    EXPECT_EQ(CPLAT_OK, retry_rc);            // [確認_正常系] - 接続の枠が解放され、次の要求が成功すること。
    EXPECT_EQ(sizeof(request), response_len); // [確認_正常系] - 次の要求の応答長が一致すること。

    cplat_ipc_server_dispose(server);
}

// 版の不一致の応答の後、読み捨て中の接続が受信を処理側へ渡さずにスロットを占有し、相手が閉じた時点で解放することを確認する。
TEST_F(ipcServerTest, VersionMismatchDiscardReleasesSlotWhenPeerCloses)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("vdclose");
    cplat_ipc_server_options options{};
    options.max_connections = 1U;
    // [状態] - io_timeout を、解放を待つ上限の 10 秒より長い 60 秒にする。(io_timeout の経過で解放された場合と区別するため)
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    options.io_timeout.value = span_ms(60000);
    cplat_ipc_server *server = nullptr;
    const cplat_ipc_internal_transport_ops *ops = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_deadline deadline{};
    cplat_ipc_internal_transport_conn *conn = nullptr;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, counting_echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&ops, nullptr));

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));

    const cplat_timespan timeout = span_ms(10000);
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    // [状態] - トランスポートの操作で、サーバーへ接続する。
    // [状態確認] - client_connect() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, ops->client_connect(&resolved, deadline, &conn, nullptr));

    cplat_ipc_internal_frame_header request{};
    request.magic = CPLAT_IPC_INTERNAL_FRAME_MAGIC;
    request.version = CPLAT_IPC_INTERNAL_FRAME_VERSION;
    request.flags = CPLAT_IPC_INTERNAL_FRAME_FLAG_REQUEST;
    request.request_id = 7U;
    request.method_id = kMethodEcho;

    // Act
    // [手順] - 版 1 の要求ヘッダーを送る。
    const int send_rc = ops->conn_send_all(conn, kV1RequestHeader, sizeof(kV1RequestHeader), deadline, nullptr);
    uint8_t raw_response[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE] = {};
    const int recv_rc = ops->conn_recv_all(conn, raw_response, sizeof(raw_response), deadline, nullptr);
    cplat_ipc_internal_frame_header response{};
    cplat_ipc_internal_frame_decode_header(raw_response, &response);

    // [手順] - 読み捨て中の接続へ、現在の版の正しい要求を送る。
    const int discard_send_rc = cplat_ipc_internal_frame_send(ops, conn, &request, nullptr, deadline, nullptr);
    std::this_thread::sleep_for(std::chrono::milliseconds(200)); // [手順] - サーバーが読み捨てるまで待機する。
    char response_buf[16] = {};
    size_t response_len = 0U;

    // [手順] - 読み捨て中の接続がスロットを占有している間に、別の接続で要求する。
    // サーバーが拒否する前に期限が切れて conn を閉じると、解放の後にこの要求が処理される場合があるため、期限を 10 秒にする。
    const int occupied_rc = cplat_ipc_call(&ep, kMethodEcho, "x", 1U, response_buf, sizeof(response_buf), &response_len,
                                           nullptr, span_ms(10000), nullptr);
    ops->conn_close(conn); // [手順] - クライアントが接続を閉じる。
    const int released_rc = call_until_ok(ep, 10000);

    // Assert
    EXPECT_EQ(CPLAT_OK, send_rc); // [確認_異常系] - 版 1 の要求ヘッダーを送れること。
    EXPECT_EQ(CPLAT_OK, recv_rc); // [確認_異常系] - 応答ヘッダーを 1 つ受け取れること。

    // [確認_異常系] - 応答の版が、サーバー自身の版であること。
    EXPECT_EQ(static_cast<uint16_t>(CPLAT_IPC_INTERNAL_FRAME_VERSION), response.version);

    // [確認_異常系] - 応答の結果コードが CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, response.status_code);
    EXPECT_EQ(CPLAT_OK, discard_send_rc); // [確認_異常系] - 送信側を閉じた後も、サーバーが受信を続けること。

    // [確認_異常系] - 読み捨て中の接続が、最大接続数のスロットを占有すること。
    EXPECT_NE(CPLAT_OK, occupied_rc);

    // [確認_異常系] - 相手が閉じた後、io_timeout (60 秒) を待たずにスロットが解放され、次の要求が成功すること。
    EXPECT_EQ(CPLAT_OK, released_rc);

    // [確認_異常系] - 読み捨てた要求を処理側へ渡さず、処理側の呼び出しが解放の後の要求の 1 回だけであること。
    EXPECT_EQ(1, g_handler_calls.load());

    cplat_ipc_server_dispose(server);
}

// 異なるユーザーの要求と、相手を確かめられない要求を、版の不一致の応答を含めて何も返さずに切断し、
// 処理側へ渡さず、その後の同じユーザーの要求は処理することを、実際のトランスポートで確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcServerTest, UnverifiedPeerIsDisconnectedWithoutResponse)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("peer");
    cplat_ipc_server_options options{};
    options.max_connections = 1U; // [状態] - 最大接続数を 1 にする。
    cplat_ipc_server *server = nullptr;
    const cplat_ipc_internal_transport_ops *ops = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_deadline deadline{};
    const cplat_account_id self = self_user_id();
    const cplat_account_id other = other_user_id();
    std::atomic<int> peer_calls{0};
    NiceMock<Mock_cplat> mock_cplat;

    // [状態] - 接続相手の取得の、1 回目は異なるユーザーを返し、2 回目は自身と同じ識別子を書き込んだうえで失敗させ、以後は実体へ委ねる。
    override_peer_account(mock_cplat,
                          [&peer_calls, &self, &other](cplat_account_id *id_out, int *rc_out)
                          {
                              const int call = peer_calls.fetch_add(1);

                              *id_out = (call == 0) ? other : self;
                              *rc_out = (call == 0) ? CPLAT_OK : CPLAT_ERR_NOT_FOUND;

                              return call < 2;
                          });

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, counting_echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&ops, nullptr));

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));

    const cplat_timespan timeout = span_ms(10000);
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    // Act
    int recv_rcs[2] = {CPLAT_OK, CPLAT_OK};
    uint8_t received[2] = {0xEEU, 0xEEU};
    for (int i = 0; i < 2; ++i)
    {
        cplat_ipc_internal_transport_conn *conn = nullptr;

        // [手順] - トランスポートの操作で、サーバーへ接続する。
        // [状態確認] - client_connect() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, ops->client_connect(&resolved, deadline, &conn, nullptr));

        // [手順] - 版 1 の要求ヘッダーを送る。サーバーが先に切断した場合は、送信が失敗する。
        (void)ops->conn_send_all(conn, kV1RequestHeader, sizeof(kV1RequestHeader), deadline, nullptr);

        // [手順] - 応答の 1 バイト目を受け取ろうとする。
        recv_rcs[i] = ops->conn_recv_all(conn, &received[i], 1U, deadline, nullptr);
        ops->conn_close(conn);
    }

    const int same_user_rc = call_until_ok(ep, 10000); // [手順] - 同じユーザーとして、正しい要求を送る。

    // Assert
    EXPECT_NE(CPLAT_OK, recv_rcs[0]);          // [確認_異常系] - 異なるユーザーが、応答を受け取れないこと。
    EXPECT_NE(CPLAT_ERR_TIMEOUT, recv_rcs[0]); // [確認_異常系] - 異なるユーザーの接続を、切断すること。
    EXPECT_NE(CPLAT_OK, recv_rcs[1]);          // [確認_異常系] - 確かめられない相手が、応答を受け取れないこと。
    EXPECT_NE(CPLAT_ERR_TIMEOUT, recv_rcs[1]); // [確認_異常系] - 確かめられない相手の接続を、切断すること。
    EXPECT_EQ(CPLAT_OK, same_user_rc);         // [確認_正常系] - 同じユーザーの要求に、応答すること。
    EXPECT_EQ(1, g_handler_calls.load());      // [確認_異常系] - 処理側の関数を、同じユーザーの要求だけで呼ぶこと。

    cplat_ipc_server_dispose(server);
}

// 版の不一致の応答の後、相手が閉じない接続を、受信の開始から io_timeout の経過で閉じ、スロットを解放することを確認する。
TEST_F(ipcServerTest, VersionMismatchDiscardReleasesSlotAfterIoTimeout)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("vdtimeout");
    cplat_ipc_server_options options{};
    options.max_connections = 1U;
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - io_timeout を「値」にする。
    options.io_timeout.value = span_ms(300);                   // [状態] - io_timeout を 300 ミリ秒にする。
    cplat_ipc_server *server = nullptr;
    const cplat_ipc_internal_transport_ops *ops = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_deadline deadline{};
    cplat_ipc_internal_transport_conn *conn = nullptr;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, counting_echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&ops, nullptr));

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));

    const cplat_timespan timeout = span_ms(10000);
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    // [状態] - トランスポートの操作で、サーバーへ接続する。
    // [状態確認] - client_connect() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, ops->client_connect(&resolved, deadline, &conn, nullptr));

    // Act
    const auto start = std::chrono::steady_clock::now();

    // [手順] - 版 1 の要求ヘッダーを送る。
    const int send_rc = ops->conn_send_all(conn, kV1RequestHeader, sizeof(kV1RequestHeader), deadline, nullptr);
    uint8_t raw_response[CPLAT_IPC_INTERNAL_FRAME_HEADER_SIZE] = {};
    const int recv_rc = ops->conn_recv_all(conn, raw_response, sizeof(raw_response), deadline, nullptr);
    cplat_ipc_internal_frame_header response{};
    cplat_ipc_internal_frame_decode_header(raw_response, &response);

    // [手順] - クライアントは接続を閉じずに、別の接続で要求が成功するまで繰り返す。
    const int released_rc = call_until_ok(ep, 10000);
    const int64_t elapsed = elapsed_ms_since(start);
    ops->conn_close(conn); // [手順] - クライアントが接続を閉じる。

    // Assert
    EXPECT_EQ(CPLAT_OK, send_rc); // [確認_異常系] - 版 1 の要求ヘッダーを送れること。
    EXPECT_EQ(CPLAT_OK, recv_rc); // [確認_異常系] - 応答ヘッダーを 1 つ受け取れること。

    // [確認_異常系] - 応答の結果コードが CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, response.status_code);

    // [確認_異常系] - 相手が閉じなくても、io_timeout の経過でスロットが解放され、次の要求が成功すること。
    EXPECT_EQ(CPLAT_OK, released_rc);
    EXPECT_GE(elapsed, 300); // [確認_異常系] - 受信の開始から io_timeout (300 ミリ秒) が過ぎるまで解放されないこと。
    EXPECT_EQ(1, g_handler_calls.load()); // [確認_異常系] - 処理側の呼び出しが、解放の後の要求の 1 回だけであること。

    cplat_ipc_server_dispose(server);
}

// 既定の待機時間の秒からの変換に失敗した場合に、その結果コードを返し、サーバーの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateDefaultTimeoutConversionFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("tsfail");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_timespan_from_seconds() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目 (idle_timeout の既定値) は CPLAT_ERR_OUT_OF_RANGE を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_timespan_from_seconds(_, _))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_RANGE))
        .WillRepeatedly(DoDefault());

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_server_create"), _)).Times(1);

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, rc); // [確認_異常系] - 変換の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, server);            // [確認_異常系] - サーバーを返さないこと。
}

// サーバーの排他の作成に失敗した場合に、その結果コードを返し、サーバーの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateLockCreateFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("lockfail");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(DoDefault());

    // [Pre-Assert確認_異常系] - 条件変数を作成しないこと。
    EXPECT_CALL(mock_cplat, cplat_condvar_create(_)).Times(0);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_server_create"), _)).Times(1);

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 排他の作成の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。
}

// サーバーの条件変数の作成に失敗した場合に、その結果コードを返し、作成済みの排他とサーバーの領域を解放することを確認する。
TEST_F(ipcServerTest, ServerCreateCondvarCreateFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("cvfail");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_condvar_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_condvar_create(_))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(DoDefault());

    // [Pre-Assert確認_異常系] - 作成済みの排他を 1 回破棄すること。
    EXPECT_CALL(mock_cplat, cplat_local_lock_dispose(_)).Times(1);

    // [Pre-Assert確認_異常系] - cplat_ipc_server_create() の中の cplat_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat, cplat_free_caller(_, _, StrEq("cplat_ipc_server_create"), _)).Times(1);

    // Act
    const int rc = cplat_ipc_server_create(&ep, nullptr, &server, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 条件変数の作成の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, server);             // [確認_異常系] - サーバーを返さないこと。
}

// ワーカー スレッドの作成に失敗した場合に、その結果コードを返して後始末し、次の起動が成功することを確認する。
TEST_F(ipcServerTest, ServerStartWorkerThreadCreateFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("wtfail");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_thread_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目 (1 つ目のワーカー スレッド) は CPLAT_ERR_OUT_OF_MEMORY を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_thread_create(_, _, _))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(DoDefault());

    // Act
    const int rc = cplat_ipc_server_start(server, nullptr);
    const int retry_rc = cplat_ipc_server_start(server, nullptr);
    const int call_rc = call_until_ok(ep, 10000);
    cplat_ipc_server_dispose(server); // [手順] - サーバーを停止して破棄する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - スレッドの作成の失敗の結果コードを返すこと。
    EXPECT_EQ(CPLAT_OK, retry_rc);          // [確認_異常系] - 失敗の後始末で停止の状態に戻り、次の起動が成功すること。
    EXPECT_EQ(CPLAT_OK, call_rc);           // [確認_正常系] - 起動し直したサーバーへの要求が成功すること。
}

// I/O スレッドの作成に失敗した場合に、その結果コードを返して作成済みのワーカー スレッドを止め、次の起動が成功することを確認する。
TEST_F(ipcServerTest, ServerStartIoThreadCreateFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("iotfail");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ワーカー スレッドの cplat_thread_create() は、実体へ委ねること。
    EXPECT_CALL(mock_cplat, cplat_thread_create(_, _, _)).Times(AnyNumber());

    // [Pre-Assert確認_異常系] - サーバーを引数とする cplat_thread_create() (I/O スレッド) が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_OUT_OF_MEMORY を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_thread_create(_, _, Eq(static_cast<void *>(server))))
        .WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY))
        .WillRepeatedly(DoDefault());

    // Act
    const int rc = cplat_ipc_server_start(server, nullptr);
    const int retry_rc = cplat_ipc_server_start(server, nullptr);
    const int call_rc = call_until_ok(ep, 10000);
    cplat_ipc_server_dispose(server); // [手順] - サーバーを停止して破棄する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - スレッドの作成の失敗の結果コードを返すこと。
    EXPECT_EQ(CPLAT_OK, retry_rc);          // [確認_異常系] - ワーカー スレッドが止められ、次の起動が成功すること。
    EXPECT_EQ(CPLAT_OK, call_rc);           // [確認_正常系] - 起動し直したサーバーへの要求が成功すること。
}

// 停止の期限の計算に失敗した場合に、その結果コードを返すことを確認する。
TEST_F(ipcServerTest, StopReturnsDeadlineFailure)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("stopdl");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目 (停止の期限) は CPLAT_ERR_UNKNOWN を返し、以後は実体へ委ねる。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN))
        .WillRepeatedly(DoDefault());

    // Act
    const int rc = cplat_ipc_server_stop(server, span_ms(100), nullptr);
    cplat_ipc_server_dispose(server); // [手順] - サーバーを破棄する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 期限の計算の失敗の結果コードを返すこと。
}

// スレッドの終了を待つ前の残り時間の計算に失敗した場合に、停止がその結果コードを返し、再度の停止で完了することを確認する。
TEST_F(ipcServerTest, StopReturnsJoinRemainingFailureThenCompletes)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("joinrem");
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    const std::thread::id test_thread = std::this_thread::get_id();
    std::atomic<bool> armed{false};
    int test_thread_calls = 0;

    // [状態] - 起動の前に、cplat_monotonic_time_now() の動作を設定する。
    // [状態] - 有効にした後のテスト スレッドの 2 回目 (I/O スレッドの終了を待つ前の残り時間) だけ CPLAT_ERR_UNKNOWN を返す。
    // [状態] - ほかのスレッドの呼び出しと、それ以外の呼び出しは、実体へ委ねる。
    ON_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .WillByDefault(
            [&armed, &test_thread_calls, test_thread](cplat_monotonic_time *now_out) -> int
            {
                if (armed.load() && (std::this_thread::get_id() == test_thread))
                {
                    test_thread_calls += 1;
                    if (test_thread_calls == 2)
                    {
                        return CPLAT_ERR_UNKNOWN;
                    }
                }

                return delegate_real_cplat_monotonic_time_now(now_out);
            });

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    armed.store(true); // [手順] - テスト スレッドの時計の失敗を有効にする。
    const int first_rc = cplat_ipc_server_stop(server, span_ms(10000), nullptr);
    armed.store(false); // [手順] - テスト スレッドの時計の失敗を無効にする。
    const int second_rc = cplat_ipc_server_stop(server, span_ms(10000), nullptr);
    cplat_ipc_server_dispose(server); // [手順] - サーバーを破棄する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, first_rc); // [確認_異常系] - 残り時間の計算の失敗の結果コードを返すこと。
    EXPECT_EQ(2, test_thread_calls);        // [確認_異常系] - 失敗の後に、テスト スレッドで時計を読まないこと。
    EXPECT_EQ(CPLAT_OK, second_rc);         // [確認_正常系] - 再度の停止で、スレッドの終了を待って完了すること。
}

// 応答の送信の期限の計算に失敗した場合に、応答を送らずに接続を閉じ、次の要求は成功することを確認する。
TEST_F(ipcServerTest, ResponseIsNotSentWhenDeadlineFails)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("respdl");
    cplat_ipc_server_options options{};
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - io_timeout を「値」にする。
    options.io_timeout.value = span_ms(17000); // [状態] - io_timeout を、ほかの期限と異なる 17 秒にする。
    cplat_ipc_server *server = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan io_timeout = options.io_timeout.value;

    std::atomic<int> io_deadline_calls{0};

    // [状態] - 起動の前に、io_timeout の cplat_monotonic_time_add_timespan() (応答の送信の期限) の
    // [状態] - 1 回目だけ CPLAT_ERR_OUT_OF_RANGE を返し、それ以外は実体へ委ねる動作を設定する。
    ON_CALL(mock_cplat, cplat_monotonic_time_add_timespan(_, _, _))
        .WillByDefault(
            [&io_deadline_calls, io_timeout](const cplat_monotonic_time *time, const cplat_timespan *span,
                                             cplat_monotonic_time *result_out) -> int
            {
                if (same_span(span, io_timeout) && (io_deadline_calls.fetch_add(1) == 0))
                {
                    return CPLAT_ERR_OUT_OF_RANGE;
                }

                return delegate_real_cplat_monotonic_time_add_timespan(time, span, result_out);
            });

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, counting_echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    const char request[] = "payload";
    char response[16] = {};
    size_t response_len = 0U;
    const int rc = cplat_ipc_call(&ep, kMethodEcho, request, sizeof(request), response, sizeof(response), &response_len,
                                  nullptr, span_ms(10000), nullptr);
    const int handler_calls_at_failure = g_handler_calls.load();
    const int retry_rc = cplat_ipc_call(&ep, kMethodEcho, request, sizeof(request), response, sizeof(response),
                                        &response_len, nullptr, span_ms(10000), nullptr);
    cplat_ipc_server_dispose(server); // [手順] - サーバーを停止して破棄する。

    // Assert
    // [確認_異常系] - 応答を受け取らず、接続が閉じられたことを CPLAT_ERR_EOF で返すこと。
    EXPECT_EQ(CPLAT_ERR_EOF, rc);

    // [確認_異常系] - io_timeout の期限の計算が、失敗の後の要求の分を含めて 2 回呼び出されること。
    EXPECT_EQ(2, io_deadline_calls.load());
    EXPECT_EQ(1, handler_calls_at_failure);   // [確認_異常系] - 処理側の関数は、応答の送信の前に 1 回呼ばれていること。
    EXPECT_EQ(CPLAT_OK, retry_rc);            // [確認_正常系] - 次の要求が成功すること。
    EXPECT_EQ(sizeof(request), response_len); // [確認_正常系] - 次の要求の応答長が一致すること。
}

// 見回りの経過時間の計算 (時刻の差) に失敗した場合に、待機の期限を過ぎた接続を閉じず、計算が成功するようになった後の見回りで閉じることを確認する。
TEST_F(ipcServerTest, IdleSweepKeepsConnectionWhileTimeDifferenceFails)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("sweepdiff");
    cplat_ipc_server_options options{};
    options.max_connections = 1U;
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - idle_timeout を「値」にする。
    options.idle_timeout.value = span_ms(kIdleSweepTimeoutMs);   // [状態] - idle_timeout を 10 秒にする。
    cplat_ipc_server *server = nullptr;
    const cplat_ipc_internal_transport_ops *ops = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_deadline deadline{};
    cplat_ipc_internal_transport_conn *conn = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    std::atomic<bool> failing{false};
    std::atomic<int> failed_calls{0};

    // [状態] - 起動の前に、cplat_monotonic_time_difference() を、失敗を有効にした間だけ失敗させ、それ以外は実体へ委ねる。
    ON_CALL(mock_cplat, cplat_monotonic_time_difference(_, _, _))
        .WillByDefault(
            [&failing, &failed_calls](const cplat_monotonic_time *lhs, const cplat_monotonic_time *rhs,
                                      cplat_timespan *diff_out) -> int
            {
                if (failing.load())
                {
                    failed_calls.fetch_add(1);
                    return CPLAT_ERR_OUT_OF_RANGE;
                }

                return delegate_real_cplat_monotonic_time_difference(lhs, rhs, diff_out);
            });

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&ops, nullptr));

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));

    const cplat_timespan timeout = span_ms(10000);
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    // [状態] - トランスポートの操作で、サーバーへ接続する。
    // [状態確認] - client_connect() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, ops->client_connect(&resolved, deadline, &conn, nullptr));

    // Act
    failing.store(true); // [手順] - 経過時間の計算 (時刻の差) の失敗を有効にする。

    // [手順] - 接続してから idle_timeout が過ぎ、その後の見回りの計算が失敗するまで待つ。
    const bool failed_after_timeout =
        wait_until_counted_after(std::chrono::steady_clock::now(), kIdleSweepTimeoutMs, failed_calls);
    const int alive_while_failing = ops->conn_peer_alive(conn);
    failing.store(false); // [手順] - 経過時間の計算 (時刻の差) の失敗を無効にする。
    const int alive_after_restore = wait_until_peer_closed(ops, conn, 10000);
    ops->conn_close(conn);            // [手順] - クライアントが接続を閉じる。
    cplat_ipc_server_dispose(server); // [手順] - サーバーを停止して破棄する。

    // Assert
    // [確認_異常系] - 期限を過ぎた後の見回りが、cplat_monotonic_time_difference() を呼び出したこと。
    EXPECT_TRUE(failed_after_timeout);
    EXPECT_EQ(1, alive_while_failing); // [確認_異常系] - 計算が失敗する間は、接続を閉じないこと。
    EXPECT_EQ(0, alive_after_restore); // [確認_正常系] - 計算が成功するようになった後の見回りで、接続を閉じること。
}

// 見回りの経過時間の判定 (時間幅の比較) に失敗した場合に、待機の期限を過ぎた接続を閉じず、計算が成功するようになった後の見回りで閉じることを確認する。
TEST_F(ipcServerTest, IdleSweepKeepsConnectionWhileTimespanCompareFails)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("sweepcmp");
    cplat_ipc_server_options options{};
    options.max_connections = 1U;
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [状態] - idle_timeout を「値」にする。
    options.idle_timeout.value = span_ms(kIdleSweepTimeoutMs);   // [状態] - idle_timeout を 10 秒にする。
    cplat_ipc_server *server = nullptr;
    const cplat_ipc_internal_transport_ops *ops = nullptr;
    cplat_ipc_internal_resolved_endpoint resolved{};
    cplat_deadline deadline{};
    cplat_ipc_internal_transport_conn *conn = nullptr;
    NiceMock<Mock_cplat> mock_cplat;
    std::atomic<bool> failing{false};
    std::atomic<int> failed_calls{0};

    // [状態] - 起動の前に、cplat_timespan_compare() を、失敗を有効にした間だけ失敗させ、それ以外は実体へ委ねる。
    ON_CALL(mock_cplat, cplat_timespan_compare(_, _, _))
        .WillByDefault(
            [&failing, &failed_calls](const cplat_timespan *lhs, const cplat_timespan *rhs, int *order_out) -> int
            {
                if (failing.load())
                {
                    failed_calls.fetch_add(1);
                    return CPLAT_ERR_INVALID_ARGUMENT;
                }

                return delegate_real_cplat_timespan_compare(lhs, rhs, order_out);
            });

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // [状態確認] - cplat_ipc_internal_transport_get_ops() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_transport_get_ops(&ops, nullptr));

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));

    const cplat_timespan timeout = span_ms(10000);
    // [状態確認] - cplat_deadline_from_timespan() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_deadline_from_timespan(&timeout, &deadline));

    // [状態] - トランスポートの操作で、サーバーへ接続する。
    // [状態確認] - client_connect() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, ops->client_connect(&resolved, deadline, &conn, nullptr));

    // Act
    failing.store(true); // [手順] - 経過時間の判定 (時間幅の比較) の失敗を有効にする。

    // [手順] - 接続してから idle_timeout が過ぎ、その後の見回りの計算が失敗するまで待つ。
    const bool failed_after_timeout =
        wait_until_counted_after(std::chrono::steady_clock::now(), kIdleSweepTimeoutMs, failed_calls);
    const int alive_while_failing = ops->conn_peer_alive(conn);
    failing.store(false); // [手順] - 経過時間の判定 (時間幅の比較) の失敗を無効にする。
    const int alive_after_restore = wait_until_peer_closed(ops, conn, 10000);
    ops->conn_close(conn);            // [手順] - クライアントが接続を閉じる。
    cplat_ipc_server_dispose(server); // [手順] - サーバーを停止して破棄する。

    // Assert
    // [確認_異常系] - 期限を過ぎた後の見回りが、cplat_timespan_compare() を呼び出したこと。
    EXPECT_TRUE(failed_after_timeout);
    EXPECT_EQ(1, alive_while_failing); // [確認_異常系] - 計算が失敗する間は、接続を閉じないこと。
    EXPECT_EQ(0, alive_after_restore); // [確認_正常系] - 計算が成功するようになった後の見回りで、接続を閉じること。
}

/*
 * 次の条件は、到達できない (how-to-test.md「到達できない条件への対処」手順 3)。
 * - send_ipc_result の `cplat_deadline_from_timespan(&no_wait, &deadline) == CPLAT_OK` が偽になる分岐:
 *   時間幅 0 の cplat_deadline_from_timespan() は時計を読まず、常に CPLAT_OK を返す。
 *   戻り値の検査は、戻り値を捨てない規範のために残している。
 */
