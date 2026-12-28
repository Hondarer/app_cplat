#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_elevated_process_run_with_result(const char *arguments, cplat_process_exit_status *status_out,
                                                         int *handled_out, char *result_message,
                                                         size_t result_message_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_elevated_process_run_with_result)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_elevated_process_run_with_result"));

    return real_fn(arguments, status_out, handled_out, result_message, result_message_size);
}

MOCK_WEAK_IMPL(int, cplat_elevated_process_run_with_result, const char *arguments,
               cplat_process_exit_status *status_out, int *handled_out, char *result_message,
               size_t result_message_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_elevated_process_run_with_result(arguments, status_out, handled_out, result_message,
                                                                     result_message_size);
    }
    else
    {
        mock_ret = delegate_real_cplat_elevated_process_run_with_result(arguments, status_out, handled_out,
                                                                        result_message, result_message_size);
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
