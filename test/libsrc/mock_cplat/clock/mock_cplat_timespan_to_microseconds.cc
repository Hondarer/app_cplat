#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_timespan_to_microseconds(const cplat_timespan *span, int64_t *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_to_microseconds)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_to_microseconds"));
    return real_fn(span, value_out);
}

MOCK_WEAK_IMPL(int, cplat_timespan_to_microseconds, const cplat_timespan *span, int64_t *value_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_timespan_to_microseconds(span, value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_to_microseconds(span, value_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
