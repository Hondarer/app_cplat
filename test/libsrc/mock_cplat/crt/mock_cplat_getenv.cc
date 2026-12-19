#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_getenv(const char *name, char *buf, size_t buf_size, int *exists_out, cplat_error *detail_out)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_getenv)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_getenv"));

    return real_fn(name, buf, buf_size, exists_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_getenv, const char *name, char *buf, size_t buf_size, int *exists_out,
               cplat_error *detail_out)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_getenv(name, buf, buf_size, exists_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_getenv(name, buf, buf_size, exists_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %s, 0x%p, %zu", __func__, name, (void *)buf, buf_size);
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
