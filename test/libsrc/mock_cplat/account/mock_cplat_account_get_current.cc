#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_account_get_current(cplat_account_kind kind, cplat_account_current which,
                                            cplat_account_id *id_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_account_get_current)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_account_get_current"));

    return real_fn(kind, which, id_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_account_get_current, cplat_account_kind kind, cplat_account_current which,
               cplat_account_id *id_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_account_get_current(kind, which, id_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_account_get_current(kind, which, id_out, detail_out);
    }

    return mock_ret;
}
