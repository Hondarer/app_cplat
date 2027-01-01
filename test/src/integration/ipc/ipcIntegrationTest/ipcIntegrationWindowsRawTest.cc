#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #include <windows.h>
#endif

#include <cplat/account/account.h>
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
constexpr DWORD kRawIoTimeoutMs = 10000U;

// 生の接続で送受信した結果。
struct RawExchange
{
    bool connected = false;
    size_t sent = 0U;
    size_t received = 0U;
};

// 重ね合わせの読み込みまたは書き込みを 1 回行い、待ち時間まで完了を待つ。転送したバイト数を返す。
DWORD pipe_io(HANDLE pipe, bool is_write, void *buf, DWORD size)
{
    OVERLAPPED ov{};
    DWORD transferred = 0U;

    ov.hEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (ov.hEvent == nullptr)
    {
        return 0U;
    }

    const BOOL ok =
        is_write ? WriteFile(pipe, buf, size, &transferred, &ov) : ReadFile(pipe, buf, size, &transferred, &ov);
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
                                size_t response_size)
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

    while (result.received < response_size)
    {
        const DWORD n =
            pipe_io(pipe, false, response + result.received, static_cast<DWORD>(response_size - result.received));
        if (n == 0U)
        {
            break;
        }

        result.received += static_cast<size_t>(n);
    }

    CloseHandle(pipe);

    return result;
}

class ipcIntegrationWindowsRawTest : public ::testing::Test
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
        ep.namespace_name = "cplat-ipc";
        ep.instance_name = instance_.c_str();
        ep.target_name = target;
        ep.custom_dir = base_dir_.c_str();

        return ep;
    }

    std::string base_dir_;
    std::string instance_;
};

// 名前付きパイプへ版の異なる要求の全体を送ったクライアントが、サーバー自身の版の版の不一致の応答を受け取ることを確認する。
// cplat-req: id=CPLAT-IPC-CONS-001; uuid=655b545e-e07c-44e0-836f-e3e08a47cded
TEST_F(ipcIntegrationWindowsRawTest, VersionMismatchIsReported)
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
        exchange_named_pipe(resolved.address, v1_header, sizeof(v1_header), resp, sizeof(resp));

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

// 要求を送ったユーザーの識別子を、応答として返す。
int whoami_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data, size_t request_size,
                   void *response_buffer, size_t response_size, size_t *response_size_out, void *user_context)
{
    (void)method_id;
    (void)request_data;
    (void)request_size;
    (void)user_context;

    if (response_size < sizeof(*peer_user))
    {
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    std::memcpy(response_buffer, peer_user, sizeof(*peer_user));
    *response_size_out = sizeof(*peer_user);

    return CPLAT_OK;
}

// 共通サービス空間で、サーバーのユーザーを指定した通信が成功し、指定と異なるサーバーには要求を送らないことを確認する。
// cplat-req: id=CPLAT-IPC-FUNC-011; uuid=aee9c254-650f-431c-9aa9-fe205460fe53
// cplat-req: id=CPLAT-IPC-FUNC-012; uuid=4b39c31c-4bfa-4576-be41-219b48316923
// cplat-req: id=CPLAT-IPC-FUNC-013; uuid=5b0b03c6-b0c5-480b-81cf-2847ce232849
TEST_F(ipcIntegrationWindowsRawTest, SystemScopeCommunicatesWithSpecifiedServerUser)
{
    // Arrange
    const std::string target = "system-" + std::to_string(cplat_process_get_pid());
    cplat_account_id self{};

    // [状態確認] - 自身のユーザーを取得できること。
    ASSERT_EQ(CPLAT_OK,
              cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &self, nullptr));
    cplat_ipc_endpoint ep{};
    ep.scope = CPLAT_IPC_SCOPE_SYSTEM;
    ep.server_user = self; // [状態] - サーバーのユーザーに、自身を指定する。
    ep.instance_name = instance_.c_str();
    ep.target_name = target.c_str();
    cplat_ipc_endpoint other_ep = ep;

    // [状態] - 2 つ目の宛先には、識別子の最後のバイトだけが自身と異なるユーザーを指定する。
    other_ep.server_user.value[other_ep.server_user.size - 1U] ^= 1U;
    cplat_ipc_server_options options{};
    options.access_policy.mode = CPLAT_IPC_ACCESS_AUTHENTICATED_USERS;
    cplat_ipc_server *server = nullptr;

    // [状態確認] - サーバー生成が成功すること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_create(&ep, &options, &server, nullptr));

    // [状態確認] - ハンドラーを登録できること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_register_handler(server, kMethodEcho, whoami_handler, nullptr));
    ASSERT_EQ(CPLAT_OK, cplat_ipc_server_start(server, nullptr)); // [状態確認] - サーバー起動が成功すること。

    // Act
    cplat_account_id peer{};
    size_t response_len = 0U;
    int status = CPLAT_ERR_UNKNOWN;
    const int rc = cplat_ipc_call(&ep, kMethodEcho, nullptr, 0U, &peer, sizeof(peer), &response_len, &status,
                                  span_ms(10000), nullptr);
    const int other_rc =
        cplat_ipc_call(&other_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(10000), nullptr);
    cplat_ipc_server_dispose(server); // [手順] - サーバーを停止して破棄する。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);               // [確認_正常系] - 指定したユーザーのサーバーと通信できること。
    EXPECT_EQ(CPLAT_OK, status);           // [確認_正常系] - 処理側の結果が CPLAT_OK であること。
    EXPECT_EQ(sizeof(peer), response_len); // [確認_正常系] - ユーザーの識別子を受け取ること。

    // [確認_正常系] - 処理側が、自身を、要求を送ったユーザーとして受け取ること。
    EXPECT_NE(0, cplat_account_id_equals(&self, &peer));
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_rc); // [確認_異常系] - 指定と異なるユーザーのサーバーを拒否すること。
}

#endif // PLATFORM_WINDOWS

} // namespace
