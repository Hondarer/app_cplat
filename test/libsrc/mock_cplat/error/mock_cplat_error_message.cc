#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_error_message(char *buf, size_t buf_size, const cplat_error *error)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_error_message)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_error_message"));

    return real_fn(buf, buf_size, error);
}

MOCK_WEAK_IMPL(int, cplat_error_message, char *buf, size_t buf_size, const cplat_error *error)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_error_message(buf, buf_size, error);
    }
    else
    {
        mock_ret = delegate_real_cplat_error_message(buf, buf_size, error);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
