#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_rwlock_lock_shared(cplat_local_rwlock *rwlock, cplat_timespan timeout)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_rwlock_lock_shared)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_rwlock_lock_shared"));
    return real_fn(rwlock, timeout);
}

MOCK_WEAK_IMPL(int, cplat_local_rwlock_lock_shared, cplat_local_rwlock *rwlock, cplat_timespan timeout)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_local_rwlock_lock_shared(rwlock, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_rwlock_lock_shared(rwlock, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
