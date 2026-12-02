#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_monotonic_time_equals(const cplat_monotonic_time *left, const cplat_monotonic_time *right,
                                              bool *equal_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_monotonic_time_equals)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_monotonic_time_equals"));
    return real_fn(left, right, equal_out);
}

MOCK_WEAK_IMPL(int, cplat_monotonic_time_equals, const cplat_monotonic_time *left, const cplat_monotonic_time *right,
               bool *equal_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_monotonic_time_equals(left, right, equal_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_monotonic_time_equals(left, right, equal_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
