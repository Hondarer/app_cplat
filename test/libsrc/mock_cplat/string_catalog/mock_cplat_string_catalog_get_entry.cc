#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

const cplat_string_catalog_entry *delegate_real_cplat_string_catalog_get_entry(const cplat_string_catalog *catalog,
                                                                               int string_key)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_get_entry)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_get_entry"));

    return real_fn(catalog, string_key);
}

MOCK_WEAK_IMPL(const cplat_string_catalog_entry *, cplat_string_catalog_get_entry, const cplat_string_catalog *catalog,
               int string_key)
{
    const cplat_string_catalog_entry *mock_ret = nullptr;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_string_catalog_get_entry(catalog, string_key);
    }
    else
    {
        mock_ret = delegate_real_cplat_string_catalog_get_entry(catalog, string_key);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %d", __func__, (const void *)catalog, string_key);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> 0x%p\n", (const void *)mock_ret);
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
