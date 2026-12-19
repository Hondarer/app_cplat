#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

char *delegate_real_cplat_strtok_r(char *str, const char *delim, char **saveptr)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_strtok_r)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_strtok_r"));

    return real_fn(str, delim, saveptr);
}

MOCK_WEAK_IMPL(char *, cplat_strtok_r, char *str, const char *delim, char **saveptr)
{
    char *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_strtok_r(str, delim, saveptr);
    }
    else
    {
        mock_ret = delegate_real_cplat_strtok_r(str, delim, saveptr);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %s", __func__, (void *)str, delim);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> 0x%p\n", (void *)mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
