#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_file_close(cplat_file *file, cplat_error *detail_out)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_file_close)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_file_close"));

    return real_fn(file, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_file_close, cplat_file *file, cplat_error *detail_out)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_file_close(file, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_file_close(file, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p\n", __func__, (void *)file);
    }

    return mock_ret;
}
