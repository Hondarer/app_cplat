#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_strcpy(char *dest, size_t dest_size, const char *src)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_strcpy)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_strcpy"));

    return real_fn(dest, dest_size, src);
}

MOCK_WEAK_IMPL(int, cplat_strcpy, char *dest, size_t dest_size, const char *src)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_strcpy(dest, dest_size, src);
    }
    else
    {
        mock_ret = delegate_real_cplat_strcpy(dest, dest_size, src);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %zu, %s", __func__, (void *)dest, dest_size, src);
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
