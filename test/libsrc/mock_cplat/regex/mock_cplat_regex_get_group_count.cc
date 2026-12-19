#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

size_t delegate_real_cplat_regex_get_group_count(const cplat_regex *regex)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_regex_get_group_count)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_regex_get_group_count"));

    return real_fn(regex);
}

MOCK_WEAK_IMPL(size_t, cplat_regex_get_group_count, const cplat_regex *regex)
{
    size_t mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_regex_get_group_count(regex);
    }
    else
    {
        mock_ret = delegate_real_cplat_regex_get_group_count(regex);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
