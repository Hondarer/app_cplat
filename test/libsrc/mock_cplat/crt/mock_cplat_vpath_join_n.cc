#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_vpath_join_n(char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count,
                                     va_list args)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_vpath_join_n)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_vpath_join_n"));

    return real_fn(path_out, path_size, detail_out, part_count, args);
}

MOCK_WEAK_IMPL(int, cplat_vpath_join_n, char *path_out, size_t path_size, cplat_error *detail_out, size_t part_count,
               va_list args)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_vpath_join_n(path_out, path_size, detail_out, part_count, args);
    }
    else
    {
        mock_ret = delegate_real_cplat_vpath_join_n(path_out, path_size, detail_out, part_count, args);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %zu", __func__, part_count);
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
