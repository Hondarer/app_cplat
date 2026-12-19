#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_string_catalog_filter_slot_get_line_error(cplat_string_catalog_filter_slot *slot,
                                                                  size_t line_index,
                                                                  cplat_string_catalog_filter_line_error *error_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_filter_slot_get_line_error)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_filter_slot_get_line_error"));

    return real_fn(slot, line_index, error_out);
}

MOCK_WEAK_IMPL(int, cplat_string_catalog_filter_slot_get_line_error, cplat_string_catalog_filter_slot *slot,
               size_t line_index, cplat_string_catalog_filter_line_error *error_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_string_catalog_filter_slot_get_line_error(slot, line_index, error_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_string_catalog_filter_slot_get_line_error(slot, line_index, error_out);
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
