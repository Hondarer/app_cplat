#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)

int delegate_real_cplat_named_pipe_create(const char *name, uint32_t flags, const cplat_account_id *allowed_client,
                                          HANDLE *pipe_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_named_pipe_create)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_named_pipe_create"));

    return real_fn(name, flags, allowed_client, pipe_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_named_pipe_create, const char *name, uint32_t flags, const cplat_account_id *allowed_client,
               HANDLE *pipe_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_named_pipe_create(name, flags, allowed_client, pipe_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_named_pipe_create(name, flags, allowed_client, pipe_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s \"%s\", 0x%08x, 0x%p, 0x%p, 0x%p", __func__, name != nullptr ? name : "(null)",
               static_cast<unsigned int>(flags), (const void *)allowed_client, (void *)pipe_out, (void *)detail_out);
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
