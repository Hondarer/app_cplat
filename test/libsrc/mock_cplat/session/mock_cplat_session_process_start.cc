#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_session_process_start(const cplat_session_process_options *options, cplat_process **process_out,
                                              cplat_process_start_stage *stage_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_process_start)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_process_start"));

    return real_fn(options, process_out, stage_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_session_process_start, const cplat_session_process_options *options,
               cplat_process **process_out, cplat_process_start_stage *stage_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_session_process_start(options, process_out, stage_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_process_start(options, process_out, stage_out, detail_out);
    }

    return mock_ret;
}
