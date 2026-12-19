#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat_ipc.h>

int delegate_real_cplat_ipc_client_open(const cplat_ipc_endpoint *endpoint, cplat_timespan timeout,
                                        cplat_ipc_client **client_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_ipc_client_open)>(
        resolveSharedSymbolOrExit(kLibCplatIpcName, "cplat_ipc_client_open"));
    return real_fn(endpoint, timeout, client_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_ipc_client_open, const cplat_ipc_endpoint *endpoint, cplat_timespan timeout,
               cplat_ipc_client **client_out, cplat_error *detail_out)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat_ipc); mock_call)
    {
        mock_ret = mock_call->cplat_ipc_client_open(endpoint, timeout, client_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_ipc_client_open(endpoint, timeout, client_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
