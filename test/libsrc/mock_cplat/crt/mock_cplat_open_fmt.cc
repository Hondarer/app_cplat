#include <stdarg.h>
#include <vector>
#include <stdio.h>
#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_open_fmt(int flags, int mode, cplat_error *detail_out, const char *format, ...)
{
    static auto real_fn =
        reinterpret_cast<decltype(&cplat_open_fmt)>(resolveSharedSymbolOrExit(kLibCplatName, "cplat_open_fmt"));

    return real_fn(flags, mode, detail_out, "%s", format);
}

MOCK_WEAK_IMPL(int, cplat_open_fmt, int flags, int mode, cplat_error *detail_out,
               CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
    int mock_ret = -1;

    std::vector<char> buf;
    {
        va_list args;
        va_start(args, format);
        buf = mock_cplat_expand_format(format, args);
        va_end(args);
    }

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_open_fmt(flags, mode, detail_out, buf.data());
    }
    else
    {
        mock_ret = delegate_real_cplat_open_fmt(flags, mode, detail_out, buf.data());
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %d, %d, %s", __func__, flags, mode, buf.data());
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
