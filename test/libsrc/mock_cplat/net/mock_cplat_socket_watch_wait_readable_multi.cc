#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_socket_watch_wait_readable_multi(cplat_socket_watch *const *watches, size_t count,
                                                         cplat_socket_wait_cancel *cancel, cplat_timespan timeout,
                                                         unsigned char *ready_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_socket_watch_wait_readable_multi)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_socket_watch_wait_readable_multi"));
    return real_fn(watches, count, cancel, timeout, ready_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_socket_watch_wait_readable_multi, cplat_socket_watch *const *watches, size_t count,
               cplat_socket_wait_cancel *cancel, cplat_timespan timeout, unsigned char *ready_out,
               cplat_error *detail_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret =
            mock_call->cplat_socket_watch_wait_readable_multi(watches, count, cancel, timeout, ready_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_socket_watch_wait_readable_multi(watches, count, cancel, timeout, ready_out,
                                                                        detail_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
