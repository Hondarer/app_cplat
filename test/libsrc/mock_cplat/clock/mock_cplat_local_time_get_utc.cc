#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_get_utc(cplat_local_time *value, cplat_utc_time *utc_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_get_utc)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_get_utc"));
    return real_fn(value, utc_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_get_utc, cplat_local_time *value, cplat_utc_time *utc_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_get_utc(value, utc_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_get_utc(value, utc_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
