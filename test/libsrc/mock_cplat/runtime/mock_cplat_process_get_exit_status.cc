#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_process_get_exit_status(cplat_process *process, cplat_process_exit_status *status_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_get_exit_status)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_get_exit_status"));

    return real_fn(process, status_out);
}

MOCK_WEAK_IMPL(int, cplat_process_get_exit_status, cplat_process *process, cplat_process_exit_status *status_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_process_get_exit_status(process, status_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_get_exit_status(process, status_out);
    }

    return mock_ret;
}
