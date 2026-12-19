#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_account_id_to_string(char *text_out, size_t text_size, const cplat_account_id *id)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_account_id_to_string)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_account_id_to_string"));

    return real_fn(text_out, text_size, id);
}

MOCK_WEAK_IMPL(int, cplat_account_id_to_string, char *text_out, size_t text_size, const cplat_account_id *id)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_account_id_to_string(text_out, text_size, id);
    }
    else
    {
        mock_ret = delegate_real_cplat_account_id_to_string(text_out, text_size, id);
    }

    return mock_ret;
}
