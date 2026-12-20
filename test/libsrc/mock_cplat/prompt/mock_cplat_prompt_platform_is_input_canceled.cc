#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/prompt/prompt_platform.h>

// prompt_platform_is_input_canceled は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
MOCK_WEAK_IMPL(int, prompt_platform_is_input_canceled, const prompt_platform_context *context)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->prompt_platform_is_input_canceled(context);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p", __func__, (const void *)context);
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
