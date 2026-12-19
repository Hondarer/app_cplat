#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_process_wait(cplat_process *process, cplat_timespan timeout)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_process_wait)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_wait"));
    return real_fn(process, timeout);
}

MOCK_WEAK_IMPL(int, cplat_process_wait, cplat_process *process, cplat_timespan timeout)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_process_wait(process, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_wait(process, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
