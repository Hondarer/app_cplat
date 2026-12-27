#include <cplat/base/platform.h>

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/crt/path.h>

#if defined(PLATFORM_LINUX)
    #include <sys/mock_statvfs.h>
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif /* PLATFORM_ */

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

using testing::_;
using testing::DoAll;
using testing::DoDefault;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

namespace
{
// 失敗した場合に、呼び出し元の値が残ることを確かめるための初期値。
const cplat_disk_space kUntouched = {11U, 22U, 33U};
} // namespace

class pathDiskSpaceTest : public testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;

    // [サブ手順 名前=pathDiskSpaceTest.SetUp]
    void SetUp() override
    {
        std::error_code ec;
        std::string test_name = testing::UnitTest::GetInstance()->current_test_info()->name();

        /* パラメーター化テストの名前は "/" を含むため、1 つのディレクトリ名として使える文字に置き換える。 */
        std::replace(test_name.begin(), test_name.end(), '/', '_');
        work_dir_ = "pathDiskSpaceTest_work_" + test_name;
        (void)std::filesystem::remove_all(work_dir_, ec);
        // [状態確認] - カレント ディレクトリに、テストごとの作業用ディレクトリを作成できること。
        ASSERT_TRUE(std::filesystem::create_directory(work_dir_, ec));
        std::ofstream(work_dir_ + "/a.txt", std::ios::binary) << "data";
        // [状態] - 作業用ディレクトリに、内容のあるファイル a.txt を作成する。
    }
    // [サブ手順終了]

    // [サブ手順 名前=pathDiskSpaceTest.TearDown]
    void TearDown() override
    {
        std::error_code ec;

        (void)std::filesystem::remove_all(work_dir_, ec);
        // [状態] - 作業用ディレクトリを、中のファイルを含めて削除する。
    }
    // [サブ手順終了]

    // [サブ手順 名前=pathDiskSpaceTest.expect_untouched]
    static void expect_untouched(const cplat_disk_space &space)
    {
        EXPECT_EQ(kUntouched.total_size, space.total_size); // [確認_異常系] - total_size が変更されていないこと。
        EXPECT_EQ(kUntouched.free_size, space.free_size);   // [確認_異常系] - free_size が変更されていないこと。
        // [確認_異常系] - available_size が変更されていないこと。
        EXPECT_EQ(kUntouched.available_size, space.available_size);
    }
    // [サブ手順終了]

    std::string work_dir_;
};

// 引数が不正な場合に CPLAT_ERR_INVALID_ARGUMENT を返し、space_out を変更しないことの確認
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, invalid_arguments_return_invalid_argument)
{
    // Arrange
    cplat_disk_space space = kUntouched; // [状態] - space を、判別できる値で初期化する。
    cplat_error null_path_detail;
    cplat_error empty_path_detail;
    cplat_error null_space_detail;

    // Pre-Assert

    // Act
    // [手順] - path に nullptr を渡して cplat_path_get_disk_space() を呼び出す。
    const int null_path_ret = cplat_path_get_disk_space(nullptr, &space, &null_path_detail);
    // [手順] - path に空文字列を渡して cplat_path_get_disk_space() を呼び出す。
    const int empty_path_ret = cplat_path_get_disk_space("", &space, &empty_path_detail);
    // [手順] - space_out に nullptr を渡して cplat_path_get_disk_space() を呼び出す。
    const int null_space_ret = cplat_path_get_disk_space(work_dir_.c_str(), nullptr, &null_space_detail);

    // Assert
    // [確認_異常系] - path が nullptr の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_path_ret);
    // [確認_異常系] - path が空文字列の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_path_ret);
    // [確認_異常系] - space_out が nullptr の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_space_ret);
    // [確認_異常系] - path が nullptr の場合の詳細が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&null_path_detail));
    // [確認_異常系] - path が空文字列の場合の詳細が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&empty_path_detail));
    // [確認_異常系] - space_out が nullptr の場合の詳細が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&null_space_detail));
    expect_untouched(space); // [サブ手順参照 名前=pathDiskSpaceTest.expect_untouched]
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

// 既存のディレクトリとファイルの両方で、実際のディスクの容量を取得できることの確認
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, existing_directory_and_file_return_disk_space)
{
    // Arrange
    const std::string file_path = work_dir_ + "/a.txt";
    cplat_disk_space directory_space = {};
    cplat_disk_space file_space = {};
    cplat_error detail;

    // Pre-Assert

    // Act
    // [手順] - 作業用ディレクトリを指定して cplat_path_get_disk_space() を呼び出す。
    const int directory_ret = cplat_path_get_disk_space(work_dir_.c_str(), &directory_space, &detail);
    // [手順] - ファイル a.txt を指定し、detail_out に nullptr を渡して呼び出す。
    const int file_ret = cplat_path_get_disk_space(file_path.c_str(), &file_space, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, directory_ret);        // [確認_正常系] - ディレクトリの場合の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, file_ret);             // [確認_正常系] - ファイルの場合の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, cplat_error_is_set(&detail)); // [確認_正常系] - 成功した場合の詳細が空であること。
    EXPECT_LT(0U, directory_space.total_size); // [確認_正常系] - 全体の容量が 0 より大きいこと。
    // [確認_正常系] - 空き容量が、全体の容量以下であること。
    EXPECT_GE(directory_space.total_size, directory_space.free_size);
    // [確認_正常系] - 使える空き容量が、空き容量以下であること。
    EXPECT_GE(directory_space.free_size, directory_space.available_size);
    // [確認_正常系] - ファイルの場合の全体の容量が、置き場所のディレクトリの場合と同じであること。
    EXPECT_EQ(directory_space.total_size, file_space.total_size);
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

// 存在しないパスで CPLAT_ERR_NOT_FOUND を返し、space_out を変更しないことの確認
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, missing_path_returns_not_found)
{
    // Arrange
    const std::string missing_path = work_dir_ + "/missing";
    const std::string below_file_path = work_dir_ + "/a.txt/child";
    cplat_disk_space space = kUntouched; // [状態] - space を、判別できる値で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    // [手順] - 存在しない missing を指定して呼び出す。
    const int missing_ret = cplat_path_get_disk_space(missing_path.c_str(), &space, &detail);
    // [手順] - ファイル a.txt の下の a.txt/child を指定して呼び出す。
    const int below_file_ret = cplat_path_get_disk_space(below_file_path.c_str(), &space, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, missing_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_NE(0, cplat_error_is_set(&detail));   // [確認_異常系] - 詳細に OS のエラーが記録されていること。
    // [確認_異常系] - 途中の要素がファイルの場合も、戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, below_file_ret);
    expect_untouched(space); // [サブ手順参照 名前=pathDiskSpaceTest.expect_untouched]
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

#if defined(PLATFORM_LINUX)

// ブロック数に f_frsize を掛けて、3 つの値を別々に求めることの確認 (Linux)
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, statvfs_counts_are_multiplied_by_fragment_size)
{
    // Arrange
    NiceMock<Mock_sys_statvfs> mock_sys_statvfs;
    struct statvfs status = {};
    cplat_disk_space space = {};

    status.f_bsize = 65536U;       // [状態] - f_bsize を、f_frsize と異なる 65536 にする。
    status.f_frsize = 4096U;       // [状態] - f_frsize を 4096 にする。
    status.f_blocks = 5000000000U; // [状態] - f_blocks を、32 ビットを超える 5000000000 にする。
    status.f_bfree = 300U;         // [状態] - f_bfree を 300 にする。
    status.f_bavail = 200U;        // [状態] - f_bavail を 200 にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - statvfs() が "disk" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - statvfs() から、用意した値を設定して 0 を返す。
    EXPECT_CALL(mock_sys_statvfs, statvfs(_, _, _, StrEq("disk"), _))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(0)));

    // Act
    // [手順] - "disk" を指定して cplat_path_get_disk_space() を呼び出す。
    const int actual_ret = cplat_path_get_disk_space("disk", &space, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - total_size が f_blocks と f_frsize の積であること。
    EXPECT_EQ(UINT64_C(20480000000000), space.total_size);
    // [確認_正常系] - free_size が f_bfree と f_frsize の積であること。
    EXPECT_EQ(UINT64_C(1228800), space.free_size);
    // [確認_正常系] - available_size が f_bavail と f_frsize の積であること。
    EXPECT_EQ(UINT64_C(819200), space.available_size);
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

// 積が 64 ビットに収まらない場合だけ UINT64_MAX にすることの確認 (Linux)
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, overflowed_size_is_saturated)
{
    // Arrange
    NiceMock<Mock_sys_statvfs> mock_sys_statvfs;
    struct statvfs status = {};
    cplat_disk_space space = {};

    status.f_frsize = 4096U;                   // [状態] - f_frsize を 4096 にする。
    status.f_blocks = UINT64_MAX / 4096U + 1U; // [状態] - f_blocks を、積が収まらない最小の値にする。
    status.f_bfree = UINT64_MAX / 4096U;       // [状態] - f_bfree を、積が収まる最大の値にする。
    status.f_bavail = 0U;                      // [状態] - f_bavail を 0 にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - statvfs() が 1 回呼び出されること。
    // [Pre-Assert手順] - statvfs() から、用意した値を設定して 0 を返す。
    EXPECT_CALL(mock_sys_statvfs, statvfs(_, _, _, _, _)).WillOnce(DoAll(SetArgPointee<4>(status), Return(0)));

    // Act
    // [手順] - "disk" を指定して cplat_path_get_disk_space() を呼び出す。
    const int actual_ret = cplat_path_get_disk_space("disk", &space, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);         // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(UINT64_MAX, space.total_size); // [確認_正常系] - total_size が UINT64_MAX であること。
    // [確認_正常系] - 収まる最大の free_size が、丸めずに求められること。
    EXPECT_EQ(UINT64_MAX - 4095U, space.free_size);
    EXPECT_EQ(0U, space.available_size); // [確認_正常系] - available_size が 0 であること。
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

// 大きさの単位が 0 の場合に、0 で割らずに 0 を返すことの確認 (Linux)
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, zero_fragment_size_returns_zero)
{
    // Arrange
    NiceMock<Mock_sys_statvfs> mock_sys_statvfs;
    struct statvfs status = {}; // [状態] - f_frsize を 0 にする。
    cplat_disk_space space = kUntouched;

    status.f_blocks = 10U; // [状態] - f_blocks を 10 にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - statvfs() が 1 回呼び出されること。
    // [Pre-Assert手順] - statvfs() から、用意した値を設定して 0 を返す。
    EXPECT_CALL(mock_sys_statvfs, statvfs(_, _, _, _, _)).WillOnce(DoAll(SetArgPointee<4>(status), Return(0)));

    // Act
    // [手順] - "disk" を指定して cplat_path_get_disk_space() を呼び出す。
    const int actual_ret = cplat_path_get_disk_space("disk", &space, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0U, space.total_size); // [確認_正常系] - total_size が 0 であること。
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

// statvfs() の失敗を結果コードと詳細で返し、space_out を変更しないことの確認 (Linux)
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, statvfs_failure_is_reported)
{
    // Arrange
    NiceMock<Mock_sys_statvfs> mock_sys_statvfs;
    cplat_disk_space space = kUntouched; // [状態] - space を、判別できる値で初期化する。
    cplat_error denied_detail;
    cplat_error io_detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - statvfs() が 2 回呼び出されること。
    // [Pre-Assert手順] - statvfs() から 1 回目は errno に EACCES、2 回目は errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_sys_statvfs, statvfs(_, _, _, _, _))
        .WillOnce(DoAll(testing::Assign(&errno, EACCES), Return(-1)))
        .WillOnce(DoAll(testing::Assign(&errno, EIO), Return(-1)));

    // Act
    // [手順] - statvfs() が EACCES で失敗する状態で呼び出す。
    const int denied_ret = cplat_path_get_disk_space("disk", &space, &denied_detail);
    // [手順] - statvfs() が EIO で失敗する状態で呼び出す。
    const int io_ret = cplat_path_get_disk_space("disk", &space, &io_detail);

    // Assert
    // [確認_異常系] - EACCES の場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, denied_ret);
    EXPECT_EQ(EACCES, cplat_error_get_errno(&denied_detail)); // [確認_異常系] - 詳細の errno が EACCES であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, io_ret); // [確認_異常系] - EIO の場合の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(EIO, cplat_error_get_errno(&io_detail)); // [確認_異常系] - 詳細の errno が EIO であること。
    expect_untouched(space);                           // [サブ手順参照 名前=pathDiskSpaceTest.expect_untouched]
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

#elif defined(PLATFORM_WINDOWS)

/** 指定したパスと、GetDiskFreeSpaceExW() に渡すディレクトリの組です。 */
struct windows_directory_case
{
    const char *name;                  /* テストの名前 */
    const char *path;                  /* cplat_path_get_disk_space() に指定するパス */
    DWORD attributes;                  /* GetFileAttributesExW() が返す属性 */
    const wchar_t *expected_directory; /* GetDiskFreeSpaceExW() に渡すディレクトリ */
};

void PrintTo(const windows_directory_case &, std::ostream *);
void PrintTo(const windows_directory_case &param, std::ostream *os)
{
    *os << "name: \"" << param.name << "\", path: \"" << param.path << "\", attributes: " << param.attributes
        << ", expected_directory: " << testing::PrintToString(std::wstring(param.expected_directory));
}

class pathDiskSpaceWindowsDirectoryTest : public testing::TestWithParam<windows_directory_case>
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
};

// パスの種類ごとに、OS の関数が受け付けるディレクトリへ直して照会することの確認 (Windows)
TEST_P(pathDiskSpaceWindowsDirectoryTest, directory_accepted_by_os_is_queried)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    const windows_directory_case &param = GetParam(); // [状態] - パス、属性、期待するディレクトリの組を 1 つ選ぶ。
    cplat_disk_space space = {};
    std::wstring queried_directory;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetFileAttributesExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetFileAttributesExW() から、選んだ組の属性を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetFileAttributesExW(_, _, _, _, GetFileExInfoStandard, _))
        .WillOnce(Invoke(
            [&param](const char *, const int, const char *, LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID information)
            {
                static_cast<WIN32_FILE_ATTRIBUTE_DATA *>(information)->dwFileAttributes = param.attributes;
                return TRUE;
            }));
    // [Pre-Assert確認_正常系] - GetDiskFreeSpaceExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetDiskFreeSpaceExW() から、使える空きに 1、全体に 3、空きに 2 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetDiskFreeSpaceExW(_, _, _, _, _, _, _))
        .WillOnce(Invoke(
            [&queried_directory](const char *, const int, const char *, LPCWSTR directory, PULARGE_INTEGER available,
                                 PULARGE_INTEGER total, PULARGE_INTEGER total_free)
            {
                queried_directory = directory;
                available->QuadPart = 1U;
                total->QuadPart = 3U;
                total_free->QuadPart = 2U;
                return TRUE;
            }));

    // Act
    // [手順] - 選んだ組のパスを指定して cplat_path_get_disk_space() を呼び出す。
    const int actual_ret = cplat_path_get_disk_space(param.path, &space, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - 照会したディレクトリが、選んだ組の期待するディレクトリであること。
    EXPECT_EQ(std::wstring(param.expected_directory), queried_directory);
    EXPECT_EQ(3U, space.total_size);     // [確認_正常系] - total_size が全体の容量であること。
    EXPECT_EQ(2U, space.free_size);      // [確認_正常系] - free_size が空き容量であること。
    EXPECT_EQ(1U, space.available_size); // [確認_正常系] - available_size が使える空き容量であること。
}

INSTANTIATE_TEST_SUITE_P(
    AllPathForms, pathDiskSpaceWindowsDirectoryTest,
    testing::Values(
        windows_directory_case{"ShareRoot", R"(\\server\share)", FILE_ATTRIBUTE_DIRECTORY, LR"(\\server\share\)"},
        windows_directory_case{"ShareRootWithSeparator", R"(\\server\share\)", FILE_ATTRIBUTE_DIRECTORY,
                               LR"(\\server\share\)"},
        windows_directory_case{"FileInShare", R"(\\server\share\a.txt)", FILE_ATTRIBUTE_NORMAL, LR"(\\server\share\)"},
        windows_directory_case{"DriveDirectory", R"(C:\work)", FILE_ATTRIBUTE_DIRECTORY, LR"(C:\work)"},
        windows_directory_case{"FileInDriveDirectory", R"(C:\work\a.txt)", FILE_ATTRIBUTE_NORMAL, LR"(C:\work\)"},
        windows_directory_case{"FileWithSlash", "work/a.txt", FILE_ATTRIBUTE_NORMAL, L"work/"},
        windows_directory_case{"DriveCurrentDirectory", "C:", FILE_ATTRIBUTE_DIRECTORY, L"C:"},
        windows_directory_case{"DriveRelativeFile", "C:a.txt", FILE_ATTRIBUTE_NORMAL, L"C:."},
        windows_directory_case{"RelativeFile", "a.txt", FILE_ATTRIBUTE_NORMAL, L"."}),
    [](const testing::TestParamInfo<windows_directory_case> &param_info) { return param_info.param.name; });

/** 存在しない場所を表す OS のエラーです。 */
struct windows_missing_location_case
{
    const char *name; /* テストの名前 */
    const char *path; /* cplat_path_get_disk_space() に指定するパス */
    DWORD error_code; /* GetFileAttributesExW() の失敗の後に GetLastError() が返す値 */
};

void PrintTo(const windows_missing_location_case &, std::ostream *);
void PrintTo(const windows_missing_location_case &param, std::ostream *os)
{
    *os << "name: \"" << param.name << "\", path: \"" << param.path << "\", error_code: " << param.error_code;
}

class pathDiskSpaceWindowsMissingLocationTest : public pathDiskSpaceTest,
                                                public testing::WithParamInterface<windows_missing_location_case>
{
};

// ドライブや共有フォルダーがない場合も CPLAT_ERR_NOT_FOUND を返し、space_out を変更しないことの確認 (Windows)
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp 回数=PARAM]
TEST_P(pathDiskSpaceWindowsMissingLocationTest, missing_location_returns_not_found)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    const windows_missing_location_case &param = GetParam(); // [状態] - パスと OS のエラーの組を 1 つ選ぶ。
    cplat_disk_space space = kUntouched;                     // [状態] - space を、判別できる値で初期化する。
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - GetFileAttributesExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetFileAttributesExW() から、選んだ組のエラーを設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileAttributesExW(_, _, _, _, _, _))
        .WillOnce(Invoke(
            [&param](const char *, const int, const char *, LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID)
            {
                SetLastError(param.error_code);
                return FALSE;
            }));
    // [Pre-Assert確認_異常系 回数=PARAM] - GetDiskFreeSpaceExW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, GetDiskFreeSpaceExW(_, _, _, _, _, _, _)).Times(0);

    // Act
    // [手順] - 選んだ組のパスを指定して cplat_path_get_disk_space() を呼び出す。
    const int actual_ret = cplat_path_get_disk_space(param.path, &space, &detail);

    // Assert
    // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
    // [確認_異常系 回数=PARAM] - 詳細が、選んだ組のエラーであること。
    EXPECT_EQ(static_cast<unsigned long>(param.error_code), cplat_error_get_windows_error(&detail));
    expect_untouched(space); // [サブ手順参照 名前=pathDiskSpaceTest.expect_untouched 回数=PARAM]
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown 回数=PARAM]

INSTANTIATE_TEST_SUITE_P(
    , pathDiskSpaceWindowsMissingLocationTest,
    testing::Values(windows_missing_location_case{"Drive", "Q:/work", ERROR_INVALID_DRIVE},
                    windows_missing_location_case{"ShareServer", "//server/share", ERROR_BAD_NETPATH},
                    windows_missing_location_case{"ShareName", "//server/share", ERROR_BAD_NET_NAME}),
    [](const testing::TestParamInfo<windows_missing_location_case> &param_info)
    { return std::string(param_info.param.name); });

// OS の関数の失敗を結果コードと詳細で返し、space_out を変更しないことの確認 (Windows)
// [サブ手順参照 名前=pathDiskSpaceTest.SetUp]
TEST_F(pathDiskSpaceTest, windows_failures_are_reported)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_disk_space space = kUntouched; // [状態] - space を、判別できる値で初期化する。
    cplat_error attributes_detail;
    cplat_error query_detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetFileAttributesExW() が 2 回呼び出されること。
    // [Pre-Assert手順] - GetFileAttributesExW() から 1 回目は ERROR_ACCESS_DENIED で FALSE を返し、2 回目は実際の処理へ委譲する。
    EXPECT_CALL(mock_windows, GetFileAttributesExW(_, _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, LPCWSTR, GET_FILEEX_INFO_LEVELS, LPVOID)
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return FALSE;
            }))
        .WillOnce(DoDefault());
    // [Pre-Assert確認_異常系] - GetDiskFreeSpaceExW() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - GetDiskFreeSpaceExW() から、ERROR_NOT_READY を設定して FALSE を返す。
    EXPECT_CALL(mock_windows, GetDiskFreeSpaceExW(_, _, _, _, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, LPCWSTR, PULARGE_INTEGER, PULARGE_INTEGER, PULARGE_INTEGER)
            {
                SetLastError(ERROR_NOT_READY);
                return FALSE;
            }));

    // Act
    // [手順] - 属性の取得が失敗する状態で cplat_path_get_disk_space() を呼び出す。
    const int attributes_ret = cplat_path_get_disk_space(work_dir_.c_str(), &space, &attributes_detail);
    // [手順] - 空き容量の取得が失敗する状態で cplat_path_get_disk_space() を呼び出す。
    const int query_ret = cplat_path_get_disk_space(work_dir_.c_str(), &space, &query_detail);

    // Assert
    // [確認_異常系] - 属性の取得が失敗した場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, attributes_ret);
    // [確認_異常系] - 属性の取得が失敗した場合の詳細が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), cplat_error_get_windows_error(&attributes_detail));
    // [確認_異常系] - 空き容量の取得が失敗した場合の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, query_ret);
    // [確認_異常系] - 空き容量の取得が失敗した場合の詳細が ERROR_NOT_READY であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NOT_READY), cplat_error_get_windows_error(&query_detail));
    expect_untouched(space); // [サブ手順参照 名前=pathDiskSpaceTest.expect_untouched]
}
// [サブ手順参照 名前=pathDiskSpaceTest.TearDown]

#endif /* PLATFORM_ */
