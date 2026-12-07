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

// accountLsaLogonFailureTest.cc と accountLsaTestSupport.h の宣言で共有する変数
BYTE g_profile_dummy[4] = {0U, 0U, 0U, 0U};
LogonCapture g_logon = {};
LsaCapture g_lsa = {};
const wchar_t *g_lookup_name = L"alice";
const wchar_t *g_lookup_domain = L"HOST";
const wchar_t *g_computer_name = L"host";
std::vector<std::vector<uint8_t>> g_zero_snapshots;
int g_calloc_calls = 0;
int g_calloc_fail_at = 0;

namespace
{

/** S-1-5-5-0-12345 (ログオン SID の例) の SID。 */
BYTE g_logon_sid[] = {1U, 2U, 0U, 0U, 0U, 0U, 0U, 5U, 5U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 57U, 48U, 0U, 0U};

} // namespace

// パスワードのログオンが成功し、LSA へ渡す各引数が仕様のとおりであることの確認
TEST(accountLsaTest, password_logon_passes_expected_arguments_to_lsa)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    HANDLE handle = kFilledHandle; // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaRegisterLogonProcess(_, _, _, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - LsaRegisterLogonProcess() が 1 回呼び出されること。
    EXPECT_CALL(mock_ntsecapi, LsaFreeReturnBuffer(_, _, _, Eq(static_cast<PVOID>(g_profile_dummy)))).Times(1);
    // [Pre-Assert確認_正常系] - 返されたプロファイルの領域が LsaFreeReturnBuffer() で 1 回解放されること。
    EXPECT_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, Eq(kLsaHandle))).Times(1);
    // [Pre-Assert確認_正常系] - LsaDeregisterLogonProcess() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - 主トークンの場合、CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, DuplicateTokenEx(_, _, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - 主トークンの場合、DuplicateTokenEx() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_password(
        "DOM\\alice", "secret", nullptr, &handle,
        &detail); // [手順] - "DOM\\alice" で cplat_internal_account_lsa_logon_password() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);            // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(kLsaToken, handle);               // [確認_正常系] - handle_out が LsaLogonUser() のトークンであること。
    EXPECT_EQ("cplat", g_lsa.process_name);     // [確認_正常系] - LSA への接続名が cplat であること。
    EXPECT_EQ("Negotiate", g_lsa.package_name); // [確認_正常系] - 認証パッケージの名前が Negotiate であること。
    EXPECT_EQ(
        kPackageId,
        g_logon.package_id); // [確認_正常系] - LsaLogonUser() へ渡る認証パッケージの番号が、検索で得た番号であること。
    EXPECT_EQ(Interactive, g_logon.logon_type); // [確認_正常系] - ログオンの種別が Interactive であること。
    EXPECT_EQ("cplat", g_logon.origin_name);    // [確認_正常系] - 発信元の名前が cplat であること。
    EXPECT_EQ("cplat", g_logon.source_name);    // [確認_正常系] - TOKEN_SOURCE の SourceName が cplat であること。
    EXPECT_EQ(
        kLuidLow,
        g_logon.source_luid_low); // [確認_正常系] - SourceIdentifier が AllocateLocallyUniqueId() の値であること。
    EXPECT_TRUE(g_logon.local_groups_is_null); // [確認_正常系] - LocalGroups が NULL であること。
    EXPECT_TRUE(g_logon.is_interactive);       // [確認_正常系] - 認証情報が KERB_INTERACTIVE_LOGON であること。
    EXPECT_EQ(static_cast<int>(KerbInteractiveLogon),
              g_logon.message_type);       // [確認_正常系] - MessageType が KerbInteractiveLogon であること。
    EXPECT_EQ(L"DOM", g_logon.first.text); // [確認_正常系] - LogonDomainName が DOM であること。
    EXPECT_EQ(6U,
              g_logon.first.length); // [確認_正常系] - LogonDomainName の Length が終端を含まない 6 [byte] であること。
    EXPECT_EQ(
        6U, g_logon.first.maximum_length); // [確認_正常系] - LogonDomainName の MaximumLength が 6 [byte] であること。
    EXPECT_EQ(L"alice", g_logon.second.text); // [確認_正常系] - UserName が alice であること。
    EXPECT_EQ(10U, g_logon.second.length);    // [確認_正常系] - UserName の Length が 10 [byte] であること。
    EXPECT_EQ(10U,
              g_logon.second.maximum_length);     // [確認_正常系] - UserName の MaximumLength が 10 [byte] であること。
    EXPECT_EQ(L"secret", g_logon.third.text);     // [確認_正常系] - Password が secret であること。
    EXPECT_EQ(12U, g_logon.third.length);         // [確認_正常系] - Password の Length が 12 [byte] であること。
    EXPECT_EQ(12U, g_logon.third.maximum_length); // [確認_正常系] - Password の MaximumLength が 12 [byte] であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 詳細がクリアされること。
    EXPECT_EQ(CPLAT_OK, detail.result);                // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    ASSERT_EQ(
        2U,
        g_zero_snapshots
            .size()); // [確認_正常系] - cplat_secure_zero() が UTF-16 のパスワードと認証情報の 2 回呼び出されること。
    EXPECT_EQ(14U,
              g_zero_snapshots[0]
                  .size()); // [確認_正常系] - 1 回目の消去が、終端を含む UTF-16 のパスワード 14 [byte] であること。
    EXPECT_EQ(g_logon.information_size,
              g_zero_snapshots[1].size()); // [確認_正常系] - 2 回目の消去が、認証情報の全体であること。
    EXPECT_EQ(g_logon.information,
              g_zero_snapshots[1]); // [確認_正常系] - 認証情報が LsaLogonUser() の後、消去の直前まで保たれること。
}

// 名前が UPN の場合に、全体をユーザー名とし、ドメイン名の長さを 0 にすることの確認
TEST(accountLsaTest, password_logon_passes_upn_with_empty_domain)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    HANDLE handle = nullptr;                                    // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_password(
        "alice@example.com", "secret", nullptr, &handle,
        nullptr); // [手順] - UPN で cplat_internal_account_lsa_logon_password() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);                      // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(L"", g_logon.first.text);                   // [確認_正常系] - LogonDomainName が空であること。
    EXPECT_EQ(0U, g_logon.first.length);                  // [確認_正常系] - LogonDomainName の Length が 0 であること。
    EXPECT_EQ(L"alice@example.com", g_logon.second.text); // [確認_正常系] - UserName が名前の全体であること。
}

// 名前に区切りがない場合に、ドメイン名を `.` にすることの確認
TEST(accountLsaTest, password_logon_uses_dot_domain_for_plain_name)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    HANDLE handle = nullptr;                                    // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_password(
        "alice", "secret", nullptr, &handle,
        nullptr); // [手順] - "alice" で cplat_internal_account_lsa_logon_password() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);          // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(L".", g_logon.first.text);      // [確認_正常系] - LogonDomainName が . であること。
    EXPECT_EQ(L"alice", g_logon.second.text); // [確認_正常系] - UserName が alice であること。
}

// logon_sid を指定した場合に、要素 1 個の TOKEN_GROUPS が LocalGroups として渡ることの確認
TEST(accountLsaTest, password_logon_passes_logon_sid_as_local_group)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    HANDLE handle = nullptr;                                    // [状態] - 出力先を用意する。
    const DWORD expected_attributes = SE_GROUP_MANDATORY | SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT |
                                      SE_GROUP_LOGON_ID; // [状態] - 期待する属性を求める。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_password(
        "alice", "secret", g_logon_sid, &handle,
        nullptr); // [手順] - logon_sid を指定して cplat_internal_account_lsa_logon_password() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);            // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_FALSE(g_logon.local_groups_is_null); // [確認_正常系] - LocalGroups が NULL でないこと。
    EXPECT_EQ(1U, g_logon.group_count);         // [確認_正常系] - グループの要素数が 1 であること。
    EXPECT_EQ(static_cast<PSID>(g_logon_sid),
              g_logon.group_sid); // [確認_正常系] - グループの SID が logon_sid であること。
    EXPECT_EQ(
        expected_attributes,
        g_logon
            .group_attributes); // [確認_正常系] - 属性が MANDATORY、ENABLED、ENABLED_BY_DEFAULT、LOGON_ID であること。
}

// S4U でドメイン名がコンピューター名と一致する場合に、MSV1_0 パッケージと MSV1_0_S4U_LOGON を使うことの確認
TEST(accountLsaTest, s4u_logon_uses_msv1_0_when_domain_matches_computer_name)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    g_lookup_domain = L"HOST"; // [状態] - LookupAccountSidW() がドメイン名 HOST を返す状態にする。
    g_computer_name = L"host"; // [状態] - コンピューター名が、大文字小文字の違うだけの host である状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = nullptr;                                                   // [状態] - 出力先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetComputerNameExW(_, _, _, ComputerNameNetBIOS, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - GetComputerNameExW() が ComputerNameNetBIOS を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CompareStringOrdinal(_, _, _, _, -1, _, -1, TRUE)).Times(1);
    // [Pre-Assert確認_正常系] - CompareStringOrdinal() が、大文字小文字を区別しない指定 (TRUE) で 1 回呼び出されること。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             nullptr); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(kLsaToken, handle);    // [確認_正常系] - handle_out が LsaLogonUser() のトークンであること。
    EXPECT_EQ(std::string(MSV1_0_PACKAGE_NAME),
              g_lsa.package_name);          // [確認_正常系] - 認証パッケージが MSV1_0 であること。
    EXPECT_EQ(Network, g_logon.logon_type); // [確認_正常系] - ログオンの種別が Network であること。
    EXPECT_EQ(static_cast<int>(MsV1_0S4ULogon),
              g_logon.message_type);           // [確認_正常系] - MessageType が MsV1_0S4ULogon であること。
    EXPECT_EQ(0U, g_logon.flags);              // [確認_正常系] - Flags が 0 であること。
    EXPECT_EQ(L"alice", g_logon.first.text);   // [確認_正常系] - UserPrincipalName がユーザー名 alice であること。
    EXPECT_EQ(10U, g_logon.first.length);      // [確認_正常系] - UserPrincipalName の Length が 10 [byte] であること。
    EXPECT_EQ(L"HOST", g_logon.second.text);   // [確認_正常系] - DomainName が HOST であること。
    EXPECT_EQ(8U, g_logon.second.length);      // [確認_正常系] - DomainName の Length が 8 [byte] であること。
    EXPECT_TRUE(g_logon.local_groups_is_null); // [確認_正常系] - LocalGroups が NULL であること。
    EXPECT_EQ(0U,
              g_zero_snapshots
                  .size()); // [確認_正常系] - パスワードを含まない S4U では、cplat_secure_zero() が呼び出されないこと。
}

// S4U でドメイン名がコンピューター名と一致しない場合に、Kerberos パッケージと KERB_S4U_LOGON を使うことの確認
TEST(accountLsaTest, s4u_logon_uses_kerberos_when_domain_differs_from_computer_name)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    g_lookup_domain = L"CORP"; // [状態] - LookupAccountSidW() がドメイン名 CORP を返す状態にする。
    g_computer_name = L"HOST"; // [状態] - コンピューター名が HOST である状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = nullptr;                                                   // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_s4u(
        &id, g_logon_sid, &handle,
        nullptr); // [手順] - logon_sid を指定して cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(std::string(MICROSOFT_KERBEROS_NAME_A),
              g_lsa.package_name);          // [確認_正常系] - 認証パッケージが Kerberos であること。
    EXPECT_EQ(Network, g_logon.logon_type); // [確認_正常系] - ログオンの種別が Network であること。
    EXPECT_EQ(static_cast<int>(KerbS4ULogon),
              g_logon.message_type);         // [確認_正常系] - MessageType が KerbS4ULogon であること。
    EXPECT_EQ(0U, g_logon.flags);            // [確認_正常系] - Flags が 0 であること。
    EXPECT_EQ(L"alice", g_logon.first.text); // [確認_正常系] - ClientUpn がユーザー名 alice であること。
    EXPECT_EQ(L"CORP", g_logon.second.text); // [確認_正常系] - ClientRealm が CORP であること。
    EXPECT_FALSE(
        g_logon.local_groups_is_null); // [確認_正常系] - logon_sid を指定したため、LocalGroups が NULL でないこと。
    EXPECT_EQ(static_cast<PSID>(g_logon_sid),
              g_logon.group_sid); // [確認_正常系] - グループの SID が logon_sid であること。
}

// 偽装トークンが返った場合に、DuplicateTokenEx() で主トークンに変え、元のハンドルを閉じることの確認
TEST(accountLsaTest, logon_converts_impersonation_token_to_primary)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    g_lsa.token_type = TokenImpersonation;                      // [状態] - 偽装トークンが返る状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = nullptr;                                                   // [状態] - 出力先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, DuplicateTokenEx(_, _, _, Eq(kLsaToken), Eq(static_cast<DWORD>(MAXIMUM_ALLOWED)),
                                               IsNull(), SecurityImpersonation, TokenPrimary, _))
        .Times(1);
    // [Pre-Assert確認_正常系] - DuplicateTokenEx() が MAXIMUM_ALLOWED、NULL、SecurityImpersonation、TokenPrimary を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLsaToken))).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - 元のトークンの CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             nullptr); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);  // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(kPrimaryToken, handle); // [確認_正常系] - handle_out が DuplicateTokenEx() の主トークンであること。
}

// DuplicateTokenEx() が失敗した場合に、元のハンドルを閉じて失敗を返すことの確認
TEST(accountLsaTest, logon_closes_token_when_duplicate_token_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    g_lsa.token_type = TokenImpersonation;                      // [状態] - 偽装トークンが返る状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    EXPECT_CALL(mock_windows, DuplicateTokenEx(_, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - DuplicateTokenEx() が 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateTokenEx() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLsaToken))).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - 元のトークンの CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             nullptr); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, handle);          // [確認_異常系] - handle_out に NULL が格納されること。
}

// GetTokenInformation(TokenType) が失敗した場合に、トークンを閉じて失敗を返すことの確認
TEST(accountLsaTest, logon_closes_token_when_token_type_query_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, _, TokenType, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetTokenInformation() が TokenType を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLsaToken))).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - トークンの CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             nullptr); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, handle);          // [確認_異常系] - handle_out に NULL が格納されること。
}

// LsaRegisterLogonProcess() が失敗した場合に PERMISSION_DENIED を返し、以降の LSA を呼び出さないことの確認
TEST(accountLsaTest, logon_returns_permission_denied_when_register_logon_process_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};  // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaRegisterLogonProcess(_, _, _, _, _, _))
        .WillOnce(Return(static_cast<NTSTATUS>(0xC0000061L)));
    // [Pre-Assert確認_異常系] - LsaRegisterLogonProcess() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaRegisterLogonProcess() から失敗の NTSTATUS を返す。
    EXPECT_CALL(mock_ntsecapi, LsaNtStatusToWinError(_, _, _, static_cast<NTSTATUS>(0xC0000061L)))
        .WillOnce(Return(static_cast<ULONG>(ERROR_PRIVILEGE_NOT_HELD)));
    // [Pre-Assert確認_異常系] - LsaNtStatusToWinError() が失敗の NTSTATUS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LsaNtStatusToWinError() から ERROR_PRIVILEGE_NOT_HELD を返す。
    EXPECT_CALL(mock_ntsecapi, LsaLookupAuthenticationPackage(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LsaLookupAuthenticationPackage() が呼び出されないこと。
    EXPECT_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - 接続できていないため、LsaDeregisterLogonProcess() が呼び出されないこと。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             &detail); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED,
              actual_ret);      // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(nullptr, handle); // [確認_異常系] - handle_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS,
              detail.domain); // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED,
              detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_PRIVILEGE_NOT_HELD),
              detail.code); // [確認_異常系] - 詳細の値が ERROR_PRIVILEGE_NOT_HELD であること。
}

// LsaLookupAuthenticationPackage() が失敗した場合に、既定の対応の結果コードを返し、接続を閉じることの確認
TEST(accountLsaTest, logon_deregisters_when_lookup_authentication_package_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};  // [状態] - 詳細へ値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_NOT_FOUND); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaLookupAuthenticationPackage(_, _, _, _, _, _))
        .WillOnce(Return(static_cast<NTSTATUS>(0xC0000034L)));
    // [Pre-Assert確認_異常系] - LsaLookupAuthenticationPackage() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaLookupAuthenticationPackage() から失敗の NTSTATUS を返す。
    EXPECT_CALL(mock_ntsecapi, LsaNtStatusToWinError(_, _, _, _)).WillOnce(Return(static_cast<ULONG>(ERROR_NOT_FOUND)));
    // [Pre-Assert確認_異常系] - LsaNtStatusToWinError() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaNtStatusToWinError() から ERROR_NOT_FOUND を返す。
    EXPECT_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, Eq(kLsaHandle))).Times(1);
    // [Pre-Assert確認_異常系] - LsaDeregisterLogonProcess() が 1 回呼び出されること。
    EXPECT_CALL(mock_ntsecapi, LsaLogonUser(_, _, _, _, _, _, _, _, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LsaLogonUser() が呼び出されないこと。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             &detail); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, handle);          // [確認_異常系] - handle_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS,
              detail.domain); // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NOT_FOUND),
              detail.code); // [確認_異常系] - 詳細の値が ERROR_NOT_FOUND であること。
}

// LookupAccountSidW() が ERROR_NONE_MAPPED の場合に NOT_FOUND を返し、LSA へ接続しないことの確認
TEST(accountLsaTest, s4u_logon_returns_not_found_when_account_is_not_mapped)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};  // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NONE_MAPPED)));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NONE_MAPPED を返す。
    EXPECT_CALL(mock_ntsecapi, LsaRegisterLogonProcess(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LsaRegisterLogonProcess() が呼び出されないこと。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             &detail); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, handle);                 // [確認_異常系] - handle_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS,
              detail.domain); // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED),
              detail.code); // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
}

// 認証情報の確保に失敗した場合に OUT_OF_MEMORY を返し、LSA へ接続しないことの確認
TEST(accountLsaTest, s4u_logon_returns_out_of_memory_when_information_allocation_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    g_calloc_fail_at = 1;                                       // [状態] - 1 回目の確保 (認証情報) を失敗させる。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaRegisterLogonProcess(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LsaRegisterLogonProcess() が呼び出されないこと。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, g_logon_sid, &handle,
                                             nullptr); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, handle);                     // [確認_異常系] - handle_out に NULL が格納されること。
}

// TOKEN_GROUPS の確保に失敗した場合に OUT_OF_MEMORY を返し、LSA の接続を閉じることの確認
TEST(accountLsaTest, s4u_logon_deregisters_when_token_groups_allocation_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    g_calloc_fail_at = 2;                                       // [状態] - 2 回目の確保 (TOKEN_GROUPS) を失敗させる。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, Eq(kLsaHandle))).Times(1);
    // [Pre-Assert確認_異常系] - LsaDeregisterLogonProcess() が 1 回呼び出されること。
    EXPECT_CALL(mock_ntsecapi, LsaLogonUser(_, _, _, _, _, _, _, _, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LsaLogonUser() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_s4u(
        &id, g_logon_sid, &handle,
        nullptr); // [手順] - logon_sid を指定して cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, handle);                     // [確認_異常系] - handle_out に NULL が格納されること。
}

// パスワードのログオンで認証情報が失敗した場合にも、パスワードを含む領域を消去することの確認
TEST(accountLsaTest, password_logon_zeroes_information_when_logon_user_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    HANDLE handle = kFilledHandle;                              // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaLogonUser(_, _, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(static_cast<NTSTATUS>(0xC000006DL)));
    // [Pre-Assert確認_異常系] - LsaLogonUser() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaLogonUser() から失敗の NTSTATUS を返す。
    EXPECT_CALL(mock_ntsecapi, LsaNtStatusToWinError(_, _, _, _))
        .WillOnce(Return(static_cast<ULONG>(ERROR_LOGON_FAILURE)));
    // [Pre-Assert確認_異常系] - LsaNtStatusToWinError() が 1 回呼び出されること。
    // [Pre-Assert手順] - LsaNtStatusToWinError() から ERROR_LOGON_FAILURE を返す。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_password(
        "alice", "secret", nullptr, &handle,
        nullptr); // [手順] - cplat_internal_account_lsa_logon_password() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED,
              actual_ret);                  // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(nullptr, handle);             // [確認_異常系] - handle_out に NULL が格納されること。
    EXPECT_EQ(2U, g_zero_snapshots.size()); // [確認_異常系] - UTF-16 のパスワードと認証情報の 2 つが消去されること。
}

// AllocateLocallyUniqueId() が失敗した場合に、LSA の接続を閉じて失敗を返すことの確認
TEST(accountLsaTest, s4u_logon_deregisters_when_allocate_locally_unique_id_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    EXPECT_CALL(mock_windows, AllocateLocallyUniqueId(_, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - AllocateLocallyUniqueId() が 1 回呼び出されること。
    // [Pre-Assert手順] - AllocateLocallyUniqueId() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, Eq(kLsaHandle))).Times(1);
    // [Pre-Assert確認_異常系] - LsaDeregisterLogonProcess() が 1 回呼び出されること。

    // Act
    int actual_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                             nullptr); // [手順] - cplat_internal_account_lsa_logon_s4u() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, handle);          // [確認_異常系] - handle_out に NULL が格納されること。
}

// S4U の識別子が GROUP の場合に INVALID_ARGUMENT を返し、handle_out を書き換えないことの確認
TEST(accountLsaTest, s4u_logon_returns_invalid_argument_when_id_is_group)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                                     // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat);                // [状態] - LSA が成功する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    id.kind = static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_GROUP);                 // [状態] - 種別を GROUP にする。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_account_lsa_logon_s4u(&id, nullptr, &handle,
                                                          nullptr); // [手順] - GROUP の識別子を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);            // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(kFilledHandle, handle); // [確認_異常系] - handle_out が書き換えられないこと。
}

// S4U の引数 (id、handle_out) が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLsaTest, s4u_logon_returns_invalid_argument_when_id_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    HANDLE handle = kFilledHandle;                                             // [状態] - 出力先へ値を入れる。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。

    // Act
    int null_id_ret = cplat_internal_account_lsa_logon_s4u(nullptr, nullptr, &handle,
                                                           nullptr); // [手順] - id に nullptr を指定して呼び出す。
    int null_handle_ret =
        cplat_internal_account_lsa_logon_s4u(&id, nullptr, nullptr,
                                             nullptr); // [手順] - handle_out に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              null_id_ret); // [確認_異常系] - id が NULL の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              null_handle_ret); // [確認_異常系] - handle_out が NULL の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(kFilledHandle, handle); // [確認_異常系] - handle_out が書き換えられないこと。
}

// パスワードのログオンの引数が不正な場合 (name が空、password が NULL、ドメイン名が空) に INVALID_ARGUMENT を返すことの確認
TEST(accountLsaTest, password_logon_returns_invalid_argument_for_invalid_arguments)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                        // [状態] - windows の mock を用意する。
    NiceMock<Mock_ntsecapi> mock_ntsecapi;                      // [状態] - ntsecapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                            // [状態] - cplat の mock を用意する。
    setup_lsa_success(mock_windows, mock_ntsecapi, mock_cplat); // [状態] - LSA が成功する状態にする。
    HANDLE handle = kFilledHandle;                              // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_ntsecapi, LsaRegisterLogonProcess(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - LsaRegisterLogonProcess() が呼び出されないこと。

    // Act
    int empty_name_ret =
        cplat_internal_account_lsa_logon_password("", "secret", nullptr, &handle,
                                                  nullptr); // [手順] - name に空文字を指定して呼び出す。
    int null_password_ret =
        cplat_internal_account_lsa_logon_password("alice", nullptr, nullptr, &handle,
                                                  nullptr); // [手順] - password に nullptr を指定して呼び出す。
    int empty_domain_ret =
        cplat_internal_account_lsa_logon_password("\\alice", "secret", nullptr, &handle,
                                                  nullptr); // [手順] - "\\alice" を指定して呼び出す。
    int empty_user_ret = cplat_internal_account_lsa_logon_password("DOM\\", "secret", nullptr, &handle,
                                                                   nullptr); // [手順] - "DOM\\" を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              empty_name_ret); // [確認_異常系] - name が空の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              null_password_ret); // [確認_異常系] - password が NULL の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              empty_domain_ret); // [確認_異常系] - ドメイン名が空の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              empty_user_ret); // [確認_異常系] - ユーザー名が空の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

#endif /* PLATFORM_WINDOWS */
