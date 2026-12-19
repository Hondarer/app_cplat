#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_elevated_process_attach_output_pipes(int *argc, char **argv, int *attached_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_elevated_process_attach_output_pipes)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_elevated_process_attach_output_pipes"));

    return real_fn(argc, argv, attached_out);
}

MOCK_WEAK_IMPL(int, cplat_elevated_process_attach_output_pipes, int *argc, char **argv, int *attached_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_elevated_process_attach_output_pipes(argc, argv, attached_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_elevated_process_attach_output_pipes(argc, argv, attached_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s", __func__);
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
