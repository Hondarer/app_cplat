#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>
    #include <mock_ntsecapi.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/base/result_internal.h>

using testing::_;
using testing::Eq;
using testing::Invoke;
using testing::IsNull;
using testing::NiceMock;
using testing::Return;

    #include "accountLsaTestSupport.h"

/** LsaLogonUser() の失敗の種類。 */
struct LogonFailureCase
{
    DWORD win_error;  /**< LsaNtStatusToWinError() が返す値。 */
    int expected_ret; /**< 期待する結果コード。0 の場合は既定の対応。 */
};

void PrintTo(const LogonFailureCase &, std::ostream *);

void PrintTo(const LogonFailureCase &value, std::ostream *stream)
{
    *stream << "win_error: " << value.win_error << ", expected_ret: " << value.expected_ret;
}

class accountLsaLogonFailureTest : public testing::TestWithParam<LogonFailureCase>
{
};

INSTANTIATE_TEST_SUITE_P(logon_failure, accountLsaLogonFailureTest,
                         testing::Values(LogonFailureCase{ERROR_LOGON_FAILURE, CPLAT_ERR_PERMISSION_DENIED},
                                         LogonFailureCase{ERROR_NO_SUCH_USER, CPLAT_ERR_NOT_FOUND},
                                         LogonFailureCase{ERROR_ACCOUNT_RESTRICTION, 0}));

// LsaLogonUser() の失敗 3 通り (ERROR_LOGON_FAILURE、ERROR_NO_SUCH_USER、そのほか) の結果コードと、接続の解放の確認
TEST_P(accountLsaLogonFailureTest, logon_maps_lsa_logon_user_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    const LogonFailureCase param = GetParam();                                 // [状態] - パラメーターを取り出す。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};  // [状態] - 詳細へ値を入れる。
    int expected_ret = param.expected_ret;                                     // [状態] - 期待する結果コードを求める。
    if (expected_ret == 0)
    {
        expected_ret = cplat_internal_result_from_windows_error(param.win_error);
    }

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LsaLogonUser() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaLogonUser() から失敗の NTSTATUS を返す。
    EXPECT_CALL(mock_ntsecapi, LsaLogonUser(_, _, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(static_cast<NTSTATUS>(0xC000006DL)));
    // [Pre-Assert確認_異常系] - LsaNtStatusToWinError() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaNtStatusToWinError() からパラメーターの値を返す。
    EXPECT_CALL(mock_ntsecapi, LsaNtStatusToWinError(_, _, _, _)).WillOnce(Return(static_cast<ULONG>(param.win_error)));
    // [Pre-Assert確認_異常系] - LsaDeregisterLogonProcess() が 1 回呼び出されること。
    EXPECT_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, Eq(kLsaHandle))).Times(1);
    // [Pre-Assert確認_異常系] - プロファイルがないため、LsaFreeReturnBuffer() が呼び出されないこと。
    EXPECT_CALL(mock_ntsecapi, LsaFreeReturnBuffer(_, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             &detail); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が期待する結果コードであること。
    EXPECT_EQ(nullptr, handle);          // [確認_異常系] - handle_out に NULL が格納されること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが戻り値と等しいこと。
    // [確認_異常系] - 詳細の値がパラメーターの値であること。
    EXPECT_EQ(static_cast<unsigned long>(param.win_error), detail.code);
}

#endif /* PLATFORM_WINDOWS */
