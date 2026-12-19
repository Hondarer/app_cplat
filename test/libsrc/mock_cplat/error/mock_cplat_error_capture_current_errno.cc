#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

void delegate_real_cplat_error_capture_current_errno(cplat_error *error)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_error_capture_current_errno)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_error_capture_current_errno"));

    real_fn(error);
}

MOCK_WEAK_IMPL(void, cplat_error_capture_current_errno, cplat_error *error)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->cplat_error_capture_current_errno(error);
    }
    else
    {
        delegate_real_cplat_error_capture_current_errno(error);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }
}
