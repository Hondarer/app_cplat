#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat_ipc.h>

int delegate_real_cplat_ipc_server_register_handler(cplat_ipc_server *server, uint32_t method_id,
                                                    cplat_ipc_handler_fn handler, void *user_context)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_ipc_server_register_handler)>(
        resolveSharedSymbolOrExit(kLibCplatIpcName, "cplat_ipc_server_register_handler"));
    return real_fn(server, method_id, handler, user_context);
}

MOCK_WEAK_IMPL(int, cplat_ipc_server_register_handler, cplat_ipc_server *server, uint32_t method_id,
               cplat_ipc_handler_fn handler, void *user_context)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat_ipc); mock_call)
    {
        mock_ret = mock_call->cplat_ipc_server_register_handler(server, method_id, handler, user_context);
    }
    else
    {
        mock_ret = delegate_real_cplat_ipc_server_register_handler(server, method_id, handler, user_context);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
