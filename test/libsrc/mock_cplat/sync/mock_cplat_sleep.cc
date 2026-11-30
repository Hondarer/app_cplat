#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_sleep(cplat_timespan duration)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_sleep)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_sleep"));
    return real_fn(duration);
}

MOCK_WEAK_IMPL(int, cplat_sleep, cplat_timespan duration)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_sleep(duration);
    }
    else
    {
        mock_ret = delegate_real_cplat_sleep(duration);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
