#include <testfw.h>
#include <mock_cplat.h>

void delegate_real_cplat_account_token_dispose(cplat_account_token *token)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_account_token_dispose)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_account_token_dispose"));

    real_fn(token);
}

MOCK_WEAK_IMPL(void, cplat_account_token_dispose, cplat_account_token *token)
{
    if (_mock_cplat != nullptr)
    {
        _mock_cplat->cplat_account_token_dispose(token);
    }
    else
    {
        delegate_real_cplat_account_token_dispose(token);
    }
}
