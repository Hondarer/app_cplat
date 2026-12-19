#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

uint64_t delegate_real_cplat_ntoh64(uint64_t value)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_ntoh64)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_ntoh64"));

    return real_fn(value);
}

MOCK_WEAK_IMPL(uint64_t, cplat_ntoh64, uint64_t value)
{
    uint64_t mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_ntoh64(value);
    }
    else
    {
        mock_ret = delegate_real_cplat_ntoh64(value);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%llx -> 0x%llx\n", __func__, (unsigned long long)value, (unsigned long long)mock_ret);
    }

    return mock_ret;
}
