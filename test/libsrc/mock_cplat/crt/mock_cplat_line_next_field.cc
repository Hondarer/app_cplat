#include <testfw.h>
#include <mock_cplat.h>

int delegate_real_cplat_line_next_field(char **cursor, char **field_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_line_next_field)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_line_next_field"));

    return real_fn(cursor, field_out);
}

MOCK_WEAK_IMPL(int, cplat_line_next_field, char **cursor, char **field_out)
{
    int mock_ret = -1;

    if (_mock_cplat != nullptr)
    {
        mock_ret = _mock_cplat->cplat_line_next_field(cursor, field_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_line_next_field(cursor, field_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p", __func__, (void *)cursor, (void *)field_out);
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
