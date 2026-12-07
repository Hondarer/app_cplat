#include <testfw.h>
#include <mock_cplat.h>
#include <mock_grp.h>
#include <mock_pwd.h>

#include <cplat/account/account.h>
#include <cplat/account/account_internal.h>
#include <cplat/account/account_token.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/base/result_internal.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>

#include <grp.h>
#include <pwd.h>
#include <sys/types.h>

using testing::_;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

#include "accountTokenLinuxTestSupport.h"

// 各確保 (2: トークン、3: 名前、4: ホーム、5: シェル、6: 補助グループ、7: 補助グループの再確保) の失敗で
// OUT_OF_MEMORY を返し、確保済みの領域をすべて解放することの確認
class accountTokenLinuxAllocationTest : public testing::TestWithParam<int>
{
};

INSTANTIATE_TEST_SUITE_P(allocation_index, accountTokenLinuxAllocationTest, testing::Values(2, 3, 4, 5, 6, 7));

TEST_P(accountTokenLinuxAllocationTest, from_id_returns_out_of_memory_and_releases_when_allocation_fails)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                         // [状態] - pwd の mock を用意する。
    NiceMock<Mock_grp> mock_grp;                         // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                     // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, GetParam()); // [状態] - パラメーターの番号の確保を失敗させる。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                 // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    ON_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillByDefault(Invoke(pwuid_found));
    // [状態] - getpwuid_r() から、uid 1234 の結果を設定して 0 を返すように既定動作を設定する。
    if (GetParam() == 7)
    {
        EXPECT_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _)).WillOnce(Invoke(grouplist_too_small));
        // [Pre-Assert確認_異常系] - 7 番目の確保の失敗では、getgrouplist() が 1 回だけ呼び出されること。
        // [Pre-Assert手順] - getgrouplist() から -1 と要素数 40 を返す。
    }
    else
    {
        ON_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _)).WillByDefault(Invoke(grouplist_three));
        // [状態] - getgrouplist() から、補助グループ 3 個を設定して 3 を返すように既定動作を設定する。
    }

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, &detail); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, token);                      // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);         // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(0, g_live_allocations); // [確認_異常系] - 確保した領域がすべて解放されること。
}
