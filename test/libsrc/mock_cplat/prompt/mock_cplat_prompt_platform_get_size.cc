#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/prompt/prompt_platform.h>

// prompt_platform_get_size は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
MOCK_WEAK_IMPL(void, prompt_platform_get_size, int *cols_out, int *rows_out)
{
    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_call->prompt_platform_get_size(cols_out, rows_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p\n", __func__, (void *)cols_out, (void *)rows_out);
    }
}
