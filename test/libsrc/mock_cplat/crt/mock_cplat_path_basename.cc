#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

const char *delegate_real_cplat_path_basename(const char *path)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_path_basename)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_path_basename"));

    return real_fn(path);
}

MOCK_WEAK_IMPL(const char *, cplat_path_basename, const char *path)
{
    const char *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_path_basename(path);
    }
    else
    {
        mock_ret = delegate_real_cplat_path_basename(path);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %s", __func__, (path != nullptr) ? path : "(null)");
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %s\n", (mock_ret != nullptr) ? mock_ret : "(null)");
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
