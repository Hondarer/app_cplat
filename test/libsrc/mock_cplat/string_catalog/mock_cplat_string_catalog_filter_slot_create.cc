#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_string_catalog_filter_slot_create(
    const cplat_string_catalog *catalog, const cplat_string_catalog_filter_key_name *key_names, size_t key_name_count,
    const cplat_string_catalog_filter_category_names *category_names, size_t line_capacity, size_t line_size,
    cplat_string_catalog_filter_slot **slot_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_filter_slot_create)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_filter_slot_create"));

    return real_fn(catalog, key_names, key_name_count, category_names, line_capacity, line_size, slot_out);
}

MOCK_WEAK_IMPL(int, cplat_string_catalog_filter_slot_create, const cplat_string_catalog *catalog,
               const cplat_string_catalog_filter_key_name *key_names, size_t key_name_count,
               const cplat_string_catalog_filter_category_names *category_names, size_t line_capacity, size_t line_size,
               cplat_string_catalog_filter_slot **slot_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_string_catalog_filter_slot_create(
            catalog, key_names, key_name_count, category_names, line_capacity, line_size, slot_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_string_catalog_filter_slot_create(
            catalog, key_names, key_name_count, category_names, line_capacity, line_size, slot_out);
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
