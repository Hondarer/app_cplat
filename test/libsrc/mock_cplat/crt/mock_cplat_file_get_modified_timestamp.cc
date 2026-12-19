#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

int delegate_real_cplat_file_get_modified_timestamp(const cplat_file *file, cplat_utc_time *timestamp_out,
                                                    cplat_error *detail_out)
{
    static auto real_fn = reinterpret_cast<decltype(&cplat_file_get_modified_timestamp)>(
        resolveSharedSymbolOrExit(kLibCplatName, "cplat_file_get_modified_timestamp"));

    return real_fn(file, timestamp_out, detail_out);
}

MOCK_WEAK_IMPL(int, cplat_file_get_modified_timestamp, const cplat_file *file, cplat_utc_time *timestamp_out,
               cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_file_get_modified_timestamp(file, timestamp_out, detail_out);
    }
    else
    {
        mock_ret = delegate_real_cplat_file_get_modified_timestamp(file, timestamp_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p", __func__, (const void *)file);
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
