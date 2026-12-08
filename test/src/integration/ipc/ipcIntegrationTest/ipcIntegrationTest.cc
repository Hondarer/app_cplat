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

#include "ipcIntegrationTestSupport.h"

std::atomic<uint32_t> g_seq{1U};

namespace
{

// 空間スコープ、バックエンド非対応、およびアドレス長の上限を確認する。
// pos-req: id=POS-IPC-CONS-002; uuid=20f267ed-2fb6-48da-9dec-880b095654ae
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

    // 抽象名前空間の名前 (pos-u<euid>-pos-<instance>-<target>) が 107 バイトを超える場合は INVALID_ARGUMENT
    const std::string long_instance(100U, 'a');
    cplat_ipc_endpoint long_ep{};
    long_ep.scope = CPLAT_IPC_SCOPE_USER;
    long_ep.backend = CPLAT_IPC_BACKEND_AF_UNIX;
    long_ep.namespace_name = "pos";
    long_ep.instance_name = long_instance.c_str();
    long_ep.target_name = "target";
    // [確認_異常系] - 抽象名前空間の名前が 107 バイトを超える場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_ipc_call(&long_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));

    // 上限ちょうどの長さの名前は受け付ける (サーバーが存在しないため CPLAT_ERR_NOT_FOUND になる)
    const std::string prefix = "pos-u" + std::to_string(geteuid()) + "-pos-";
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
    long_ep.namespace_name = "pos";
    long_ep.instance_name = "inst";
    long_ep.target_name = "target";
    long_ep.custom_dir = long_dir.c_str();
    // [確認_異常系] - AF_UNIX のパス長上限超過時に、Linux と同じ CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              cplat_ipc_call(&long_ep, kMethodEcho, nullptr, 0U, nullptr, 0U, nullptr, nullptr, span_ms(100), nullptr));
#endif
}

} // namespace
