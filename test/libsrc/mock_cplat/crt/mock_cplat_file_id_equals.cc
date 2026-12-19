#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_file_id_equals(const cplat_file_id *left, const cplat_file_id *right)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_file_id_equals)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_file_id_equals"));

    return real_fn(left, right);
}

MOCK_WEAK_IMPL(int, cplat_file_id_equals, const cplat_file_id *left, const cplat_file_id *right)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_file_id_equals(left, right);
    }
    else
    {
        mock_ret = delegate_real_cplat_file_id_equals(left, right);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p", __func__, (const void *)left, (const void *)right);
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
