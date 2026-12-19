#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_account_get_name(char *name_out, size_t name_size, cplat_error *detail_out,
                                         const cplat_account_id *id)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_account_get_name)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_account_get_name"));

    return real_fn(name_out, name_size, detail_out, id);
}

MOCK_WEAK_IMPL(int, cplat_account_get_name, char *name_out, size_t name_size, cplat_error *detail_out,
               const cplat_account_id *id)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_account_get_name(name_out, name_size, detail_out, id);
    }
    else
    {
        mock_ret = delegate_real_cplat_account_get_name(name_out, name_size, detail_out, id);
    }

    return mock_ret;
}
