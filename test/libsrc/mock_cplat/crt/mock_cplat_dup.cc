#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_dup(int fd, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_dup)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_dup"));

    return real_fn(fd, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_dup, int fd, cplat_error *detail_out)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_dup(fd, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_dup(fd, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %d", __func__, fd);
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
