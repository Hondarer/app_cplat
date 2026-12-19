#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_monotonic_time_from_parts(int64_t seconds, int64_t nanoseconds, cplat_monotonic_time *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_monotonic_time_from_parts)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_monotonic_time_from_parts"));
    return real_fn(seconds, nanoseconds, value_out);
}

MOCK_WEAK_IMPL(int, cplat_monotonic_time_from_parts, int64_t seconds, int64_t nanoseconds,
               cplat_monotonic_time *value_out)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_monotonic_time_from_parts(seconds, nanoseconds, value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_monotonic_time_from_parts(seconds, nanoseconds, value_out);
    }
    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
    return mock_ret;
}
