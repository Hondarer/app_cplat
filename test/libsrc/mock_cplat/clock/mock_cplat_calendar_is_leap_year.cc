#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_calendar_is_leap_year(int year, bool *leap_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_calendar_is_leap_year)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_calendar_is_leap_year"));
    return real_fn(year, leap_out);
}

MOCK_WEAK_IMPL(int, cplat_calendar_is_leap_year, int year, bool *leap_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_calendar_is_leap_year(year, leap_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_calendar_is_leap_year(year, leap_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
