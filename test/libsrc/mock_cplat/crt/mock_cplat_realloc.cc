#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

void *delegate_real_cplat_realloc(void *ptr, size_t count, size_t size)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_realloc)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_realloc"));

    return real_fn(ptr, count, size);
}

MOCK_WEAK_IMPL(void *, cplat_realloc, void *ptr, size_t count, size_t size)
{
    void *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_realloc(ptr, count, size);
    }
    else
    {
        mock_ret = delegate_real_cplat_realloc(ptr, count, size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p %zu %zu -> 0x%p\n", __func__, ptr, count, size, mock_ret);
    }

    return mock_ret;
}
