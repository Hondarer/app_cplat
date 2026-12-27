#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)
    #include <cplat/crt/owner_only_file_linux.h>

    #include <errno.h>

// cplat_internal_owner_only_file_protect は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
// 確認の漏れが成功に見えないよう、動作を設定しない場合は失敗を返す。
MOCK_WEAK_IMPL(int, cplat_internal_owner_only_file_protect, int fd)
{
    int mock_ret = ENOTSUP;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_owner_only_file_protect(fd);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %d", __func__, fd);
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

#endif /* PLATFORM_LINUX */
