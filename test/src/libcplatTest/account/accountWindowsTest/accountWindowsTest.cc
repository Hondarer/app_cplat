#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstring>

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
using testing::StrEq;

namespace
{

/** make_filled_id() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** S-1-5-18 (SYSTEM) の SID。 */
const BYTE kSystemSid[] = {1U, 1U, 0U, 0U, 0U, 0U, 0U, 5U, 18U, 0U, 0U, 0U};

/** S-1-5-21-1-2-3-513 の SID。 */
const BYTE kDomainGroupSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U, 0U, 1U, 0U,
                                0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 1U, 2U, 0U, 0U};

/** S-1-5-21-1-2-3-1001 の SID。 */
const BYTE kDomainUserSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                               0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 233U, 3U, 0U, 0U};

/** OpenProcessToken() の mock が返すトークンのハンドル (偽の値。閉じる対象は CloseHandle() の mock が受ける)。 */
HANDLE const kProcessToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1001U));

/** OpenThreadToken() の mock が返すトークンのハンドル (偽の値)。 */
HANDLE const kThreadToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1002U));

/** 識別子をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
cplat_account_id make_filled_id()
{
    cplat_account_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_account_id &id)
{
    cplat_account_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** SID のバイト列から、USER の識別子を作る。 */
cplat_account_id make_sid_id(const BYTE *sid, size_t size)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_sid_bytes(sid, size, CPLAT_ACCOUNT_KIND_USER, &id);

    return id;
}

/** OpenProcessToken() の mock の動作。プロセスのトークンを設定して TRUE を返す。 */
BOOL open_process_token_ok(const char *, int, const char *, HANDLE, DWORD, PHANDLE token)
{
    *token = kProcessToken;

    return TRUE;
}

/** OpenThreadToken() の mock の動作。スレッドのトークンを設定して TRUE を返す。 */
BOOL open_thread_token_ok(const char *, int, const char *, HANDLE, DWORD, BOOL, PHANDLE token)
{
    *token = kThreadToken;

    return TRUE;
}

/** GetTokenInformation() の mock の動作。TokenUser に S-1-5-18 を設定して TRUE を返す。 */
BOOL get_token_user(const char *, int, const char *, HANDLE, TOKEN_INFORMATION_CLASS, LPVOID info, DWORD, PDWORD)
{
    TOKEN_USER *user = static_cast<TOKEN_USER *>(info);

    user->User.Sid = const_cast<BYTE *>(kSystemSid);
    user->User.Attributes = 0U;

    return TRUE;
}

/** GetTokenInformation() の mock の動作。TokenPrimaryGroup に S-1-5-21-1-2-3-513 を設定して TRUE を返す。 */
BOOL get_token_primary_group(const char *, int, const char *, HANDLE, TOKEN_INFORMATION_CLASS, LPVOID info, DWORD,
                             PDWORD)
{
    TOKEN_PRIMARY_GROUP *group = static_cast<TOKEN_PRIMARY_GROUP *>(info);

    group->PrimaryGroup = const_cast<BYTE *>(kDomainGroupSid);

    return TRUE;
}

/**
 *  LookupAccountNameW() の mock の動作。SID、ドメイン名、種別を設定して TRUE を返す。
 *  実機と同じく、成功したときは SID の容量 (sid_size) を更新しない。
 */
BOOL fill_lookup_name(PSID sid, LPDWORD sid_size, LPWSTR domain, LPDWORD domain_size, PSID_NAME_USE use,
                      SID_NAME_USE sid_type, const BYTE *sid_data, size_t sid_data_size)
{
    (void)sid_size;
    std::memcpy(sid, sid_data, sid_data_size);
    wcscpy_s(domain, *domain_size, L"HOST");
    *domain_size = 4U;
    *use = sid_type;

    return TRUE;
}

/** LookupAccountSidW() の mock の動作。名前、ドメイン名、種別 (SidTypeUser) を設定して TRUE を返す。 */
BOOL fill_lookup_sid(LPWSTR name, LPDWORD name_size, LPWSTR domain, LPDWORD domain_size, PSID_NAME_USE use,
                     const wchar_t *account_name, const wchar_t *domain_name)
{
    wcscpy_s(name, *name_size, account_name);
    *name_size = static_cast<DWORD>(wcslen(account_name));
    wcscpy_s(domain, *domain_size, domain_name);
    *domain_size = static_cast<DWORD>(wcslen(domain_name));
    *use = SidTypeUser;

    return TRUE;
}

} // namespace

// REAL で、プロセスのトークンの TokenUser から USER を取得できることの確認
TEST(accountWindowsTest, get_current_reads_user_from_process_token_for_real)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kSystemSid, sizeof(kSystemSid), CPLAT_ACCOUNT_KIND_USER,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenProcessToken() が TOKEN_QUERY を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から、プロセスのトークンを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), _))
        .WillOnce(Invoke(open_process_token_ok));
    // [Pre-Assert確認_正常系] - OpenThreadToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - GetTokenInformation() が TokenUser を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、S-1-5-18 の TOKEN_USER を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kProcessToken, TokenUser, _, _, _))
        .WillOnce(Invoke(get_token_user));
    // [Pre-Assert確認_正常系] - kProcessToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kProcessToken)).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_REAL を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// REAL で、プロセスのトークンの TokenPrimaryGroup から GROUP を取得できることの確認
TEST(accountWindowsTest, get_current_reads_group_from_process_token_for_real)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kDomainGroupSid, sizeof(kDomainGroupSid), CPLAT_ACCOUNT_KIND_GROUP,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenProcessToken() が TOKEN_QUERY を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から、プロセスのトークンを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), _))
        .WillOnce(Invoke(open_process_token_ok));
    // [Pre-Assert確認_正常系] - OpenThreadToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - GetTokenInformation() が TokenPrimaryGroup を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、S-1-5-21-1-2-3-513 の TOKEN_PRIMARY_GROUP を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kProcessToken, TokenPrimaryGroup, _, _, _))
        .WillOnce(Invoke(get_token_primary_group));
    // [Pre-Assert確認_正常系] - kProcessToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kProcessToken)).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_GROUP, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP、CPLAT_ACCOUNT_CURRENT_REAL を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// EFFECTIVE で、スレッドのトークンがある場合にそのトークンから取得し、閉じることの確認
TEST(accountWindowsTest, get_current_uses_thread_token_for_effective)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kSystemSid, sizeof(kSystemSid), CPLAT_ACCOUNT_KIND_USER,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenThreadToken() が TOKEN_QUERY と TRUE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenThreadToken() から、スレッドのトークンを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), TRUE, _))
        .WillOnce(Invoke(open_thread_token_ok));
    // [Pre-Assert確認_正常系] - OpenProcessToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - GetTokenInformation() が TokenUser を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、S-1-5-18 の TOKEN_USER を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kThreadToken, TokenUser, _, _, _))
        .WillOnce(Invoke(get_token_user));
    // [Pre-Assert確認_正常系] - kThreadToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kThreadToken)).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_EFFECTIVE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// EFFECTIVE で、スレッドのトークンがない (ERROR_NO_TOKEN) 場合にプロセスのトークンへ切り替え、閉じることの確認
TEST(accountWindowsTest, get_current_falls_back_to_process_token_when_thread_has_no_token)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kSystemSid, sizeof(kSystemSid), CPLAT_ACCOUNT_KIND_USER,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenThreadToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - OpenThreadToken() から FALSE を返す。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NO_TOKEN を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NO_TOKEN)));
    // [Pre-Assert確認_正常系] - OpenProcessToken() が TOKEN_QUERY を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から、プロセスのトークンを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), _))
        .WillOnce(Invoke(open_process_token_ok));
    // [Pre-Assert確認_正常系] - GetTokenInformation() が TokenUser を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、S-1-5-18 の TOKEN_USER を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kProcessToken, TokenUser, _, _, _))
        .WillOnce(Invoke(get_token_user));
    // [Pre-Assert確認_正常系] - kProcessToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kProcessToken)).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_EFFECTIVE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// EFFECTIVE で、スレッドのトークンの取得が ERROR_NO_TOKEN 以外で失敗した場合に失敗し、プロセスのトークンへ切り替えないことの確認
TEST(accountWindowsTest, get_current_fails_when_thread_token_error_is_not_no_token)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenThreadToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - OpenThreadToken() から FALSE を返す。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_正常系] - OpenProcessToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_EFFECTIVE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// REAL で、プロセスのトークンを開けない場合に失敗することの確認
TEST(accountWindowsTest, get_current_fails_when_open_process_token_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - OpenProcessToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から FALSE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_REAL を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// GetTokenInformation() が失敗した場合に失敗し、トークンを閉じることの確認
TEST(accountWindowsTest, get_current_closes_token_when_get_token_information_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenProcessToken() が TOKEN_QUERY を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から、プロセスのトークンを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), _))
        .WillOnce(Invoke(open_process_token_ok));
    // [Pre-Assert確認_異常系] - GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kProcessToken, TokenUser, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - kProcessToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kProcessToken)).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_REAL を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// EFFECTIVE のスレッドのトークンで GetTokenInformation() が失敗した場合に、スレッドのトークンを閉じることの確認
TEST(accountWindowsTest, get_current_closes_thread_token_when_get_token_information_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenThreadToken() が TOKEN_QUERY と TRUE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenThreadToken() から、スレッドのトークンを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), TRUE, _))
        .WillOnce(Invoke(open_thread_token_ok));
    // [Pre-Assert確認_異常系] - GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kThreadToken, TokenPrimaryGroup, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - kThreadToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kThreadToken)).WillOnce(Return(TRUE));

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_GROUP, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP、CPLAT_ACCOUNT_CURRENT_EFFECTIVE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// kind に CPLAT_ACCOUNT_KIND_NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_current_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - OpenProcessToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - OpenThreadToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_NONE, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// which に未定義の値 3 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_current_returns_invalid_argument_when_which_is_undefined)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - OpenProcessToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - OpenThreadToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, static_cast<cplat_account_current>(3), &id,
        &detail); // [手順] - which に未定義の値 3 を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// id_out に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_current_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - OpenProcessToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - OpenThreadToken() が呼び出されないこと。
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, nullptr,
        &detail); // [手順] - id_out に nullptr を指定して cplat_account_get_current() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// SidTypeUser を USER として求められることの確認
TEST(accountWindowsTest, lookup_name_returns_user_for_sid_type_user)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kSystemSid, sizeof(kSystemSid), CPLAT_ACCOUNT_KIND_USER,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountNameW() が NULL のシステム名と "alice" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、SID と種別 SidTypeUser を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeUser, kSystemSid,
                                        sizeof(kSystemSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// 種別が SidTypeWellKnownGroup の LocalSystem (S-1-5-18) を USER として求められることの確認
TEST(accountWindowsTest, lookup_name_returns_user_for_local_system_well_known_group)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kSystemSid, sizeof(kSystemSid), CPLAT_ACCOUNT_KIND_USER,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountNameW() が NULL のシステム名と "SYSTEM" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、LocalSystem の SID と種別 SidTypeWellKnownGroup を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"SYSTEM"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeWellKnownGroup, kSystemSid,
                                        sizeof(kSystemSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "SYSTEM", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// 不正な形の SID が返された場合に CPLAT_ERR_UNKNOWN を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_unknown_when_sid_is_invalid)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};               // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    static const BYTE kInvalidSid[8] = {0U}; // [状態] - 版が 0 の不正な形の SID を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountNameW() が NULL のシステム名と "alice" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、不正な形の SID と種別 SidTypeUser を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeUser, kInvalidSid,
                                        sizeof(kInvalidSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_TRUE(is_filled_id(id));            // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// SidTypeGroup を GROUP として求められることの確認
TEST(accountWindowsTest, lookup_name_returns_group_for_sid_type_group)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kDomainGroupSid, sizeof(kDomainGroupSid), CPLAT_ACCOUNT_KIND_GROUP,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountNameW() が NULL のシステム名と "alice" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、SID と種別 SidTypeGroup を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeGroup, kDomainGroupSid,
                                        sizeof(kDomainGroupSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_GROUP, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// SidTypeAlias を GROUP として求められることの確認
TEST(accountWindowsTest, lookup_name_returns_group_for_sid_type_alias)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kDomainGroupSid, sizeof(kDomainGroupSid), CPLAT_ACCOUNT_KIND_GROUP,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountNameW() が NULL のシステム名と "alice" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、SID と種別 SidTypeAlias を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeAlias, kDomainGroupSid,
                                        sizeof(kDomainGroupSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_GROUP, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// SidTypeWellKnownGroup を GROUP として求められることの確認
TEST(accountWindowsTest, lookup_name_returns_group_for_sid_type_well_known_group)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_sid_bytes(kDomainGroupSid, sizeof(kDomainGroupSid), CPLAT_ACCOUNT_KIND_GROUP,
                                             &expected); // [状態] - 期待する識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountNameW() が NULL のシステム名と "alice" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、SID と種別 SidTypeWellKnownGroup を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeWellKnownGroup, kDomainGroupSid,
                                        sizeof(kDomainGroupSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_GROUP, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が期待する識別子であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// USER を求めて種別が GROUP の場合に NOT_FOUND と ERROR_NONE_MAPPED を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_not_found_when_user_is_requested_for_group)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、種別 SidTypeGroup を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeGroup, kDomainGroupSid,
                                        sizeof(kDomainGroupSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED), detail.code);
}

// 種別が SidTypeWellKnownGroup の LocalSystem (S-1-5-18) に GROUP を求めると NOT_FOUND と ERROR_NONE_MAPPED を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_not_found_when_group_is_requested_for_local_system)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、LocalSystem の SID と種別 SidTypeWellKnownGroup を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"SYSTEM"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeWellKnownGroup, kSystemSid,
                                        sizeof(kSystemSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "SYSTEM", CPLAT_ACCOUNT_KIND_GROUP, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED), detail.code);
}

// GROUP を求めて種別が USER の場合に NOT_FOUND と ERROR_NONE_MAPPED を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_not_found_when_group_is_requested_for_user)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、種別 SidTypeUser を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeUser, kDomainGroupSid,
                                        sizeof(kDomainGroupSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_GROUP, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED), detail.code);
}

// 種別が SidTypeComputer の場合に NOT_FOUND と ERROR_NONE_MAPPED を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_not_found_when_sid_type_is_computer)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から、種別 SidTypeComputer を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, int, const char *, LPCWSTR, LPCWSTR, PSID sid, LPDWORD sid_size, LPWSTR domain,
               LPDWORD domain_size, PSID_NAME_USE use)
            {
                return fill_lookup_name(sid, sid_size, domain, domain_size, use, SidTypeComputer, kDomainGroupSid,
                                        sizeof(kDomainGroupSid));
            }));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED), detail.code);
}

// LookupAccountNameW() が ERROR_NONE_MAPPED で失敗した場合に NOT_FOUND を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_not_found_when_none_mapped)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から FALSE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"nobody_such"), _, _, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NONE_MAPPED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NONE_MAPPED)));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "nobody_such", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - 該当のない名前を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED), detail.code);
}

// LookupAccountNameW() が ERROR_NONE_MAPPED 以外で失敗した場合に既定の対応の結果コードを返すことの確認
TEST(accountWindowsTest, lookup_name_reports_default_mapping_for_other_errors)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountNameW() から FALSE を返す。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, IsNull(), StrEq(L"alice"), _, _, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - LookupAccountNameW() が ERROR_ACCESS_DENIED で失敗する状態で cplat_account_lookup_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// 名前が不正な UTF-8 の場合に INVALID_ENCODING を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_invalid_encoding_when_name_is_not_utf8)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};            // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const char kInvalidUtf8[] = "\xC3\x28"; // [状態] - 不正な UTF-8 の名前を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_lookup_name(
        kInvalidUtf8, CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - 不正な UTF-8 の名前を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_invalid_argument_when_name_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_lookup_name(
        nullptr, CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - name に nullptr を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name に空文字列の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_invalid_argument_when_name_is_empty)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_lookup_name(
        "", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - name に空文字列を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// kind に CPLAT_ACCOUNT_KIND_NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_NONE, &id,
        &detail); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// id_out に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, lookup_name_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountNameW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountNameW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, nullptr,
        &detail); // [手順] - id_out に nullptr を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// 名前を「ドメイン\名前」で返すことの確認
TEST(accountWindowsTest, get_name_returns_domain_and_name)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountSidW() が NULL のシステム名を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から、名前 "alice"、ドメイン名 "DOMAIN" を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, IsNull(), _, _, _, _, _, _))
        .WillOnce(Invoke([](const char *, int, const char *, LPCWSTR, PSID, LPWSTR name, LPDWORD name_size,
                            LPWSTR domain, LPDWORD domain_size, PSID_NAME_USE use)
                         { return fill_lookup_sid(name, name_size, domain, domain_size, use, L"alice", L"DOMAIN"); }));

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail, &id); // [手順] - cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("DOMAIN\\alice", name); // [確認_正常系] - name が "DOMAIN\\alice" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// ドメイン名が空の場合に名前だけを返すことの確認
TEST(accountWindowsTest, get_name_returns_only_name_when_domain_is_empty)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountSidW() が NULL のシステム名を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から、名前 "alice"、ドメイン名 "" を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, IsNull(), _, _, _, _, _, _))
        .WillOnce(Invoke([](const char *, int, const char *, LPCWSTR, PSID, LPWSTR name, LPDWORD name_size,
                            LPWSTR domain, LPDWORD domain_size, PSID_NAME_USE use)
                         { return fill_lookup_sid(name, name_size, domain, domain_size, use, L"alice", L""); }));

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail, &id); // [手順] - cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("alice", name);     // [確認_正常系] - name が "alice" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// 名前が出力先にちょうど収まる場合に成功することの確認
TEST(accountWindowsTest, get_name_succeeds_when_name_fits_exactly)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LookupAccountSidW() が NULL のシステム名を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から、名前 "alice"、ドメイン名 "DOMAIN" を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, IsNull(), _, _, _, _, _, _))
        .WillOnce(Invoke([](const char *, int, const char *, LPCWSTR, PSID, LPWSTR name, LPDWORD name_size,
                            LPWSTR domain, LPDWORD domain_size, PSID_NAME_USE use)
                         { return fill_lookup_sid(name, name_size, domain, domain_size, use, L"alice", L"DOMAIN"); }));

    // Act
    int actual_ret = cplat_account_get_name(name, 13U, &detail, &id); // [手順] - cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("DOMAIN\\alice", name); // [確認_正常系] - name が "DOMAIN\\alice" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// 名前が出力先に収まらない場合に BUFFER_TOO_SMALL を返し、先頭を空文字列にすることの確認
TEST(accountWindowsTest, get_name_returns_buffer_too_small_when_name_does_not_fit)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から、名前 "alice"、ドメイン名 "DOMAIN" を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, IsNull(), _, _, _, _, _, _))
        .WillOnce(Invoke([](const char *, int, const char *, LPCWSTR, PSID, LPWSTR name, LPDWORD name_size,
                            LPWSTR domain, LPDWORD domain_size, PSID_NAME_USE use)
                         { return fill_lookup_sid(name, name_size, domain, domain_size, use, L"alice", L"DOMAIN"); }));

    // Act
    int actual_ret = cplat_account_get_name(
        name, 12U, &detail,
        &id); // [手順] - "DOMAIN\\alice" の終端を含む長さ (13 [byte]) より 1 小さい 12 を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// LookupAccountSidW() が ERROR_NONE_MAPPED で失敗した場合に NOT_FOUND を返すことの確認
TEST(accountWindowsTest, get_name_returns_not_found_when_none_mapped)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から FALSE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, IsNull(), _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NONE_MAPPED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NONE_MAPPED)));

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail, &id); // [手順] - 該当のない識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ('\0', name[0]);                   // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NONE_MAPPED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NONE_MAPPED), detail.code);
}

// LookupAccountSidW() が ERROR_NONE_MAPPED 以外で失敗した場合に既定の対応の結果コードを返すことの確認
TEST(accountWindowsTest, get_name_reports_default_mapping_for_other_errors)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から FALSE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, IsNull(), _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail,
        &id); // [手順] - LookupAccountSidW() が ERROR_ACCESS_DENIED で失敗する状態で cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// name_out に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_name_out_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_get_name(nullptr, CPLAT_ACCOUNT_NAME_SIZE, &detail,
                               &id); // [手順] - name_out に nullptr を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name_size に 0 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_name_size_is_zero)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_name(
        name, 0U, &detail, &id); // [手順] - name_size に 0 を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('x', name[0]); // [確認_異常系] - name が書き換えられないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// id に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_id_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail,
                               nullptr); // [手順] - id に nullptr を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// kind が NONE の識別子の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。
    id.kind = CPLAT_ACCOUNT_KIND_NONE;           // [状態] - kind を CPLAT_ACCOUNT_KIND_NONE にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail,
                               &id); // [手順] - kind が NONE の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// size が 4 (Linux の形) の識別子の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_size_is_four)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。
    id.size = 4U;                                // [状態] - size を 4 にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail,
        &id); // [手順] - size が 4 (Linux の形) の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// 副権限の数と合わない size の識別子の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_size_does_not_match_sub_authority_count)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。
    id.size = 16U;                               // [状態] - size を 16 にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail,
        &id); // [手順] - 副権限の数と合わない size の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// 版が 2 の識別子の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountWindowsTest, get_name_returns_invalid_argument_when_version_is_two)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_sid_id(
        kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - S-1-5-21-1-2-3-1001 の USER の識別子を用意する。
    id.value[0] = 2U;                            // [状態] - SID の版を 2 にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail, &id); // [手順] - 版が 2 の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

#endif /* PLATFORM_WINDOWS */
