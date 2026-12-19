#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

void *delegate_real_cplat_malloc_zerofill(size_t size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_malloc_zerofill)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_malloc_zerofill"));

    return real_fn(size);
}

MOCK_WEAK_IMPL(void *, cplat_malloc_zerofill, size_t size)
{
    void *mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_malloc_zerofill(size);
    }
    else
    {
        mock_ret = delegate_real_cplat_malloc_zerofill(size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
