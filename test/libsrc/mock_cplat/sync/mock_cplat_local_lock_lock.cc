#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_lock_lock(cplat_local_lock *mtx, cplat_timespan timeout)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_lock_lock)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_lock_lock"));
    return real_fn(mtx, timeout);
}

MOCK_WEAK_IMPL(int, cplat_local_lock_lock, cplat_local_lock *mtx, cplat_timespan timeout)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_lock_lock(mtx, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_lock_lock(mtx, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
