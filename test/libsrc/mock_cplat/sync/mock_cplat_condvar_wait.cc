#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_condvar_wait(cplat_condvar *cv, cplat_local_lock *mtx, cplat_timespan timeout)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_condvar_wait)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_condvar_wait"));
    return real_fn(cv, mtx, timeout);
}

MOCK_WEAK_IMPL(int, cplat_condvar_wait, cplat_condvar *cv, cplat_local_lock *mtx, cplat_timespan timeout)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_condvar_wait(cv, mtx, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_condvar_wait(cv, mtx, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
