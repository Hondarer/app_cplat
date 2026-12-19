#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_timespan_subtract(const cplat_timespan *left, const cplat_timespan *right,
                                          cplat_timespan *span_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_subtract)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_subtract"));
    return real_fn(left, right, span_out);
}

MOCK_WEAK_IMPL(int, cplat_timespan_subtract, const cplat_timespan *left, const cplat_timespan *right,
               cplat_timespan *span_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_timespan_subtract(left, right, span_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_subtract(left, right, span_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
