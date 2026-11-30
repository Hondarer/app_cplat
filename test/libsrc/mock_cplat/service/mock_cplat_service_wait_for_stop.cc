#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_service_wait_for_stop(cplat_timespan timeout)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_service_wait_for_stop)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_service_wait_for_stop"));
    return real_fn(timeout);
}

MOCK_WEAK_IMPL(int, cplat_service_wait_for_stop, cplat_timespan timeout)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_service_wait_for_stop(timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_service_wait_for_stop(timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
