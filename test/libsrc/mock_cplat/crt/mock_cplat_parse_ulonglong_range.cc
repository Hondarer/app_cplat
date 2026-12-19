#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_parse_ulonglong_range(unsigned long long *value_out, const char *text, int base,
                                              unsigned long long min_value, unsigned long long max_value)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_parse_ulonglong_range)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_parse_ulonglong_range"));

    return real_fn(value_out, text, base, min_value, max_value);
}

MOCK_WEAK_IMPL(int, cplat_parse_ulonglong_range, unsigned long long *value_out, const char *text, int base,
               unsigned long long min_value, unsigned long long max_value)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_parse_ulonglong_range(value_out, text, base, min_value, max_value);
    }
    else
    {
        mock_ret = delegate_real_cplat_parse_ulonglong_range(value_out, text, base, min_value, max_value);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %s, %d, %llu, %llu", __func__, (void *)value_out, text, base,
               (unsigned long long)min_value, (unsigned long long)max_value);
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
