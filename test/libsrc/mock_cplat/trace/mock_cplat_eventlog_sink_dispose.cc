#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

void delegate_real_cplat_eventlog_sink_dispose(cplat_eventlog_sink *handle)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_eventlog_sink_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_eventlog_sink_dispose"));

    real_fn(handle);
}

MOCK_WEAK_IMPL(void, cplat_eventlog_sink_dispose, cplat_eventlog_sink *handle)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_eventlog_sink_dispose(handle);
    }
    else
    {
        delegate_real_cplat_eventlog_sink_dispose(handle);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p\n", __func__, (void *)handle);
    }
}

#endif /* PLATFORM_WINDOWS */
