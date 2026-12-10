#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_get_ambiguous(cplat_local_time *value, cplat_local_time_ambiguous *ambiguous_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_get_ambiguous)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_get_ambiguous"));
    return real_fn(value, ambiguous_out);
}

MOCK_WEAK_IMPL(int, cplat_local_time_get_ambiguous, cplat_local_time *value, cplat_local_time_ambiguous *ambiguous_out)
{
    int mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_get_ambiguous(value, ambiguous_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_get_ambiguous(value, ambiguous_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
