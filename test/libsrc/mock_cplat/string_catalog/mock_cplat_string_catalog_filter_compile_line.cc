#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_string_catalog_filter_compile_line(void *image, size_t image_size, size_t line_index,
                                                           const char *text,
                                                           cplat_string_catalog_filter_diagnostic *diagnostic_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_filter_compile_line)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_filter_compile_line"));

    return real_fn(image, image_size, line_index, text, diagnostic_out);
}

MOCK_WEAK_IMPL(int, cplat_string_catalog_filter_compile_line, void *image, size_t image_size, size_t line_index,
               const char *text, cplat_string_catalog_filter_diagnostic *diagnostic_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret =
            mock_call->cplat_string_catalog_filter_compile_line(image, image_size, line_index, text, diagnostic_out);
    }
    else
    {
        mock_ret =
            delegate_real_cplat_string_catalog_filter_compile_line(image, image_size, line_index, text, diagnostic_out);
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
