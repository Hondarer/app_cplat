#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)

int delegate_real_cplat_socket_linux_get_peer_account(cplat_socket sock, cplat_account_kind kind,
                                                      cplat_account_id *id_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_socket_linux_get_peer_account)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_socket_linux_get_peer_account"));

    return real_fn(sock, kind, id_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_socket_linux_get_peer_account, cplat_socket sock, cplat_account_kind kind,
               cplat_account_id *id_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_socket_linux_get_peer_account(sock, kind, id_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_socket_linux_get_peer_account(sock, kind, id_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %lld, %d, 0x%p, 0x%p", __func__, static_cast<long long>(sock), static_cast<int>(kind),
               (void *)id_out, (void *)detail_out);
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

#endif /* PLATFORM_LINUX */
