#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_timespan_normalize(const cplat_timespan *value, cplat_timespan *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_normalize)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_normalize"));
    return real_fn(value, value_out);
}

MOCK_WEAK_IMPL(int, cplat_timespan_normalize, const cplat_timespan *value, cplat_timespan *value_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_timespan_normalize(value, value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_normalize(value, value_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
