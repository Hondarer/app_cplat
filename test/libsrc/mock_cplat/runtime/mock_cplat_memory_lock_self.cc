#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_memory_lock_self(const cplat_memory_lock_self_options *options,
                                         cplat_memory_lock_scope **scope_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_memory_lock_self)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_memory_lock_self"));

    return real_fn(options, scope_out);
}

MOCK_WEAK_IMPL(int, cplat_memory_lock_self, const cplat_memory_lock_self_options *options,
               cplat_memory_lock_scope **scope_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_memory_lock_self(options, scope_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_memory_lock_self(options, scope_out);
    }

    return mock_ret;
}
