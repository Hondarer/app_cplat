#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_timespan_from_microseconds(int64_t value, cplat_timespan *span_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_from_microseconds)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_from_microseconds"));
    return real_fn(value, span_out);
}

MOCK_WEAK_IMPL(int, cplat_timespan_from_microseconds, int64_t value, cplat_timespan *span_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_timespan_from_microseconds(value, span_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_from_microseconds(value, span_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
