#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_sym_loader_init(cplat_sym_loader_entry *const *fobj_array, size_t fobj_count,
                                        const char *configpath)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_sym_loader_init)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_sym_loader_init"));

    return real_fn(fobj_array, fobj_count, configpath);
}

MOCK_WEAK_IMPL(int, cplat_sym_loader_init, cplat_sym_loader_entry *const *fobj_array, size_t fobj_count,
               const char *configpath)
{
    int mock_ret;
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_sym_loader_init(fobj_array, fobj_count, configpath);
    }
    else
    {
        mock_ret = delegate_real_cplat_sym_loader_init(fobj_array, fobj_count, configpath);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s \"%s\"\n", __func__, configpath != nullptr ? configpath : "(null)");
    }
    return mock_ret;
}
