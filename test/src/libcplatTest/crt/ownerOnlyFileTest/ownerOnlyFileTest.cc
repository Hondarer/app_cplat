// 作成したファイルを所有者限定にして確かめる内部関数の確認 (Linux)

#include <testfw.h>

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)

    #include <cplat/crt/owner_only_file_linux.h>
    #include <mock_unistd.h>
    #include <sys/mock_stat.h>

    #include <cerrno>
    #include <string>

    #include <fcntl.h>
    #include <sys/stat.h>
    #include <unistd.h>

using testing::_;
using testing::Assign;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

/** 確認に使う記述子。OS の関数を mock に替えるため、実体はない。 */
constexpr int kFakeFd = 7;

/** mock が返す実効ユーザー ID。 */
constexpr uid_t kUserId = 1234U;

/** 実際のファイルで確かめるときのパス。 */
const char kPath[] = "ownerOnlyFileTest.dat";

} // namespace

struct ProtectParam
{
    const char *name;
    int fchmod_errno; /**< fchmod() の失敗の errno。0 は成功。 */
    int fstat_errno;  /**< fstat() の失敗の errno。0 は成功。 */
    uid_t uid;
    mode_t mode;
    int expected;
    int pad = 0; /**< 明示的アラインメントです。 */
};

void PrintTo(const ProtectParam &, std::ostream *);
void PrintTo(const ProtectParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", fchmod_errno: " << p.fchmod_errno << ", fstat_errno: " << p.fstat_errno
        << ", uid: " << p.uid << ", mode: " << p.mode << ", expected: " << p.expected;
}

class ownerOnlyFileProtectTest : public TestWithParam<ProtectParam>
{
};

// fchmod() の結果だけで決めず、fstat() で読んだ所有者と権限から結果を決めることの確認
TEST_P(ownerOnlyFileProtectTest, result_is_decided_by_owner_and_mode)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    NiceMock<Mock_unistd> mock_unistd;
    struct stat st = {};

    st.st_uid = GetParam().uid;
    st.st_mode = GetParam().mode; // [状態] - fstat() が返す所有者とモードを用意する。
    ON_CALL(mock_unistd, geteuid(_, _, _)).WillByDefault(Return(kUserId)); // [状態] - 実効ユーザーを kUserId にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - fchmod() が、記述子と 0600 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fchmod() から、fchmod_errno が 0 なら 0 を返し、それ以外なら errno に設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, fchmod(_, _, _, kFakeFd, 0600))
        .WillOnce(DoAll(Assign(&errno, GetParam().fchmod_errno), Return((GetParam().fchmod_errno == 0) ? 0 : -1)));

    // [Pre-Assert確認_正常系 回数=PARAM] - fstat() が、記述子を指定して 1 回呼び出されること。(fchmod() が失敗した場合も調べることの確認)
    // [Pre-Assert手順] - fstat() から、fstat_errno が 0 なら用意した値を設定して 0 を返し、それ以外なら errno に設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, fstat(_, _, _, kFakeFd, _))
        .WillOnce(DoAll(SetArgPointee<4>(st), Assign(&errno, GetParam().fstat_errno),
                        Return((GetParam().fstat_errno == 0) ? 0 : -1)));

    // [Pre-Assert確認_正常系 回数=PARAM] - close() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, close(_, _, _, _)).Times(0);

    // [Pre-Assert確認_正常系 回数=PARAM] - unlink() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, unlink(_, _, _, _)).Times(0);

    // Act
    // [手順] - 記述子を指定して cplat_internal_owner_only_file_protect() を呼び出す。
    const int actual_ret = cplat_internal_owner_only_file_protect(kFakeFd);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が、期待する errno の値であること。
}

INSTANTIATE_TEST_SUITE_P(
    , ownerOnlyFileProtectTest,
    Values(ProtectParam{"protected", 0, 0, kUserId, S_IFREG | 0600, 0},
           ProtectParam{"protected_although_fchmod_is_denied", EPERM, 0, kUserId, S_IFREG | 0600, 0},
           ProtectParam{"protected_although_fchmod_fails", EIO, 0, kUserId, S_IFREG | 0600, 0},
           ProtectParam{"mode_not_kept", 0, 0, kUserId, S_IFREG | 0777, ENOTSUP},
           ProtectParam{"mode_not_kept_and_fchmod_is_denied", EPERM, 0, kUserId, S_IFREG | 0755, ENOTSUP},
           ProtectParam{"mode_not_kept_and_fchmod_is_unsupported", ENOTSUP, 0, kUserId, S_IFREG | 0755, ENOTSUP},
           ProtectParam{"mode_not_kept_by_io_error", EIO, 0, kUserId, S_IFREG | 0400, EIO},
           ProtectParam{"mode_not_kept_by_read_only", EROFS, 0, kUserId, S_IFREG | 0400, EROFS},
           ProtectParam{"special_bit", 0, 0, kUserId, S_IFREG | 01600, ENOTSUP},
           ProtectParam{"owner_is_other_user", 0, 0, kUserId + 1U, S_IFREG | 0600, ENOTSUP},
           ProtectParam{"owner_is_other_user_and_fchmod_is_denied", EPERM, 0, kUserId + 1U, S_IFREG | 0600, ENOTSUP},
           ProtectParam{"fstat_fails", 0, EIO, kUserId, S_IFREG | 0600, EIO},
           ProtectParam{"fstat_fails_after_fchmod", EPERM, EIO, kUserId, S_IFREG | 0600, EIO}),
    [](const TestParamInfo<ProtectParam> &param_info) { return std::string(param_info.param.name); });

class ownerOnlyFileTest : public testing::Test
{
};

// umask で権限が狭まったファイルを、実際に 0600 へそろえることの確認
TEST_F(ownerOnlyFileTest, narrowed_file_is_changed_to_0600)
{
    // Arrange
    struct stat st = {};
    (void)unlink(kPath);              // [状態] - 前回の実行のファイルを削除する。
    const mode_t saved = umask(0277); // [状態] - umask() で、所有者の書き込みも落とす値 (0277) にする。
    const int fd = open(kPath, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600); // [状態] - ファイルを新しく作成する。
    (void)umask(saved);                                                      // [状態] - umask() で元の値に戻す。
    ASSERT_LE(0, fd); // [状態確認] - ファイルを作成できていること。

    // Pre-Assert

    // Act
    // [手順] - 作成したファイルの記述子を指定して cplat_internal_owner_only_file_protect() を呼び出す。
    const int actual_ret = cplat_internal_owner_only_file_protect(fd);
    const int stat_ret = stat(kPath, &st); // [手順] - 作成したファイルを stat() で調べる。

    // Assert
    EXPECT_EQ(0, actual_ret);              // [確認_正常系] - 戻り値が 0 であること。
    EXPECT_EQ(0, stat_ret);                // [確認_正常系] - stat() の戻り値が 0 であること。
    EXPECT_EQ(0600U, st.st_mode & 07777U); // [確認_正常系] - 権限が 0600 であること。
    EXPECT_EQ(geteuid(), st.st_uid);       // [確認_正常系] - 所有者が実効ユーザーであること。

    // Cleanup
    (void)close(fd);
    (void)unlink(kPath);
}

#endif /* PLATFORM_LINUX */
