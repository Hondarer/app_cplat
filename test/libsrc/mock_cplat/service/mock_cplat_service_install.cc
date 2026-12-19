#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_service_install(const cplat_service_definition *def,
                                        const cplat_service_install_options *options)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_service_install)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_service_install"));

    return real_fn(def, options);
}

MOCK_WEAK_IMPL(int, cplat_service_install, const cplat_service_definition *def,
               const cplat_service_install_options *options)
{
    int mock_ret;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_service_install(def, options);
    }
    else
    {
        mock_ret = delegate_real_cplat_service_install(def, options);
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
