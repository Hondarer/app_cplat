#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/prompt/prompt_platform.h>

// prompt_platform_read_line は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
MOCK_WEAK_IMPL(int, prompt_platform_read_line, prompt_platform_context *context, cplat_line_buffer *line,
               size_t max_size)
{
    int mock_ret = 0;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->prompt_platform_read_line(context, line, max_size);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, 0x%p, %zu", __func__, (void *)context, (void *)line, max_size);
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
