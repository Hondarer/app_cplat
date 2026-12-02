#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_session_id_equals(const cplat_session_id *left, const cplat_session_id *right)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_id_equals)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_id_equals"));

    return real_fn(left, right);
}

MOCK_WEAK_IMPL(int, cplat_session_id_equals, const cplat_session_id *left, const cplat_session_id *right)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_session_id_equals(left, right);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_id_equals(left, right);
    }

    return mock_ret;
}
