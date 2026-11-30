#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_socket_wait_readable(cplat_socket sock, cplat_timespan timeout, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_socket_wait_readable)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_socket_wait_readable"));
    return real_fn(sock, timeout, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_socket_wait_readable, cplat_socket sock, cplat_timespan timeout, cplat_error *detail_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_socket_wait_readable(sock, timeout, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_socket_wait_readable(sock, timeout, detail_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
