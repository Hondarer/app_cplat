#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_string_catalog_filter_decompile_line(const void *image, size_t image_size, size_t line_index,
                                                             char *dest, size_t dest_size)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_filter_decompile_line)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_filter_decompile_line"));

    return real_fn(image, image_size, line_index, dest, dest_size);
}

MOCK_WEAK_IMPL(int, cplat_string_catalog_filter_decompile_line, const void *image, size_t image_size, size_t line_index,
               char *dest, size_t dest_size)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret =
            mock_call->cplat_string_catalog_filter_decompile_line(image, image_size, line_index, dest, dest_size);
    }
    else
    {
        mock_ret =
            delegate_real_cplat_string_catalog_filter_decompile_line(image, image_size, line_index, dest, dest_size);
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
