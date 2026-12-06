#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_process_run_shell_sync(const char *command, const cplat_process_options *options,
                                               cplat_timespan timeout, int *exit_code_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_run_shell_sync)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_run_shell_sync"));
    return real_fn(command, options, timeout, exit_code_out);
}

MOCK_WEAK_IMPL(int, cplat_process_run_shell_sync, const char *command, const cplat_process_options *options,
               cplat_timespan timeout, int *exit_code_out)
{
    int mock_ret;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_process_run_shell_sync(command, options, timeout, exit_code_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_run_shell_sync(command, options, timeout, exit_code_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
