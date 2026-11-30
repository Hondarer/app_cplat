#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_get_hour(cplat_local_time *value, int *hour_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_get_hour)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_get_hour"));
    return real_fn(value, hour_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_get_hour, cplat_local_time *value, int *hour_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_get_hour(value, hour_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_get_hour(value, hour_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
