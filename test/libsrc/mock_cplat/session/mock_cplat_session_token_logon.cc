#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_session_token_logon(const cplat_session_id *session_id, const char *name, const char *password,
                                            cplat_account_token **token_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_token_logon)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_token_logon"));

    return real_fn(session_id, name, password, token_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_session_token_logon, const cplat_session_id *session_id, const char *name,
               const char *password, cplat_account_token **token_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_session_token_logon(session_id, name, password, token_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_token_logon(session_id, name, password, token_out, detail_out);
    }

    return mock_ret;
}
