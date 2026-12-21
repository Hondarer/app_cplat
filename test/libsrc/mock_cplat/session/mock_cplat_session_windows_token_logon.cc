#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

int delegate_real_cplat_session_windows_token_logon(const cplat_session_id *session_id, const char *name,
                                                    const char *password, cplat_account_token **token_out,
                                                    cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_windows_token_logon)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_windows_token_logon"));

    return real_fn(session_id, name, password, token_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_session_windows_token_logon, const cplat_session_id *session_id, const char *name,
               const char *password, cplat_account_token **token_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_session_windows_token_logon(session_id, name, password, token_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_windows_token_logon(session_id, name, password, token_out, detail_out);
    }

    return mock_ret;
}

#endif /* PLATFORM_WINDOWS */
