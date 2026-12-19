#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_prompt_completions_add(cplat_prompt_completions *completions, size_t start,
                                               const char *candidate)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_prompt_completions_add)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_prompt_completions_add"));
    return real_fn(completions, start, candidate);
}

MOCK_WEAK_IMPL(int, cplat_prompt_completions_add, cplat_prompt_completions *completions, size_t start,
               const char *candidate)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_prompt_completions_add(completions, start, candidate);
    }
    else
    {
        mock_ret = delegate_real_cplat_prompt_completions_add(completions, start, candidate);
    }
    return mock_ret;
}
