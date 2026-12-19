#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_sym_loader_info(cplat_sym_loader_entry *const *fobj_array, size_t fobj_count)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_sym_loader_info)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_sym_loader_info"));

    return real_fn(fobj_array, fobj_count);
}

MOCK_WEAK_IMPL(int, cplat_sym_loader_info, cplat_sym_loader_entry *const *fobj_array, size_t fobj_count)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_sym_loader_info(fobj_array, fobj_count);
    }
    else
    {
        mock_ret = delegate_real_cplat_sym_loader_info(fobj_array, fobj_count);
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
