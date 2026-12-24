#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)
    #include <cplat/account/account_internal.h>

// cplat_internal_account_id_from_number は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
// 相手の識別の漏れが成功に見えないよう、動作を設定しない場合は失敗を返す。
MOCK_WEAK_IMPL(int, cplat_internal_account_id_from_number, uint32_t number, cplat_account_kind kind,
               cplat_account_id *id_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_account_id_from_number(number, kind, id_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s %u, %d, 0x%p", __func__, static_cast<unsigned int>(number), static_cast<int>(kind),
               (void *)id_out);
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
