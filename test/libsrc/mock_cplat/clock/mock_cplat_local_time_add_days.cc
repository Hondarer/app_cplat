#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_add_days(const cplat_local_time *value, int64_t days, cplat_local_time *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_add_days)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_add_days"));
    return real_fn(value, days, value_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_add_days, const cplat_local_time *value, int64_t days, cplat_local_time *value_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_local_time_add_days(value, days, value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_add_days(value, days, value_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
