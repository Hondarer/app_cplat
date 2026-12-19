#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_interprocess_lock_lock(cplat_interprocess_lock *lock, cplat_timespan timeout)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_interprocess_lock_lock)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_interprocess_lock_lock"));
    return real_fn(lock, timeout);
}

MOCK_WEAK_IMPL(int, cplat_interprocess_lock_lock, cplat_interprocess_lock *lock, cplat_timespan timeout)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_interprocess_lock_lock(lock, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_interprocess_lock_lock(lock, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
