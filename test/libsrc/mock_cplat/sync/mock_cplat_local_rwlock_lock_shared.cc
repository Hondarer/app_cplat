#include <testfw.h>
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
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_rwlock_lock_shared(rwlock, timeout);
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
