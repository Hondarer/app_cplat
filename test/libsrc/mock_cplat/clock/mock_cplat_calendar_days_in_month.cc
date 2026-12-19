#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_calendar_days_in_month(int year, int month, int *days_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_calendar_days_in_month)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_calendar_days_in_month"));
    return real_fn(year, month, days_out);
}

MOCK_WEAK_IMPL(int, cplat_calendar_days_in_month, int year, int month, int *days_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_calendar_days_in_month(year, month, days_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_calendar_days_in_month(year, month, days_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
