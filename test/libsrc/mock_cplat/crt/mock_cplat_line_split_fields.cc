#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_line_split_fields(char *line, char **fields, size_t fields_capacity, size_t *field_count_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_line_split_fields)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_line_split_fields"));

    return real_fn(line, fields, fields_capacity, field_count_out);
}

MOCK_WEAK_IMPL(int, cplat_line_split_fields, char *line, char **fields, size_t fields_capacity, size_t *field_count_out)
{
    int mock_ret = -1;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_line_split_fields(line, fields, fields_capacity, field_count_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_line_split_fields(line, fields, fields_capacity, field_count_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p, %zu, 0x%p", __func__, (void *)line, (void *)fields, fields_capacity,
               (void *)field_count_out);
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
