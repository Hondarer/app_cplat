#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

uint32_t delegate_real_cplat_process_get_tid(void)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_process_get_tid)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_process_get_tid"));

    return real_fn();
}

MOCK_WEAK_IMPL(uint32_t, cplat_process_get_tid, void)
{
    uint32_t mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_process_get_tid();
    }
    else
    {
        mock_ret = delegate_real_cplat_process_get_tid();
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s", __func__);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %u\n", mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
