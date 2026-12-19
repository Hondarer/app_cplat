#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_file_write(cplat_file *file, const void *buf, size_t size, cplat_error *detail_out)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_file_write)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_file_write"));

    return real_fn(file, buf, size, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_file_write, cplat_file *file, const void *buf, size_t size, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_file_write(file, buf, size, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_file_write(file, buf, size, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p, %zu", __func__, (void *)file, buf, size);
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
