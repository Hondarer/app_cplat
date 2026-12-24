#include "accountSecurityWindowsTestSupport.h"

#if defined(PLATFORM_WINDOWS)

using testing::_;
using testing::DoAll;
using testing::Eq;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

/** mock が返すトークンのハンドル (偽の値)。 */
HANDLE const kToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x3001U));

/** S-1-5-21-1-2-3-101 の SID。 */
const BYTE kUserSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                         0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 101U, 0U, 0U, 0U};

/** S-1-5-21-1-2-3-201 の SID。 */
const BYTE kGroupSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                          0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 201U, 0U, 0U, 0U};

/** 版が 9 の、不正な SID。 */
const BYTE kInvalidSid[] = {9U, 1U, 0U, 0U, 0U, 0U, 0U, 5U, 18U, 0U, 0U, 0U};

/** 副権限が 0 個の SID。IsValidSid() は受け入れるが、cplat の識別子にはできない。 */
const BYTE kSidWithoutSubAuthority[] = {1U, 0U, 0U, 0U, 0U, 0U, 0U, 5U};

/** すべてのメンバーを、書き換わったことが分かる値で埋めた識別子を作る。 */
cplat_account_id make_filled_id()
{
    cplat_account_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_account_id &id)
{
    const cplat_account_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** SID のバイト列から識別子を作る。 */
cplat_account_id make_sid_id(const BYTE *sid, size_t size, cplat_account_kind kind)
{
    cplat_account_id id = {};

    (void)cplat_internal_account_id_from_sid_bytes(sid, size, kind, &id);

    return id;
}

/** GetTokenInformation() の mock の動作。要求された情報に合う SID を設定して TRUE を返す。 */
BOOL get_token_information_ok(const char *, const int, const char *, HANDLE, TOKEN_INFORMATION_CLASS information_class,
                              LPVOID information, DWORD, PDWORD)
{
    if (information_class == TokenUser)
    {
        static_cast<TOKEN_USER *>(information)->User.Sid = const_cast<BYTE *>(kUserSid);
        return TRUE;
    }

    if (information_class == TokenPrimaryGroup)
    {
        static_cast<TOKEN_PRIMARY_GROUP *>(information)->PrimaryGroup = const_cast<BYTE *>(kGroupSid);
        return TRUE;
    }

    return FALSE;
}

} // namespace

struct TokenKindParam
{
    const char *name;
    cplat_account_kind kind;
    TOKEN_INFORMATION_CLASS information_class;
    const BYTE *sid;
    size_t sid_size;
};

void PrintTo(const TokenKindParam &, std::ostream *);
void PrintTo(const TokenKindParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", kind: " << static_cast<int>(p.kind)
        << ", information_class: " << static_cast<int>(p.information_class) << ", sid: \"S-1-5-21-1-2-3-"
        << static_cast<int>(p.sid[24]) << "\", sid_size: " << p.sid_size;
}

class accountSecurityWindowsTokenKindTest : public TestWithParam<TokenKindParam>
{
};

// ユーザーとプライマリ グループを取り違えずに、トークンから識別子を取得することの確認
TEST_P(accountSecurityWindowsTokenKindTest, id_from_token_reads_requested_kind)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    const cplat_account_id expected =
        make_sid_id(GetParam().sid, GetParam().sid_size, GetParam().kind);    // [状態] - 期待する識別子を作る。
    cplat_account_id id = make_filled_id();                                   // [状態] - 出力先を埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - GetTokenInformation() が、種別に対応する情報を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、要求された情報に合う SID を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kToken, GetParam().information_class, _, _, _))
        .WillOnce(get_token_information_ok);

    // Act
    // [手順] - 種別を指定して cplat_internal_account_id_from_token() を呼び出す。
    const int actual_ret = cplat_internal_account_id_from_token(kToken, GetParam().kind, &id, &detail);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    // [確認_正常系 回数=PARAM] - id が、種別に対応する SID の識別子であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id)));
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系 回数=PARAM] - 詳細がクリアされること。
}

INSTANTIATE_TEST_SUITE_P(, accountSecurityWindowsTokenKindTest,
                         Values(TokenKindParam{"user", CPLAT_ACCOUNT_KIND_USER, TokenUser, kUserSid, sizeof(kUserSid)},
                                TokenKindParam{"group", CPLAT_ACCOUNT_KIND_GROUP, TokenPrimaryGroup, kGroupSid,
                                               sizeof(kGroupSid)}),
                         [](const TestParamInfo<TokenKindParam> &param_info)
                         { return std::string(param_info.param.name); });

struct TokenSidParam
{
    const char *name;
    const BYTE *sid;
    int expected;
};

void PrintTo(const TokenSidParam &, std::ostream *);
void PrintTo(const TokenSidParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", sid: " << (p.sid == nullptr ? "NULL" : "\"(invalid)\"")
        << ", expected: " << p.expected;
}

class accountSecurityWindowsInvalidSidTest : public TestWithParam<TokenSidParam>
{
};

// トークンが返した SID を識別子にできない場合に、失敗を返し、出力先を書き換えないことの確認
TEST_P(accountSecurityWindowsInvalidSidTest, id_from_token_rejects_invalid_sid)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、識別子にできない SID を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kToken, TokenUser, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, HANDLE, TOKEN_INFORMATION_CLASS, LPVOID information, DWORD,
               PDWORD) -> BOOL
            {
                static_cast<TOKEN_USER *>(information)->User.Sid = const_cast<BYTE *>(GetParam().sid);
                return TRUE;
            });

    // Act
    // [手順] - cplat_internal_account_id_from_token() を呼び出す。
    const int actual_ret = cplat_internal_account_id_from_token(kToken, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系 回数=PARAM] - 出力先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, accountSecurityWindowsInvalidSidTest,
                         Values(TokenSidParam{"null_sid", nullptr, CPLAT_ERR_UNKNOWN},
                                TokenSidParam{"invalid_revision", kInvalidSid, CPLAT_ERR_UNKNOWN},
                                TokenSidParam{"no_sub_authority", kSidWithoutSubAuthority, CPLAT_ERR_INVALID_ARGUMENT}),
                         [](const TestParamInfo<TokenSidParam> &param_info)
                         { return std::string(param_info.param.name); });

// トークンの照会に失敗した場合に、OS の失敗に対応する結果コードを返し、出力先を書き換えないことの確認
TEST(accountSecurityWindowsTokenTest, id_from_token_reports_query_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                      // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id();                                   // [状態] - 出力先を埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    // [手順] - cplat_internal_account_id_from_token() を呼び出す。
    const int actual_ret = cplat_internal_account_id_from_token(kToken, CPLAT_ACCOUNT_KIND_USER, &id, &detail);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// プロセスのトークンのユーザーを取得し、トークンを閉じることの確認
TEST(accountSecurityWindowsTokenTest, id_from_process_reads_process_token_and_closes_it)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    const cplat_account_id expected =
        make_sid_id(kUserSid, sizeof(kUserSid), CPLAT_ACCOUNT_KIND_USER); // [状態] - 期待する識別子を作る。
    cplat_account_id id = make_filled_id();                               // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - OpenProcessToken() が TOKEN_QUERY を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から、トークンのハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, Eq(static_cast<DWORD>(TOKEN_QUERY)), _))
        .WillOnce(DoAll(SetArgPointee<5>(kToken), Return(TRUE)));
    EXPECT_CALL(mock_windows, OpenThreadToken(_, _, _, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - OpenThreadToken() が呼び出されないこと。(スレッドの偽装に左右されないことの確認)
    // [Pre-Assert確認_正常系] - GetTokenInformation() が TokenUser を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、S-1-5-21-1-2-3-101 の SID を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, kToken, TokenUser, _, _, _))
        .WillOnce(get_token_information_ok);
    // [Pre-Assert確認_正常系] - CloseHandle() がトークンのハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kToken)).WillOnce(Return(TRUE));

    // Act
    // [手順] - cplat_internal_account_id_from_process() を呼び出す。
    const int actual_ret = cplat_internal_account_id_from_process(&id, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - id が S-1-5-21-1-2-3-101 の USER の識別子であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id)));
}

// プロセスのトークンを開けない場合に、失敗を返し、閉じる処理を行わないことの確認
TEST(accountSecurityWindowsTokenTest, id_from_process_reports_open_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - OpenProcessToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から FALSE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CloseHandle() が呼び出されないこと。

    // Act
    // [手順] - cplat_internal_account_id_from_process() を呼び出す。
    const int actual_ret = cplat_internal_account_id_from_process(&id, nullptr);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// トークンの照会に失敗した場合にも、トークンを閉じることの確認
TEST(accountSecurityWindowsTokenTest, id_from_process_closes_token_when_query_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;    // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - OpenProcessToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - OpenProcessToken() から、トークンのハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<5>(kToken), Return(TRUE)));
    // [Pre-Assert確認_異常系] - GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - CloseHandle() がトークンのハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kToken)).WillOnce(Return(TRUE));

    // Act
    // [手順] - cplat_internal_account_id_from_process() を呼び出す。
    const int actual_ret = cplat_internal_account_id_from_process(&id, nullptr);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

#endif /* PLATFORM_WINDOWS */
