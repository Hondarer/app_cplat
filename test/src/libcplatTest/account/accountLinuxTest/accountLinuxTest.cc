#include <testfw.h>
#include <mock_cplat.h>
#include <mock_grp.h>
#include <mock_pwd.h>
#include <mock_unistd.h>

#include <cplat/account/account.h>
#include <cplat/account/account_internal.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/base/result_internal.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

#include <grp.h>
#include <pwd.h>
#include <sys/types.h>
#include <unistd.h>

using testing::_;
using testing::ElementsAre;
using testing::Eq;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

namespace
{

/** make_filled_id() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** getpwnam_r() の mock が結果として返す uid。 */
constexpr uid_t kAliceUid = 1234;

/** getgrnam_r() の mock が結果として返す gid。 */
constexpr gid_t kStaffGid = 4321;

/** pwnam_erange_record() が記録した作業用の領域の大きさ [byte]。 */
std::vector<size_t> g_buffer_sizes;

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

/** 4 [byte] の数値の識別子 (USER) を作る。 */
cplat_account_id make_number_id(uint32_t number)
{
    cplat_account_id id = {};

    id.kind = static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_USER);
    id.size = 4U;
    std::memcpy(id.value, &number, sizeof(number));

    return id;
}

/** passwd の結果を作業用の領域へ作り、見つかった状態にする。 */
int fill_passwd(struct passwd *pwd, char *buf, size_t buflen, struct passwd **result, uid_t uid, const char *name)
{
    std::memset(pwd, 0, sizeof(*pwd));
    std::strncpy(buf, name, buflen - 1U);
    pwd->pw_name = buf;
    pwd->pw_uid = uid;
    *result = pwd;

    return 0;
}

/** group の結果を作業用の領域へ作り、見つかった状態にする。 */
int fill_group(struct group *grp, char *buf, size_t buflen, struct group **result, gid_t gid, const char *name)
{
    std::memset(grp, 0, sizeof(*grp));
    std::strncpy(buf, name, buflen - 1U);
    grp->gr_name = buf;
    grp->gr_gid = gid;
    *result = grp;

    return 0;
}

/** getpwnam_r() の mock の動作。uid 1234 の "alice" が見つかる。 */
int pwnam_found(const char *, int, const char *, const char *, struct passwd *pwd, char *buf, size_t buflen,
                struct passwd **result)
{
    return fill_passwd(pwd, buf, buflen, result, kAliceUid, "alice");
}

/** getpwnam_r() の mock の動作。該当なし (戻り値 0、結果 NULL)。 */
int pwnam_not_found(const char *, int, const char *, const char *, struct passwd *, char *, size_t,
                    struct passwd **result)
{
    *result = nullptr;

    return 0;
}

/** getpwnam_r() の mock の動作。領域の大きさを記録して ERANGE を返す。 */
int pwnam_erange_record(const char *, int, const char *, const char *, struct passwd *, char *, size_t buflen,
                        struct passwd **result)
{
    g_buffer_sizes.push_back(buflen);
    *result = nullptr;

    return ERANGE;
}

/** getpwuid_r() の mock の動作。名前 "alice" が見つかる。 */
int pwuid_found(const char *, int, const char *, uid_t uid, struct passwd *pwd, char *buf, size_t buflen,
                struct passwd **result)
{
    return fill_passwd(pwd, buf, buflen, result, uid, "alice");
}

/** getpwuid_r() の mock の動作。該当なし (戻り値 0、結果 NULL)。 */
int pwuid_not_found(const char *, int, const char *, uid_t, struct passwd *, char *, size_t, struct passwd **result)
{
    *result = nullptr;

    return 0;
}

/** getgrnam_r() の mock の動作。gid 4321 の "staff" が見つかる。 */
int grnam_found(const char *, int, const char *, const char *, struct group *grp, char *buf, size_t buflen,
                struct group **result)
{
    return fill_group(grp, buf, buflen, result, kStaffGid, "staff");
}

/** getgrnam_r() の mock の動作。該当なし (戻り値 0、結果 NULL)。 */
int grnam_not_found(const char *, int, const char *, const char *, struct group *, char *, size_t,
                    struct group **result)
{
    *result = nullptr;

    return 0;
}

/** getgrgid_r() の mock の動作。名前 "staff" が見つかる。 */
int grgid_found(const char *, int, const char *, gid_t gid, struct group *grp, char *buf, size_t buflen,
                struct group **result)
{
    return fill_group(grp, buf, buflen, result, gid, "staff");
}

} // namespace

// USER の REAL で getuid() の値が識別子になることの確認
TEST(accountLinuxTest, get_current_returns_user_real_id_from_getuid)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;      // [状態] - unistd の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(1001U, CPLAT_ACCOUNT_KIND_USER,
                                          &expected); // [状態] - 数値 1001 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, getuid(_, _, _)).WillOnce(Return(static_cast<uid_t>(1001)));
    // [Pre-Assert確認_正常系] - getuid() が 1 回呼び出されること。
    // [Pre-Assert手順] - getuid() から 1001 を返す。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - geteuid() が呼び出されないこと。
    // [Pre-Assert手順] - geteuid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, getgid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getgid() が呼び出されないこと。
    // [Pre-Assert手順] - getgid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, getegid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getegid() が呼び出されないこと。
    // [Pre-Assert手順] - getegid() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_REAL を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が数値 1001 の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// USER の EFFECTIVE で geteuid() の値が識別子になることの確認
TEST(accountLinuxTest, get_current_returns_user_effective_id_from_geteuid)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;      // [状態] - unistd の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(1002U, CPLAT_ACCOUNT_KIND_USER,
                                          &expected); // [状態] - 数値 1002 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).WillOnce(Return(static_cast<uid_t>(1002)));
    // [Pre-Assert確認_正常系] - geteuid() が 1 回呼び出されること。
    // [Pre-Assert手順] - geteuid() から 1002 を返す。
    EXPECT_CALL(mock_unistd, getuid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getuid() が呼び出されないこと。
    // [Pre-Assert手順] - getuid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, getgid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getgid() が呼び出されないこと。
    // [Pre-Assert手順] - getgid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, getegid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getegid() が呼び出されないこと。
    // [Pre-Assert手順] - getegid() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_USER、CPLAT_ACCOUNT_CURRENT_EFFECTIVE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が数値 1002 の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// GROUP の REAL で getgid() の値が識別子になることの確認
TEST(accountLinuxTest, get_current_returns_group_real_id_from_getgid)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;      // [状態] - unistd の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(2001U, CPLAT_ACCOUNT_KIND_GROUP,
                                          &expected); // [状態] - 数値 2001 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, getgid(_, _, _)).WillOnce(Return(static_cast<gid_t>(2001)));
    // [Pre-Assert確認_正常系] - getgid() が 1 回呼び出されること。
    // [Pre-Assert手順] - getgid() から 2001 を返す。
    EXPECT_CALL(mock_unistd, getuid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getuid() が呼び出されないこと。
    // [Pre-Assert手順] - getuid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - geteuid() が呼び出されないこと。
    // [Pre-Assert手順] - geteuid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, getegid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getegid() が呼び出されないこと。
    // [Pre-Assert手順] - getegid() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_GROUP, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP、CPLAT_ACCOUNT_CURRENT_REAL を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が数値 2001 の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// GROUP の EFFECTIVE で getegid() の値が識別子になることの確認
TEST(accountLinuxTest, get_current_returns_group_effective_id_from_getegid)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;      // [状態] - unistd の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(2002U, CPLAT_ACCOUNT_KIND_GROUP,
                                          &expected); // [状態] - 数値 2002 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, getegid(_, _, _)).WillOnce(Return(static_cast<gid_t>(2002)));
    // [Pre-Assert確認_正常系] - getegid() が 1 回呼び出されること。
    // [Pre-Assert手順] - getegid() から 2002 を返す。
    EXPECT_CALL(mock_unistd, getuid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getuid() が呼び出されないこと。
    // [Pre-Assert手順] - getuid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, geteuid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - geteuid() が呼び出されないこと。
    // [Pre-Assert手順] - geteuid() は呼び出されない想定のため、動作を注入しない。
    EXPECT_CALL(mock_unistd, getgid(_, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - getgid() が呼び出されないこと。
    // [Pre-Assert手順] - getgid() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_GROUP, CPLAT_ACCOUNT_CURRENT_EFFECTIVE, &id,
        &detail); // [手順] - CPLAT_ACCOUNT_KIND_GROUP、CPLAT_ACCOUNT_CURRENT_EFFECTIVE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が数値 2002 の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// kind に CPLAT_ACCOUNT_KIND_NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_current_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_NONE, CPLAT_ACCOUNT_CURRENT_REAL, &id,
        &detail); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// which に未定義の値 0 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_current_returns_invalid_argument_when_which_is_undefined_zero)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, static_cast<cplat_account_current>(0), &id,
        &detail); // [手順] - which に未定義の値 0 を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// which に未定義の値 3 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_current_returns_invalid_argument_when_which_is_undefined_three)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, static_cast<cplat_account_current>(3), &id,
        &detail); // [手順] - which に未定義の値 3 を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// id_out に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_current_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_get_current(
        CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, nullptr,
        &detail); // [手順] - id_out に nullptr を指定して cplat_account_get_current() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// USER を名前から求められることの確認
TEST(accountLinuxTest, lookup_name_returns_user_id)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;            // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(1234U, CPLAT_ACCOUNT_KIND_USER,
                                          &expected); // [状態] - 数値 1234 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, StrEq("alice"), _, _, Eq(1024U), _)).WillOnce(Invoke(pwnam_found));
    // [Pre-Assert確認_正常系] - getpwnam_r() が "alice" と 1024 [byte] の領域を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getpwnam_r() から、uid 1234 の結果を設定して 0 を返す。

    // Act
    int actual_ret =
        cplat_account_lookup_name("alice", CPLAT_ACCOUNT_KIND_USER, &id,
                                  &detail); // [手順] - USER を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0,
              std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が uid 1234 の USER の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// GROUP を名前から求められることの確認
TEST(accountLinuxTest, lookup_name_returns_group_id)
{
    // Arrange
    NiceMock<Mock_grp> mock_grp;            // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(4321U, CPLAT_ACCOUNT_KIND_GROUP,
                                          &expected); // [状態] - 数値 4321 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_grp, getgrnam_r(_, _, _, StrEq("staff"), _, _, Eq(1024U), _)).WillOnce(Invoke(grnam_found));
    // [Pre-Assert確認_正常系] - getgrnam_r() が "staff" と 1024 [byte] の領域を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getgrnam_r() から、gid 4321 の結果を設定して 0 を返す。

    // Act
    int actual_ret =
        cplat_account_lookup_name("staff", CPLAT_ACCOUNT_KIND_GROUP, &id,
                                  &detail); // [手順] - GROUP を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0,
              std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が gid 4321 の GROUP の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// USER が見つからない (戻り値 0 で結果 NULL) 場合に NOT_FOUND を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_not_found_for_user_when_result_is_null)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;            // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, StrEq("nobody_such"), _, _, _, _)).WillOnce(Invoke(pwnam_not_found));
    // [Pre-Assert確認_異常系] - getpwnam_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwnam_r() から、結果に nullptr を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "nobody_such", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - 該当のない名前を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// GROUP が見つからない (戻り値 0 で結果 NULL) 場合に NOT_FOUND を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_not_found_for_group_when_result_is_null)
{
    // Arrange
    NiceMock<Mock_grp> mock_grp;            // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_grp, getgrnam_r(_, _, _, StrEq("nogroup_such"), _, _, _, _)).WillOnce(Invoke(grnam_not_found));
    // [Pre-Assert確認_異常系] - getgrnam_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getgrnam_r() から、結果に nullptr を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "nogroup_such", CPLAT_ACCOUNT_KIND_GROUP, &id,
        &detail); // [手順] - 該当のない名前を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// ERANGE の後に領域を 2 倍 (2048 [byte]) にして再試行し、成功することの確認
TEST(accountLinuxTest, lookup_name_retries_with_doubled_buffer_after_erange)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;            // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    InSequence sequence;                    // [状態] - 呼び出しの順序を検証する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};    // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id expected = {}; // [状態] - 期待する識別子の変数を用意する。
    cplat_internal_account_id_from_number(1234U, CPLAT_ACCOUNT_KIND_USER,
                                          &expected); // [状態] - 数値 1234 の期待する識別子を作る。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, StrEq("alice"), _, _, Eq(1024U), _)).WillOnce(Return(ERANGE));
    // [Pre-Assert確認_正常系] - 1 回目の getpwnam_r() が 1024 [byte] の領域を指定して呼び出されること。
    // [Pre-Assert手順] - 1 回目の getpwnam_r() から ERANGE を返す。
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, StrEq("alice"), _, _, Eq(2048U), _)).WillOnce(Invoke(pwnam_found));
    // [Pre-Assert確認_正常系] - 2 回目の getpwnam_r() が 2048 [byte] の領域を指定して呼び出されること。
    // [Pre-Assert手順] - 2 回目の getpwnam_r() から、uid 1234 の結果を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_lookup_name("alice", CPLAT_ACCOUNT_KIND_USER, &id,
                                               &detail); // [手順] - cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0,
              std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が uid 1234 の USER の識別子であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// ERANGE が続く場合に 65536 [byte] まで試して LIMIT_EXCEEDED を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_limit_exceeded_when_erange_continues)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;            // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    g_buffer_sizes.clear();                 // [状態] - 記録した領域の大きさを空にする。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, StrEq("alice"), _, _, _, _))
        .Times(7)
        .WillRepeatedly(Invoke(pwnam_erange_record));
    // [Pre-Assert確認_異常系] - getpwnam_r() が 7 回呼び出されること。
    // [Pre-Assert手順] - getpwnam_r() から、領域の大きさを記録して ERANGE を返す。

    // Act
    int actual_ret =
        cplat_account_lookup_name("alice", CPLAT_ACCOUNT_KIND_USER, &id,
                                  &detail); // [手順] - ERANGE が続く状態で cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_THAT(g_buffer_sizes,
                ElementsAre(1024U, 2048U, 4096U, 8192U, 16384U, 32768U,
                            65536U)); // [確認_異常系] - 領域の大きさが 1024 から 65536 まで 2 倍ずつ増えること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO,
              detail.domain); // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED,
              detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERANGE), detail.code); // [確認_異常系] - 詳細の値が ERANGE であること。
    EXPECT_TRUE(is_filled_id(id));                              // [確認_異常系] - 出力先が書き換えられていないこと。
}

// EIO の場合に既定の対応の結果コードを返し、詳細へ記録することの確認
TEST(accountLinuxTest, lookup_name_reports_errno_with_default_mapping_when_eio)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;            // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_errno(EIO); // [状態] - EIO の既定の対応の結果コードを求める。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, StrEq("alice"), _, _, _, _)).WillOnce(Return(EIO));
    // [Pre-Assert確認_異常系] - getpwnam_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwnam_r() から EIO を返す。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - getpwnam_r() が EIO で失敗する状態で cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が EIO の既定の対応の結果コードであること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO,
              detail.domain);               // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが戻り値と等しいこと。
    EXPECT_EQ(static_cast<unsigned long>(EIO), detail.code); // [確認_異常系] - 詳細の値が EIO であること。
    EXPECT_TRUE(is_filled_id(id));                           // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 作業用の領域を確保できない場合に OUT_OF_MEMORY を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_out_of_memory_when_calloc_fails)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;            // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;        // [状態] - cplat の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_pwd, getpwnam_r(_, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - getpwnam_r() が呼び出されないこと。
    // [Pre-Assert手順] - getpwnam_r() は呼び出されない想定のため、動作を注入しない。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - cplat_calloc() が失敗する状態で cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_TRUE(is_filled_id(id));                  // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_invalid_argument_when_name_is_null)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_lookup_name(
        nullptr, CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - name に nullptr を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name に空文字列の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_invalid_argument_when_name_is_empty)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "", CPLAT_ACCOUNT_KIND_USER, &id,
        &detail); // [手順] - name に空文字列を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// kind に CPLAT_ACCOUNT_KIND_NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_NONE, &id,
        &detail); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// id_out に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, lookup_name_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL}; // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_account_lookup_name(
        "alice", CPLAT_ACCOUNT_KIND_USER, nullptr,
        &detail); // [手順] - id_out に nullptr を指定して cplat_account_lookup_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// USER の名前を uid から求められることの確認
TEST(accountLinuxTest, get_name_returns_user_name)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                 // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_number_id(1234U); // [状態] - uid 1234 の USER の識別子を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, Eq(static_cast<uid_t>(1234)), _, _, Eq(1024U), _))
        .WillOnce(Invoke(pwuid_found));
    // [Pre-Assert確認_正常系] - getpwuid_r() が uid 1234 と 1024 [byte] の領域を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、名前 "alice" の結果を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail, &id); // [手順] - USER の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("alice", name);     // [確認_正常系] - name が "alice" であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// GROUP の名前を gid から求められることの確認
TEST(accountLinuxTest, get_name_returns_group_name)
{
    // Arrange
    NiceMock<Mock_grp> mock_grp;                // [状態] - grp の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                               // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_number_id(4321U);               // [状態] - gid 4321 の識別子を用意する。
    id.kind = static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_GROUP); // [状態] - kind を GROUP にする。

    // Pre-Assert
    EXPECT_CALL(mock_grp, getgrgid_r(_, _, _, Eq(static_cast<gid_t>(4321)), _, _, Eq(1024U), _))
        .WillOnce(Invoke(grgid_found));
    // [Pre-Assert確認_正常系] - getgrgid_r() が gid 4321 と 1024 [byte] の領域を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - getgrgid_r() から、名前 "staff" の結果を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail, &id); // [手順] - GROUP の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("staff", name);     // [確認_正常系] - name が "staff" であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// 名前が見つからない (戻り値 0 で結果 NULL) 場合に NOT_FOUND を返すことの確認
TEST(accountLinuxTest, get_name_returns_not_found_when_result_is_null)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                 // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_number_id(1234U); // [状態] - uid 1234 の USER の識別子を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Invoke(pwuid_not_found));
    // [Pre-Assert確認_異常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、結果に nullptr を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_get_name(
        name, sizeof(name), &detail, &id); // [手順] - 該当のない識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ('\0', name[0]);                   // [確認_異常系] - name の先頭が空文字列になること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// 名前が出力先に収まらない場合に BUFFER_TOO_SMALL を返し、先頭を空文字列にすることの確認
TEST(accountLinuxTest, get_name_returns_buffer_too_small_when_name_does_not_fit)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                 // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_number_id(1234U); // [状態] - uid 1234 の USER の識別子を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Invoke(pwuid_found));
    // [Pre-Assert確認_異常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、名前 "alice" の結果を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_get_name(
        name, 5U, &detail,
        &id); // [手順] - "alice" の終端を含む長さ (6 [byte]) より 1 小さい 5 を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              actual_ret);    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// 名前が出力先にちょうど収まる場合に成功することの確認
TEST(accountLinuxTest, get_name_succeeds_when_name_fits_exactly)
{
    // Arrange
    NiceMock<Mock_pwd> mock_pwd;                // [状態] - pwd の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;            // [状態] - cplat の mock を用意する。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                 // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_number_id(1234U); // [状態] - uid 1234 の USER の識別子を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pwd, getpwuid_r(_, _, _, _, _, _, _, _)).WillOnce(Invoke(pwuid_found));
    // [Pre-Assert確認_正常系] - getpwuid_r() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpwuid_r() から、名前 "alice" の結果を設定して 0 を返す。

    // Act
    int actual_ret = cplat_account_get_name(
        name, 6U, &detail, &id); // [手順] - 終端を含む長さ (6 [byte]) を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("alice", name);     // [確認_正常系] - name が "alice" であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// name_out に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_name_returns_invalid_argument_when_name_out_is_null)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};              // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id id = make_number_id(1U); // [状態] - 識別子を用意する。

    // Act
    int actual_ret =
        cplat_account_get_name(nullptr, CPLAT_ACCOUNT_NAME_SIZE, &detail,
                               &id); // [手順] - name_out に nullptr を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// name_size に 0 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_name_returns_invalid_argument_when_name_size_is_zero)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_number_id(1U);   // [状態] - 識別子を用意する。

    // Act
    int actual_ret = cplat_account_get_name(
        name, 0U, &detail, &id); // [手順] - name_size に 0 を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);   // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ('x', name[0]); // [確認_異常系] - name_size が 0 の場合は name が書き換えられないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// id に nullptr の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_name_returns_invalid_argument_when_id_is_null)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail,
                               nullptr); // [手順] - id に nullptr を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);   // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ('x', name[0]); // [確認_異常系] - 引数の検証で失敗したため、name が書き換わらないこと。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// kind が NONE の識別子の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_name_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                              // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'};               // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_number_id(1U);                 // [状態] - 識別子を用意する。
    id.kind = static_cast<uint32_t>(CPLAT_ACCOUNT_KIND_NONE); // [状態] - kind を CPLAT_ACCOUNT_KIND_NONE にする。

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail,
                               &id); // [手順] - kind が NONE の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// size が 8 の識別子の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountLinuxTest, get_name_returns_invalid_argument_when_size_is_eight)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN,
                          99UL};                // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    char name[CPLAT_ACCOUNT_NAME_SIZE] = {'x'}; // [状態] - 名前の出力先を用意する。
    cplat_account_id id = make_number_id(1U);   // [状態] - 識別子を用意する。
    id.size = 8U;                               // [状態] - size を 8 にする。

    // Act
    int actual_ret =
        cplat_account_get_name(name, sizeof(name), &detail,
                               &id); // [手順] - size が 8 の識別子を指定して cplat_account_get_name() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ('\0', name[0]); // [確認_異常系] - name の先頭が空文字列になること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE,
              detail.domain);           // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}
