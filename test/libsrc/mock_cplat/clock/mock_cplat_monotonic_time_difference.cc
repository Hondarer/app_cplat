#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_monotonic_time_difference(const cplat_monotonic_time *left, const cplat_monotonic_time *right,
                                                  cplat_timespan *span_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_monotonic_time_difference)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_monotonic_time_difference"));
    return real_fn(left, right, span_out);
}

MOCK_WEAK_IMPL(int, cplat_monotonic_time_difference, const cplat_monotonic_time *left,
               const cplat_monotonic_time *right, cplat_timespan *span_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_monotonic_time_difference(left, right, span_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_monotonic_time_difference(left, right, span_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
