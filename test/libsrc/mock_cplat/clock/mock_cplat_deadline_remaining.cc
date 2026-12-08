#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_deadline_remaining(const cplat_deadline *deadline, cplat_timespan *remaining_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_deadline_remaining)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_deadline_remaining"));
    return real_fn(deadline, remaining_out);
}

MOCK_WEAK_IMPL(int, cplat_deadline_remaining, const cplat_deadline *deadline, cplat_timespan *remaining_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_deadline_remaining(deadline, remaining_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_deadline_remaining(deadline, remaining_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
