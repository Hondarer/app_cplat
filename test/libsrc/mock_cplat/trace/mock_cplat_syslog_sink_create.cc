#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)

cplat_syslog_sink *delegate_real_cplat_syslog_sink_create(const char *ident, int facility)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_syslog_sink_create)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_syslog_sink_create"));

    return real_fn(ident, facility);
}

MOCK_WEAK_IMPL(cplat_syslog_sink *, cplat_syslog_sink_create, const char *ident, int facility)
{
    cplat_syslog_sink *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_syslog_sink_create(ident, facility);
    }
    else
    {
        mock_ret = delegate_real_cplat_syslog_sink_create(ident, facility);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s \"%s\"", __func__, ident != nullptr ? ident : "(null)");
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> 0x%p\n", (void *)mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}

#endif /* PLATFORM_LINUX */
