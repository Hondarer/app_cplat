#include <testfw.h>
#include <cplat/base/result.h>
#include <cplat/console/console.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/macro.h>
    #include <cplat/console/console_internal.h>
    #include <mock_stdio.h>
    #include <mock_unistd.h>
    #include <mock_windows.h>

    #include <cerrno>
    #include <cwchar>
    #include <fcntl.h>
    #include <fstream>
    #include <sstream>
    #include <string>

    #include "console.inject.h"

namespace
{

constexpr DWORD kTestParentPid = 4242UL;
constexpr int kFakeNulFd = 10;

// 診断ログ ファイルのパスを console.c と同じ方法 (%TEMP% 配下) で求める。
std::wstring diag_log_path()
{
    constexpr size_t kTempPathWcharCount = MAX_PATH + 1U;
    wchar_t temp_path[kTempPathWcharCount] = {};
    DWORD length = GetTempPathW(static_cast<DWORD>(CPLAT_COUNTOF(temp_path)), temp_path);
    if (length == 0 || length >= CPLAT_COUNTOF(temp_path))
    {
        return std::wstring();
    }

    return std::wstring(temp_path) + L"cplat_console_attach.log";
}

// 診断ログ ファイルの現在の大きさを返す。ファイルがない場合は 0 を返す。
std::streamoff diag_log_size()
{
    std::ifstream stream(diag_log_path(), std::ios::binary | std::ios::ate);
    if (!stream)
    {
        return 0;
    }

    return static_cast<std::streamoff>(stream.tellg());
}

// 診断ログ ファイルの offset 以降に追記された内容を返す。
std::string diag_log_since(std::streamoff offset)
{
    std::ifstream stream(diag_log_path(), std::ios::binary);
    std::ostringstream content;

    if (!stream)
    {
        return std::string();
    }

    stream.seekg(offset);
    content << stream.rdbuf();
    return content.str();
}

bool is_nul_device_name(LPCWSTR name)
{
    return name != nullptr && wcscmp(name, L"NUL") == 0;
}

bool is_conout_device_name(LPCWSTR name)
{
    return name != nullptr && wcscmp(name, L"CONOUT$") == 0;
}

bool is_conin_device_name(LPCWSTR name)
{
    return name != nullptr && wcscmp(name, L"CONIN$") == 0;
}

bool is_console_device_name(LPCWSTR name)
{
    return is_conout_device_name(name) || is_conin_device_name(name);
}

} // namespace
#endif /* PLATFORM_WINDOWS */

class consoleAttachTest : public Test
{
};

// 親コンソールへの接続指定がない場合に出力フラグが 0 になることの確認
TEST_F(consoleAttachTest, reports_not_attached_without_takeover_option)
{
    // Arrange
    int argc = 1;
    char program[] = "consoleAttachTest";
    char *argv[] = {program, nullptr};
    int attached = 1; // [状態] - 未接続への書き換えを確認するため 1 で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_console_attach_parent(
        &argc, argv, &attached); // [手順] - 引き継ぎ指定のない引数を指定して cplat_console_attach_parent() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_console_attach_parent() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, attached);          // [確認_正常系] - attached が 0 であること。
    EXPECT_EQ(1, argc);              // [確認_正常系] - argc が 1 であること。(引数の個数が変化しないことの確認)
}

// attached_out に NULL を渡してもクラッシュしないことの確認
TEST_F(consoleAttachTest, accepts_null_attached_out)
{
    // Arrange
    int argc = 1;
    char program[] = "consoleAttachTest";
    char *argv[] = {program, nullptr};

    // Pre-Assert

    // Act
    int actual_ret = cplat_console_attach_parent(
        &argc, argv,
        nullptr); // [手順] - attached_out に nullptr を指定して cplat_console_attach_parent() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_console_attach_parent() の戻り値が CPLAT_OK であること。
}

#if defined(PLATFORM_WINDOWS)
class consoleAttachWindowsTest : public Test
{
  protected:
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_stdio> mock_stdio;
    NiceMock<Mock_unistd> mock_unistd;
    std::streamoff log_offset = 0;

    // [サブ手順 名前=consoleAttachWindowsTest.SetUp]
    void SetUp() override
    {
        test_console_reset_state(); // [状態] - console.c の内部状態を初期値へ戻す。
        (void)SetEnvironmentVariableA(CPLAT_CONSOLE_ATTACH_DIAG_ENV,
                                      "1"); // [状態] - 診断ログを有効にする。
        log_offset = diag_log_size();       // [状態] - 診断ログの現在の大きさを記録する。
    }
    // [サブ手順終了]

    // [サブ手順 名前=consoleAttachWindowsTest.TearDown]
    void TearDown() override
    {
        (void)SetEnvironmentVariableA(CPLAT_CONSOLE_ATTACH_DIAG_ENV, nullptr);
        test_console_reset_state();
    }
    // [サブ手順終了]
};

// FreeConsole() より前に fd 0〜2 が NUL へ付け替えられ、FreeConsole() 後の _close() が付け替え後の fd だけを対象にすることの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, detaches_std_fds_to_nul_before_free_console_in_order)
{
    // Arrange
    HANDLE fake_nul = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_out = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1100U));
    HANDLE fake_err = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1200U));
    HANDLE fake_in = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1300U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1)); // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2)); // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));  // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - 読み戻しの GetStdHandle() が実ハンドルを参照しないようにする。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CloseHandle() が任意の回数呼び出されること。
    {
        InSequence seq;
        // [Pre-Assert確認_正常系] - NUL デバイスを開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_nul を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_nul));
        // [Pre-Assert確認_正常系] - fake_nul に対する _open_osfhandle() が _O_TEXT | _O_RDWR で 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から kFakeNulFd を返す。
        EXPECT_CALL(mock_unistd,
                    _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul), _O_TEXT | _O_RDWR))
            .WillOnce(Return(kFakeNulFd));
        // [Pre-Assert確認_正常系] - 付け替え前に stdout の fflush() が 1 回呼び出されること。
        // [Pre-Assert手順] - fflush() から 0 を返す。
        EXPECT_CALL(mock_stdio, fflush(_, _, _, stdout)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - 付け替え前に stderr の fflush() が 1 回呼び出されること。
        // [Pre-Assert手順] - fflush() から 0 を返す。
        EXPECT_CALL(mock_stdio, fflush(_, _, _, stderr)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fd 0 に対して _dup2() が kFakeNulFd を元にして 1 回呼び出されること。
        // [Pre-Assert手順] - _dup2() から 0 を返す。
        EXPECT_CALL(mock_unistd, _dup2(_, _, _, kFakeNulFd, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fd 1 に対して _dup2() が kFakeNulFd を元にして 1 回呼び出されること。
        // [Pre-Assert手順] - _dup2() から 0 を返す。
        EXPECT_CALL(mock_unistd, _dup2(_, _, _, kFakeNulFd, 1)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fd 2 に対して _dup2() が kFakeNulFd を元にして 1 回呼び出されること。
        // [Pre-Assert手順] - _dup2() から 0 を返す。
        EXPECT_CALL(mock_unistd, _dup2(_, _, _, kFakeNulFd, 2)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - 一時 fd (kFakeNulFd) に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, kFakeNulFd)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - 付け替え後に FreeConsole() が 1 回呼び出されること。
        // [Pre-Assert手順] - FreeConsole() から TRUE を返す。
        EXPECT_CALL(mock_windows, FreeConsole(_, _, _)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に AttachConsole() が kTestParentPid で 1 回呼び出されること。
        // [Pre-Assert手順] - AttachConsole() から TRUE を返す。
        EXPECT_CALL(mock_windows, AttachConsole(_, _, _, kTestParentPid)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - stdout 用の CONOUT$ を開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_out を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_out));
        // [Pre-Assert確認_正常系] - STD_OUTPUT_HANDLE を fake_out へ設定する SetStdHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_OUTPUT_HANDLE, fake_out)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - stderr 用の CONOUT$ を開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_err を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_err));
        // [Pre-Assert確認_正常系] - STD_ERROR_HANDLE を fake_err へ設定する SetStdHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_ERROR_HANDLE, fake_err)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - stdin 用の CONIN$ を開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_in を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conin_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_in));
        // [Pre-Assert確認_正常系] - STD_INPUT_HANDLE を fake_in へ設定する SetStdHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_INPUT_HANDLE, fake_in)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fd 1 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_out に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 1 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _O_TEXT | _O_RDWR))
            .WillOnce(Return(1));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fd 2 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_err に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 2 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _O_TEXT | _O_RDWR))
            .WillOnce(Return(2));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fd 0 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_in に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _O_TEXT | _O_RDWR))
            .WillOnce(Return(0));
    }

    // Act
    int result = cplat_console_attach_parent(
        &argc, argv, &attached); // [手順] - 親コンソールへの再接続を実行する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_console_attach_parent() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// AttachConsole() の再試行が起きても NUL への付け替えが最初の FreeConsole() の前に 1 回だけ行われることの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, detaches_std_fds_to_nul_only_once_across_attach_retries)
{
    // Arrange
    HANDLE fake_nul = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_console = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1234U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_console_device_name), _, _, _, _, _, _))
        .WillByDefault(Return(fake_console)); // [状態] - CONOUT$ と CONIN$ に偽ハンドルを返す。
    ON_CALL(mock_windows, SetStdHandle(_, _, _, _, fake_console))
        .WillByDefault(Return(TRUE)); // [状態] - SetStdHandle() から TRUE を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_console)); // [状態] - GetStdHandle() から偽ハンドルを返す。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1)); // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2)); // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));  // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_console), _))
        .WillByDefault(Return(1)); // [状態] - fake_console の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 0)).WillByDefault(Return(0)); // [状態] - _close(0) から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 1)).WillByDefault(Return(0)); // [状態] - _close(1) から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 2)).WillByDefault(Return(0)); // [状態] - _close(2) から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    // [Pre-Assert確認_正常系] - NUL を開く CreateFileW() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から fake_nul を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .Times(1)
        .WillOnce(Return(fake_nul));
    // [Pre-Assert確認_正常系] - fake_nul の _open_osfhandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から kFakeNulFd を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul), _))
        .Times(1)
        .WillOnce(Return(kFakeNulFd));
    // [Pre-Assert確認_正常系] - fd 0 への _dup2() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _dup2() から 0 を返す。
    EXPECT_CALL(mock_unistd, _dup2(_, _, _, kFakeNulFd, 0)).Times(1).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fd 1 への _dup2() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _dup2() から 0 を返す。
    EXPECT_CALL(mock_unistd, _dup2(_, _, _, kFakeNulFd, 1)).Times(1).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fd 2 への _dup2() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _dup2() から 0 を返す。
    EXPECT_CALL(mock_unistd, _dup2(_, _, _, kFakeNulFd, 2)).Times(1).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - 一時 fd (kFakeNulFd) の _close() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, kFakeNulFd)).Times(1).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - AttachConsole() の再試行により FreeConsole() が 2 回呼び出されること。
    // [Pre-Assert手順] - FreeConsole() から TRUE を返す。
    EXPECT_CALL(mock_windows, FreeConsole(_, _, _)).Times(2).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_異常系] - AttachConsole() が kTestParentPid で 2 回呼び出されること。
    // [Pre-Assert手順] - AttachConsole() は 1 回目 FALSE、2 回目 TRUE を返す。
    EXPECT_CALL(mock_windows, AttachConsole(_, _, _, kTestParentPid)).WillOnce(Return(FALSE)).WillOnce(Return(TRUE));

    // Act
    int result = cplat_console_attach_parent(
        &argc, argv, &attached); // [手順] - AttachConsole() が 1 回失敗して再試行する状態で呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result); // [確認_異常系] - fd 不一致の既定スタブにより CPLAT_ERR_UNKNOWN になること。
    EXPECT_EQ(1, attached);               // [確認_正常系] - attached が 1 であること。
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// NUL 用の一時 fd が 0 を返した場合に FreeConsole() 前に fd 0 を閉じないことの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, does_not_close_nul_fd_when_it_is_a_std_fd)
{
    // Arrange
    HANDLE fake_nul = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_out = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1100U));
    HANDLE fake_err = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1200U));
    HANDLE fake_in = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1300U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1)); // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2)); // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));  // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - GetStdHandle() から偽ハンドルを返す。
    ON_CALL(mock_windows, SetStdHandle(_, _, _, _, _)).WillByDefault(Return(TRUE)); // [状態] - SetStdHandle() から TRUE を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    {
        InSequence seq;
        // [Pre-Assert確認_正常系] - NUL デバイスを開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_nul を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_nul));
        // [Pre-Assert確認_正常系] - fake_nul の _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul), _))
            .WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fd 0 への _dup2() が 1 回呼び出されること。
        // [Pre-Assert手順] - _dup2() から 0 を返す。
        EXPECT_CALL(mock_unistd, _dup2(_, _, _, 0, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fd 1 への _dup2() が 1 回呼び出されること。
        // [Pre-Assert手順] - _dup2() から 0 を返す。
        EXPECT_CALL(mock_unistd, _dup2(_, _, _, 0, 1)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fd 2 への _dup2() が 1 回呼び出されること。
        // [Pre-Assert手順] - _dup2() から 0 を返す。
        EXPECT_CALL(mock_unistd, _dup2(_, _, _, 0, 2)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - _close(0) を呼ばずに FreeConsole() が 1 回呼び出されること。
        // [Pre-Assert手順] - FreeConsole() から TRUE を返す。
        EXPECT_CALL(mock_windows, FreeConsole(_, _, _)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に AttachConsole() が kTestParentPid で 1 回呼び出されること。
        // [Pre-Assert手順] - AttachConsole() から TRUE を返す。
        EXPECT_CALL(mock_windows, AttachConsole(_, _, _, kTestParentPid)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - stdout 用の CONOUT$ を開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_out を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_out));
        // [Pre-Assert確認_正常系] - stderr 用の CONOUT$ を開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_err を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_err));
        // [Pre-Assert確認_正常系] - stdin 用の CONIN$ を開く CreateFileW() が 1 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_in を返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conin_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_in));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fd 1 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_out に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 1 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
            .WillOnce(Return(1));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fd 2 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_err に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 2 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
            .WillOnce(Return(2));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fd 0 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_in に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
            .WillOnce(Return(0));
    }

    // Act
    int result = cplat_console_attach_parent(
        &argc, argv, &attached); // [手順] - NUL 用 fd が標準 fd 0 と一致する状態で呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_console_attach_parent() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// NUL デバイスを開けない場合に診断ログを残して _dup2() を呼ばず従来経路へ進むことの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, proceeds_with_conventional_path_when_nul_cannot_be_opened)
{
    // Arrange
    HANDLE fake_out = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1100U));
    HANDLE fake_err = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1200U));
    HANDLE fake_in = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1300U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - CONOUT$ の既定ハンドルを fake_out とする。
    ON_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conin_device_name), _, _, _, _, _, _))
        .WillByDefault(Return(fake_in)); // [状態] - CONIN$ の既定ハンドルを fake_in とする。
    ON_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - SetStdHandle() から TRUE を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - GetStdHandle() から fake_out を返す。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1)); // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2)); // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));  // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 0)).WillByDefault(Return(0)); // [状態] - _close(0) から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 1)).WillByDefault(Return(0)); // [状態] - _close(1) から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 2)).WillByDefault(Return(0)); // [状態] - _close(2) から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
        .WillByDefault(Return(1)); // [状態] - fake_out の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
        .WillByDefault(Return(2)); // [状態] - fake_err の _open_osfhandle() から 2 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
        .WillByDefault(Return(0)); // [状態] - fake_in の _open_osfhandle() から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    // [Pre-Assert確認_異常系] - NUL の CreateFileW() が 1 回呼び出されること。
    // [Pre-Assert手順] - LastError に ERROR_ACCESS_DENIED を設定して INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .WillOnce(
            [](const char *, int, const char *, LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
            {
                ::SetLastError(ERROR_ACCESS_DENIED);
                return INVALID_HANDLE_VALUE;
            });
    EXPECT_CALL(mock_unistd, _dup2(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - NUL を開けないため _dup2() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - 従来経路の FreeConsole() が 1 回呼び出されること。
    // [Pre-Assert手順] - FreeConsole() から TRUE を返す。
    EXPECT_CALL(mock_windows, FreeConsole(_, _, _)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - 従来経路の AttachConsole() が kTestParentPid で 1 回呼び出されること。
    // [Pre-Assert手順] - AttachConsole() から TRUE を返す。
    EXPECT_CALL(mock_windows, AttachConsole(_, _, _, kTestParentPid)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CONOUT$ が stdout と stderr 用に 2 回開かれること。
    // [Pre-Assert手順] - fake_out と fake_err を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_out))
        .WillOnce(Return(fake_err));

    // Act
    int result = cplat_console_attach_parent(
        &argc, argv, &attached); // [手順] - NUL を開けない状態で cplat_console_attach_parent() を呼び出す。

    // Assert
    std::string log = diag_log_since(log_offset);
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 従来経路が成功して CPLAT_OK が返ること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
    // [確認_異常系] - 診断ログに NUL オープン失敗と error=5 が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul CreateFileW NUL failed error=5"));
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// NUL ハンドルの _open_osfhandle() が失敗した場合に CloseHandle() で閉じて従来経路へ進むことの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, closes_nul_handle_and_proceeds_when_nul_open_osfhandle_fails)
{
    // Arrange
    HANDLE fake_nul = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_out = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1100U));
    HANDLE fake_err = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1200U));
    HANDLE fake_in = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1300U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conin_device_name), _, _, _, _, _, _))
        .WillByDefault(Return(fake_in)); // [状態] - CONIN$ の既定ハンドルを fake_in とする。
    ON_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - SetStdHandle() から TRUE を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - GetStdHandle() から fake_out を返す。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1)); // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2)); // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));  // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 0)).WillByDefault(Return(0)); // [状態] - _close(0) から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 1)).WillByDefault(Return(0)); // [状態] - _close(1) から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, 2)).WillByDefault(Return(0)); // [状態] - _close(2) から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
        .WillByDefault(Return(1)); // [状態] - fake_out の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
        .WillByDefault(Return(2)); // [状態] - fake_err の _open_osfhandle() から 2 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
        .WillByDefault(Return(0)); // [状態] - fake_in の _open_osfhandle() から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert確認_正常系] - NUL を開く CreateFileW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から fake_nul を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_nul));
    // [Pre-Assert確認_異常系] - fake_nul に対する _open_osfhandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - errno に EMFILE を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul), _))
        .WillOnce(
            [](const char *, int, const char *, intptr_t, int)
            {
                errno = EMFILE;
                return -1;
            });
    // [Pre-Assert確認_異常系] - CloseHandle(fake_nul) が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul)).Times(1).WillOnce(Return(TRUE));
    EXPECT_CALL(mock_unistd, _dup2(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - 一時 fd を作れないため _dup2() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - 従来経路の FreeConsole() が 1 回呼び出されること。
    // [Pre-Assert手順] - FreeConsole() から TRUE を返す。
    EXPECT_CALL(mock_windows, FreeConsole(_, _, _)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - 従来経路の AttachConsole() が kTestParentPid で 1 回呼び出されること。
    // [Pre-Assert手順] - AttachConsole() から TRUE を返す。
    EXPECT_CALL(mock_windows, AttachConsole(_, _, _, kTestParentPid)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CONOUT$ が stdout と stderr 用に 2 回開かれること。
    // [Pre-Assert手順] - fake_out と fake_err を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_out))
        .WillOnce(Return(fake_err));

    // Act
    int result = cplat_console_attach_parent(
        &argc, argv,
        &attached); // [手順] - NUL の _open_osfhandle() が失敗する状態で cplat_console_attach_parent() を呼び出す。

    // Assert
    std::string log = diag_log_since(log_offset);
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 従来経路が成功して CPLAT_OK が返ること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
    // [確認_異常系] - 診断ログに _open_osfhandle() 失敗が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul _open_osfhandle failed errno="));
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]
#endif /* PLATFORM_WINDOWS */
