#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_socket_watch_connect(cplat_socket_watch *watch, const cplat_ipv4_endpoint *endpoint,
                                             cplat_socket_wait_cancel *cancel, cplat_timespan timeout,
                                             cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_socket_watch_connect)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_socket_watch_connect"));
    return real_fn(watch, endpoint, cancel, timeout, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_socket_watch_connect, cplat_socket_watch *watch, const cplat_ipv4_endpoint *endpoint,
               cplat_socket_wait_cancel *cancel, cplat_timespan timeout, cplat_error *detail_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_socket_watch_connect(watch, endpoint, cancel, timeout, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_socket_watch_connect(watch, endpoint, cancel, timeout, detail_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
