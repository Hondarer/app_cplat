#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_tracer_get_file_name(cplat_tracer *handle, char *file_name_out, size_t file_name_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_tracer_get_file_name)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_tracer_get_file_name"));

    return real_fn(handle, file_name_out, file_name_size);
}

MOCK_WEAK_IMPL(int, cplat_tracer_get_file_name, cplat_tracer *handle, char *file_name_out, size_t file_name_size)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_tracer_get_file_name(handle, file_name_out, file_name_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_tracer_get_file_name(handle, file_name_out, file_name_size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
