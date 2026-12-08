#include <testfw.h>
#include <mock_cplat.h>

bool delegate_real_cplat_timespan_is_valid_timeout(cplat_timespan value)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_timespan_is_valid_timeout)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_timespan_is_valid_timeout"));
    return real_fn(value);
}

MOCK_WEAK_IMPL(bool, cplat_timespan_is_valid_timeout, cplat_timespan value)
{
    bool mock_ret;
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_timespan_is_valid_timeout(value);
    }
    else
    {
        mock_ret = delegate_real_cplat_timespan_is_valid_timeout(value);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
