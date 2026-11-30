#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_monotonic_time_now(cplat_monotonic_time *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_monotonic_time_now)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_monotonic_time_now"));
    return real_fn(value_out);
}

MOCK_WEAK_IMPL(int, cplat_monotonic_time_now, cplat_monotonic_time *value_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_monotonic_time_now(value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_monotonic_time_now(value_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
