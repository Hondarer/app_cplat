#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_string_catalog_filter_source_get_info(const void *source, size_t source_size,
                                                              cplat_string_catalog_filter_source_info *info_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_filter_source_get_info)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_filter_source_get_info"));

    return real_fn(source, source_size, info_out);
}

MOCK_WEAK_IMPL(int, cplat_string_catalog_filter_source_get_info, const void *source, size_t source_size,
               cplat_string_catalog_filter_source_info *info_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_string_catalog_filter_source_get_info(source, source_size, info_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_string_catalog_filter_source_get_info(source, source_size, info_out);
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
