#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

cplat_trace_file_sink *delegate_real_cplat_trace_file_sink_create(const char *path, size_t max_size, int generations,
                                                                  int flags)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_trace_file_sink_create)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_trace_file_sink_create"));

    return real_fn(path, max_size, generations, flags);
}

MOCK_WEAK_IMPL(cplat_trace_file_sink *, cplat_trace_file_sink_create, const char *path, size_t max_size,
               int generations, int flags)
{
    cplat_trace_file_sink *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_trace_file_sink_create(path, max_size, generations, flags);
    }
    else
    {
        mock_ret = delegate_real_cplat_trace_file_sink_create(path, max_size, generations, flags);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s \"%s\", %d", __func__, path != nullptr ? path : "(null)", flags);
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
