#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/console/console_internal.h>

void delegate_real_cplat_console_dispose_on_shutdown(const cplat_shutdown_event *event, void *context)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_internal_console_dispose_on_shutdown)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_internal_console_dispose_on_shutdown"));

    real_fn(event, context);
}

MOCK_WEAK_IMPL(void, cplat_internal_console_dispose_on_shutdown, const cplat_shutdown_event *event, void *context)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_internal_console_dispose_on_shutdown(event, context);
    }
    else
    {
        delegate_real_cplat_console_dispose_on_shutdown(event, context);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
}
