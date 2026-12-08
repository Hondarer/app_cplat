#ifndef MOCK_CPLAT_IPC_H
#define MOCK_CPLAT_IPC_H

#include <cplat/base/platform.h>
#include <testfw.h>
#include <stddef.h>
#include <stdint.h>

#if defined(COMPILER_MSVC)
    #define MOCK_CPLAT_IPC_LINK_IMPL(func) __pragma(comment(linker, "/INCLUDE:_mock_impl_" #func))

// mock_cplat_ipc の弱リンク実装 (MOCK_WEAK_IMPL) は、参照側の翻訳単位が存在しない場合に
// MSVC がオブジェクトをリンクへ取り込まず、cplat_ipc_* が未解決になることがある。
// MOCK_CPLAT_IPC_LINK_IMPL(func) は /INCLUDE:_mock_impl_<func> をリンカーへ渡し、
// 実体を明示的に含める。列挙順は公開 API 表 (libcplat_ipcTest/exportTest の exportTest.cc の
// CPLAT_IPC_EXPORT_TABLE) に合わせる。

// cplat/ipc/ipc.h
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_call)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_client_open)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_client_call)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_client_close)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_server_create)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_server_register_handler)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_server_start)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_server_stop)
MOCK_CPLAT_IPC_LINK_IMPL(cplat_ipc_server_dispose)

#endif /* COMPILER_MSVC */

#include <cplat/ipc/ipc.h>

inline constexpr char kLibCplatIpcName[] = "libcplat_ipc" TESTFW_SHARED_LIBRARY_EXTENSION;

// cplat/ipc/ipc.h
extern int delegate_real_cplat_ipc_call(const cplat_ipc_endpoint *endpoint, uint32_t method_id,
                                        const void *request_data, size_t request_size, void *response_buffer,
                                        size_t response_capacity, size_t *response_size_out, int *status_out,
                                        cplat_timespan timeout, cplat_error *detail_out);
extern int delegate_real_cplat_ipc_client_open(const cplat_ipc_endpoint *endpoint, cplat_timespan timeout,
                                               cplat_ipc_client **client_out, cplat_error *detail_out);
extern int delegate_real_cplat_ipc_client_call(cplat_ipc_client *client, uint32_t method_id, const void *request_data,
                                               size_t request_size, void *response_buffer, size_t response_capacity,
                                               size_t *response_size_out, int *status_out, cplat_timespan timeout,
                                               cplat_error *detail_out);
extern void delegate_real_cplat_ipc_client_close(cplat_ipc_client *client);
extern int delegate_real_cplat_ipc_server_create(const cplat_ipc_endpoint *endpoint,
                                                 const cplat_ipc_server_options *options, cplat_ipc_server **server_out,
                                                 cplat_error *detail_out);
extern int delegate_real_cplat_ipc_server_register_handler(cplat_ipc_server *server, uint32_t method_id,
                                                           cplat_ipc_handler_fn handler, void *user_context);
extern int delegate_real_cplat_ipc_server_start(cplat_ipc_server *server, cplat_error *detail_out);
extern int delegate_real_cplat_ipc_server_stop(cplat_ipc_server *server, cplat_timespan timeout,
                                               cplat_error *detail_out);
extern void delegate_real_cplat_ipc_server_dispose(cplat_ipc_server *server);

class Mock_cplat_ipc
{
  public:
    // cplat/ipc/ipc.h
    MOCK_METHOD(int, cplat_ipc_call,
                (const cplat_ipc_endpoint *, uint32_t, const void *, size_t, void *, size_t, size_t *, int *,
                 cplat_timespan, cplat_error *));
    MOCK_METHOD(int, cplat_ipc_client_open,
                (const cplat_ipc_endpoint *, cplat_timespan, cplat_ipc_client **, cplat_error *));
    MOCK_METHOD(int, cplat_ipc_client_call,
                (cplat_ipc_client *, uint32_t, const void *, size_t, void *, size_t, size_t *, int *, cplat_timespan,
                 cplat_error *));
    MOCK_METHOD(void, cplat_ipc_client_close, (cplat_ipc_client *));
    MOCK_METHOD(int, cplat_ipc_server_create,
                (const cplat_ipc_endpoint *, const cplat_ipc_server_options *, cplat_ipc_server **, cplat_error *));
    MOCK_METHOD(int, cplat_ipc_server_register_handler, (cplat_ipc_server *, uint32_t, cplat_ipc_handler_fn, void *));
    MOCK_METHOD(int, cplat_ipc_server_start, (cplat_ipc_server *, cplat_error *));
    MOCK_METHOD(int, cplat_ipc_server_stop, (cplat_ipc_server *, cplat_timespan, cplat_error *));
    MOCK_METHOD(void, cplat_ipc_server_dispose, (cplat_ipc_server *));

    Mock_cplat_ipc();
    virtual ~Mock_cplat_ipc();
};

extern Mock_cplat_ipc *_mock_cplat_ipc;

#endif /* MOCK_CPLAT_IPC_H */
