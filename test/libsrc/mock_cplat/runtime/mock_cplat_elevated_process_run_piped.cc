#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_elevated_process_run_piped(const char *arguments, cplat_elevated_process_output_fn output_fn,
                                                   void *context, cplat_process_exit_status *status_out,
                                                   int *handled_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_elevated_process_run_piped)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_elevated_process_run_piped"));

    return real_fn(arguments, output_fn, context, status_out, handled_out);
}

MOCK_WEAK_IMPL(int, cplat_elevated_process_run_piped, const char *arguments, cplat_elevated_process_output_fn output_fn,
               void *context, cplat_process_exit_status *status_out, int *handled_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_elevated_process_run_piped(arguments, output_fn, context, status_out, handled_out);
    }
    else
    {
        mock_ret =
            delegate_real_cplat_elevated_process_run_piped(arguments, output_fn, context, status_out, handled_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s ", __func__);
        if (arguments != nullptr)
        {
            printf("%s", arguments);
        }
        else
        {
            printf("(null)");
        }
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
