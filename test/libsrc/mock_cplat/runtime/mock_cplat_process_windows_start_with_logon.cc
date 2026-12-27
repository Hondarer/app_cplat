#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

int delegate_real_cplat_process_windows_start_with_logon(const cplat_process_windows_logon_options *options,
                                                         cplat_process **process_out,
                                                         cplat_process_start_stage *stage_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_windows_start_with_logon)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_windows_start_with_logon"));

    return real_fn(options, process_out, stage_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_process_windows_start_with_logon, const cplat_process_windows_logon_options *options,
               cplat_process **process_out, cplat_process_start_stage *stage_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_process_windows_start_with_logon(options, process_out, stage_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_process_windows_start_with_logon(options, process_out, stage_out, detail_out);
    }

    return mock_ret;
}

#endif /* PLATFORM_WINDOWS */
