#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_account_id_from_string(cplat_account_id *id_out, const char *text, cplat_account_kind kind)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_account_id_from_string)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_account_id_from_string"));

    return real_fn(id_out, text, kind);
}

MOCK_WEAK_IMPL(int, cplat_account_id_from_string, cplat_account_id *id_out, const char *text, cplat_account_kind kind)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_account_id_from_string(id_out, text, kind);
    }
    else
    {
        mock_ret = delegate_real_cplat_account_id_from_string(id_out, text, kind);
    }

    return mock_ret;
}
