#include <testfw.h>
#include <mock_cplat_ipc.h>

int delegate_real_cplat_ipc_client_call(cplat_ipc_client *client, uint32_t method_id, const void *request_data,
                                        size_t request_size, void *response_buffer, size_t response_capacity,
                                        size_t *response_size_out, int *status_out, cplat_timespan timeout,
                                        cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_ipc_client_call)>(
        resolveSharedSymbolOrExit(kLibCplatIpcName, "cplat_ipc_client_call"));
    return real_fn(client, method_id, request_data, request_size, response_buffer, response_capacity, response_size_out,
                   status_out, timeout, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_ipc_client_call, cplat_ipc_client *client, uint32_t method_id, const void *request_data,
               size_t request_size, void *response_buffer, size_t response_capacity, size_t *response_size_out,
               int *status_out, cplat_timespan timeout, cplat_error *detail_out)
{
    int mock_ret;

    if (_mock_cplat_ipc != nullptr)
    {
        mock_ret = _mock_cplat_ipc->cplat_ipc_client_call(client, method_id, request_data, request_size,
                                                          response_buffer, response_capacity, response_size_out,
                                                          status_out, timeout, detail_out);
    }
    else
    {
        mock_ret =
            delegate_real_cplat_ipc_client_call(client, method_id, request_data, request_size, response_buffer,
                                                response_capacity, response_size_out, status_out, timeout, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
