#include <testfw.h>
#include <mock_cplat_ipc.h>

void delegate_real_cplat_ipc_server_dispose(cplat_ipc_server *server)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_ipc_server_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatIpcName, "cplat_ipc_server_dispose"));
    real_fn(server);
}

MOCK_WEAK_IMPL(void, cplat_ipc_server_dispose, cplat_ipc_server *server)
{
    if (_mock_cplat_ipc != nullptr)
    {
        _mock_cplat_ipc->cplat_ipc_server_dispose(server);
    }
    else
    {
        delegate_real_cplat_ipc_server_dispose(server);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
}
