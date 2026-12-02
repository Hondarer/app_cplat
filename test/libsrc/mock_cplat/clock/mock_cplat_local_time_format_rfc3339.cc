#include <testfw.h>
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
    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_local_time_format_rfc3339(value, fractional_digits, buffer_out, buffer_size);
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
