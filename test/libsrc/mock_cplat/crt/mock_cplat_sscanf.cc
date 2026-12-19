#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_sscanf(const char *buffer, const char *format, va_list args)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_vsscanf)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_vsscanf"));

    return real_fn(buffer, format, args);
}

MOCK_WEAK_IMPL(int, cplat_sscanf, const char *buffer, CPLAT_SCANF_FORMAT_STRING const char *format, ...)
{
    int mock_ret = 0;
    va_list args;

    va_start(args, format);

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_sscanf(buffer, format, args);
    }
    else
    {
        mock_ret = delegate_real_cplat_sscanf(buffer, format, args);
    }

    va_end(args);

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s \"%s\", \"%s\"", __func__, buffer, format);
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
