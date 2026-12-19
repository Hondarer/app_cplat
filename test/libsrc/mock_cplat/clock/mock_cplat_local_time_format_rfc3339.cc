#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_local_time_format_rfc3339(cplat_local_time *value, int fractional_digits, char *buffer_out,
                                                  size_t buffer_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_local_time_format_rfc3339)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_local_time_format_rfc3339"));
    return real_fn(value, fractional_digits, buffer_out, buffer_size);
}

MOCK_WEAK_IMPL(int, cplat_local_time_format_rfc3339, cplat_local_time *value, int fractional_digits, char *buffer_out,
               size_t buffer_size)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_local_time_format_rfc3339(value, fractional_digits, buffer_out, buffer_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_local_time_format_rfc3339(value, fractional_digits, buffer_out, buffer_size);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
