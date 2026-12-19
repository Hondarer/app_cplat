#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_string_catalog_filter_compile(const char *lines, size_t line_count, size_t line_size,
                                                      size_t line_capacity, void *image_out, size_t image_size,
                                                      cplat_string_catalog_filter_diagnostic *diagnostics,
                                                      size_t diagnostic_capacity, size_t *invalid_count_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_string_catalog_filter_compile)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_string_catalog_filter_compile"));

    return real_fn(lines, line_count, line_size, line_capacity, image_out, image_size, diagnostics, diagnostic_capacity,
                   invalid_count_out);
}

MOCK_WEAK_IMPL(int, cplat_string_catalog_filter_compile, const char *lines, size_t line_count, size_t line_size,
               size_t line_capacity, void *image_out, size_t image_size,
               cplat_string_catalog_filter_diagnostic *diagnostics, size_t diagnostic_capacity,
               size_t *invalid_count_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_string_catalog_filter_compile(lines, line_count, line_size, line_capacity,
                                                                    image_out, image_size, diagnostics,
                                                                    diagnostic_capacity, invalid_count_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_string_catalog_filter_compile(lines, line_count, line_size, line_capacity,
                                                                     image_out, image_size, diagnostics,
                                                                     diagnostic_capacity, invalid_count_out);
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
