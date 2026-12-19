#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_path_is_absolute(const char *path)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_path_is_absolute)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_path_is_absolute"));

    return real_fn(path);
}

MOCK_WEAK_IMPL(int, cplat_path_is_absolute, const char *path)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_path_is_absolute(path);
    }
    else
    {
        mock_ret = delegate_real_cplat_path_is_absolute(path);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %s", __func__, (path != nullptr) ? path : "(null)");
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
