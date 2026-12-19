#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_session_id_from_string(cplat_session_id *id_out, const char *text)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_id_from_string)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_id_from_string"));

    return real_fn(id_out, text);
}

MOCK_WEAK_IMPL(int, cplat_session_id_from_string, cplat_session_id *id_out, const char *text)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_session_id_from_string(id_out, text);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_id_from_string(id_out, text);
    }

    return mock_ret;
}
