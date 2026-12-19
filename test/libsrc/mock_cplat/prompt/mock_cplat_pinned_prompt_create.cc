#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

cplat_pinned_prompt *delegate_real_cplat_pinned_prompt_create(const cplat_pinned_prompt_options *options)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_pinned_prompt_create)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_pinned_prompt_create"));

    return real_fn(options);
}

MOCK_WEAK_IMPL(cplat_pinned_prompt *, cplat_pinned_prompt_create, const cplat_pinned_prompt_options *options)
{
    cplat_pinned_prompt *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_pinned_prompt_create(options);
    }
    else
    {
        mock_ret = delegate_real_cplat_pinned_prompt_create(options);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p", __func__, (const void *)options);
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
