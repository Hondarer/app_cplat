#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

int delegate_real_cplat_etw_session_check_access(void)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_etw_session_check_access)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_etw_session_check_access"));

    return real_fn();
}

MOCK_WEAK_IMPL(int, cplat_etw_session_check_access, void)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_etw_session_check_access();
    }
    else
    {
        mock_ret = delegate_real_cplat_etw_session_check_access();
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s", __func__);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %d\n", mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}

#endif /* PLATFORM_WINDOWS */
