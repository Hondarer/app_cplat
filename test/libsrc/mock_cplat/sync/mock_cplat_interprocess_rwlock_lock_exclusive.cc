#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_interprocess_rwlock_lock_exclusive(cplat_interprocess_rwlock *lock, cplat_timespan timeout)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_interprocess_rwlock_lock_exclusive)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_interprocess_rwlock_lock_exclusive"));
    return real_fn(lock, timeout);
}

MOCK_WEAK_IMPL(int, cplat_interprocess_rwlock_lock_exclusive, cplat_interprocess_rwlock *lock, cplat_timespan timeout)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_interprocess_rwlock_lock_exclusive(lock, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_interprocess_rwlock_lock_exclusive(lock, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
