#include <cplat/base/error_message.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/sync/sync.h>
#include <cplat/ipc/ipc.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#if defined(PLATFORM_LINUX)
    #include <sys/socket.h>
    #include <sys/un.h>
    #include <unistd.h>
#endif

#include "ipcIntegrationTestSupport.h"

namespace
{

constexpr uint32_t kMethodUnregistered = 0x1999U;
constexpr uint32_t kMethodHandlerTimeout = 0x1003U;
constexpr uint32_t kMethodBlock = 0x1004U;

// 処理側の関数が、IPC 層と同じ値の結果コード (CPLAT_ERR_TIMEOUT) を返す。
int handler_timeout_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                            size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out,
                            void *user_context)
{
    (void)method_id;
    (void)peer_user;
    (void)request_data;
    (void)request_size;
    (void)response_buffer;
    (void)response_size;
    (void)user_context;
    *response_size_out = 0U;

    return CPLAT_ERR_TIMEOUT;
}

// block_handler の進み具合と、解除の合図。
struct BlockGate
{
    std::atomic<int> entered{0};  // 処理側の関数に入った回数。
    std::atomic<int> released{0}; // 0 以外で、処理側の関数を戻す。
    std::atomic<int> finished{0}; // 処理側の関数が処理を終えた回数。
};

// 合図があるまで戻らない処理側の関数。user_context は BlockGate を指す。
int block_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data, size_t request_size,
                  void *response_buffer, size_t response_size, size_t *response_size_out, void *user_context)
{
    auto *gate = static_cast<BlockGate *>(user_context);
    (void)method_id;
    (void)peer_user;
    (void)request_data;
    (void)request_size;
    (void)response_buffer;
    (void)response_size;

    gate->entered.fetch_add(1);

    while (gate->released.load() == 0)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    *response_size_out = 0U;
    gate->finished.fetch_add(1);

    return CPLAT_OK;
}

// 自身を表す文字列 (user_context) を応答する処理側の関数。どのサーバーが応答したかを見分ける。
int name_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data, size_t request_size,
                 void *response_buffer, size_t response_size, size_t *response_size_out, void *user_context)
{
    const char *name = static_cast<const char *>(user_context);
    const size_t name_size = std::strlen(name);
    (void)method_id;
    (void)peer_user;
    (void)request_data;
    (void)request_size;

    if (name_size > response_size)
    {
        *response_size_out = 0U;
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    std::memcpy(response_buffer, name, name_size);
    *response_size_out = name_size;

    return CPLAT_OK;
}

// value が 1 以上になるまで、最長 10 秒待つ。1 以上になった場合は true を返す。
bool wait_until_counted(const std::atomic<int> &value)
{
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);

    while (value.load() == 0)
    {
        if (std::chrono::steady_clock::now() >= limit)
        {
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }

    return true;
}

// アイドル切断の境界で送った要求の結果。
struct IdleBoundaryCall
{
    int first_rc;         // 最初の要求の結果コード。
    int final_rc;         // 最後に送った要求の結果コード。
    cplat_error detail;   // 最後に送った要求の OS エラーの詳細。
    int status;           // 最後に送った要求の、処理側の結果。
    int pad;              // 8 バイト境界にそろえる明示のパディング。
    std::string response; // 最後に送った要求の応答。
};

// 同じハンドルでエコー要求を送り、CPLAT_ERR_EOF の場合だけ、新しい要求を 1 回だけ送る。
// 送信の直前にサーバーが切断すると、要求が処理されたかを判断できないため、CPLAT_ERR_EOF を返すのが製品の仕様である。
IdleBoundaryCall call_echo_at_idle_boundary(cplat_ipc_client *client, const std::string &message)
{
    IdleBoundaryCall result{};

    for (int attempt = 0; attempt < 2; ++attempt)
    {
        char buf[32] = {};
        size_t out_len = 0U;
        result.status = -1;
        cplat_error_clear(&result.detail);
        result.final_rc = cplat_ipc_client_call(client, kMethodEcho, message.data(), message.size(), buf, sizeof(buf),
                                                &out_len, &result.status, span_ms(10000), &result.detail);

        if (attempt == 0)
        {
            result.first_rc = result.final_rc;
        }

        if (result.final_rc == CPLAT_OK)
        {
            result.response.assign(buf, out_len);
        }

        if (result.final_rc != CPLAT_ERR_EOF)
        {
            break;
        }
    }

    return result;
}

class ipcIntegrationBackendTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        const uint32_t pid = cplat_process_get_pid();
        std::filesystem::path base =
            std::filesystem::temp_directory_path() / ("cplat_ipc_u_" + std::to_string(pid) + "_" + std::to_string(id));
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        base_dir_ = base.string();
        instance_ = "i" + std::to_string(id);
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

// 単発接続および持続接続での空・小・大ペイロード往復を確認する。
TEST_F(ipcIntegrationBackendTest, OneshotAndPersistentCalls)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("svc");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act & Assert (単発接続: 空ペイロードとバイナリ ペイロード)
    size_t resp_len = 99U;

    // [確認_正常系] - 空ペイロードの単発要求が成功すること。
    EXPECT_EQ(CPLAT_OK,
              cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, nullptr, 0U, &resp_len, nullptr, span_ms(10000), nullptr));
    EXPECT_EQ(0U, resp_len); // [確認_正常系] - 空ペイロード応答長が 0 であること。

    std::vector<uint8_t> big_req(16384U);

    for (size_t i = 0U; i < big_req.size(); ++i)
    {
        big_req[i] = static_cast<uint8_t>((i * 31U) & 0xFFU);
    }

    std::vector<uint8_t> big_resp(big_req.size(), 0U);

    // [確認_正常系] - 16 KiB バイナリ ペイロードの単発要求が成功すること。
    EXPECT_EQ(CPLAT_OK, cplat_ipc_call(&ep, kMethodEcho, big_req.data(), big_req.size(), big_resp.data(),
                                       big_resp.size(), &resp_len, nullptr, span_ms(10000), nullptr));
    EXPECT_EQ(big_req.size(), resp_len); // [確認_正常系] - 応答サイズが一致すること。
    EXPECT_EQ(big_req, big_resp);        // [確認_正常系] - 応答ペイロードが完全一致すること。

    // Act & Assert (持続接続での反復呼び出し)
    cplat_ipc_client *client = nullptr;

    // [手順] - 持続接続を開く。
    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &client, nullptr));

    for (int i = 0; i < 10; ++i)
    {
        const std::string msg = "persistent-msg-" + std::to_string(i);
        char buf[64] = {};
        size_t out_len = 0U;

        // [確認_正常系] - 持続接続上の連続要求がすべて成功すること。
        EXPECT_EQ(CPLAT_OK, cplat_ipc_client_call(client, kMethodEcho, msg.data(), msg.size(), buf, sizeof(buf),
                                                  &out_len, nullptr, span_ms(10000), nullptr));
        EXPECT_EQ(msg, std::string(buf, out_len)); // [確認_正常系] - エコー応答が一致すること。
    }

    cplat_ipc_client_close(client);
    cplat_ipc_server_dispose(server);
}

// 同一持続ハンドルへの複数スレッド呼び出しと複数クライアント並行呼び出しを確認する。
TEST_F(ipcIntegrationBackendTest, ConcurrentSharedPersistentAndMultiClients)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("conc");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    cplat_ipc_client *shared_client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &shared_client, nullptr));

    // Act
    std::atomic<int> failures{0};
    std::vector<std::thread> threads;

    for (size_t t = 0U; t < 4U; ++t)
    {
        threads.emplace_back(
            [shared_client, &failures, t]()
            {
                for (int i = 0; i < 15; ++i)
                {
                    const std::string msg = "shared-" + std::to_string(t) + "-" + std::to_string(i);
                    char buf[64] = {};
                    size_t out_len = 0U;
                    int rc = cplat_ipc_client_call(shared_client, kMethodEcho, msg.data(), msg.size(), buf, sizeof(buf),
                                                   &out_len, nullptr, span_ms(10000), nullptr);
                    if ((rc != CPLAT_OK) || (std::string(buf, out_len) != msg))
                    {
                        failures.fetch_add(1);
                    }
                }
            });
    }

    for (size_t t = 0U; t < 4U; ++t)
    {
        threads.emplace_back(
            [&ep, &failures, t]()
            {
                for (int i = 0; i < 10; ++i)
                {
                    const std::string msg = "oneshot-" + std::to_string(t) + "-" + std::to_string(i);
                    char buf[64] = {};
                    size_t out_len = 0U;
                    int rc = cplat_ipc_call(&ep, kMethodEcho, msg.data(), msg.size(), buf, sizeof(buf), &out_len,
                                            nullptr, span_ms(10000), nullptr);
                    if ((rc != CPLAT_OK) || (std::string(buf, out_len) != msg))
                    {
                        failures.fetch_add(1);
                    }
                }
            });
    }

    for (auto &th : threads)
    {
        th.join();
    }

    // Assert
    EXPECT_EQ(0, failures.load()); // [確認_正常系] - 共有持続接続と並行単発接続で全要求が成功すること。

    cplat_ipc_client_close(shared_client);
    cplat_ipc_server_dispose(server);
}

// ワーカー数を超えるアイドル持続接続が保持されていても新規要求が飢餓しないことを確認する。
TEST_F(ipcIntegrationBackendTest, ManyIdlePersistentConnectionsDoNotStarveWorkers)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("idle");
    cplat_ipc_server_options opts{};
    opts.worker_count = 2U;
    opts.max_connections = 16U;
    opts.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.idle_timeout.value = span_ms(10000);
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &opts, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    std::vector<cplat_ipc_client *> idle_clients;

    for (int i = 0; i < 8; ++i)
    {
        cplat_ipc_client *c = nullptr;

        // [手順] - ワーカー数 2 の 4 倍の持続接続を張る。
        // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &c, nullptr));
        idle_clients.push_back(c);
    }

    // Act
    const char *msg = "not-starved";
    char buf[32] = {};
    size_t out_len = 0U;
    const int rc = cplat_ipc_call(&ep, kMethodEcho, msg, std::strlen(msg), buf, sizeof(buf), &out_len, nullptr,
                                  span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 8 本のアイドル持続接続が存在しても新規要求が応答すること。
    EXPECT_EQ(std::string(msg), std::string(buf, out_len)); // [確認_正常系] - 応答内容が一致すること。

    for (cplat_ipc_client *c : idle_clients)
    {
        cplat_ipc_client_close(c);
    }

    cplat_ipc_server_dispose(server);
}

// アイドル タイムアウト超過で持続接続がサーバー側から切断された後も、次の呼び出しで接続し直して成功することを確認する。
// 切断の直前に送った要求が CPLAT_ERR_EOF になった場合は、同じハンドルの新しい要求が成功すれば合格とする。
// cplat-req: id=CPLAT-IPC-QUAL-004; uuid=759c4df6-1c38-4241-a3f1-ea5f2a1ebf21
TEST_F(ipcIntegrationBackendTest, IdleTimeoutDisconnectsAndClientReconnects)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("sweep");
    cplat_ipc_server_options opts{};
    opts.worker_count = 2U;
    opts.max_connections = 8U;
    opts.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.idle_timeout.value = span_ms(200);
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &opts, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &client, nullptr));

    // Act
    // [手順] - アイドル期限 200 ms を超過するまで待機する。
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    // [手順] - エコー要求を送り、CPLAT_ERR_EOF の場合だけ、新しい要求を 1 回送る。
    const IdleBoundaryCall call = call_echo_at_idle_boundary(client, "after-idle");

    // Assert
    // [確認_正常系] - アイドル切断後の呼び出しか、CPLAT_ERR_EOF の後の新しい要求が、接続し直して成功すること。
    EXPECT_EQ(CPLAT_OK, call.final_rc) << "first_rc=" << call.first_rc;
    EXPECT_EQ(CPLAT_OK, call.status);                    // [確認_正常系] - 処理側の結果が status_out へ格納されること。
    EXPECT_EQ(std::string("after-idle"), call.response); // [確認_正常系] - 応答内容が一致すること。

    cplat_ipc_client_close(client);
    cplat_ipc_server_dispose(server);
}

// 異常系・境界条件 (不在、未登録メソッド、タイムアウト、バッファー不足と持続接続維持、二重起動拒否) を確認する。
TEST_F(ipcIntegrationBackendTest, ErrorAndBoundaryCases)
{
    // Arrange
    const cplat_ipc_endpoint missing_ep = make_endpoint("missing");
    char buf[32] = {};
    size_t out_len = 0U;

    // Act & Assert (接続先不在)
    // [確認_異常系] - 接続先不在時に CPLAT_ERR_NOT_FOUND を返すこと。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_ipc_call(&missing_ep, kMethodEcho, "a", 1U, buf, sizeof(buf), &out_len,
                                                  nullptr, span_ms(10000), nullptr));

    const cplat_ipc_endpoint ep = make_endpoint("err");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));
    BlockGate gate;

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodBlock, block_handler, &gate));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    // 二重起動拒否
    cplat_ipc_server *dup_server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &dup_server, nullptr));

    // [確認_異常系] - 稼働中エンドポイントへの二重起動が CPLAT_ERR_BUSY で拒否されること。
    EXPECT_EQ(CPLAT_ERR_BUSY, cplat_ipc_server_start(dup_server, nullptr));
    cplat_ipc_server_dispose(dup_server);

    // 未登録メソッド
    // [確認_異常系] - 未登録メソッド呼び出しが CPLAT_ERR_NOT_FOUND を返すこと。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, cplat_ipc_call(&ep, kMethodUnregistered, nullptr, 0U, buf, sizeof(buf), &out_len,
                                                  nullptr, span_ms(10000), nullptr));

    // タイムアウト
    // [確認_異常系] - 処理側の関数が戻らない間の要求が、CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, cplat_ipc_call(&ep, kMethodBlock, nullptr, 0U, buf, sizeof(buf), &out_len, nullptr,
                                                span_ms(50), nullptr));
    gate.released.store(1); // [手順] - 処理側の関数を戻す。

    // 応答バッファー不足と持続接続の維持
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &client, nullptr));
    const char *long_msg = "0123456789ABCDEF";
    char small_buf[4] = {};

    // [確認_異常系] - 応答バッファー不足時に CPLAT_ERR_BUFFER_TOO_SMALL を返すこと。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              cplat_ipc_client_call(client, kMethodEcho, long_msg, std::strlen(long_msg), small_buf, sizeof(small_buf),
                                    &out_len, nullptr, span_ms(10000), nullptr));
    EXPECT_EQ(std::strlen(long_msg), out_len); // [確認_異常系] - 必要な応答バイト数が通知されること。

    // [確認_正常系] - バッファー不足後も持続接続が破損せず後続要求が成功すること。
    EXPECT_EQ(CPLAT_OK, cplat_ipc_client_call(client, kMethodEcho, "ok", 2U, buf, sizeof(buf), &out_len, nullptr,
                                              span_ms(10000), nullptr));

    // [確認_正常系] - std::string(buf, out_len) が "ok" であること。
    EXPECT_EQ(std::string("ok"), std::string(buf, out_len));

    cplat_ipc_client_close(client);
    cplat_ipc_server_dispose(server);
}

// 持続接続で応答待ちが期限切れになった後、次の呼び出しが前の要求の応答を受け取らないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-002; uuid=9ecd473c-7d5b-48c4-a91e-592f0e6ffd2a
TEST_F(ipcIntegrationBackendTest, PersistentCallAfterTimeoutGetsOwnResponse)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("desync");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));
    BlockGate gate;

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodBlock, block_handler, &gate));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &client, nullptr));

    // Act
    char buf[32] = {};
    size_t out_len = 0U;
    int status = -1;

    // [手順] - 合図があるまで戻らない処理側の関数を、待機時間 50 ミリ秒で呼び出す。
    const int timeout_rc = cplat_ipc_client_call(client, kMethodBlock, nullptr, 0U, buf, sizeof(buf), &out_len, &status,
                                                 span_ms(50), nullptr);
    gate.released.store(1);                                  // [手順] - 期限切れの後に、処理側の関数を戻す。
    const bool finished = wait_until_counted(gate.finished); // [手順] - 前の要求の処理が終わるまで待つ。
    const int next_rc = cplat_ipc_client_call(client, kMethodEcho, "next", 4U, buf, sizeof(buf), &out_len, &status,
                                              span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, timeout_rc); // [確認_異常系] - 応答待ちの期限切れで CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_TRUE(finished);                    // [確認_正常系] - 次の呼び出しの前に、前の要求の処理が終わること。
    EXPECT_EQ(CPLAT_OK, next_rc);             // [確認_正常系] - 期限切れの後の呼び出しが成功すること。

    // [確認_正常系] - 前の要求ではなく、自身の要求の応答を受け取ること。
    EXPECT_EQ(std::string("next"), std::string(buf, out_len));

    cplat_ipc_client_close(client);
    cplat_ipc_server_dispose(server);
}

// timeout が、接続から応答の受信までの呼び出し全体の期限であることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-006; uuid=248f27f6-5d9d-42a1-98dd-ae29cff1d1e2
TEST_F(ipcIntegrationBackendTest, TimeoutCoversWholeCall)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("deadline");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));
    BlockGate gate;

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodBlock, block_handler, &gate));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    // Act
    // [手順] - 合図があるまで戻らない処理側の関数を、待機時間 100 ミリ秒で呼び出す。
    const int rc = cplat_ipc_call(&ep, kMethodBlock, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr);
    gate.released.store(1); // [手順] - 呼び出しが戻った後に、処理側の関数を戻す。

    // Assert
    // [確認_異常系] - 処理側の関数が戻らなくても、期限で CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, rc);

    cplat_ipc_server_dispose(server);
}

// IPC の待機時間は、無期限または正規形の非負時間だけを受け付ける。
TEST_F(ipcIntegrationBackendTest, RejectsInvalidTimeoutSpans)
{
    const cplat_ipc_endpoint ep = make_endpoint("invalid-timeout");
    const cplat_timespan negative = span_ms(-1);
    const cplat_timespan infinite_span = cplat_timespan_infinity();
    const cplat_timespan zero_span = cplat_timespan_zero();
    const cplat_timespan non_normalized = {0, 1000000000};
    cplat_ipc_server_options options{};
    cplat_ipc_server *server = nullptr;
    cplat_ipc_client *client = nullptr;

    // [確認_異常系] - 負の待機時間を指定した cplat_ipc_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, negative, nullptr));

    // [確認_異常系] - 正規形でない待機時間を指定した cplat_ipc_call() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, non_normalized, nullptr));

    // [確認_異常系] - 負の待機時間を指定した cplat_ipc_client_open() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_client_open(&ep, negative, &client, nullptr));
    EXPECT_EQ(nullptr, client); // [確認_異常系] - client が nullptr であること。

    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [手順] - アイドルを「値」にする。
    options.idle_timeout.value = infinite_span;                  // [手順] - アイドルに無期限を指定する。

    // [確認_異常系] - 無期限のアイドルを拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    EXPECT_EQ(nullptr, server); // [確認_異常系] - server が生成されないこと。

    options = {};                                                // [手順] - options をゼロ初期化し直す。
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [手順] - アイドルを「値」にする。
    options.idle_timeout.value = span_ms(1);                     // [手順] - アイドルに 1 ms を指定する。
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;   // [手順] - 入出力を「値」にする。
    options.io_timeout.value = negative;                         // [手順] - 入出力に負値を指定する。

    // [確認_異常系] - 負値の入出力を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    EXPECT_EQ(nullptr, server); // [確認_異常系] - server が生成されないこと。

    options = {};                                                // [手順] - options をゼロ初期化し直す。
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [手順] - アイドルを「値」にする。
    options.idle_timeout.value = zero_span;                      // [手順] - アイドルに時間幅 0 を指定する。

    // [確認_異常系] - 時間幅 0 のアイドルを拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    EXPECT_EQ(nullptr, server); // [確認_異常系] - server が生成されないこと。

    options = {};                                              // [手順] - options をゼロ初期化し直す。
    options.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE; // [手順] - 入出力を「値」にする。
    options.io_timeout.value = zero_span;                      // [手順] - 入出力に時間幅 0 を指定する。

    // [確認_異常系] - 時間幅 0 の入出力を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    EXPECT_EQ(nullptr, server); // [確認_異常系] - server が生成されないこと。

    options = {};                                                   // [手順] - options をゼロ初期化し直す。
    options.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED; // [手順] - アイドルを「無効」にする。

    // [確認_異常系] - 無効のアイドルを拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    EXPECT_EQ(nullptr, server); // [確認_異常系] - server が生成されないこと。

    options = {}; // [手順] - options をゼロ初期化し直す。

    // [手順] - アイドルに未定義の制御種別を指定する。
    options.idle_timeout.control = static_cast<cplat_timespan_control>(3);

    // [確認_異常系] - 未定義の制御種別を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_create(&ep, &options, &server, nullptr));
    EXPECT_EQ(nullptr, server); // [確認_異常系] - server が生成されないこと。

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [確認_異常系] - 負の待機時間を指定した cplat_ipc_server_stop() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_ipc_server_stop(server, negative, nullptr));
    cplat_ipc_server_dispose(server);
}

// 処理側の関数の結果が status_out へ格納され、IPC 層の結果と区別されることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-003; uuid=5d341b2a-5fbd-486e-8230-23bb30cf5da7
// cplat-req: id=CPLAT-IPC-FUNC-010; uuid=2984f15f-4166-43be-9057-a93b568487a7
TEST_F(ipcIntegrationBackendTest, HandlerStatusIsSeparatedFromIpcResult)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("status");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_ipc_server_register_handler(server, kMethodHandlerTimeout, handler_timeout_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));
    cplat_ipc_client *client = nullptr;

    // [状態確認] - cplat_ipc_client_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_client_open(&ep, span_ms(10000), &client, nullptr));

    // Act
    int status = CPLAT_OK;
    const int rc = cplat_ipc_client_call(client, kMethodHandlerTimeout, nullptr, 0U, nullptr, 0U, nullptr, &status,
                                         span_ms(10000), nullptr);
    int unregistered_status = 12345;
    const int unregistered_rc = cplat_ipc_client_call(client, kMethodUnregistered, nullptr, 0U, nullptr, 0U, nullptr,
                                                      &unregistered_status, span_ms(10000), nullptr);
    int after_status = CPLAT_OK;
    const int after_rc = cplat_ipc_client_call(client, kMethodHandlerTimeout, nullptr, 0U, nullptr, 0U, nullptr,
                                               &after_status, span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);              // [確認_正常系] - 正しい応答を受け取った場合は CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, status); // [確認_正常系] - 処理側の結果が status_out へ格納されること。

    // [確認_異常系] - 未登録のメソッドは、IPC 層の結果として戻り値で返ること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, unregistered_rc);

    // [確認_異常系] - 戻り値が CPLAT_OK でない場合は status_out へ書き込まないこと。
    EXPECT_EQ(12345, unregistered_status);
    EXPECT_EQ(CPLAT_OK, after_rc);              // [確認_正常系] - IPC 層の判定の後も、持続接続が使い続けられること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, after_status); // [確認_正常系] - 処理側の結果が status_out へ格納されること。

    cplat_ipc_client_close(client);
    cplat_ipc_server_dispose(server);
}

// 処理側の関数が戻らない場合に、停止が期限で CPLAT_ERR_TIMEOUT を返し、再度の停止で完了することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-009; uuid=b629cd8a-e2af-4026-9fb2-805051a2e294
TEST_F(ipcIntegrationBackendTest, ServerStopTimesOutWhileHandlerBlocks)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("stop");
    BlockGate gate;
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodBlock, block_handler, &gate));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));
    std::thread caller(
        [&ep]()
        {
            (void)cplat_ipc_call(&ep, kMethodBlock, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(10000),
                                 nullptr);
        });

    // Act
    const bool entered = wait_until_counted(gate.entered); // [手順] - 処理側の関数に入るまで待つ。
    const int first_rc = cplat_ipc_server_stop(server, span_ms(200), nullptr);
    gate.released.store(1); // [手順] - 処理側の関数を戻す。
    const int second_rc = cplat_ipc_server_stop(server, span_ms(10000), nullptr);
    caller.join();

    // Assert
    EXPECT_TRUE(entered); // [確認_正常系] - 停止の前に、処理側の関数に入ること。

    // [確認_異常系] - 処理側の関数が戻らない間は、停止が期限で CPLAT_ERR_TIMEOUT を返すこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, first_rc);
    EXPECT_EQ(CPLAT_OK, second_rc); // [確認_正常系] - 処理側の関数が戻った後の再度の停止が成功すること。

    cplat_ipc_server_dispose(server);
}

// 同じ宛先のサーバーを同時に起動した場合に、1 つだけが成功することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-008; uuid=3f0d903c-7626-491c-9006-faf69ac805ec
TEST_F(ipcIntegrationBackendTest, ConcurrentServerStartAllowsOnlyOne)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("race");
    constexpr int kServers = 4;
    cplat_ipc_server *servers[kServers] = {};
    int results[kServers] = {};

    for (int i = 0; i < kServers; ++i)
    {
        // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &servers[i], nullptr));
    }

    // Act
    std::vector<std::thread> threads;

    for (int i = 0; i < kServers; ++i)
    {
        cplat_ipc_server *target = servers[i];
        int *result = &results[i];
        threads.emplace_back([target, result]() { *result = cplat_ipc_server_start(target, nullptr); });
    }

    for (auto &th : threads)
    {
        th.join();
    }

    // Assert
    int ok_count = 0;
    int busy_count = 0;

    for (int i = 0; i < kServers; ++i)
    {
        ok_count += (results[i] == CPLAT_OK) ? 1 : 0;
        busy_count += (results[i] == CPLAT_ERR_BUSY) ? 1 : 0;
    }

    EXPECT_EQ(1, ok_count);              // [確認_正常系] - 同時に起動したサーバーのうち、1 つだけが成功すること。
    EXPECT_EQ(kServers - 1, busy_count); // [確認_異常系] - 他のサーバーは CPLAT_ERR_BUSY で失敗すること。

    for (int i = 0; i < kServers; ++i)
    {
        cplat_ipc_server_dispose(servers[i]);
    }
}

const char *error_domain_name(cplat_error_domain domain)
{
    switch (domain)
    {
    case CPLAT_ERROR_DOMAIN_NONE:
        return "NONE";
    case CPLAT_ERROR_DOMAIN_ERRNO:
        return "ERRNO";
    case CPLAT_ERROR_DOMAIN_WINDOWS:
        return "WINDOWS";
    case CPLAT_ERROR_DOMAIN_SOCKET_ERRNO:
        return "SOCKET_ERRNO";
    case CPLAT_ERROR_DOMAIN_WINSOCK:
        return "WINSOCK";
    case CPLAT_ERROR_DOMAIN_GAI:
        return "GAI";
    default:
        return "UNKNOWN";
    }
}

std::string format_ipc_failure(int round, int index, int open_rc, const char *operation, int call_rc,
                               const cplat_error &detail)
{
    std::ostringstream out;
    out << "round=" << round << " index=" << index << " open_rc=" << open_rc << "(" << cplat_result_to_string(open_rc)
        << ")"
        << " op=" << operation << " rc=" << call_rc << "(" << cplat_result_to_string(call_rc) << ")";

    if (cplat_error_is_set(&detail) != 0)
    {
        out << " detail={domain=" << error_domain_name(detail.domain) << "(" << static_cast<int>(detail.domain)
            << "), result=" << detail.result << "(" << cplat_result_to_string(detail.result)
            << "), code=" << detail.code << "}";
    }
    else if (detail.result != CPLAT_OK)
    {
        out << " detail={result=" << detail.result << "(" << cplat_result_to_string(detail.result) << ")}";
    }

    out << " peer_state=unknown\n";

    return out.str();
}

// 接続と 250 ms の待機を 10 周繰り返し、接続 40 回と、開いた 40 個のハンドルの要求がすべて成功することを確認する。
// 250 ms の待機後にサーバーが接続を回収したかや、クライアントが送信前に再接続したかは外から分からない。
// 切断の直前に送った要求は、処理されたかを判断できないため CPLAT_ERR_EOF になる。この場合だけ、同じハンドルで
// 新しい要求を 1 回送り、成功すれば合格とする。ほかの結果コードと、新しい要求の失敗は、不合格とする。
// cplat-req: id=CPLAT-IPC-QUAL-002; uuid=9d696de9-3968-43ce-b0ed-472c47515827
TEST_F(ipcIntegrationBackendTest, RepeatedIdleDisconnectsAreSafe)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("repeat");
    cplat_ipc_server_options opts{};
    opts.worker_count = 2U;
    opts.max_connections = 16U;
    opts.idle_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.idle_timeout.value = span_ms(100);
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &opts, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    // Act
    struct OpenedClient
    {
        cplat_ipc_client *client;
        int index;
        int open_rc;
    };

    int open_failures = 0;
    int call_failures = 0;
    int response_mismatches = 0;
    std::string open_diagnostics;
    std::string call_diagnostics;

    for (int round = 0; round < 10; ++round)
    {
        std::vector<OpenedClient> clients;

        // [手順] - cplat_ipc_client_open() で 4 回接続を試み、失敗は記録して続行する。
        for (int i = 0; i < 4; ++i)
        {
            cplat_ipc_client *c = nullptr;
            cplat_error detail{};
            cplat_error_clear(&detail);
            const int open_rc = cplat_ipc_client_open(&ep, span_ms(10000), &c, &detail);
            if (open_rc == CPLAT_OK)
            {
                clients.push_back({c, i, open_rc});
            }
            else
            {
                open_failures++;
                open_diagnostics += format_ipc_failure(round, i, open_rc, "open", open_rc, detail);
            }
        }

        // [手順] - 4 回の接続試行後に 250 ms 待機する。
        std::this_thread::sleep_for(std::chrono::milliseconds(250));

        // [手順] - 開いたハンドルごとにエコー要求を送り、CPLAT_ERR_EOF の場合だけ新しい要求を 1 回送って、
        // [手順] - 成否にかかわらず閉じる。
        for (const OpenedClient &entry : clients)
        {
            const IdleBoundaryCall call = call_echo_at_idle_boundary(entry.client, "x");
            if (call.final_rc != CPLAT_OK)
            {
                const char *operation = (call.first_rc == CPLAT_ERR_EOF) ? "call_after_eof" : "call";
                call_failures++;
                call_diagnostics +=
                    format_ipc_failure(round, entry.index, entry.open_rc, operation, call.final_rc, call.detail);
            }
            else if (call.response != "x")
            {
                response_mismatches++;
            }

            cplat_ipc_client_close(entry.client);
        }
    }

    cplat_ipc_server_dispose(server); // [手順] - 全周の完了後に cplat_ipc_server_dispose() を呼び出す。

    // Assert
    // [確認_正常系] - open_failures が 0 であること。(10 周 × 4 回の接続がすべて成功したことの確認)
    EXPECT_EQ(0, open_failures) << open_diagnostics;

    // [確認_正常系] - call_failures が 0 であること。(10 周 × 4 個のハンドルで、最初の要求か、CPLAT_ERR_EOF の後の新しい要求が CPLAT_OK を返したことの確認)
    EXPECT_EQ(0, call_failures) << call_diagnostics;
    EXPECT_EQ(0, response_mismatches); // [確認_正常系] - 成功した要求の応答が、すべて要求の内容と一致すること。
}

// 隔離した宛先で、インスタンス名だけが異なる 2 つのサーバーが同時に動き、クライアントが、同じインスタンス名のサーバーの
// 応答を受け取ることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-014; uuid=1ac7bf65-3e4d-4418-8773-c1687a07281e
TEST_F(ipcIntegrationBackendTest, ServersWithDifferentInstancesRunSideBySide)
{
    // Arrange
    char server_names[2][8] = {"first", "second"};
    cplat_ipc_endpoint endpoints[2] = {make_endpoint("side"), make_endpoint("side")};
    endpoints[0].instance_name = "one"; // [状態] - 1 つ目の宛先のインスタンス名を one にする。
    endpoints[1].instance_name = "two"; // [状態] - 2 つ目の宛先のインスタンス名を two にする。
    cplat_ipc_server *servers[2] = {nullptr, nullptr};
    int start_rc[2] = {CPLAT_ERR_UNKNOWN, CPLAT_ERR_UNKNOWN};
    int call_rc[2] = {CPLAT_ERR_UNKNOWN, CPLAT_ERR_UNKNOWN};
    std::string responses[2];

    for (size_t i = 0U; i < 2U; ++i)
    {
        // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&endpoints[i], nullptr, &servers[i], nullptr));

        // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(servers[i], kMethodEcho, name_handler, server_names[i]));
    }

    // Act
    for (size_t i = 0U; i < 2U; ++i)
    {
        start_rc[i] = cplat_ipc_server_start(servers[i], nullptr); // [手順] - 2 つのサーバーを起動する。
    }

    for (size_t i = 0U; i < 2U; ++i)
    {
        char response[16] = {};
        size_t response_len = 0U;

        // [手順] - 各インスタンス名の宛先へ要求を送る。
        call_rc[i] = cplat_ipc_call(&endpoints[i], kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                    nullptr, span_ms(10000), nullptr);
        responses[i].assign(response, response_len);
    }

    // Assert
    EXPECT_EQ(CPLAT_OK, start_rc[0]);  // [確認_正常系] - 1 つ目のサーバーを起動できること。
    EXPECT_EQ(CPLAT_OK, start_rc[1]);  // [確認_正常系] - インスタンス名だけが異なるサーバーを、同時に起動できること。
    EXPECT_EQ(CPLAT_OK, call_rc[0]);   // [確認_正常系] - one の宛先への要求が成功すること。
    EXPECT_EQ("first", responses[0]);  // [確認_正常系] - one の宛先から、1 つ目のサーバーの応答を受け取ること。
    EXPECT_EQ(CPLAT_OK, call_rc[1]);   // [確認_正常系] - two の宛先への要求が成功すること。
    EXPECT_EQ("second", responses[1]); // [確認_正常系] - two の宛先から、2 つ目のサーバーの応答を受け取ること。

    // Cleanup
    cplat_ipc_server_dispose(servers[1]);
    cplat_ipc_server_dispose(servers[0]);
}

// 名前の境目だけが異なる宛先への接続が、動いているサーバーへ届かず失敗することを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-014; uuid=1ac7bf65-3e4d-4418-8773-c1687a07281e
TEST_F(ipcIntegrationBackendTest, NamesSplitAtDifferentPositionDoNotReachServer)
{
    // Arrange
    cplat_ipc_endpoint server_ep = make_endpoint("c");
    server_ep.instance_name = "a-b"; // [状態] - インスタンス名 a-b、宛先名 c のサーバーだけを動かす。
    cplat_ipc_endpoint other_ep = make_endpoint("b-c");
    other_ep.instance_name = "a"; // [状態] - つなぐと同じ文字列になる、インスタンス名 a、宛先名 b-c の宛先を用意する。
    cplat_ipc_server *server = nullptr;
    char response[8] = {};
    size_t response_len = 0U;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&server_ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    // Act
    // [手順] - サーバーと同じ宛先へ要求を送る。
    const int server_rc = cplat_ipc_call(&server_ep, kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                         nullptr, span_ms(10000), nullptr);

    // [手順] - 名前の境目だけが異なる宛先へ要求を送る。
    const int other_rc = cplat_ipc_call(&other_ep, kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                        nullptr, span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, server_rc); // [確認_正常系] - サーバーと同じ宛先への要求が成功すること。

    // [確認_異常系] - 境目だけが異なる宛先への要求が、サーバーの不在として CPLAT_ERR_NOT_FOUND を返すこと。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, other_rc);

    // Cleanup
    cplat_ipc_server_dispose(server);
}

#if defined(PLATFORM_WINDOWS)
// custom_dir の区切り文字だけが異なるサーバーとクライアントが、同じ宛先で通信できることを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcIntegrationBackendTest, CustomDirSeparatorsReachSameServer)
{
    // Arrange
    std::string backslash_dir = base_dir_;
    std::string slash_dir = base_dir_;
    std::replace(backslash_dir.begin(), backslash_dir.end(), '/', '\\');
    std::replace(slash_dir.begin(), slash_dir.end(), '\\', '/');
    ASSERT_NE(backslash_dir, slash_dir); // [状態確認] - 2 つのパスの表記が異なること。
    cplat_ipc_endpoint server_ep = make_endpoint("sep");
    server_ep.custom_dir = backslash_dir.c_str(); // [状態] - サーバーは、'\\' で区切ったパスを使う。
    cplat_ipc_endpoint client_ep = make_endpoint("sep");
    client_ep.custom_dir = slash_dir.c_str(); // [状態] - クライアントは、'/' で区切ったパスを使う。
    cplat_ipc_server *server = nullptr;
    cplat_ipc_server *second = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&server_ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    // [状態確認] - '/' で区切ったパスのサーバーを生成できること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&client_ep, nullptr, &second, nullptr));

    // Act
    char response[8] = {};
    size_t response_len = 0U;
    const int call_rc = cplat_ipc_call(&client_ep, kMethodEcho, "x", 1U, response, sizeof(response), &response_len,
                                       nullptr, span_ms(10000), nullptr);
    const int second_rc = cplat_ipc_server_start(second, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, call_rc);         // [確認_正常系] - 区切り文字が異なるクライアントが、要求できること。
    EXPECT_EQ('x', response[0]);          // [確認_正常系] - 応答を受け取ること。
    EXPECT_EQ(CPLAT_ERR_BUSY, second_rc); // [確認_異常系] - 区切り文字が異なるサーバーを、二重起動として拒否すること。

    cplat_ipc_server_dispose(second);
    cplat_ipc_server_dispose(server);
}
#endif

} // namespace
