#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_net_local_ipv4_addresses(uint32_t *addresses_out, size_t capacity, size_t *count_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_net_local_ipv4_addresses)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_net_local_ipv4_addresses"));

    return real_fn(addresses_out, capacity, count_out);
}

MOCK_WEAK_IMPL(int, cplat_net_local_ipv4_addresses, uint32_t *addresses_out, size_t capacity, size_t *count_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_net_local_ipv4_addresses(addresses_out, capacity, count_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_net_local_ipv4_addresses(addresses_out, capacity, count_out);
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
