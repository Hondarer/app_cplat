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
    DWORD wchar_len = GetTempPathW(static_cast<DWORD>(CPLAT_COUNTOF(temp_path)), temp_path);
    if (wchar_len == 0 || wchar_len >= CPLAT_COUNTOF(temp_path))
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

// NUL の 3 個の CreateFileW() が古いハンドルの _close() より前に起き、fd ごとに _close()、_open_osfhandle()、SetStdHandle() で付け替えた後に FreeConsole() が呼ばれ、FreeConsole() 後の _close() が NUL の fd だけを対象にすることの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, detaches_std_fds_to_nul_before_free_console_in_order)
{
    // Arrange
    HANDLE fake_nul0 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_nul1 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F04U));
    HANDLE fake_nul2 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F08U));
    HANDLE fake_out = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1100U));
    HANDLE fake_err = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1200U));
    HANDLE fake_in = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1300U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1));     // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2));     // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));      // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - 読み戻しの GetStdHandle() が実ハンドルを参照しないようにする。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CloseHandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul0))
        .Times(
            0); // [Pre-Assert確認_正常系] - fd 0 へ割り当てた fake_nul0 に対して CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul1))
        .Times(
            0); // [Pre-Assert確認_正常系] - fd 1 へ割り当てた fake_nul1 に対して CloseHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul2))
        .Times(
            0); // [Pre-Assert確認_正常系] - fd 2 へ割り当てた fake_nul2 に対して CloseHandle() が呼び出されないこと。
    {
        InSequence seq;
        // [Pre-Assert確認_正常系] - 古いハンドルの _close() より前に、NUL デバイスを開く CreateFileW() が 3 回呼び出されること。
        // [Pre-Assert手順] - CreateFileW() から fake_nul0、fake_nul1、fake_nul2 を順に返す。
        EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
            .WillOnce(Return(fake_nul0))
            .WillOnce(Return(fake_nul1))
            .WillOnce(Return(fake_nul2));
        // [Pre-Assert確認_正常系] - 付け替え前に stdout の fflush() が 1 回呼び出されること。
        // [Pre-Assert手順] - fflush() から 0 を返す。
        EXPECT_CALL(mock_stdio, fflush(_, _, _, stdout)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - 付け替え前に stderr の fflush() が 1 回呼び出されること。
        // [Pre-Assert手順] - fflush() から 0 を返す。
        EXPECT_CALL(mock_stdio, fflush(_, _, _, stderr)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - 付け替えで fd 0 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_nul0 に対する _open_osfhandle() が _O_TEXT | _O_RDWR で 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul0), _O_TEXT | _O_RDWR))
            .WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - STD_INPUT_HANDLE を fake_nul0 へ設定する SetStdHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_INPUT_HANDLE, fake_nul0)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - 付け替えで fd 1 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_nul1 に対する _open_osfhandle() が _O_TEXT | _O_RDWR で 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 1 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul1), _O_TEXT | _O_RDWR))
            .WillOnce(Return(1));
        // [Pre-Assert確認_正常系] - STD_OUTPUT_HANDLE を fake_nul1 へ設定する SetStdHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_OUTPUT_HANDLE, fake_nul1)).WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - 付け替えで fd 2 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_nul2 に対する _open_osfhandle() が _O_TEXT | _O_RDWR で 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 2 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul2), _O_TEXT | _O_RDWR))
            .WillOnce(Return(2));
        // [Pre-Assert確認_正常系] - STD_ERROR_HANDLE を fake_nul2 へ設定する SetStdHandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_ERROR_HANDLE, fake_nul2)).WillOnce(Return(TRUE));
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
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fake_nul1 を割り当てた fd 1 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_out に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 1 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _O_TEXT | _O_RDWR))
            .WillOnce(Return(1));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fake_nul2 を割り当てた fd 2 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_err に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 2 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _O_TEXT | _O_RDWR))
            .WillOnce(Return(2));
        // [Pre-Assert確認_正常系] - FreeConsole() 後に fake_nul0 を割り当てた fd 0 に対して _close() が 1 回呼び出されること。
        // [Pre-Assert手順] - _close() から 0 を返す。
        EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - fake_in に対する _open_osfhandle() が 1 回呼び出されること。
        // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
        EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _O_TEXT | _O_RDWR))
            .WillOnce(Return(0));
    }

    // Act
    int result = cplat_console_attach_parent(&argc, argv, &attached); // [手順] - 親コンソールへの再接続を実行する。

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
    HANDLE fake_nul0 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_nul1 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F04U));
    HANDLE fake_nul2 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F08U));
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
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1));     // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2));     // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));      // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_console), _))
        .WillByDefault(Return(1)); // [状態] - fake_console の _open_osfhandle() から 1 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない SetStdHandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, _, _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない _open_osfhandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    // [Pre-Assert確認_正常系] - NUL を開く CreateFileW() が 3 回だけ呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から fake_nul0、fake_nul1、fake_nul2 を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .Times(3)
        .WillOnce(Return(fake_nul0))
        .WillOnce(Return(fake_nul1))
        .WillOnce(Return(fake_nul2));
    // [Pre-Assert確認_正常系] - fake_nul0 の _open_osfhandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul0), _))
        .Times(1)
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fake_nul1 の _open_osfhandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から 1 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul1), _))
        .Times(1)
        .WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - fake_nul2 の _open_osfhandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から 2 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul2), _))
        .Times(1)
        .WillOnce(Return(2));
    // [Pre-Assert確認_正常系] - fake_nul0 を指定した SetStdHandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_INPUT_HANDLE, fake_nul0)).Times(1).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - fake_nul1 を指定した SetStdHandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_OUTPUT_HANDLE, fake_nul1)).Times(1).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - fake_nul2 を指定した SetStdHandle() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_ERROR_HANDLE, fake_nul2)).Times(1).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - fd 0 の _close() が付け替えと開き直しで 1 回ずつ、計 2 回呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).Times(2).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - fd 1 の _close() が付け替えと開き直しで 1 回ずつ、計 2 回呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).Times(2).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - fd 2 の _close() が付け替えと開き直しで 1 回ずつ、計 2 回呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).Times(2).WillRepeatedly(Return(0));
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

// 付け替えの _open_osfhandle() が別の番号を返した場合に、診断ログを残して残りの fd の付け替えを止め、未使用の NUL のハンドルだけを閉じることの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, stops_detaching_and_closes_unused_nul_handles_when_fd_mismatches)
{
    // Arrange
    HANDLE fake_nul0 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_nul1 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F04U));
    HANDLE fake_nul2 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F08U));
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
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1));     // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2));     // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));      // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
        .WillByDefault(Return(1)); // [状態] - fake_out の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
        .WillByDefault(Return(2)); // [状態] - fake_err の _open_osfhandle() から 2 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
        .WillByDefault(Return(0)); // [状態] - fake_in の _open_osfhandle() から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない SetStdHandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, _, _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない _open_osfhandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert確認_正常系] - NUL を開く CreateFileW() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から fake_nul0、fake_nul1、fake_nul2 を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_nul0))
        .WillOnce(Return(fake_nul1))
        .WillOnce(Return(fake_nul2));
    // [Pre-Assert確認_異常系] - fake_nul0 の _open_osfhandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から期待の 0 と異なる 5 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul0), _)).WillOnce(Return(5));
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul1), _))
        .Times(0); // [Pre-Assert確認_異常系] - fake_nul1 の _open_osfhandle() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul2), _))
        .Times(0); // [Pre-Assert確認_異常系] - fake_nul2 の _open_osfhandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul0))
        .Times(0); // [Pre-Assert確認_異常系] - fd 5 が所有する fake_nul0 に対して CloseHandle() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - 未使用の fake_nul1 に対して CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul1)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - 未使用の fake_nul2 に対して CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul2)).WillOnce(Return(TRUE));
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, fake_nul0))
        .Times(0); // [Pre-Assert確認_異常系] - fake_nul0 を指定した SetStdHandle() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - fd 0 の _close() が付け替えと開き直しで 1 回ずつ、計 2 回呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).Times(2).WillRepeatedly(Return(0));
    // [Pre-Assert確認_異常系] - fd 1 の _close() が開き直しの 1 回だけ呼び出されること。(付け替えを止めたことの確認)
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - fd 2 の _close() が開き直しの 1 回だけ呼び出されること。(付け替えを止めたことの確認)
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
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
        &argc, argv, &attached); // [手順] - 付け替えの _open_osfhandle() が別の番号を返す状態で呼び出す。

    // Assert
    std::string log = diag_log_since(log_offset);
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 従来経路が成功して CPLAT_OK が返ること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
    // [確認_異常系] - 診断ログに付け替えの番号の不一致が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul unexpected fd new_fd=5 expected_fd=0"));
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// 2 個目の NUL を開けない場合に、診断ログを残して開いた NUL を閉じ、古いハンドルを閉じずに従来経路へ進むことの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, proceeds_with_conventional_path_when_nul_cannot_be_opened)
{
    // Arrange
    HANDLE fake_nul0 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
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
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1));     // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2));     // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));      // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
        .WillByDefault(Return(1)); // [状態] - fake_out の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
        .WillByDefault(Return(2)); // [状態] - fake_err の _open_osfhandle() から 2 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
        .WillByDefault(Return(0)); // [状態] - fake_in の _open_osfhandle() から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない SetStdHandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, _, _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない _open_osfhandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert確認_異常系] - NUL の CreateFileW() が 2 回呼び出されること。(失敗した時点で止めることの確認)
    // [Pre-Assert手順] - 1 回目は fake_nul0 を返し、2 回目は LastError に ERROR_ACCESS_DENIED を設定して INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_nul0))
        .WillOnce(
            [](const char *, int, const char *, LPCWSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE)
            {
                ::SetLastError(ERROR_ACCESS_DENIED);
                return INVALID_HANDLE_VALUE;
            });
    // [Pre-Assert確認_異常系] - 開いた fake_nul0 に対して CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul0)).WillOnce(Return(TRUE));
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul0), _))
        .Times(0); // [Pre-Assert確認_異常系] - NUL を開けないため fake_nul0 の _open_osfhandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, fake_nul0))
        .Times(
            0); // [Pre-Assert確認_異常系] - NUL を開けないため fake_nul0 を指定した SetStdHandle() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - fd 0 の _close() が開き直しの 1 回だけ呼び出されること。(古いハンドルを閉じないことの確認)
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - fd 1 の _close() が開き直しの 1 回だけ呼び出されること。(古いハンドルを閉じないことの確認)
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - fd 2 の _close() が開き直しの 1 回だけ呼び出されること。(古いハンドルを閉じないことの確認)
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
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
        &argc, argv, &attached); // [手順] - 2 個目の NUL を開けない状態で cplat_console_attach_parent() を呼び出す。

    // Assert
    std::string log = diag_log_since(log_offset);
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 従来経路が成功して CPLAT_OK が返ること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
    // [確認_異常系] - 診断ログに 2 個目の NUL のオープン失敗と error=5 が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul CreateFileW NUL failed error=5 fd=1"));
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// fd 1 の NUL の _open_osfhandle() が失敗した場合に、所有権を移せなかった NUL と未使用の NUL を閉じて従来経路へ進むことの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, closes_nul_handles_and_proceeds_when_nul_open_osfhandle_fails)
{
    // Arrange
    HANDLE fake_nul0 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_nul1 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F04U));
    HANDLE fake_nul2 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F08U));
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
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1));     // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2));     // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));      // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
        .WillByDefault(Return(1)); // [状態] - fake_out の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
        .WillByDefault(Return(2)); // [状態] - fake_err の _open_osfhandle() から 2 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
        .WillByDefault(Return(0)); // [状態] - fake_in の _open_osfhandle() から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない SetStdHandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, _, _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない _open_osfhandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert確認_正常系] - NUL を開く CreateFileW() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から fake_nul0、fake_nul1、fake_nul2 を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_nul0))
        .WillOnce(Return(fake_nul1))
        .WillOnce(Return(fake_nul2));
    // [Pre-Assert確認_正常系] - fake_nul0 に対する _open_osfhandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul0), _)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - fake_nul1 に対する _open_osfhandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - errno に EMFILE を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul1), _))
        .WillOnce(
            [](const char *, int, const char *, intptr_t, int)
            {
                errno = EMFILE;
                return -1;
            });
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul2), _))
        .Times(0); // [Pre-Assert確認_異常系] - fake_nul2 の _open_osfhandle() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - fake_nul0 を STD_INPUT_HANDLE へ設定する SetStdHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetStdHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_INPUT_HANDLE, fake_nul0)).WillOnce(Return(TRUE));
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, fake_nul1))
        .Times(0); // [Pre-Assert確認_異常系] - fake_nul1 を指定した SetStdHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul0))
        .Times(0); // [Pre-Assert確認_正常系] - fd 0 が所有する fake_nul0 に対して CloseHandle() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - 所有権を移せなかった fake_nul1 に対して CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul1)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - 未使用の fake_nul2 に対して CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_nul2)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - fd 0 の _close() が付け替えと開き直しで 1 回ずつ、計 2 回呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 0)).Times(2).WillRepeatedly(Return(0));
    // [Pre-Assert確認_異常系] - fd 1 の _close() が付け替えと開き直しで 1 回ずつ、計 2 回呼び出されること。
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 1)).Times(2).WillRepeatedly(Return(0));
    // [Pre-Assert確認_異常系] - fd 2 の _close() が開き直しの 1 回だけ呼び出されること。(付け替えを止めたことの確認)
    // [Pre-Assert手順] - _close() から 0 を返す。
    EXPECT_CALL(mock_unistd, _close(_, _, _, 2)).WillOnce(Return(0));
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
        &attached); // [手順] - fd 1 の NUL の _open_osfhandle() が失敗する状態で cplat_console_attach_parent() を呼び出す。

    // Assert
    std::string log = diag_log_since(log_offset);
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 従来経路が成功して CPLAT_OK が返ること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
    // [確認_異常系] - 診断ログに fd 1 の _open_osfhandle() の失敗と errno=24 (EMFILE) が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul _open_osfhandle failed errno=24 fd=1"));
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]

// NUL への付け替えで fflush() と SetStdHandle() が失敗しても、診断ログを残して残りの fd の付け替えと再接続を続けることの確認
// [サブ手順参照 名前=consoleAttachWindowsTest.SetUp]
TEST_F(consoleAttachWindowsTest, continues_detaching_when_fflush_and_set_std_handle_fail)
{
    // Arrange
    HANDLE fake_nul0 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F00U));
    HANDLE fake_nul1 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F04U));
    HANDLE fake_nul2 = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x0F08U));
    HANDLE fake_out = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1100U));
    HANDLE fake_err = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1200U));
    HANDLE fake_in = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1300U));
    char program[] = "consoleAttachTest";
    char handover[] = CPLAT_CONSOLE_HANDOVER_FLAG "=4242";
    char *argv[] = {program, handover, nullptr};
    int argc = 2;
    int attached = 0;

    ON_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - SetStdHandle() から TRUE を返す。
    ON_CALL(mock_windows, GetStdHandle(_, _, _, _))
        .WillByDefault(Return(fake_out)); // [状態] - GetStdHandle() から fake_out を返す。
    ON_CALL(mock_windows, FreeConsole(_, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - FreeConsole() から TRUE を返す。
    ON_CALL(mock_windows, AttachConsole(_, _, _, kTestParentPid))
        .WillByDefault(Return(TRUE)); // [状態] - AttachConsole() から TRUE を返す。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdout)).WillByDefault(Return(1));     // [状態] - stdout の fd を 1 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stderr)).WillByDefault(Return(2));     // [状態] - stderr の fd を 2 とする。
    ON_CALL(mock_stdio, _fileno(_, _, _, stdin)).WillByDefault(Return(0));      // [状態] - stdin の fd を 0 とする。
    ON_CALL(mock_stdio, setvbuf(_, _, _, _, _, _, _)).WillByDefault(Return(0)); // [状態] - setvbuf() から 0 を返す。
    ON_CALL(mock_unistd, _close(_, _, _, _)).WillByDefault(Return(0));          // [状態] - _close() から 0 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_out), _))
        .WillByDefault(Return(1)); // [状態] - fake_out の _open_osfhandle() から 1 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_err), _))
        .WillByDefault(Return(2)); // [状態] - fake_err の _open_osfhandle() から 2 を返す。
    ON_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_in), _))
        .WillByDefault(Return(0)); // [状態] - fake_in の _open_osfhandle() から 0 を返す。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 診断ログ用の CreateFileW() が任意の回数呼び出されること。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, _, _))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない SetStdHandle() が任意の回数呼び出されること。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, _, _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 個別に確認しない _open_osfhandle() が任意の回数呼び出されること。
    // [Pre-Assert確認_正常系] - NUL を開く CreateFileW() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から fake_nul0、fake_nul1、fake_nul2 を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_nul_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_nul0))
        .WillOnce(Return(fake_nul1))
        .WillOnce(Return(fake_nul2));
    // [Pre-Assert確認_正常系] - CONOUT$ が stdout と stderr 用に 2 回開かれること。
    // [Pre-Assert手順] - fake_out と fake_err を順に返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conout_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_out))
        .WillOnce(Return(fake_err));
    // [Pre-Assert確認_正常系] - CONIN$ が 1 回開かれること。
    // [Pre-Assert手順] - CreateFileW() から fake_in を返す。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, Truly(is_conin_device_name), _, _, _, _, _, _))
        .WillOnce(Return(fake_in));
    // [Pre-Assert確認_異常系] - stdout の fflush() が 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から EOF を返す。
    EXPECT_CALL(mock_stdio, fflush(_, _, _, stdout)).WillOnce(Return(EOF));
    // [Pre-Assert確認_異常系] - stderr の fflush() が 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から EOF を返す。
    EXPECT_CALL(mock_stdio, fflush(_, _, _, stderr)).WillOnce(Return(EOF));
    // [Pre-Assert確認_異常系] - fake_nul0 を指定した SetStdHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetStdHandle() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetStdHandle(_, _, _, STD_INPUT_HANDLE, fake_nul0)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系] - fake_nul0 の _open_osfhandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - _open_osfhandle() から 0 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul0), _)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - fake_nul1 の _open_osfhandle() が 1 回呼び出されること。(失敗後も続けることの確認)
    // [Pre-Assert手順] - _open_osfhandle() から 1 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul1), _)).WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - fake_nul2 の _open_osfhandle() が 1 回呼び出されること。(失敗後も続けることの確認)
    // [Pre-Assert手順] - _open_osfhandle() から 2 を返す。
    EXPECT_CALL(mock_unistd, _open_osfhandle(_, _, _, reinterpret_cast<intptr_t>(fake_nul2), _)).WillOnce(Return(2));

    // Act
    int result = cplat_console_attach_parent(
        &argc, argv, &attached); // [手順] - 付け替えの fflush() と SetStdHandle() が失敗する状態で呼び出す。

    // Assert
    std::string log = diag_log_since(log_offset);
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 再接続が成功して CPLAT_OK が返ること。
    EXPECT_EQ(1, attached);      // [確認_正常系] - attached が 1 であること。
    // [確認_異常系] - 診断ログに stdout のフラッシュの失敗が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul fflush stdout failed"));
    // [確認_異常系] - 診断ログに stderr のフラッシュの失敗が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul fflush stderr failed"));
    // [確認_異常系] - 診断ログに fd 0 の SetStdHandle() の失敗が記録されること。
    EXPECT_THAT(log, HasSubstr("detach_crt_std_fd_to_nul SetStdHandle failed fd=0"));
}
// [サブ手順参照 名前=consoleAttachWindowsTest.TearDown]
#endif /* PLATFORM_WINDOWS */
