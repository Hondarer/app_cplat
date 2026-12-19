#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_random_bytes(void *dest, size_t dest_size)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_random_bytes)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_random_bytes"));

    return real_fn(dest, dest_size);
}

MOCK_WEAK_IMPL(int, cplat_random_bytes, void *dest, size_t dest_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_random_bytes(dest, dest_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_random_bytes(dest, dest_size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s dest_size=%zu", __func__, dest_size);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %d\n", mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
