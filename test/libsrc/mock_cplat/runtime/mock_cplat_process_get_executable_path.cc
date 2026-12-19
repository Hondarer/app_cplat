#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_process_get_executable_path(char *path_out, size_t path_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_get_executable_path)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_get_executable_path"));

    return real_fn(path_out, path_size);
}

MOCK_WEAK_IMPL(int, cplat_process_get_executable_path, char *path_out, size_t path_size)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_process_get_executable_path(path_out, path_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_get_executable_path(path_out, path_size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s", __func__);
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
