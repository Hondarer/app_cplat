#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_session_token_from_id(const cplat_session_id *session_id, const cplat_account_id *id,
                                              cplat_account_token **token_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_token_from_id)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_token_from_id"));

    return real_fn(session_id, id, token_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_session_token_from_id, const cplat_session_id *session_id, const cplat_account_id *id,
               cplat_account_token **token_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_session_token_from_id(session_id, id, token_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_token_from_id(session_id, id, token_out, detail_out);
    }

    return mock_ret;
}
