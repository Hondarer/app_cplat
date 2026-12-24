#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

int delegate_real_cplat_named_pipe_get_peer_account(HANDLE pipe, cplat_account_kind kind, cplat_account_id *id_out,
                                                    cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_named_pipe_get_peer_account)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_named_pipe_get_peer_account"));

    return real_fn(pipe, kind, id_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_named_pipe_get_peer_account, HANDLE pipe, cplat_account_kind kind, cplat_account_id *id_out,
               cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_named_pipe_get_peer_account(pipe, kind, id_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_named_pipe_get_peer_account(pipe, kind, id_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %d, 0x%p, 0x%p", __func__, (void *)pipe, static_cast<int>(kind), (void *)id_out,
               (void *)detail_out);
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
