#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_timespan_from_milliseconds(int64_t value, cplat_timespan *span_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_from_milliseconds)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_from_milliseconds"));
    return real_fn(value, span_out);
}

MOCK_WEAK_IMPL(int, cplat_timespan_from_milliseconds, int64_t value, cplat_timespan *span_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_timespan_from_milliseconds(value, span_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_from_milliseconds(value, span_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
