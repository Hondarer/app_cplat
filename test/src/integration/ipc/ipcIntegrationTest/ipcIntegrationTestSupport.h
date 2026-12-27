#ifndef IPC_INTEGRATION_TEST_SUPPORT_H
#define IPC_INTEGRATION_TEST_SUPPORT_H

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
#include <cstring>
#include <thread>

// 複数のスイートが 1 つの実体を共有する通し番号。定義は ipcIntegrationTest.cc に置く。
extern std::atomic<uint32_t> g_seq;

namespace
{

constexpr uint32_t kMethodEcho = 0x1001U;

inline cplat_timespan span_ms(int64_t milliseconds)
{
    cplat_timespan value{};
    EXPECT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(milliseconds, &value));
    return value;
}

inline int echo_handler(uint32_t method_id, const cplat_account_id *peer_user, const void *request_data,
                        size_t request_size, void *response_buffer, size_t response_size, size_t *response_size_out,
                        void *user_context)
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

inline int64_t elapsed_ms_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

} // namespace

#endif /* IPC_INTEGRATION_TEST_SUPPORT_H */
