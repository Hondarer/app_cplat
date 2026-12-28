#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_process_run_shell_sync(const char *command, const cplat_process_options *options,
                                               cplat_timespan timeout, cplat_process_exit_status *status_out,
                                               cplat_process_start_stage *stage_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_run_shell_sync)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_run_shell_sync"));
    return real_fn(command, options, timeout, status_out, stage_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_process_run_shell_sync, const char *command, const cplat_process_options *options,
               cplat_timespan timeout, cplat_process_exit_status *status_out, cplat_process_start_stage *stage_out,
               cplat_error *detail_out)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret =
            mock_call->cplat_process_run_shell_sync(command, options, timeout, status_out, stage_out, detail_out);
    }
    else
    {
        mock_ret =
            delegate_real_cplat_process_run_shell_sync(command, options, timeout, status_out, stage_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s\n", __func__);
    }

    return mock_ret;
}
