#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_sym_loader_is_default(cplat_sym_loader_entry *fobj, int *value_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_sym_loader_is_default)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_sym_loader_is_default"));

    return real_fn(fobj, value_out);
}

MOCK_WEAK_IMPL(int, cplat_sym_loader_is_default, cplat_sym_loader_entry *fobj, int *value_out)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_sym_loader_is_default(fobj, value_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_sym_loader_is_default(fobj, value_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p", __func__, (void *)fobj);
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
