#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/crt/file_id_internal.h>

// cplat_internal_file_id_from_handle は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
#if defined(PLATFORM_LINUX)
MOCK_WEAK_IMPL(int, cplat_internal_file_id_from_handle, int handle, cplat_file_id *id_out, cplat_error *detail_out)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_file_id_from_handle(handle, id_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %d, 0x%p, 0x%p", __func__, handle, (void *)id_out, (void *)detail_out);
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
#elif defined(PLATFORM_WINDOWS)
MOCK_WEAK_IMPL(int, cplat_internal_file_id_from_handle, HANDLE handle, cplat_file_id *id_out, cplat_error *detail_out)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_file_id_from_handle(handle, id_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p, 0x%p", __func__, (void *)handle, (void *)id_out, (void *)detail_out);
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
#endif /* PLATFORM_ */
