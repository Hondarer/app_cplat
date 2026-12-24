#include <testfw.h>
#include <mock_instance.h>
#include <mock_cplat.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/account/security_windows.h>

// cplat_internal_account_id_from_token は libcplat の既定可視性 hidden により共有ライブラリから非公開のため、
// 実関数への既定委譲は行わない。各テストが ON_CALL で動作を設定する。
// 保護の設定と確認の漏れが成功に見えないよう、動作を設定しない場合は失敗を返す。
MOCK_WEAK_IMPL(int, cplat_internal_account_id_from_token, HANDLE token, cplat_account_kind kind,
               cplat_account_id *id_out, cplat_error *detail_out)
{
    int mock_ret = CPLAT_ERR_UNKNOWN;

    if (auto mock_call = TESTFW_MOCK_ACQUIRE(_mock_cplat); mock_call)
    {
        mock_ret = mock_call->cplat_internal_account_id_from_token(token, kind, id_out, detail_out);
    }

    if (getTraceLevel() > TRACE_NONE)
    {
        printf("  > %s 0x%p, %d, 0x%p, 0x%p", __func__, (void *)token, (int)kind, (void *)id_out, (void *)detail_out);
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

#endif /* PLATFORM_WINDOWS */
