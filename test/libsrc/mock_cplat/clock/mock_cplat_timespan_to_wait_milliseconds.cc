#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_timespan_to_wait_milliseconds(const cplat_timespan *span, int32_t *wait_ms_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_to_wait_milliseconds)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_to_wait_milliseconds"));
    return real_fn(span, wait_ms_out);
}

MOCK_WEAK_IMPL(int, cplat_timespan_to_wait_milliseconds, const cplat_timespan *span, int32_t *wait_ms_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_timespan_to_wait_milliseconds(span, wait_ms_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_to_wait_milliseconds(span, wait_ms_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
