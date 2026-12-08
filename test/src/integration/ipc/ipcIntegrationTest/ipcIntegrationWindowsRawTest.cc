#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    /* winsock2.h を windows.h より先に取り込み、winsock.h との衝突を防ぐ。 */
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <winsock2.h>
    #include <afunix.h>
    #include <windows.h>
#endif

#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_transport.h>

#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <testfw.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <string>

#include "ipcIntegrationTestSupport.h"

namespace
{

#if defined(PLATFORM_WINDOWS)

// 生の送受信の待ち時間 [ms]。サーバーが応答しない場合に、テストが止まらないようにする。
constexpr DWORD kRawIoTimeoutMs = 2000U;

// 生の接続で送受信した結果。
struct RawExchange
{
    bool connected = false;
    size_t sent = 0U;
    size_t received = 0U;
};

// Unix ドメイン ソケットのパスへ、トランスポートを通さずに接続し、要求を送って、応答を受け取る。
RawExchange exchange_af_unix(const char *path, const uint8_t *request, size_t request_size, uint8_t *response,
                             size_t response_capacity)
{
    RawExchange result;
    WSADATA wsa_data;

    if (WSAStartup(MAKEWORD(2, 2), &wsa_data) != 0)
    {
        return result;
    }

    SOCKET sock = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock != INVALID_SOCKET)
    {
        SOCKADDR_UN addr{};
        addr.sun_family = AF_UNIX;
        const size_t path_len = std::strlen(path);
        const DWORD timeout_ms = kRawIoTimeoutMs;
        (void)setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&timeout_ms),
                         static_cast<int>(sizeof(timeout_ms)));

        if (path_len < sizeof(addr.sun_path))
        {
            std::memcpy(addr.sun_path, path, path_len + 1U);
        }

        if ((addr.sun_path[0] != '\0') &&
            (connect(sock, reinterpret_cast<const sockaddr *>(&addr), static_cast<int>(sizeof(addr))) == 0))
        {
            result.connected = true;
            const int sent = send(sock, reinterpret_cast<const char *>(request), static_cast<int>(request_size), 0);
            result.sent = (sent > 0) ? static_cast<size_t>(sent) : 0U;

            while (result.received < response_capacity)
            {
                const int n = recv(sock, reinterpret_cast<char *>(response) + result.received,
                                   static_cast<int>(response_capacity - result.received), 0);
                if (n <= 0)
                {
                    break;
                }

                result.received += static_cast<size_t>(n);
            }
        }

        closesocket(sock);
    }

    WSACleanup();

    return result;
}

// 重ね合わせの読み込みまたは書き込みを 1 回行い、待ち時間まで完了を待つ。転送したバイト数を返す。
DWORD pipe_io(HANDLE pipe, bool is_write, void *buf, DWORD len)
{
    OVERLAPPED ov{};
    DWORD transferred = 0U;

    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (ov.hEvent == nullptr)
    {
        return 0U;
    }

    const BOOL ok =
        is_write ? WriteFile(pipe, buf, len, &transferred, &ov) : ReadFile(pipe, buf, len, &transferred, &ov);
    if ((!ok) && (GetLastError() == ERROR_IO_PENDING))
    {
        if (WaitForSingleObject(ov.hEvent, kRawIoTimeoutMs) != WAIT_OBJECT_0)
        {
            (void)CancelIoEx(pipe, &ov);
        }

        if (!GetOverlappedResult(pipe, &ov, &transferred, TRUE))
        {
            transferred = 0U;
        }
    }
    else if (!ok)
    {
        transferred = 0U;
    }

    CloseHandle(ov.hEvent);

    return transferred;
}

// 名前付きパイプの名前へ、トランスポートを通さずに接続し、要求を送って、応答を受け取る。
RawExchange exchange_named_pipe(const char *name, const uint8_t *request, size_t request_size, uint8_t *response,
                                size_t response_capacity)
{
    RawExchange result;
    HANDLE pipe =
        CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0U, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);

    if ((pipe == INVALID_HANDLE_VALUE) && (GetLastError() == ERROR_PIPE_BUSY) && WaitNamedPipeA(name, kRawIoTimeoutMs))
    {
        pipe =
            CreateFileA(name, GENERIC_READ | GENERIC_WRITE, 0U, nullptr, OPEN_EXISTING, FILE_FLAG_OVERLAPPED, nullptr);
    }

    if (pipe == INVALID_HANDLE_VALUE)
    {
        return result;
    }

    result.connected = true;
    result.sent = pipe_io(pipe, true, const_cast<uint8_t *>(request), static_cast<DWORD>(request_size));

    while (result.received < response_capacity)
    {
        const DWORD n =
            pipe_io(pipe, false, response + result.received, static_cast<DWORD>(response_capacity - result.received));
        if (n == 0U)
        {
            break;
        }

        result.received += static_cast<size_t>(n);
    }

    CloseHandle(pipe);

    return result;
}

class ipcIntegrationWindowsRawTest : public ::testing::TestWithParam<cplat_ipc_backend>
{
  protected:
    void SetUp() override
    {
        const uint32_t id = g_seq.fetch_add(1U);
        const std::filesystem::path base =
            std::filesystem::temp_directory_path() /
            ("cplat_ipc_wraw_" + std::to_string(cplat_process_get_pid()) + "_" + std::to_string(id));
        std::error_code ec;
        std::filesystem::create_directories(base, ec);
        base_dir_ = base.string();
        instance_ = "w" + std::to_string(id);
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
        ep.backend = GetParam();
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = target;
        ep.custom_dir = base_dir_.c_str();

        return ep;
    }

    std::string base_dir_;
    std::string instance_;
};

// 版の異なる要求の全体を送ったクライアントが、サーバー自身の版の版の不一致の応答を受け取ることを確認する。
// cplat-req: id=CPLAT-IPC-CONS-001; uuid=655b545e-e07c-44e0-836f-e3e08a47cded
TEST_P(ipcIntegrationWindowsRawTest, VersionMismatchIsReported)
{
    // Arrange
    const cplat_ipc_endpoint ep = make_endpoint("ver");
    cplat_ipc_internal_resolved_endpoint resolved{};

    // [状態確認] - cplat_ipc_internal_endpoint_resolve() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
    cplat_ipc_server *server = nullptr;

    // [状態確認] - cplat_ipc_server_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, nullptr, &server, nullptr));

    // [状態確認] - cplat_ipc_server_register_handler() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, echo_handler, nullptr));

    // [状態確認] - cplat_ipc_server_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr));

    // 版 1 (24 バイト) の要求ヘッダー: magic "CPIC"、version 1、flags 要求。
    const uint8_t v1_header[24] = {0x43U, 0x50U, 0x49U, 0x43U, 0x00U, 0x01U, 0x00U, 0x01U};

    // Act
    uint8_t resp[32] = {};

    // [手順] - トランスポートを通さずに接続し、版 1 の要求ヘッダーの全体を送って、応答を受け取る。
    const RawExchange exchange =
        (GetParam() == CPLAT_IPC_BACKEND_NAMED_PIPE)
            ? exchange_named_pipe(resolved.address, v1_header, sizeof(v1_header), resp, sizeof(resp))
            : exchange_af_unix(resolved.address, v1_header, sizeof(v1_header), resp, sizeof(resp));

    // Assert
    ASSERT_TRUE(exchange.connected);   // [確認_異常系] - 生の接続で接続できること。
    ASSERT_EQ(24U, exchange.sent);     // [確認_異常系] - 版 1 の要求ヘッダーの全体 (24 バイト) を送れること。
    ASSERT_EQ(32U, exchange.received); // [確認_異常系] - 版 2 の応答ヘッダー (32 バイト) を 1 つ受け取ること。
    EXPECT_EQ(0x00U, resp[4]);         // [確認_異常系] - 応答の版の上位バイトが 0 であること。
    EXPECT_EQ(0x02U, resp[5]);         // [確認_異常系] - 応答の版が、サーバー自身の版 (2) であること。
    EXPECT_EQ(0x06U, resp[7]);         // [確認_異常系] - 応答のフラグが、応答と IPC 層の判定であること。
    const int32_t status =
        static_cast<int32_t>((static_cast<uint32_t>(resp[20]) << 24U) | (static_cast<uint32_t>(resp[21]) << 16U) |
                             (static_cast<uint32_t>(resp[22]) << 8U) | static_cast<uint32_t>(resp[23]));

    // [確認_異常系] - 結果コードが CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, status);

    cplat_ipc_server_dispose(server);
}

INSTANTIATE_TEST_SUITE_P(Backends, ipcIntegrationWindowsRawTest,
                         ::testing::Values(CPLAT_IPC_BACKEND_AF_UNIX, CPLAT_IPC_BACKEND_NAMED_PIPE));

#endif // PLATFORM_WINDOWS

} // namespace
