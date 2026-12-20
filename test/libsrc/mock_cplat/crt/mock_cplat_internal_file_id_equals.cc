#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/crt/file_id_internal.h>

// cplat_internal_file_id_equals は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
MOCK_WEAK_IMPL(int, cplat_internal_file_id_equals, const cplat_file_id *left, const cplat_file_id *right)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_file_id_equals(left, right);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p", __func__, (const void *)left, (const void *)right);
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
