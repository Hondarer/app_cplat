#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/crt/file.h>
#include <cplat/crt/path.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/sys/stat.h>
#include <cplat/crt/unistd.h>

#if defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif /* PLATFORM_WINDOWS */

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <cwchar>
#include <string>

using testing::_;
using testing::NiceMock;
using testing::Return;

namespace
{
// 階層を 1 つ加えるごとに 61 文字増える。5 階層で、Windows の通常のパスの上限 (260 文字) を必ず超える。
const int kLongPathDepth = 5;
const size_t kDirNameLen = 60U;

bool write_text(const std::string &path, const std::string &text)
{
    FILE *stream = cplat_fopen(path.c_str(), "wb", nullptr);

    if (stream == nullptr)
    {
        return false;
    }

    const size_t written = cplat_fwrite(text.data(), 1U, text.size(), stream, nullptr);
    return cplat_fclose(stream, nullptr) == 0 && written == text.size();
}

std::string read_open_file(cplat_file *file)
{
    char buffer[32];
    size_t read_count = 0U;

    if (cplat_file_read(file, buffer, sizeof(buffer), &read_count, nullptr) != CPLAT_OK)
    {
        return "(読み取り失敗)";
    }
    return std::string(buffer, read_count);
}

std::string read_text(const std::string &path)
{
    cplat_file file;

    cplat_file_init(&file);
    if (cplat_file_open(&file, path.c_str(), CPLAT_FILE_OPEN_READ, nullptr) != CPLAT_OK)
    {
        return "(ファイルなし)";
    }

    const std::string text = read_open_file(&file);
    (void)cplat_file_close(&file, nullptr); // 読み取り専用で開いたため、戻り値は明示的に破棄する。
    return text;
}

bool exists(const std::string &path)
{
    return cplat_access(path.c_str(), CPLAT_ACCESS_FMT_F_OK, nullptr) == 0;
}
} // namespace

// パラメーターは、作業用ディレクトリに加える階層の数
class stdioRenameTest : public testing::TestWithParam<int>
{
  protected:
    std::string base_;
    std::string dir_;
    std::string old_path_;
    std::string new_path_;
    cplat_error detail_ = {};

    // [サブ手順 名前=stdioRenameTest.SetUp]
    void SetUp() override
    {
        std::string name = testing::UnitTest::GetInstance()->current_test_info()->name();
        for (char &ch : name)
        {
            ch = (ch == '/') ? '_' : ch;
        }
        base_ = "stdioRenameTest_work_" + name;
        remove_work();

        // [状態] - カレント ディレクトリに、テストごとの作業用ディレクトリを、パラメーターの階層の数だけ深く作成する。
        dir_ = base_;
        for (int i = 0; i < depth(); i++)
        {
            dir_ += PLATFORM_PATH_SEP + std::string(kDirNameLen, 'd');
        }
        ASSERT_EQ(0, cplat_makedirs(dir_.c_str(), nullptr)); // [状態確認] - cplat_makedirs() の戻り値が 0 であること。

        old_path_ = dir_ + PLATFORM_PATH_SEP + "old";
        new_path_ = dir_ + PLATFORM_PATH_SEP + "new";
    }
    // [サブ手順終了]

    // [サブ手順 名前=stdioRenameTest.TearDown]
    void TearDown() override
    {
        remove_work();
    }
    // [サブ手順終了]

  private:
    static int depth()
    {
        const testing::TestInfo *info = testing::UnitTest::GetInstance()->current_test_info();
        return (info->value_param() != nullptr) ? GetParam() : 0;
    }

    void remove_work() const
    {
        // 前回の実行が残した分も含めて、テストが作り得るものをすべて消す。存在しない場合の失敗は無視してよい。
        std::string dir = base_;
        for (int i = 0; i < depth(); i++)
        {
            dir += PLATFORM_PATH_SEP + std::string(kDirNameLen, 'd');
        }
        for (const char *name : {"old/child", "new/child", "old", "new"})
        {
            const std::string path = dir + PLATFORM_PATH_SEP + name;
            (void)cplat_remove(path.c_str(), nullptr);
            (void)cplat_rmdir(path.c_str(), nullptr);
        }
        for (; dir.size() > base_.size(); dir.resize(dir.size() - kDirNameLen - 1U))
        {
            (void)cplat_rmdir(dir.c_str(), nullptr);
        }
        (void)cplat_rmdir(base_.c_str(), nullptr);
    }
};

INSTANTIATE_TEST_SUITE_P(path_length, stdioRenameTest, testing::Values(0, kLongPathDepth));

// 削除の共有を許して開かれている置き換え先を、置き換えられることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, replaces_target_opened_by_reader)
{
    // Arrange
    cplat_file reader;

    cplat_file_init(&reader);
    // [状態] - 改名元に、内容が "after" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_, "after"));
    // [状態] - 置き換え先に、内容が "before" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(new_path_, "before"));
    // [状態] - 置き換え先を、削除の共有を許す cplat_file_open() で開いておく。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_open(&reader, new_path_.c_str(), CPLAT_FILE_OPEN_READ, nullptr));

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), new_path_.c_str(),
                                    &detail_); // [手順] - 開かれている置き換え先を指定して cplat_rename() を呼び出す。
    const std::string opened_text = read_open_file(&reader); // [手順] - 開いていた側から、内容を読む。
    const int closed = cplat_file_close(&reader, nullptr);   // [手順] - 開いていた側を閉じる。

    // Assert
    EXPECT_EQ(0, result); // [確認_正常系] - cplat_rename() の戻り値が 0 であること。
    // [確認_正常系] - cplat_error_is_set() の戻り値が 0 であること。
    EXPECT_EQ(0, cplat_error_is_set(&detail_));
    EXPECT_EQ("after", read_text(new_path_)); // [確認_正常系] - read_text() の戻り値が "after" であること。
    EXPECT_FALSE(exists(old_path_));          // [確認_正常系] - 改名元に対する exists() の戻り値が false であること。
    EXPECT_EQ("before", opened_text);         // [確認_正常系] - opened_text が "before" であること。
    EXPECT_EQ(CPLAT_OK, closed);              // [確認_正常系] - cplat_file_close() の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// 置き換え先がない場合に、新しい名前へ改名できることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, renames_file_to_new_name)
{
    // Arrange
    // [状態] - 改名元に、内容が "after" のファイルを作成し、置き換え先は作成しない。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_, "after"));

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), new_path_.c_str(),
                                    &detail_); // [手順] - 存在しない置き換え先を指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(0, result);                     // [確認_正常系] - cplat_rename() の戻り値が 0 であること。
    EXPECT_EQ("after", read_text(new_path_)); // [確認_正常系] - read_text() の戻り値が "after" であること。
    EXPECT_FALSE(exists(old_path_));          // [確認_正常系] - 改名元に対する exists() の戻り値が false であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// 中身のあるディレクトリを改名できることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, renames_directory)
{
    // Arrange
    // [状態] - 改名元にディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(old_path_.c_str(), nullptr));
    // [状態] - 改名元のディレクトリの中に、内容が "child" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_ + "/child", "child"));

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), new_path_.c_str(),
                                    &detail_); // [手順] - ディレクトリを指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(0, result);            // [確認_正常系] - cplat_rename() の戻り値が 0 であること。
    EXPECT_FALSE(exists(old_path_)); // [確認_正常系] - 改名元に対する exists() の戻り値が false であること。
    // [確認_正常系] - 改名後のディレクトリの中のファイルに対する read_text() の戻り値が "child" であること。
    EXPECT_EQ("child", read_text(new_path_ + "/child"));
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// 改名元が存在しない場合に、見つからないことを通知し、置き換え先を残すことの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, reports_missing_source)
{
    // Arrange
    // [状態] - 置き換え先だけに、内容が "before" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(new_path_, "before"));

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), new_path_.c_str(),
                                    &detail_); // [手順] - 存在しない改名元を指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - CPLAT_CAUSE_NOT_FOUND に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&detail_, CPLAT_CAUSE_NOT_FOUND));
    EXPECT_EQ("before", read_text(new_path_)); // [確認_異常系] - read_text() の戻り値が "before" であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// ファイルを既存のディレクトリへ改名すると失敗し、両方が残ることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, rejects_directory_target_for_file)
{
    // Arrange
    // [状態] - 改名元に、内容が "after" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_, "after"));
    // [状態] - 置き換え先に、空のディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(new_path_.c_str(), nullptr));

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), new_path_.c_str(),
                                    &detail_); // [手順] - 既存のディレクトリを指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - cplat_error_is_set() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is_set(&detail_));
    EXPECT_EQ("after", read_text(old_path_)); // [確認_異常系] - read_text() の戻り値が "after" であること。
    EXPECT_TRUE(exists(new_path_)); // [確認_異常系] - 置き換え先に対する exists() の戻り値が true であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// 空のディレクトリを、ディレクトリで置き換えられることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, replaces_empty_directory_with_directory)
{
    // Arrange
    // [状態] - 改名元にディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(old_path_.c_str(), nullptr));
    // [状態] - 改名元のディレクトリの中に、内容が "child" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_ + "/child", "child"));
    // [状態] - 置き換え先に、空のディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(new_path_.c_str(), nullptr));

    // Pre-Assert

    // Act
    const int result =
        cplat_rename(old_path_.c_str(), new_path_.c_str(),
                     &detail_); // [手順] - ディレクトリと空のディレクトリを指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(0, result);            // [確認_正常系] - cplat_rename() の戻り値が 0 であること。
    EXPECT_FALSE(exists(old_path_)); // [確認_正常系] - 改名元に対する exists() の戻り値が false であること。
    // [確認_正常系] - 改名後のディレクトリの中のファイルに対する read_text() の戻り値が "child" であること。
    EXPECT_EQ("child", read_text(new_path_ + "/child"));
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// ディレクトリを空でないディレクトリへ改名すると失敗し、両方が残ることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, rejects_nonempty_directory_target)
{
    // Arrange
    // [状態] - 改名元にディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(old_path_.c_str(), nullptr));
    // [状態] - 改名元のディレクトリの中に、内容が "child" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_ + "/child", "child"));
    // [状態] - 置き換え先にディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(new_path_.c_str(), nullptr));
    // [状態] - 置き換え先のディレクトリの中に、内容が "before" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(new_path_ + "/child", "before"));

    // Pre-Assert

    // Act
    const int result =
        cplat_rename(old_path_.c_str(), new_path_.c_str(),
                     &detail_); // [手順] - ディレクトリと空でないディレクトリを指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - CPLAT_CAUSE_DIRECTORY_NOT_EMPTY に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&detail_, CPLAT_CAUSE_DIRECTORY_NOT_EMPTY));
    // [確認_異常系] - 改名元のディレクトリの中のファイルに対する read_text() の戻り値が "child" であること。
    EXPECT_EQ("child", read_text(old_path_ + "/child"));
    // [確認_異常系] - 置き換え先のディレクトリの中のファイルに対する read_text() の戻り値が "before" であること。
    EXPECT_EQ("before", read_text(new_path_ + "/child"));
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

// ディレクトリを既存のファイルへ改名すると失敗し、両方が残ることの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, rejects_file_target_for_directory)
{
    // Arrange
    // [状態] - 改名元にディレクトリを作成する。
    // [状態確認] - cplat_mkdir() の戻り値が 0 であること。
    ASSERT_EQ(0, cplat_mkdir(old_path_.c_str(), nullptr));
    // [状態] - 改名元のディレクトリの中に、内容が "child" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_ + "/child", "child"));
    // [状態] - 置き換え先に、内容が "before" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(new_path_, "before"));

    // Pre-Assert

    // Act
    const int result =
        cplat_rename(old_path_.c_str(), new_path_.c_str(),
                     &detail_); // [手順] - ディレクトリと既存のファイルを指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - CPLAT_CAUSE_NOT_A_DIRECTORY に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&detail_, CPLAT_CAUSE_NOT_A_DIRECTORY));
    // [確認_異常系] - 改名元のディレクトリの中のファイルに対する read_text() の戻り値が "child" であること。
    EXPECT_EQ("child", read_text(old_path_ + "/child"));
    EXPECT_EQ("before",
              read_text(new_path_)); // [確認_異常系] - 置き換え先に対する read_text() の戻り値が "before" であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

#if defined(PLATFORM_WINDOWS)

// 削除の共有を許さずに開かれている置き換え先は、置き換えずに共有違反を通知することの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, reports_target_opened_without_delete_share)
{
    // Arrange
    // [状態] - 改名元に、内容が "after" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_, "after"));
    // [状態] - 置き換え先に、内容が "before" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(new_path_, "before"));
    // [状態] - 置き換え先を、削除の共有を許さない cplat_fopen() で開いておく。
    FILE *reader = cplat_fopen(new_path_.c_str(), "rb", nullptr);
    ASSERT_NE(nullptr, reader); // [状態確認] - cplat_fopen() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), new_path_.c_str(),
                                    &detail_); // [手順] - 開かれている置き換え先を指定して cplat_rename() を呼び出す。
    const int closed = cplat_fclose(reader, nullptr); // [手順] - 置き換え先を閉じる。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - CPLAT_CAUSE_SHARING_VIOLATION に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&detail_, CPLAT_CAUSE_SHARING_VIOLATION));
    EXPECT_EQ(0, closed);                      // [確認_異常系] - cplat_fclose() の戻り値が 0 であること。
    EXPECT_EQ("after", read_text(old_path_));  // [確認_異常系] - read_text() の戻り値が "after" であること。
    EXPECT_EQ("before", read_text(new_path_)); // [確認_異常系] - read_text() の戻り値が "before" であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

namespace
{
const HANDLE kFakeHandle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1234));
const DWORD kShareAll = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
// L"new" (6 バイト) を渡すときの領域の大きさ
const size_t kInfoSize = sizeof(FILE_RENAME_INFO) + 6U;
const DWORD kPosixFlags = FILE_RENAME_FLAG_REPLACE_IF_EXISTS | FILE_RENAME_FLAG_POSIX_SEMANTICS;

// FILE_RENAME_INFO が、指定したフラグと名前を持ち、渡された大きさに収まるかを判定する。
MATCHER_P2(IsRenameInfo, flags, name, "")
{
    const FILE_RENAME_INFO *info = static_cast<const FILE_RENAME_INFO *>(arg);
    return info->Flags == flags && info->RootDirectory == nullptr &&
           info->FileNameLength == std::wcslen(name) * sizeof(wchar_t) && std::wcscmp(name, info->FileName) == 0;
}
} // namespace

// OS の関数を差し替えて、呼び出しの引数と失敗の扱いを確かめる
class stdioRenameWindowsTest : public testing::TestWithParam<DWORD>
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    NiceMock<Mock_windows> mock_windows_;
    cplat_error detail_ = {};
    // L"new" を続けて書き込める FILE_RENAME_INFO の領域
    FILE_RENAME_INFO info_[2] = {};

    // [サブ手順 名前=stdioRenameWindowsTest.expect_info_buffer]
    void expect_info_buffer()
    {
        EXPECT_CALL(mock_cplat_, cplat_malloc(_))
            .Times(testing::AnyNumber()); // [Pre-Assert確認_正常系] - cplat_malloc() が任意の回数呼び出されること。
        EXPECT_CALL(mock_cplat_, cplat_free(_))
            .Times(testing::AnyNumber()); // [Pre-Assert確認_正常系] - cplat_free() が任意の回数呼び出されること。
        // [Pre-Assert確認_正常系] - cplat_malloc() が kInfoSize を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_malloc() から info_ を返す。
        EXPECT_CALL(mock_cplat_, cplat_malloc(kInfoSize)).WillOnce(Return(info_));
        // [Pre-Assert確認_正常系] - cplat_free() が info_ を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_free() から戻る。
        EXPECT_CALL(mock_cplat_, cplat_free(info_)).WillOnce(Return());
    }
    // [サブ手順終了]

    // [サブ手順 名前=stdioRenameWindowsTest.expect_open]
    void expect_open()
    {
        // [Pre-Assert確認_正常系] - CreateFileW() が L"old" と等しい文字列、DELETE、kShareAll、nullptr、OPEN_EXISTING、FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT、nullptr を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から偽のハンドルを返す。
        EXPECT_CALL(mock_windows_,
                    CreateFileW(_, _, _, testing::StrEq(L"old"), DELETE, kShareAll, nullptr, OPEN_EXISTING,
                                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, nullptr))
            .WillOnce(Return(kFakeHandle));
        // [Pre-Assert確認_正常系] - CloseHandle() が偽のハンドルを指定して 1 回呼び出されること。
        // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows_, CloseHandle(_, _, _, kFakeHandle)).WillOnce(Return(TRUE));
    }
    // [サブ手順終了]
};

class stdioRenameUnsupportedTest : public stdioRenameWindowsTest
{
};

class stdioRenameOtherErrorTest : public stdioRenameWindowsTest
{
};

INSTANTIATE_TEST_SUITE_P(error_code, stdioRenameUnsupportedTest,
                         testing::Values(ERROR_INVALID_PARAMETER, ERROR_NOT_SUPPORTED));
INSTANTIATE_TEST_SUITE_P(error_code, stdioRenameOtherErrorTest,
                         testing::Values(ERROR_ACCESS_DENIED, ERROR_SHARING_VIOLATION, ERROR_NOT_SAME_DEVICE,
                                         ERROR_DIRECTORY));

// POSIX の意味の置き換えを指定し、成功した場合は Win32 の改名を呼び出さないことの確認
TEST_F(stdioRenameWindowsTest, requests_posix_replace)
{
    // Arrange

    // Pre-Assert
    expect_info_buffer(); // [サブ手順参照 名前=stdioRenameWindowsTest.expect_info_buffer]
    expect_open();        // [サブ手順参照 名前=stdioRenameWindowsTest.expect_open]
    // [Pre-Assert確認_正常系] - SetFileInformationByHandle() が偽のハンドル、FileRenameInfoEx、kPosixFlags と L"new" を持つ FILE_RENAME_INFO、kInfoSize を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetFileInformationByHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows_, SetFileInformationByHandle(_, _, _, kFakeHandle, FileRenameInfoEx,
                                                          IsRenameInfo(kPosixFlags, L"new"), kInfoSize))
        .WillOnce(Return(TRUE));
    EXPECT_CALL(mock_windows_, MoveFileExW(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - MoveFileExW() が呼び出されないこと。

    // Act
    const int result =
        cplat_rename("old", "new", &detail_); // [手順] - "old" と "new" を指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(0, result); // [確認_正常系] - cplat_rename() の戻り値が 0 であること。
}

// ファイル システムが対応していない場合に、Win32 の改名で行うことの確認
TEST_P(stdioRenameUnsupportedTest, falls_back_to_move_file)
{
    // Arrange

    // Pre-Assert
    expect_open(); // [サブ手順参照 名前=stdioRenameWindowsTest.expect_open 回数=PARAM]
    // [Pre-Assert確認_正常系] - SetFileInformationByHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetFileInformationByHandle() から FALSE を返す。
    EXPECT_CALL(mock_windows_, SetFileInformationByHandle(_, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() からパラメーターのエラー コードを返す。
    EXPECT_CALL(mock_windows_, GetLastError(_, _, _)).WillOnce(Return(GetParam()));
    // [Pre-Assert確認_正常系] - MoveFileExW() が L"old" と等しい文字列、L"new" と等しい文字列、MOVEFILE_REPLACE_EXISTING を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - MoveFileExW() から TRUE を返す。
    EXPECT_CALL(mock_windows_,
                MoveFileExW(_, _, _, testing::StrEq(L"old"), testing::StrEq(L"new"), MOVEFILE_REPLACE_EXISTING))
        .WillOnce(Return(TRUE));

    // Act
    const int result = cplat_rename(
        "old", "new", &detail_); // [手順] - 対応していないことを表すエラーが返る状態で cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(0, result); // [確認_正常系] - cplat_rename() の戻り値が 0 であること。
    // [確認_正常系] - cplat_error_is_set() の戻り値が 0 であること。
    EXPECT_EQ(0, cplat_error_is_set(&detail_));
}

// 切り替えた後の Win32 の改名が失敗した場合に、そのエラーを通知することの確認
TEST_F(stdioRenameWindowsTest, reports_fallback_failure)
{
    // Arrange

    // Pre-Assert
    expect_open(); // [サブ手順参照 名前=stdioRenameWindowsTest.expect_open]
    // [Pre-Assert確認_異常系] - SetFileInformationByHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetFileInformationByHandle() から FALSE を返す。
    EXPECT_CALL(mock_windows_, SetFileInformationByHandle(_, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - MoveFileExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - MoveFileExW() から FALSE を返す。
    EXPECT_CALL(mock_windows_, MoveFileExW(_, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 2 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から 1 回目は ERROR_INVALID_PARAMETER、2 回目は ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows_, GetLastError(_, _, _))
        .WillOnce(Return(ERROR_INVALID_PARAMETER))
        .WillOnce(Return(ERROR_ACCESS_DENIED));

    // Act
    const int result =
        cplat_rename("old", "new", &detail_); // [手順] - 切り替えた後の改名も失敗する状態で cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - cplat_error_get_windows_error() の戻り値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), cplat_error_get_windows_error(&detail_));
}

// 対応の有無と関係のないエラーでは、切り替えずに失敗を通知することの確認
TEST_P(stdioRenameOtherErrorTest, reports_failure_without_fallback)
{
    // Arrange

    // Pre-Assert
    expect_open(); // [サブ手順参照 名前=stdioRenameWindowsTest.expect_open 回数=PARAM]
    // [Pre-Assert確認_異常系] - SetFileInformationByHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetFileInformationByHandle() から FALSE を返す。
    EXPECT_CALL(mock_windows_, SetFileInformationByHandle(_, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() からパラメーターのエラー コードを返す。
    EXPECT_CALL(mock_windows_, GetLastError(_, _, _)).WillOnce(Return(GetParam()));
    EXPECT_CALL(mock_windows_, MoveFileExW(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - MoveFileExW() が呼び出されないこと。

    // Act
    const int result =
        cplat_rename("old", "new", &detail_); // [手順] - 改名の処理が失敗する状態で cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - cplat_error_get_windows_error() の戻り値が GetParam() の戻り値と一致すること。
    EXPECT_EQ(static_cast<unsigned long>(GetParam()), cplat_error_get_windows_error(&detail_));
}

// 改名元を開けない場合に、改名の処理へ進まずに失敗を通知することの確認
TEST_F(stdioRenameWindowsTest, reports_open_failure)
{
    // Arrange

    // Pre-Assert
    expect_info_buffer(); // [サブ手順参照 名前=stdioRenameWindowsTest.expect_info_buffer]
    // [Pre-Assert確認_異常系] - CreateFileW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows_, CreateFileW(_, _, _, _, _, _, _, _, _, _)).WillOnce(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_SHARING_VIOLATION を返す。
    EXPECT_CALL(mock_windows_, GetLastError(_, _, _)).WillOnce(Return(ERROR_SHARING_VIOLATION));
    EXPECT_CALL(mock_windows_, SetFileInformationByHandle(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - SetFileInformationByHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows_, MoveFileExW(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - MoveFileExW() が呼び出されないこと。
    EXPECT_CALL(mock_windows_, CloseHandle(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CloseHandle() が呼び出されないこと。

    // Act
    const int result =
        cplat_rename("old", "new", &detail_); // [手順] - 改名元を開けない状態で cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - cplat_error_get_windows_error() の戻り値が ERROR_SHARING_VIOLATION であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_SHARING_VIOLATION), cplat_error_get_windows_error(&detail_));
}

// 改名の情報の領域を確保できない場合に、OS の処理を行わずにメモリ不足を通知することの確認
TEST_F(stdioRenameWindowsTest, reports_allocation_failure)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .Times(testing::AnyNumber()); // [Pre-Assert確認_正常系] - cplat_malloc() が任意の回数呼び出されること。
    // [Pre-Assert確認_異常系] - cplat_malloc() が kInfoSize を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_malloc(kInfoSize)).WillOnce(Return(nullptr));
    EXPECT_CALL(mock_windows_, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateFileW() が呼び出されないこと。
    EXPECT_CALL(mock_windows_, MoveFileExW(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - MoveFileExW() が呼び出されないこと。

    // Act
    const int result =
        cplat_rename("old", "new", &detail_); // [手順] - 領域を確保できない状態で cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - CPLAT_CAUSE_OUT_OF_MEMORY に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&detail_, CPLAT_CAUSE_OUT_OF_MEMORY));
}

// 置き換え先が空文字列の場合に、OS の処理を行わずに見つからないことを通知することの確認
TEST_F(stdioRenameWindowsTest, rejects_empty_target)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_windows_, SetFileInformationByHandle(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - SetFileInformationByHandle() が呼び出されないこと。

    // Act
    const int result =
        cplat_rename("old", "", &detail_); // [手順] - newpath に空文字列を指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - cplat_error_get_windows_error() の戻り値が ERROR_PATH_NOT_FOUND であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_PATH_NOT_FOUND), cplat_error_get_windows_error(&detail_));
}

// 置き換え先が ":" で始まる場合に、内容を代替データ ストリームへ移さずに失敗することの確認
// [サブ手順参照 名前=stdioRenameTest.SetUp 回数=PARAM]
TEST_P(stdioRenameTest, rejects_stream_name_target)
{
    // Arrange
    // [状態] - 改名元に、内容が "after" のファイルを作成する。
    // [状態確認] - write_text() の戻り値が true であること。
    ASSERT_TRUE(write_text(old_path_, "after"));

    // Pre-Assert

    // Act
    const int result = cplat_rename(old_path_.c_str(), ":s",
                                    &detail_); // [手順] - newpath に ":s" を指定して cplat_rename() を呼び出す。

    // Assert
    EXPECT_EQ(-1, result); // [確認_異常系] - cplat_rename() の戻り値が -1 であること。
    // [確認_異常系] - cplat_error_get_windows_error() の戻り値が ERROR_INVALID_NAME であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_INVALID_NAME), cplat_error_get_windows_error(&detail_));
    EXPECT_EQ("after", read_text(old_path_)); // [確認_異常系] - read_text() の戻り値が "after" であること。
}
// [サブ手順参照 名前=stdioRenameTest.TearDown 回数=PARAM]

#endif /* PLATFORM_WINDOWS */
