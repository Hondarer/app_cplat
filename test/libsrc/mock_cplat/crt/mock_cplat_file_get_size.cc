#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_file_get_size(const cplat_file *file, size_t *size_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_file_get_size)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_file_get_size"));

    return real_fn(file, size_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_file_get_size, const cplat_file *file, size_t *size_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_file_get_size(file, size_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_file_get_size(file, size_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p", __func__, (const void *)file, (void *)size_out);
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
