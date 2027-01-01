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

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <string>
#include <thread>
#include <vector>

#if defined(PLATFORM_LINUX)
    #include <sys/socket.h>
    #include <sys/un.h>
    #include <unistd.h>
#endif

#include "../../../libcplat_ipcTest/cplat_ipc_test_endpoint_name.h"
#include "ipcIntegrationTestSupport.h"

namespace
{

#if defined(PLATFORM_LINUX)

// CUSTOM スコープの抽象名前空間の名前 (cplat-ipc-c-<custom_dir の FNV-1a 64 ビット>.<ns>.<inst>.<target>) を計算する。
std::string custom_abstract_name(const std::string &custom_dir, const char *target)
{
    uint64_t hash = 14695981039346656037ULL;

    for (char ch : custom_dir)
    {
        hash ^= static_cast<uint64_t>(static_cast<unsigned char>(ch));
        hash *= 1099511628211ULL;
    }

    char hash_text[17];
    std::snprintf(hash_text, sizeof(hash_text), "%016llx", static_cast<unsigned long long>(hash));

    return join_endpoint_name({std::string("cplat-ipc-c-") + hash_text, "cplat-ipc", "default", target});
}

// 抽象名前空間の名前へ、トランスポートを通さずに接続する。
int raw_connect_abstract(const std::string &name)
{
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0)
    {
        return -1;
    }

    struct sockaddr_un addr{};
    addr.sun_family = AF_UNIX;
    std::memcpy(&addr.sun_path[1], name.data(), name.size());
    const socklen_t len = static_cast<socklen_t>(offsetof(struct sockaddr_un, sun_path) + 1U + name.size());
    if (connect(fd, reinterpret_cast<struct sockaddr *>(&addr), len) != 0)
    {
        close(fd);
        return -1;
    }

    return fd;
}

class ipcIntegrationLinuxRawTest : public ::testing::Test
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        base_dir_ = (std::filesystem::temp_directory_path() /
                     ("cplat_ipc_raw_" + std::to_string(cplat_process_get_pid()) + "_" + std::to_string(id)))
                        .string();
    }

    cplat_ipc_endpoint make_endpoint(const char *target) const
    {
        cplat_ipc_endpoint ep{};
        ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
        ep.namespace_name = "cplat-ipc";
        ep.target_name = target;
        ep.custom_dir = base_dir_.c_str();

        return ep;
    }

    std::string base_dir_;
};

// 受信途中で止まった接続がワーカーの数だけあっても、他の要求を処理できることを確認する。
// cplat-req: id=CPLAT-IPC-QUAL-001; uuid=ead509e1-4062-4908-a79d-061a2abde610
TEST_F(ipcIntegrationLinuxRawTest, StalledPartialFramesDoNotStarveWorkers)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("stall");
    cplat_ipc_server_options opts{};
    opts.worker_count = 2U;
    opts.max_connections = 16U;
    opts.io_timeout.control = CPLAT_TIMESPAN_CONTROL_VALUE;
    opts.io_timeout.value = span_ms(60000); // [状態] - 受信途中の接続を閉じる期限を、要求の期限より長い 60 秒にする。
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &opts, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    std::vector<int> stalled;
    const uint8_t partial[3] = {0x43U, 0x50U, 0x49U};

    for (int i = 0; i < 4; ++i)
    {
        const int fd = raw_connect_abstract(custom_abstract_name(base_dir_, "stall"));
        ASSERT_GE(fd, 0); // [状態確認] - 生のソケットで接続できること。

        // [状態確認] - ヘッダーの先頭 3 バイトだけを送って止めること。
        ASSERT_EQ(3, static_cast<int>(send(fd, partial, sizeof(partial), MSG_NOSIGNAL)));
        stalled.push_back(fd);
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100)); // [手順] - サーバーが部分受信を処理するまで待機する。

    // Act
    char buf[16] = {};
    size_t out_len = 0U;
    const int rc =
        cplat_ipc_call(&ep, kMethodEcho, "alive", 5U, buf, sizeof(buf), &out_len, nullptr, span_ms(10000), nullptr);

    // Assert
    // [確認_正常系] - 受信途中の接続が 60 秒の期限まで残っていても、要求が 10 秒の期限の内に成功すること。
    EXPECT_EQ(CPLAT_OK, rc);
    EXPECT_EQ(std::string("alive"), std::string(buf, out_len)); // [確認_正常系] - 応答内容が一致すること。

    for (int fd : stalled)
    {
        close(fd);
    }

    cplat_ipc_server_dispose(server);
}

// 版だけが異なる要求に、サーバーが自身の版で版の不一致の応答を 1 つ返してから閉じることを確認する。
// cplat-req: id=CPLAT-IPC-CONS-001; uuid=655b545e-e07c-44e0-836f-e3e08a47cded
TEST_F(ipcIntegrationLinuxRawTest, VersionMismatchIsReportedThenClosed)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("ver");
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));
    const int fd = raw_connect_abstract(custom_abstract_name(base_dir_, "ver"));
    ASSERT_GE(fd, 0); // [状態確認] - 生のソケットで接続できること。

    // 版 1 (24 バイト) の要求ヘッダー: magic "CPIC"、version 1、flags 要求。
    const uint8_t v1_header[24] = {0x43U, 0x50U, 0x49U, 0x43U, 0x00U, 0x01U, 0x00U, 0x01U};

    // Act
    // [手順] - 版 1 の要求ヘッダーを送る。
    // [状態確認] - send() の戻り値が 24 であること。
    ASSERT_EQ(24, static_cast<int>(send(fd, v1_header, sizeof(v1_header), MSG_NOSIGNAL)));
    uint8_t resp[32] = {};
    size_t got = 0U;
    while (got < sizeof(resp))
    {
        const ssize_t n = recv(fd, resp + got, sizeof(resp) - got, 0);
        if (n <= 0)
        {
            break;
        }

        got += static_cast<size_t>(n);
    }

    uint8_t extra = 0U;
    const ssize_t after = recv(fd, &extra, 1U, 0);

    // Assert
    ASSERT_EQ(32U, got);       // [確認_異常系] - 版 2 の応答ヘッダー (32 バイト) を 1 つ受け取ること。
    EXPECT_EQ(0x00U, resp[4]); // [確認_異常系] - 応答の版の上位バイトが 0 であること。
    EXPECT_EQ(0x02U, resp[5]); // [確認_異常系] - 応答の版が、サーバー自身の版 (2) であること。
    EXPECT_EQ(0x06U, resp[7]); // [確認_異常系] - 応答のフラグが、応答と IPC 層の判定であること。
    const int32_t status =
        static_cast<int32_t>((static_cast<uint32_t>(resp[20]) << 24U) | (static_cast<uint32_t>(resp[21]) << 16U) |
                             (static_cast<uint32_t>(resp[22]) << 8U) | static_cast<uint32_t>(resp[23]));

    // [確認_異常系] - 結果コードが CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, status);
    EXPECT_EQ(0, static_cast<int>(after)); // [確認_異常系] - 応答の後に、サーバーが接続を閉じること。

    close(fd);
    cplat_ipc_server_dispose(server);
}

// Linux では、サーバーを起動してもディレクトリとファイルを作らないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-004; uuid=6b5b5c68-67d0-4361-a2ec-25856338ec7f
TEST_F(ipcIntegrationLinuxRawTest, ServerCreatesNoFilesOnLinux)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("nofile");
    std::error_code ec;
    std::filesystem::remove_all(base_dir_, ec);
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // Act
    const int start_rc = cplat_ipc_server_start(server, nullptr);
    const int call_rc =
        cplat_ipc_call(&ep, kMethodEcho, "x", 1U, nullptr, 0U, nullptr, nullptr, span_ms(10000), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, start_rc); // [確認_正常系] - 存在しない custom_dir でもサーバーが起動すること。

    // [確認_正常系] - 抽象名前空間のアドレスで接続し、応答を受け取ること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, call_rc);
    EXPECT_FALSE(std::filesystem::exists(base_dir_)); // [確認_正常系] - custom_dir のディレクトリを作らないこと。

    cplat_ipc_server_dispose(server);
}

#endif // PLATFORM_LINUX

} // namespace
