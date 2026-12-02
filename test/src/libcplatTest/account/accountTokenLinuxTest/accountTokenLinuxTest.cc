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

namespace
{

/** getpwuid_r() の mock が返すユーザーの uid。 */
constexpr uid_t kAliceUid = 1234;

/** getpwuid_r() の mock が返すユーザーの主グループ。 */
constexpr gid_t kAliceGid = 100;

/** 出力先を埋める値。書き換えられたかの判定に使う。 */
constexpr uint8_t kFillByte = 0xA5U;

/** 確保の失敗を起こす呼び出しの番号 (1 始まり)。0 の場合は失敗させない。 */
int g_fail_at = 0;

/** cplat_calloc() と cplat_strdup() の呼び出し回数。 */
int g_allocation_calls = 0;

/** 確保して、まだ cplat_free() していない領域の数。 */
int g_live_allocations = 0;

/** 確保の記録を初期化する。 */
void reset_allocation_tracking(int fail_at)
{
    g_fail_at = fail_at;
    g_allocation_calls = 0;
    g_live_allocations = 0;
}

/** 呼び出し回数を進め、この呼び出しで失敗させるかを返す。 */
bool should_fail_allocation()
{
    g_allocation_calls++;

    return g_fail_at != 0 && g_allocation_calls == g_fail_at;
}

/** cplat_calloc() の mock の動作。失敗の指定がなければ実関数へ委譲し、生きている領域を数える。 */
void *tracked_calloc(size_t count, size_t size)
{
    void *ptr = nullptr;

    if (should_fail_allocation())
    {
        return nullptr;
    }

    ptr = delegate_real_cplat_calloc(count, size);
    if (ptr != nullptr)
    {
        g_live_allocations++;
    }

    return ptr;
}

/** cplat_strdup() の mock の動作。失敗の指定がなければ実関数へ委譲し、生きている領域を数える。 */
char *tracked_strdup(const char *src)
{
    char *ptr = nullptr;

    if (should_fail_allocation())
    {
        return nullptr;
    }

    ptr = delegate_real_cplat_strdup(src);
    if (ptr != nullptr)
    {
        g_live_allocations++;
    }

    return ptr;
}

/** cplat_free() の mock の動作。実関数へ委譲し、生きている領域を数える。 */
void tracked_free(void *ptr)
{
    if (ptr != nullptr)
    {
        g_live_allocations--;
    }

    delegate_real_cplat_free(ptr);
}

/** 確保と解放の記録を、cplat の mock へ設定する。 */
void install_allocation_tracking(NiceMock<Mock_cplat> &mock_cplat, int fail_at)
{
    reset_allocation_tracking(fail_at);
    ON_CALL(mock_cplat, cplat_calloc(_, _)).WillByDefault(Invoke(tracked_calloc));
    ON_CALL(mock_cplat, cplat_strdup(_)).WillByDefault(Invoke(tracked_strdup));
    ON_CALL(mock_cplat, cplat_free(_)).WillByDefault(Invoke(tracked_free));
}

/** 4 [byte] の数値の識別子を作る。 */
cplat_account_id make_number_id(uint32_t number, cplat_account_kind kind)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_number(number, kind, &id);

    return id;
}

/** トークンの出力先を、書き換えられたかが分かる値にする。 */
cplat_account_token *make_filled_token_pointer()
{
    return reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x1000U));
}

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

/** getpwuid_r() の mock の動作。uid 1234 の "alice" (gid 100、ホスト /home/alice、シェル /bin/bash) が見つかる。 */
int pwuid_found(const char *, int, const char *, uid_t uid, struct passwd *pwd, char *buf, size_t buflen,
                struct passwd **result)
{
    const char *name = "alice";
    const char *home = "/home/alice";
    const char *shell = "/bin/bash";
    size_t offset = 0U;

    std::memset(pwd, 0, sizeof(*pwd));
    pwd->pw_name = buf + offset;
    std::strncpy(buf + offset, name, buflen - offset - 1U);
    offset += std::strlen(name) + 1U;
    pwd->pw_dir = buf + offset;
    std::strncpy(buf + offset, home, buflen - offset - 1U);
    offset += std::strlen(home) + 1U;
    pwd->pw_shell = buf + offset;
    std::strncpy(buf + offset, shell, buflen - offset - 1U);
    pwd->pw_uid = uid;
    pwd->pw_gid = kAliceGid;
    *result = pwd;

    return 0;
}

/** getpwuid_r() の mock の動作。該当なし (戻り値 0、結果 NULL)。 */
int pwuid_not_found(const char *, int, const char *, uid_t, struct passwd *, char *, size_t, struct passwd **result)
{
    *result = nullptr;

    return 0;
}

/** getpwuid_r() の mock の動作。ERANGE を返し、領域の大きさを記録する。 */
size_t g_erange_sizes[8];
size_t g_erange_count = 0U;
int pwuid_erange_record(const char *, int, const char *, uid_t, struct passwd *, char *, size_t buflen,
                        struct passwd **result)
{
    if (g_erange_count < 8U)
    {
        g_erange_sizes[g_erange_count] = buflen;
    }

    g_erange_count++;
    *result = nullptr;

    return ERANGE;
}

/** getgrouplist() の mock の動作。補助グループ 3 個 (100、200、300) を返す。 */
int grouplist_three(const char *, int, const char *, const char *, gid_t, gid_t *groups, int *ngroups)
{
    groups[0] = 100;
    groups[1] = 200;
    groups[2] = 300;
    *ngroups = 3;

    return 3;
}

/** getgrouplist() の mock の動作。1 回目の要素数 (32) を記録し、-1 と要素数 40 を返す。 */
int g_first_ngroups = 0;
int grouplist_too_small(const char *, int, const char *, const char *, gid_t, gid_t *, int *ngroups)
{
    g_first_ngroups = *ngroups;
    *ngroups = 40;

    return -1;
}

/** getgrouplist() の mock の動作。2 回目の要素数を記録し、40 個の補助グループを返す。 */
int g_second_ngroups = 0;
int grouplist_forty(const char *, int, const char *, const char *, gid_t, gid_t *groups, int *ngroups)
{
    g_second_ngroups = *ngroups;

    for (int index = 0; index < 40; index++)
    {
        groups[index] = static_cast<gid_t>(1000 + index);
    }

    return 40;
}

/** cplat_account_token_from_id() が成功する前提の呼び出しで、トークンを得る。 */
cplat_account_token *create_alice_token()
{
    cplat_account_token *token = nullptr;
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER);

    cplat_account_token_from_id(&id, &token, nullptr);

    return token;
}

} // namespace

// 引数が正しい場合に UNSUPPORTED を返し、token_out に NULL を格納することの確認
TEST(accountTokenLinuxTest, logon_returns_unsupported_and_clears_token_out)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token *token = make_filled_token_pointer(); // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_account_token_logon("alice", "secret", &token,
                                  &detail); // [手順] - 正しい引数で cplat_account_token_logon() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(nullptr, token);                    // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name が NULL の場合に INVALID_ARGUMENT を返し、token_out を書き換えないことの確認
TEST(accountTokenLinuxTest, logon_returns_invalid_argument_when_name_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token *token = make_filled_token_pointer(); // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Act
    int actual_ret = cplat_account_token_logon(nullptr, "secret", &token,
                                               &detail); // [手順] - name に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);                         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(make_filled_token_pointer(), token); // [確認_異常系] - token_out が書き換えられないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_異常系] - 詳細がクリアされること。
}

// name が空文字の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, logon_returns_invalid_argument_when_name_is_empty)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token *token = make_filled_token_pointer(); // [状態] - 出力先へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_token_logon("", "secret", &token,
                                               nullptr); // [手順] - name に空文字を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);                         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(make_filled_token_pointer(), token); // [確認_異常系] - token_out が書き換えられないこと。
}

// password が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, logon_returns_invalid_argument_when_password_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                          // [状態] - cplat の mock を用意する。
    cplat_account_token *token = make_filled_token_pointer(); // [状態] - 出力先へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_token_logon("alice", nullptr, &token,
                                               nullptr); // [手順] - password に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);                         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(make_filled_token_pointer(), token); // [確認_異常系] - token_out が書き換えられないこと。
}

// token_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, logon_returns_invalid_argument_when_token_out_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。

    // Act
    int actual_ret = cplat_account_token_logon("alice", "secret", nullptr,
                                               nullptr); // [手順] - token_out に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// from_id が uid、主グループ、補助グループ 3 個、名前、ホーム、シェルを保持することの確認
TEST(accountTokenLinuxTest, from_id_returns_token_holding_user_information)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                // [状態] - pwd の mock を用意する。
    NiceMock<Mock_grp> mock_grp;                // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0); // [状態] - 確保と解放の数を記録する。
    cplat_account_id id =
        make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER);   // [状態] - uid 1234 の USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer(); // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, kAliceUid, _, _, _, _)).WillOnce(Invoke(pwuid_found));
    // [Pre-Assert確認_正常系] - getpwuid_r() が uid 1234 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、名前 alice、gid 100、ホーム、シェルを設定して 0 を返す。
    EXPECT_CALL(mock_grp, getgrouplist(_, _, _, StrEq("alice"), kAliceGid, _, _)).WillOnce(Invoke(grouplist_three));
    // [Pre-Assert確認_正常系] - getgrouplist() が名前 alice と gid 100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getgrouplist() から、補助グループ 3 個を設定して 3 を返す。

    // Act
    int actual_ret = cplat_account_token_from_id(
        &id, &token, &detail); // [手順] - uid 1234 の識別子を指定して cplat_account_token_from_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);          // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);                // [確認_正常系] - token_out にトークンが格納されること。
    EXPECT_EQ(kAliceUid, token->uid);         // [確認_正常系] - uid が 1234 であること。
    EXPECT_EQ(kAliceGid, token->gid);         // [確認_正常系] - 主グループが 100 であること。
    EXPECT_EQ(3U, token->group_count);        // [確認_正常系] - 補助グループが 3 個であること。
    EXPECT_EQ(100U, token->groups[0]);        // [確認_正常系] - 補助グループの 1 個目が 100 であること。
    EXPECT_EQ(200U, token->groups[1]);        // [確認_正常系] - 補助グループの 2 個目が 200 であること。
    EXPECT_EQ(300U, token->groups[2]);        // [確認_正常系] - 補助グループの 3 個目が 300 であること。
    EXPECT_STREQ("alice", token->name);       // [確認_正常系] - 名前が alice であること。
    EXPECT_STREQ("/home/alice", token->home); // [確認_正常系] - ホームが /home/alice であること。
    EXPECT_STREQ("/bin/bash", token->shell);  // [確認_正常系] - シェルが /bin/bash であること。
    EXPECT_EQ(nullptr, token->session_env);   // [確認_正常系] - セッションの環境変数が NULL であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
    EXPECT_EQ(
        5,
        g_live_allocations); // [確認_正常系] - 生きている領域が、トークン、補助グループ、名前、ホーム、シェルの 5 個であること。

    cplat_account_token_dispose(token); // [手順] - cplat_account_token_dispose() で破棄する。
    EXPECT_EQ(0, g_live_allocations);   // [確認_正常系] - 破棄の後、確保した領域がすべて解放されること。
}

// getgrouplist() が 1 回目に -1 と要素数 40 を返した場合に、40 個で確保し直して成功することの確認
TEST(accountTokenLinuxTest, from_id_retries_getgrouplist_once_with_returned_count)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                              // [状態] - pwd の mock を用意する。
    NiceMock<Mock_grp> mock_grp;                                              // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0);                               // [状態] - 確保と解放の数を記録する。
    InSequence sequence;                                                      // [状態] - 呼び出しの順序を検証する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = nullptr;                                     // [状態] - 出力先を用意する。
    g_first_ngroups = 0;
    g_second_ngroups = 0;

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Invoke(pwuid_found));
    // [Pre-Assert確認_正常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、uid 1234 の結果を設定して 0 を返す。
    EXPECT_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _))
        .WillOnce(Invoke(grouplist_too_small))
        .WillOnce(Invoke(grouplist_forty));
    // [Pre-Assert確認_正常系] - getgrouplist() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は -1 と要素数 40 を返し、2 回目は 40 個を設定して 40 を返す。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, nullptr); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);           // [確認_正常系] - token_out にトークンが格納されること。
    EXPECT_EQ(32, g_first_ngroups);      // [確認_正常系] - 1 回目の要素数が 32 であること。
    EXPECT_EQ(40, g_second_ngroups);     // [確認_正常系] - 2 回目の要素数が 40 であること。
    EXPECT_EQ(40U, token->group_count);  // [確認_正常系] - 補助グループが 40 個であること。
    EXPECT_EQ(1039U, token->groups[39]); // [確認_正常系] - 補助グループの最後が 1039 であること。

    cplat_account_token_dispose(token); // [手順] - cplat_account_token_dispose() で破棄する。
    EXPECT_EQ(0, g_live_allocations);   // [確認_正常系] - 確保した領域がすべて解放されること (32 個の配列を含む)。
}

// 再試行しても getgrouplist() が -1 を返す場合に LIMIT_EXCEEDED を返し、領域を解放することの確認
TEST(accountTokenLinuxTest, from_id_returns_limit_exceeded_when_getgrouplist_fails_again)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                              // [状態] - pwd の mock を用意する。
    NiceMock<Mock_grp> mock_grp;                                              // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0);                               // [状態] - 確保と解放の数を記録する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                 // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Invoke(pwuid_found));
    // [Pre-Assert確認_異常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、uid 1234 の結果を設定して 0 を返す。
    EXPECT_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _)).Times(2).WillRepeatedly(Invoke(grouplist_too_small));
    // [Pre-Assert確認_異常系] - getgrouplist() が 2 回だけ呼び出されること (再試行は 1 回)。
    // [Pre-Assert手順] - getgrouplist() から -1 と要素数 40 を返す。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, nullptr); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(nullptr, token);                       // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(0, g_live_allocations);                // [確認_異常系] - 確保した領域がすべて解放されること。
}

// GROUP の識別子を拒否することの確認
TEST(accountTokenLinuxTest, from_id_returns_invalid_argument_when_id_is_group)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                               // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                           // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_number_id(kAliceGid, CPLAT_ACCOUNT_KIND_GROUP); // [状態] - GROUP の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                  // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - getpwuid_r() が呼び出されないこと。
    // [Pre-Assert手順] - getpwuid_r() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret = cplat_account_token_from_id(&id, &token, nullptr); // [手順] - GROUP の識別子を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);                         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(make_filled_token_pointer(), token); // [確認_異常系] - token_out が書き換えられないこと。
}

// 識別子の kind が NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;      // [状態] - cplat の mock を用意する。
    cplat_account_id id = {};             // [状態] - ゼロ初期化した識別子 (未設定) を用意する。
    cplat_account_token *token = nullptr; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_token_from_id(&id, &token, nullptr); // [手順] - 未設定の識別子を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 識別子の size が 4 以外の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_invalid_argument_when_size_is_eight)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = nullptr;                                     // [状態] - 出力先を用意する。
    id.size = 8U;                                                             // [状態] - size を 8 にする。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, nullptr); // [手順] - size が 8 の識別子を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// id が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_invalid_argument_when_id_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;      // [状態] - cplat の mock を用意する。
    cplat_account_token *token = nullptr; // [状態] - 出力先を用意する。

    // Act
    int actual_ret =
        cplat_account_token_from_id(nullptr, &token, nullptr); // [手順] - id に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// token_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_invalid_argument_when_token_out_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, nullptr, nullptr); // [手順] - token_out に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 該当するユーザーがない場合に NOT_FOUND を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_not_found_when_user_does_not_exist)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                              // [状態] - pwd の mock を用意する。
    NiceMock<Mock_grp> mock_grp;                                              // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0);                               // [状態] - 確保と解放の数を記録する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                 // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Invoke(pwuid_not_found));
    // [Pre-Assert確認_異常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、結果を NULL にして 0 を返す。
    EXPECT_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - getgrouplist() が呼び出されないこと。
    // [Pre-Assert手順] - getgrouplist() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, &detail); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);         // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(0, g_live_allocations); // [確認_異常系] - 確保した領域がすべて解放されること。
}

// getpwuid_r() が EIO で失敗した場合に、既定の対応の結果コードと errno の詳細を返すことの確認
TEST(accountTokenLinuxTest, from_id_reports_errno_when_getpwuid_r_fails)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                              // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0);                               // [状態] - 確保と解放の数を記録する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                 // [状態] - 出力先へ値を入れる。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_NONE, CPLAT_OK, 0UL};            // [状態] - 詳細を空にする。
    const int expected_ret = cplat_internal_result_from_errno(EIO); // [状態] - EIO の既定の対応の結果コードを求める。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Return(EIO));
    // [Pre-Assert確認_異常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から EIO を返す。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, &detail); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が EIO の既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO,
              detail.domain);               // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが戻り値と等しいこと。
    EXPECT_EQ(static_cast<unsigned long>(EIO), detail.code); // [確認_異常系] - 詳細の値が EIO であること。
    EXPECT_EQ(0, g_live_allocations);                        // [確認_異常系] - 確保した領域がすべて解放されること。
}

// getpwuid_r() が ERANGE を返し続ける場合に、65536 [byte] まで試して LIMIT_EXCEEDED を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_limit_exceeded_when_erange_continues)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                              // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0);                               // [状態] - 確保と解放の数を記録する。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                 // [状態] - 出力先へ値を入れる。
    g_erange_count = 0U;

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillRepeatedly(Invoke(pwuid_erange_record));
    // [Pre-Assert確認_異常系] - getpwuid_r() が呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、領域の大きさを記録して ERANGE を返す。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, nullptr); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(7U, g_erange_count);                   // [確認_異常系] - 1024 から 65536 まで 7 回呼び出されること。
    EXPECT_EQ(1024U, g_erange_sizes[0]);             // [確認_異常系] - 1 回目の領域が 1024 [byte] であること。
    EXPECT_EQ(2048U, g_erange_sizes[1]);             // [確認_異常系] - 2 回目の領域が 2048 [byte] であること。
    EXPECT_EQ(65536U, g_erange_sizes[6]);            // [確認_異常系] - 最後の領域が 65536 [byte] であること。
    EXPECT_EQ(nullptr, token);                       // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(0, g_live_allocations);                // [確認_異常系] - 確保した領域がすべて解放されること。
}

// getpwuid_r() の作業用の領域の確保に失敗した場合に OUT_OF_MEMORY を返すことの確認
TEST(accountTokenLinuxTest, from_id_returns_out_of_memory_when_work_buffer_allocation_fails)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                                              // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 1);                               // [状態] - 1 回目の確保を失敗させる。
    cplat_account_id id = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - USER の識別子を作る。
    cplat_account_token *token = make_filled_token_pointer();                 // [状態] - 出力先へ値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - getpwuid_r() が呼び出されないこと。
    // [Pre-Assert手順] - getpwuid_r() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret =
        cplat_account_token_from_id(&id, &token, nullptr); // [手順] - cplat_account_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, token);                      // [確認_異常系] - token_out に NULL が格納されること。
    EXPECT_EQ(0, g_live_allocations);               // [確認_異常系] - 確保した領域がすべて解放されること。
}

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
    // [Pre-Assert手順] - getpwuid_r() から、uid 1234 の結果を設定して 0 を返す。
    if (GetParam() == 7)
    {
        EXPECT_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _)).WillOnce(Invoke(grouplist_too_small));
        // [Pre-Assert確認_異常系] - 7 番目の確保の失敗では、getgrouplist() が 1 回だけ呼び出されること。
        // [Pre-Assert手順] - getgrouplist() から -1 と要素数 40 を返す。
    }
    else
    {
        ON_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _)).WillByDefault(Invoke(grouplist_three));
        // [Pre-Assert手順] - getgrouplist() から、補助グループ 3 個を設定して 3 を返す。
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

// get_id がトークンの uid を USER の識別子で返すことの確認
TEST(accountTokenLinuxTest, get_id_returns_user_id_of_token_uid)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                // [状態] - pwd の mock を用意する。
    NiceMock<Mock_grp> mock_grp;                // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0); // [状態] - 確保と解放の数を記録する。
    ON_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(pwuid_found)); // [状態] - ユーザーが見つかる状態にする。
    ON_CALL(mock_grp, getgrouplist(_, _, _, _, _, _, _))
        .WillByDefault(Invoke(grouplist_three));       // [状態] - 補助グループが 3 個の状態にする。
    cplat_account_token *token = create_alice_token(); // [状態] - uid 1234 のトークンを作る。
    cplat_account_id id = make_filled_id();            // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_account_id expected = make_number_id(kAliceUid, CPLAT_ACCOUNT_KIND_USER); // [状態] - 期待する識別子を作る。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};       // [状態] - 詳細へ値を入れる。

    ASSERT_NE(nullptr, token); // [状態] - トークンが作れていること。

    // Act
    int actual_ret =
        cplat_account_token_get_id(token, &id, &detail); // [手順] - cplat_account_token_get_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0,
              std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が uid 1234 の USER の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。

    cplat_account_token_dispose(token);
}

// get_id の token が NULL の場合に INVALID_ARGUMENT を返し、id_out を書き換えないことの確認
TEST(accountTokenLinuxTest, get_id_returns_invalid_argument_when_token_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Act
    int actual_ret =
        cplat_account_token_get_id(nullptr, &id, &detail); // [手順] - token に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_異常系] - 詳細がクリアされること。
}

// get_id の id_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountTokenLinuxTest, get_id_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
    cplat_account_token token = {};  // [状態] - 内容を使わないトークンを用意する。

    // Act
    int actual_ret =
        cplat_account_token_get_id(&token, nullptr, nullptr); // [手順] - id_out に nullptr を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// dispose が NULL を受け取っても何もしないことの確認
TEST(accountTokenLinuxTest, dispose_does_nothing_when_token_is_null)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_free(_)).Times(0);
    // [Pre-Assert確認_正常系] - cplat_free() が呼び出されないこと。
    // [Pre-Assert手順] - cplat_free() は呼び出されない想定のため、動作を注入しない。

    // Act
    cplat_account_token_dispose(nullptr); // [手順] - nullptr を指定して cplat_account_token_dispose() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - 異常終了せずに戻ること。
}

// dispose が補助グループ、名前、ホーム、シェル、環境変数の各領域とトークンを解放することの確認
TEST(accountTokenLinuxTest, dispose_releases_all_fields_including_session_env)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    install_allocation_tracking(mock_cplat, 0); // [状態] - 確保と解放の数を記録する。
    cplat_account_token *token =
        static_cast<cplat_account_token *>(tracked_calloc(1U, sizeof(*token))); // [状態] - トークンを確保する。
    token->groups = static_cast<gid_t *>(tracked_calloc(2U, sizeof(gid_t)));    // [状態] - 補助グループを確保する。
    token->group_count = 2U;
    token->name = tracked_strdup("alice");       // [状態] - 名前を確保する。
    token->home = tracked_strdup("/home/alice"); // [状態] - ホームを確保する。
    token->shell = tracked_strdup("/bin/bash");  // [状態] - シェルを確保する。
    token->session_env = static_cast<char **>(
        tracked_calloc(3U, sizeof(char *)));       // [状態] - 環境変数の配列 (要素 2 個と終端) を確保する。
    token->session_env[0] = tracked_strdup("A=1"); // [状態] - 環境変数 1 個目を確保する。
    token->session_env[1] = tracked_strdup("B=2"); // [状態] - 環境変数 2 個目を確保する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_free(_)).Times(8);
    // [Pre-Assert確認_正常系] - cplat_free() が、環境変数 2 個、配列、補助グループ、名前、ホーム、シェル、トークンの 8 回呼び出されること。
    // [Pre-Assert手順] - cplat_free() は、既定の動作 (記録して実関数へ委譲) のまま呼び出す。

    EXPECT_EQ(8, g_live_allocations); // [状態] - 確保した領域が 8 個であること。

    // Act
    cplat_account_token_dispose(token); // [手順] - cplat_account_token_dispose() を呼び出す。

    // Assert
    EXPECT_EQ(0, g_live_allocations); // [確認_正常系] - 確保した領域がすべて解放されること。
}
