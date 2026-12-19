#include <stdarg.h>
#include <stdio.h>
#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_tracer_write_hexf_at(cplat_tracer *handle, cplat_trace_level level,
                                             const cplat_utc_time *timestamp, const void *data, size_t size,
                                             const char *format, ...)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_tracer_write_hexf_at)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_tracer_write_hexf_at"));

    return real_fn(handle, level, timestamp, data, size, "%s", format);
}

MOCK_WEAK_IMPL(int, cplat_tracer_write_hexf_at, cplat_tracer *handle, cplat_trace_level level,
               const cplat_utc_time *timestamp, const void *data, size_t size,
               CPLAT_PRINTF_FORMAT_STRING const char *format, ...)
{
    int mock_ret = 0;

    char label[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(label, sizeof(label), format, args);
    va_end(args);

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_tracer_write_hexf_at(handle, level, timestamp, data, size, label);
    }
    else
    {
        mock_ret = delegate_real_cplat_tracer_write_hexf_at(handle, level, timestamp, data, size, label);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %d, 0x%p, 0x%p, %zu, %s", __func__, (void *)handle, (int)level, (const void *)timestamp,
               data, size, label);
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
