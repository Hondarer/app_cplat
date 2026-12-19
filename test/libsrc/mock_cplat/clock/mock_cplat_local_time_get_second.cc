#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_get_second(cplat_local_time *value, int *second_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_get_second)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_get_second"));
    return real_fn(value, second_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_get_second, cplat_local_time *value, int *second_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_local_time_get_second(value, second_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_get_second(value, second_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
