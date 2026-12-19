#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_socket_leave_multicast_group(cplat_socket sock, uint32_t group_address,
                                                     uint32_t interface_address, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_socket_leave_multicast_group)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_socket_leave_multicast_group"));

    return real_fn(sock, group_address, interface_address, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_socket_leave_multicast_group, cplat_socket sock, uint32_t group_address,
               uint32_t interface_address, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_socket_leave_multicast_group(sock, group_address, interface_address, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_socket_leave_multicast_group(sock, group_address, interface_address, detail_out);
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
