#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_thread_join(cplat_thread *thread, cplat_timespan timeout)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_thread_join)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_thread_join"));
    return real_fn(thread, timeout);
}

MOCK_WEAK_IMPL(int, cplat_thread_join, cplat_thread *thread, cplat_timespan timeout)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_thread_join(thread, timeout);
    }
    else
    {
        mock_ret = delegate_real_cplat_thread_join(thread, timeout);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
