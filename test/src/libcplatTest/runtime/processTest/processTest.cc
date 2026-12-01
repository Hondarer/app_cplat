#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include <mock_fcntl.h>
#include <mock_poll.h>
#include <mock_unistd.h>
#include <sys/mock_wait.h>

#include <cplat/base/platform.h>
#include <cplat/base/result_internal.h>
#include <cplat/crt/path.h>
#include <cplat/runtime/process.h>
#include <cplat/runtime/process_internal.h>

#include "process.inject.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include <cstring>
#include <thread>

using testing::_;
using testing::DoAll;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

#if defined(PLATFORM_LINUX)
    #include <fcntl.h>
    #include <signal.h>
    #include <sys/syscall.h>
    #include <unistd.h>
    #ifndef SYS_pidfd_open
        #define SYS_pidfd_open 434L
    #endif
static void set_invalid_stdio_mode(cplat_process_stdio *spec)
{
    int invalid_mode = 99;

    memcpy(&spec->mode, &invalid_mode, sizeof(spec->mode));
}
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif /* PLATFORM_ */

static void get_tid_in_thread(uint32_t *tid_out)
{
    *tid_out = cplat_process_get_tid();
}

// errno が共通結果コードへ分類されることの確認
TEST(processTest, MapsErrnoToCommonResults)
{
    // Arrange

    // Pre-Assert

    // Act
    int invalid_result = cplat_internal_result_from_errno(
        EINVAL); // [手順] - EINVAL を指定して cplat_internal_result_from_errno() を呼び出す。
    int permission_result = cplat_internal_result_from_errno(
        EACCES); // [手順] - EACCES を指定して cplat_internal_result_from_errno() を呼び出す。
    int timeout_result = cplat_internal_result_from_errno(
        ETIMEDOUT); // [手順] - ETIMEDOUT を指定して cplat_internal_result_from_errno() を呼び出す。
    int busy_result = cplat_internal_result_from_errno(
        EBUSY); // [手順] - EBUSY を指定して cplat_internal_result_from_errno() を呼び出す。
    int memory_result = cplat_internal_result_from_errno(
        ENOMEM); // [手順] - ENOMEM を指定して cplat_internal_result_from_errno() を呼び出す。
    int not_found_result = cplat_internal_result_from_errno(
        ENOENT); // [手順] - ENOENT を指定して cplat_internal_result_from_errno() を呼び出す。
    int other_result = cplat_internal_result_from_errno(
        EDOM); // [手順] - EDOM を指定して cplat_internal_result_from_errno() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        invalid_result); // [確認_正常系] - EINVAL に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_PERMISSION_DENIED,
        permission_result); // [確認_正常系] - EACCES に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(
        CPLAT_ERR_TIMEOUT,
        timeout_result); // [確認_正常系] - ETIMEDOUT に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        busy_result); // [確認_正常系] - EBUSY に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        memory_result); // [確認_正常系] - ENOMEM に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        not_found_result); // [確認_正常系] - ENOENT に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        other_result); // [確認_正常系] - EDOM に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_UNKNOWN であること。
}

#if defined(PLATFORM_WINDOWS)
// Windows のバッファー不足が共通結果コードへ分類されることの確認
TEST(processTest, MapsWindowsInsufficientBuffer)
{
    // Arrange

    // Pre-Assert

    // Act
    int result = cplat_internal_result_from_windows_error(
        ERROR_INSUFFICIENT_BUFFER); // [手順] - ERROR_INSUFFICIENT_BUFFER を指定して cplat_internal_result_from_windows_error() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        result); // [確認_正常系] - ERROR_INSUFFICIENT_BUFFER に対する cplat_internal_result_from_windows_error() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
}
#endif

#if defined(PLATFORM_LINUX)
// 同期実行が子プロセスの終了コードを返すことの確認
TEST(processTest, RunSyncReturnsChildExitCode)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    char arg2[] = "exit 7";
    char *argv[] = {arg0, arg1, arg2, nullptr};
    int exit_code = 0;
    int status = 7 << 8;

    options.argv = argv; // [状態] - 終了コード 7 を返す argv とする。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(4242))); // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
                                                     // [Pre-Assert手順] - fork() から子プロセスの pid 4242 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 4242, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 4242 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 4242, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(4242))));
    // [Pre-Assert確認_正常系] - waitpid() が 4242、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、終了ステータス 7 を設定して 4242 を返す。

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_infinity(),
                                        &exit_code); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result);       // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(7, exit_code); // [確認_正常系] - exit_code が 7 であること。(子プロセスの終了コードが 7 であることの確認)
}

// 環境変数の上書きを付けた同期実行が成功することの確認
TEST(processTest, EnvironmentOverridesAreAcceptedByRunSync)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    char env_value[] = "CPLAT_PROCESS_TEST_VALUE=override-value";
    char *env_overrides[] = {env_value, nullptr};
    int exit_code = 0;
    int status = 0;

    options.argv = argv;
    options.env_overrides =
        env_overrides; // [状態] - 環境変数 CPLAT_PROCESS_TEST_VALUE を "override-value" に上書きする。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(4243))); // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
                                                     // [Pre-Assert手順] - fork() から子プロセスの pid 4243 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 4243, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 4243 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 4243, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(4243))));
    // [Pre-Assert確認_正常系] - waitpid() が 4243、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、終了ステータス 0 を設定して 4243 を返す。

    // Act
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_infinity(),
                               &exit_code); // [手順] - 環境変数上書きを指定して cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, exit_code); // [確認_正常系] - exit_code が 0 であること。(子プロセスの終了コードが 0 であることの確認)
}

// 実行中プロセスへの NO_WAIT 待機が TIMEOUT を報告することの確認
TEST(processTest, WaitNoWaitReportsTimeoutForRunningProcess)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    int exit_code = 0;
    int status = 0;

    options.argv = argv; // [状態] - 起動後に未終了として扱う argv とする。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(4244))); // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
                                                     // [Pre-Assert手順] - fork() から子プロセスの pid 4244 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 4244, SIGKILL))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - kill() が 4244、SIGKILL を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 4244, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 4244 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 4244, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(4244))));
    // [Pre-Assert確認_正常系] - waitpid() が 4244、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了を示す 0、2 回目は終了ステータス 0 を設定して 4244 を返す。

    // Act
    int start_result =
        cplat_process_start(&options, &process); // [手順] - 起動オプションを指定して cplat_process_start() を呼び出す。
    ASSERT_EQ(CPLAT_OK, start_result);
    // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, process);
    // [確認_正常系] - process が nullptr 以外であること。

    int wait_result = cplat_process_wait(
        process,
        cplat_test_timespan_zero()); // [手順] - cplat_test_timespan_zero() を指定して cplat_process_wait() を呼び出す。
    int terminate_result = cplat_process_terminate(
        process); // [手順] - 起動済みの子プロセスを指定して cplat_process_terminate() を呼び出す。
    int final_wait =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。
    int exit_result = cplat_process_get_exit_code(
        process, &exit_code); // [手順] - 終了コードの出力先を指定して cplat_process_get_exit_code() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_TIMEOUT,
        wait_result); // [確認_正常系] - cplat_test_timespan_zero() の cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              final_wait); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              exit_result); // [確認_正常系] - cplat_process_get_exit_code() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_process_dispose(process);
}
#elif defined(PLATFORM_WINDOWS)
// Windows の待機が子プロセスの終了コードを返すことの確認
TEST(processTest, WaitReturnsChildExitCode)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x70);
    cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
    int exit_code = 0;

    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, fake_process, INFINITE))
        .WillOnce(Return(
            WAIT_OBJECT_0)); // [Pre-Assert確認_正常系] - WaitForSingleObject() が fake_process、INFINITE を指定して 1 回呼び出されること。
                             // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
        .WillOnce(DoAll(SetArgPointee<4>(7), Return(TRUE)));
    // [Pre-Assert確認_正常系] - GetExitCodeProcess() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetExitCodeProcess() から、終了コード 7 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE)); // Cleanup の destroy 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int wait_result =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。
    int exit_result = cplat_process_get_exit_code(
        process, &exit_code); // [手順] - 終了コードの出力先を指定して cplat_process_get_exit_code() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              exit_result);  // [確認_正常系] - cplat_process_get_exit_code() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(7, exit_code); // [確認_正常系] - exit_code が 7 であること。(子プロセスの終了コードが 7 であることの確認)

    // Cleanup
    cplat_process_dispose(process);
}

// 実行中プロセスへの NO_WAIT 待機が TIMEOUT を報告することの確認
TEST(processTest, WaitNoWaitReportsTimeoutForAdoptedProcess)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x71);
    cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
    int exit_code = 0;

    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, fake_process, 0U))
        .WillOnce(Return(
            WAIT_TIMEOUT)); // [Pre-Assert確認_正常系] - WaitForSingleObject() が fake_process、0U を指定して 1 回呼び出されること。
                            // [Pre-Assert手順] - WaitForSingleObject() から WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_windows, TerminateProcess(_, _, _, fake_process, EXIT_FAILURE))
        .WillOnce(Return(
            TRUE)); // [Pre-Assert確認_正常系] - TerminateProcess() が fake_process、EXIT_FAILURE を指定して 1 回呼び出されること。
                    // [Pre-Assert手順] - TerminateProcess() から TRUE を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, fake_process, INFINITE))
        .WillOnce(Return(
            WAIT_OBJECT_0)); // [Pre-Assert確認_正常系] - WaitForSingleObject() が fake_process、INFINITE を指定して 1 回呼び出されること。
                             // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
        .WillOnce(DoAll(SetArgPointee<4>(1), Return(TRUE)));
    // [Pre-Assert確認_正常系] - GetExitCodeProcess() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetExitCodeProcess() から、終了コード 1 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE)); // Cleanup の destroy 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int wait_result = cplat_process_wait(
        process,
        cplat_test_timespan_zero()); // [手順] - cplat_test_timespan_zero() を指定して cplat_process_wait() を呼び出す。
    int terminate_result = cplat_process_terminate(
        process); // [手順] - 起動済みの子プロセスを指定して cplat_process_terminate() を呼び出す。
    int final_wait =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。
    int exit_result = cplat_process_get_exit_code(
        process, &exit_code); // [手順] - 終了コードの出力先を指定して cplat_process_get_exit_code() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_TIMEOUT,
        wait_result); // [確認_正常系] - cplat_test_timespan_zero() の cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              final_wait); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              exit_result); // [確認_正常系] - cplat_process_get_exit_code() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Windows の process_start が CreateProcessW 成功でハンドルを返すことの確認
TEST(processTest, StartCreatesProcessWithCreateProcessW)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x80);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x81);
    HANDLE stdio_handle = reinterpret_cast<HANDLE>(0x90);

    options.argv = argv; // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).Times(3).WillRepeatedly(Return(stdio_handle));
    // [Pre-Assert確認_正常系] - CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの標準ハンドルを返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                            LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR,
                                            LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                info->hProcess = process_handle;
                info->hThread = thread_handle;
                info->dwProcessId = 1000U;
                info->dwThreadId = 1001U;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - CreateProcessW() が成功する状態で cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process); // [確認_正常系] - process が nullptr 以外であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Windows の process_start が CreateProcessW 失敗を返すことの確認
TEST(processTest, StartReportsCreateProcessWFailure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE stdio_handle = reinterpret_cast<HANDLE>(0x91);

    options.argv = argv; // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).Times(3).WillRepeatedly(Return(stdio_handle));
    // [Pre-Assert確認_異常系] - CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの標準ハンドルを返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から FALSE を返す。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_異常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_異常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - CreateProcessW() が失敗する状態で cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              result); // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - process が nullptr であること。(CreateProcessW() 失敗時に process が nullptr のままであることの確認)
}

// Windows の process_start が親の標準ハンドルを複製して起動することの確認
TEST(processTest, StartCreatesProcessWithInheritedStdio)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE current_process = reinterpret_cast<HANDLE>(0x50);
    HANDLE stdin_source = reinterpret_cast<HANDLE>(0x10);
    HANDLE stdout_source = reinterpret_cast<HANDLE>(0x11);
    HANDLE stderr_source = reinterpret_cast<HANDLE>(0x12);
    HANDLE stdin_dup = reinterpret_cast<HANDLE>(0x20);
    HANDLE stdout_dup = reinterpret_cast<HANDLE>(0x21);
    HANDLE stderr_dup = reinterpret_cast<HANDLE>(0x22);
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x80);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x81);

    options.argv = argv;                                    // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;  // [状態] - stdin を親ハンドル継承とする。
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stdout を親ハンドル継承とする。
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stderr を親ハンドル継承とする。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(stdin_source));
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準入力ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE)).WillOnce(Return(stdout_source));
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_OUTPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準出力ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_ERROR_HANDLE)).WillOnce(Return(stderr_source));
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_ERROR_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準エラー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetCurrentProcess(_, _, _)).Times(3).WillRepeatedly(Return(current_process));
    // [Pre-Assert確認_正常系] - GetCurrentProcess() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcess() から現在プロセスのダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stdin_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(
            [stdin_dup](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                        DWORD)
            {
                *target = stdin_dup;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、stdin_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後の標準入力ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stdout_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(
            [stdout_dup](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                         DWORD)
            {
                *target = stdout_dup;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、stdout_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後の標準出力ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stderr_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(
            [stderr_dup](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                         DWORD)
            {
                *target = stderr_dup;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、stderr_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後の標準エラー ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                            LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR,
                                            LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                info->hProcess = process_handle;
                info->hThread = thread_handle;
                info->dwProcessId = 1000U;
                info->dwThreadId = 1001U;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - 親の標準ハンドルを継承する設定を指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process); // [確認_正常系] - process が nullptr 以外であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Windows の process_start が DuplicateHandle 失敗を返すことの確認
TEST(processTest, StartReportsDuplicateHandleFailure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE current_process = reinterpret_cast<HANDLE>(0x50);
    HANDLE stdin_source = reinterpret_cast<HANDLE>(0x10);

    options.argv = argv;                                    // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;  // [状態] - stdin を親ハンドル継承とする。
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stdout を親ハンドル継承とする。
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stderr を親ハンドル継承とする。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(stdin_source));
    // [Pre-Assert確認_異常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準入力ハンドルを返す。
    EXPECT_CALL(mock_windows, GetCurrentProcess(_, _, _)).WillOnce(Return(current_process));
    // [Pre-Assert確認_異常系] - GetCurrentProcess() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcess() から現在プロセスのダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stdin_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - DuplicateHandle() が current_process、stdin_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から FALSE を返す。

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - DuplicateHandle() が失敗する状態で cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              result); // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - process が nullptr であること。(DuplicateHandle() 失敗時に process が nullptr のままであることの確認)
}

// Windows の process_start が無効な標準ハンドルを null device へフォールバックすることの確認
TEST(processTest, StartFallsBackToNullDeviceWhenStdHandleInvalid)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE null_handle = reinterpret_cast<HANDLE>(0x90);
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x80);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x81);

    options.argv = argv;                                    // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;  // [状態] - stdin を親ハンドル継承とする。
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stdout を親ハンドル継承とする。
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stderr を親ハンドル継承とする。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, _)).Times(3).WillRepeatedly(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_異常系] - GetStdHandle() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - DuplicateHandle() が呼び出されないこと。
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).Times(3).WillRepeatedly(Return(null_handle));
    // [Pre-Assert確認_正常系] - CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの null device ハンドルを返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                            LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR,
                                            LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                info->hProcess = process_handle;
                info->hThread = thread_handle;
                info->dwProcessId = 1000U;
                info->dwThreadId = 1001U;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - 無効な標準ハンドルを継承する設定を指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process); // [確認_正常系] - process が nullptr 以外であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Windows の process_start が指定ハンドルを複製して起動することの確認
TEST(processTest, StartCreatesProcessWithNativeStdioHandle)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE current_process = reinterpret_cast<HANDLE>(0x50);
    HANDLE native_handle = reinterpret_cast<HANDLE>(0x30);
    HANDLE duplicated = reinterpret_cast<HANDLE>(0x31);
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x80);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x81);

    options.argv = argv;                                         // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE; // [状態] - stdin を指定ハンドルとする。
    options.stdin_spec.native_handle = reinterpret_cast<intptr_t>(native_handle);
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE; // [状態] - stdout を指定ハンドルとする。
    options.stdout_spec.native_handle = reinterpret_cast<intptr_t>(native_handle);
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE; // [状態] - stderr を指定ハンドルとする。
    options.stderr_spec.native_handle = reinterpret_cast<intptr_t>(native_handle);

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetCurrentProcess(_, _, _)).Times(3).WillRepeatedly(Return(current_process));
    // [Pre-Assert確認_正常系] - GetCurrentProcess() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcess() から現在プロセスのダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, native_handle, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .Times(3)
        .WillRepeatedly(
            [duplicated](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                         DWORD)
            {
                *target = duplicated;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、native_handle、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後のハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                            LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR,
                                            LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                info->hProcess = process_handle;
                info->hThread = thread_handle;
                info->dwProcessId = 1000U;
                info->dwThreadId = 1001U;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int result =
        cplat_process_start(&options, &process); // [手順] - native_handle を指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process); // [確認_正常系] - process が nullptr 以外であること。

    // Cleanup
    cplat_process_dispose(process);
}
#endif /* PLATFORM_ */

// start が不正引数を検出することの確認
TEST(processTest, RejectsInvalidArguments)
{
    // Arrange
    cplat_process *process = nullptr; // [状態] - プロセス ハンドルの受け取り先を nullptr で初期化する。

    // Pre-Assert

    // Act
    int result = cplat_process_start(
        nullptr, &process); // [手順] - options に nullptr を指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              result); // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(nullptr,
              process); // [確認_異常系] - process が nullptr であること。(ハンドルが nullptr のままであることの確認)
}

// 実行ファイルのパスを取得できることの確認
TEST(processTest, GetsExecutablePath)
{
    // Arrange
    char path[PLATFORM_PATH_MAX] = {};
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_unistd> mock_unistd;
    const char kResolvedPath[] = "/opt/cplat/processTest";
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif /* PLATFORM_ */

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), _, _))
        .WillOnce(
            [](const char *, int, const char *, const char *, char *buf, size_t size) -> ssize_t
            {
                const char resolved[] = "/opt/cplat/processTest";
                size_t len = sizeof(resolved) - 1U;
                (void)size;
                memcpy(buf, resolved, len);
                return static_cast<ssize_t>(len);
            }); // [Pre-Assert確認_正常系] - readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - readlink() から、解決済みパスを書き込んでその長さを返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                const wchar_t resolved[] = L"C:\\opt\\cplat\\processTest.exe";
                size_t len = wcslen(resolved);
                (void)size;
                memcpy(filename, resolved, (len + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(len);
            }); // [Pre-Assert確認_正常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - GetModuleFileNameW() から、モジュール パスを書き込んでその長さを返す。
#endif /* PLATFORM_ */

    // Act
    int result = cplat_process_get_executable_path(
        path,
        sizeof(path)); // [手順] - 十分な容量のバッファーを指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              result); // [確認_正常系] - cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
#if defined(PLATFORM_LINUX)
    EXPECT_STREQ(kResolvedPath, path); // [確認_正常系] - path が "/opt/cplat/processTest" であること。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_NE(
        '\0',
        path[0]); // [確認_正常系] - path[0] が '\0' 以外であること。(取得した実行ファイルのパスが空文字列でないことの確認)
    EXPECT_NE(
        nullptr,
        strstr(
            path,
            "processTest")); // [確認_正常系] - "processTest" を探した strstr() の戻り値が nullptr 以外であること。(パスに "processTest" が含まれることの確認)
#endif /* PLATFORM_ */
}

// 実行ファイルのパス取得が不正な出力引数を拒否することの確認
TEST(processTest, ExecutablePathRejectsInvalidOutputArguments)
{
    // Arrange
    char path[PLATFORM_PATH_MAX] = {};

    // Pre-Assert

    // Act
    int null_result = cplat_process_get_executable_path(
        nullptr, sizeof(path)); // [手順] - 出力先に nullptr を指定して cplat_process_get_executable_path() を呼び出す。
    int zero_size_result = cplat_process_get_executable_path(
        path, 0); // [手順] - 出力先サイズに 0 を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_result); // [確認_異常系] - 出力先が nullptr の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        zero_size_result); // [確認_異常系] - 出力先サイズが 0 の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 実行ファイルのパス取得がバッファー不足を報告することの確認
TEST(processTest, ExecutablePathReportsSmallBuffer)
{
    // Arrange
    char path[1] = {'x'};

    // Pre-Assert

    // Act
    int result = cplat_process_get_executable_path(
        path, sizeof(path)); // [手順] - 1 バイトの出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        result); // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(
        '\0',
        path[0]); // [確認_異常系] - path[0] が '\0' であること。(バッファー不足時に出力先が空文字列であることの確認)
}

#if defined(PLATFORM_WINDOWS)
// 260 バイト超の非 ASCII 実行ファイル パスを取得できることの確認 (Windows)
TEST(processTest, ExecutablePathReturnsNonAsciiPathOver260Bytes)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::wstring wpath = L"C:\\";
    std::string expected = "C:/";
    for (int i = 0; i < 100; ++i)
    {
        wpath += L"\u3042";
        expected += "\xE3\x81\x82";
    }
    wpath += L".exe";
    expected += ".exe";
    char path[PLATFORM_PATH_UTF8_MAX] = {}; // [状態] - 300 バイト超の非 ASCII パスを収容するバッファーを用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [wpath](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                (void)size;
                memcpy(filename, wpath.c_str(), (wpath.size() + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(wpath.size());
            }); // [Pre-Assert確認_正常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - GetModuleFileNameW() から 260 バイト超の非 ASCII パスを返す。

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path,
        sizeof(
            path)); // [手順] - PLATFORM_PATH_UTF8_MAX の出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(expected.c_str(), path); // [確認_正常系] - path が期待する UTF-8 パスと一致すること。
}

// MAX_PATH を超える長い実行ファイル パスを取得できることの確認 (Windows)
TEST(processTest, ExecutablePathReturnsPathOverMaxPath)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::wstring wpath = L"\\\\?\\C:\\" + std::wstring(300u, L'a') + L".exe";
    std::string expected = "//?/C:/" + std::string(300u, 'a') + ".exe";
    char path[1024] = {}; // [状態] - 300 文字超の長いパスを収容する 1024 バイトの出力先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [wpath](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                (void)size;
                memcpy(filename, wpath.c_str(), (wpath.size() + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(wpath.size());
            }); // [Pre-Assert確認_正常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - GetModuleFileNameW() から \\?\ 付きの 300 文字超パスを返す。

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path, sizeof(path)); // [手順] - 1024 バイトの出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(expected.c_str(), path); // [確認_正常系] - path が正規化済みパスと一致すること。
}

// 長いパスに対し呼び出し元の出力先が不足する場合に BUFFER_TOO_SMALL が返ることの確認 (Windows)
TEST(processTest, ExecutablePathReturnsBufferTooSmallForCallerBufferWindows)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::wstring wpath = L"\\\\?\\C:\\" + std::wstring(300u, L'a') + L".exe";
    char path[64] = {'x'}; // [状態] - 300 文字超のパスが収まらない 64 バイトの出力先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [wpath](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                (void)size;
                memcpy(filename, wpath.c_str(), (wpath.size() + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(wpath.size());
            }); // [Pre-Assert確認_異常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - GetModuleFileNameW() から 300 文字超のパスを返す。

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path, sizeof(path)); // [手順] - 容量不足の出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        actual_ret); // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ('\0', path[0]); // [確認_異常系] - path[0] が '\0' であること。
}

// 中間バッファーの確保失敗時に OUT_OF_MEMORY を返すことの確認 (Windows)
TEST(processTest, ExecutablePathReportsOutOfMemory)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char path[PLATFORM_PATH_UTF8_MAX] = {'x'};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
                                    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path,
        sizeof(path)); // [手順] - cplat_malloc() が失敗する状態で cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ('\0', path[0]); // [確認_異常系] - path[0] が '\0' であること。
}
#endif /* PLATFORM_WINDOWS */

#if defined(PLATFORM_LINUX)
// mock 化した getpid() の戻り値が cplat_process_get_pid へそのまま伝播することの確認
TEST(processTest, GetsPidPropagatesMockedGetpid)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, getpid(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(4321))); // [Pre-Assert確認_正常系] - getpid() が 1 回呼び出されること。
                                                     // [Pre-Assert手順] - getpid() から pid 4321 を返す。

    // Act
    uint32_t result = cplat_process_get_pid(); // [手順] - cplat_process_get_pid() を呼び出す。

    // Assert
    EXPECT_EQ(
        4321U,
        result); // [確認_正常系] - cplat_process_get_pid() の戻り値が 4321U であること。(mock 化した getpid() の戻り値がそのまま返ることの確認)
}
#elif defined(PLATFORM_WINDOWS)
// mock 化した GetCurrentProcessId() の戻り値が cplat_process_get_pid へそのまま伝播することの確認
TEST(processTest, GetsPidPropagatesMockedGetCurrentProcessId)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetCurrentProcessId(_, _, _))
        .WillOnce(Return(
            static_cast<DWORD>(4321))); // [Pre-Assert確認_正常系] - GetCurrentProcessId() が 1 回呼び出されること。
                                        // [Pre-Assert手順] - GetCurrentProcessId() から pid 4321 を返す。

    // Act
    uint32_t result = cplat_process_get_pid(); // [手順] - cplat_process_get_pid() を呼び出す。

    // Assert
    EXPECT_EQ(
        4321U,
        result); // [確認_正常系] - cplat_process_get_pid() の戻り値が 4321U であること。(mock 化した GetCurrentProcessId() の戻り値がそのまま返ることの確認)
}
#endif /* PLATFORM_ */

// 同じスレッドから繰り返し取得した TID が一致することの確認
TEST(processTest, GetsTidReturnsSameValueInSameThread)
{
    // Arrange

    // Pre-Assert

    // Act
    uint32_t first_tid = cplat_process_get_tid();  // [手順] - cplat_process_get_tid() を呼び出す。
    uint32_t second_tid = cplat_process_get_tid(); // [手順] - 同じスレッドから cplat_process_get_tid() を再度呼び出す。

    // Assert
    EXPECT_NE(
        0U,
        first_tid); // [確認_正常系] - 1 回目の cplat_process_get_tid() の戻り値が 0U 以外であること。(取得した TID が 0 でないことの確認)
    EXPECT_EQ(
        first_tid,
        second_tid); // [確認_正常系] - 2 回目の cplat_process_get_tid() の戻り値が 1 回目の cplat_process_get_tid() の戻り値と一致すること。(同じスレッドからの 2 回の取得結果が一致することの確認)
}

// 別のスレッドから取得した TID が、呼び出し元のスレッドの TID と異なることの確認
TEST(processTest, GetsTidDiffersBetweenThreads)
{
    // Arrange
    uint32_t worker_tid = 0U; // [状態] - 別スレッドで取得する TID の格納先を 0 にする。

    // Pre-Assert

    // Act
    std::thread worker(get_tid_in_thread,
                       &worker_tid); // [手順] - 別のスレッドから cplat_process_get_tid() を呼び出す。
    worker.join();
    uint32_t current_tid =
        cplat_process_get_tid(); // [手順] - 呼び出し元のスレッドから cplat_process_get_tid() を呼び出す。

    // Assert
    EXPECT_NE(
        0U,
        worker_tid); // [確認_正常系] - worker_tid が 0U 以外であること。(別スレッドで取得した TID が 0 でないことの確認)
    EXPECT_NE(
        current_tid,
        worker_tid); // [確認_正常系] - worker_tid が current_tid 以外であること。(別スレッドの TID が呼び出し元のスレッドの TID と異なることの確認)
}

#if defined(PLATFORM_LINUX)
// 最初のスレッドの TID が PID と一致することの確認
TEST(processTest, GetsTidMatchesPidOnInitialThread)
{
    // Arrange

    // Pre-Assert

    // Act
    uint32_t tid = cplat_process_get_tid(); // [手順] - 最初のスレッドから cplat_process_get_tid() を呼び出す。
    uint32_t pid = cplat_process_get_pid(); // [手順] - cplat_process_get_pid() を呼び出す。

    // Assert
    EXPECT_EQ(
        pid,
        tid); // [確認_正常系] - cplat_process_get_tid() の戻り値が cplat_process_get_pid() の戻り値と一致すること。(Linux の最初のスレッドで TID が PID と一致することの確認)
}
#endif /* PLATFORM_ */

#if defined(PLATFORM_LINUX)
// 実行ファイルのパス取得が readlink の OS エラーを共通結果へ変換することの確認
TEST(processTest, ExecutablePathReportsReadlinkFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char path[PLATFORM_PATH_MAX] = {'x'};
    errno = EACCES;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), _, _))
        .WillOnce(Return(static_cast<ssize_t>(
            -1))); // [Pre-Assert確認_異常系] - readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
                   // [Pre-Assert手順] - readlink() から -1 を返す。

    // Act
    int result = cplat_process_get_executable_path(
        path,
        sizeof(
            path)); // [手順] - readlink() が EACCES で失敗する状態で cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_PERMISSION_DENIED,
        result); // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(
        '\0',
        path[0]); // [確認_異常系] - path[0] が '\0' であること。(readlink() 失敗時に出力先が空文字列であることの確認)
}

// readlink が容量と等しい長さを返した場合に不足を検出し、容量未満では成功することの確認
TEST(processTest, ExecutablePathReportsReadlinkLengthOverflow)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char truncated_path[8] = {'x'};
    char fit_path[8] = {'x'};
    char zero_path[8] = {'x'};
    char one_byte[1] = {'x'};

    // Pre-Assert
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), truncated_path, sizeof(truncated_path)))
        .WillOnce(Invoke(
            [](const char *, int, const char *, const char *, char *buf, size_t bufsiz) -> ssize_t
            {
                EXPECT_EQ(8U, bufsiz); // [Pre-Assert確認_異常系] - bufsiz が 8U であること。
                std::memcpy(buf, "/usr/bin", 8U);
                return 8;
            })); // [Pre-Assert確認_異常系] - truncated_path に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - readlink() から、8 バイトを書き込んで 8 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), fit_path, sizeof(fit_path)))
        .WillOnce(Invoke(
            [](const char *, int, const char *, const char *, char *buf, size_t bufsiz) -> ssize_t
            {
                EXPECT_EQ(8U, bufsiz); // [Pre-Assert確認_正常系] - bufsiz が 8U であること。
                std::memcpy(buf, "/a/tool", 7U);
                return 7;
            })); // [Pre-Assert確認_正常系] - fit_path に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - readlink() から、"/a/tool" の 7 バイトを書き込んで 7 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), zero_path, sizeof(zero_path)))
        .WillOnce(Return(static_cast<ssize_t>(
            0))); // [Pre-Assert確認_異常系] - zero_path に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
                  // [Pre-Assert手順] - readlink() から 0 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), one_byte, sizeof(one_byte)))
        .WillOnce(Invoke(
            [](const char *, int, const char *, const char *, char *buf, size_t bufsiz) -> ssize_t
            {
                EXPECT_EQ(1U, bufsiz); // [Pre-Assert確認_異常系] - bufsiz が 1U であること。
                buf[0] = '/';
                return 1;
            })); // [Pre-Assert確認_異常系] - one_byte に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - readlink() から、1 バイトを書き込んで 1 を返す。

    // Act
    int rc_truncated = cplat_process_get_executable_path(
        truncated_path,
        sizeof(
            truncated_path)); // [手順] - 容量 8 で切り詰めが起きる状態の cplat_process_get_executable_path() を呼び出す。
    int rc_fit = cplat_process_get_executable_path(
        fit_path,
        sizeof(fit_path)); // [手順] - 容量 8 で 7 文字が収まる状態の cplat_process_get_executable_path() を呼び出す。
    int rc_zero = cplat_process_get_executable_path(
        zero_path,
        sizeof(zero_path)); // [手順] - readlink() が 0 を返す状態の cplat_process_get_executable_path() を呼び出す。
    int rc_one = cplat_process_get_executable_path(
        one_byte,
        sizeof(one_byte)); // [手順] - 容量 1 の出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        rc_truncated); // [確認_異常系] - 容量 8 で 8 返却時の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(
        '\0',
        truncated_path
            [0]); // [確認_異常系] - truncated_path[0] が '\0' であること。(切り詰め失敗時に先頭が NUL であることの確認)
    EXPECT_EQ(
        CPLAT_OK,
        rc_fit); // [確認_正常系] - 容量 8 で 7 文字書込み時の cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        "/a/tool",
        fit_path); // [確認_正常系] - fit_path が "/a/tool" であること。(NUL 終端された 7 文字のパスが返ることの確認)
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        rc_zero); // [確認_異常系] - readlink() が 0 を返す時の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        '\0',
        zero_path[0]); // [確認_異常系] - zero_path[0] が '\0' であること。(0 返却失敗時に先頭が NUL であることの確認)
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        rc_one); // [確認_異常系] - 容量 1 で 1 返却時の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(
        '\0',
        one_byte[0]); // [確認_異常系] - one_byte[0] が '\0' であること。(容量 1 の失敗時に先頭が NUL であることの確認)
}

// argv の NULL、空文字列を process_start が拒否することの確認
TEST(processTest, RejectsInvalidArgumentVectors)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char empty_arg0[] = "";
    char *null_first_argv[] = {nullptr};
    char *empty_argv[] = {empty_arg0, nullptr};

    // Pre-Assert

    // Act
    options.argv = nullptr;
    int null_argv_result = cplat_process_start(
        &options, &process); // [手順] - argv 自体が nullptr の options を指定して cplat_process_start() を呼び出す。
    options.argv = null_first_argv;
    int null_first_result = cplat_process_start(
        &options, &process); // [手順] - argv[0] が nullptr の options を指定して cplat_process_start() を呼び出す。
    options.argv = empty_argv;
    int empty_first_result = cplat_process_start(
        &options, &process); // [手順] - argv[0] が空文字列の options を指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_argv_result); // [確認_異常系] - argv が nullptr の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_first_result); // [確認_異常系] - argv[0] が nullptr の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        empty_first_result); // [確認_異常系] - argv[0] が空文字列の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - process が nullptr であること。(不正な argv で process が nullptr のままであることの確認)
}

// 環境変数上書きの形式が不正な場合に process_start が拒否することの確認
TEST(processTest, RejectsInvalidEnvironmentOverride)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char invalid_override[] = "INVALID_ENVIRONMENT_ENTRY";
    char *overrides[] = {invalid_override, nullptr};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    options.argv = argv;
    options.env_overrides = overrides; // [状態] - '=' を含まない不正な環境変数上書きを指定する。

    // Pre-Assert

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - 不正な環境変数上書きを指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              result); // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - process が nullptr であること。(不正な環境変数上書きで process が nullptr のままであることの確認)
}

// プロセス ハンドル確保に失敗した場合に process_start が失敗することの確認
TEST(processTest, StartReportsProcessAllocationFailure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    options.argv = argv;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は nullptr を返す。

    // Act
    int result = cplat_process_start(
        &options, &process); // [手順] - process ハンドルの確保が失敗する状態で cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              result); // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - process が nullptr であること。(確保失敗時に process が nullptr のままであることの確認)
}

// fork が失敗した場合に process_start が失敗することの確認
TEST(processTest, StartReportsForkFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    options.argv = argv;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(-1))); // [Pre-Assert確認_異常系] - fork() が 1 回呼び出されること。
                                                   // [Pre-Assert手順] - fork() から -1 を返す。

    // Act
    int result =
        cplat_process_start(&options, &process); // [手順] - fork() が失敗する状態で cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              result);           // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(nullptr, process); // [確認_異常系] - fork() 失敗時の process が nullptr であること。
}

// 待機が終了コードとシグナル終了を分類し、割り込みを再試行することの確認
TEST(processTest, WaitMapsExitStatesAndRetriesEintr)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *normal_process =
        cplat_internal_process_adopt_native(123); // [状態] - pid 123 の process を用意する。
    cplat_process *signaled_process =
        cplat_internal_process_adopt_native(124); // [状態] - pid 124 の process を用意する。
    int normal_status = 7 << 8;
    int signaled_status = SIGTERM;
    int normal_exit_code = 0;
    int signaled_exit_code = 0;
    ASSERT_NE(
        nullptr,
        normal_process); // [状態確認] - pid 123 の cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(
        nullptr,
        signaled_process); // [状態確認] - pid 124 の cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    errno = EINTR;         // [状態] - 1 回目の waitpid() が EINTR を返す状態とする。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 123, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 123 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 124, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 124 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 123, _, WNOHANG))
        .WillOnce(Invoke(
            [normal_status](const char *, const int, const char *, pid_t, int *st, int)
            {
                *st = normal_status;
                errno = EINTR;
                return static_cast<pid_t>(-1);
            }))
        .WillOnce(
            DoAll(SetArgPointee<4>(normal_status),
                  Return(static_cast<pid_t>(
                      123)))); // [Pre-Assert確認_正常系] - waitpid() が 123、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は EINTR を設定して -1、2 回目は終了ステータス 7 を設定して 123 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 124, _, WNOHANG))
        .WillOnce(
            DoAll(SetArgPointee<4>(signaled_status),
                  Return(static_cast<pid_t>(
                      124)))); // [Pre-Assert確認_正常系] - waitpid() が 124、WNOHANG を指定して 1 回呼び出されること。
                               // [Pre-Assert手順] - waitpid() から、SIGTERM 終了ステータスを設定して 124 を返す。

    // Act
    int normal_wait = cplat_process_wait(
        normal_process,
        cplat_test_timespan_infinity()); // [手順] - EINTR 後に正常終了する process を指定して cplat_process_wait() を呼び出す。
    int normal_get = cplat_process_get_exit_code(
        normal_process,
        &normal_exit_code); // [手順] - 正常終了した process の終了コードを確認するため、process を指定して cplat_process_get_exit_code() を呼び出す。
    int signaled_wait = cplat_process_wait(
        signaled_process,
        cplat_test_timespan_infinity()); // [手順] - シグナル終了する process を指定して cplat_process_wait() を呼び出す。
    int signaled_get = cplat_process_get_exit_code(
        signaled_process,
        &signaled_exit_code); // [手順] - シグナル終了した process を指定して cplat_process_get_exit_code() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              normal_wait); // [確認_正常系] - 1 回目の EINTR 後の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        normal_get); // [確認_正常系] - 正常終了 process の cplat_process_get_exit_code() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        7,
        normal_exit_code); // [確認_正常系] - normal_exit_code が 7 であること。(正常終了 process の終了コードが 7 であることの確認)
    EXPECT_EQ(
        CPLAT_OK,
        signaled_wait); // [確認_正常系] - シグナル終了 process の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        signaled_get); // [確認_正常系] - シグナル終了 process の cplat_process_get_exit_code() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        -1,
        signaled_exit_code); // [確認_正常系] - signaled_exit_code が -1 であること。(シグナル終了 process の終了コードが -1 であることの確認)

    // Cleanup
    cplat_process_dispose(normal_process);
    cplat_process_dispose(signaled_process);
}

// waitpid の OS エラーを未知エラーへ変換することの確認
TEST(processTest, WaitReportsWaitpidFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *process = cplat_internal_process_adopt_native(125); // [状態] - pid 125 の process を用意する。
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 125, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 125 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 125, _, WNOHANG))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, pid_t, int *, int)
            {
                errno = EFAULT;
                return static_cast<pid_t>(-1);
            })); // [Pre-Assert確認_異常系] - waitpid() が 125、WNOHANG を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - waitpid() から EFAULT を設定して -1 を返す。

    // Act
    int result = cplat_process_wait(
        process,
        cplat_test_timespan_infinity()); // [手順] - waitpid() が失敗する状態で cplat_process_wait() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              result); // [確認_異常系] - cplat_process_wait() の戻り値が CPLAT_ERR_UNKNOWN であること。

    // Cleanup
    cplat_process_dispose(process);
}

// terminate の kill 失敗を未知エラーへ変換することの確認
TEST(processTest, TerminateReportsKillFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process *process = cplat_internal_process_adopt_native(126); // [状態] - pid 126 の process を用意する。
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    errno = ESRCH;      // [状態] - terminate 対象が存在せず kill() が失敗する状態とする。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, kill(_, _, _, 126, SIGKILL))
        .WillOnce(Return(-1)); // [Pre-Assert確認_異常系] - kill() が 126、SIGKILL を指定して 1 回呼び出されること。
                               // [Pre-Assert手順] - kill() から -1 を返す。

    // Act
    int result =
        cplat_process_terminate(process); // [手順] - kill() が失敗する状態で cplat_process_terminate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              result); // [確認_異常系] - cplat_process_terminate() の戻り値が CPLAT_ERR_UNKNOWN であること。

    // Cleanup
    cplat_process_dispose(process);
}

// process API が NULL、負値、終了前の状態を拒否することの確認
TEST(processTest, RejectsInvalidWaitAndExitArguments)
{
    // Arrange
    cplat_process *process = cplat_internal_process_adopt_native(127); // [状態] - pid 127 の process を用意する。
    int exit_code = 0;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert

    // Act
    int null_indefinite_wait = cplat_process_wait(
        nullptr,
        cplat_test_timespan_infinity()); // [手順] - process に nullptr を指定して cplat_process_wait() を呼び出す。
    int null_wait = cplat_process_wait(
        nullptr,
        cplat_test_timespan_zero()); // [手順] - process に nullptr を指定して cplat_process_wait() を呼び出す。
    int negative_wait =
        cplat_process_wait(process, cplat_test_timespan_from_milliseconds(
                                        -1)); // [手順] - 負の timeout を指定して cplat_process_wait() を呼び出す。
    int null_exit_process = cplat_process_get_exit_code(
        nullptr, &exit_code); // [手順] - process に nullptr を指定して cplat_process_get_exit_code() を呼び出す。
    int null_exit_output = cplat_process_get_exit_code(
        process, nullptr); // [手順] - 出力先に nullptr を指定して cplat_process_get_exit_code() を呼び出す。
    int running_exit = cplat_process_get_exit_code(
        process, &exit_code); // [手順] - 待機前の process を指定して cplat_process_get_exit_code() を呼び出す。
    int null_terminate = cplat_process_terminate(
        nullptr); // [手順] - process に nullptr を指定して cplat_process_terminate() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_indefinite_wait); // [確認_異常系] - nullptr process の cplat_process_wait() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_wait); // [確認_異常系] - nullptr process の cplat_process_wait() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        negative_wait); // [確認_異常系] - 負の timeout の cplat_process_wait() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_exit_process); // [確認_異常系] - nullptr process の cplat_process_get_exit_code() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_exit_output); // [確認_異常系] - nullptr 出力先の cplat_process_get_exit_code() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        running_exit); // [確認_異常系] - 実行中 process の cplat_process_get_exit_code() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_terminate); // [確認_異常系] - nullptr process の cplat_process_terminate() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。

    // Cleanup
    cplat_process_dispose(process);
    cplat_process_dispose(nullptr);
}

    #if defined(PLATFORM_LINUX)

// Linux の環境変数補助関数がキー境界、上書き、容量不足を処理することの確認
TEST(processTest, environment_helpers_handle_keys_and_capacity)
{
    // Arrange
    char *old_entry = strdup("KEY=old");
    char *envp[3] = {old_entry, nullptr, nullptr};
    char replace_entry[] = "KEY=new";
    char add_entry[] = "OTHER=value";
    char overflow_entry[] = "THIRD=value";
    char override_one[] = "PATH=/custom/bin";
    char override_two[] = "CPLAT_PROCESS_TEST_HELPER=helper";
    char *overrides[] = {override_one, override_two, nullptr};
    char invalid_override[] = "INVALID_HELPER_ENTRY";
    char *invalid_overrides[] = {invalid_override, nullptr};

    // Pre-Assert

    // Act
    size_t key_len = test_process_env_key_len(
        "KEY=value"); // [手順] - 環境変数エントリ "KEY=value" を指定して test_process_env_key_len() を呼び出す。
    size_t no_key_len = test_process_env_key_len(
        "KEY"); // [手順] - 区切りを持たないエントリ "KEY" を指定して test_process_env_key_len() を呼び出す。
    int matching_key = test_process_env_key_matches(
        "KEY=value", "KEY", 3U); // [手順] - 一致するキーを指定して test_process_env_key_matches() を呼び出す。
    int prefix_key = test_process_env_key_matches(
        "KEY=value", "KE", 2U); // [手順] - 接頭辞だけのキーを指定して test_process_env_key_matches() を呼び出す。
    int different_key = test_process_env_key_matches(
        "KEY=value", "OTHER", 5U); // [手順] - 異なるキーを指定して test_process_env_key_matches() を呼び出す。
    int replace_result = test_process_set_env_entry(
        envp, 3U, replace_entry); // [手順] - 既存キーのエントリを指定して test_process_set_env_entry() を呼び出す。
    int add_result = test_process_set_env_entry(
        envp, 3U, add_entry); // [手順] - 新しいキーのエントリを指定して test_process_set_env_entry() を呼び出す。
    int overflow_result = test_process_set_env_entry(
        envp, 3U,
        overflow_entry); // [手順] - 容量超過となるエントリを指定して test_process_set_env_entry() を呼び出す。
    char **built_env = test_process_build_environment(
        overrides); // [手順] - 上書きを指定して test_process_build_environment() を呼び出す。
    char **invalid_env = test_process_build_environment(
        invalid_overrides); // [手順] - 不正な上書きを指定して test_process_build_environment() を呼び出す。
    const char *updated_value = test_process_find_env_value(
        envp, "KEY"); // [手順] - 上書き後のキー "KEY" を指定して test_process_find_env_value() を呼び出す。
    const char *missing_value = test_process_find_env_value(
        envp, "MISSING"); // [手順] - 存在しないキー "MISSING" を指定して test_process_find_env_value() を呼び出す。

    // Assert
    EXPECT_EQ(
        3U,
        key_len); // [確認_正常系] - "KEY=value" に対する test_process_env_key_len() の戻り値が 3U であること。(KEY の長さが 3 であることの確認)
    EXPECT_EQ(
        0U, no_key_len); // [確認_異常系] - no_key_len が 0U であること。(区切りなしエントリの長さが 0 であることの確認)
    EXPECT_EQ(
        1,
        matching_key); // [確認_正常系] - 一致するキーに対する test_process_env_key_matches() の戻り値が 1 であること。(一致するキーと判定されることの確認)
    EXPECT_EQ(0, prefix_key); // [確認_異常系] - prefix_key が 0 であること。(接頭辞だけのキーが不一致であることの確認)
    EXPECT_EQ(0, different_key); // [確認_異常系] - different_key が 0 であること。(異なるキーが不一致であることの確認)
    EXPECT_EQ(0,
              replace_result); // [確認_正常系] - replace_result が 0 であること。(既存キーの上書きが成功することの確認)
    EXPECT_EQ(0, add_result);  // [確認_正常系] - add_result が 0 であること。(新しいキーの追加が成功することの確認)
    EXPECT_EQ(
        -1, overflow_result); // [確認_異常系] - overflow_result が -1 であること。(容量超過の追加が失敗することの確認)
    EXPECT_STREQ(
        "new",
        updated_value); // [確認_正常系] - "KEY" を探した test_process_find_env_value() の戻り値が "new" であること。(上書き後の KEY が "new" であることの確認)
    EXPECT_EQ(
        static_cast<const char *>(nullptr),
        missing_value); // [確認_異常系] - "MISSING" を探した test_process_find_env_value() の戻り値が nullptr と一致すること。(未登録キーが nullptr であることの確認)
    ASSERT_NE(
        static_cast<char **>(nullptr),
        built_env); // [確認_正常系] - 上書きを適用した test_process_build_environment() の戻り値が nullptr 以外であること。(環境配列が生成されることの確認)
    EXPECT_STREQ(
        "/custom/bin",
        test_process_find_env_value(
            built_env,
            "PATH")); // [確認_正常系] - "PATH" を探した test_process_find_env_value() の戻り値が "/custom/bin" であること。(PATH が上書きされることの確認)
    EXPECT_STREQ(
        "helper",
        test_process_find_env_value(
            built_env,
            "CPLAT_PROCESS_TEST_HELPER")); // [確認_正常系] - "CPLAT_PROCESS_TEST_HELPER" を探した test_process_find_env_value() の戻り値が "helper" であること。(追加した環境変数が検索できることの確認)
    EXPECT_EQ(
        static_cast<char **>(nullptr),
        invalid_env); // [確認_異常系] - 不正な上書きを指定した test_process_build_environment() の戻り値が nullptr と一致すること。(不正な上書きで nullptr が返ることの確認)

    // Cleanup
    test_process_free_envp(built_env);
}

// Linux の子プロセス標準入出力設定が各モードと OS エラーを分類することの確認
TEST(processTest, child_stdio_helpers_handle_modes_and_errors)
{
    // Arrange
    NiceMock<Mock_fcntl> mock_fcntl;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_stdio spec = {};
    cplat_process_options options = {};

    // Pre-Assert
    EXPECT_CALL(mock_fcntl, open(_, _, _, _, _, _))
        .WillOnce(Return(10))
        .WillOnce(Return(13))
        .WillOnce(Return(-1)); // [Pre-Assert確認_正常系] - open() が 3 回呼び出されること。
                               // [Pre-Assert手順] - open() から 1 回目は 10、2 回目は 13、3 回目は -1 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 10, STDIN_FILENO))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - dup2() が 10、STDIN_FILENO を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - dup2() から、STDIN 向けに 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 10))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が 10 を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から、fd 10 に対して 0 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 13, STDOUT_FILENO))
        .WillOnce(
            Return(-1)); // [Pre-Assert確認_異常系] - dup2() が 13、STDOUT_FILENO を指定して 1 回呼び出されること。
                         // [Pre-Assert手順] - dup2() から、null デバイス向けに -1 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 13))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が 13 を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から、fd 13 に対して 0 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 11, STDOUT_FILENO))
        .WillOnce(
            Return(-1)); // [Pre-Assert確認_異常系] - dup2() が 11、STDOUT_FILENO を指定して 1 回呼び出されること。
                         // [Pre-Assert手順] - dup2() から、ネイティブ ハンドル 11 に対して -1 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 12, STDERR_FILENO))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - dup2() が 12、STDERR_FILENO を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - dup2() から、STDERR 向けに 0 を返す。

    // Act
    int inherit_result = test_process_setup_child_stdio_one(
        &spec, STDIN_FILENO,
        O_RDONLY); // [手順] - 継承モードを指定して test_process_setup_child_stdio_one() を呼び出す。
    spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    int null_result = test_process_setup_child_stdio_one(
        &spec, STDIN_FILENO,
        O_RDONLY); // [手順] - null デバイスへ接続するモードを指定して test_process_setup_child_stdio_one() を呼び出す。
    int null_dup_failure_result = test_process_setup_child_stdio_one(
        &spec, STDOUT_FILENO,
        O_WRONLY); // [手順] - dup2() が失敗する状態で null デバイスへ接続するモードを指定して test_process_setup_child_stdio_one() を呼び出す。
    int null_open_result = test_process_setup_child_stdio_one(
        &spec, STDOUT_FILENO,
        O_WRONLY); // [手順] - open() が失敗する状態で null デバイスへ接続するモードを指定して test_process_setup_child_stdio_one() を呼び出す。
    spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    spec.native_handle = -1;
    int invalid_handle_result = test_process_setup_child_stdio_one(
        &spec, STDOUT_FILENO,
        O_WRONLY); // [手順] - 負のネイティブ ハンドルを指定して test_process_setup_child_stdio_one() を呼び出す。
    spec.native_handle = 11;
    int dup_failure_result = test_process_setup_child_stdio_one(
        &spec, STDOUT_FILENO,
        O_WRONLY); // [手順] - dup2() が失敗する状態でネイティブ ハンドルを指定して test_process_setup_child_stdio_one() を呼び出す。
    spec.native_handle = 12;
    int native_result = test_process_setup_child_stdio_one(
        &spec, STDERR_FILENO,
        O_WRONLY); // [手順] - ネイティブ ハンドルを指定して test_process_setup_child_stdio_one() を呼び出す。
    int invalid_mode_value = 99;
    spec.mode = static_cast<cplat_process_stdio_mode>(invalid_mode_value);
    int invalid_mode_result = test_process_setup_child_stdio_one(
        &spec, STDERR_FILENO,
        O_WRONLY); // [手順] - 不正な標準入出力モードを指定して test_process_setup_child_stdio_one() を呼び出す。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    int all_inherit_result = test_process_setup_child_stdio(
        &options); // [手順] - 3 標準ストリームを継承する設定を指定して test_process_setup_child_stdio() を呼び出す。

    // Assert
    EXPECT_EQ(0, inherit_result); // [確認_正常系] - inherit_result が 0 であること。(継承モードが成功することの確認)
    EXPECT_EQ(0, null_result); // [確認_正常系] - null_result が 0 であること。(null デバイス接続が成功することの確認)
    EXPECT_EQ(
        -1,
        null_dup_failure_result); // [確認_異常系] - null_dup_failure_result が -1 であること。(null デバイスの dup2() が失敗することの確認)
    EXPECT_EQ(
        -1,
        null_open_result); // [確認_異常系] - null_open_result が -1 であること。(null デバイスの open() が失敗することの確認)
    EXPECT_EQ(
        -1,
        invalid_handle_result); // [確認_異常系] - invalid_handle_result が -1 であること。(負のハンドルが拒否されることの確認)
    EXPECT_EQ(-1,
              dup_failure_result); // [確認_異常系] - dup_failure_result が -1 であること。(dup2() が失敗することの確認)
    EXPECT_EQ(
        0,
        native_result); // [確認_正常系] - native_result が 0 であること。(ネイティブ ハンドル接続が成功することの確認)
    EXPECT_EQ(
        -1,
        invalid_mode_result); // [確認_異常系] - invalid_mode_result が -1 であること。(不正モードが拒否されることの確認)
    EXPECT_EQ(
        0,
        all_inherit_result); // [確認_正常系] - all_inherit_result が 0 であること。(全ストリーム継承が成功することの確認)
}

// Linux の PATH 探索の errno 優先度、空区間、打ち切り、候補長、実 OS の権限不足の確認
TEST(processTest, exec_path_helper_handles_empty_segments_and_errno_rules)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    std::vector<std::string> trail_paths;
    std::vector<std::string> lead_paths;
    std::vector<std::string> mid_paths;
    std::vector<std::string> empty_path_calls;
    std::vector<std::string> unset_path_calls;
    std::vector<std::string> slash_paths;
    char tool_arg[] = "tool";
    char empty_arg[] = "";
    char slash_arg[] = "/custom/tool";
    char too_long_name[NAME_MAX + 2] = {};
    char path_trail[] = "PATH=/a:";
    char path_lead[] = "PATH=:/a";
    char path_mid[] = "PATH=/a::/b";
    char empty_path[] = "PATH=";
    std::memset(too_long_name, 'x', sizeof(too_long_name) - 1U);
    too_long_name[sizeof(too_long_name) - 1U] = '\0';

    char *tool_argv[] = {tool_arg, nullptr};
    char *empty_argv[] = {empty_arg, nullptr};
    char *slash_argv[] = {slash_arg, nullptr};
    char *long_name_argv[] = {too_long_name, nullptr};
    char *env_trail[] = {path_trail, nullptr};
    char *env_lead[] = {path_lead, nullptr};
    char *env_mid[] = {path_mid, nullptr};
    char *env_empty[] = {empty_path, nullptr};
    char *env_unset[] = {nullptr};

    int empty_errno = 0;
    int long_name_errno = 0;
    int slash_errno = 0;

    // Pre-Assert
    {
        testing::InSequence seq;
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/custom/tool"), _, _))
            .WillOnce(Invoke(
                [&slash_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    slash_paths.push_back(path);
                    errno = ENOEXEC;
                    return -1;
                })); // [Pre-Assert確認_異常系] - execve() が "/custom/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOEXEC を設定して -1 を返す。

        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/a/tool"), _, _))
            .WillOnce(Invoke(
                [&trail_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    trail_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 末尾の空区間の 1 件目として execve() が "/a/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("./tool"), _, _))
            .WillOnce(Invoke(
                [&trail_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    trail_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 末尾の空区間の 2 件目として execve() が "./tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。

        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("./tool"), _, _))
            .WillOnce(Invoke(
                [&lead_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    lead_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 先頭の空区間の 1 件目として execve() が "./tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/a/tool"), _, _))
            .WillOnce(Invoke(
                [&lead_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    lead_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 先頭の空区間の 2 件目として execve() が "/a/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。

        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/a/tool"), _, _))
            .WillOnce(Invoke(
                [&mid_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    mid_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 途中の空区間の 1 件目として execve() が "/a/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("./tool"), _, _))
            .WillOnce(Invoke(
                [&mid_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    mid_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 途中の空区間の 2 件目として execve() が "./tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/b/tool"), _, _))
            .WillOnce(Invoke(
                [&mid_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    mid_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 途中の空区間の 3 件目として execve() が "/b/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。

        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/bin/tool"), _, _))
            .WillOnce(Invoke(
                [&empty_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    empty_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 空の PATH の 1 件目として execve() が "/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/usr/bin/tool"), _, _))
            .WillOnce(Invoke(
                [&empty_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    empty_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 空の PATH の 2 件目として execve() が "/usr/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。

        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/bin/tool"), _, _))
            .WillOnce(Invoke(
                [&unset_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    unset_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - PATH 未設定の 1 件目として execve() が "/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/usr/bin/tool"), _, _))
            .WillOnce(Invoke(
                [&unset_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    unset_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_異常系] - PATH 未設定の 2 件目として execve() が "/usr/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
                     // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
    }

    // Act
    errno = 0;
    test_process_exec_with_path(
        empty_argv, nullptr); // [手順] - 空文字列の argv[0] を指定して test_process_exec_with_path() を呼び出す。
    empty_errno = errno;

    errno = 0;
    test_process_exec_with_path(
        long_name_argv,
        nullptr); // [手順] - NAME_MAX 超の argv[0] を指定して test_process_exec_with_path() を呼び出す。
    long_name_errno = errno;

    errno = 0;
    test_process_exec_with_path(
        slash_argv, nullptr); // [手順] - '/' を含む argv[0] を指定して test_process_exec_with_path() を呼び出す。
    slash_errno = errno;

    test_process_exec_with_path(
        tool_argv, env_trail); // [手順] - 末尾が空区間の PATH を指定して test_process_exec_with_path() を呼び出す。
    test_process_exec_with_path(
        tool_argv, env_lead); // [手順] - 先頭が空区間の PATH を指定して test_process_exec_with_path() を呼び出す。
    test_process_exec_with_path(
        tool_argv, env_mid); // [手順] - 途中が空区間の PATH を指定して test_process_exec_with_path() を呼び出す。
    test_process_exec_with_path(
        tool_argv, env_empty); // [手順] - 空文字列の PATH を指定して test_process_exec_with_path() を呼び出す。
    test_process_exec_with_path(
        tool_argv, env_unset); // [手順] - PATH 未設定の環境を指定して test_process_exec_with_path() を呼び出す。

    // Assert
    EXPECT_EQ(
        ENOENT,
        empty_errno); // [確認_異常系] - empty_errno が ENOENT であること。(空文字列の argv[0] で ENOENT になることの確認)
    EXPECT_EQ(
        ENAMETOOLONG,
        long_name_errno); // [確認_異常系] - long_name_errno が ENAMETOOLONG であること。(NAME_MAX 超の argv[0] で ENAMETOOLONG になることの確認)
    EXPECT_EQ(
        1U,
        slash_paths
            .size()); // [確認_正常系] - slash_paths.size() の戻り値が 1U であること。(直接指定で 1 回だけ試行されることの確認)
    EXPECT_EQ(
        ENOEXEC,
        slash_errno); // [確認_異常系] - slash_errno が ENOEXEC であること。(直接指定時の errno が維持されることの確認)
    ASSERT_EQ(
        2U,
        trail_paths
            .size()); // [確認_正常系] - trail_paths.size() の戻り値が 2U であること。(末尾の空区間で 2 候補試行されることの確認)
    EXPECT_EQ("/a/tool", trail_paths[0]); // [確認_正常系] - trail_paths[0] が "/a/tool" であること。
    EXPECT_EQ("./tool", trail_paths[1]);  // [確認_正常系] - trail_paths[1] が "./tool" であること。
    ASSERT_EQ(
        2U,
        lead_paths
            .size()); // [確認_正常系] - lead_paths.size() の戻り値が 2U であること。(先頭の空区間で 2 候補試行されることの確認)
    EXPECT_EQ("./tool", lead_paths[0]);  // [確認_正常系] - lead_paths[0] が "./tool" であること。
    EXPECT_EQ("/a/tool", lead_paths[1]); // [確認_正常系] - lead_paths[1] が "/a/tool" であること。
    ASSERT_EQ(
        3U,
        mid_paths
            .size()); // [確認_正常系] - mid_paths.size() の戻り値が 3U であること。(途中の空区間で 3 候補試行されることの確認)
    EXPECT_EQ("/a/tool", mid_paths[0]); // [確認_正常系] - mid_paths[0] が "/a/tool" であること。
    EXPECT_EQ("./tool", mid_paths[1]);  // [確認_正常系] - mid_paths[1] が "./tool" であること。
    EXPECT_EQ("/b/tool", mid_paths[2]); // [確認_正常系] - mid_paths[2] が "/b/tool" であること。
    ASSERT_EQ(
        2U,
        empty_path_calls
            .size()); // [確認_正常系] - empty_path_calls.size() の戻り値が 2U であること。(空の PATH で既定パス 2 候補が試行されることの確認)
    EXPECT_EQ("/bin/tool", empty_path_calls[0]); // [確認_正常系] - empty_path_calls[0] が "/bin/tool" であること。
    EXPECT_EQ("/usr/bin/tool",
              empty_path_calls[1]); // [確認_正常系] - empty_path_calls[1] が "/usr/bin/tool" であること。
    ASSERT_EQ(
        2U,
        unset_path_calls
            .size()); // [確認_正常系] - unset_path_calls.size() の戻り値が 2U であること。(PATH 未設定で既定パス 2 候補が試行されることの確認)
    EXPECT_EQ("/bin/tool", unset_path_calls[0]); // [確認_正常系] - unset_path_calls[0] が "/bin/tool" であること。
    EXPECT_EQ("/usr/bin/tool",
              unset_path_calls[1]); // [確認_正常系] - unset_path_calls[1] が "/usr/bin/tool" であること。
}

// Linux の PATH 探索で EACCES 保持、継続可能な errno、即座に打ち切る errno、全区間超過を確認するテスト
TEST(processTest, exec_path_helper_reports_eacces_and_immediate_errors)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    std::vector<std::string> called_paths;
    char tool_arg[] = "tool";
    char *tool_argv[] = {tool_arg, nullptr};
    char path_ab[] = "PATH=/a:/b";
    char *env_ab[] = {path_ab, nullptr};

    // EACCES の後に ENOENT でも EACCES
    // Pre-Assert
    {
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = EACCES;
                    return -1;
                }))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_正常系] - execve() が 2 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に 1 回目は EACCES、2 回目は ENOENT を設定して、毎回 -1 を返す。

        // Act
        test_process_exec_with_path(
            tool_argv, env_ab); // [手順] - PATH に /a と /b を指定して test_process_exec_with_path() を呼び出す。

        // Assert
        EXPECT_EQ(2U, called_paths.size()); // [確認_正常系] - called_paths.size() の戻り値が 2U であること。
        EXPECT_EQ(EACCES, errno);           // [確認_異常系] - errno が EACCES であること。
    }

    // ENOENT の後に EACCES でも EACCES
    // Pre-Assert_2
    {
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                }))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = EACCES;
                    return -1;
                })); // [Pre-Assert確認_正常系] - execve() が 2 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に 1 回目は ENOENT、2 回目は EACCES を設定して、毎回 -1 を返す。

        // Act_2
        test_process_exec_with_path(
            tool_argv, env_ab); // [手順] - PATH に /a と /b を指定して test_process_exec_with_path() を呼び出す。

        // Assert_2
        EXPECT_EQ(2U, called_paths.size()); // [確認_正常系] - called_paths.size() の戻り値が 2U であること。
        EXPECT_EQ(EACCES, errno);           // [確認_異常系] - errno が EACCES であること。
    }

    // ENOEXEC と ETXTBSY は探索を打ち切り /bin/sh を起動しない
    // Pre-Assert_3
    for (int stop_errno : {ENOEXEC, ETXTBSY})
    {
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(Invoke(
                [&called_paths, &stop_errno](const char *, int, const char *, const char *p, char *const *,
                                             char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = stop_errno;
                    return -1;
                })); // [Pre-Assert確認_正常系 回数=2] - execve() が 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に stop_errno を設定して -1 を返す。

        // Act_3
        test_process_exec_with_path(
            tool_argv, env_ab); // [手順] - PATH に /a と /b を指定して test_process_exec_with_path() を呼び出す。

        // Assert_3
        ASSERT_EQ(1U, called_paths.size());    // [確認_正常系 回数=2] - called_paths.size() の戻り値が 1U であること。
        EXPECT_EQ("/a/tool", called_paths[0]); // [確認_正常系 回数=2] - called_paths[0] が "/a/tool" であること。
        EXPECT_EQ(stop_errno, errno);          // [確認_異常系 回数=2] - errno が stop_errno と一致すること。
    }

    // ENOTDIR / ESTALE / ENODEV / ETIMEDOUT は次候補へ継続する
    // Pre-Assert_4
    {
        char path_five[] = "PATH=/a:/b:/c:/d:/e";
        char *env_five[] = {path_five, nullptr};
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOTDIR;
                    return -1;
                }))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ESTALE;
                    return -1;
                }))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENODEV;
                    return -1;
                }))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ETIMEDOUT;
                    return -1;
                }))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_正常系] - execve() が 5 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に 1 回目は ENOTDIR、2 回目は ESTALE、3 回目は ENODEV、4 回目は ETIMEDOUT、5 回目は ENOENT を設定して、毎回 -1 を返す。

        // Act_4
        test_process_exec_with_path(
            tool_argv,
            env_five); // [手順] - PATH に /a から /e までの 5 区間を指定して test_process_exec_with_path() を呼び出す。

        // Assert_4
        EXPECT_EQ(5U, called_paths.size()); // [確認_正常系] - called_paths.size() の戻り値が 5U であること。
        EXPECT_EQ(ENOENT, errno);           // [確認_異常系] - errno が ENOENT であること。
    }

    // 全区間超過は ENAMETOOLONG、一部超過は残りの候補の結果
    // Pre-Assert_5
    {
        std::string huge_dir(PLATFORM_PATH_MAX + 16U, 'd');
        std::string all_huge = "PATH=" + huge_dir + ":" + huge_dir;
        char *env_all_huge[] = {const_cast<char *>(all_huge.c_str()), nullptr};
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系] - execve() が呼び出されないこと。

        // Act_5
        test_process_exec_with_path(
            tool_argv,
            env_all_huge); // [手順] - PATH に PLATFORM_PATH_MAX を超える 2 区間を指定して test_process_exec_with_path() を呼び出す。

        // Assert_5
        EXPECT_EQ(ENAMETOOLONG, errno); // [確認_異常系] - errno が ENAMETOOLONG であること。

        // Pre-Assert_6
        std::string mixed = "PATH=" + huge_dir + ":/b";
        char *env_mixed[] = {const_cast<char *>(mixed.c_str()), nullptr};
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/b/tool"), _, _))
            .WillOnce(Invoke(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                })); // [Pre-Assert確認_正常系] - "/b/tool" と等しい文字列を指定して execve() が 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。

        // Act_6
        test_process_exec_with_path(
            tool_argv,
            env_mixed); // [手順] - PATH に PLATFORM_PATH_MAX を超える区間と /b を指定して test_process_exec_with_path() を呼び出す。

        // Assert_6
        EXPECT_EQ(1U, called_paths.size()); // [確認_正常系] - called_paths.size() の戻り値が 1U であること。
        EXPECT_EQ(ENOENT, errno);           // [確認_異常系] - errno が ENOENT であること。
    }
}

// 実 OS 上で PATH 先頭に実行権限のないファイルがある場合に errno=13 (EACCES) と終了コード 127 が出ることの確認 (Linux 非 root)
TEST(processTest, real_process_start_reports_eacces_when_candidate_lacks_exec_permission)
{
    // Arrange
    if (::geteuid() == 0)
    {
        GTEST_SKIP() << "root では実行権限の不足を再現できないため省略します。";
    }

    char tmp_dir[] = "/tmp/cplat_exec_perm_XXXXXX";
    ASSERT_NE(nullptr, ::mkdtemp(tmp_dir)); // [状態] - 一時ディレクトリを作成する。
    // [状態確認] - mkdtemp() の戻り値が nullptr 以外であること。
    std::string dir_str(tmp_dir);
    std::string script_path = dir_str + "/noexec_tool";
    {
        int fd = ::open(script_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
        ASSERT_GE(fd, 0); // [状態確認] - fd が 0 以上であること。
        (void)::close(fd);
    }

    int err_pipe[2] = {-1, -1};
    ASSERT_EQ(0, ::pipe(err_pipe)); // [状態] - パイプを生成する。
    // [状態確認] - pipe() の戻り値が 0 であること。

    std::string path_env = "PATH=" + dir_str + ":/nonexistent_bin";
    char cmd_name[] = "noexec_tool";
    char *argv[] = {cmd_name, nullptr};
    char *env_overrides[] = {const_cast<char *>(path_env.c_str()), nullptr};

    cplat_process_options options = {};
    options.argv = argv;
    options.env_overrides = env_overrides;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    options.stderr_spec.native_handle = err_pipe[1];

    // Pre-Assert

    // Act
    int exit_code = 0;
    int run_rc = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(5000), &exit_code);
    (void)::close(err_pipe[1]);
    std::string stderr_output;
    char buf[256];
    ssize_t n = 0;
    while ((n = ::read(err_pipe[0], buf, sizeof(buf))) > 0)
    {
        stderr_output.append(buf, static_cast<size_t>(n));
    }
    (void)::close(err_pipe[0]);
    (void)::unlink(script_path.c_str());
    (void)::rmdir(tmp_dir);

    // Assert
    EXPECT_EQ(CPLAT_OK, run_rc); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        127,
        exit_code); // [確認_異常系] - exit_code が 127 であること。(実行権限のない候補を見つけた場合に終了コード 127 になることの確認)
    EXPECT_NE(
        std::string::npos,
        stderr_output.find(
            "errno=13")); // [確認_異常系] - "errno=13" を探した stderr_output.find() の戻り値が std::string::npos 以外であること。(標準エラー出力に EACCES の errno=13 が含まれることの確認)
}

// Linux の有限待機が deadline 到達時に timeout を返すことの確認
TEST(processTest, wait_reports_timeout_at_finite_deadline)
{
    // Arrange
    NiceMock<Mock_sys_wait> mock_sys_wait;
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process *process = cplat_internal_process_adopt_native(128); // [状態] - pid 128 の process を用意する。
    cplat_monotonic_time first = {};
    cplat_monotonic_time second = {};
    int clock_count = 0;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    first.tv_sec = 1;
    second.tv_sec = 2;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 128, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 128 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(2)
        .WillRepeatedly(Invoke(
            [&clock_count, first, second](cplat_monotonic_time *arg)
            {
                *arg = (clock_count++ == 0) ? first : second;
                return CPLAT_OK;
            })); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が開始時と残り時間確認時に呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、1 回目は 1 秒、2 回目は 2 秒を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 128, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(
            0))); // [Pre-Assert確認_正常系] - waitpid() が 128、WNOHANG を指定して 1 回呼び出されること。
                  // [Pre-Assert手順] - waitpid() から未終了を示す 0 を返す。

    // Act
    int result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(
                     500)); // [手順] - 終了しないプロセスと有限の待機時間を指定して cplat_process_wait() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の有限待機が期限前にスリープしてから終了を検出することの確認
TEST(processTest, wait_sleeps_before_finite_deadline_and_detects_exit)
{
    // Arrange
    NiceMock<Mock_sys_wait> mock_sys_wait;
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process *process = cplat_internal_process_adopt_native(131); // [状態] - pid 131 の process を用意する。
    cplat_monotonic_time now = {};
    int status = 4 << 8;
    int exit_code = 0;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    now.tv_sec = 1;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 131, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 131 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(2)
        .WillRepeatedly(Invoke(
            [now](cplat_monotonic_time *arg)
            {
                *arg = now;
                return CPLAT_OK;
            })); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が開始時と残り時間確認時に呼び出されること。
                 // [Pre-Assert手順] - cplat_monotonic_time_now() から 1 秒を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 131, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(
            DoAll(SetArgPointee<4>(status),
                  Return(static_cast<pid_t>(
                      131)))); // [Pre-Assert確認_正常系] - waitpid() が 131、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了を示す 0、2 回目は終了ステータス 4 を設定して 131 を返す。
    EXPECT_CALL(mock_unistd, usleep(_, _, _, 1000U))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - usleep() が 1000U を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - usleep() から 0 を返す。

    // Act
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(
                     500)); // [手順] - 期限前のプロセスと有限の待機時間を指定して cplat_process_wait() を呼び出す。
    int exit_result = cplat_process_get_exit_code(
        process, &exit_code); // [手順] - 終了コードの出力先を指定して cplat_process_get_exit_code() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result); // [確認_正常系] - cplat_process_get_exit_code() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(4, exit_code); // [確認_正常系] - exit_code が 4 であること。(子プロセスの終了コードが 4 であることの確認)

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の環境変数補助関数が不正エントリとメモリ確保失敗を処理することの確認
TEST(processTest, environment_helpers_report_invalid_and_allocation_failures)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char *envp[] = {nullptr, nullptr};
    char invalid_entry[] = "INVALID";
    char valid_entry[] = "KEY=value";
    char *invalid_overrides[] = {invalid_entry, nullptr};
    int set_result;
    char **invalid_result;
    char **calloc_result;
    char **duplicate_result;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
                                    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr))
        .WillOnce(DoDefault()); // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。

    // Act
    set_result = test_process_set_env_entry(
        envp, 2U,
        valid_entry); // [手順] - 環境変数エントリの確保が失敗する状態で test_process_set_env_entry() を呼び出す。
    test_process_free_envp(nullptr); // [手順] - 環境配列に nullptr を指定して test_process_free_envp() を呼び出す。
    invalid_result = test_process_build_environment(
        invalid_overrides); // [手順] - 不正な上書き形式を指定して test_process_build_environment() を呼び出す。
    calloc_result = test_process_build_environment(
        nullptr); // [手順] - 環境配列の確保が失敗する状態で test_process_build_environment() を呼び出す。
    duplicate_result = test_process_build_environment(
        nullptr); // [手順] - 環境エントリの複製が失敗する状態で test_process_build_environment() を呼び出す。

    // Assert
    EXPECT_EQ(-1, set_result); // [確認_異常系] - set_result が -1 であること。(エントリ確保が失敗することの確認)
    EXPECT_EQ(
        static_cast<char **>(nullptr),
        invalid_result); // [確認_異常系] - 不正な上書きを指定した test_process_build_environment() の戻り値が nullptr と一致すること。(不正な上書きで nullptr が返ることの確認)
    EXPECT_EQ(
        static_cast<char **>(nullptr),
        calloc_result); // [確認_異常系] - 環境配列の確保に失敗した test_process_build_environment() の戻り値が nullptr と一致すること。(環境配列の確保失敗で nullptr が返ることの確認)
    EXPECT_EQ(
        static_cast<char **>(nullptr),
        duplicate_result); // [確認_異常系] - 環境エントリの複製に失敗した test_process_build_environment() の戻り値が nullptr と一致すること。(エントリ複製失敗で nullptr が返ることの確認)
}

// Linux の終了済みプロセスに対する待機と終了要求がべき等であることの確認
TEST(processTest, completed_process_wait_and_terminate_are_idempotent)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *process = cplat_internal_process_adopt_native(129); // [状態] - pid 129 の process を用意する。
    int status = 3 << 8;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 129, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 129 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 129, _, WNOHANG))
        .WillOnce(
            DoAll(SetArgPointee<4>(status),
                  Return(static_cast<pid_t>(
                      129)))); // [Pre-Assert確認_正常系] - waitpid() が 129、WNOHANG を指定して 1 回呼び出されること。
                               // [Pre-Assert手順] - waitpid() から、終了ステータス 3 を設定して 129 を返す。

    // Act
    int first_wait = cplat_process_wait(
        process,
        cplat_test_timespan_infinity()); // [手順] - 実行中のプロセスを指定して cplat_process_wait() を呼び出す。
    int second_wait = cplat_process_wait(
        process,
        cplat_test_timespan_infinity()); // [手順] - 終了済みのプロセスを指定して cplat_process_wait() を呼び出す。
    int third_wait = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(
                     100)); // [手順] - 終了済みのプロセスを指定して cplat_process_wait() を呼び出す。
    int terminate_result = cplat_process_terminate(
        process); // [手順] - 終了済みのプロセスを指定して cplat_process_terminate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_wait); // [確認_正常系] - 1 回目の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        second_wait); // [確認_正常系] - 終了済みプロセスに対する 2 回目の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        third_wait); // [確認_正常系] - 終了済みプロセスに対する cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        terminate_result); // [確認_正常系] - 終了済みプロセスの cplat_process_terminate() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の adopt_native がプロセス構造体の確保失敗を返すことの確認
TEST(processTest, adopt_native_reports_allocation_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
                                    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。

    // Act
    cplat_process *process = cplat_internal_process_adopt_native(
        130); // [手順] - プロセス構造体の確保が失敗する状態で pid 130 を指定して cplat_internal_process_adopt_native() を呼び出す。

    // Assert
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - cplat_internal_process_adopt_native() の戻り値が nullptr であること。(確保失敗時に nullptr が返ることの確認)
}

// Linux の run_sync が出力引数と start 失敗を検出することの確認
TEST(processTest, run_sync_rejects_invalid_output_and_start_failure)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    int exit_code = 0;
    options.argv = argv;

    // Pre-Assert

    // Act
    int null_output = cplat_process_run_sync(
        &options, cplat_test_timespan_infinity(),
        nullptr); // [手順] - 終了コード出力先に nullptr を指定して cplat_process_run_sync() を呼び出す。
    int negative_timeout =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(-1),
                               &exit_code); // [手順] - 負の timeout を指定して cplat_process_run_sync() を呼び出す。
    options.argv = nullptr;
    int start_failure =
        cplat_process_run_sync(&options, cplat_test_timespan_infinity(),
                               &exit_code); // [手順] - 不正な options を指定して cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        null_output); // [確認_異常系] - 終了コード出力先が nullptr の cplat_process_run_sync() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        negative_timeout); // [確認_異常系] - 負の timeout の cplat_process_run_sync() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        start_failure); // [確認_異常系] - 不正な options の cplat_process_run_sync() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        nullptr,
        process); // [確認_異常系] - process が nullptr であること。(使用していない process が nullptr のままであることの確認)
}

// Linux の環境変数補助関数が NULL、空配列、上書き失敗を処理することの確認
TEST(processTest, environment_helpers_cover_empty_and_override_failure_paths)
{
    // Arrange
    extern char **environ;
    NiceMock<Mock_cplat> mock_cplat;
    char **saved_environ = environ;
    char *empty_environment[] = {nullptr};
    char valid_override[] = "KEY=value";
    char invalid_entry[] = "INVALID";
    char *overrides[] = {valid_override, nullptr};
    char *empty_envp[] = {nullptr};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
                                    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。

    // Act
    char *null_copy = test_process_string_duplicate(
        nullptr); // [手順] - nullptr を指定して test_process_string_duplicate() を呼び出す。
    int invalid_set = test_process_set_env_entry(
        empty_envp, 1U,
        invalid_entry); // [手順] - '=' がない環境変数を指定して test_process_set_env_entry() を呼び出す。
    const char *null_find = test_process_find_env_value(
        nullptr, "PATH"); // [手順] - 環境配列に nullptr を指定して test_process_find_env_value() を呼び出す。
    const char *empty_find = test_process_find_env_value(
        empty_envp, "PATH"); // [手順] - 空の環境配列を指定して test_process_find_env_value() を呼び出す。
    environ = empty_environment;
    char **override_result = test_process_build_environment(
        overrides); // [手順] - 文字列の確保が失敗する状態で test_process_build_environment() を呼び出す。

    // Assert
    EXPECT_EQ(
        nullptr,
        null_copy); // [確認_異常系] - nullptr に対する test_process_string_duplicate() の戻り値が nullptr であること。
    EXPECT_EQ(-1,
              invalid_set); // [確認_異常系] - invalid_set が -1 であること。(不正形式の環境変数を拒否することの確認)
    EXPECT_EQ(
        nullptr,
        null_find); // [確認_正常系] - nullptr 環境配列で "PATH" を探した test_process_find_env_value() の戻り値が nullptr であること。
    EXPECT_EQ(
        nullptr,
        empty_find); // [確認_正常系] - 空の環境配列で "PATH" を探した test_process_find_env_value() の戻り値が nullptr であること。
    EXPECT_EQ(
        nullptr,
        override_result); // [確認_異常系] - 上書きの文字列確保に失敗した test_process_build_environment() の戻り値が nullptr であること。

    // Cleanup
    environ = saved_environ;
}

// Linux の標準入出力設定が各ストリームの失敗位置を通知することの確認
TEST(processTest, child_stdio_setup_reports_each_stream_failure)
{
    // Arrange
    cplat_process_options options = {};
    set_invalid_stdio_mode(&options.stdin_spec);

    // Pre-Assert

    // Act
    int stdin_result = test_process_setup_child_stdio(
        &options); // [手順] - stdin に不正モードを設定した options を指定して test_process_setup_child_stdio() を呼び出す。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    set_invalid_stdio_mode(&options.stdout_spec);
    int stdout_result = test_process_setup_child_stdio(
        &options); // [手順] - stdout に不正モードを設定した options を指定して test_process_setup_child_stdio() を呼び出す。
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    set_invalid_stdio_mode(&options.stderr_spec);
    int stderr_result = test_process_setup_child_stdio(
        &options); // [手順] - stderr に不正モードを設定した options を指定して test_process_setup_child_stdio() を呼び出す。

    // Assert
    EXPECT_EQ(-1, stdin_result);  // [確認_異常系] - stdin_result が -1 であること。(stdin の設定が失敗することの確認)
    EXPECT_EQ(-1, stdout_result); // [確認_異常系] - stdout_result が -1 であること。(stdout の設定が失敗することの確認)
    EXPECT_EQ(-1, stderr_result); // [確認_異常系] - stderr_result が -1 であること。(stderr の設定が失敗することの確認)
}

// Linux の子プロセス準備が作業ディレクトリ、stdio、exec の失敗を 127 へ変換することの確認
TEST(processTest, child_runner_classifies_each_preparation_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_options options = {};
    char arg0[] = "missing-tool";
    char path_entry[] = "PATH=";
    char current_directory[PLATFORM_PATH_MAX] = {};
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};
    options.argv = argv;
    ASSERT_NE(nullptr, getcwd(current_directory,
                              sizeof(current_directory))); // [状態] - 現在の作業ディレクトリを取得する。
                                                           // [状態確認] - getcwd() の戻り値が nullptr 以外であること。
    options.working_directory = "/cplat/process/directory/does/not/exist";

    // Pre-Assert
    EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
        .WillRepeatedly(Return(-1)); // [Pre-Assert確認_異常系] - execve() が任意の回数呼び出されること。
                                     // [Pre-Assert手順] - execve() から、子プロセス準備中に -1 を返す。

    // Act
    int chdir_result = test_process_run_child(
        &options,
        envp); // [手順] - 存在しない作業ディレクトリを指定した options で test_process_run_child() を呼び出す。
    options.working_directory = nullptr;
    set_invalid_stdio_mode(&options.stdin_spec);
    int stdio_result = test_process_run_child(
        &options, envp); // [手順] - 不正な stdin 設定を指定した options で test_process_run_child() を呼び出す。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    int exec_result = test_process_run_child(
        &options,
        envp); // [手順] - 空の PATH で実在しないコマンドを指定した options で test_process_run_child() を呼び出す。
    options.working_directory = current_directory;
    int chdir_success_result = test_process_run_child(
        &options, envp); // [手順] - 存在する作業ディレクトリを指定した options で test_process_run_child() を呼び出す。

    // Assert
    EXPECT_EQ(
        127,
        chdir_result); // [確認_異常系] - 存在しない作業ディレクトリに対する test_process_run_child() の戻り値が 127 であること。(chdir 失敗を 127 へ変換することの確認)
    EXPECT_EQ(
        127,
        stdio_result); // [確認_異常系] - 不正な stdin 設定に対する test_process_run_child() の戻り値が 127 であること。(stdio 失敗を 127 へ変換することの確認)
    EXPECT_EQ(
        127,
        exec_result); // [確認_異常系] - 空の PATH に対する test_process_run_child() の戻り値が 127 であること。(exec 失敗を 127 へ変換することの確認)
    EXPECT_EQ(
        127,
        chdir_success_result); // [確認_異常系] - 存在する作業ディレクトリに対する test_process_run_child() の戻り値が 127 であること。(chdir 成功後の exec 失敗を 127 へ変換することの確認)
}

// Linux の process start が NULL の出力先を拒否することの確認
TEST(processTest, start_rejects_null_process_output)
{
    // Arrange
    cplat_process_options options = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    options.argv = argv;

    // Pre-Assert

    // Act
    int result = cplat_process_start(
        &options, nullptr); // [手順] - process の出力先に nullptr を指定して cplat_process_start() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        result); // [確認_異常系] - process の出力先が nullptr の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// Linux の無期限待機が未終了状態から終了状態へ遷移することの確認
TEST(processTest, wait_forever_retries_unexpected_nonblocking_result)
{
    // Arrange
    NiceMock<Mock_sys_wait> mock_sys_wait;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process *process = cplat_internal_process_adopt_native(132); // [状態] - pid 132 の process を用意する。
    int status = 0;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 132, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 132 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 132, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(
            DoAll(SetArgPointee<4>(status),
                  Return(static_cast<pid_t>(
                      132)))); // [Pre-Assert確認_正常系] - waitpid() が 132、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了を示す 0、2 回目は終了ステータス 0 を設定して 132 を返す。
    EXPECT_CALL(mock_unistd, usleep(_, _, _, 1000U))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - usleep() が 1000U を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - usleep() から、再試行前に 0 を返す。

    // Act
    int result =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 再試行後の cplat_process_wait() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の期限付き同期実行が時間切れ時に子プロセスを強制終了して CPLAT_ERR_TIMEOUT を返すことの確認
TEST(processTest, run_sync_returns_wait_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    int exit_code = 0;
    int kill_status = SIGKILL;
    options.argv = argv;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(133))); // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
                                                    // [Pre-Assert手順] - fork() から子プロセスの pid 133 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 133, SIGKILL))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - kill() が 133、SIGKILL を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 133, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 133 を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 133, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(DoAll(SetArgPointee<4>(kill_status), Return(static_cast<pid_t>(133))));
    // [Pre-Assert確認_正常系] - waitpid() が 133、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了の 0、2 回目は SIGKILL 終了を設定して 133 を返す。

    // Act
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_zero(),
                               &exit_code); // [手順] - 即時 timeout を指定して cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(
        EXIT_FAILURE,
        exit_code); // [確認_正常系] - exit_code が EXIT_FAILURE であること。(wait timeout 時の終了コードが EXIT_FAILURE のままであることの確認)
}

// Linux の pidfd_open() と poll() による無期限待機および期限付き待機の各分岐の確認
TEST(processTest, pidfd_wait_uses_poll_and_handles_timeout_and_errors)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process *ok_process = cplat_internal_process_adopt_native(140); // [状態] - pid 140 の process を用意する。
    cplat_process *timeout_process =
        cplat_internal_process_adopt_native(141);                           // [状態] - pid 141 の process を用意する。
    cplat_process *err_process = cplat_internal_process_adopt_native(142);  // [状態] - pid 142 の process を用意する。
    cplat_process *busy_process = cplat_internal_process_adopt_native(143); // [状態] - pid 143 の process を用意する。
    cplat_process *expired_process =
        cplat_internal_process_adopt_native(144); // [状態] - pid 144 の process を用意する。
    cplat_monotonic_time clock_start = {};
    cplat_monotonic_time clock_expired = {};
    int status = 9 << 8;
    int exit_code = 0;
    ASSERT_NE(nullptr, ok_process);      // [状態確認] - ok_process が nullptr 以外であること。
    ASSERT_NE(nullptr, timeout_process); // [状態確認] - timeout_process が nullptr 以外であること。
    ASSERT_NE(nullptr, err_process);     // [状態確認] - err_process が nullptr 以外であること。
    ASSERT_NE(nullptr, busy_process);    // [状態確認] - busy_process が nullptr 以外であること。
    ASSERT_NE(nullptr, expired_process); // [状態確認] - expired_process が nullptr 以外であること。
    clock_start.tv_sec = 1;
    clock_expired.tv_sec = 3;

    // Pre-Assert
    {
        testing::InSequence seq;
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 140, 0, _, _, _))
            .WillOnce(Return(
                90L)); // [Pre-Assert確認_正常系] - pidfd_open が pid 140 に対して 1 回呼び出され、fd 90 を返すこと。
        // [Pre-Assert手順] - syscall() から 90 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, -1))
            .WillOnce(Invoke(
                [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
                {
                    EXPECT_EQ(90, fds[0].fd);
                    EXPECT_EQ(POLLIN, fds[0].events);
                    fds[0].revents = POLLIN;
                    return 1;
                })); // [Pre-Assert確認_正常系] - 無期限待機時に poll() が timeout = -1 で呼び出され、1 を返すこと。
        // [Pre-Assert手順] - poll() から、渡された pollfd の fd が 90、events が POLLIN であることを確かめ、revents に POLLIN を設定して 1 を返す。
        EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 140, _, WNOHANG))
            .WillOnce(DoAll(
                SetArgPointee<4>(status),
                Return(static_cast<pid_t>(
                    140)))); // [Pre-Assert確認_正常系] - 140、WNOHANG を指定して waitpid() が 1 回呼び出されること。
        // [Pre-Assert手順] - waitpid() から、出力引数に status を設定して 140 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 90))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 90 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。

        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(
                SetArgPointee<0>(clock_start),
                Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_start を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 141, 0, _, _, _))
            .WillOnce(Return(
                91L)); // [Pre-Assert確認_正常系] - SYS_pidfd_open、141、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 91 を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(
                SetArgPointee<0>(clock_start),
                Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_start を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 500))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 1、500 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から 0 を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(
                SetArgPointee<0>(clock_expired),
                Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_expired を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 91))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 91 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。

        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 142, 0, _, _, _))
            .WillOnce(Return(
                92L)); // [Pre-Assert確認_正常系] - SYS_pidfd_open、142、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 92 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, -1))
            .WillOnce(Invoke(
                [](const char *, const int, const char *, struct pollfd *, nfds_t, int)
                {
                    errno = EIO;
                    return -1;
                })); // [Pre-Assert確認_異常系] - 1、-1 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から、errno に EIO を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 92))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 92 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。

        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 143, 0, _, _, _))
            .WillOnce(Return(
                93L)); // [Pre-Assert確認_正常系] - SYS_pidfd_open、143、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 93 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, -1))
            .WillOnce(Return(1)); // [Pre-Assert確認_正常系] - 1、-1 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から 1 を返す。
        EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 143, _, WNOHANG))
            .WillOnce(Return(static_cast<pid_t>(
                0))); // [Pre-Assert確認_正常系] - 143、WNOHANG を指定して waitpid() が 1 回呼び出されること。
        // [Pre-Assert手順] - waitpid() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 93))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 93 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。

        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(
                SetArgPointee<0>(clock_start),
                Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_start を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 144, 0, _, _, _))
            .WillOnce(Return(
                94L)); // [Pre-Assert確認_正常系] - SYS_pidfd_open、144、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 94 を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(
                SetArgPointee<0>(clock_expired),
                Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_expired を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 0))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 1、0 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から 0 を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(
                SetArgPointee<0>(clock_expired),
                Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_expired を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 94))
            .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 94 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
    }

    // Act
    int ok_wait = cplat_process_wait(
        ok_process, cplat_test_timespan_infinity()); // [手順] - pidfd_open() と poll() で終了する無期限待機を行う。
    int ok_get = cplat_process_get_exit_code(ok_process, &exit_code); // [手順] - 終了コードを取得する。
    int timeout_wait = cplat_process_wait(
        timeout_process, cplat_test_timespan_from_milliseconds(500)); // [手順] - poll() が 0 を返す期限付き待機を行う。
    int err_wait =
        cplat_process_wait(err_process, cplat_test_timespan_infinity()); // [手順] - poll() が EIO を返す待機を行う。
    int busy_wait = cplat_process_wait(
        busy_process, cplat_test_timespan_infinity()); // [手順] - poll() > 0 でも waitpid() が 0 の場合を確認する。
    int expired_wait = cplat_process_wait(
        expired_process,
        cplat_test_timespan_from_milliseconds(500)); // [手順] - poll() 前に期限切れとなる場合を確認する。

    // Assert
    EXPECT_EQ(CPLAT_OK, ok_wait); // [確認_正常系] - cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, ok_get);  // [確認_正常系] - cplat_process_get_exit_code() が CPLAT_OK を返すこと。
    EXPECT_EQ(9, exit_code);      // [確認_正常系] - exit_code が 9 であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              timeout_wait);                // [確認_正常系] - poll() タイムアウト時に CPLAT_ERR_TIMEOUT が返ること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, err_wait); // [確認_異常系] - poll() の EIO 失敗時に CPLAT_ERR_UNKNOWN が返ること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              busy_wait); // [確認_異常系] - waitpid() が CPLAT_ERR_BUSY のときに CPLAT_ERR_UNKNOWN が返ること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, expired_wait); // [確認_正常系] - poll() 前の期限超過で CPLAT_ERR_TIMEOUT が返ること。

    // Cleanup
    cplat_process_dispose(ok_process);
    cplat_process_dispose(timeout_process);
    cplat_process_dispose(err_process);
    cplat_process_dispose(busy_process);
    cplat_process_dispose(expired_process);
}

// Linux の poll() が EINTR で中断された場合に残余時間を再計算して再開することの確認
TEST(processTest, pidfd_wait_retries_eintr_with_remaining_timeout)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process *process = cplat_internal_process_adopt_native(145); // [状態] - pid 145 の process を用意する。
    cplat_monotonic_time t0 = {};
    cplat_monotonic_time t1 = {};
    int clock_calls = 0;
    int status = 5 << 8;
    int exit_code = 0;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    t0.tv_sec = 10;
    t1.tv_sec = 10;
    t1.tv_nsec = 200L * 1000L * 1000L;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 145, 0, _, _, _))
        .WillOnce(Return(
            95L)); // [Pre-Assert確認_正常系] - SYS_pidfd_open、145、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から 95 を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(3)
        .WillRepeatedly(Invoke(
            [&clock_calls, t0, t1](cplat_monotonic_time *ts)
            {
                *ts = (clock_calls++ < 2) ? t0 : t1;
                return CPLAT_OK;
            })); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。(開始時、1 回目の poll() 前、EINTR 後の poll() 前に時刻を取得することの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、1 回目と 2 回目は出力引数に t0、3 回目は出力引数に t1 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 500))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, struct pollfd *, nfds_t, int)
            {
                errno = EINTR;
                return -1;
            })); // [Pre-Assert確認_正常系] - 1 回目の poll() が timeout = 500 で EINTR を返すこと。
    // [Pre-Assert手順] - poll() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 300))
        .WillOnce(Return(1)); // [Pre-Assert確認_正常系] - 2 回目の poll() が残余時間 300 ms で呼び出されること。
    // [Pre-Assert手順] - poll() から 1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 145, _, WNOHANG))
        .WillOnce(
            DoAll(SetArgPointee<4>(status),
                  Return(static_cast<pid_t>(
                      145)))); // [Pre-Assert確認_正常系] - 145、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、出力引数に status を設定して 145 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 95))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 95 を指定して close() が 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。

    // Act
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(500)); // [手順] - poll() の EINTR 再開を経て終了を待機する。
    int get_result = cplat_process_get_exit_code(process, &exit_code);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - EINTR 再開後の cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, get_result);  // [確認_正常系] - cplat_process_get_exit_code() が CPLAT_OK を返すこと。
    EXPECT_EQ(5, exit_code);          // [確認_正常系] - exit_code が 5 であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の waitpid() が ECHILD を返した場合に CPLAT_OK と CPLAT_ERR_NOT_FOUND になることの確認
TEST(processTest, wait_maps_echild_to_ok_and_exit_code_not_found)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *process = cplat_internal_process_adopt_native(146); // [状態] - pid 146 の process を用意する。
    int exit_code = 123;
    ASSERT_NE(nullptr,
              process); // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 146, 0, _, _, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            })); // [Pre-Assert確認_正常系] - SYS_pidfd_open、146、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から、errno に ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 146, _, WNOHANG))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, pid_t, int *, int)
            {
                errno = ECHILD;
                return static_cast<pid_t>(-1);
            })); // [Pre-Assert確認_正常系] - 146、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、errno に ECHILD を設定して -1 を返す。

    // Act
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_infinity()); // [手順] - ECHILD を返す状態で cplat_process_wait() を呼び出す。
    int get_result = cplat_process_get_exit_code(
        process, &exit_code); // [手順] - ECHILD 後の cplat_process_get_exit_code() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - ECHILD の場合に cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(
        CPLAT_ERR_NOT_FOUND,
        get_result); // [確認_正常系] - 終了コード未取得のため cplat_process_get_exit_code() が CPLAT_ERR_NOT_FOUND を返すこと。
    EXPECT_EQ(123, exit_code); // [確認_正常系] - *exit_code_out が書き換えられないこと。

    // Cleanup
    cplat_process_dispose(process);
}

// SIGCHLD を SIG_IGN にした状態で別の子プロセスが動いていても対象プロセスの終了で戻ることの確認
TEST(processTest, wait_succeeds_with_sigchld_ignored_and_other_child_running)
{
    // Arrange
    struct sigaction old_action = {};
    struct SigchldGuard
    {
        struct sigaction *old_ptr;
        ~SigchldGuard()
        {
            if (old_ptr != nullptr)
            {
                sigaction(SIGCHLD, old_ptr, nullptr);
            }
        }
    } guard = {nullptr};

    struct sigaction ign_action = {};
    ign_action.sa_handler = SIG_IGN;
    sigemptyset(&ign_action.sa_mask);
    ASSERT_EQ(0, sigaction(SIGCHLD, &ign_action, &old_action)); // [状態] - SIGCHLD を SIG_IGN に設定する。
    // [状態確認] - sigaction() の戻り値が 0 であること。
    guard.old_ptr = &old_action;

    cplat_process *other_child = nullptr;
    cplat_process *target_child = nullptr;
    char sleep_cmd[] = "/bin/sleep";
    char sleep_arg[] = "5";
    char *sleep_argv[] = {sleep_cmd, sleep_arg, nullptr};
    char sh_cmd[] = "/bin/sh";
    char sh_flag[] = "-c";
    char sh_script[] = "exit 0";
    char *sh_argv[] = {sh_cmd, sh_flag, sh_script, nullptr};
    cplat_process_options other_options = {};
    cplat_process_options target_options = {};
    int exit_code = 77;
    other_options.argv = sleep_argv;
    target_options.argv = sh_argv;

    // Pre-Assert

    // Act
    ASSERT_EQ(CPLAT_OK,
              cplat_process_start(&other_options, &other_child)); // [手順] - 長時間動作する別の子プロセスを起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_process_start(&target_options, &target_child)); // [手順] - すぐ終了する対象の子プロセスを起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    int wait_result = cplat_process_wait(
        target_child, cplat_test_timespan_from_milliseconds(
                          2000)); // [手順] - 別の子プロセスが動作中に cplat_process_wait() で対象を待機する。
    int get_result =
        cplat_process_get_exit_code(target_child, &exit_code); // [手順] - SIG_IGN 環境下で終了コード取得を試みる。

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - 別の子プロセス終了を待たずに対象の終了で CPLAT_OK が返ること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND,
              get_result);    // [確認_正常系] - SIG_IGN による自動回収時は CPLAT_ERR_NOT_FOUND が返ること。
    EXPECT_EQ(77, exit_code); // [確認_正常系] - *exit_code_out が変更されないこと。

    // Cleanup
    (void)cplat_process_terminate(other_child);
    (void)cplat_process_wait(other_child, cplat_test_timespan_from_milliseconds(1000));
    cplat_process_dispose(target_child);
    cplat_process_dispose(other_child);
}

// cplat_process_terminate() が SIGTERM を無視する子プロセスも SIGKILL で終了させることの確認
TEST(processTest, terminate_kills_child_ignoring_sigterm)
{
    // Arrange
    cplat_process *process = nullptr;
    char sh_cmd[] = "/bin/sh";
    char sh_flag[] = "-c";
    char sh_script[] = "trap '' TERM; while true; do /bin/sleep 1; done";
    char *argv[] = {sh_cmd, sh_flag, sh_script, nullptr};
    cplat_process_options options = {};
    int exit_code = 0;
    options.argv = argv;

    // Pre-Assert

    // Act
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process)); // [手順] - SIGTERM を無視する子プロセスを起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    int before_kill = cplat_process_wait(
        process,
        cplat_test_timespan_from_milliseconds(50));     // [手順] - 自発終了しないことを確認するため 50 ms 待機する。
    int term_result = cplat_process_terminate(process); // [手順] - cplat_process_terminate() を呼び出す。
    int wait_result =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() で終了を待機する。
    int get_result = cplat_process_get_exit_code(process, &exit_code); // [手順] - 終了コードを取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, before_kill); // [確認_正常系] - SIGKILL 前は時間切れとなること。
    EXPECT_EQ(CPLAT_OK, term_result);          // [確認_正常系] - cplat_process_terminate() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, wait_result);          // [確認_正常系] - cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, get_result);           // [確認_正常系] - cplat_process_get_exit_code() が CPLAT_OK を返すこと。
    EXPECT_EQ(-1, exit_code);                  // [確認_正常系] - シグナル終了のため exit_code が -1 であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の cplat_process_run_sync() の実プロセス期限切れ、強制終了失敗、強制終了後タイムアウト経路の確認
TEST(processTest, timed_run_sync_handles_terminate_failure_and_post_terminate_timeout)
{
    // Arrange
    cplat_process_options real_options = {};
    char sleep_cmd[] = "/bin/sleep";
    char sleep_arg[] = "5";
    char *sleep_argv[] = {sleep_cmd, sleep_arg, nullptr};
    int real_exit_code = 99;
    real_options.argv = sleep_argv;

    // Pre-Assert

    // Act
    int real_timeout_rc = cplat_process_run_sync(
        &real_options, cplat_test_timespan_from_milliseconds(20),
        &real_exit_code); // [手順] - 実行時間が上限を超える実プロセスへ cplat_process_run_sync() を実行する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              real_timeout_rc); // [確認_正常系] - 期限切れ時に子プロセスを終了し CPLAT_ERR_TIMEOUT が返ること。
    EXPECT_EQ(EXIT_FAILURE, real_exit_code); // [確認_正常系] - exit_code が EXIT_FAILURE であること。

    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    int exit_code = 99;
    options.argv = argv;

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(147)))
        .WillOnce(Return(static_cast<pid_t>(148))); // [Pre-Assert確認_正常系] - fork() が 2 回呼び出されること。
    // [Pre-Assert手順] - fork() から 1 回目は 147、2 回目は 148 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 147, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(
            0))); // [Pre-Assert確認_正常系] - 147、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 0 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 147, SIGKILL))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, pid_t, int)
            {
                errno = EPERM;
                return -1;
            })); // [Pre-Assert確認_正常系] - 147、SIGKILL を指定して kill() が 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から、errno に EPERM を設定して -1 を返す。

    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 148, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(
            0))); // [Pre-Assert確認_正常系] - 148、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 0 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 148, SIGKILL))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 148、SIGKILL を指定して kill() が 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 148, 0, _, _, _))
        .WillOnce(Return(
            98L)); // [Pre-Assert確認_正常系] - SYS_pidfd_open、148、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から 98 を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(
            DoAll(SetArgPointee<0>(cplat_monotonic_time{5, 0}),
                  Return(CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に 1 回目と 2 回目は 1 秒 0 ナノ秒、3 回目は 5 秒 0 ナノ秒を設定して、毎回 CPLAT_OK を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, CPLAT_PROCESS_TERMINATE_WAIT_MS))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - 1、CPLAT_PROCESS_TERMINATE_WAIT_MS を指定して poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 98))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - 98 を指定して close() が 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。

    // Act
    int term_fail_rc = cplat_process_run_sync(
        &options, cplat_test_timespan_zero(),
        &exit_code); // [手順] - タイムアウト後の cplat_process_terminate() が失敗する経路を実行する。
    int post_timeout_rc =
        cplat_process_run_sync(&options, cplat_test_timespan_zero(),
                               &exit_code); // [手順] - 強制終了後の上限待機も時間切れになる経路を実行する。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        term_fail_rc); // [確認_異常系] - cplat_process_terminate() の失敗結果 CPLAT_ERR_UNKNOWN がそのまま返ること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              post_timeout_rc);         // [確認_正常系] - 強制終了後待機が期限切れでも CPLAT_ERR_TIMEOUT が返ること。
    EXPECT_EQ(EXIT_FAILURE, exit_code); // [確認_異常系] - exit_code が EXIT_FAILURE のままであること。
}

    #endif /* PLATFORM_LINUX */
#endif     /* PLATFORM_LINUX */

// 起動した子プロセスの PID の取得で、NULL の引数と PID のないハンドルを拒否することの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-019; uuid=b24a5d16-ebc2-43b9-ae8b-14564c20f2b7
TEST(processTest, GetChildPidRejectsInvalidArguments)
{
    // Arrange
    cplat_process *process = cplat_internal_process_adopt_native(0);
    ASSERT_NE(nullptr, process); // [状態確認] - PID のないハンドルを作れること。
    uint32_t pid = 77U;

    // Act
    int null_process = cplat_process_get_child_pid(nullptr, &pid);   // [手順] - process に nullptr を指定する。
    int null_output = cplat_process_get_child_pid(process, nullptr); // [手順] - 出力先に nullptr を指定する。
    int no_pid = cplat_process_get_child_pid(process, &pid);         // [手順] - PID のないハンドルを指定する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              null_process); // [確認_異常系] - nullptr の process で CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              null_output); // [確認_異常系] - nullptr の出力先で CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, no_pid); // [確認_異常系] - PID のないハンドルで CPLAT_ERR_NOT_FOUND を返すこと。
    EXPECT_EQ(77U, pid);                    // [確認_異常系] - 失敗時に出力先を変更しないこと。

    // Cleanup
    cplat_process_dispose(process);
}

#if defined(PLATFORM_LINUX)
// 起動した子プロセスの PID を、子の終了後も取得できることの確認 (Linux)
// cplat-req: id=CPLAT-RUNTIME-FUNC-019; uuid=b24a5d16-ebc2-43b9-ae8b-14564c20f2b7
TEST(processTest, GetChildPidReturnsStartedChildPid)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    char arg2[] = "exit 0";
    char *argv[] = {arg0, arg1, arg2, nullptr};
    options.argv = argv; // [状態] - 終了コード 0 で終わる argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process)); // [状態確認] - 子プロセスを起動できること。

    // Act
    uint32_t running_pid = 0U;
    int running_rc = cplat_process_get_child_pid(process, &running_pid); // [手順] - 起動直後に PID を取得する。
    ASSERT_EQ(CPLAT_OK, cplat_process_wait(
                            process, cplat_test_timespan_infinity())); // [状態確認] - 子プロセスの終了を待てること。
    uint32_t exited_pid = 0U;
    int exited_rc = cplat_process_get_child_pid(process, &exited_pid); // [手順] - 終了後に PID を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, running_rc);                 // [確認_正常系] - 起動直後の取得が CPLAT_OK を返すこと。
    EXPECT_GT(running_pid, 0U);                      // [確認_正常系] - 有効な PID を返すこと。
    EXPECT_NE(cplat_process_get_pid(), running_pid); // [確認_正常系] - 自プロセスではなく子プロセスの PID であること。
    EXPECT_EQ(CPLAT_OK, exited_rc);                  // [確認_正常系] - 終了後の取得も CPLAT_OK を返すこと。
    EXPECT_EQ(running_pid, exited_pid);              // [確認_正常系] - 終了後も起動時の PID を返すこと。

    // Cleanup
    cplat_process_dispose(process);
}
#elif defined(PLATFORM_WINDOWS)
// NUL デバイスを継承可能なハンドルとして開き、起動した子の PID を返すことの確認 (Windows)
// cplat-req: id=CPLAT-RUNTIME-FUNC-004; uuid=8e487e6c-e4b7-4bea-9c88-51fed6e301fe
// cplat-req: id=CPLAT-RUNTIME-FUNC-019; uuid=b24a5d16-ebc2-43b9-ae8b-14564c20f2b7
TEST(processTest, StartOpensNullDeviceAsInheritableHandle)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x80);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x81);
    HANDLE stdio_handle = reinterpret_cast<HANDLE>(0x90);

    options.argv = argv; // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    EXPECT_CALL(
        mock_cplat,
        CreateFileU(_, _, _,
                    testing::Truly([](LPSECURITY_ATTRIBUTES attributes)
                                   { return (attributes != nullptr) && (attributes->bInheritHandle != FALSE); }),
                    _, _, _))
        .Times(3)
        .WillRepeatedly(Return(stdio_handle));
    // [Pre-Assert確認_正常系] - 継承可能なセキュリティ属性を指定した CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの標準ハンドルを返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                            LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR,
                                            LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                info->hProcess = process_handle;
                info->hThread = thread_handle;
                info->dwProcessId = 1000U;
                info->dwThreadId = 1001U;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ID 1000 のハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。

    // Act
    int result = cplat_process_start(&options, &process); // [手順] - NUL デバイスの標準入出力で起動する。
    uint32_t pid = 0U;
    int pid_rc = cplat_process_get_child_pid(process, &pid); // [手順] - 起動した子の PID を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, pid_rc); // [確認_正常系] - cplat_process_get_child_pid() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1000U, pid);       // [確認_正常系] - 起動時のプロセス ID を返すこと。

    // Cleanup
    cplat_process_dispose(process);
}

// 標準入出力に NUL デバイスを指定した子プロセスを、実際に起動できることの確認 (Windows の再現)
// cplat-req: id=CPLAT-RUNTIME-FUNC-004; uuid=8e487e6c-e4b7-4bea-9c88-51fed6e301fe
TEST(processTest, RunSyncWithNullDeviceStdioSucceeds)
{
    // Arrange
    cplat_process_options options = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char arg1[] = "/c";
    char arg2[] = "exit 3";
    char *argv[] = {arg0, arg1, arg2, nullptr};
    int exit_code = -1;
    options.argv = argv; // [状態] - 終了コード 3 で終わる argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_infinity(),
                                        &exit_code); // [手順] - OS の API を実際に呼んで子を起動する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - NUL デバイスの標準入出力で子を起動し、終了まで待てること。
    EXPECT_EQ(3, exit_code);     // [確認_正常系] - 子の終了コード 3 を返すこと。
}
#endif /* PLATFORM_ */
