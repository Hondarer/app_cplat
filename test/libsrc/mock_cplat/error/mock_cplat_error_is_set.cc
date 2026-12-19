#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_error_is_set(const cplat_error *error)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_error_is_set)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_error_is_set"));

    return real_fn(error);
}

MOCK_WEAK_IMPL(int, cplat_error_is_set, const cplat_error *error)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_error_is_set(error);
    }
    else
    {
        mock_ret = delegate_real_cplat_error_is_set(error);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
