#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_net_local_ipv4_mtu(uint32_t address, uint32_t *mtu_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_net_local_ipv4_mtu)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_net_local_ipv4_mtu"));

    return real_fn(address, mtu_out);
}

MOCK_WEAK_IMPL(int, cplat_net_local_ipv4_mtu, uint32_t address, uint32_t *mtu_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_net_local_ipv4_mtu(address, mtu_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_net_local_ipv4_mtu(address, mtu_out);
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
