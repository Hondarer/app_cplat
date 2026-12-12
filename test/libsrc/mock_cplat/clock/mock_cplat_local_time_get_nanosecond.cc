#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_get_nanosecond(const cplat_local_time *value, int64_t *nanosecond_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_get_nanosecond)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_get_nanosecond"));
    return real_fn(value, nanosecond_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_get_nanosecond, const cplat_local_time *value, int64_t *nanosecond_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_get_nanosecond(value, nanosecond_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_get_nanosecond(value, nanosecond_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
