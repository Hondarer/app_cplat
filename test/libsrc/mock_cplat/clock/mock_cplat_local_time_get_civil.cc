#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_get_civil(cplat_local_time *value, int *year_out, int *month_out, int *day_out,
                                             int *hour_out, int *minute_out, int *second_out, int64_t *nanosecond_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_get_civil)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_get_civil"));
    return real_fn(value, year_out, month_out, day_out, hour_out, minute_out, second_out, nanosecond_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_get_civil, cplat_local_time *value, int *year_out, int *month_out, int *day_out,
               int *hour_out, int *minute_out, int *second_out, int64_t *nanosecond_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_get_civil(value, year_out, month_out, day_out, hour_out, minute_out,
                                                           second_out, nanosecond_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_get_civil(value, year_out, month_out, day_out, hour_out, minute_out,
                                                            second_out, nanosecond_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
