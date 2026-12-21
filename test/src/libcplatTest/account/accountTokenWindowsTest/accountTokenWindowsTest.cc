#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/account/account_token.h>
    #include <cplat/account/account_token_windows.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/base/result_internal.h>

using testing::_;
using testing::Eq;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;

namespace
{

/** 識別子を埋める値。書き換えられたかの判定に使う。 */
constexpr uint8_t kFillByte = 0xA5U;

/** S-1-5-21-1-2-3-1001 の SID。 */
const BYTE kDomainUserSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                               0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 233U, 3U, 0U, 0U};

/** LogonUserW() の mock が返すトークンのハンドル (偽の値)。 */
HANDLE const kLogonToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x2001U));

/** 代役の cplat_internal_account_lsa_logon_s4u() が返すトークンのハンドル (偽の値)。 */
HANDLE const kS4uToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x2002U));

/** 呼び出し側が用意した、書き換わったことが分かるトークンのポインター。 */
cplat_account_token *const kFilledToken = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x1000U));

/** LogonUserW() の mock が受け取った引数。 */
struct LogonCapture
{
    int calls;             /**< 呼び出し回数。 */
    std::wstring user;     /**< ユーザー名。 */
    bool has_domain;       /**< ドメイン名が NULL でなければ true。 */
    std::wstring domain;   /**< ドメイン名。 */
    std::wstring password; /**< パスワード。 */
    DWORD logon_type;      /**< ログオンの種別。 */
    DWORD provider;        /**< ログオンのプロバイダー。 */
};

/** LogonUserW() の mock が受け取った引数の記録。 */
LogonCapture g_logon = {};

/** cplat_secure_zero() の呼び出しの記録。 */
struct ZeroCapture
{
    int calls;                     /**< 呼び出し回数。 */
    const void *buffer;            /**< 1 回目の呼び出しの領域。 */
    size_t size;                   /**< 1 回目の呼び出しの大きさ [byte]。 */
    std::vector<uint8_t> snapshot; /**< 1 回目の呼び出しの時点の内容。 */
    bool freed_after_zero;         /**< 消去した領域が、消去の後に解放されたら true。 */
};

/** cplat_secure_zero() の呼び出しの記録。 */
ZeroCapture g_zero = {};

/** 代役の cplat_internal_account_lsa_logon_s4u() の記録と、返す内容。 */
struct S4uStandIn
{
    int calls;           /**< 呼び出し回数。 */
    cplat_account_id id; /**< 受け取った識別子の複製。 */
    PSID logon_sid;      /**< 受け取った logon_sid。 */
    int result;          /**< 返す結果コード。 */
};

/** 代役の記録。 */
S4uStandIn g_s4u = {};

/** 識別子をすべて同じ値で埋める。 */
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

/** 記録を初期化する。 */
void reset_captures()
{
    g_logon = LogonCapture{};
    g_zero = ZeroCapture{};
    g_s4u = S4uStandIn{};
    g_s4u.result = CPLAT_OK;
}

/** LogonUserW() の mock の動作。引数を記録し、トークンを設定して TRUE を返す。 */
BOOL logon_user_ok(const char *, int, const char *, LPCWSTR user, LPCWSTR domain, LPCWSTR password, DWORD logon_type,
                   DWORD provider, PHANDLE token)
{
    g_logon.calls++;
    g_logon.user = user;
    g_logon.has_domain = (domain != nullptr);
    g_logon.domain = (domain != nullptr) ? domain : L"";
    g_logon.password = password;
    g_logon.logon_type = logon_type;
    g_logon.provider = provider;
    *token = kLogonToken;

    return TRUE;
}

/** cplat_secure_zero() の mock の動作。消去の時点の内容を記録して、実関数へ委譲する。 */
void secure_zero_record(void *buffer, size_t size)
{
    if (g_zero.calls == 0)
    {
        const uint8_t *bytes = static_cast<const uint8_t *>(buffer);

        g_zero.buffer = buffer;
        g_zero.size = size;
        g_zero.snapshot.assign(bytes, bytes + size);
    }

    g_zero.calls++;
    delegate_real_cplat_secure_zero(buffer, size);
}

/** cplat_free() の mock の動作。消去した領域が消去の後に解放されたかを記録して、実関数へ委譲する。 */
void free_record(void *ptr)
{
    if (ptr != nullptr && ptr == g_zero.buffer && g_zero.calls > 0)
    {
        g_zero.freed_after_zero = true;
    }

    delegate_real_cplat_free(ptr);
}

/** GetTokenInformation() の mock の動作。TokenUser に S-1-5-21-1-2-3-1001 を設定して TRUE を返す。 */
BOOL get_token_user(const char *, int, const char *, HANDLE, TOKEN_INFORMATION_CLASS, LPVOID info, DWORD, PDWORD)
{
    TOKEN_USER *user = static_cast<TOKEN_USER *>(info);

    user->User.Sid = const_cast<BYTE *>(kDomainUserSid);
    user->User.Attributes = 0U;

    return TRUE;
}

/** 内容を使わない、ハンドルだけを持つトークンを作る。 */
cplat_account_token make_handle_token(HANDLE handle)
{
    cplat_account_token token = {};

    token.handle = handle;

    return token;
}

} // namespace

/** 代役。LSA によるログオンは、account_lsa_windows.c のテストで検証する。引数を記録し、設定した結果を返す。 */
extern "C" int cplat_internal_account_lsa_logon_s4u(const cplat_account_id *id, PSID logon_sid, HANDLE *handle_out,
                                                    cplat_error *detail_out)
{
    g_s4u.calls++;
    g_s4u.id = *id;
    g_s4u.logon_sid = logon_sid;

    if (g_s4u.result != CPLAT_OK)
    {
        if (detail_out != nullptr)
        {
            detail_out->domain = CPLAT_ERROR_DOMAIN_WINDOWS;
            detail_out->result = g_s4u.result;
            detail_out->code = ERROR_PRIVILEGE_NOT_HELD;
        }

        return g_s4u.result;
    }

    *handle_out = kS4uToken;

    if (detail_out != nullptr)
    {
        detail_out->domain = CPLAT_ERROR_DOMAIN_NONE;
        detail_out->result = CPLAT_OK;
        detail_out->code = 0UL;
    }

    return CPLAT_OK;
}

// 名前が `ドメイン\名前` の場合に、LogonUserW() へ分けた名前を渡してトークンを保持することの確認
TEST(accountTokenWindowsTest, logon_splits_domain_and_user_at_backslash)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    reset_captures();                          // [状態] - 記録を初期化する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LogonUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LogonUserW() から、引数を記録してトークンを設定し、TRUE を返す。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).WillOnce(Invoke(logon_user_ok));
    // [Pre-Assert確認_正常系] - CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_token_windows_logon("DOM\\alice", "secret", &token,
                                  &detail); // [手順] - "DOM\\alice" を指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);        // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);              // [確認_正常系] - token_out にトークンが格納されること。
    EXPECT_EQ(kLogonToken, token->handle);  // [確認_正常系] - トークンが LogonUserW() のハンドルを保持すること。
    EXPECT_EQ(L"alice", g_logon.user);      // [確認_正常系] - ユーザー名が alice であること。
    EXPECT_TRUE(g_logon.has_domain);        // [確認_正常系] - ドメイン名が指定されること。
    EXPECT_EQ(L"DOM", g_logon.domain);      // [確認_正常系] - ドメイン名が DOM であること。
    EXPECT_EQ(L"secret", g_logon.password); // [確認_正常系] - パスワードが secret であること。
    // [確認_正常系] - ログオンの種別が INTERACTIVE であること。
    EXPECT_EQ(static_cast<DWORD>(LOGON32_LOGON_INTERACTIVE), g_logon.logon_type);
    // [確認_正常系] - プロバイダーが DEFAULT であること。
    EXPECT_EQ(static_cast<DWORD>(LOGON32_PROVIDER_DEFAULT), g_logon.provider);
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 詳細がクリアされること。

    token->handle = nullptr; // [後始末] - 偽のハンドルを閉じないようにする。
    cplat_account_token_dispose(token);
}

// 名前に `@` を含む場合に、全体をユーザー名とし、ドメイン名を NULL にすることの確認
TEST(accountTokenWindowsTest, logon_passes_upn_as_user_with_null_domain)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;  // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;      // [状態] - cplat の mock を用意する。
    reset_captures();                     // [状態] - 記録を初期化する。
    cplat_account_token *token = nullptr; // [状態] - 出力先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LogonUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LogonUserW() から、引数を記録してトークンを設定し、TRUE を返す。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).WillOnce(Invoke(logon_user_ok));

    // Act
    int actual_ret =
        cplat_account_token_windows_logon("alice@example.com", "secret", &token,
                                  nullptr); // [手順] - UPN を指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);               // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(L"alice@example.com", g_logon.user); // [確認_正常系] - ユーザー名が名前の全体であること。
    EXPECT_FALSE(g_logon.has_domain);              // [確認_正常系] - ドメイン名が NULL であること。

    token->handle = nullptr; // [後始末] - 偽のハンドルを閉じないようにする。
    cplat_account_token_dispose(token);
}

// 名前に `\` も `@` も含まない場合に、ドメイン名を `.` にすることの確認
TEST(accountTokenWindowsTest, logon_uses_dot_domain_when_name_has_no_separator)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;  // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;      // [状態] - cplat の mock を用意する。
    reset_captures();                     // [状態] - 記録を初期化する。
    cplat_account_token *token = nullptr; // [状態] - 出力先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LogonUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LogonUserW() から、引数を記録してトークンを設定し、TRUE を返す。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).WillOnce(Invoke(logon_user_ok));

    // Act
    int actual_ret =
        cplat_account_token_windows_logon("alice", "secret", &token,
                                  nullptr); // [手順] - "alice" を指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);   // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(L"alice", g_logon.user); // [確認_正常系] - ユーザー名が alice であること。
    EXPECT_TRUE(g_logon.has_domain);   // [確認_正常系] - ドメイン名が指定されること。
    EXPECT_EQ(L".", g_logon.domain);   // [確認_正常系] - ドメイン名が . であること。

    token->handle = nullptr; // [後始末] - 偽のハンドルを閉じないようにする。
    cplat_account_token_dispose(token);
}

// 名前が `ドメイン\` の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_argument_when_user_part_is_empty)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_token_windows_logon("DOM\\", "secret", &token,
                                  nullptr); // [手順] - "DOM\\" を指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - 書式の検証で失敗し、token_out が書き換えられないこと。
}

// 名前が `\名前` の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_argument_when_domain_part_is_empty)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_token_windows_logon("\\alice", "secret", &token,
                                  nullptr); // [手順] - "\\alice" を指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - 書式の検証で失敗し、token_out が書き換えられないこと。
}

// ERROR_LOGON_FAILURE の場合に PERMISSION_DENIED を返し、パスワードを消去することの確認
TEST(accountTokenWindowsTest, logon_returns_permission_denied_when_logon_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                      // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    reset_captures();                                                         // [状態] - 記録を初期化する。
    cplat_account_token *token = kFilledToken;                                // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LogonUserW() から FALSE を返す。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_LOGON_FAILURE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_LOGON_FAILURE)));
    // [状態] - cplat_secure_zero() の呼び出しを記録するように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_secure_zero(_, _)).WillByDefault(Invoke(secure_zero_record));
    // [状態] - cplat_free() の呼び出しを記録するように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_free(_)).WillByDefault(Invoke(free_record));

    // Act
    int actual_ret = cplat_account_token_windows_logon(
        "DOM\\alice", "secret", &token,
        &detail); // [手順] - LogonUserW() が失敗する状態で cplat_account_token_windows_logon() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(nullptr, token); // [確認_異常系] - token_out に NULL が格納されること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_LOGON_FAILURE であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_LOGON_FAILURE), detail.code);
    EXPECT_EQ(1, g_zero.calls);           // [確認_異常系] - パスワードの領域が消去されること。
    EXPECT_TRUE(g_zero.freed_after_zero); // [確認_異常系] - 消去した領域が、消去の後に解放されること。
}

// ERROR_LOGON_FAILURE 以外の失敗で、既定の対応の結果コードを返すことの確認
TEST(accountTokenWindowsTest, logon_reports_default_mapping_when_other_error)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                      // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken;                                // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LogonUserW() から FALSE を返す。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    int actual_ret = cplat_account_token_windows_logon(
        "alice", "secret", &token,
        &detail); // [手順] - LogonUserW() が失敗する状態で cplat_account_token_windows_logon() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret);    // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);              // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが戻り値と等しいこと。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// 名前が不正な UTF-8 の場合に INVALID_ENCODING を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_encoding_when_name_is_invalid_utf8)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_token_windows_logon(
        "\xC3\x28", "secret", &token,
        nullptr); // [手順] - 不正な UTF-8 の名前を指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, actual_ret);
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - 名前の検証で失敗し、token_out が書き換えられないこと。
}

// パスワードが不正な UTF-8 の場合に INVALID_ENCODING を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_encoding_when_password_is_invalid_utf8)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_account_token_windows_logon(
        "alice", "\xC3\x28", &token,
        nullptr); // [手順] - 不正な UTF-8 のパスワードを指定して cplat_account_token_windows_logon() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, actual_ret);
    EXPECT_EQ(nullptr, token); // [確認_異常系] - token_out に NULL が格納されること。
}

// 成功した場合に、UTF-16 のパスワードを、解放の前に消去することの確認
TEST(accountTokenWindowsTest, logon_zeroes_wide_password_before_free_on_success)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;  // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;      // [状態] - cplat の mock を用意する。
    reset_captures();                     // [状態] - 記録を初期化する。
    cplat_account_token *token = nullptr; // [状態] - 出力先を用意する。
    const std::vector<uint8_t> expected_snapshot = {
        's', 0,   'e', 0,   'c', 0, 'r',
        0,   'e', 0,   't', 0,   0, 0}; // [状態] - 消去の時点で期待する内容 (終端を含む UTF-16)。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - LogonUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LogonUserW() から、引数を記録してトークンを設定し、TRUE を返す。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).WillOnce(Invoke(logon_user_ok));
    // [Pre-Assert確認_正常系] - cplat_secure_zero() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_secure_zero() から、消去の時点の内容を記録する。
    EXPECT_CALL(mock_cplat, cplat_secure_zero(_, _)).WillOnce(Invoke(secure_zero_record));
    // [状態] - cplat_free() の呼び出しを記録するように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_free(_)).WillByDefault(Invoke(free_record));

    // Act
    int actual_ret = cplat_account_token_windows_logon("alice", "secret", &token,
                                               nullptr); // [手順] - cplat_account_token_windows_logon() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(14U, g_zero.size);     // [確認_正常系] - 消去の大きさが、終端を含む 7 文字の 14 [byte] であること。
    EXPECT_EQ(expected_snapshot, g_zero.snapshot); // [確認_正常系] - 消去の時点で、領域が UTF-16 の secret であること。
    EXPECT_TRUE(g_zero.freed_after_zero);          // [確認_正常系] - 消去した領域が、消去の後に解放されること。

    token->handle = nullptr; // [後始末] - 偽のハンドルを閉じないようにする。
    cplat_account_token_dispose(token);
}

// logon の引数が不正な場合に INVALID_ARGUMENT を返すことの確認 (name が NULL)
TEST(accountTokenWindowsTest, logon_returns_invalid_argument_when_name_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LogonUserW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, LogonUserW(_, _, _, _, _, _, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_token_windows_logon(nullptr, "secret", &token, nullptr); // [手順] - name に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - token_out が書き換えられないこと。
}

// name が空文字の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_argument_when_name_is_empty)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Act
    int actual_ret =
        cplat_account_token_windows_logon("", "secret", &token, nullptr); // [手順] - name に空文字を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - token_out が書き換えられないこと。
}

// password が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_argument_when_password_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Act
    int actual_ret = cplat_account_token_windows_logon("alice", nullptr, &token,
                                               nullptr); // [手順] - password に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - token_out が書き換えられないこと。
}

// token_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, logon_returns_invalid_argument_when_token_out_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。

    // Act
    int actual_ret = cplat_account_token_windows_logon("alice", "secret", nullptr,
                                               nullptr); // [手順] - token_out に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// from_id が代役の返したハンドルを保持し、識別子と logon_sid (NULL) を渡すことの確認
TEST(accountTokenWindowsTest, from_id_holds_handle_returned_by_s4u_logon)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    reset_captures();                                                          // [状態] - 記録を初期化する。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    cplat_account_token *token = kFilledToken;                                 // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};  // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, &detail); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);           // [確認_正常系] - token_out にトークンが格納されること。
    EXPECT_EQ(kS4uToken, token->handle); // [確認_正常系] - トークンが代役の返したハンドルを保持すること。
    EXPECT_EQ(1, g_s4u.calls);           // [確認_正常系] - 代役が 1 回呼び出されること。
    EXPECT_EQ(0, std::memcmp(&id, &g_s4u.id, sizeof(id))); // [確認_正常系] - 代役が受け取った識別子が id と等しいこと。
    EXPECT_EQ(nullptr, g_s4u.logon_sid); // [確認_正常系] - 代役が受け取った logon_sid が NULL であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 詳細がクリアされること。

    token->handle = nullptr; // [後始末] - 偽のハンドルを閉じないようにする。
    cplat_account_token_dispose(token);
}

// 代役が失敗した場合に、結果コードと詳細を伝えることの確認
TEST(accountTokenWindowsTest, from_id_propagates_s4u_logon_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;        // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    reset_captures();                           // [状態] - 記録を初期化する。
    g_s4u.result = CPLAT_ERR_PERMISSION_DENIED; // [状態] - 代役が PERMISSION_DENIED で失敗する状態にする。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    cplat_account_token *token = kFilledToken;                                 // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0UL};             // [状態] - 詳細を空にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, &detail); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(nullptr, token);                            // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain); // [確認_異常系] - 代役が設定した詳細のドメインが伝わること。
    // [確認_異常系] - 代役が設定した詳細の値が伝わること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_PRIVILEGE_NOT_HELD), detail.code);
}

// adopt の確保に失敗した場合に、ハンドルを閉じて OUT_OF_MEMORY を返すことの確認
TEST(accountTokenWindowsTest, from_id_closes_handle_when_adopt_allocation_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    reset_captures();                                                          // [状態] - 記録を初期化する。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    cplat_account_token *token = kFilledToken;                                 // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};  // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - 代役が返したハンドルの CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kS4uToken))).WillOnce(Return(TRUE));

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, &detail); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, token);                      // [確認_異常系] - token_out に NULL が格納されること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
}

// from_id が GROUP の識別子を拒否し、代役を呼び出さないことの確認
TEST(accountTokenWindowsTest, from_id_returns_invalid_argument_when_id_is_group)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    reset_captures();                                                          // [状態] - 記録を初期化する。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    cplat_account_token *token = kFilledToken;                                 // [状態] - 出力先へ値を入れる。
    id.kind = CPLAT_ACCOUNT_KIND_GROUP;                                        // [状態] - 種別を GROUP にする。

    // Act
    int actual_ret = cplat_account_token_from_id(&id, &token, nullptr); // [手順] - GROUP の識別子を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0, g_s4u.calls);      // [確認_異常系] - 代役が呼び出されないこと。
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - token_out が書き換えられないこと。
}

// from_id が SID として不正な識別子を拒否し、token_out を書き換えないことの確認
TEST(accountTokenWindowsTest, from_id_keeps_token_out_when_sid_is_invalid)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    reset_captures();                                                          // [状態] - 記録を初期化する。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    cplat_account_token *token = kFilledToken;                                 // [状態] - 出力先へ値を入れる。
    id.value[0] = 2U;                                                          // [状態] - SID の版を 1 以外にする。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, nullptr); // [手順] - 不正な SID の識別子を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0, g_s4u.calls);      // [確認_異常系] - 代役が呼び出されないこと。
    EXPECT_EQ(kFilledToken, token); // [確認_異常系] - token_out が書き換えられないこと。
}

// from_id の id が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, from_id_returns_invalid_argument_when_id_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;           // [状態] - cplat の mock を用意する。
    reset_captures();                          // [状態] - 記録を初期化する。
    cplat_account_token *token = kFilledToken; // [状態] - 出力先へ値を入れる。

    // Act
    int actual_ret =
        cplat_account_token_from_id(nullptr, &token, nullptr); // [手順] - id に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0, g_s4u.calls); // [確認_異常系] - 代役が呼び出されないこと。
}

// from_id の token_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, from_id_returns_invalid_argument_when_token_out_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    reset_captures();                                                          // [状態] - 記録を初期化する。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, nullptr, nullptr); // [手順] - token_out に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0, g_s4u.calls); // [確認_異常系] - 代役が呼び出されないこと。
}

// get_id が TokenUser の SID を USER の識別子で返すことの確認
TEST(accountTokenWindowsTest, get_id_returns_user_id_from_token_user)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                      // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token token = make_handle_token(kS4uToken); // [状態] - ハンドルだけを持つトークンを用意する。
    cplat_account_id id = make_filled_id();                   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_account_id expected = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - 期待する識別子を作る。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};        // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetTokenInformation() が TokenUser を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から、S-1-5-21-1-2-3-1001 の TOKEN_USER を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, Eq(kS4uToken), TokenUser, _, _, _))
        .WillOnce(Invoke(get_token_user));

    // Act
    int actual_ret =
        cplat_account_token_get_id(&token, &id, &detail); // [手順] - cplat_account_token_get_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - id が S-1-5-21-1-2-3-1001 の USER の識別子であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id)));
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 詳細がクリアされること。
}

// GetTokenInformation() が失敗した場合に、既定の対応の結果コードを返し、id_out を書き換えないことの確認
TEST(accountTokenWindowsTest, get_id_reports_error_when_get_token_information_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                      // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token token = make_handle_token(kS4uToken); // [状態] - ハンドルだけを持つトークンを用意する。
    cplat_account_id id = make_filled_id();                   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    int actual_ret =
        cplat_account_token_get_id(&token, &id, &detail); // [手順] - cplat_account_token_get_id() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_TRUE(is_filled_id(id));       // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// get_id の引数が不正な場合 (token が NULL) に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, get_id_returns_invalid_argument_when_token_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret =
        cplat_account_token_get_id(nullptr, &id, nullptr); // [手順] - token に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// get_id の id_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenWindowsTest, get_id_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token token = make_handle_token(kS4uToken); // [状態] - ハンドルだけを持つトークンを用意する。

    // Act
    int actual_ret =
        cplat_account_token_get_id(&token, nullptr, nullptr); // [手順] - id_out に nullptr を指定して呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// dispose がハンドルを 1 回だけ閉じることの確認
TEST(accountTokenWindowsTest, dispose_closes_handle_once)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                                       // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    reset_captures();                                                          // [状態] - 記録を初期化する。
    cplat_account_id id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - USER の識別子を作る。
    cplat_account_token *token = nullptr;                                      // [状態] - 出力先を用意する。

    // [状態確認] - cplat_account_token_from_id() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_account_token_from_id(&id, &token, nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - kS4uToken の CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kS4uToken))).WillOnce(Return(TRUE));

    // Act
    cplat_account_token_dispose(token); // [手順] - cplat_account_token_dispose() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - CloseHandle() の呼び出し回数が Pre-Assert のとおりであること (終了時に検証される)。
}

// dispose が NULL を受け取っても何もしないことの確認
TEST(accountTokenWindowsTest, dispose_does_nothing_when_token_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    cplat_account_token_dispose(nullptr); // [手順] - nullptr を指定して cplat_account_token_dispose() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - 異常終了せずに戻ること。
}

#endif /* PLATFORM_WINDOWS */
