#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_strncasecmp(const char *lhs, const char *rhs, size_t count)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_strncasecmp)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_strncasecmp"));

    return real_fn(lhs, rhs, count);
}

MOCK_WEAK_IMPL(int, cplat_strncasecmp, const char *lhs, const char *rhs, size_t count)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_strncasecmp(lhs, rhs, count);
    }
    else
    {
        mock_ret = delegate_real_cplat_strncasecmp(lhs, rhs, count);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %s, %s, %zu", __func__, lhs, rhs, count);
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
