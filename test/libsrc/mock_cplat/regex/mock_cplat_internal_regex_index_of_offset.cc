#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>
#include <cplat/regex/regex_utf8.h>

// cplat_internal_regex_index_of_offset は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
MOCK_WEAK_IMPL(bool, cplat_internal_regex_index_of_offset, const std::vector<std::size_t> &offsets, std::size_t offset,
               std::size_t &index_out)
{
    bool mock_ret = false;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_regex_index_of_offset(offsets, offset, index_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %zu", __func__, offset);
        if (getTraceLevel() >= TRACE_DETAIL)
        {
            printf(" -> %d\n", static_cast<int>(mock_ret));
        }
        else
        {
            printf("\n");
        }
    }

    return mock_ret;
}
