#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat_ipc.h>

void delegate_real_cplat_ipc_client_close(cplat_ipc_client *client)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_ipc_client_close)>(
        resolveSharedSymbolOrExit(kLibCplatIpcName, "cplat_ipc_client_close"));
    real_fn(client);
}

MOCK_WEAK_IMPL(void, cplat_ipc_client_close, cplat_ipc_client *client)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat_ipc); mock_call)
    {
        mock_call->cplat_ipc_client_close(client);
    }
    else
    {
        delegate_real_cplat_ipc_client_close(client);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
}
