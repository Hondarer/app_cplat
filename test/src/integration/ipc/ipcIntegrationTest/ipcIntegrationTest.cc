#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/sync/sync.h>
#include <cplat/ipc/ipc.h>
#include <cplat_ipc/ipc_transport.h>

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

#include "ipcIntegrationTestSupport.h"

std::atomic<uint32_t> g_seq{1U};

namespace
{

// 空間スコープ、バックエンド非対応、およびアドレス長の上限を確認する。
// cplat-req: id=CPLAT-IPC-CONS-002; uuid=08b7ed11-7030-4e96-ace2-d58e1e66da12
TEST(ipcIntegrationTest, ScopeAndAddressLimit)
{
    // Arrange & Act & Assert (SYSTEM スコープは未サポート)
    cplat_ipc_endpoint sys_ep{};
    sys_ep.scope = CPLAT_IPC_SCOPE_SYSTEM;
    sys_ep.backend = CPLAT_IPC_BACKEND_DEFAULT;
    sys_ep.target_name = "parent";
    // [確認_異常系] - CPLAT_IPC_SCOPE_SYSTEM が CPLAT_ERR_UNSUPPORTED を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED,
              cplat_ipc_call(&sys_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));

#if defined(PLATFORM_LINUX)
    // Linux での NAMED_PIPE は未サポート
    cplat_ipc_endpoint pipe_ep{};
    pipe_ep.scope = CPLAT_IPC_SCOPE_USER;
    pipe_ep.backend = CPLAT_IPC_BACKEND_NAMED_PIPE;
    pipe_ep.target_name = "parent";
    // [確認_異常系] - Linux で CPLAT_IPC_BACKEND_NAMED_PIPE が CPLAT_ERR_UNSUPPORTED を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED,
              cplat_ipc_call(&pipe_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));

    // 抽象名前空間の名前 (cplat-ipc-u<euid>-cplat-ipc-<instance>-<target>) が 107 バイトを超える場合は INVALID_ARGUMENT
    const std::string long_instance(100U, 'a');
    cplat_ipc_endpoint long_ep{};
    long_ep.scope = CPLAT_IPC_SCOPE_USER;
    long_ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
    long_ep.namespace_name = "cplat-ipc";
    long_ep.instance_name = long_instance.c_str();
    long_ep.target_name = "target";
    // [確認_異常系] - 抽象名前空間の名前が 107 バイトを超える場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_ipc_call(&long_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));

    // 上限ちょうどの長さの名前は受け付ける (サーバーが存在しないため CPLAT_ERR_NOT_FOUND になる)
    const std::string prefix = "cplat-ipc-u" + std::to_string(geteuid()) + "-cplat-ipc-";
    const size_t fixed_len = prefix.size() + std::string("-target").size();
    ASSERT_LT(fixed_len, 107U); // [状態確認] - fixed_len が 107 より小さいこと。
    const std::string exact_instance(107U - fixed_len, 'b');
    long_ep.instance_name = exact_instance.c_str();
    // [確認_異常系] - 107 バイトちょうどの名前が解決され、接続先不在で CPLAT_ERR_NOT_FOUND になること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              cplat_ipc_call(&long_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));
#else
    // Windows の AF_UNIX は、解決後のパスが UNIX_PATH_MAX (108 バイト) を超えると引数不正になる。
    std::string long_dir(100U, 'a');
    cplat_ipc_endpoint long_ep{};
    long_ep.scope = CPLAT_IPC_SCOPE_CUSTOM;
    long_ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
    long_ep.namespace_name = "cplat-ipc";
    long_ep.instance_name = "inst";
    long_ep.target_name = "target";
    long_ep.custom_dir = long_dir.c_str();
    // [確認_異常系] - AF_UNIX のパス長上限超過時に、Linux と同じ CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_ipc_call(&long_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));
#endif
}

#if defined(PLATFORM_LINUX)
// 抽象名前空間の名前の解決が、107 バイトの名前を受け付け、108 バイトの名前を CPLAT_ERR_INVALID_ARGUMENT で拒否することを確認する。
TEST(ipcIntegrationTest, AbstractNameLengthBoundaryIsCheckedByResolve)
{
    // Arrange
    cplat_ipc_endpoint ep{};
    ep.scope = CPLAT_IPC_SCOPE_USER;
    ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
    ep.instance_name = "b";
    ep.target_name = "target";
    cplat_ipc_internal_resolved_endpoint resolved{};

    // [状態確認] - 1 バイトのインスタンス名の名前が解決されること。
    ASSERT_EQ(CPLAT_OK, cplat_ipc_internal_endpoint_resolve(&ep, &resolved, nullptr));
    const size_t base_len = std::strlen(resolved.address);
    ASSERT_LT(base_len, 107U); // [状態確認] - 1 バイトのインスタンス名の名前が 107 バイトより短いこと。

    // [手順] - インスタンス名を延ばし、名前の長さを 107 バイトと 108 バイトにする。
    const std::string exact_instance(107U - base_len + 1U, 'b');
    const std::string over_instance(108U - base_len + 1U, 'b');

    // Act
    ep.instance_name = exact_instance.c_str();
    cplat_ipc_internal_resolved_endpoint exact_resolved{};
    const int exact_rc = cplat_ipc_internal_endpoint_resolve(&ep, &exact_resolved, nullptr);
    ep.instance_name = over_instance.c_str();
    cplat_ipc_internal_resolved_endpoint over_resolved{};
    const int over_rc = cplat_ipc_internal_endpoint_resolve(&ep, &over_resolved, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, exact_rc);                        // [確認_正常系] - 107 バイトの名前を受け付けること。
    EXPECT_EQ(107U, std::strlen(exact_resolved.address)); // [確認_正常系] - 解決した名前が 107 バイトであること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_rc);       // [確認_異常系] - 108 バイトの名前を拒否すること。
    EXPECT_EQ('\0', over_resolved.address[0]);            // [確認_異常系] - 拒否した場合は、名前を空にすること。
}
#endif

} // namespace
