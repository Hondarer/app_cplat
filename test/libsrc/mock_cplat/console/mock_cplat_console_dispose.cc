#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

void delegate_real_cplat_console_dispose(void)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_console_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_console_dispose"));

    real_fn();
}

MOCK_WEAK_IMPL(void, cplat_console_dispose, void)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_console_dispose();
    }
    else
    {
        delegate_real_cplat_console_dispose();
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
}
