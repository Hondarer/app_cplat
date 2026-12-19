#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_path_is_same_file(const char *lhs, const char *rhs, int *same_out, cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_path_is_same_file)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_path_is_same_file"));

    return real_fn(lhs, rhs, same_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_path_is_same_file, const char *lhs, const char *rhs, int *same_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_path_is_same_file(lhs, rhs, same_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_path_is_same_file(lhs, rhs, same_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        const char *lhs_text = "(null)";
        const char *rhs_text = "(null)";
        if (lhs != nullptr)
        {
            lhs_text = lhs;
        }
        if (rhs != nullptr)
        {
            rhs_text = rhs;
        }
        printf("  > %s %s %s", __func__, lhs_text, rhs_text);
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
