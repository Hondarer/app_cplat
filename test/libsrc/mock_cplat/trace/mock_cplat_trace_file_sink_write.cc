#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_trace_file_sink_write(cplat_trace_file_sink *handle, cplat_trace_level level,
                                              const cplat_utc_time *timestamp, const char *message)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_trace_file_sink_write)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_trace_file_sink_write"));

    return real_fn(handle, level, timestamp, message);
}

MOCK_WEAK_IMPL(int, cplat_trace_file_sink_write, cplat_trace_file_sink *handle, cplat_trace_level level,
               const cplat_utc_time *timestamp, const char *message)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_trace_file_sink_write(handle, level, timestamp, message);
    }
    else
    {
        mock_ret = delegate_real_cplat_trace_file_sink_write(handle, level, timestamp, message);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        const char *message_text = "(null)";
        if (message != nullptr)
        {
            message_text = message;
        }
        printf("  > %s %d 0x%p \"%s\"", __func__, (int)level, (const void *)timestamp, message_text);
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
