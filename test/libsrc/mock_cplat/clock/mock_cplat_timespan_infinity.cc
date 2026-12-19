#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

cplat_timespan delegate_real_cplat_timespan_infinity(void)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_infinity)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_infinity"));
    return real_fn();
}

MOCK_WEAK_IMPL(cplat_timespan, cplat_timespan_infinity, )
{
    cplat_timespan mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_timespan_infinity();
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_infinity();
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
