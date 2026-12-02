#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_session_enumerate(cplat_session_info *sessions_out, size_t capacity, size_t *count_out,
                                          cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_session_enumerate)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_session_enumerate"));

    return real_fn(sessions_out, capacity, count_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_session_enumerate, cplat_session_info *sessions_out, size_t capacity, size_t *count_out,
               cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_session_enumerate(sessions_out, capacity, count_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_session_enumerate(sessions_out, capacity, count_out, detail_out);
    }

    return mock_ret;
}
