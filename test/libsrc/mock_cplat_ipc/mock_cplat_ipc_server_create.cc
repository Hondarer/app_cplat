#include <testfw.h>
#include <mock_cplat_ipc.h>

int delegate_real_cplat_ipc_server_create(const cplat_ipc_endpoint *endpoint, const cplat_ipc_server_options *options,
                                          cplat_ipc_server **server_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_ipc_server_create)>(
        resolveSharedSymbolOrExit(kLibCplatIpcName, "cplat_ipc_server_create"));
    return real_fn(endpoint, options, server_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_ipc_server_create, const cplat_ipc_endpoint *endpoint,
               const cplat_ipc_server_options *options, cplat_ipc_server **server_out, cplat_error *detail_out)
{
    int mock_ret;

    if (_mock_cplat_ipc != nullptr)
    {
        mock_ret = _mock_cplat_ipc->cplat_ipc_server_create(endpoint, options, server_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_ipc_server_create(endpoint, options, server_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
