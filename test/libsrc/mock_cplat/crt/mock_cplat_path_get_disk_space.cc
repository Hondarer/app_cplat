#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_path_get_disk_space(const char *path, cplat_disk_space *space_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_path_get_disk_space)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_path_get_disk_space"));

    return real_fn(path, space_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_path_get_disk_space, const char *path, cplat_disk_space *space_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_path_get_disk_space(path, space_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_path_get_disk_space(path, space_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        const char *path_text = "(null)";
        if (path != nullptr)
        {
            path_text = path;
        }
        printf("  > %s %s", __func__, path_text);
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
