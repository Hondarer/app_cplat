#include <inttypes.h>
#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_tracer_set_name(cplat_tracer *handle, const char *name, int64_t identifier)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_tracer_set_name)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_tracer_set_name"));

    return real_fn(handle, name, identifier);
}

MOCK_WEAK_IMPL(int, cplat_tracer_set_name, cplat_tracer *handle, const char *name, int64_t identifier)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_tracer_set_name(handle, name, identifier);
    }
    else
    {
        mock_ret = delegate_real_cplat_tracer_set_name(handle, name, identifier);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %s, %" PRId64, __func__, (void *)handle, name, identifier);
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
