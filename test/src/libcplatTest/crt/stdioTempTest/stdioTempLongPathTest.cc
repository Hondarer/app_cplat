#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/platform.h>
#include <cplat/crt/stdio.h>
#include <cerrno>
#include <cstring>

#if defined(PLATFORM_LINUX)
    #include <fcntl.h>
    #include <mock_stdio.h>
    #include <mock_unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/temp_dir_internal.h>
    #include <mock_stdio.h>
    #include <mock_windows.h>
    #include <cstdint>
    #include <cwchar>
    #include <string>
    #include <vector>
#endif /* PLATFORM_ */

using testing::_;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

#include "stdioTempTestSupport.h"

#if defined(PLATFORM_WINDOWS)

namespace
{

// 環境変数 TMP を一時的に変更する。破棄で元に戻す。
class TmpEnvGuard
{
  public:
    explicit TmpEnvGuard(const std::wstring &value)
    {
        const DWORD saved_size = GetEnvironmentVariableW(L"TMP", nullptr, 0U);
        if (saved_size != 0U)
        {
            std::vector<wchar_t> saved(saved_size, L'\0');
            if (GetEnvironmentVariableW(L"TMP", saved.data(), saved_size) + 1U == saved_size)
            {
                saved_.assign(saved.data());
                has_saved_ = true;
            }
        }
        changed_ = SetEnvironmentVariableW(L"TMP", value.c_str()) != FALSE;
    }

    ~TmpEnvGuard()
    {
        if (changed_)
        {
            (void)SetEnvironmentVariableW(L"TMP", has_saved_ ? saved_.c_str() : nullptr);
        }
    }

    TmpEnvGuard(const TmpEnvGuard &) = delete;
    TmpEnvGuard &operator=(const TmpEnvGuard &) = delete;

    bool changed() const
    {
        return changed_;
    }

  private:
    std::wstring saved_;
    bool has_saved_ = false;
    bool changed_ = false;
};

} // namespace

// 一時ファイルのパスが MAX_PATH 以上になる実在の一時ディレクトリで、作成、書き込み、削除ができ、
// path_out が拡張パスの接頭辞付きのパスになることの確認
TEST(stdioTempLongPathTest, creates_writes_and_deletes_file_under_long_temp_dir)
{
    // Arrange
    // 一時ディレクトリ (末尾の区切りを含めて 241 文字) と名前 (23 文字) で、完全なパスが MAX_PATH を超える。
    // GetTempPathW は MAX_PATH + 1 文字までしか返さないため、ディレクトリ自体は MAX_PATH 未満にする。
    TempWorkDir work(240U); // [状態] - 実在の一時ディレクトリの配下に、240 文字の作業用のディレクトリを作成する。
    ASSERT_FALSE(work.dir().empty()); // [状態確認] - work.dir() が空でないこと。
    TmpEnvGuard tmp(work.dir());      // [状態] - 環境変数 TMP を作業用のディレクトリへ向ける。
    ASSERT_TRUE(tmp.changed());       // [状態確認] - tmp.changed() が true であること。
    std::wstring resolved_dir;
    {
        wchar_t *resolved = nullptr;
        ASSERT_EQ(CPLAT_OK,
                  cplat_internal_get_temp_dir_w(
                      &resolved, nullptr,
                      nullptr)); // [状態確認] - cplat_internal_get_temp_dir_w() の戻り値が CPLAT_OK であること。
        resolved_dir = resolved;
        cplat_free(resolved);
    }
    if (resolved_dir.find(L"SystemTemp") != std::wstring::npos)
    {
        // SYSTEM アカウントでは GetTempPath2W が TMP を参照せず、SystemTemp を返す。
        GTEST_SKIP() << "the temp directory does not follow TMP (SYSTEM account)";
    }
    ASSERT_EQ(work.dir() + L"\\",
              resolved_dir); // [状態確認] - 一時ディレクトリが TMP に設定したディレクトリであること。
    char path[PLATFORM_PATH_UTF8_MAX] = {};
    cplat_error detail;
    const char data[] = "hello";
    char read_back[sizeof(data)] = {};
    size_t written = 0U;
    size_t read = 0U;
    int close_result = -1;
    BOOL deleted = FALSE;
    DWORD attributes_after = 0U;

    // Pre-Assert

    // Act
    FILE *fp =
        cplat_fopen_temp("ptr", "w+b", path, sizeof(path),
                         &detail); // [手順] - 長い一時ディレクトリで、モード "w+b" で cplat_fopen_temp() を呼び出す。
    if (fp != nullptr)
    {
        written = std::fwrite(data, 1U, sizeof(data) - 1U, fp);  // [手順] - 5 バイトを書き込む。
        (void)std::fseek(fp, 0L, SEEK_SET);                      // [手順] - 先頭へ戻す。
        read = std::fread(read_back, 1U, sizeof(data) - 1U, fp); // [手順] - 5 バイトを読み戻す。
        close_result = std::fclose(fp);                          // [手順] - ストリームを閉じる。
        const std::wstring wide_path = utf8_path_to_backslash_wide(path);
        deleted = DeleteFileW(wide_path.c_str()); // [手順] - 区切りを '\' へ戻したパスで DeleteFileW() を呼び出す。
        attributes_after = GetFileAttributesW(wide_path.c_str()); // [手順] - 削除後のファイルの属性を取得する。
    }

    // Assert
    EXPECT_NE(nullptr, fp); // [確認_正常系] - cplat_fopen_temp() の戻り値が nullptr 以外であること。
    EXPECT_TRUE(is_temp_file_path(
        path, "//?/" + to_utf8_with_slashes(work.dir()),
        "ptr")); // [確認_正常系] - path が "//?/" を前置した作業用のディレクトリの直下の "ptr" + 16 進 16 文字 + ".tmp" であること。
    EXPECT_GE(std::strlen(path),
              static_cast<size_t>(MAX_PATH)); // [確認_正常系] - path の長さが MAX_PATH 以上であること。
    EXPECT_EQ(sizeof(data) - 1U, written);    // [確認_正常系] - 書き込めたバイト数が 5 であること。
    EXPECT_EQ(sizeof(data) - 1U, read);       // [確認_正常系] - 読み戻せたバイト数が 5 であること。
    EXPECT_STREQ(data, read_back);            // [確認_正常系] - 読み戻した内容が "hello" であること。
    EXPECT_EQ(0, close_result);               // [確認_正常系] - fclose() の戻り値が 0 であること。
    EXPECT_NE(FALSE, deleted);                // [確認_正常系] - DeleteFileW() の戻り値が FALSE 以外であること。
    EXPECT_EQ(INVALID_FILE_ATTRIBUTES, attributes_after); // [確認_正常系] - 削除後にファイルが存在しないこと。
}
#endif /* PLATFORM_WINDOWS */
