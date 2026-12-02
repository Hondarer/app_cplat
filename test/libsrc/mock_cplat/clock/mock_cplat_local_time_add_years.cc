#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_add_years(const cplat_local_time *value, int64_t years, cplat_local_time *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_add_years)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_add_years"));
    return real_fn(value, years, value_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_add_years, const cplat_local_time *value, int64_t years,
               cplat_local_time *value_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_add_years(value, years, value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_add_years(value, years, value_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
