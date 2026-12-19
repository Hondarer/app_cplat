#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_complete(cplat_local_time *value)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_complete)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_complete"));
    return real_fn(value);
}

MOCK_WEAK_IMPL(int, cplat_local_time_complete, cplat_local_time *value)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_local_time_complete(value);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_complete(value);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
