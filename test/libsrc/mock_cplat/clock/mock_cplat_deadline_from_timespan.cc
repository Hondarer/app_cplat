#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_deadline_from_timespan(const cplat_timespan *timeout, cplat_deadline *deadline_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_deadline_from_timespan)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_deadline_from_timespan"));
    return real_fn(timeout, deadline_out);
}

MOCK_WEAK_IMPL(int, cplat_deadline_from_timespan, const cplat_timespan *timeout, cplat_deadline *deadline_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_deadline_from_timespan(timeout, deadline_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_deadline_from_timespan(timeout, deadline_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
