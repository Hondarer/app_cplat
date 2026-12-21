#include <cplat/base/platform.h>

#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/crt/path.h>

#if defined(PLATFORM_LINUX)
    #include <sys/mock_stat.h>
    #include <sys/stat.h>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/crt/native_path.h>
    #include <mock_windows.h>

    #include <cstdint>
    #include <cwchar>
#endif /* PLATFORM_ */

#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>

using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::StrEq;

namespace
{
// file_id.c は fileIdTest だけが TEST_SRCS に指定するため、
// 両 OS で volume と index の 16 バイトを比較する補助手順をここに持つ。
int compare_file_id_for_test(const cplat_file_id *left, const cplat_file_id *right)
{
    if (left == nullptr || right == nullptr)
    {
        return 0;
    }
    if (left->volume != right->volume)
    {
        return 0;
    }
    if (std::memcmp(left->index, right->index, sizeof(left->index)) != 0)
    {
        return 0;
    }
    return 1;
}

#if defined(PLATFORM_WINDOWS)
int query_file_id_from_handle_for_test(HANDLE handle, cplat_file_id *id_out, cplat_error *detail_out)
{
    FILE_ID_INFO file_id_info;

    if (GetFileInformationByHandleEx(handle, FileIdInfo, &file_id_info, static_cast<DWORD>(sizeof(file_id_info))))
    {
        id_out->volume = file_id_info.VolumeSerialNumber;
        std::memcpy(id_out->index, file_id_info.FileId.Identifier, sizeof(id_out->index));
        cplat_error_clear(detail_out);
        return CPLAT_OK;
    }

    const DWORD error_code = GetLastError();
    if (error_code == ERROR_NOT_SUPPORTED || error_code == ERROR_INVALID_PARAMETER)
    {
        BY_HANDLE_FILE_INFORMATION info;
        if (GetFileInformationByHandle(handle, &info))
        {
            const uint64_t index_value =
                (static_cast<uint64_t>(info.nFileIndexHigh) << 32) | static_cast<uint64_t>(info.nFileIndexLow);
            id_out->volume = static_cast<uint64_t>(info.dwVolumeSerialNumber);
            std::memcpy(&id_out->index[0], &index_value, sizeof(index_value));
            std::memset(&id_out->index[sizeof(index_value)], 0, sizeof(id_out->index) - sizeof(index_value));
            cplat_error_clear(detail_out);
            return CPLAT_OK;
        }
        cplat_error_capture_windows_error(detail_out, static_cast<unsigned long>(GetLastError()));
        return CPLAT_ERR_UNKNOWN;
    }

    cplat_error_capture_windows_error(detail_out, static_cast<unsigned long>(error_code));
    if (error_code == ERROR_ACCESS_DENIED)
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }
    return CPLAT_ERR_UNKNOWN;
}

const HANDLE kFakeHandle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1234));
const size_t kExtendedThreshold = CPLAT_INTERNAL_NATIVE_PATH_EXTENDED_THRESHOLD;

std::string make_drive_path_utf8(size_t total_len)
{
    return "C:\\" + std::string(total_len - 3U, 'a');
}

std::wstring make_drive_path_w(size_t total_len)
{
    return L"C:\\" + std::wstring(total_len - 3U, L'a');
}

std::string make_unc_path_utf8(size_t total_len)
{
    const std::string head = "\\\\server\\share\\";
    return head + std::string(total_len - head.size(), 'u');
}

std::wstring make_unc_path_w(size_t total_len)
{
    const std::wstring head = L"\\\\server\\share\\";
    return head + std::wstring(total_len - head.size(), L'u');
}

// GetFullPathNameW の差し替え。渡された絶対パスを Win32 の契約どおりにそのまま返す。
DWORD echo_get_full_path_name(const char *, const int, const char *, LPCWSTR file_name, DWORD buffer_capacity,
                              LPWSTR buffer, LPWSTR *)
{
    const DWORD needed = static_cast<DWORD>(std::wcslen(file_name) + 1U);

    if (buffer == nullptr || buffer_capacity < needed)
    {
        return needed;
    }

    std::memcpy(buffer, file_name, static_cast<size_t>(needed) * sizeof(wchar_t));
    return needed - 1U;
}

// [サブ手順 名前=pathIdentityTest.setup_native_path_mocks]
void setup_native_path_mocks(Mock_cplat &mock_cplat, Mock_windows &mock_windows)
{
    // [状態] - GetFullPathNameW() が入力の絶対パスをそのまま返すように既定動作を設定する。
    ON_CALL(mock_windows, GetFullPathNameW(_, _, _, _, _, _, _)).WillByDefault(Invoke(echo_get_full_path_name));
    // [状態] - CloseHandle() が偽のハンドルに対して TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle)).WillByDefault(testing::Return(TRUE));
    // [状態] - cplat_internal_file_id_from_handle() が既知の識別子を設定して CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .WillByDefault(
            [](HANDLE, cplat_file_id *id_out, cplat_error *)
            {
                id_out->volume = 11U;
                std::memset(id_out->index, 0, sizeof(id_out->index));
                id_out->index[0] = 22U;
                return CPLAT_OK;
            });
}
// [サブ手順終了]
#endif /* PLATFORM_WINDOWS */
} // namespace

class pathIdentityTest : public testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;

    // [サブ手順 名前=pathIdentityTest.SetUp]
    void SetUp() override
    {
        std::error_code ec;

        // [状態] - cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。
        ON_CALL(mock_cplat_, cplat_internal_file_id_equals(_, _))
            .WillByDefault(Invoke(compare_file_id_for_test));
#if defined(PLATFORM_WINDOWS)
        // [状態] - Windows では cplat_internal_file_id_from_handle() の既定動作に実ハンドル照会の補助手順を設定する。
        ON_CALL(mock_cplat_, cplat_internal_file_id_from_handle(_, _, _))
            .WillByDefault(Invoke(query_file_id_from_handle_for_test));
#endif /* PLATFORM_WINDOWS */

        work_dir_ =
            std::string("pathIdentityTest_work_") + testing::UnitTest::GetInstance()->current_test_info()->name();
        (void)std::filesystem::remove_all(work_dir_, ec);
        // [状態確認] - カレント ディレクトリに、テストごとの作業用ディレクトリを作成できること。
        ASSERT_TRUE(std::filesystem::create_directory(work_dir_, ec));
        write_file(path("a.txt"));
        // [状態] - 作業用ディレクトリに、内容のあるファイル a.txt を作成する。
        write_file(path("b.txt"));
        // [状態] - 作業用ディレクトリに、内容のあるファイル b.txt を作成する。
        // [状態確認] - 作業用ディレクトリに、ディレクトリ dir を作成できること。
        ASSERT_TRUE(std::filesystem::create_directory(path("dir"), ec));
    }
    // [サブ手順終了]

    // [サブ手順 名前=pathIdentityTest.TearDown]
    void TearDown() override
    {
        std::error_code ec;

        (void)std::filesystem::remove_all(work_dir_, ec);
        // [状態] - 作業用ディレクトリを、中のファイルとリンクを含めて削除する。
    }
    // [サブ手順終了]

    // 作業用ディレクトリの中のパス (カレント ディレクトリからの相対パス) を返す。
    std::string path(const char *name) const
    {
        return work_dir_ + "/" + name;
    }

    // 内容のあるファイルを作成する。
    static void write_file(const std::string &file_path)
    {
        std::ofstream stream(file_path, std::ios::binary);
        stream << "data";
    }

    std::string work_dir_;
};

// lhs が NULL の場合に CPLAT_ERR_INVALID_ARGUMENT を返し、same_out を変更しないことの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, null_lhs_returns_invalid_argument)
{
    // Arrange
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc =
        cplat_path_is_same_file(nullptr, path("a.txt").c_str(), &same,
                                &detail); // [手順] - lhs に nullptr を渡して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EINVAL であること。
    EXPECT_EQ(-1, same);                               // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// rhs が NULL の場合に CPLAT_ERR_INVALID_ARGUMENT を返し、same_out を変更しないことの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, null_rhs_returns_invalid_argument)
{
    // Arrange
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc =
        cplat_path_is_same_file(path("a.txt").c_str(), nullptr, &same,
                                &detail); // [手順] - rhs に nullptr を渡して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EINVAL であること。
    EXPECT_EQ(-1, same);                               // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// same_out が NULL の場合に CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, null_same_out_returns_invalid_argument)
{
    // Arrange
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("a.txt").c_str(), nullptr,
        &detail); // [手順] - same_out に nullptr を渡して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EINVAL であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 空文字のパスの場合に CPLAT_ERR_INVALID_ARGUMENT を返し、same_out を変更しないことの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, empty_path_returns_invalid_argument)
{
    // Arrange
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc =
        cplat_path_is_same_file(path("a.txt").c_str(), "", &same,
                                &detail); // [手順] - rhs に空文字を渡して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EINVAL であること。
    EXPECT_EQ(-1, same);                               // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 同じパスを比べた場合に同じ実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, same_path_is_same_file)
{
    // Arrange
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("a.txt").c_str(), &same,
        &detail); // [手順] - 同じパスの a.txt を 2 つ指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                   // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);                        // [確認_正常系] - same が 1 (同じ実体) であること。
    EXPECT_EQ(0, cplat_error_is_set(&detail)); // [確認_正常系] - detail が空の値であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 相対パスと絶対パスが同じファイルを指す場合に同じ実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, relative_and_absolute_paths_are_same_file)
{
    // Arrange
    char absolute[PLATFORM_PATH_UTF8_SIZE];
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;
    // [状態確認] - a.txt の絶対パスを取得できること。
    ASSERT_EQ(CPLAT_OK, cplat_path_get_full(absolute, sizeof(absolute), nullptr, path("a.txt").c_str()));

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), absolute, &same,
        &detail); // [手順] - a.txt の相対パスと絶対パスを指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 異なるファイルを比べた場合に異なる実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, different_files_are_not_same_file)
{
    // Arrange
    int same = 1; // [状態] - same を 1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("b.txt").c_str(), &same,
        &detail); // [手順] - 異なるファイル a.txt と b.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, same);      // [確認_正常系] - same が 0 (異なる実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// ハード リンクとリンク元を比べた場合に同じ実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, hard_link_is_same_file)
{
    // Arrange
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;
    std::error_code ec;
    std::filesystem::create_hard_link(path("a.txt"), path("hard.txt"), ec);
    // [状態確認] - a.txt のハード リンク hard.txt を作成できること (Windows は CreateHardLinkW による)。
    ASSERT_FALSE(ec);

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("hard.txt").c_str(), &same,
        &detail); // [手順] - a.txt とハード リンク hard.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// lhs が存在しない場合に CPLAT_OK を返し、異なる実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, missing_lhs_is_not_same_file)
{
    // Arrange
    int same = 1; // [状態] - same を 1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("missing.txt").c_str(), path("a.txt").c_str(), &same,
        &detail); // [手順] - lhs に存在しない missing.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                   // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, same);                        // [確認_正常系] - same が 0 (異なる実体) であること。
    EXPECT_EQ(0, cplat_error_is_set(&detail)); // [確認_正常系] - detail が空の値であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// rhs が存在しない場合に CPLAT_OK を返し、異なる実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, missing_rhs_is_not_same_file)
{
    // Arrange
    int same = 1; // [状態] - same を 1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("missing.txt").c_str(), &same,
        &detail); // [手順] - rhs に存在しない missing.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                   // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, same);                        // [確認_正常系] - same が 0 (異なる実体) であること。
    EXPECT_EQ(0, cplat_error_is_set(&detail)); // [確認_正常系] - detail が空の値であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 両方が存在しない場合に CPLAT_OK を返し、異なる実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, both_missing_are_not_same_file)
{
    // Arrange
    int same = 1; // [状態] - same を 1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("missing.txt").c_str(), path("missing.txt").c_str(), &same,
        &detail); // [手順] - 両方に存在しない同じパス missing.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, same);      // [確認_正常系] - same が 0 (異なる実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 同じディレクトリを別の表記で比べた場合に同じ実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, same_directory_is_same_file)
{
    // Arrange
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("dir").c_str(), (path("dir") + "/../dir").c_str(), &same,
        &detail); // [手順] - ディレクトリ dir と dir/../dir を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// ディレクトリとファイルを比べた場合に異なる実体と判定することの確認
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, directory_and_file_are_not_same_file)
{
    // Arrange
    int same = 1; // [状態] - same を 1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("dir").c_str(), path("a.txt").c_str(), &same,
        &detail); // [手順] - ディレクトリ dir とファイル a.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, same);      // [確認_正常系] - same が 0 (異なる実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

#if defined(PLATFORM_LINUX)

// シンボリック リンクとリンク先を比べた場合に同じ実体と判定することの確認 (Linux)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, symbolic_link_is_same_file)
{
    // Arrange
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;
    // [状態確認] - a.txt を指すシンボリック リンク sym.txt を作成できること。
    ASSERT_EQ(0, ::symlink("a.txt", path("sym.txt").c_str()));

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("sym.txt").c_str(), &same,
        &detail); // [手順] - a.txt とシンボリック リンク sym.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 途中の要素がディレクトリでないパス (ENOTDIR) を、存在しないパスとして扱うことの確認 (Linux)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, not_directory_component_is_not_same_file)
{
    // Arrange
    int same = 1; // [状態] - same を 1 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        (path("a.txt") + "/child").c_str(), path("a.txt").c_str(), &same,
        &detail); // [手順] - ファイル a.txt の下の a.txt/child と a.txt を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, same);      // [確認_正常系] - same が 0 (異なる実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// stat() が EACCES で失敗した場合に CPLAT_ERR_PERMISSION_DENIED を返すことの確認 (Linux)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, stat_permission_denied_returns_permission_denied)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - stat() が "denied.txt" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - stat() から、errno に EACCES を設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, stat(_, _, _, StrEq("denied.txt"), _))
        .WillOnce(
            [](const char *, int, const char *, const char *, struct stat *)
            {
                errno = EACCES;
                return -1;
            });

    // Act
    const int rc = cplat_path_is_same_file(
        "denied.txt", path("a.txt").c_str(), &same,
        &detail); // [手順] - stat() が EACCES で失敗するパスを lhs に指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(EACCES, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EACCES であること。
    EXPECT_EQ(-1, same);                               // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// stat() が ENAMETOOLONG で失敗した場合に CPLAT_ERR_BUFFER_TOO_SMALL を返すことの確認 (Linux)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, stat_name_too_long_returns_buffer_too_small)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    EXPECT_CALL(mock_sys_stat, stat(_, _, _, testing::Not(StrEq("long.txt")), _))
        .Times(
            testing::
                AnyNumber()); // [Pre-Assert確認_正常系] - lhs の stat() が任意の回数呼び出されること。(lhs の実ファイルの照会は実 stat() へ委譲する)
    // [Pre-Assert確認_異常系] - stat() が "long.txt" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - stat() から、errno に ENAMETOOLONG を設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, stat(_, _, _, StrEq("long.txt"), _))
        .WillOnce(
            [](const char *, int, const char *, const char *, struct stat *)
            {
                errno = ENAMETOOLONG;
                return -1;
            });

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), "long.txt", &same,
        &detail); // [手順] - stat() が ENAMETOOLONG で失敗するパスを rhs に指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    // [確認_異常系] - detail の errno が ENAMETOOLONG であること。
    EXPECT_EQ(ENAMETOOLONG, cplat_error_get_errno(&detail));
    EXPECT_EQ(-1, same); // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// stat() がそのほかの errno で失敗した場合に CPLAT_ERR_UNKNOWN を返し、errno を詳細に残すことの確認 (Linux)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, stat_other_failure_returns_unknown)
{
    // Arrange
    NiceMock<Mock_sys_stat> mock_sys_stat;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    EXPECT_CALL(mock_sys_stat, stat(_, _, _, testing::Not(StrEq("broken.txt")), _))
        .Times(
            testing::
                AnyNumber()); // [Pre-Assert確認_正常系] - lhs の stat() が任意の回数呼び出されること。(lhs の実ファイルの照会は実 stat() へ委譲する)
    // [Pre-Assert確認_異常系] - stat() が "broken.txt" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - stat() から、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_sys_stat, stat(_, _, _, StrEq("broken.txt"), _))
        .WillOnce(
            [](const char *, int, const char *, const char *, struct stat *)
            {
                errno = EIO;
                return -1;
            });

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), "broken.txt", &same,
        &detail); // [手順] - stat() が EIO で失敗するパスを rhs に指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);               // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EIO であること。
    EXPECT_EQ(-1, same);                            // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

#elif defined(PLATFORM_WINDOWS)

// 大文字と小文字だけが違うパスを比べた場合に同じ実体と判定することの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, case_only_difference_is_same_file)
{
    // Arrange
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;

    // Pre-Assert

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("A.TXT").c_str(), &same,
        &detail); // [手順] - a.txt と、大文字と小文字だけが違う A.TXT を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// CreateFileW() を、アクセス権 0、すべての共有、OPEN_EXISTING、FILE_FLAG_BACKUP_SEMANTICS で呼び出すことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, opens_with_attribute_query_access_and_all_share_modes)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, 0U, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .Times(
            2); // [Pre-Assert確認_正常系] - CreateFileW() がアクセス権 0、すべての共有、OPEN_EXISTING、FILE_FLAG_BACKUP_SEMANTICS を指定して 2 回呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_internal_file_id_from_handle(_, _, _))
        .Times(
            2); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 2 回呼び出されること。(OS 照会の引数と回数は fileIdTest で確認する)

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("a.txt").c_str(), &same,
        &detail); // [手順] - 同じパスの a.txt を 2 つ指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// 不正な UTF-8 のパスの場合に CPLAT_ERR_INVALID_ENCODING を返し、ファイルを開かないことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, invalid_utf8_returns_invalid_encoding)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateFileW() が呼び出されないこと。

    // Act
    const int rc = cplat_path_is_same_file(
        "\x80", path("a.txt").c_str(), &same,
        &detail); // [手順] - lhs に不正な UTF-8 の "\x80" を指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(EILSEQ, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EILSEQ であること。
    EXPECT_EQ(-1, same);                               // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// CreateFileW() が ERROR_ACCESS_DENIED で失敗した場合に CPLAT_ERR_PERMISSION_DENIED を返すことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, create_file_access_denied_returns_permission_denied)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateFileW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から、最終エラーに ERROR_ACCESS_DENIED を設定して INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, int, const char *, LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
            {
                SetLastError(ERROR_ACCESS_DENIED);
                return INVALID_HANDLE_VALUE;
            });

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("b.txt").c_str(), &same,
        &detail); // [手順] - CreateFileW() が ERROR_ACCESS_DENIED で失敗する状態で cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    // [確認_異常系] - detail の Win32 エラーが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ((unsigned long)ERROR_ACCESS_DENIED, cplat_error_get_windows_error(&detail));
    EXPECT_EQ(-1, same); // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// CreateFileW() がそのほかのエラーで失敗した場合に CPLAT_ERR_UNKNOWN を返し、エラーを詳細に残すことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, create_file_other_failure_returns_unknown)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateFileW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から、最終エラーに ERROR_SHARING_VIOLATION を設定して INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, int, const char *, LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
            {
                SetLastError(ERROR_SHARING_VIOLATION);
                return INVALID_HANDLE_VALUE;
            });

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("b.txt").c_str(), &same,
        &detail); // [手順] - CreateFileW() が ERROR_SHARING_VIOLATION で失敗する状態で cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    // [確認_異常系] - detail の Win32 エラーが ERROR_SHARING_VIOLATION であること。
    EXPECT_EQ((unsigned long)ERROR_SHARING_VIOLATION, cplat_error_get_windows_error(&detail));
    EXPECT_EQ(-1, same); // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// cplat_internal_file_id_from_handle() が CPLAT_ERR_PERMISSION_DENIED で失敗した場合にエラーを返し、ハンドルを閉じることの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, get_file_id_access_denied_returns_permission_denied)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_file_id_from_handle() が 1 回呼び出されること。
    // [Pre-Assert手順] - detail に ERROR_ACCESS_DENIED を記録して CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat_, cplat_internal_file_id_from_handle(_, _, _))
        .WillOnce(
            [](HANDLE, cplat_file_id *, cplat_error *detail_out)
            {
                cplat_error_capture_windows_error(detail_out, static_cast<unsigned long>(ERROR_ACCESS_DENIED));
                return CPLAT_ERR_PERMISSION_DENIED;
            });
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(1); // [Pre-Assert確認_異常系] - CloseHandle() が 1 回呼び出され、開いたハンドルを閉じること。

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("b.txt").c_str(), &same,
        &detail); // [手順] - 識別子の取得が ERROR_ACCESS_DENIED で失敗する状態で cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    // [確認_異常系] - detail の Win32 エラーが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ((unsigned long)ERROR_ACCESS_DENIED, cplat_error_get_windows_error(&detail));
    EXPECT_EQ(-1, same); // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// cplat_internal_file_id_from_handle() がそのほかのエラーで失敗した場合に CPLAT_ERR_UNKNOWN を返し、ハンドルを閉じることの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
TEST_F(pathIdentityTest, get_file_id_other_failure_returns_unknown)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = -1; // [状態] - same を -1 で初期化する。
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_file_id_from_handle() が 1 回呼び出されること。
    // [Pre-Assert手順] - detail に ERROR_GEN_FAILURE を記録して CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_internal_file_id_from_handle(_, _, _))
        .WillOnce(
            [](HANDLE, cplat_file_id *, cplat_error *detail_out)
            {
                cplat_error_capture_windows_error(detail_out, static_cast<unsigned long>(ERROR_GEN_FAILURE));
                return CPLAT_ERR_UNKNOWN;
            });
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(1); // [Pre-Assert確認_異常系] - CloseHandle() が 1 回呼び出され、開いたハンドルを閉じること。

    // Act
    const int rc = cplat_path_is_same_file(
        path("a.txt").c_str(), path("b.txt").c_str(), &same,
        &detail); // [手順] - 識別子の取得が ERROR_GEN_FAILURE で失敗する状態で cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc); // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    // [確認_異常系] - detail の Win32 エラーが ERROR_GEN_FAILURE であること。
    EXPECT_EQ((unsigned long)ERROR_GEN_FAILURE, cplat_error_get_windows_error(&detail));
    EXPECT_EQ(-1, same); // [確認_異常系] - same が -1 のまま変更されていないこと。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// しきい値未満のドライブの絶対パスを接頭辞なしで CreateFileW() へ渡すことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
// [サブ手順参照 名前=pathIdentityTest.setup_native_path_mocks]
TEST_F(pathIdentityTest, drive_path_below_threshold_has_no_extended_prefix)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;
    const size_t path_len = kExtendedThreshold - 1U;
    // [状態] - しきい値未満 (247 文字) のドライブ絶対パスを用意する。
    const std::string path = make_drive_path_utf8(path_len);
    const std::wstring expected = make_drive_path_w(path_len);
    setup_native_path_mocks(mock_cplat_, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が接頭辞なしのパスと所定のフラグを指定して 2 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected.c_str()), 0U,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .Times(2)
        .WillRepeatedly(testing::Return(kFakeHandle));
    EXPECT_CALL(mock_cplat_, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .Times(2); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 2 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle))
        .Times(2); // [Pre-Assert確認_正常系] - CloseHandle() が 2 回呼び出されること。

    // Act
    const int rc = cplat_path_is_same_file(
        path.c_str(), path.c_str(), &same,
        &detail); // [手順] - しきい値未満のドライブ絶対パスを 2 つ指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// しきい値以上のドライブの絶対パスに \\?\ を付けて CreateFileW() へ渡すことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
// [サブ手順参照 名前=pathIdentityTest.setup_native_path_mocks]
TEST_F(pathIdentityTest, drive_path_at_threshold_uses_extended_prefix)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;
    // [状態] - しきい値 (248 文字) のドライブ絶対パスを用意する。
    const std::string path = make_drive_path_utf8(kExtendedThreshold);
    const std::wstring expected = L"\\\\?\\" + make_drive_path_w(kExtendedThreshold);
    setup_native_path_mocks(mock_cplat_, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が \\?\ を前置したパスと所定のフラグを指定して 2 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected.c_str()), 0U,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .Times(2)
        .WillRepeatedly(testing::Return(kFakeHandle));
    EXPECT_CALL(mock_cplat_, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .Times(2); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 2 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle))
        .Times(2); // [Pre-Assert確認_正常系] - CloseHandle() が 2 回呼び出されること。

    // Act
    const int rc = cplat_path_is_same_file(
        path.c_str(), path.c_str(), &same,
        &detail); // [手順] - しきい値の長さのドライブ絶対パスを 2 つ指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

// しきい値以上の UNC 絶対パスに \\?\UNC\ を付けて CreateFileW() へ渡すことの確認 (Windows)
// [サブ手順参照 名前=pathIdentityTest.SetUp]
// [サブ手順参照 名前=pathIdentityTest.setup_native_path_mocks]
TEST_F(pathIdentityTest, unc_path_at_threshold_uses_extended_unc_prefix)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    int same = 0; // [状態] - same を 0 で初期化する。
    cplat_error detail;
    // [状態] - しきい値 (248 文字) の UNC 絶対パスを用意する。
    const std::string path = make_unc_path_utf8(kExtendedThreshold);
    const std::wstring expected = L"\\\\?\\UNC\\" + make_unc_path_w(kExtendedThreshold).substr(2U);
    setup_native_path_mocks(mock_cplat_, mock_windows);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateFileW() が \\?\UNC\ を前置したパスと所定のフラグを指定して 2 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, StrEq(expected.c_str()), 0U,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                                          OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, nullptr))
        .Times(2)
        .WillRepeatedly(testing::Return(kFakeHandle));
    EXPECT_CALL(mock_cplat_, cplat_internal_file_id_from_handle(kFakeHandle, _, _))
        .Times(2); // [Pre-Assert確認_正常系] - cplat_internal_file_id_from_handle() が 2 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeHandle))
        .Times(2); // [Pre-Assert確認_正常系] - CloseHandle() が 2 回呼び出されること。

    // Act
    const int rc = cplat_path_is_same_file(
        path.c_str(), path.c_str(), &same,
        &detail); // [手順] - しきい値の長さの UNC 絶対パスを 2 つ指定して cplat_path_is_same_file() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, same);      // [確認_正常系] - same が 1 (同じ実体) であること。
}
// [サブ手順参照 名前=pathIdentityTest.TearDown]

#endif /* PLATFORM_ */
