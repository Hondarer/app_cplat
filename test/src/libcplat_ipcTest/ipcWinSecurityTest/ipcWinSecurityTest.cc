#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #define _HAS_STD_BYTE 0
    #include <testfw.h>
    #include <mock_cplat.h>

    #include <cplat/account/account.h>
    #include <cplat/base/result.h>
    #include <cplat_ipc/ipc_win_security.h>

    #include "../cplat_ipc_test_alloc_inject.h"

    #include <algorithm>
    #include <memory>
    #include <mutex>
    #include <vector>

using testing::_;
using testing::AnyNumber;
using testing::AtLeast;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

namespace
{

class ipcWinSecurityTest : public ::testing::Test
{
};

// 現在のユーザーの SID の文字列の取得で、アカウントの取得に失敗した場合に、
// その結果コードを返し、SID の文字列を空にすることを確認する。
TEST_F(ipcWinSecurityTest, GetCurrentUserSidStringAccountFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char sid_text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x', '\0'};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - プロセスのトークンのユーザーの cplat_account_get_current() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int rc = cplat_ipc_internal_win_get_current_user_sid_string(sid_text, sizeof(sid_text), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - アカウントの取得の失敗の結果コードを返すこと。
    EXPECT_EQ('\0', sid_text[0]);     // [確認_異常系] - SID の文字列を空にすること。
}

// 作成ユーザーだけを許可するセキュリティ記述子の作成で、アカウントの取得に失敗した場合に、
// その結果コードを返し、セキュリティ記述子を返さないことを確認する。
TEST_F(ipcWinSecurityTest, MakeOwnerSecurityAccountFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    SECURITY_ATTRIBUTES attributes{};
    PSECURITY_DESCRIPTOR descriptor = reinterpret_cast<PSECURITY_DESCRIPTOR>(&attributes);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - プロセスのトークンのユーザーの cplat_account_get_current() が 1 回呼び出されること。
    // [Pre-Assert手順] - CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int rc = cplat_ipc_internal_win_make_owner_security(1, &attributes, &descriptor, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - アカウントの取得の失敗の結果コードを返すこと。
    EXPECT_EQ(nullptr, descriptor);   // [確認_異常系] - セキュリティ記述子を返さないこと。
}

// プロセスのユーザーの確認で、自身のトークンのユーザー情報の確保に失敗した場合に、
// CPLAT_ERR_OUT_OF_MEMORY を返すことを確認する。
TEST_F(ipcWinSecurityTest, VerifyProcessUserSelfTokenUserAllocationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_malloc(mock_cplat, "read_token_user", 1, record);
    // [Pre-Assert確認_異常系] - read_token_user() の中の cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の cplat_malloc() (自身のトークン) は NULL を返す。

    // Act
    const int rc = cplat_ipc_internal_win_verify_process_user(GetCurrentProcessId(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。
}

// プロセスのユーザーの確認で、相手のトークンのユーザー情報の確保に失敗した場合に、
// CPLAT_ERR_OUT_OF_MEMORY を返し、自身のトークンのユーザー情報を解放することを確認する。
TEST_F(ipcWinSecurityTest, VerifyProcessUserPeerTokenUserAllocationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    AllocationRecord record;

    // Pre-Assert
    fail_nth_malloc(mock_cplat, "read_token_user", 2, record);
    // [Pre-Assert確認_異常系] - read_token_user() の中の cplat_malloc() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - 2 回目の cplat_malloc() (相手のトークン) は NULL を返す。

    // Act
    const int rc = cplat_ipc_internal_win_verify_process_user(GetCurrentProcessId(), nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - 確保の失敗を CPLAT_ERR_OUT_OF_MEMORY で返すこと。

    // [確認_異常系] - 1 回目の cplat_malloc() (自身のトークン) が成功していること。
    EXPECT_EQ(1U, record.allocated.size());
    EXPECT_TRUE(all_allocations_freed_once(record)); // [確認_異常系] - 1 回目のバッファーが 1 回だけ解放されること。
}

} // namespace

#endif // PLATFORM_WINDOWS
