/* mock_userenv.h が取り込む Windows SDK の COM 系のヘッダーの byte と std::byte のあいまいさを避ける。 */
#include <cplat/base/macro.h>
#include <cplat/base/platform.h>
#if defined(PLATFORM_WINDOWS)
    #define _HAS_STD_BYTE 0
#endif
#include <cplat/account/account_internal.h>

#include <testfw.h>
#include "../../../cplat_test_process_exit_status.h"
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include <mock_fcntl.h>
#include <mock_poll.h>
#include <mock_unistd.h>
#include <sys/mock_wait.h>

#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result_internal.h>
#include <cplat/crt/path.h>
#include <cplat/runtime/process.h>
#if defined(PLATFORM_WINDOWS)
    #include <cplat/runtime/process_windows.h>
#endif /* PLATFORM_WINDOWS */
#include <cplat/runtime/process_internal.h>
#include <cplat/runtime/process_priority_internal.h>
#include <cplat/runtime/shutdown.h>

#include "process.inject.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

using testing::_;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;
using testing::Truly;

#if defined(PLATFORM_LINUX)
    #include <mock_grp.h>
    #include <fcntl.h>
    #include <sched.h>
    #include <signal.h>
    #include <sys/stat.h>
    #include <sys/syscall.h>
    #include <unistd.h>
    #ifndef SYS_pidfd_open
        #define SYS_pidfd_open 434L
    #endif

/*
 * process_priority_linux.c の代役。子の優先度の設定を syscall() の mock で観測し、失敗を注入できるよう、
 * 製品のコードと同じ呼び出しを mock_syscall() へ渡す。既定では OS の処理を呼び出す。
 */
extern "C" long cplat_internal_sched_setattr(pid_t os_thread_id, cplat_internal_sched_attr *attr)
{
    return mock_syscall(__FILE__, __LINE__, __func__, SYS_sched_setattr, static_cast<intptr_t>(os_thread_id),
                        reinterpret_cast<intptr_t>(attr), 0, 0, 0);
}

extern "C" long cplat_internal_sched_getattr(pid_t os_thread_id, cplat_internal_sched_attr *attr, unsigned int size)
{
    return mock_syscall(__FILE__, __LINE__, __func__, SYS_sched_getattr, static_cast<intptr_t>(os_thread_id),
                        reinterpret_cast<intptr_t>(attr), static_cast<intptr_t>(size), 0, 0);
}

static void set_invalid_stdio_mode(cplat_process_stdio *spec)
{
    int invalid_mode = 99;

    memcpy(&spec->mode, &invalid_mode, sizeof(spec->mode));
}
#elif defined(PLATFORM_WINDOWS)
    #include <mock_userenv.h>
    #include <mock_windows.h>
    #include "../../../cplat_test_wait_timer.h"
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
    // [確認_正常系] - EINVAL に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_result);
    // [確認_正常系] - EACCES に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, permission_result);
    // [確認_正常系] - ETIMEDOUT に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, timeout_result);
    // [確認_正常系] - EBUSY に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_result);
    // [確認_正常系] - ENOMEM に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, memory_result);
    // [確認_正常系] - ENOENT に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, not_found_result);
    // [確認_正常系] - EDOM に対する cplat_internal_result_from_errno() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, other_result);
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
    // [確認_正常系] - ERROR_INSUFFICIENT_BUFFER に対する cplat_internal_result_from_windows_error() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result);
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int status = 7 << 8;

    options.argv = argv; // [状態] - 終了コード 7 を返す argv とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から子プロセスの pid 4242 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _)).WillOnce(Return(static_cast<pid_t>(4242)));
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 4242 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 4242, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 4242、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、終了ステータス 7 を設定して 4242 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 4242, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(4242))));

    // Act
    // [手順] - cplat_process_run_sync() を呼び出す。
    int result = cplat_process_run_sync(&options, cplat_test_timespan_infinity(), &exit_status, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(7)); // [確認_正常系] - exit_status が終了コード 7 の通常の終了であること。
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int status = 0;

    options.argv = argv;
    options.env_overrides =
        env_overrides; // [状態] - 環境変数 CPLAT_PROCESS_TEST_VALUE を "override-value" に上書きする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から子プロセスの pid 4243 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _)).WillOnce(Return(static_cast<pid_t>(4243)));
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 4243 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 4243, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 4243、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、終了ステータス 0 を設定して 4243 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 4243, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(4243))));

    // Act
    // [手順] - 環境変数上書きを指定して cplat_process_run_sync() を呼び出す。
    int result = cplat_process_run_sync(&options, cplat_test_timespan_infinity(), &exit_status, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(0)); // [確認_正常系] - exit_status が終了コード 0 の通常の終了であること。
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int status = 0;

    options.argv = argv; // [状態] - 起動後に未終了として扱う argv とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から子プロセスの pid 4244 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _)).WillOnce(Return(static_cast<pid_t>(4244)));
    // [Pre-Assert確認_正常系] - kill() が 4244、SIGKILL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 4244, SIGKILL)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 4244 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 4244, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 4244、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了を示す 0、2 回目は終了ステータス 0 を設定して 4244 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 4244, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(4244))));

    // Act
    // [手順] - 起動オプションを指定して cplat_process_start() を呼び出す。
    int start_result = cplat_process_start(&options, &process, nullptr, nullptr);
    ASSERT_EQ(CPLAT_OK, start_result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, process);       // [確認_正常系] - process が nullptr 以外であること。

    int wait_result = cplat_process_wait(
        process,
        cplat_test_timespan_zero()); // [手順] - cplat_test_timespan_zero() を指定して cplat_process_wait() を呼び出す。
    int terminate_result = cplat_process_terminate(
        process); // [手順] - 起動済みの子プロセスを指定して cplat_process_terminate() を呼び出す。
    int final_wait =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。

    // [手順] - 終了の値の出力先を指定して cplat_process_get_exit_status() を呼び出す。
    int exit_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    // [確認_正常系] - cplat_test_timespan_zero() の cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, wait_result);
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, final_wait);       // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result);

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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1U、fake_process だけの配列、FALSE、INFINITE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, testing::Pointee(fake_process), FALSE, INFINITE))
        .WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - GetExitCodeProcess() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetExitCodeProcess() から、終了コード 7 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
        .WillOnce(DoAll(SetArgPointee<4>(7), Return(TRUE)));
    // Cleanup の destroy 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE));

    // Act
    int wait_result =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。

    // [手順] - 終了の値の出力先を指定して cplat_process_get_exit_status() を呼び出す。
    int exit_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result);
    EXPECT_THAT(exit_status, ExitedWith(7)); // [確認_正常系] - exit_status が終了コード 7 の通常の終了であること。

    // Cleanup
    cplat_process_dispose(process);
}

// 期限のある待機が、プロセスを先、タイマーを最後に並べて待ち、期限の前なら待ち直し、期限の後に CPLAT_ERR_TIMEOUT を返すことの確認
TEST(processTest, WaitUsesOneTimerUntilDeadline)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x72);
    cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
    std::vector<std::vector<HANDLE>> actual_handles;

    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、4 ミリ秒、10 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(wait_timer_clock({0, 0, 4000000, 10000000}));
    // Cleanup の dispose 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE));
    expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    {
        testing::InSequence sequence;

        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -100000 (10 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-100000), _, _, _, _))
            .WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -60000 (残りの 6 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-60000), _, _, _, _))
            .WillOnce(Return(TRUE));
    }
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 3 回呼び出されること。(期限の後に、待たない確認を 1 回行うことの確認)
    // [Pre-Assert手順] - WaitForMultipleObjects() から、待つハンドルを記録し、無期限の指定では末尾のタイマーの添字、それ以外は WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, _, _, FALSE, _))
        .Times(3)
        .WillRepeatedly(
            [&actual_handles](const char *, const int, const char *, DWORD count, const HANDLE *handles, BOOL,
                              DWORD wait_ms) -> DWORD
            {
                actual_handles.emplace_back(handles, handles + count);
                return (wait_ms == INFINITE) ? (WAIT_OBJECT_0 + count - 1U) : static_cast<DWORD>(WAIT_TIMEOUT);
            });

    // Act
    int actual_ret = cplat_process_wait(
        process,
        cplat_test_timespan_from_milliseconds(10)); // [手順] - 期限 10 ms を指定して cplat_process_wait() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [確認_正常系] - actual_handles が、プロセスとタイマーを 2 回、プロセスだけを 1 回待った内容であること。
    EXPECT_EQ((std::vector<std::vector<HANDLE>>{
                  {fake_process, kFakeWaitTimer}, {fake_process, kFakeWaitTimer}, {fake_process}}),
              actual_handles);

    // Cleanup
    cplat_process_dispose(process);
}

// プロセスの終了と時間切れが同時の場合に、終了コードを返すことの確認
TEST(processTest, WaitPrefersExitedProcessOverDeadline)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x73);
    cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0 を返した後は、期限を過ぎた 1 秒を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_)).Times(3).WillRepeatedly(wait_timer_clock({0, 0, 1000000000}));
    // Cleanup の dispose 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE));
    expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    // [Pre-Assert確認_正常系] - SetWaitableTimer() が kFakeWaitTimer を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, _, _, _, _, _)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 2U を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、時間が過ぎたことを示す末尾のタイマーの添字を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 2U, _, FALSE, INFINITE))
        .WillOnce(Return(WAIT_OBJECT_0 + 1U));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1U、0U を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、期限の後の確認で終了していたことを示す WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, 0U)).WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - GetExitCodeProcess() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetExitCodeProcess() から、終了コード 7 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
        .WillOnce(DoAll(SetArgPointee<4>(7), Return(TRUE)));

    // Act
    int wait_result = cplat_process_wait(
        process,
        cplat_test_timespan_from_milliseconds(10)); // [手順] - 期限 10 ms を指定して cplat_process_wait() を呼び出す。

    // [手順] - 終了の値の出力先を指定して cplat_process_get_exit_status() を呼び出す。
    int exit_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result);
    EXPECT_THAT(exit_status, ExitedWith(7)); // [確認_正常系] - exit_status が終了コード 7 の通常の終了であること。

    // Cleanup
    cplat_process_dispose(process);
}

// タイマーの作成、設定、待機のそれぞれの失敗を返し、対象を変えないため、もう一度待てることの確認
TEST(processTest, WaitReportsTimerFailuresAndCanWaitAgain)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x74);
    cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
    std::vector<int> actual_rets;

    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    for (const WaitTimerFailureParam &failure : kWaitTimerFailures)
    {
        // Pre-Assert
        inject_wait_timer_failure(mock_windows, failure); // [サブ手順参照 名前=waitTimer.inject_failure 回数=3]

        // Act
        // [手順] - 期限 10000 ms を指定して cplat_process_wait() を呼び出す。
        actual_rets.push_back(cplat_process_wait(process, cplat_test_timespan_from_milliseconds(10000)));

        // [確認_正常系 回数=3] - VerifyAndClearExpectations() の戻り値が true であること。(段階ごとの呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_windows));
    }

    // Assert
    for (size_t index = 0U; index < actual_rets.size(); ++index)
    {
        // [確認_異常系 回数=3] - cplat_process_wait() の戻り値が expected_result と一致すること。
        EXPECT_EQ(kWaitTimerFailures[index].expected_result, actual_rets[index]);
    }

    // Pre-Assert_2
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1U、INFINITE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, INFINITE)).WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - GetExitCodeProcess() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetExitCodeProcess() から、終了コード 0 を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
        .WillOnce(DoAll(SetArgPointee<4>(0), Return(TRUE)));
    // Cleanup の dispose 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE));

    // Act_2
    int actual_ret_again = cplat_process_wait(
        process,
        cplat_test_timespan_infinity()); // [手順] - 同じプロセスを指定して、もう一度 cplat_process_wait() を呼び出す。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, actual_ret_again); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    expect_no_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_no_timer]
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1U、fake_process だけの配列、FALSE、0U を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_TIMEOUT を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, testing::Pointee(fake_process), FALSE, 0U))
        .WillOnce(Return(WAIT_TIMEOUT));

    // [Pre-Assert確認_正常系] - TerminateProcess() が fake_process、CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - TerminateProcess() から TRUE を返す。
    EXPECT_CALL(mock_windows, TerminateProcess(_, _, _, fake_process, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1U、fake_process だけの配列、FALSE、INFINITE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, testing::Pointee(fake_process), FALSE, INFINITE))
        .WillOnce(Return(WAIT_OBJECT_0));
    // [Pre-Assert確認_正常系] - GetExitCodeProcess() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetExitCodeProcess() から、CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
        .WillOnce(DoAll(SetArgPointee<4>(CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE), Return(TRUE)));
    // Cleanup の destroy 用
    // [Pre-Assert確認_正常系] - CloseHandle() が fake_process を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillOnce(Return(TRUE));

    // Act
    int wait_result = cplat_process_wait(
        process,
        cplat_test_timespan_zero()); // [手順] - cplat_test_timespan_zero() を指定して cplat_process_wait() を呼び出す。
    int terminate_result = cplat_process_terminate(
        process); // [手順] - 起動済みの子プロセスを指定して cplat_process_terminate() を呼び出す。
    int final_wait =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() を呼び出す。

    // [手順] - 終了の値の出力先を指定して cplat_process_get_exit_status() を呼び出す。
    int exit_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    // [確認_正常系] - cplat_test_timespan_zero() の cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, wait_result);
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, final_wait);       // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result);

    // [確認_正常系] - exit_status が、異常終了の値 CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE の異常終了であること。
    EXPECT_THAT(exit_status, AbnormalWith(CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE));

    // Cleanup
    cplat_process_dispose(process);
}

// 終了済み、または終わる途中の子への強制終了を成功とし、ほかの失敗はそのまま返すことの確認
TEST(processTest, TerminateSucceedsForEndedOrEndingProcess)
{
    // Arrange
    struct terminate_case
    {
        DWORD terminate_error;
        DWORD exit_code;
        DWORD wait_result;
        int expected;
    };
    // [状態] - 終わる途中、終了コードが 259 の終了済み、実行中の権限の不足、アクセス拒否以外の失敗を用意する。
    const std::vector<terminate_case> cases = {
        {ERROR_ACCESS_DENIED, 7U, WAIT_TIMEOUT, CPLAT_OK},
        {ERROR_ACCESS_DENIED, STILL_ACTIVE, WAIT_OBJECT_0, CPLAT_OK},
        {ERROR_ACCESS_DENIED, STILL_ACTIVE, WAIT_TIMEOUT, CPLAT_ERR_UNKNOWN},
        {ERROR_INVALID_HANDLE, 7U, WAIT_OBJECT_0, CPLAT_ERR_UNKNOWN},
    };
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x72);
    std::vector<int> actual;

    for (const terminate_case &item : cases)
    {
        NiceMock<Mock_windows> mock_windows;
        cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
        // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
        ASSERT_NE(nullptr, process);

        // Pre-Assert
        // [Pre-Assert確認_異常系 回数=4] - TerminateProcess() が fake_process、CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - TerminateProcess() から FALSE を返す。
        EXPECT_CALL(mock_windows, TerminateProcess(_, _, _, fake_process, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
            .WillOnce(Return(FALSE));
        // [Pre-Assert確認_異常系 回数=4] - GetLastError() が 1 回呼び出されること。
        // [Pre-Assert手順] - GetLastError() から terminate_error を返す。
        EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(item.terminate_error));
        // [状態] - GetExitCodeProcess() から、exit_code を設定して TRUE を返すように既定動作を設定する。
        ON_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
            .WillByDefault(DoAll(SetArgPointee<4>(item.exit_code), Return(TRUE)));
        // [状態] - WaitForSingleObject() から wait_result を返すように既定動作を設定する。
        ON_CALL(mock_windows, WaitForSingleObject(_, _, _, fake_process, 0U)).WillByDefault(Return(item.wait_result));
        // [状態] - CloseHandle() から TRUE を返すように既定動作を設定する。
        ON_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillByDefault(Return(TRUE));

        // Act
        actual.push_back(
            cplat_process_terminate(process)); // [手順] - 各状態の子を指定して cplat_process_terminate() を呼び出す。

        // Cleanup
        cplat_process_dispose(process);
    }

    // Assert
    for (std::size_t index = 0U; index < cases.size(); ++index)
    {
        // [確認_正常系 回数=4] - cplat_process_terminate() の戻り値が、cases[index] の expected であること。
        EXPECT_EQ(cases[index].expected, actual[index]) << index;
    }
}

// Windows の終了コードから、通常の終了と異常終了を分けることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, WaitClassifiesWindowsExitCodes)
{
    // Arrange
    struct exit_code_case
    {
        DWORD exit_code;
        bool abnormal;
    };

    // [状態] - 通常の終了とみなす 15 個の値と、異常終了とみなす 11 個の値を用意する。
    const std::vector<exit_code_case> cases = {
        {0U, false},          {1U, false},          {3U, false},          {0x7FFFFFFFU, false}, {0x40010003U, false},
        {0x40010004U, true},  {0x40010005U, false}, {0x80000000U, false}, {0x80000001U, true},  {0x80000002U, true},
        {0x80000003U, true},  {0x80000004U, true},  {0x80000005U, false}, {0x80131622U, false}, {0x80131623U, true},
        {0x80131624U, false}, {0xBFFFFFFFU, false}, {0xC0000000U, true},  {0xCFFFFFFFU, true},  {0xD0000000U, false},
        {0xDFFFFFFFU, false}, {0xE0000000U, true},  {0xE0435054U, true},  {0xEFFFFFFFU, true},  {0xF0000000U, false},
        {0xFFFFFFFFU, false},
    };
    HANDLE fake_process = reinterpret_cast<HANDLE>(0x74);
    std::vector<cplat_process_exit_status> actual;

    for (const exit_code_case &item : cases)
    {
        NiceMock<Mock_windows> mock_windows;
        cplat_process *process = cplat_internal_process_adopt_native(reinterpret_cast<intptr_t>(fake_process));
        cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

        // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
        ASSERT_NE(nullptr, process);

        // Pre-Assert
        // [状態] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返すように既定動作を設定する。
        ON_CALL(mock_windows, WaitForMultipleObjects(_, _, _, _, _, _, _)).WillByDefault(Return(WAIT_OBJECT_0));

        // [状態] - GetExitCodeProcess() から、cases の exit_code を設定して TRUE を返すように既定動作を設定する。
        ON_CALL(mock_windows, GetExitCodeProcess(_, _, _, fake_process, _))
            .WillByDefault(DoAll(SetArgPointee<4>(item.exit_code), Return(TRUE)));

        // [状態] - CloseHandle() から TRUE を返すように既定動作を設定する。
        ON_CALL(mock_windows, CloseHandle(_, _, _, fake_process)).WillByDefault(Return(TRUE));

        // Act
        // [手順] - cplat_process_wait() で待ち、cplat_process_get_exit_status() を呼び出す。
        // [状態確認] - cplat_process_wait() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_process_wait(process, cplat_test_timespan_infinity()));

        // [状態確認] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_process_get_exit_status(process, &exit_status));
        actual.push_back(exit_status);

        // Cleanup
        cplat_process_dispose(process);
    }

    // Assert
    for (std::size_t index = 0U; index < cases.size(); ++index)
    {
        const DWORD exit_code = cases[index].exit_code;

        // [確認_正常系 回数=26] - actual[index] が、cases[index] の種別であり、終了コードまたは異常終了の値に exit_code を持つこと。
        EXPECT_THAT(actual[index],
                    cases[index].abnormal ? AbnormalWith(exit_code) : ExitedWith(static_cast<int>(exit_code)))
            << std::hex << exit_code;
    }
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
    // [Pre-Assert確認_正常系] - CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの標準ハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).Times(3).WillRepeatedly(Return(stdio_handle));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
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
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));

    // Act
    // [手順] - CreateProcessW() が成功する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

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
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE stdio_handle = reinterpret_cast<HANDLE>(0x91);

    options.argv = argv; // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの標準ハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).Times(3).WillRepeatedly(Return(stdio_handle));
    // [Pre-Assert確認_異常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_FILE_NOT_FOUND を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(ERROR_FILE_NOT_FOUND));
    // [Pre-Assert確認_異常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_異常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));

    // Act
    // [手順] - CreateProcessW() が失敗する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage); // [確認_異常系] - 段階が EXECUTE であること。
    // [確認_異常系] - 詳細のコードが ERROR_FILE_NOT_FOUND であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_FILE_NOT_FOUND), detail.code);
    // [確認_異常系] - process が nullptr であること。(CreateProcessW() 失敗時に process が nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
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
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準入力ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(stdin_source));
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_OUTPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準出力ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE)).WillOnce(Return(stdout_source));
    // [Pre-Assert確認_正常系] - GetStdHandle() が STD_ERROR_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準エラー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_ERROR_HANDLE)).WillOnce(Return(stderr_source));
    // [Pre-Assert確認_正常系] - GetCurrentProcess() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcess() から現在プロセスのダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetCurrentProcess(_, _, _)).Times(3).WillRepeatedly(Return(current_process));
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、stdin_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後の標準入力ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stdin_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(
            [stdin_dup](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                        DWORD)
            {
                *target = stdin_dup;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、stdout_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後の標準出力ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stdout_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(
            [stdout_dup](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                         DWORD)
            {
                *target = stdout_dup;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、stderr_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後の標準エラー ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stderr_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(
            [stderr_dup](const char *, const int, const char *, HANDLE, HANDLE, HANDLE, LPHANDLE target, DWORD, BOOL,
                         DWORD)
            {
                *target = stderr_dup;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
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
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));

    // Act
    // [手順] - 親の標準ハンドルを継承する設定を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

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
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE current_process = reinterpret_cast<HANDLE>(0x50);
    HANDLE stdin_source = reinterpret_cast<HANDLE>(0x10);

    options.argv = argv;                                    // [状態] - cmd.exe を起動する argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;  // [状態] - stdin を親ハンドル継承とする。
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stdout を親ハンドル継承とする。
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_INHERIT; // [状態] - stderr を親ハンドル継承とする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetStdHandle() が STD_INPUT_HANDLE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から親の標準入力ハンドルを返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, STD_INPUT_HANDLE)).WillOnce(Return(stdin_source));
    // [Pre-Assert確認_異常系] - GetCurrentProcess() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcess() から現在プロセスのダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetCurrentProcess(_, _, _)).WillOnce(Return(current_process));
    // [Pre-Assert確認_異常系] - DuplicateHandle() が current_process、stdin_source、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から FALSE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, current_process, stdin_source, current_process, _, 0U, TRUE,
                                              DUPLICATE_SAME_ACCESS))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_INVALID_HANDLE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(ERROR_INVALID_HANDLE));

    // Act
    // [手順] - DuplicateHandle() が失敗する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_STDIO, stage); // [確認_異常系] - 段階が STDIO であること。
    // [確認_異常系] - 詳細のコードが ERROR_INVALID_HANDLE であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_INVALID_HANDLE), detail.code);
    // [確認_異常系] - process が nullptr であること。(DuplicateHandle() 失敗時に process が nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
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
    // [Pre-Assert確認_異常系] - GetStdHandle() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetStdHandle() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_windows, GetStdHandle(_, _, _, _)).Times(3).WillRepeatedly(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_異常系] - DuplicateHandle() が呼び出されないこと。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_正常系] - CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの null device ハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).Times(3).WillRepeatedly(Return(null_handle));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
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
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));

    // Act
    // [手順] - 無効な標準ハンドルを継承する設定を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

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
    // [Pre-Assert確認_正常系] - GetCurrentProcess() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcess() から現在プロセスのダミー ハンドルを返す。
    EXPECT_CALL(mock_windows, GetCurrentProcess(_, _, _)).Times(3).WillRepeatedly(Return(current_process));
    // [Pre-Assert確認_正常系] - DuplicateHandle() が current_process、native_handle、current_process、0U、TRUE、DUPLICATE_SAME_ACCESS を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製後のハンドルを設定して TRUE を返す。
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
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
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
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));

    // Act
    // [手順] - native_handle を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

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
    // [手順] - options に nullptr を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(nullptr, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
    // [確認_異常系] - process が nullptr であること。(ハンドルが nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
}

// 実行ファイルのパスを取得できることの確認
TEST(processTest, GetsExecutablePath)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_unistd> mock_unistd;
    const char kResolvedPath[] = "/opt/cplat/processTest";
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif /* PLATFORM_ */

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - readlink() から、解決済みパスを書き込んでその長さを返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), _, _))
        .WillOnce(
            [](const char *, int, const char *, const char *, char *buf, size_t size) -> ssize_t
            {
                const char resolved[] = "/opt/cplat/processTest";
                size_t len = sizeof(resolved) - 1U;
                (void)size;
                memcpy(buf, resolved, len);
                return static_cast<ssize_t>(len);
            });
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleFileNameW() から、モジュール パスを書き込んでその長さを返す。
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                const wchar_t resolved[] = L"C:\\opt\\cplat\\processTest.exe";
                size_t len = wcslen(resolved);
                (void)size;
                memcpy(filename, resolved, (len + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(len);
            });
#endif /* PLATFORM_ */

    // Act
    int result = cplat_process_get_executable_path(
        path,
        sizeof(path)); // [手順] - 十分な容量のバッファーを指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
#if defined(PLATFORM_LINUX)
    EXPECT_STREQ(kResolvedPath, path); // [確認_正常系] - path が "/opt/cplat/processTest" であること。
#elif defined(PLATFORM_WINDOWS)
    // [確認_正常系] - path[0] が '\0' 以外であること。(取得した実行ファイルのパスが空文字列でないことの確認)
    EXPECT_NE('\0', path[0]);
    // [確認_正常系] - "processTest" を探した strstr() の戻り値が nullptr 以外であること。(パスに "processTest" が含まれることの確認)
    EXPECT_NE(nullptr, strstr(path, "processTest"));
#endif /* PLATFORM_ */
}

// 実行ファイルのパス取得が不正な出力引数を拒否することの確認
TEST(processTest, ExecutablePathRejectsInvalidOutputArguments)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};

    // Pre-Assert

    // Act
    int null_result = cplat_process_get_executable_path(
        nullptr, sizeof(path)); // [手順] - 出力先に nullptr を指定して cplat_process_get_executable_path() を呼び出す。
    int zero_size_result = cplat_process_get_executable_path(
        path, 0); // [手順] - 出力先サイズに 0 を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    // [確認_異常系] - 出力先が nullptr の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_result);
    // [確認_異常系] - 出力先サイズが 0 の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);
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
    // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result);
    // [確認_異常系] - path[0] が '\0' であること。(バッファー不足時に出力先が空文字列であることの確認)
    EXPECT_EQ('\0', path[0]);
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
    char path[PLATFORM_PATH_UTF8_SIZE] = {}; // [状態] - 300 バイト超の非 ASCII パスを収容するバッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleFileNameW() から 260 バイト超の非 ASCII パスを返す。
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [wpath](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                (void)size;
                memcpy(filename, wpath.c_str(), (wpath.size() + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(wpath.size());
            });

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path,
        sizeof(
            path)); // [手順] - PLATFORM_PATH_UTF8_SIZE の出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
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
    // [Pre-Assert確認_正常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleFileNameW() から \\?\ 付きの 300 文字超パスを返す。
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [wpath](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                (void)size;
                memcpy(filename, wpath.c_str(), (wpath.size() + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(wpath.size());
            });

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path, sizeof(path)); // [手順] - 1024 バイトの出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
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
    // [Pre-Assert確認_異常系] - GetModuleFileNameW() が nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetModuleFileNameW() から 300 文字超のパスを返す。
    EXPECT_CALL(mock_windows, GetModuleFileNameW(_, _, _, static_cast<HMODULE>(nullptr), _, _))
        .WillOnce(
            [wpath](const char *, int, const char *, HMODULE, LPWSTR filename, DWORD size) -> DWORD
            {
                (void)size;
                memcpy(filename, wpath.c_str(), (wpath.size() + 1U) * sizeof(wchar_t));
                return static_cast<DWORD>(wpath.size());
            });

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path, sizeof(path)); // [手順] - 容量不足の出力先を指定して cplat_process_get_executable_path() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ('\0', path[0]); // [確認_異常系] - path[0] が '\0' であること。
}

// 中間バッファーの確保失敗時に OUT_OF_MEMORY を返すことの確認 (Windows)
TEST(processTest, ExecutablePathReportsOutOfMemory)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char path[PLATFORM_PATH_UTF8_SIZE] = {'x'};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr));

    // Act
    int actual_ret = cplat_process_get_executable_path(
        path,
        sizeof(path)); // [手順] - cplat_malloc() が失敗する状態で cplat_process_get_executable_path() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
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
    // [Pre-Assert確認_正常系] - getpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - getpid() から pid 4321 を返す。
    EXPECT_CALL(mock_unistd, getpid(_, _, _)).WillOnce(Return(static_cast<pid_t>(4321)));

    // Act
    uint32_t result = cplat_process_get_pid(); // [手順] - cplat_process_get_pid() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_process_get_pid() の戻り値が 4321U であること。(mock 化した getpid() の戻り値がそのまま返ることの確認)
    EXPECT_EQ(4321U, result);
}
#elif defined(PLATFORM_WINDOWS)
// mock 化した GetCurrentProcessId() の戻り値が cplat_process_get_pid へそのまま伝播することの確認
TEST(processTest, GetsPidPropagatesMockedGetCurrentProcessId)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - GetCurrentProcessId() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetCurrentProcessId() から pid 4321 を返す。
    EXPECT_CALL(mock_windows, GetCurrentProcessId(_, _, _)).WillOnce(Return(static_cast<DWORD>(4321)));

    // Act
    uint32_t result = cplat_process_get_pid(); // [手順] - cplat_process_get_pid() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_process_get_pid() の戻り値が 4321U であること。(mock 化した GetCurrentProcessId() の戻り値がそのまま返ることの確認)
    EXPECT_EQ(4321U, result);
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
    // [確認_正常系] - 1 回目の cplat_process_get_tid() の戻り値が 0U 以外であること。(取得した TID が 0 でないことの確認)
    EXPECT_NE(0U, first_tid);
    // [確認_正常系] - 2 回目の cplat_process_get_tid() の戻り値が 1 回目の cplat_process_get_tid() の戻り値と一致すること。(同じスレッドからの 2 回の取得結果が一致することの確認)
    EXPECT_EQ(first_tid, second_tid);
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
    // [確認_正常系] - worker_tid が 0U 以外であること。(別スレッドで取得した TID が 0 でないことの確認)
    EXPECT_NE(0U, worker_tid);
    // [確認_正常系] - worker_tid が current_tid 以外であること。(別スレッドの TID が呼び出し元のスレッドの TID と異なることの確認)
    EXPECT_NE(current_tid, worker_tid);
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
    // [確認_正常系] - cplat_process_get_tid() の戻り値が cplat_process_get_pid() の戻り値と一致すること。(Linux の最初のスレッドで TID が PID と一致することの確認)
    EXPECT_EQ(pid, tid);
}
#endif /* PLATFORM_ */

#if defined(PLATFORM_LINUX)
// 実行ファイルのパス取得が readlink の OS エラーを共通結果へ変換することの確認
TEST(processTest, ExecutablePathReportsReadlinkFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char path[PLATFORM_PATH_SIZE] = {'x'};
    errno = EACCES;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - readlink() から -1 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), _, _))
        .WillOnce(Return(static_cast<ssize_t>(-1)));

    // Act
    int result = cplat_process_get_executable_path(
        path,
        sizeof(
            path)); // [手順] - readlink() が EACCES で失敗する状態で cplat_process_get_executable_path() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_get_executable_path() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    // [確認_異常系] - path[0] が '\0' であること。(readlink() 失敗時に出力先が空文字列であることの確認)
    EXPECT_EQ('\0', path[0]);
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
    // [Pre-Assert確認_異常系] - truncated_path に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - readlink() から、8 バイトを書き込んで 8 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), truncated_path, sizeof(truncated_path)))
        .WillOnce(
            [](const char *, int, const char *, const char *, char *buf, size_t bufsiz) -> ssize_t
            {
                EXPECT_EQ(8U, bufsiz); // [Pre-Assert確認_異常系] - bufsiz が 8U であること。
                std::memcpy(buf, "/usr/bin", 8U);
                return 8;
            });
    // [Pre-Assert確認_正常系] - fit_path に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - readlink() から、"/a/tool" の 7 バイトを書き込んで 7 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), fit_path, sizeof(fit_path)))
        .WillOnce(
            [](const char *, int, const char *, const char *, char *buf, size_t bufsiz) -> ssize_t
            {
                EXPECT_EQ(8U, bufsiz); // [Pre-Assert確認_正常系] - bufsiz が 8U であること。
                std::memcpy(buf, "/a/tool", 7U);
                return 7;
            });
    // [Pre-Assert確認_異常系] - zero_path に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - readlink() から 0 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), zero_path, sizeof(zero_path)))
        .WillOnce(Return(static_cast<ssize_t>(0)));
    // [Pre-Assert確認_異常系] - one_byte に対して readlink() が "/proc/self/exe" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - readlink() から、1 バイトを書き込んで 1 を返す。
    EXPECT_CALL(mock_unistd, readlink(_, _, _, StrEq("/proc/self/exe"), one_byte, sizeof(one_byte)))
        .WillOnce(
            [](const char *, int, const char *, const char *, char *buf, size_t bufsiz) -> ssize_t
            {
                EXPECT_EQ(1U, bufsiz); // [Pre-Assert確認_異常系] - bufsiz が 1U であること。
                buf[0] = '/';
                return 1;
            });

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
    // [確認_異常系] - 容量 8 で 8 返却時の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc_truncated);
    // [確認_異常系] - truncated_path[0] が '\0' であること。(切り詰め失敗時に先頭が NUL であることの確認)
    EXPECT_EQ('\0', truncated_path[0]);
    // [確認_正常系] - 容量 8 で 7 文字書込み時の cplat_process_get_executable_path() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, rc_fit);
    // [確認_正常系] - fit_path が "/a/tool" であること。(NUL 終端された 7 文字のパスが返ることの確認)
    EXPECT_STREQ("/a/tool", fit_path);
    // [確認_異常系] - readlink() が 0 を返す時の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc_zero);
    // [確認_異常系] - zero_path[0] が '\0' であること。(0 返却失敗時に先頭が NUL であることの確認)
    EXPECT_EQ('\0', zero_path[0]);
    // [確認_異常系] - 容量 1 で 1 返却時の cplat_process_get_executable_path() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc_one);
    // [確認_異常系] - one_byte[0] が '\0' であること。(容量 1 の失敗時に先頭が NUL であることの確認)
    EXPECT_EQ('\0', one_byte[0]);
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
    // [手順] - argv 自体が nullptr の options を指定して cplat_process_start() を呼び出す。
    int null_argv_result = cplat_process_start(&options, &process, nullptr, nullptr);
    options.argv = null_first_argv;
    // [手順] - argv[0] が nullptr の options を指定して cplat_process_start() を呼び出す。
    int null_first_result = cplat_process_start(&options, &process, nullptr, nullptr);
    options.argv = empty_argv;
    // [手順] - argv[0] が空文字列の options を指定して cplat_process_start() を呼び出す。
    int empty_first_result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - argv が nullptr の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_argv_result);
    // [確認_異常系] - argv[0] が nullptr の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_first_result);
    // [確認_異常系] - argv[0] が空文字列の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_first_result);
    // [確認_異常系] - process が nullptr であること。(不正な argv で process が nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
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
    // [手順] - 不正な環境変数上書きを指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
    // [確認_異常系] - process が nullptr であること。(不正な環境変数上書きで process が nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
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
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(DoDefault()).WillOnce(Return(nullptr));

    // Act
    // [手順] - process ハンドルの確保が失敗する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage); // [確認_異常系] - 段階が PREPARE であること。
    // [確認_異常系] - process が nullptr であること。(確保失敗時に process が nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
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
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から errno を ENOMEM に設定して -1 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(
            [](const char *, const int, const char *)
            {
                errno = ENOMEM;
                return static_cast<pid_t>(-1);
            });

    // Act
    // [手順] - fork() が失敗する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage);        // [確認_異常系] - 段階が PREPARE であること。
    EXPECT_EQ(static_cast<unsigned long>(ENOMEM), detail.code); // [確認_異常系] - 詳細のコードが ENOMEM であること。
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
    cplat_process_exit_status normal_exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status signaled_exit_status = cplat_test_process_exit_status_unset();
    // [状態確認] - pid 123 の cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, normal_process);
    // [状態確認] - pid 124 の cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, signaled_process);
    errno = EINTR; // [状態] - 1 回目の waitpid() が EINTR を返す状態とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 123 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 123, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 124 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 124, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 123、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は EINTR を設定して -1、2 回目は終了ステータス 7 を設定して 123 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 123, _, WNOHANG))
        .WillOnce(
            [normal_status](const char *, const int, const char *, pid_t, int *st, int)
            {
                *st = normal_status;
                errno = EINTR;
                return static_cast<pid_t>(-1);
            })
        .WillOnce(DoAll(SetArgPointee<4>(normal_status), Return(static_cast<pid_t>(123))));
    // [Pre-Assert確認_正常系] - waitpid() が 124、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、SIGTERM 終了ステータスを設定して 124 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 124, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(signaled_status), Return(static_cast<pid_t>(124))));

    // Act
    int normal_wait = cplat_process_wait(
        normal_process,
        cplat_test_timespan_infinity()); // [手順] - EINTR 後に正常終了する process を指定して cplat_process_wait() を呼び出す。

    // [手順] - 正常終了した process の終了コードを確認するため、process を指定して cplat_process_get_exit_status() を呼び出す。
    int normal_get = cplat_process_get_exit_status(normal_process, &normal_exit_status);
    int signaled_wait = cplat_process_wait(
        signaled_process,
        cplat_test_timespan_infinity()); // [手順] - シグナル終了する process を指定して cplat_process_wait() を呼び出す。

    // [手順] - シグナル終了した process を指定して cplat_process_get_exit_status() を呼び出す。
    int signaled_get = cplat_process_get_exit_status(signaled_process, &signaled_exit_status);

    // Assert
    // [確認_正常系] - 1 回目の EINTR 後の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, normal_wait);

    // [確認_正常系] - 正常終了 process の cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, normal_get);

    // [確認_正常系] - normal_exit_status が終了コード 7 の通常の終了であること。
    EXPECT_THAT(normal_exit_status, ExitedWith(7));
    // [確認_正常系] - シグナル終了 process の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signaled_wait);

    // [確認_正常系] - シグナル終了 process の cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, signaled_get);

    // [確認_正常系] - signaled_exit_status が、異常終了の値 SIGTERM の異常終了であること。
    EXPECT_THAT(signaled_exit_status, AbnormalWith(SIGTERM));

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
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 125 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 125, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_異常系] - waitpid() が 125、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から EFAULT を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 125, _, WNOHANG))
        .WillOnce(
            [](const char *, const int, const char *, pid_t, int *, int)
            {
                errno = EFAULT;
                return static_cast<pid_t>(-1);
            });

    // Act
    int result = cplat_process_wait(
        process,
        cplat_test_timespan_infinity()); // [手順] - waitpid() が失敗する状態で cplat_process_wait() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_wait() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);

    // Cleanup
    cplat_process_dispose(process);
}

// terminate の kill 失敗を未知エラーへ変換することの確認
TEST(processTest, TerminateReportsKillFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process *process = cplat_internal_process_adopt_native(126); // [状態] - pid 126 の process を用意する。
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);
    errno = ESRCH; // [状態] - terminate 対象が存在せず kill() が失敗する状態とする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - kill() が 126、SIGKILL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から -1 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 126, SIGKILL)).WillOnce(Return(-1));

    // Act
    int result =
        cplat_process_terminate(process); // [手順] - kill() が失敗する状態で cplat_process_terminate() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_terminate() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);

    // Cleanup
    cplat_process_dispose(process);
}

// process API が NULL、負値、終了前の状態を拒否することの確認
TEST(processTest, RejectsInvalidWaitAndExitArguments)
{
    // Arrange
    cplat_process *process = cplat_internal_process_adopt_native(127); // [状態] - pid 127 の process を用意する。
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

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

    // [手順] - process に nullptr を指定して cplat_process_get_exit_status() を呼び出す。
    int null_exit_process = cplat_process_get_exit_status(nullptr, &exit_status);

    // [手順] - 出力先に nullptr を指定して cplat_process_get_exit_status() を呼び出す。
    int null_exit_output = cplat_process_get_exit_status(process, nullptr);

    // [手順] - 待機前の process を指定して cplat_process_get_exit_status() を呼び出す。
    int running_exit = cplat_process_get_exit_status(process, &exit_status);
    int null_terminate = cplat_process_terminate(
        nullptr); // [手順] - process に nullptr を指定して cplat_process_terminate() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr process の cplat_process_wait() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_indefinite_wait);
    // [確認_異常系] - nullptr process の cplat_process_wait() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_wait);
    // [確認_異常系] - 負の timeout の cplat_process_wait() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, negative_wait);

    // [確認_異常系] - nullptr process の cplat_process_get_exit_status() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_exit_process);

    // [確認_異常系] - nullptr 出力先の cplat_process_get_exit_status() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_exit_output);

    // [確認_異常系] - 実行中 process の cplat_process_get_exit_status() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, running_exit);

    // [確認_異常系] - exit_status が、呼び出し前の値のままであること。
    EXPECT_THAT(exit_status, ProcessExitStatusEq(cplat_test_process_exit_status_unset()));
    // [確認_異常系] - nullptr process の cplat_process_terminate() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_terminate);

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
    // [確認_正常系] - "KEY=value" に対する test_process_env_key_len() の戻り値が 3U であること。(KEY の長さが 3 であることの確認)
    EXPECT_EQ(3U, key_len);
    // [確認_異常系] - no_key_len が 0U であること。(区切りなしエントリの長さが 0 であることの確認)
    EXPECT_EQ(0U, no_key_len);
    // [確認_正常系] - 一致するキーに対する test_process_env_key_matches() の戻り値が 1 であること。(一致するキーと判定されることの確認)
    EXPECT_EQ(1, matching_key);
    EXPECT_EQ(0, prefix_key); // [確認_異常系] - prefix_key が 0 であること。(接頭辞だけのキーが不一致であることの確認)
    EXPECT_EQ(0, different_key); // [確認_異常系] - different_key が 0 であること。(異なるキーが不一致であることの確認)
    // [確認_正常系] - replace_result が 0 であること。(既存キーの上書きが成功することの確認)
    EXPECT_EQ(0, replace_result);
    EXPECT_EQ(0, add_result); // [確認_正常系] - add_result が 0 であること。(新しいキーの追加が成功することの確認)
    // [確認_異常系] - overflow_result が -1 であること。(容量超過の追加が失敗することの確認)
    EXPECT_EQ(-1, overflow_result);
    // [確認_正常系] - "KEY" を探した test_process_find_env_value() の戻り値が "new" であること。(上書き後の KEY が "new" であることの確認)
    EXPECT_STREQ("new", updated_value);
    // [確認_異常系] - "MISSING" を探した test_process_find_env_value() の戻り値が nullptr と一致すること。(未登録キーが nullptr であることの確認)
    EXPECT_EQ(static_cast<const char *>(nullptr), missing_value);
    // [確認_正常系] - 上書きを適用した test_process_build_environment() の戻り値が nullptr 以外であること。(環境配列が生成されることの確認)
    ASSERT_NE(static_cast<char **>(nullptr), built_env);
    // [確認_正常系] - "PATH" を探した test_process_find_env_value() の戻り値が "/custom/bin" であること。(PATH が上書きされることの確認)
    EXPECT_STREQ("/custom/bin", test_process_find_env_value(built_env, "PATH"));
    // [確認_正常系] - "CPLAT_PROCESS_TEST_HELPER" を探した test_process_find_env_value() の戻り値が "helper" であること。(追加した環境変数が検索できることの確認)
    EXPECT_STREQ("helper", test_process_find_env_value(built_env, "CPLAT_PROCESS_TEST_HELPER"));
    // [確認_異常系] - 不正な上書きを指定した test_process_build_environment() の戻り値が nullptr と一致すること。(不正な上書きで nullptr が返ることの確認)
    EXPECT_EQ(static_cast<char **>(nullptr), invalid_env);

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
    // [Pre-Assert確認_正常系] - open() が 3 回呼び出されること。
    // [Pre-Assert手順] - open() から 1 回目は 10、2 回目は 13、3 回目は -1 を返す。
    EXPECT_CALL(mock_fcntl, open(_, _, _, _, _, _)).WillOnce(Return(10)).WillOnce(Return(13)).WillOnce(Return(-1));
    // [Pre-Assert確認_正常系] - dup2() が 10、STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - dup2() から、STDIN 向けに 0 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 10, STDIN_FILENO)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - close() が 10 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - close() から、fd 10 に対して 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 10)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - dup2() が 13、STDOUT_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - dup2() から、null デバイス向けに -1 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 13, STDOUT_FILENO)).WillOnce(Return(-1));
    // [Pre-Assert確認_正常系] - close() が 13 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - close() から、fd 13 に対して 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 13)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - dup2() が 11、STDOUT_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - dup2() から、ネイティブ ハンドル 11 に対して -1 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 11, STDOUT_FILENO)).WillOnce(Return(-1));
    // [Pre-Assert確認_正常系] - dup2() が 12、STDERR_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - dup2() から、STDERR 向けに 0 を返す。
    EXPECT_CALL(mock_unistd, dup2(_, _, _, 12, STDERR_FILENO)).WillOnce(Return(0));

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
    // [確認_異常系] - null_dup_failure_result が -1 であること。(null デバイスの dup2() が失敗することの確認)
    EXPECT_EQ(-1, null_dup_failure_result);
    // [確認_異常系] - null_open_result が -1 であること。(null デバイスの open() が失敗することの確認)
    EXPECT_EQ(-1, null_open_result);
    // [確認_異常系] - invalid_handle_result が -1 であること。(負のハンドルが拒否されることの確認)
    EXPECT_EQ(-1, invalid_handle_result);
    // [確認_異常系] - dup_failure_result が -1 であること。(dup2() が失敗することの確認)
    EXPECT_EQ(-1, dup_failure_result);
    // [確認_正常系] - native_result が 0 であること。(ネイティブ ハンドル接続が成功することの確認)
    EXPECT_EQ(0, native_result);
    // [確認_異常系] - invalid_mode_result が -1 であること。(不正モードが拒否されることの確認)
    EXPECT_EQ(-1, invalid_mode_result);
    // [確認_正常系] - all_inherit_result が 0 であること。(全ストリーム継承が成功することの確認)
    EXPECT_EQ(0, all_inherit_result);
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
    constexpr size_t kTooLongNameSize = NAME_MAX + 2U;
    char too_long_name[kTooLongNameSize] = {};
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
        // [Pre-Assert確認_異常系] - execve() が "/custom/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOEXEC を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/custom/tool"), _, _))
            .WillOnce(
                [&slash_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    slash_paths.push_back(path);
                    errno = ENOEXEC;
                    return -1;
                });

        // [Pre-Assert確認_異常系] - 末尾の空区間の 1 件目として execve() が "/a/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/a/tool"), _, _))
            .WillOnce(
                [&trail_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    trail_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
        // [Pre-Assert確認_異常系] - 末尾の空区間の 2 件目として execve() が "./tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("./tool"), _, _))
            .WillOnce(
                [&trail_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    trail_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });

        // [Pre-Assert確認_異常系] - 先頭の空区間の 1 件目として execve() が "./tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("./tool"), _, _))
            .WillOnce(
                [&lead_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    lead_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
        // [Pre-Assert確認_異常系] - 先頭の空区間の 2 件目として execve() が "/a/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/a/tool"), _, _))
            .WillOnce(
                [&lead_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    lead_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });

        // [Pre-Assert確認_異常系] - 途中の空区間の 1 件目として execve() が "/a/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/a/tool"), _, _))
            .WillOnce(
                [&mid_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    mid_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
        // [Pre-Assert確認_異常系] - 途中の空区間の 2 件目として execve() が "./tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("./tool"), _, _))
            .WillOnce(
                [&mid_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    mid_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
        // [Pre-Assert確認_異常系] - 途中の空区間の 3 件目として execve() が "/b/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/b/tool"), _, _))
            .WillOnce(
                [&mid_paths](const char *, int, const char *, const char *path, char *const *, char *const *) -> int
                {
                    mid_paths.push_back(path);
                    errno = ENOENT;
                    return -1;
                });

        // [Pre-Assert確認_異常系] - 空の PATH の 1 件目として execve() が "/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/bin/tool"), _, _))
            .WillOnce(
                [&empty_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    empty_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
        // [Pre-Assert確認_異常系] - 空の PATH の 2 件目として execve() が "/usr/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/usr/bin/tool"), _, _))
            .WillOnce(
                [&empty_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    empty_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                });

        // [Pre-Assert確認_異常系] - PATH 未設定の 1 件目として execve() が "/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/bin/tool"), _, _))
            .WillOnce(
                [&unset_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    unset_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
        // [Pre-Assert確認_異常系] - PATH 未設定の 2 件目として execve() が "/usr/bin/tool" と等しい文字列を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/usr/bin/tool"), _, _))
            .WillOnce(
                [&unset_path_calls](const char *, int, const char *, const char *path, char *const *,
                                    char *const *) -> int
                {
                    unset_path_calls.push_back(path);
                    errno = ENOENT;
                    return -1;
                });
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
    // [確認_異常系] - empty_errno が ENOENT であること。(空文字列の argv[0] で ENOENT になることの確認)
    EXPECT_EQ(ENOENT, empty_errno);
    // [確認_異常系] - long_name_errno が ENAMETOOLONG であること。(NAME_MAX 超の argv[0] で ENAMETOOLONG になることの確認)
    EXPECT_EQ(ENAMETOOLONG, long_name_errno);
    // [確認_正常系] - slash_paths.size() の戻り値が 1U であること。(直接指定で 1 回だけ試行されることの確認)
    EXPECT_EQ(1U, slash_paths.size());
    // [確認_異常系] - slash_errno が ENOEXEC であること。(直接指定時の errno が維持されることの確認)
    EXPECT_EQ(ENOEXEC, slash_errno);
    // [確認_正常系] - trail_paths.size() の戻り値が 2U であること。(末尾の空区間で 2 候補試行されることの確認)
    ASSERT_EQ(2U, trail_paths.size());
    EXPECT_EQ("/a/tool", trail_paths[0]); // [確認_正常系] - trail_paths[0] が "/a/tool" であること。
    EXPECT_EQ("./tool", trail_paths[1]);  // [確認_正常系] - trail_paths[1] が "./tool" であること。
    // [確認_正常系] - lead_paths.size() の戻り値が 2U であること。(先頭の空区間で 2 候補試行されることの確認)
    ASSERT_EQ(2U, lead_paths.size());
    EXPECT_EQ("./tool", lead_paths[0]);  // [確認_正常系] - lead_paths[0] が "./tool" であること。
    EXPECT_EQ("/a/tool", lead_paths[1]); // [確認_正常系] - lead_paths[1] が "/a/tool" であること。
    // [確認_正常系] - mid_paths.size() の戻り値が 3U であること。(途中の空区間で 3 候補試行されることの確認)
    ASSERT_EQ(3U, mid_paths.size());
    EXPECT_EQ("/a/tool", mid_paths[0]); // [確認_正常系] - mid_paths[0] が "/a/tool" であること。
    EXPECT_EQ("./tool", mid_paths[1]);  // [確認_正常系] - mid_paths[1] が "./tool" であること。
    EXPECT_EQ("/b/tool", mid_paths[2]); // [確認_正常系] - mid_paths[2] が "/b/tool" であること。
    // [確認_正常系] - empty_path_calls.size() の戻り値が 2U であること。(空の PATH で既定パス 2 候補が試行されることの確認)
    ASSERT_EQ(2U, empty_path_calls.size());
    EXPECT_EQ("/bin/tool", empty_path_calls[0]); // [確認_正常系] - empty_path_calls[0] が "/bin/tool" であること。
    // [確認_正常系] - empty_path_calls[1] が "/usr/bin/tool" であること。
    EXPECT_EQ("/usr/bin/tool", empty_path_calls[1]);
    // [確認_正常系] - unset_path_calls.size() の戻り値が 2U であること。(PATH 未設定で既定パス 2 候補が試行されることの確認)
    ASSERT_EQ(2U, unset_path_calls.size());
    EXPECT_EQ("/bin/tool", unset_path_calls[0]); // [確認_正常系] - unset_path_calls[0] が "/bin/tool" であること。
    // [確認_正常系] - unset_path_calls[1] が "/usr/bin/tool" であること。
    EXPECT_EQ("/usr/bin/tool", unset_path_calls[1]);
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
        // [Pre-Assert確認_正常系] - execve() が 2 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に 1 回目は EACCES、2 回目は ENOENT を設定して、毎回 -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = EACCES;
                    return -1;
                })
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                });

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
        // [Pre-Assert確認_正常系] - execve() が 2 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に 1 回目は ENOENT、2 回目は EACCES を設定して、毎回 -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                })
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = EACCES;
                    return -1;
                });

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
        // [Pre-Assert確認_正常系 回数=2] - execve() が 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に stop_errno を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(
                [&called_paths, &stop_errno](const char *, int, const char *, const char *p, char *const *,
                                             char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = stop_errno;
                    return -1;
                });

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
        // [Pre-Assert確認_正常系] - execve() が 5 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に 1 回目は ENOTDIR、2 回目は ESTALE、3 回目は ENODEV、4 回目は ETIMEDOUT、5 回目は ENOENT を設定して、毎回 -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOTDIR;
                    return -1;
                })
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ESTALE;
                    return -1;
                })
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENODEV;
                    return -1;
                })
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ETIMEDOUT;
                    return -1;
                })
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                });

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
        std::string huge_dir(PLATFORM_PATH_SIZE + 16U, 'd');
        std::string all_huge = "PATH=" + huge_dir + ":" + huge_dir;
        char *env_all_huge[] = {const_cast<char *>(all_huge.c_str()), nullptr};
        called_paths.clear();
        EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系] - execve() が呼び出されないこと。

        // Act_5
        test_process_exec_with_path(
            tool_argv,
            env_all_huge); // [手順] - PATH に PLATFORM_PATH_SIZE を超える 2 区間を指定して test_process_exec_with_path() を呼び出す。

        // Assert_5
        EXPECT_EQ(ENAMETOOLONG, errno); // [確認_異常系] - errno が ENAMETOOLONG であること。

        // Pre-Assert_6
        std::string mixed = "PATH=" + huge_dir + ":/b";
        char *env_mixed[] = {const_cast<char *>(mixed.c_str()), nullptr};
        called_paths.clear();
        // [Pre-Assert確認_正常系] - "/b/tool" と等しい文字列を指定して execve() が 1 回呼び出されること。
        // [Pre-Assert手順] - execve() から、errno に ENOENT を設定して -1 を返す。
        EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq("/b/tool"), _, _))
            .WillOnce(
                [&called_paths](const char *, int, const char *, const char *p, char *const *, char *const *) -> int
                {
                    called_paths.push_back(p);
                    errno = ENOENT;
                    return -1;
                });

        // Act_6
        test_process_exec_with_path(
            tool_argv,
            env_mixed); // [手順] - PATH に PLATFORM_PATH_SIZE を超える区間と /b を指定して test_process_exec_with_path() を呼び出す。

        // Assert_6
        EXPECT_EQ(1U, called_paths.size()); // [確認_正常系] - called_paths.size() の戻り値が 1U であること。
        EXPECT_EQ(ENOENT, errno);           // [確認_異常系] - errno が ENOENT であること。
    }
}

// 実 OS 上で PATH 先頭に実行権限のないファイルがある場合に、CPLAT_ERR_PERMISSION_DENIED と EACCES の詳細を返すことの確認 (Linux 非 root)
TEST(processTest, real_process_start_reports_eacces_when_candidate_lacks_exec_permission)
{
    // Arrange
    if (::geteuid() == 0)
    {
        GTEST_SKIP() << "root では実行権限の不足を再現できないため省略します。";
    }

    char tmp_dir[] = "/tmp/cplat_exec_perm_XXXXXX";
    // [状態] - 一時ディレクトリを作成する。
    // [状態確認] - mkdtemp() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, ::mkdtemp(tmp_dir));
    std::string dir_str(tmp_dir);
    std::string script_path = dir_str + "/noexec_tool";
    {
        int fd = ::open(script_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0644);
        ASSERT_GE(fd, 0); // [状態確認] - fd が 0 以上であること。
        (void)::close(fd);
    }

    int err_pipe[2] = {-1, -1};
    // [状態] - パイプを生成する。
    // [状態確認] - pipe() の戻り値が 0 であること。
    ASSERT_EQ(0, ::pipe(err_pipe));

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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    // [手順] - 実行権限のないファイルを指定して cplat_process_run_sync() を呼び出す。
    int run_rc =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage, &detail);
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
    // [確認_異常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, run_rc);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage);        // [確認_異常系] - 段階が EXECUTE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);         // [確認_異常系] - 詳細のドメインが errno であること。
    EXPECT_EQ(static_cast<unsigned long>(EACCES), detail.code); // [確認_異常系] - 詳細のコードが EACCES であること。
    EXPECT_THAT(exit_status, HasNoExitStatus());                // [確認_異常系] - exit_status が「値なし」であること。
    EXPECT_EQ("", stderr_output);                               // [確認_異常系] - 標準エラー出力に何も出ないこと。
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
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);
    first.tv_sec = 1;
    second.tv_sec = 2;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 128 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 128, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が開始時と残り時間確認時に呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、1 回目は 1 秒、2 回目は 2 秒を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(2)
        .WillRepeatedly(
            [&clock_count, first, second](cplat_monotonic_time *arg)
            {
                *arg = (clock_count++ == 0) ? first : second;
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 128、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から未終了を示す 0 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 128, _, WNOHANG)).WillOnce(Return(static_cast<pid_t>(0)));

    // Act
    int result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(
                     500)); // [手順] - 終了しないプロセスと有限の待機時間を指定して cplat_process_wait() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);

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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);
    now.tv_sec = 1;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 131 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 131, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が開始時と残り時間確認時に呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から 1 秒を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(2)
        .WillRepeatedly(
            [now](cplat_monotonic_time *arg)
            {
                *arg = now;
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 131、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了を示す 0、2 回目は終了ステータス 4 を設定して 131 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 131, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(131))));
    // [Pre-Assert確認_正常系] - usleep() が 1000U を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - usleep() から 0 を返す。
    EXPECT_CALL(mock_unistd, usleep(_, _, _, 1000U)).WillOnce(Return(0));

    // Act
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(
                     500)); // [手順] - 期限前のプロセスと有限の待機時間を指定して cplat_process_wait() を呼び出す。

    // [手順] - 終了の値の出力先を指定して cplat_process_get_exit_status() を呼び出す。
    int exit_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result);
    EXPECT_THAT(exit_status, ExitedWith(4)); // [確認_正常系] - exit_status が終了コード 4 の通常の終了であること。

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
    // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr)).WillOnce(DoDefault());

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
    // [確認_異常系] - 不正な上書きを指定した test_process_build_environment() の戻り値が nullptr と一致すること。(不正な上書きで nullptr が返ることの確認)
    EXPECT_EQ(static_cast<char **>(nullptr), invalid_result);
    // [確認_異常系] - 環境配列の確保に失敗した test_process_build_environment() の戻り値が nullptr と一致すること。(環境配列の確保失敗で nullptr が返ることの確認)
    EXPECT_EQ(static_cast<char **>(nullptr), calloc_result);
    // [確認_異常系] - 環境エントリの複製に失敗した test_process_build_environment() の戻り値が nullptr と一致すること。(エントリ複製失敗で nullptr が返ることの確認)
    EXPECT_EQ(static_cast<char **>(nullptr), duplicate_result);
}

// Linux の終了済みプロセスに対する待機と終了要求がべき等であることの確認
TEST(processTest, completed_process_wait_and_terminate_are_idempotent)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *process = cplat_internal_process_adopt_native(129); // [状態] - pid 129 の process を用意する。
    int status = 3 << 8;
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 129 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 129, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 129、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、終了ステータス 3 を設定して 129 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 129, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(129))));

    // Act
    // [手順] - 実行中のプロセスを指定して cplat_process_wait() を呼び出す。
    int first_wait = cplat_process_wait(process, cplat_test_timespan_infinity());
    // [手順] - 終了済みのプロセスを指定して cplat_process_wait() を呼び出す。
    int second_wait = cplat_process_wait(process, cplat_test_timespan_infinity());
    // [手順] - 終了済みのプロセスを指定して cplat_process_wait() を呼び出す。
    int third_wait = cplat_process_wait(process, cplat_test_timespan_from_milliseconds(10000));
    // [手順] - 終了済みのプロセスを指定して cplat_process_terminate() を呼び出す。
    int terminate_result = cplat_process_terminate(process);

    // Assert
    EXPECT_EQ(CPLAT_OK, first_wait); // [確認_正常系] - 1 回目の cplat_process_wait() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 終了済みプロセスに対する 2 回目の cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_wait);
    // [確認_正常系] - 終了済みプロセスに対する cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, third_wait);
    // [確認_正常系] - 終了済みプロセスの cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, terminate_result);

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の adopt_native がプロセス構造体の確保失敗を返すことの確認
TEST(processTest, adopt_native_reports_allocation_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr));

    // Act
    cplat_process *process = cplat_internal_process_adopt_native(
        130); // [手順] - プロセス構造体の確保が失敗する状態で pid 130 を指定して cplat_internal_process_adopt_native() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_internal_process_adopt_native() の戻り値が nullptr であること。(確保失敗時に nullptr が返ることの確認)
    EXPECT_EQ(nullptr, process);
}

// Linux の run_sync が出力引数と start 失敗を検出することの確認
TEST(processTest, run_sync_rejects_invalid_output_and_start_failure)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_start_stage output_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage start_stage = CPLAT_PROCESS_START_STAGE_NONE;
    options.argv = argv;

    // Pre-Assert

    // Act
    // [手順] - 終了の値の出力先に nullptr を指定して cplat_process_run_sync() を呼び出す。
    int null_output = cplat_process_run_sync(&options, cplat_test_timespan_infinity(), nullptr, &output_stage, nullptr);
    int negative_timeout =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(-1), &exit_status, nullptr,
                               nullptr); // [手順] - 負の timeout を指定して cplat_process_run_sync() を呼び出す。
    options.argv = nullptr;
    int start_failure =
        cplat_process_run_sync(&options, cplat_test_timespan_infinity(), &exit_status, &start_stage,
                               nullptr); // [手順] - 不正な options を指定して cplat_process_run_sync() を呼び出す。

    // Assert
    // [確認_異常系] - 終了の値の出力先が nullptr の cplat_process_run_sync() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_output);
    // [確認_異常系] - 負の timeout の cplat_process_run_sync() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, negative_timeout);
    // [確認_異常系] - 不正な options の cplat_process_run_sync() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, start_failure);

    // [確認_異常系] - 終了の値の出力先が nullptr の場合の段階が PREPARE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, output_stage);
    // [確認_異常系] - 不正な options の場合の段階が PREPARE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, start_stage);
    // [確認_異常系] - process が nullptr であること。(使用していない process が nullptr のままであることの確認)
    EXPECT_EQ(nullptr, process);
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
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr));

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
    // [確認_異常系] - nullptr に対する test_process_string_duplicate() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, null_copy);
    // [確認_異常系] - invalid_set が -1 であること。(不正形式の環境変数を拒否することの確認)
    EXPECT_EQ(-1, invalid_set);
    // [確認_正常系] - nullptr 環境配列で "PATH" を探した test_process_find_env_value() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, null_find);
    // [確認_正常系] - 空の環境配列で "PATH" を探した test_process_find_env_value() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, empty_find);
    // [確認_異常系] - 上書きの文字列確保に失敗した test_process_build_environment() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, override_result);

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

// Linux の子プロセスの準備が、作業ディレクトリ、標準入出力、実行の失敗を、それぞれの段階で返すことの確認
TEST(processTest, child_runner_classifies_each_preparation_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process_options options = {};
    char arg0[] = "missing-tool";
    char path_entry[] = "PATH=";
    char current_directory[PLATFORM_PATH_SIZE] = {};
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};
    options.argv = argv;
    // [状態] - 現在の作業ディレクトリを取得する。
    // [状態確認] - getcwd() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, getcwd(current_directory, sizeof(current_directory)));
    options.working_directory = "/cplat/process/directory/does/not/exist";

    // Pre-Assert
    // [Pre-Assert確認_異常系] - execve() が任意の回数呼び出されること。
    // [Pre-Assert手順] - execve() から errno を ENOENT に設定して -1 を返す。
    EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _))
        .WillRepeatedly(
            [](const char *, const int, const char *, const char *, char *const *, char *const *)
            {
                errno = ENOENT;
                return -1;
            });

    // Act
    // [手順] - 存在しない作業ディレクトリを指定した options で test_process_run_child() を呼び出す。
    cplat_process_start_stage chdir_result = test_process_run_child(&options, envp);
    int chdir_errno = errno;
    options.working_directory = nullptr;
    set_invalid_stdio_mode(&options.stdin_spec);
    // [手順] - 不正な stdin 設定を指定した options で test_process_run_child() を呼び出す。
    cplat_process_start_stage stdio_result = test_process_run_child(&options, envp);
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;
    // [手順] - 空の PATH で実在しないコマンドを指定した options で test_process_run_child() を呼び出す。
    cplat_process_start_stage exec_result = test_process_run_child(&options, envp);
    int exec_errno = errno;
    options.working_directory = current_directory;
    // [手順] - 存在する作業ディレクトリを指定した options で test_process_run_child() を呼び出す。
    cplat_process_start_stage chdir_success_result = test_process_run_child(&options, envp);

    // Assert
    // [確認_異常系] - 存在しない作業ディレクトリに対する test_process_run_child() の戻り値が WORKING_DIRECTORY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY, chdir_result);
    EXPECT_EQ(ENOENT, chdir_errno); // [確認_異常系] - chdir() の失敗の errno が残ること。
    // [確認_異常系] - 不正な stdin 設定に対する test_process_run_child() の戻り値が STDIO であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_STDIO, stdio_result);
    // [確認_異常系] - 空の PATH に対する test_process_run_child() の戻り値が EXECUTE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, exec_result);
    EXPECT_EQ(ENOENT, exec_errno); // [確認_異常系] - execve() の失敗の errno が残ること。
    // [確認_異常系] - 存在する作業ディレクトリに対する test_process_run_child() の戻り値が EXECUTE であること。(chdir() の成功の後に execve() まで進むことの確認)
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, chdir_success_result);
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
    // [手順] - process の出力先に nullptr を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, nullptr, nullptr, nullptr);

    // Assert
    // [確認_異常系] - process の出力先が nullptr の cplat_process_start() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
}

// Linux の無期限待機が未終了状態から終了状態へ遷移することの確認
TEST(processTest, wait_forever_retries_unexpected_nonblocking_result)
{
    // Arrange
    NiceMock<Mock_sys_wait> mock_sys_wait;
    NiceMock<Mock_unistd> mock_unistd;
    cplat_process *process = cplat_internal_process_adopt_native(132); // [状態] - pid 132 の process を用意する。
    int status = 0;
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 132 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 132, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 132、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了を示す 0、2 回目は終了ステータス 0 を設定して 132 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 132, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(132))));
    // [Pre-Assert確認_正常系] - usleep() が 1000U を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - usleep() から、再試行前に 0 を返す。
    EXPECT_CALL(mock_unistd, usleep(_, _, _, 1000U)).WillOnce(Return(0));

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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int kill_status = SIGKILL;
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から子プロセスの pid 133 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _)).WillOnce(Return(static_cast<pid_t>(133)));
    // [Pre-Assert確認_正常系] - kill() が 133、SIGKILL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 133, SIGKILL)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 133 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 133, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - waitpid() が 133、WNOHANG を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 1 回目は未終了の 0、2 回目は SIGKILL 終了を設定して 133 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 133, _, WNOHANG))
        .WillOnce(Return(static_cast<pid_t>(0)))
        .WillOnce(DoAll(SetArgPointee<4>(kill_status), Return(static_cast<pid_t>(133))));

    // Act
    // [手順] - 即時 timeout を指定して cplat_process_run_sync() を呼び出す。
    int result = cplat_process_run_sync(&options, cplat_test_timespan_zero(), &exit_status, nullptr, nullptr);

    // Assert
    // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);

    // [確認_正常系] - exit_status が「値なし」であること。(強制終了した子の値を返さないことの確認)
    EXPECT_THAT(exit_status, HasNoExitStatus());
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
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
        // [Pre-Assert確認_正常系] - pidfd_open が pid 140 に対して 1 回呼び出され、fd 90 を返すこと。
        // [Pre-Assert手順] - syscall() から 90 を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 140, 0, _, _, _)).WillOnce(Return(90L));
        // [Pre-Assert確認_正常系] - 無期限待機時に poll() が timeout = -1 で呼び出され、1 を返すこと。
        // [Pre-Assert手順] - poll() から、渡された pollfd の fd が 90、events が POLLIN であることを確かめ、revents に POLLIN を設定して 1 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, -1))
            .WillOnce(
                [](const char *, const int, const char *, struct pollfd *fds, nfds_t, int)
                {
                    EXPECT_EQ(90, fds[0].fd);
                    EXPECT_EQ(POLLIN, fds[0].events);
                    fds[0].revents = POLLIN;
                    return 1;
                });
        // [Pre-Assert確認_正常系] - 140、WNOHANG を指定して waitpid() が 1 回呼び出されること。
        // [Pre-Assert手順] - waitpid() から、出力引数に status を設定して 140 を返す。
        EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 140, _, WNOHANG))
            .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(140))));
        // [Pre-Assert確認_正常系] - 90 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 90)).WillOnce(Return(0));

        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_start を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(SetArgPointee<0>(clock_start), Return(CPLAT_OK)));
        // [Pre-Assert確認_正常系] - SYS_pidfd_open、141、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 91 を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 141, 0, _, _, _)).WillOnce(Return(91L));
        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_start を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(SetArgPointee<0>(clock_start), Return(CPLAT_OK)));
        // [Pre-Assert確認_正常系] - 1、500 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から 0 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 500)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_expired を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(SetArgPointee<0>(clock_expired), Return(CPLAT_OK)));
        // [Pre-Assert確認_正常系] - 91 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 91)).WillOnce(Return(0));

        // [Pre-Assert確認_正常系] - SYS_pidfd_open、142、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 92 を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 142, 0, _, _, _)).WillOnce(Return(92L));
        // [Pre-Assert確認_異常系] - 1、-1 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から、errno に EIO を設定して -1 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, -1))
            .WillOnce(
                [](const char *, const int, const char *, struct pollfd *, nfds_t, int)
                {
                    errno = EIO;
                    return -1;
                });
        // [Pre-Assert確認_正常系] - 92 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 92)).WillOnce(Return(0));

        // [Pre-Assert確認_正常系] - SYS_pidfd_open、143、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 93 を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 143, 0, _, _, _)).WillOnce(Return(93L));
        // [Pre-Assert確認_正常系] - 1、-1 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から 1 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, -1)).WillOnce(Return(1));
        // [Pre-Assert確認_正常系] - 143、WNOHANG を指定して waitpid() が 1 回呼び出されること。
        // [Pre-Assert手順] - waitpid() から 0 を返す。
        EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 143, _, WNOHANG)).WillOnce(Return(static_cast<pid_t>(0)));
        // [Pre-Assert確認_正常系] - 93 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 93)).WillOnce(Return(0));

        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_start を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(SetArgPointee<0>(clock_start), Return(CPLAT_OK)));
        // [Pre-Assert確認_正常系] - SYS_pidfd_open、144、0 を指定して syscall() が 1 回呼び出されること。
        // [Pre-Assert手順] - syscall() から 94 を返す。
        EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 144, 0, _, _, _)).WillOnce(Return(94L));
        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_expired を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(SetArgPointee<0>(clock_expired), Return(CPLAT_OK)));
        // [Pre-Assert確認_正常系] - 1、0 を指定して poll() が 1 回呼び出されること。
        // [Pre-Assert手順] - poll() から 0 を返す。
        EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 0)).WillOnce(Return(0));
        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に clock_expired を設定して CPLAT_OK を返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .WillOnce(DoAll(SetArgPointee<0>(clock_expired), Return(CPLAT_OK)));
        // [Pre-Assert確認_正常系] - 94 を指定して close() が 1 回呼び出されること。
        // [Pre-Assert手順] - close() から 0 を返す。
        EXPECT_CALL(mock_unistd, close(_, _, _, 94)).WillOnce(Return(0));
    }

    // Act
    int ok_wait = cplat_process_wait(
        ok_process, cplat_test_timespan_infinity()); // [手順] - pidfd_open() と poll() で終了する無期限待機を行う。
    int ok_get = cplat_process_get_exit_status(ok_process, &exit_status); // [手順] - 終了の値を取得する。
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
    EXPECT_EQ(CPLAT_OK, ok_wait);            // [確認_正常系] - cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, ok_get);             // [確認_正常系] - cplat_process_get_exit_status() が CPLAT_OK を返すこと。
    EXPECT_THAT(exit_status, ExitedWith(9)); // [確認_正常系] - exit_status が終了コード 9 の通常の終了であること。
    // [確認_正常系] - poll() タイムアウト時に CPLAT_ERR_TIMEOUT が返ること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, timeout_wait);
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, err_wait); // [確認_異常系] - poll() の EIO 失敗時に CPLAT_ERR_UNKNOWN が返ること。
    // [確認_異常系] - waitpid() が CPLAT_ERR_BUSY のときに CPLAT_ERR_UNKNOWN が返ること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, busy_wait);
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);
    t0.tv_sec = 10;
    t1.tv_sec = 10;
    t1.tv_nsec = 200L * 1000L * 1000L;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - SYS_pidfd_open、145、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から 95 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 145, 0, _, _, _)).WillOnce(Return(95L));
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。(開始時、1 回目の poll() 前、EINTR 後の poll() 前に時刻を取得することの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、1 回目と 2 回目は出力引数に t0、3 回目は出力引数に t1 を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(3)
        .WillRepeatedly(
            [&clock_calls, t0, t1](cplat_monotonic_time *ts)
            {
                *ts = (clock_calls++ < 2) ? t0 : t1;
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - 1 回目の poll() が timeout = 500 で EINTR を返すこと。
    // [Pre-Assert手順] - poll() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 500))
        .WillOnce(
            [](const char *, const int, const char *, struct pollfd *, nfds_t, int)
            {
                errno = EINTR;
                return -1;
            });
    // [Pre-Assert確認_正常系] - 2 回目の poll() が残余時間 300 ms で呼び出されること。
    // [Pre-Assert手順] - poll() から 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, 300)).WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - 145、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、出力引数に status を設定して 145 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 145, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(145))));
    // [Pre-Assert確認_正常系] - 95 を指定して close() が 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 95)).WillOnce(Return(0));

    // Act
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(500)); // [手順] - poll() の EINTR 再開を経て終了を待機する。
    int get_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - EINTR 再開後の cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, get_result);  // [確認_正常系] - cplat_process_get_exit_status() が CPLAT_OK を返すこと。
    EXPECT_THAT(exit_status, ExitedWith(5)); // [確認_正常系] - exit_status が終了コード 5 の通常の終了であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Linux の waitpid() が ECHILD を返した場合に CPLAT_OK と CPLAT_ERR_NOT_FOUND になることの確認
TEST(processTest, wait_maps_echild_to_ok_and_exit_status_not_found)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *process = cplat_internal_process_adopt_native(146); // [状態] - pid 146 の process を用意する。
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - SYS_pidfd_open、146、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から、errno に ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 146, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });
    // [Pre-Assert確認_正常系] - 146、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、errno に ECHILD を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 146, _, WNOHANG))
        .WillOnce(
            [](const char *, const int, const char *, pid_t, int *, int)
            {
                errno = ECHILD;
                return static_cast<pid_t>(-1);
            });

    // Act
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_infinity()); // [手順] - ECHILD を返す状態で cplat_process_wait() を呼び出す。

    // [手順] - ECHILD 後の cplat_process_get_exit_status() を呼び出す。
    int get_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - ECHILD の場合に cplat_process_wait() が CPLAT_OK を返すこと。

    // [確認_正常系] - 終了コード未取得のため cplat_process_get_exit_status() が CPLAT_ERR_NOT_FOUND を返すこと。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, get_result);

    // [確認_正常系] - exit_status が、呼び出し前の値のままであること。
    EXPECT_THAT(exit_status, ProcessExitStatusEq(cplat_test_process_exit_status_unset()));

    // Cleanup
    cplat_process_dispose(process);
}

// コア ダンプの印が付いた異常終了で、シグナル番号だけを返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, wait_reports_signal_number_without_core_dump_flag)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process *process = cplat_internal_process_adopt_native(149); // [状態] - pid 149 の process を用意する。
    const int status = SIGABRT | WCOREFLAG; // [状態] - SIGABRT とコア ダンプの印を持つ終了ステータスを用意する。
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // [状態確認] - cplat_internal_process_adopt_native() の戻り値が nullptr 以外であること。
    ASSERT_NE(nullptr, process);

    // [状態確認] - status が、コア ダンプを伴うシグナルの終了と解釈されること。
    ASSERT_TRUE(WIFSIGNALED(status) && WCOREDUMP(status));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pidfd_open の syscall() が 149 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 149, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });

    // [Pre-Assert確認_正常系] - waitpid() が 149、WNOHANG を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から、status を設定して 149 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 149, _, WNOHANG))
        .WillOnce(DoAll(SetArgPointee<4>(status), Return(static_cast<pid_t>(149))));

    // Act
    // [手順] - cplat_process_wait() を呼び出す。
    int wait_result = cplat_process_wait(process, cplat_test_timespan_infinity());

    // [手順] - cplat_process_get_exit_status() を呼び出す。
    int get_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, get_result); // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - exit_status が、異常終了の値 SIGABRT の異常終了であること。
    EXPECT_THAT(exit_status, AbnormalWith(SIGABRT));

    // Cleanup
    cplat_process_dispose(process);
}

// 実 OS 上で、シグナルで終わった子のシグナル番号を返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, real_run_sync_reports_signal_number)
{
    // Arrange
    // [状態] - 6 (SIGABRT)、11 (SIGSEGV)、15 (SIGTERM) を用意する。
    const std::vector<int> signal_numbers = {SIGABRT, SIGSEGV, SIGTERM};
    std::vector<int> results;
    std::vector<cplat_process_exit_status> statuses;

    // Pre-Assert

    // Act
    for (int signal_number : signal_numbers)
    {
        /* コア ダンプのファイルを残さないよう、資源の上限を 0 にしてから、シェルが自分にシグナルを送る。 */
        std::string script = "ulimit -c 0; kill -" + std::to_string(signal_number) + " $$";
        char arg0[] = "/bin/sh";
        char arg1[] = "-c";
        char *argv[] = {arg0, arg1, script.data(), nullptr};
        cplat_process_options options = {};
        cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

        options.argv = argv;

        // [手順] - 自分にシグナルを送る子を指定して cplat_process_run_sync() を呼び出す。
        results.push_back(cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status,
                                                 nullptr, nullptr));
        statuses.push_back(exit_status);
    }

    // Assert
    for (std::size_t index = 0U; index < signal_numbers.size(); ++index)
    {
        // [確認_正常系 回数=3] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, results[index]) << signal_numbers[index];

        // [確認_正常系 回数=3] - statuses[index] が、異常終了の値 signal_numbers[index] の異常終了であること。
        EXPECT_THAT(statuses[index], AbnormalWith(static_cast<uint32_t>(signal_numbers[index])));
    }
}

// シェルがコマンドの異常終了を表す終了コード 139 を返した場合に、通常の終了のままとすることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, shell_exit_code_for_signaled_command_stays_exited)
{
    // Arrange
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // Pre-Assert

    // Act
    // [手順] - 自分に SIGSEGV を送るコマンドの終了コードを、シェルがそのまま返すコマンド文字列を実行する。
    int result =
        cplat_process_run_shell_sync("/bin/sh -c 'ulimit -c 0; kill -SEGV $$' 2>/dev/null; exit $?", nullptr,
                                     cplat_test_timespan_from_milliseconds(10000), &exit_status, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - exit_status が終了コード 139 (128 + SIGSEGV) の通常の終了であること。
    EXPECT_THAT(exit_status, ExitedWith(139));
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
    // [状態] - SIGCHLD を SIG_IGN に設定する。
    // [状態確認] - sigaction() の戻り値が 0 であること。
    ASSERT_EQ(0, sigaction(SIGCHLD, &ign_action, &old_action));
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    other_options.argv = sleep_argv;
    target_options.argv = sh_argv;

    // Pre-Assert

    // Act
    // [手順] - 長時間動作する別の子プロセスを起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&other_options, &other_child, nullptr, nullptr));
    // [手順] - すぐ終了する対象の子プロセスを起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&target_options, &target_child, nullptr, nullptr));
    // [手順] - 別の子プロセスが動作中に cplat_process_wait() で対象を待機する。
    int wait_result = cplat_process_wait(target_child, cplat_test_timespan_from_milliseconds(10000));

    // [手順] - SIG_IGN 環境下で終了の値の取得を試みる。
    int get_result = cplat_process_get_exit_status(target_child, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, wait_result); // [確認_正常系] - 別の子プロセス終了を待たずに対象の終了で CPLAT_OK が返ること。
    // [確認_正常系] - SIG_IGN による自動回収時は CPLAT_ERR_NOT_FOUND が返ること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, get_result);

    // [確認_正常系] - exit_status が、呼び出し前の値のままであること。
    EXPECT_THAT(exit_status, ProcessExitStatusEq(cplat_test_process_exit_status_unset()));

    // Cleanup
    (void)cplat_process_terminate(other_child);
    (void)cplat_process_wait(other_child, cplat_test_timespan_from_milliseconds(10000));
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    options.argv = argv;

    // Pre-Assert

    // Act
    // [手順] - SIGTERM を無視する子プロセスを起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process, nullptr, nullptr));
    // [手順] - 自発終了しないことを確認するため 50 ms 待機する。
    int before_kill = cplat_process_wait(process, cplat_test_timespan_from_milliseconds(50));
    int term_result = cplat_process_terminate(process); // [手順] - cplat_process_terminate() を呼び出す。
    int wait_result =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - cplat_process_wait() で終了を待機する。
    int get_result = cplat_process_get_exit_status(process, &exit_status); // [手順] - 終了の値を取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, before_kill); // [確認_正常系] - SIGKILL 前は時間切れとなること。
    EXPECT_EQ(CPLAT_OK, term_result);          // [確認_正常系] - cplat_process_terminate() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, wait_result);          // [確認_正常系] - cplat_process_wait() が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, get_result); // [確認_正常系] - cplat_process_get_exit_status() が CPLAT_OK を返すこと。

    // [確認_正常系] - exit_status が、異常終了の値 SIGKILL の異常終了であること。
    EXPECT_THAT(exit_status, AbnormalWith(SIGKILL));

    // Cleanup
    cplat_process_dispose(process);
}

// 待機が期限切れ以外で失敗した場合の詳細が、強制終了も失敗したときは強制終了のもの、成功したときは待機のものであることの確認
TEST(processTest, run_sync_reports_detail_matching_result_after_wait_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_start_stage failed_stage = CPLAT_PROCESS_START_STAGE_PREPARE;
    cplat_error failed_detail = {};
    cplat_error killed_detail = {};
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 2 回呼び出されること。
    // [Pre-Assert手順] - fork() から 1 回目は 149、2 回目は 150 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(149)))
        .WillOnce(Return(static_cast<pid_t>(150)));
    // [Pre-Assert確認_異常系] - waitpid() が WNOHANG を指定して 3 回呼び出されること。(2 回の待機と、2 回目の強制終了の後の回収であることの確認)
    // [Pre-Assert手順] - waitpid() から、errno に EINVAL を設定して -1 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, _, _, WNOHANG))
        .Times(3)
        .WillRepeatedly(
            [](const char *, const int, const char *, pid_t, int *, int) -> pid_t
            {
                errno = EINVAL;
                return -1;
            });
    // [Pre-Assert確認_異常系] - 149、SIGKILL を指定して kill() が 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から、errno に EPERM を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 149, SIGKILL))
        .WillOnce(
            [](const char *, const int, const char *, pid_t, int)
            {
                errno = EPERM;
                return -1;
            });
    // [Pre-Assert確認_正常系] - 150、SIGKILL を指定して kill() が 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 150, SIGKILL)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - SYS_pidfd_open、150、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から、errno に ENOSYS を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 150, 0, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = ENOSYS;
                return -1L;
            });

    // Act
    // [手順] - 待機と強制終了の両方が失敗する状態で、時間幅 0 を指定して cplat_process_run_sync() を呼び出す。
    int failed_rc =
        cplat_process_run_sync(&options, cplat_test_timespan_zero(), &exit_status, &failed_stage, &failed_detail);
    // [手順] - 待機だけが失敗する状態で、時間幅 0 を指定して cplat_process_run_sync() を呼び出す。
    int killed_rc = cplat_process_run_sync(&options, cplat_test_timespan_zero(), &exit_status, nullptr, &killed_detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, failed_rc); // [確認_異常系] - 1 回目の戻り値が CPLAT_ERR_UNKNOWN であること。
    // [確認_異常系] - 1 回目の段階が、起動した後の失敗を表す NONE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_NONE, failed_stage);
    // [確認_異常系] - 1 回目の詳細のコードが、強制終了の失敗の EPERM であること。
    EXPECT_EQ(static_cast<unsigned long>(EPERM), failed_detail.code);
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, killed_rc); // [確認_異常系] - 2 回目の戻り値が CPLAT_ERR_UNKNOWN であること。
    // [確認_異常系] - 2 回目の詳細のコードが、待機の失敗の EINVAL であること。
    EXPECT_EQ(static_cast<unsigned long>(EINVAL), killed_detail.code);
}

// Linux の cplat_process_run_sync() の実プロセス期限切れ、強制終了失敗、強制終了後タイムアウト経路の確認
TEST(processTest, timed_run_sync_handles_terminate_failure_and_post_terminate_timeout)
{
    // Arrange
    cplat_process_options real_options = {};
    char sleep_cmd[] = "/bin/sleep";
    char sleep_arg[] = "5";
    char *sleep_argv[] = {sleep_cmd, sleep_arg, nullptr};
    cplat_process_exit_status real_exit_status = cplat_test_process_exit_status_unset();
    real_options.argv = sleep_argv;

    // Pre-Assert

    // Act
    int real_timeout_rc = cplat_process_run_sync(
        &real_options, cplat_test_timespan_from_milliseconds(20), &real_exit_status, nullptr,
        nullptr); // [手順] - 実行時間が上限を超える実プロセスへ cplat_process_run_sync() を実行する。

    // Assert
    // [確認_正常系] - 期限切れ時に子プロセスを終了し CPLAT_ERR_TIMEOUT が返ること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, real_timeout_rc);
    EXPECT_THAT(real_exit_status, HasNoExitStatus()); // [確認_正常系] - exit_status が「値なし」であること。

    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_sys_wait> mock_sys_wait;
    cplat_process_options options = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 2 回呼び出されること。
    // [Pre-Assert手順] - fork() から 1 回目は 147、2 回目は 148 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(Return(static_cast<pid_t>(147)))
        .WillOnce(Return(static_cast<pid_t>(148)));
    // [Pre-Assert確認_正常系] - 147、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 0 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 147, _, WNOHANG)).WillOnce(Return(static_cast<pid_t>(0)));
    // [Pre-Assert確認_正常系] - 147、SIGKILL を指定して kill() が 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から、errno に EPERM を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 147, SIGKILL))
        .WillOnce(
            [](const char *, const int, const char *, pid_t, int)
            {
                errno = EPERM;
                return -1;
            });

    // [Pre-Assert確認_正常系] - 148、WNOHANG を指定して waitpid() が 1 回呼び出されること。
    // [Pre-Assert手順] - waitpid() から 0 を返す。
    EXPECT_CALL(mock_sys_wait, waitpid(_, _, _, 148, _, WNOHANG)).WillOnce(Return(static_cast<pid_t>(0)));
    // [Pre-Assert確認_正常系] - 148、SIGKILL を指定して kill() が 1 回呼び出されること。
    // [Pre-Assert手順] - kill() から 0 を返す。
    EXPECT_CALL(mock_unistd, kill(_, _, _, 148, SIGKILL)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - SYS_pidfd_open、148、0 を指定して syscall() が 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から 98 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_pidfd_open, 148, 0, _, _, _)).WillOnce(Return(98L));
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に 1 回目と 2 回目は 1 秒 0 ナノ秒、3 回目は 5 秒 0 ナノ秒を設定して、毎回 CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{1, 0}), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(cplat_monotonic_time{5, 0}), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - 1、CPLAT_PROCESS_TERMINATE_WAIT_MS を指定して poll() が 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から 0 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1, CPLAT_PROCESS_TERMINATE_WAIT_MS)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - 98 以外を指定した close() が、任意の回数呼び出されること。
    EXPECT_CALL(mock_unistd, close(_, _, _, _)).Times(testing::AnyNumber());
    // [Pre-Assert確認_正常系] - 98 を指定して close() が 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 98)).WillOnce(Return(0));

    // Act
    // [手順] - タイムアウト後の cplat_process_terminate() が失敗する経路を実行する。
    int term_fail_rc = cplat_process_run_sync(&options, cplat_test_timespan_zero(), &exit_status, nullptr, nullptr);
    // [手順] - 強制終了後の上限待機も時間切れになる経路を実行する。
    int post_timeout_rc = cplat_process_run_sync(&options, cplat_test_timespan_zero(), &exit_status, nullptr, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_terminate() の失敗結果 CPLAT_ERR_UNKNOWN がそのまま返ること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, term_fail_rc);
    // [確認_正常系] - 強制終了後待機が期限切れでも CPLAT_ERR_TIMEOUT が返ること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, post_timeout_rc);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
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
    // [確認_異常系] - nullptr の process で CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_process);
    // [確認_異常系] - nullptr の出力先で CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_output);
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
    // [状態確認] - 子プロセスを起動できること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process, nullptr, nullptr));

    // Act
    uint32_t running_pid = 0U;
    int running_rc = cplat_process_get_child_pid(process, &running_pid); // [手順] - 起動直後に PID を取得する。
    // [状態確認] - 子プロセスの終了を待てること。
    ASSERT_EQ(CPLAT_OK, cplat_process_wait(process, cplat_test_timespan_infinity()));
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
    // [Pre-Assert確認_正常系] - 継承可能なセキュリティ属性を指定した CreateFileU() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() からダミーの標準ハンドルを返す。
    EXPECT_CALL(
        mock_cplat,
        CreateFileU(_, _, _,
                    testing::Truly([](LPSECURITY_ATTRIBUTES attributes)
                                   { return (attributes != nullptr) && (attributes->bInheritHandle != FALSE); }),
                    _, _, _))
        .Times(3)
        .WillRepeatedly(Return(stdio_handle));
    // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が 1U、0U を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - InitializeProcThreadAttributeList() から 1 回目は必要サイズ 64 を設定して FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 1U, 0U, _))
        .WillOnce(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST, DWORD, DWORD, PSIZE_T size)
            {
                *size = 64U;
                return FALSE;
            })
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が 0U、PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ID 1000 のハンドルを設定して TRUE を返す。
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
    // [Pre-Assert確認_正常系] - DeleteProcThreadAttributeList() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DeleteProcThreadAttributeList(_, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));

    // Act
    // [手順] - NUL デバイスの標準入出力で起動する。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);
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
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    options.argv = argv; // [状態] - 終了コード 3 で終わる argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Act
    // [手順] - OS の API を実際に呼んで子を起動する。
    int result = cplat_process_run_sync(&options, cplat_test_timespan_infinity(), &exit_status, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - NUL デバイスの標準入出力で子を起動し、終了まで待てること。
    EXPECT_THAT(exit_status, ExitedWith(3)); // [確認_正常系] - 子の終了コード 3 を返すこと。
}
#endif /* PLATFORM_ */

// 起動ユーザーの指定 (cplat_process_identity) のテストで使う補助

/** 起動ユーザーの指定を持つ起動オプションで cplat_process_start() を呼びます (テストの補助。確認は含みません)。 */
static int start_with_identity(const cplat_process_identity *identity, cplat_process **process_out)
{
    char arg0[] = "command";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};

    options.argv = argv;
    options.identity = *identity;

    return cplat_process_start(&options, process_out, nullptr, nullptr);
}

#if defined(PLATFORM_LINUX)
static gid_t identity_test_groups[] = {10, 20};
static char identity_test_name[] = "cplat-test-user";
static char identity_test_home[] = "/cplat-test/home";
static char identity_test_shell[] = "/cplat-test/shell";

/** 固定値の起動用のトークンを準備します (テストの補助。確認は含みません)。 */
static void init_identity_test_token(cplat_account_token *token)
{
    memset(token, 0, sizeof(*token));
    token->uid = 1234;
    token->gid = 5678;
    token->groups = identity_test_groups;
    token->group_count = CPLAT_COUNTOF(identity_test_groups);
    token->name = identity_test_name;
    token->home = identity_test_home;
    token->shell = identity_test_shell;
}

/** 環境変数の配列から値を探し、見つからない場合は "(unset)" を返します (テストの補助。確認は含みません)。 */
static std::string find_env_text(char *const *envp, const char *key)
{
    const char *value = test_process_find_env_value(envp, key);

    return (value != nullptr) ? std::string(value) : std::string("(unset)");
}
#elif defined(PLATFORM_WINDOWS)
/** 標準入出力と属性リストの既定の動作を設定します (テストの補助。確認は含みません)。 */
static void set_windows_start_defaults(Mock_windows &mock_windows, Mock_cplat &mock_cplat, HANDLE stdio_handle)
{
    ON_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).WillByDefault(Return(stdio_handle));
    ON_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, LPPROC_THREAD_ATTRIBUTE_LIST list, DWORD, DWORD, PSIZE_T size)
            {
                if (list == nullptr)
                {
                    *size = 64U;
                    return FALSE;
                }

                return TRUE;
            });
    ON_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, _, _, _, _, _, _)).WillByDefault(Return(TRUE));
    ON_CALL(mock_windows, CloseHandle(_, _, _, _)).WillByDefault(Return(TRUE));
}

/** 起動したプロセスの情報を設定します (テストの補助。確認は含みません)。 */
static BOOL fill_process_information(LPPROCESS_INFORMATION info, HANDLE process_handle, HANDLE thread_handle)
{
    info->hProcess = process_handle;
    info->hThread = thread_handle;
    info->dwProcessId = 2000U;
    info->dwThreadId = 2001U;

    return TRUE;
}

/** S-1-5-21-1-2-3-<rid> の USER の識別子を作ります (テストの補助。確認は含みません)。 */
static cplat_account_id make_user_id(uint8_t rid)
{
    const uint8_t sid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,  0U, 1U, 0U,
                           0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, rid, 0U, 0U, 0U};
    cplat_account_id id = {};

    (void)cplat_internal_account_id_from_sid_bytes(sid, sizeof(sid), CPLAT_ACCOUNT_KIND_USER, &id);

    return id;
}

/** 環境変数ブロックを、項目の一覧へ分けます (テストの補助。確認は含みません)。 */
static std::vector<std::wstring> split_environment_block(LPVOID block)
{
    std::vector<std::wstring> entries;
    const wchar_t *cursor = static_cast<const wchar_t *>(block);

    while (cursor != nullptr && *cursor != L'\0')
    {
        entries.push_back(cursor);
        cursor += wcslen(cursor) + 1U;
    }

    return entries;
}

/** 指定した長さの ASCII の引数を作ります (テストの補助。確認は含みません)。 */
static std::string make_long_argument(size_t len)
{
    return std::string(len, 'a');
}
#endif /* PLATFORM_ */

// 起動ユーザーの指定が不正な組み合わせを、OS の起動関数を呼ばずに拒否することの確認
TEST(processTest, StartRejectsInvalidIdentity)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_unistd> mock_unistd;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif /* PLATFORM_ */
    cplat_account_token token = {};
    cplat_process *process = reinterpret_cast<cplat_process *>(0x10);
    cplat_process_identity undefined_flag = {};
    cplat_process_identity current_with_flag = {};
    cplat_process_identity current_with_pad = {};
    cplat_process_identity token_with_pad = {};

    undefined_flag.token = &token;
    undefined_flag.flags = 0x00000002U;
    current_with_flag.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT;
    current_with_pad.pad = 1U;
    token_with_pad.token = &token;
    token_with_pad.pad = 1U;

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - fork() が呼び出されないこと。(不正な指定が OS の起動関数の前に拒否されることの確認)
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessAsUserW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CreateProcessWithTokenW(_, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessWithTokenW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessWithLogonW() が呼び出されないこと。
#endif /* PLATFORM_ */

    // Act
    int flag_result = start_with_identity(&undefined_flag, &process); // [手順] - 未定義のフラグを指定する。
    int current_flag_result =
        start_with_identity(&current_with_flag, &process); // [手順] - token が NULL でフラグを指定する。
    int current_pad_result =
        start_with_identity(&current_with_pad, &process); // [手順] - token が NULL で非ゼロの pad を指定する。
    int token_pad_result =
        start_with_identity(&token_with_pad, &process); // [手順] - token が非 NULL で非ゼロの pad を指定する。

    // Assert
    // [確認_異常系] - 未定義のフラグで CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, flag_result);
    // [確認_異常系] - token が NULL でフラグを指定した場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, current_flag_result);
    // [確認_異常系] - token が NULL で非ゼロの pad を指定した場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, current_pad_result);
    // [確認_異常系] - token が非 NULL で非ゼロの pad を指定した場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, token_pad_result);
    // [確認_異常系] - 検証に失敗した場合に process を書き換えないこと。
    EXPECT_EQ(reinterpret_cast<cplat_process *>(0x10), process);
}

// ゼロ初期化の起動ユーザーの指定が、変更の前と同じ経路 (ID の切り替えなし) を通ることの確認
TEST(processTest, ZeroInitializedIdentityUsesCurrentUserPath)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process *process = nullptr;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    char arg0[] = "/bin/true";
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x810);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x811);
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x910));
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
#endif /* PLATFORM_ */
    char *argv[] = {arg0, nullptr};

    options.argv = argv; // [状態] - identity をゼロ初期化のままにする。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から子プロセスの pid 4300 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _)).WillOnce(Return(static_cast<pid_t>(4300)));
    EXPECT_CALL(mock_grp, setgroups(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - setgroups() が呼び出されないこと。(ID の切り替えがないことの確認)
    EXPECT_CALL(mock_unistd, setresgid(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - setresgid() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, setresuid(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - setresuid() が呼び出されないこと。
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce([process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                                  LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID,
                                                  LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
                  { return fill_process_information(info, process_handle, thread_handle); });
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateProcessAsUserW() が呼び出されないこと。
#endif /* PLATFORM_ */

    // Act
    // [手順] - ゼロ初期化の identity で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process); // [確認_正常系] - process が nullptr 以外であること。

    // Cleanup
    cplat_process_dispose(process);
}

#if defined(PLATFORM_LINUX)
// TOKEN の起動で、親プロセスは ID を切り替えず、fork() だけを呼ぶことの確認
TEST(processTest, TokenStartLeavesParentIdentityUnchanged)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};

    init_identity_test_token(&token);
    options.argv = argv;
    options.identity.token = &token; // [状態] - トークンを指定する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から子プロセスの pid 4301 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _)).WillOnce(Return(static_cast<pid_t>(4301)));
    EXPECT_CALL(mock_grp, setgroups(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - 親プロセスが setgroups() を呼び出さないこと。
    EXPECT_CALL(mock_unistd, setresgid(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - 親プロセスが setresgid() を呼び出さないこと。
    EXPECT_CALL(mock_unistd, setresuid(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - 親プロセスが setresuid() を呼び出さないこと。

    // Act
    // [手順] - TOKEN を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);
    uint32_t pid = 0U;
    int pid_result = cplat_process_get_child_pid(process, &pid); // [手順] - 起動した子の PID を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);     // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, pid_result); // [確認_正常系] - cplat_process_get_child_pid() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(4301U, pid);           // [確認_正常系] - fork() の戻り値の pid を保持すること。

    // Cleanup
    cplat_process_dispose(process);
}

// TOKEN の子プロセスが、setgroups、setresgid、setresuid の順に ID を切り替えてから execve を呼ぶことの確認
TEST(processTest, ChildWithTokenSwitchesIdentityInOrder)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    char arg0[] = "/cplat/process/test/command";
    char path_entry[] = "PATH=/bin";
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};
    testing::InSequence sequence;

    init_identity_test_token(&token);
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - setgroups() が要素数 2 と補助グループの配列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setgroups() から 0 を返す。
    EXPECT_CALL(mock_grp, setgroups(_, _, _, 2U, token.groups)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setresgid() が gid を 3 回指定して、setgroups() の次に 1 回呼び出されること。
    // [Pre-Assert手順] - setresgid() から 0 を返す。
    EXPECT_CALL(mock_unistd, setresgid(_, _, _, 5678U, 5678U, 5678U)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - setresuid() が uid を 3 回指定して、setresgid() の次に 1 回呼び出されること。
    // [Pre-Assert手順] - setresuid() から 0 を返す。
    EXPECT_CALL(mock_unistd, setresuid(_, _, _, 1234U, 1234U, 1234U)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - execve() が setresuid() の次に 1 回呼び出されること。
    // [Pre-Assert手順] - execve() から -1 を返す。
    EXPECT_CALL(mock_unistd, execve(_, _, _, StrEq(arg0), _, _)).WillOnce(Return(-1));

    // Act
    // [手順] - トークンを指定して test_process_run_child_with_token() を呼び出す。
    cplat_process_start_stage result = test_process_run_child_with_token(&options, envp, &token);

    // Assert
    // [確認_正常系] - execve() の失敗で段階 EXECUTE を返すこと。(ID の切り替えの後に execve() まで進むことの確認)
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, result);
}

// TOKEN の子プロセスが、setgroups の失敗で後続の関数と execve を呼ばず、段階 IDENTITY を返すことの確認
TEST(processTest, ChildWithTokenReportsSetgroupsFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    char arg0[] = "/cplat/process/test/command";
    char path_entry[] = "PATH=/bin";
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};

    init_identity_test_token(&token);
    options.argv = argv;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    options.stdout_spec.native_handle = 5;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - setgroups() が 1 回呼び出されること。
    // [Pre-Assert手順] - setgroups() から errno を EPERM に設定して -1 を返す。
    EXPECT_CALL(mock_grp, setgroups(_, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, size_t, const gid_t *)
            {
                errno = EPERM;
                return -1;
            });
    // [Pre-Assert確認_異常系] - setresgid() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, setresgid(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - setresuid() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, setresuid(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - dup2() が呼び出されないこと。(標準入出力の設定へ進まないことの確認)
    EXPECT_CALL(mock_unistd, dup2(_, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - execve() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - 標準エラー出力へ何も書き込まれないこと。
    EXPECT_CALL(mock_unistd, write(_, _, _, _, _, _)).Times(0);

    // Act
    // [手順] - setgroups() が失敗する状態で test_process_run_child_with_token() を呼び出す。
    cplat_process_start_stage result = test_process_run_child_with_token(&options, envp, &token);
    int result_errno = errno;

    // Assert
    // [確認_異常系] - setgroups() の失敗で段階 IDENTITY を返すこと。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, result);
    EXPECT_EQ(EPERM, result_errno); // [確認_異常系] - setgroups() の失敗の errno が残ること。
}

// TOKEN の子プロセスが、setresgid の失敗で setresuid と execve を呼ばず、段階 IDENTITY を返すことの確認
TEST(processTest, ChildWithTokenReportsSetresgidFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    char arg0[] = "/cplat/process/test/command";
    char path_entry[] = "PATH=/bin";
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};

    init_identity_test_token(&token);
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - setgroups() が 1 回呼び出されること。
    // [Pre-Assert手順] - setgroups() から 0 を返す。
    EXPECT_CALL(mock_grp, setgroups(_, _, _, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - setresgid() が 1 回呼び出されること。
    // [Pre-Assert手順] - setresgid() から errno を EAGAIN に設定して -1 を返す。
    EXPECT_CALL(mock_unistd, setresgid(_, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, gid_t, gid_t, gid_t)
            {
                errno = EAGAIN;
                return -1;
            });
    // [Pre-Assert確認_異常系] - setresuid() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, setresuid(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - execve() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - 標準エラー出力へ何も書き込まれないこと。
    EXPECT_CALL(mock_unistd, write(_, _, _, _, _, _)).Times(0);

    // Act
    // [手順] - setresgid() が失敗する状態で test_process_run_child_with_token() を呼び出す。
    cplat_process_start_stage result = test_process_run_child_with_token(&options, envp, &token);
    int result_errno = errno;

    // Assert
    // [確認_異常系] - setresgid() の失敗で段階 IDENTITY を返すこと。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, result);
    EXPECT_EQ(EAGAIN, result_errno); // [確認_異常系] - setresgid() の失敗の errno が残ること。
}

// TOKEN の子プロセスが、setresuid の失敗で execve を呼ばず、段階 IDENTITY を返すことの確認
TEST(processTest, ChildWithTokenReportsSetresuidFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    char arg0[] = "/cplat/process/test/command";
    char path_entry[] = "PATH=/bin";
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};

    init_identity_test_token(&token);
    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - setgroups() が 1 回呼び出されること。
    // [Pre-Assert手順] - setgroups() から 0 を返す。
    EXPECT_CALL(mock_grp, setgroups(_, _, _, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - setresgid() が 1 回呼び出されること。
    // [Pre-Assert手順] - setresgid() から 0 を返す。
    EXPECT_CALL(mock_unistd, setresgid(_, _, _, _, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - setresuid() が 1 回呼び出されること。
    // [Pre-Assert手順] - setresuid() から errno を EACCES に設定して -1 を返す。
    EXPECT_CALL(mock_unistd, setresuid(_, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, uid_t, uid_t, uid_t)
            {
                errno = EACCES;
                return -1;
            });
    // [Pre-Assert確認_異常系] - execve() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, execve(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - 標準エラー出力へ何も書き込まれないこと。
    EXPECT_CALL(mock_unistd, write(_, _, _, _, _, _)).Times(0);

    // Act
    // [手順] - setresuid() が失敗する状態で test_process_run_child_with_token() を呼び出す。
    cplat_process_start_stage result = test_process_run_child_with_token(&options, envp, &token);
    int result_errno = errno;

    // Assert
    // [確認_異常系] - setresuid() の失敗で段階 IDENTITY を返すこと。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, result);
    EXPECT_EQ(EACCES, result_errno); // [確認_異常系] - setresuid() の失敗の errno が残ること。
}

// フラグありの起動で、ユーザーの環境、セッションの環境、env_overrides の順に後のものが勝つことの確認
TEST(processTest, LaunchEnvironmentAppliesUserSessionAndOverridesInOrder)
{
    // Arrange
    cplat_account_token token = {};
    cplat_internal_process_launch launch = {};
    char session_shell[] = "SHELL=/cplat-test/session-shell";
    char session_var[] = "CPLAT_SESSION_VAR=session";
    char override_user[] = "USER=override-user";
    char *session_env[] = {session_shell, session_var, nullptr};
    char *overrides[] = {override_user, nullptr};
    char **envp = nullptr;

    init_identity_test_token(&token);
    launch.token = &token;
    launch.load_user_environment = 1; // [状態] - ユーザーの環境を用意する指定にする。
    launch.session_env = session_env; // [状態] - セッションの環境に SHELL と CPLAT_SESSION_VAR を指定する。

    // Act
    int result = test_process_build_launch_environment(
        &launch, overrides, &envp); // [手順] - env_overrides で USER を上書きして、環境変数の配列を作る。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, envp);    // [状態確認] - 環境変数の配列が作られること。
    // [確認_正常系] - HOME がトークンのユーザーの値であること。
    EXPECT_EQ(std::string("/cplat-test/home"), find_env_text(envp, "HOME"));
    // [確認_正常系] - USER が env_overrides の値であること。(env_overrides が勝つことの確認)
    EXPECT_EQ(std::string("override-user"), find_env_text(envp, "USER"));
    // [確認_正常系] - LOGNAME がトークンのユーザーの値であること。
    EXPECT_EQ(std::string("cplat-test-user"), find_env_text(envp, "LOGNAME"));
    // [確認_正常系] - SHELL がセッションの環境の値であること。(セッションの環境がユーザーの環境に勝つことの確認)
    EXPECT_EQ(std::string("/cplat-test/session-shell"), find_env_text(envp, "SHELL"));
    // [確認_正常系] - セッションの環境の変数が入ること。
    EXPECT_EQ(std::string("session"), find_env_text(envp, "CPLAT_SESSION_VAR"));

    // Cleanup
    test_process_free_envp(envp);
}

// フラグなしの起動で、ユーザーの環境変数を加えず、親の環境を基にすることの確認
TEST(processTest, LaunchEnvironmentWithoutFlagKeepsParentEnvironment)
{
    // Arrange
    cplat_account_token token = {};
    cplat_internal_process_launch launch = {};
    char **envp = nullptr;
    const char *parent_logname = getenv("LOGNAME");
    std::string parent_text = (parent_logname != nullptr) ? std::string(parent_logname) : std::string("(unset)");

    init_identity_test_token(&token);
    launch.token = &token; // [状態] - トークンを指定し、ユーザーの環境を用意する指定にしない。

    // Act
    int result = test_process_build_launch_environment(&launch, nullptr,
                                                       &envp); // [手順] - env_overrides なしで、環境変数の配列を作る。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, envp);    // [状態確認] - 環境変数の配列が作られること。
    // [確認_正常系] - LOGNAME が親の値のままであること。(ユーザーの環境を加えないことの確認)
    EXPECT_EQ(parent_text, find_env_text(envp, "LOGNAME"));
    // [確認_正常系] - HOME がトークンのユーザーの値でないこと。
    EXPECT_NE(std::string("/cplat-test/home"), find_env_text(envp, "HOME"));

    // Cleanup
    test_process_free_envp(envp);
}

// フラグありの起動で、トークンの項目が欠けている場合と確保に失敗する場合に、起動しないことの確認
TEST(processTest, TokenStartWithUserEnvironmentReportsIncompleteTokenAndAllocationFailure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};

    init_identity_test_token(&token);
    options.argv = argv;
    options.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT;
    options.identity.token = &token; // [状態] - ユーザーの環境を用意する TOKEN を指定する。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _)).Times(0); // [Pre-Assert確認_異常系] - fork() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - cplat_calloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr)).WillOnce(DoDefault());
    // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、2 回目以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_malloc(_)).WillOnce(Return(nullptr)).WillRepeatedly(DoDefault());

    // Act
    char *saved_shell = token.shell;
    token.shell = nullptr;
    // [手順] - shell が nullptr のトークンを指定する。
    int incomplete_result = cplat_process_start(&options, &process, nullptr, nullptr);
    token.shell = saved_shell;
    // [手順] - 環境変数の配列の確保が失敗する状態で起動する。
    int array_result = cplat_process_start(&options, &process, nullptr, nullptr);
    // [手順] - 環境変数の項目の確保が失敗する状態で起動する。
    int entry_result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - 項目が欠けたトークンで CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, incomplete_result);
    // [確認_異常系] - 配列の確保の失敗で CPLAT_ERR_OUT_OF_MEMORY を返すこと。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, array_result);
    // [確認_異常系] - 項目の確保の失敗で CPLAT_ERR_OUT_OF_MEMORY を返すこと。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, entry_result);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - process が nullptr のままであること。
}

// 内部の起動関数が、NULL の引数を拒否し、fork() の失敗の詳細を記録することの確認
TEST(processTest, StartLaunchRejectsNullArgumentsAndReportsForkFailureDetail)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    cplat_internal_process_launch launch = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};

    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fork() が 1 回呼び出されること。
    // [Pre-Assert手順] - fork() から errno を EAGAIN に設定して -1 を返す。
    EXPECT_CALL(mock_unistd, fork(_, _, _))
        .WillOnce(
            [](const char *, const int, const char *)
            {
                errno = EAGAIN;
                return static_cast<pid_t>(-1);
            });

    // Act
    // [手順] - options に nullptr を指定する。
    int options_result = cplat_internal_process_start_launch(nullptr, &launch, &process, nullptr, nullptr);
    // [手順] - launch に nullptr を指定する。
    int launch_result = cplat_internal_process_start_launch(&options, nullptr, &process, nullptr, nullptr);
    // [手順] - process_out に nullptr を指定する。
    int output_result = cplat_internal_process_start_launch(&options, &launch, nullptr, nullptr, nullptr);
    // [手順] - fork() が失敗する状態で詳細を指定して呼び出す。
    int fork_result = cplat_internal_process_start_launch(&options, &launch, &process, &stage, &detail);

    // Assert
    // [確認_異常系] - options が nullptr の場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, options_result);
    // [確認_異常系] - launch が nullptr の場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, launch_result);
    // [確認_異常系] - process_out が nullptr の場合に CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, output_result);
    // [確認_異常系] - fork() の失敗で EAGAIN に対応する CPLAT_ERR_BUSY を返すこと。
    EXPECT_EQ(CPLAT_ERR_BUSY, fork_result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage);        // [確認_異常系] - 段階が PREPARE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain);         // [確認_異常系] - 詳細のドメインが errno であること。
    EXPECT_EQ(static_cast<unsigned long>(EAGAIN), detail.code); // [確認_異常系] - 詳細のコードが EAGAIN であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_BUSY であること。
}

/** 一時ディレクトリを作ります (テストの補助。確認は含みません)。 */
static std::string make_managed_temp_dir()
{
    char path[] = "/tmp/cplat_managed_XXXXXX";

    if (mkdtemp(path) == nullptr)
    {
        return std::string();
    }

    return std::string(path);
}

/** ファイルの内容を読みます。ファイルがない場合は空文字列を返します (テストの補助。確認は含みません)。 */
static std::string read_text_file(const std::string &path)
{
    std::string text;
    FILE *fp = std::fopen(path.c_str(), "r");

    if (fp == nullptr)
    {
        return text;
    }

    char buffer[256];
    size_t n;
    while ((n = std::fread(buffer, 1U, sizeof(buffer), fp)) > 0U)
    {
        text.append(buffer, n);
    }

    std::fclose(fp);

    return text;
}

/** ファイルに書かれた PID を、書かれるまで最大 10 秒待って読みます (テストの補助。確認は含みません)。 */
static pid_t wait_pid_file(const std::string &path)
{
    for (int i = 0; i < 1000; i++)
    {
        std::string text = read_text_file(path);
        if (!text.empty() && text.back() == '\n')
        {
            return static_cast<pid_t>(std::atoi(text.c_str()));
        }

        usleep(10000);
    }

    return 0;
}

/** プロセスが存在しないか、ゾンビであることを、最大 10 秒待って判定します (テストの補助。確認は含みません)。 */
static bool wait_process_gone(const pid_t pid)
{
    char path[64];

    std::snprintf(path, sizeof(path), "/proc/%d/stat", static_cast<int>(pid));
    for (int i = 0; i < 1000; i++)
    {
        std::string stat_text = read_text_file(path);
        size_t pos = stat_text.rfind(')');
        if (stat_text.empty() ||
            (pos != std::string::npos && pos + 2U < stat_text.size() && stat_text[pos + 2U] == 'Z'))
        {
            return true;
        }

        usleep(10000);
    }

    return false;
}

/** 取り込んだ出力を、出力元ごとに蓄えます (テストの補助。確認は含みません)。 */
struct managed_output_record
{
    std::string out;
    std::string err;
    size_t calls = 0U;
};

/** 取り込んだ出力を managed_output_record へ追記するコールバックです (テストの補助。確認は含みません)。 */
static void record_managed_output(cplat_process_output_stream stream, const char *data, size_t size, void *context)
{
    managed_output_record *record = static_cast<managed_output_record *>(context);

    record->calls++;
    if (stream == CPLAT_PROCESS_OUTPUT_STREAM_STDOUT)
    {
        record->out.append(data, size);
    }
    else
    {
        record->err.append(data, size);
    }
}

// 子孫の管理を有効にした同期の実行で、期限切れの後に孫プロセスが残らないことの確認
TEST(processTest, managed_run_sync_leaves_no_grandchild_after_timeout)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "/grandchild.pid";
    std::string script = "/bin/sleep 30 & echo $! > '" + pid_file + "'; wait";
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    std::vector<char> arg2(script.begin(), script.end());
    arg2.push_back('\0');
    char *argv[] = {arg0, arg1, arg2.data(), nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.termination_scope =
        CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 孫の sleep を起動する子を、子孫の管理を有効にして実行する。

    // Pre-Assert

    // Act
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(3000), &exit_status, nullptr,
                               nullptr); // [手順] - 期限 3000 ms、猶予時間 0 で cplat_process_run_sync() を呼び出す。
    pid_t grandchild = wait_pid_file(pid_file);
    bool gone = (grandchild > 0) ? wait_process_gone(grandchild) : false;

    // Assert
    // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_正常系] - exit_status が「値なし」であること。
    EXPECT_GT(grandchild, 0);                    // [確認_正常系] - 孫プロセスの PID を取得できたこと。
    EXPECT_TRUE(gone); // [確認_正常系] - 孫プロセスが残っていないこと。(子孫まで強制終了されることの確認)

    // Cleanup
    std::remove(pid_file.c_str());
    rmdir(dir.c_str());
}

// 猶予時間が 0 より大きい場合に、終了の依頼を受けた子が後始末をしてから終了することの確認
TEST(processTest, managed_run_sync_requests_termination_and_lets_child_clean_up)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string mark_file = dir + "/cleaned";
    std::string script = "trap \"echo cleaned > '" + mark_file + "'; exit 3\" TERM; /bin/sleep 60 & wait";
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    std::vector<char> arg2(script.begin(), script.end());
    arg2.push_back('\0');
    char *argv[] = {arg0, arg1, arg2.data(), nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    // [状態] - SIGTERM で後始末をする子を、猶予時間 30 秒で実行する。
    options.termination_grace_period = cplat_test_timespan_from_milliseconds(30000);

    // Pre-Assert

    // Act
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(3000), &exit_status, nullptr,
                                        nullptr); // [手順] - 期限 3000 ms で cplat_process_run_sync() を呼び出す。
    long long elapsed_ms = static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());

    // Assert
    // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    // [確認_正常系] - 子の後始末の目印が書かれていること。(終了の依頼が子へ届くことの確認)
    EXPECT_EQ("cleaned\n", read_text_file(mark_file));
    // [確認_正常系] - 経過時間が 20000 ms 未満であること。(子が終了した時点で猶予を待たずに進むことの確認)
    EXPECT_LT(elapsed_ms, 20000LL);

    // Cleanup
    std::remove(mark_file.c_str());
    rmdir(dir.c_str());
}

// 終了の依頼を無視する子が、猶予の後に強制終了されることの確認
TEST(processTest, managed_run_sync_kills_child_ignoring_termination_request_after_grace)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "/child.pid";
    std::string script = "trap '' TERM; echo $$ > '" + pid_file + "'; while :; do /bin/sleep 0.1; done";
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    std::vector<char> arg2(script.begin(), script.end());
    arg2.push_back('\0');
    char *argv[] = {arg0, arg1, arg2.data(), nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    options.termination_grace_period =
        cplat_test_timespan_from_milliseconds(500); // [状態] - SIGTERM を無視する子を、猶予時間 500 ms で実行する。

    // Pre-Assert

    // Act
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(3000), &exit_status, nullptr,
                                        nullptr); // [手順] - 期限 3000 ms で cplat_process_run_sync() を呼び出す。
    long long elapsed_ms = static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    pid_t child = wait_pid_file(pid_file);
    bool gone = (child > 0) ? wait_process_gone(child) : false;

    // Assert
    // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    // [確認_正常系] - 経過時間が 3450 ms 以上であること。(期限と猶予時間を待ってから強制終了することの確認)
    EXPECT_GE(elapsed_ms, 3450LL);
    EXPECT_GT(child, 0); // [確認_正常系] - 子の PID を取得できたこと。
    // [確認_正常系] - 子が残っていないこと。(猶予の後に強制終了されることの確認)
    EXPECT_TRUE(gone);

    // Cleanup
    if (child > 0 && !gone)
    {
        // 残っている子は、回収するまで PID が再利用されないため、ほかのプロセスへ送ることはない。
        (void)kill(child, SIGKILL);       /* 後始末の経路のため、戻り値は明示的に破棄する。 */
        (void)waitpid(child, nullptr, 0); /* 後始末の経路のため、戻り値は明示的に破棄する。 */
    }

    std::remove(pid_file.c_str());
    rmdir(dir.c_str());
}

// 子孫の管理を有効にしたプロセスへの cplat_process_terminate() で、孫プロセスも終了することの確認
TEST(processTest, managed_terminate_kills_grandchild)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "/grandchild.pid";
    std::string script = "/bin/sleep 30 & echo $! > '" + pid_file + "'; wait";
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    std::vector<char> arg2(script.begin(), script.end());
    arg2.push_back('\0');
    char *argv[] = {arg0, arg1, arg2.data(), nullptr};
    cplat_process_options options = {};
    cplat_process *process = nullptr;

    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    // [状態] - 子孫の管理を有効にして、孫を起動する子を起動する。
    // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process, nullptr, nullptr));
    pid_t grandchild = wait_pid_file(pid_file);
    ASSERT_GT(grandchild, 0); // [状態確認] - 孫プロセスの PID を取得できること。

    // Pre-Assert

    // Act
    int terminate_result = cplat_process_terminate(process); // [手順] - cplat_process_terminate() を呼び出す。
    int wait_result =
        cplat_process_wait(process, cplat_test_timespan_infinity()); // [手順] - 直接の子の終了を待機する。

    // Assert
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, wait_result);      // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_TRUE(wait_process_gone(grandchild)); // [確認_正常系] - 孫プロセスが残っていないこと。

    // Cleanup
    cplat_process_dispose(process);
    std::remove(pid_file.c_str());
    rmdir(dir.c_str());
}

// shell_route を有効にすると #! 行のないスクリプトが /bin/sh 経由で実行され、無効では起動の失敗になることの確認
TEST(processTest, shell_route_runs_script_without_shebang)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string script_path = dir + "/noshebang";
    {
        FILE *fp = std::fopen(script_path.c_str(), "w");
        // [状態] - #! 行のないスクリプトを書き出す。
        // [状態確認] - std::fopen() の戻り値が nullptr 以外であること。
        ASSERT_NE(nullptr, fp);
        std::fputs("exit $(($1 + 2))\n", fp);
        std::fclose(fp);
        // [状態] - スクリプトに実行権限を付ける。
        // [状態確認] - chmod() の戻り値が 0 であること。
        ASSERT_EQ(0, chmod(script_path.c_str(), 0755));
    }
    std::vector<char> path_arg(script_path.begin(), script_path.end());
    path_arg.push_back('\0');
    char arg1[] = "3";
    char *argv_path[] = {path_arg.data(), arg1, nullptr};
    char name_arg[] = "noshebang";
    char *argv_name[] = {name_arg, arg1, nullptr};
    std::string path_env = "PATH=" + dir;
    std::vector<char> path_env_arg(path_env.begin(), path_env.end());
    path_env_arg.push_back('\0');
    char *env_overrides[] = {path_env_arg.data(), nullptr};
    cplat_process_options route_options = {};
    cplat_process_options never_options = {};
    cplat_process_options search_options = {};
    cplat_process_exit_status route_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status never_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status search_status = cplat_test_process_exit_status_unset();
    cplat_process_start_stage never_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error never_detail = {};

    route_options.argv = argv_path;
    route_options.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE; // [状態] - シェルへの回送を有効にする。
    never_options.argv = argv_path; // [状態] - シェルへの回送を無効のままにする。
    search_options.argv = argv_name;
    search_options.env_overrides = env_overrides;
    search_options.shell_route =
        CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE; // [状態] - PATH の探索で見つけたファイルを回送させる。

    // Pre-Assert

    // Act
    int route_result = cplat_process_run_sync(&route_options, cplat_test_timespan_from_milliseconds(10000),
                                              &route_status, nullptr, nullptr); // [手順] - 回送を有効にして実行する。
    int never_result =
        cplat_process_run_sync(&never_options, cplat_test_timespan_from_milliseconds(10000), &never_status,
                               &never_stage, &never_detail); // [手順] - 回送を無効にして実行する。
    int search_result =
        cplat_process_run_sync(&search_options, cplat_test_timespan_from_milliseconds(10000), &search_status, nullptr,
                               nullptr); // [手順] - PATH の探索を伴って、回送を有効にして実行する。

    // Assert
    EXPECT_EQ(CPLAT_OK, route_result); // [確認_正常系] - 回送を有効にした実行の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 終了コードが 5 であること。(/bin/sh が引数 3 を受け取って実行したことの確認)
    EXPECT_THAT(route_status, ExitedWith(5));
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, never_result); // [確認_異常系] - 回送を無効にした実行が失敗すること。
    // [確認_異常系] - 回送を無効にした実行の段階が EXECUTE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, never_stage);
    // [確認_異常系] - 回送を無効にした実行の詳細のコードが ENOEXEC であること。
    EXPECT_EQ(static_cast<unsigned long>(ENOEXEC), never_detail.code);
    EXPECT_EQ(CPLAT_OK, search_result);        // [確認_正常系] - PATH の探索を伴う実行の戻り値が CPLAT_OK であること。
    EXPECT_THAT(search_status, ExitedWith(5)); // [確認_正常系] - PATH の探索を伴う実行の終了コードが 5 であること。

    // Cleanup
    std::remove(script_path.c_str());
    rmdir(dir.c_str());
}

// shell_route を有効にしても、見つからないコマンドはシェルへ回さないことの確認
TEST(processTest, shell_route_does_not_route_missing_command)
{
    // Arrange
    char arg0[] = "/nonexistent/cplat_missing_command";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;

    options.argv = argv;
    options.shell_route =
        CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE; // [状態] - 存在しないコマンドを回送の有効で指定する。

    // Pre-Assert

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。(シェルへ回さず起動の失敗となることの確認)
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage); // [確認_異常系] - 段階が EXECUTE であること。
    EXPECT_THAT(exit_status, HasNoExitStatus());         // [確認_異常系] - exit_status が「値なし」であること。
}

// cplat_process_run_shell_sync() で、パイプを含むコマンド文字列が実行できることの確認
TEST(processTest, run_shell_sync_runs_pipeline)
{
    // Arrange
    managed_output_record record;
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = record_managed_output;
    options.output_context = &record; // [状態] - 標準出力を取り込む。

    // Pre-Assert

    // Act
    int result = cplat_process_run_shell_sync("printf 'abc\\ndef\\n' | /usr/bin/tail -n 1; exit 6", &options,
                                              cplat_test_timespan_from_milliseconds(10000), &exit_status, nullptr,
                                              nullptr); // [手順] - パイプを含むコマンド文字列を実行する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(6)); // [確認_正常系] - 終了コードが 6 であること。
    EXPECT_EQ("def\n", record.out); // [確認_正常系] - 取り込んだ標準出力が "def\n" であること。(パイプが働くことの確認)
}

// cplat_process_run_shell_sync() の期限切れで、パイプの両側のプロセスが残らないことの確認
TEST(processTest, run_shell_sync_timeout_leaves_no_pipeline_process)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string left_file = dir + "/left.pid";
    std::string right_file = dir + "/right.pid";
    std::string command = "/bin/sh -c 'echo $$ > \"" + left_file +
                          "\"; exec /bin/sleep 30' | /bin/sh -c 'echo $$ > \"" + right_file + "\"; exec /bin/sleep 30'";
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // Pre-Assert

    // Act
    int result = cplat_process_run_shell_sync(
        command.c_str(), nullptr, cplat_test_timespan_from_milliseconds(3000), &exit_status, nullptr,
        nullptr); // [手順] - 期限 3000 ms でパイプの両側が止まらないコマンドを実行する。
    pid_t left = wait_pid_file(left_file);
    pid_t right = wait_pid_file(right_file);

    // Assert
    // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    EXPECT_GT(left, 0);                                 // [確認_正常系] - パイプの左側の PID を取得できたこと。
    EXPECT_GT(right, 0);                                // [確認_正常系] - パイプの右側の PID を取得できたこと。
    EXPECT_TRUE(left > 0 && wait_process_gone(left));   // [確認_正常系] - パイプの左側が残っていないこと。
    EXPECT_TRUE(right > 0 && wait_process_gone(right)); // [確認_正常系] - パイプの右側が残っていないこと。

    // Cleanup
    std::remove(left_file.c_str());
    std::remove(right_file.c_str());
    rmdir(dir.c_str());
}

// 出力の取り込みで、標準出力と標準エラー出力がそれぞれの出力元でコールバックへ届き、64 KiB を超えても止まらないことの確認
TEST(processTest, output_callback_receives_stdout_and_stderr_without_stalling)
{
    // Arrange
    managed_output_record record;
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    char arg2[] = "/usr/bin/head -c 200000 /dev/zero; printf err-text >&2; /usr/bin/head -c 100000 /dev/zero >&2";
    char *argv[] = {arg0, arg1, arg2, nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = record_managed_output;
    options.output_context = &record; // [状態] - 子孫の管理を有効にせず、標準出力と標準エラー出力の両方を取り込む。

    // Pre-Assert

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(20000), &exit_status, nullptr,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(0)); // [確認_正常系] - 終了コードが 0 であること。
    EXPECT_EQ(200000U, record.out.size());   // [確認_正常系] - 標準出力として 200000 byte を受け取ること。
    EXPECT_EQ(100008U, record.err.size());   // [確認_正常系] - 標準エラー出力として 100008 byte を受け取ること。
    EXPECT_EQ("err-text", record.err.substr(0U, 8U)); // [確認_正常系] - 標準エラー出力の先頭が "err-text" であること。
}

// 出力の取り込みの後、子孫がパイプを開いたまま残っても、上限の時間で戻ることの確認
TEST(processTest, output_callback_drain_is_bounded_when_descendant_holds_pipe)
{
    // Arrange
    managed_output_record record;
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    char arg2[] = "echo first; (/bin/sleep 30) & exit 0";
    char *argv[] = {arg0, arg1, arg2, nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = record_managed_output;
    options.output_context = &record; // [状態] - 書き込み側を開いたままの孫を残して終了する子の標準出力を取り込む。

    // Pre-Assert

    // Act
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(20000), &exit_status, nullptr,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。
    long long elapsed_ms = static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(0)); // [確認_正常系] - 終了コードが 0 であること。
    EXPECT_EQ("first\n", record.out);        // [確認_正常系] - 子が書いた出力を受け取ること。
    // [確認_正常系] - 経過時間が 2900 ms 以上であること。(読み切りを上限まで待つことの確認)
    EXPECT_GE(elapsed_ms, 2900LL);
    // [確認_正常系] - 経過時間が 15000 ms 未満であること。(孫の終了を待たずに戻ることの確認)
    EXPECT_LT(elapsed_ms, 15000LL);
}

// 子孫の管理で、子のプロセス グループを作れない場合に、プログラムを実行せずに失敗を返すことの確認
TEST(processTest, managed_start_reports_setpgid_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};

    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 子孫の管理を有効にする。
    // [状態] - 子が呼び出す setpgid() から、errno を EPERM に設定して -1 を返す。
    ON_CALL(mock_unistd, setpgid(_, _, _, 0, 0))
        .WillByDefault(
            [](const char *, const int, const char *, pid_t, pid_t)
            {
                errno = EPERM;
                return -1;
            });

    // Pre-Assert

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);
    int remaining = waitpid(-1, nullptr, WNOHANG); // [手順] - 回収していない子の有無を調べる。
    int remaining_errno = errno;

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が EPERM に対応する CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage);       // [確認_異常系] - 段階が PREPARE であること。
    EXPECT_EQ(static_cast<unsigned long>(EPERM), detail.code); // [確認_異常系] - 詳細のコードが EPERM であること。
    EXPECT_EQ(nullptr, process);                               // [確認_異常系] - process が nullptr のままであること。
    EXPECT_EQ(-1, remaining);                                  // [確認_異常系] - 回収していない子がないこと。
    EXPECT_EQ(ECHILD, remaining_errno); // [確認_異常系] - waitpid() の失敗の理由が ECHILD であること。
}

// 出力の取り込みのパイプの作成に失敗した場合に、起動せずに失敗を返すことの確認
TEST(processTest, output_callback_reports_pipe_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    managed_output_record record;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;

    options.argv = argv;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = record_managed_output;
    options.output_context = &record; // [状態] - 標準出力の取り込みを指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - pipe2() が 1 回呼び出されること。
    // [Pre-Assert手順] - pipe2() から EMFILE を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, pipe2(_, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int *, int)
            {
                errno = EMFILE;
                return -1;
            });
    EXPECT_CALL(mock_unistd, fork(_, _, _)).Times(0); // [Pre-Assert確認_異常系] - fork() が呼び出されないこと。

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_process_run_sync() の戻り値が EMFILE に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_errno(EMFILE), result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_STDIO, stage); // [確認_異常系] - 段階が STDIO であること。
    EXPECT_THAT(exit_status, HasNoExitStatus());       // [確認_異常系] - exit_status が「値なし」であること。
}

/** 回収していない子がないことを判定します (テストの補助。確認は含みません)。 */
static bool has_no_child()
{
    return waitpid(-1, nullptr, WNOHANG) == -1 && errno == ECHILD;
}

/** 起動の失敗を返す実行の条件と、期待する結果です (テストの補助)。 */
struct linux_start_failure_case
{
    const char *name;
    const cplat_process_options *options;
    int result;
    cplat_process_start_stage stage;
    int errno_value;
    int pad;
};

// 実際の子の準備の失敗が、段階と errno で親へ返り、子が残らず、診断が出ないことの確認 (Linux)
// cplat-req: id=CPLAT-RUNTIME-FUNC-026; uuid=a38e8bc2-e4c4-48c7-aaee-7b26f7e562d4
TEST(processTest, real_start_failures_return_stage_and_errno_without_leaving_child)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string script_path = dir + "/noshebang";
    {
        int fd = ::open(script_path.c_str(), O_CREAT | O_WRONLY | O_TRUNC, 0755);
        ASSERT_GE(fd, 0); // [状態確認] - fd が 0 以上であること。
        // [状態] - #! 行のないスクリプトを書き出す。
        // [状態確認] - write() の戻り値が書き込んだ長さであること。
        ASSERT_EQ(5, ::write(fd, "true\n", 5U));
        (void)::close(fd);
    }
    int err_pipe[2] = {-1, -1};
    // [状態] - 子の標準エラー出力を受け取るパイプを作る。
    // [状態確認] - pipe2() の戻り値が 0 であること。
    ASSERT_EQ(0, ::pipe2(err_pipe, O_CLOEXEC));
    char true_arg[] = "/bin/true";
    char missing_arg[] = "/nonexistent/cplat_missing_command";
    std::vector<char> script_arg(script_path.c_str(), script_path.c_str() + script_path.size() + 1U);
    char *true_argv[] = {true_arg, nullptr};
    char *missing_argv[] = {missing_arg, nullptr};
    char *script_argv[] = {script_arg.data(), nullptr};
    cplat_process_options base = {};
    base.stderr_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    base.stderr_spec.native_handle = err_pipe[1];
    cplat_process_options missing_program = base;
    missing_program.argv = missing_argv; // [状態] - 存在しないプログラムを指定する。
    cplat_process_options missing_directory = base;
    missing_directory.argv = true_argv;
    // [状態] - 存在しない作業ディレクトリを指定する。
    missing_directory.working_directory = "/nonexistent/cplat_missing_dir";
    cplat_process_options closed_descriptor = base;
    closed_descriptor.argv = true_argv;
    closed_descriptor.stdout_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    closed_descriptor.stdout_spec.native_handle = 1000; // [状態] - 開いていない番号 1000 を標準出力に指定する。
    cplat_process_options non_executable = base;
    non_executable.argv = script_argv; // [状態] - 直接実行できないファイルを指定する。
    const linux_start_failure_case cases[] = {
        {"missing program", &missing_program, CPLAT_ERR_NOT_FOUND, CPLAT_PROCESS_START_STAGE_EXECUTE, ENOENT, 0},
        {"missing directory", &missing_directory, CPLAT_ERR_NOT_FOUND, CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY,
         ENOENT, 0},
        {"closed descriptor", &closed_descriptor, CPLAT_ERR_UNKNOWN, CPLAT_PROCESS_START_STAGE_STDIO, EBADF, 0},
        {"non executable", &non_executable, CPLAT_ERR_UNKNOWN, CPLAT_PROCESS_START_STAGE_EXECUTE, ENOEXEC, 0},
    };

    // Pre-Assert

    // Act & Assert
    for (const linux_start_failure_case &item : cases)
    {
        cplat_process *process = nullptr;
        cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
        cplat_error detail = {};
        // [手順] - 失敗する条件を順に指定して cplat_process_start() を呼び出す。
        int result = cplat_process_start(item.options, &process, &stage, &detail);

        EXPECT_EQ(item.result, result) << item.name; // [確認_異常系 回数=4] - 戻り値が条件ごとの結果コードであること。
        EXPECT_EQ(item.stage, stage) << item.name;   // [確認_異常系 回数=4] - 段階が条件ごとの値であること。
        // [確認_異常系 回数=4] - 詳細のドメインが errno であること。
        EXPECT_EQ(CPLAT_ERROR_DOMAIN_ERRNO, detail.domain) << item.name;
        // [確認_異常系 回数=4] - 詳細のコードが条件ごとの errno であること。
        EXPECT_EQ(static_cast<unsigned long>(item.errno_value), detail.code) << item.name;
        EXPECT_EQ(nullptr, process) << item.name; // [確認_異常系 回数=4] - process が nullptr のままであること。
        EXPECT_TRUE(has_no_child()) << item.name; // [確認_異常系 回数=4] - 回収していない子がないこと。
    }

    (void)::close(err_pipe[1]);
    char buffer[16];
    // [確認_異常系] - 標準エラー出力に何も書かれないこと。
    EXPECT_EQ(0, ::read(err_pipe[0], buffer, sizeof(buffer)));

    // Cleanup
    (void)::close(err_pipe[0]);
    std::remove(script_path.c_str());
    rmdir(dir.c_str());
}

// 開いていない番号を標準出力に渡した場合に、fork() せずに失敗を返すことの確認
TEST(processTest, start_rejects_closed_descriptor_before_fork)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;

    options.argv = argv;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    options.stdout_spec.native_handle = 1000; // [状態] - 開いていない番号 1000 を標準出力に指定する。

    // Pre-Assert
    EXPECT_CALL(mock_unistd, fork(_, _, _)).Times(0); // [Pre-Assert確認_異常系] - fork() が呼び出されないこと。

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result); // [確認_異常系] - 戻り値が EBADF に対応する CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_STDIO, stage); // [確認_異常系] - 段階が STDIO であること。
    EXPECT_EQ(nullptr, process);                       // [確認_異常系] - process が nullptr のままであること。
}

/** 開いていない番号を渡す先と、出力を取り込む先の組です (テストの補助)。 */
struct closed_descriptor_case
{
    const char *name;
    cplat_process_stdio cplat_process_options::*closed_spec;   /* 開いていない番号を渡す先 */
    cplat_process_stdio cplat_process_options::*callback_spec; /* 出力を取り込む先 */
    cplat_process_termination_scope scope;
    int pad;
};

/** 使われていない番号のうち、小さい方から index 番目の番号を返します。見つからない場合は -1 を返します (テストの補助。確認は含みません)。 */
static int unused_descriptor(size_t index)
{
    for (int fd = 0; fd < 1024; ++fd)
    {
        if (::fcntl(fd, F_GETFD) >= 0)
        {
            continue;
        }

        if (index == 0U)
        {
            return fd;
        }

        --index;
    }

    return -1;
}

// 出力の取り込みと組み合わせた場合も、開いていない番号を起動の失敗として返すことの確認
// (取り込みのパイプと中継の通知は、使われていない最小の番号から割り当てられるため、その範囲の番号を渡す)
TEST(processTest, managed_run_sync_rejects_closed_descriptor_with_output_callback)
{
    // Arrange
    const closed_descriptor_case cases[] = {
        {"stdin", &cplat_process_options::stdin_spec, &cplat_process_options::stdout_spec,
         CPLAT_PROCESS_TERMINATION_SCOPE_CHILD, 0},
        {"stderr", &cplat_process_options::stderr_spec, &cplat_process_options::stdout_spec,
         CPLAT_PROCESS_TERMINATION_SCOPE_CHILD, 0},
        {"stdin with descendants", &cplat_process_options::stdin_spec, &cplat_process_options::stdout_spec,
         CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS, 0},
        {"stderr with descendants", &cplat_process_options::stderr_spec, &cplat_process_options::stdout_spec,
         CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS, 0},
    };
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    managed_output_record record;

    // Pre-Assert

    // Act & Assert
    for (const closed_descriptor_case &item : cases)
    {
        for (size_t index = 0U; index < 4U; ++index)
        {
            int closed_fd = unused_descriptor(index);
            cplat_process_options options = {};
            cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
            cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
            cplat_error detail = {};

            options.argv = argv;
            options.termination_scope = item.scope;
            options.output_fn = record_managed_output;
            options.output_context = &record;
            (options.*item.callback_spec).mode = CPLAT_PROCESS_STDIO_CALLBACK;
            // [状態] - 使われていない番号のうち、小さい方から index 番目の番号を渡す。
            (options.*item.closed_spec).mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
            (options.*item.closed_spec).native_handle = closed_fd;

            // [手順] - 期限 10 秒を指定して cplat_process_run_sync() を呼び出す。
            int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status,
                                                &stage, &detail);

            // [確認_異常系 回数=4*4] - 戻り値が EBADF に対応する CPLAT_ERR_UNKNOWN であること。
            EXPECT_EQ(CPLAT_ERR_UNKNOWN, result) << item.name << " index=" << index;
            // [確認_異常系 回数=4*4] - 段階が STDIO であること。
            EXPECT_EQ(CPLAT_PROCESS_START_STAGE_STDIO, stage) << item.name << " index=" << index;
            // [確認_異常系 回数=4*4] - 詳細のコードが EBADF であること。
            EXPECT_EQ(static_cast<unsigned long>(EBADF), detail.code) << item.name << " index=" << index;
        }
    }
}

// 結果を受け取るパイプを作れない場合に、fork() せずに失敗を返すことの確認
TEST(processTest, start_reports_result_pipe_failure)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};

    options.argv = argv;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - pipe2() が O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - pipe2() から errno を EMFILE に設定して -1 を返す。
    EXPECT_CALL(mock_unistd, pipe2(_, _, _, _, O_CLOEXEC))
        .WillOnce(
            [](const char *, const int, const char *, int *, int)
            {
                errno = EMFILE;
                return -1;
            });
    EXPECT_CALL(mock_unistd, fork(_, _, _)).Times(0); // [Pre-Assert確認_異常系] - fork() が呼び出されないこと。

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);

    // Assert
    // [確認_異常系] - 戻り値が EMFILE に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_errno(EMFILE), result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage);        // [確認_異常系] - 段階が PREPARE であること。
    EXPECT_EQ(static_cast<unsigned long>(EMFILE), detail.code); // [確認_異常系] - 詳細のコードが EMFILE であること。
    EXPECT_EQ(nullptr, process);                                // [確認_異常系] - process が nullptr のままであること。
}

// 子の結果を読み取れない場合に、子を強制終了して回収し、失敗を返すことの確認
TEST(processTest, start_kills_child_when_result_cannot_be_read)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    char arg0[] = "/bin/sleep";
    char arg1[] = "30";
    char *argv[] = {arg0, arg1, nullptr};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage error_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error error_detail = {};
    cplat_error short_detail = {};

    options.argv = argv; // [状態] - 30 秒待機する子を指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - read() が 3 回呼び出されること。(EINTR では読み直すことの確認)
    // [Pre-Assert手順] - read() から、EINTR の失敗、EIO の失敗、1 byte だけの読み取りを順に返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, int, void *, size_t)
            {
                errno = EINTR;
                return static_cast<ssize_t>(-1);
            })
        .WillOnce(
            [](const char *, const int, const char *, int, void *, size_t)
            {
                errno = EIO;
                return static_cast<ssize_t>(-1);
            })
        .WillOnce(Return(static_cast<ssize_t>(1)));
    // [Pre-Assert確認_異常系] - kill() が SIGKILL を指定して 2 回呼び出されること。
    EXPECT_CALL(mock_unistd, kill(_, _, _, _, SIGKILL)).Times(2);

    // Act
    std::chrono::steady_clock::time_point started = std::chrono::steady_clock::now();
    // [手順] - read() が EIO で失敗する状態で cplat_process_start() を呼び出す。
    int error_result = cplat_process_start(&options, &process, &error_stage, &error_detail);
    // [手順] - read() が途中までの長さを返す状態で cplat_process_start() を呼び出す。
    int short_result = cplat_process_start(&options, &process, nullptr, &short_detail);
    long long elapsed_ms = static_cast<long long>(
        std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count());
    bool no_child = has_no_child();

    // Assert
    // [確認_異常系] - 読み取りの失敗の戻り値が EIO に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_errno(EIO), error_result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, error_stage);     // [確認_異常系] - 段階が PREPARE であること。
    EXPECT_EQ(static_cast<unsigned long>(EIO), error_detail.code); // [確認_異常系] - 詳細のコードが EIO であること。
    // [確認_異常系] - 途中までの読み取りの戻り値が EIO に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_errno(EIO), short_result);
    // [確認_異常系] - 途中までの読み取りの詳細のコードが EIO であること。
    EXPECT_EQ(static_cast<unsigned long>(EIO), short_detail.code);
    EXPECT_TRUE(no_child);          // [確認_異常系] - 回収していない子がないこと。
    EXPECT_LT(elapsed_ms, 20000LL); // [確認_異常系] - 30 秒待機する子の終了を待たずに戻ること。
    EXPECT_EQ(nullptr, process);    // [確認_異常系] - process が nullptr のままであること。
}

// SIGCHLD を無視する設定でも、起動の失敗の原因を返すことの確認
TEST(processTest, start_failure_is_reported_with_sigchld_ignored)
{
    // Arrange
    char arg0[] = "/nonexistent/cplat_missing_command";
    char *argv[] = {arg0, nullptr};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    struct sigaction ignore_action = {};
    struct sigaction saved_action = {};

    options.argv = argv;
    ignore_action.sa_handler = SIG_IGN;
    // [状態] - SIGCHLD を無視する設定にする。
    // [状態確認] - sigaction() の戻り値が 0 であること。
    ASSERT_EQ(0, sigaction(SIGCHLD, &ignore_action, &saved_action));

    // Pre-Assert

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);
    bool no_child = has_no_child();

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, result);              // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage); // [確認_異常系] - 段階が EXECUTE であること。
    EXPECT_EQ(static_cast<unsigned long>(ENOENT), detail.code); // [確認_異常系] - 詳細のコードが ENOENT であること。
    EXPECT_TRUE(no_child);                                      // [確認_異常系] - 子が残らないこと。

    // Cleanup
    (void)sigaction(SIGCHLD, &saved_action, nullptr);
}

/** 番号 0〜2 を閉じた状態で起動の成功と失敗を調べ、失敗した確認のビットを返します (テストの補助。確認は含みません)。 */
static int run_with_closed_standard_descriptors(cplat_process_options *true_options,
                                                cplat_process_options *missing_options)
{
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int failures = 0;

    (void)close(STDIN_FILENO);
    (void)close(STDOUT_FILENO);
    (void)close(STDERR_FILENO);

    if (cplat_process_run_sync(true_options, cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage,
                               nullptr) != CPLAT_OK ||
        exit_status.kind != CPLAT_PROCESS_EXIT_KIND_EXITED || exit_status.exit_code != 0 ||
        stage != CPLAT_PROCESS_START_STAGE_NONE)
    {
        failures |= 1;
    }

    if (cplat_process_run_sync(missing_options, cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage,
                               nullptr) != CPLAT_ERR_NOT_FOUND ||
        stage != CPLAT_PROCESS_START_STAGE_EXECUTE)
    {
        failures |= 2;
    }

    /* 結果を受け取るパイプの番号が、呼び出し元の番号 0〜2 に残らないこと。 */
    if (fcntl(STDIN_FILENO, F_GETFD) >= 0 || fcntl(STDOUT_FILENO, F_GETFD) >= 0 || fcntl(STDERR_FILENO, F_GETFD) >= 0)
    {
        failures |= 4;
    }

    return failures;
}

// 番号 0〜2 が閉じているプロセスから起動しても、標準入出力の設定と結果の受け取りが混ざらないことの確認
TEST(processTest, start_works_when_standard_descriptors_are_closed)
{
    // Arrange
    char shell_arg[] = "/bin/sh";
    char command_option[] = "-c";
    char command[] = "read line; test -e /proc/self/fd/0 && test -e /proc/self/fd/1 && test -e /proc/self/fd/2";
    char missing_arg[] = "/nonexistent/cplat_missing_command";
    char *shell_argv[] = {shell_arg, command_option, command, nullptr};
    char *missing_argv[] = {missing_arg, nullptr};
    cplat_process_options shell_options = {};
    cplat_process_options missing_options = {};
    int status = 0;

    shell_options.argv = shell_argv;
    shell_options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    shell_options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    // [状態] - 番号 0〜2 が開いていることを確かめる子を用意する。
    shell_options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    // [状態] - 存在しないプログラムと、結果を受け取るパイプの番号を上書きし得る標準入出力の設定を指定する。
    missing_options = shell_options;
    missing_options.argv = missing_argv;

    // Pre-Assert

    // Act
    pid_t pid = fork(); // [手順] - 番号 0〜2 を閉じるプロセスを作る。
    if (pid == 0)
    {
        // [手順] - 番号 0〜2 を閉じてから、起動の成功と失敗を調べる。
        _exit(run_with_closed_standard_descriptors(&shell_options, &missing_options));
    }
    pid_t waited = waitpid(pid, &status, 0); // [手順] - 調べたプロセスの終了を待つ。

    // Assert
    ASSERT_GT(pid, 0);              // [状態確認] - fork() が成功すること。
    EXPECT_EQ(pid, waited);         // [確認_正常系] - 調べたプロセスを回収できること。
    EXPECT_TRUE(WIFEXITED(status)); // [確認_正常系] - 調べたプロセスが自分で終了すること。
    // [確認_正常系] - 終了コードが 0 であること。(起動の成功、失敗の段階、番号の後始末がすべて正しいことの確認)
    EXPECT_EQ(0, WEXITSTATUS(status));
}

// シェルの文字列の中のコマンドが見つからない場合は、起動の失敗とせず、シェルの終了コード 127 を返すことの確認
TEST(processTest, run_shell_sync_returns_shell_status_for_missing_command)
{
    // Arrange
    cplat_process_options options = {};
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_PREPARE;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE; // [状態] - シェルの診断を捨てる指定を用意する。

    // Pre-Assert

    // Act
    // [手順] - 見つからないコマンドを含む文字列を指定して cplat_process_run_shell_sync() を呼び出す。
    int result =
        cplat_process_run_shell_sync("cplat_missing_command_in_shell", &options,
                                     cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(127));        // [確認_正常系] - 終了コードが 127 であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_NONE, stage); // [確認_正常系] - 段階が NONE であること。
}

// ユーザーの切り替えの失敗が、実際の子から段階 IDENTITY で返ることの確認
TEST(processTest, start_reports_identity_failure_from_child)
{
    // Arrange
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    char arg0[] = "/bin/true";
    char *argv[] = {arg0, nullptr};

    init_identity_test_token(&token);
    options.argv = argv;
    options.identity.token = &token; // [状態] - トークンを指定する。
    // [状態] - 子が呼び出す setgroups() から、errno を EPERM に設定して -1 を返す。
    ON_CALL(mock_grp, setgroups(_, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, size_t, const gid_t *)
            {
                errno = EPERM;
                return -1;
            });

    // Pre-Assert

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);
    bool no_child = has_no_child();

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, stage);      // [確認_異常系] - 段階が IDENTITY であること。
    EXPECT_EQ(static_cast<unsigned long>(EPERM), detail.code); // [確認_異常系] - 詳細のコードが EPERM であること。
    EXPECT_TRUE(no_child);                                     // [確認_異常系] - 回収していない子がないこと。
    EXPECT_EQ(nullptr, process);                               // [確認_異常系] - process が nullptr のままであること。
}

/** システム コールへ渡された優先度の値です (テストの補助)。 */
struct captured_sched_attr
{
    uint32_t size;
    uint32_t sched_policy;
    uint64_t sched_flags;
    int32_t sched_nice;
    uint32_t sched_priority;
};

// 子が、ユーザーを切り替える前に、優先度を自分に設定することの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-028; uuid=868f102b-20b8-49ff-a52b-55ef34edd73e
TEST(processTest, child_sets_priority_before_switching_identity)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_grp> mock_grp;
    cplat_account_token token = {};
    cplat_process_options options = {};
    char arg0[] = "/cplat/process/test/command";
    char path_entry[] = "PATH=/bin";
    char *argv[] = {arg0, nullptr};
    char *envp[] = {path_entry, nullptr};
    captured_sched_attr captured = {};
    testing::InSequence sequence;

    init_identity_test_token(&token);
    options.argv = argv;
    options.priority = CPLAT_PROCESS_PRIORITY_REALTIME + 4; // [状態] - 優先度に 105 を指定する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sched_setattr の syscall() が、対象 0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - syscall() から、渡された値を写し取って 0 を返す。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, SYS_sched_setattr, 0, _, 0, _, _))
        .WillOnce(
            [&captured](const char *, const int, const char *, long, intptr_t, intptr_t attr, intptr_t, intptr_t,
                        intptr_t)
            {
                memcpy(&captured, reinterpret_cast<const void *>(attr), sizeof(captured));
                return 0L;
            });
    // [Pre-Assert確認_正常系] - setgroups() が、優先度の設定の後に 1 回呼び出されること。
    // [Pre-Assert手順] - setgroups() から errno を EPERM に設定して -1 を返す。
    EXPECT_CALL(mock_grp, setgroups(_, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, size_t, const gid_t *)
            {
                errno = EPERM;
                return -1;
            });

    // Act
    // [手順] - 優先度とトークンを指定して test_process_run_child_with_token() を呼び出す。
    cplat_process_start_stage result = test_process_run_child_with_token(&options, envp, &token);

    // Assert
    // [確認_正常系] - 優先度の設定を終えて、ユーザーの切り替えまで進むこと。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, result);
    EXPECT_EQ(static_cast<uint32_t>(SCHED_RR), captured.sched_policy); // [確認_正常系] - 方式が SCHED_RR であること。
    EXPECT_EQ(5U, captured.sched_priority);                            // [確認_正常系] - 静的優先度が 5 であること。
}

// 優先度を設定する権限がない場合に、プログラムを実行せずに失敗を返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-028; uuid=868f102b-20b8-49ff-a52b-55ef34edd73e
TEST(processTest, start_reports_priority_failure_from_child)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string marker = dir + "/started";
    char arg0[] = "/bin/sh";
    char arg1[] = "-c";
    std::string command = "echo started > " + marker;
    std::vector<char> command_arg(command.c_str(), command.c_str() + command.size() + 1U);
    char *argv[] = {arg0, arg1, command_arg.data(), nullptr};
    cplat_process_options options = {};
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.priority = CPLAT_PROCESS_PRIORITY_REALTIME; // [状態] - 優先度に REALTIME を指定する。
    // [状態] - 子が呼び出す sched_setattr の syscall() から、errno を EPERM に設定して -1 を返す。
    ON_CALL(mock_unistd, syscall(_, _, _, SYS_sched_setattr, _, _, _, _, _))
        .WillByDefault(
            [](const char *, const int, const char *, long, intptr_t, intptr_t, intptr_t, intptr_t, intptr_t)
            {
                errno = EPERM;
                return -1L;
            });

    // Pre-Assert

    // Act
    // [手順] - 目印のファイルを作るコマンドを指定して cplat_process_run_sync() を呼び出す。
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status, &stage, &detail);
    bool no_child = has_no_child();

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result); // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PRIORITY, stage);      // [確認_異常系] - 段階が PRIORITY であること。
    EXPECT_EQ(static_cast<unsigned long>(EPERM), detail.code); // [確認_異常系] - 詳細のコードが EPERM であること。
    EXPECT_THAT(exit_status, HasNoExitStatus());               // [確認_異常系] - exit_status が「値なし」であること。
    EXPECT_NE(0, access(marker.c_str(), F_OK));                // [確認_異常系] - コマンドが動かないこと。
    EXPECT_TRUE(no_child);                                     // [確認_異常系] - 回収していない子がないこと。

    // Cleanup
    std::remove(marker.c_str());
    rmdir(dir.c_str());
}

/** fork() の子で同期の実行を呼び、期待と違う確認のビットを返します (テストの補助。確認は含みません)。 */
static int run_sync_from_forked_child(const cplat_process_options *managed_options, const char *shell_command)
{
    cplat_process_start_stage managed_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage shell_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_exit_status managed_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status shell_status = cplat_test_process_exit_status_unset();
    int failures = 0;

    if (cplat_process_run_sync(managed_options, cplat_test_timespan_from_milliseconds(10000), &managed_status,
                               &managed_stage, nullptr) != CPLAT_ERR_UNSUPPORTED)
    {
        failures |= 1;
    }

    if (managed_stage != CPLAT_PROCESS_START_STAGE_PREPARE || managed_status.kind != CPLAT_PROCESS_EXIT_KIND_NONE)
    {
        failures |= 2;
    }

    if (cplat_process_run_shell_sync(shell_command, nullptr, cplat_test_timespan_from_milliseconds(10000),
                                     &shell_status, &shell_stage, nullptr) != CPLAT_ERR_UNSUPPORTED)
    {
        failures |= 4;
    }

    if (shell_stage != CPLAT_PROCESS_START_STAGE_PREPARE || shell_status.kind != CPLAT_PROCESS_EXIT_KIND_NONE)
    {
        failures |= 8;
    }

    return failures;
}

// fork() の子から呼んだ、子孫の管理を伴う同期の実行とシェルの同期の実行が、コマンドを動かさずに CPLAT_ERR_UNSUPPORTED を返すことの確認
TEST(processTest, managed_run_sync_is_unsupported_in_forked_child)
{
    // Arrange
    std::string dir = make_managed_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string managed_marker = dir + "/managed";
    std::string shell_marker = dir + "/shell";
    std::string shell_command = "echo started > " + shell_marker;
    std::vector<char> touch_arg(managed_marker.c_str(), managed_marker.c_str() + managed_marker.size() + 1U);
    char arg0[] = "/usr/bin/touch";
    char *argv[] = {arg0, touch_arg.data(), nullptr};
    char true_arg[] = "/bin/true";
    char *true_argv[] = {true_arg, nullptr};
    cplat_process_options options = {};
    cplat_process_options parent_options = {};
    cplat_process_exit_status parent_status = cplat_test_process_exit_status_unset();
    int status = 0;

    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 子孫の管理を有効にする。
    parent_options.argv = true_argv;
    parent_options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    // [状態] - 親で終了処理を準備するため、子孫の管理を伴う同期の実行を 1 回行う。
    // [状態確認] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_process_run_sync(&parent_options, cplat_test_timespan_from_milliseconds(10000),
                                               &parent_status, nullptr, nullptr));

    // Pre-Assert

    // Act
    pid_t pid = fork(); // [手順] - fork() で子を作る。
    if (pid == 0)
    {
        // [手順] - 子で cplat_process_run_sync() と cplat_process_run_shell_sync() を呼び出す。
        _exit(run_sync_from_forked_child(&options, shell_command.c_str()));
    }
    pid_t waited = waitpid(pid, &status, 0); // [手順] - 子の終了を待つ。

    // Assert
    ASSERT_GT(pid, 0);              // [状態確認] - fork() が成功すること。
    EXPECT_EQ(pid, waited);         // [確認_異常系] - 子を回収できること。
    EXPECT_TRUE(WIFEXITED(status)); // [確認_異常系] - 子が自分で終了すること。

    // [確認_異常系] - 子の終了コードが 0 であること。(どちらの戻り値も CPLAT_ERR_UNSUPPORTED、段階が PREPARE、終了の値の種別が NONE であることの確認)
    EXPECT_EQ(0, WEXITSTATUS(status));
    // [確認_異常系] - 同期の実行のコマンドが動かないこと。
    EXPECT_NE(0, access(managed_marker.c_str(), F_OK));
    // [確認_異常系] - シェルの同期の実行のコマンドが動かないこと。
    EXPECT_NE(0, access(shell_marker.c_str(), F_OK));

    // Cleanup
    std::remove(managed_marker.c_str());
    std::remove(shell_marker.c_str());
    rmdir(dir.c_str());
}
#endif /* PLATFORM_LINUX */

/** 出力を捨てるコールバックです (テストの補助。確認は含みません)。 */
static void discard_managed_output(cplat_process_output_stream, const char *, size_t, void *) {}

// 子孫の管理、シェルへの回送、出力の取り込み、標準入出力、優先度の不正な指定を、起動せずに CPLAT_ERR_INVALID_ARGUMENT とすることの確認
TEST(processTest, managed_options_reject_invalid_values)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    char arg0[] = "/bin/true";
#elif defined(PLATFORM_WINDOWS)
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
#endif /* PLATFORM_ */
    char *argv[] = {arg0, nullptr};
    cplat_process_options base = {};
    cplat_process *process = nullptr;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    int invalid_value = 99;

    base.argv = argv;
    cplat_process_options start_callback = base;
    start_callback.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    start_callback.output_fn = discard_managed_output; // [状態] - 非同期の起動に CALLBACK を指定する。
    cplat_process_options stdin_callback = base;
    stdin_callback.stdin_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    stdin_callback.output_fn = discard_managed_output; // [状態] - 標準入力に CALLBACK を指定する。
    cplat_process_options no_output_fn = base;
    no_output_fn.stderr_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK; // [状態] - output_fn なしで CALLBACK を指定する。
    cplat_process_options grace_without_descendants = base;
    grace_without_descendants.termination_grace_period =
        cplat_test_timespan_from_milliseconds(1); // [状態] - 子孫の管理なしで猶予時間を指定する。
    cplat_process_options infinite_grace = base;
    infinite_grace.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    infinite_grace.termination_grace_period = cplat_test_timespan_infinity(); // [状態] - 無期限の猶予時間を指定する。
    cplat_process_options invalid_scope = base;
    memcpy(&invalid_scope.termination_scope, &invalid_value,
           sizeof(invalid_scope.termination_scope)); // [状態] - 未定義の終了の範囲を指定する。
    cplat_process_options invalid_route = base;
    memcpy(&invalid_route.shell_route, &invalid_value,
           sizeof(invalid_route.shell_route)); // [状態] - 未定義のシェルへの回送を指定する。

    cplat_process_options invalid_stdio = base;
    // [状態] - 未定義の標準出力の指定を用意する。
    memcpy(&invalid_stdio.stdout_spec.mode, &invalid_value, sizeof(invalid_stdio.stdout_spec.mode));
    cplat_process_options negative_priority = base;
    negative_priority.priority = -1; // [状態] - 優先度に -1 を指定する。
    cplat_process_options gap_priority = base;
    gap_priority.priority = 41; // [状態] - 優先度に 41 を指定する。
    cplat_process_options large_priority = base;
    large_priority.priority = 200; // [状態] - 優先度に 200 を指定する。
    cplat_process_start_stage stdio_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage priority_stage = CPLAT_PROCESS_START_STAGE_NONE;

    // Pre-Assert

    // Act
    // [手順] - CALLBACK を指定して cplat_process_start() を呼び出す。
    int start_callback_result = cplat_process_start(&start_callback, &process, nullptr, nullptr);
    int stdin_result = cplat_process_run_sync(&stdin_callback, cplat_test_timespan_infinity(), &exit_status, nullptr,
                                              nullptr); // [手順] - 標準入力の CALLBACK で同期の実行を呼び出す。
    int no_output_fn_result =
        cplat_process_run_sync(&no_output_fn, cplat_test_timespan_infinity(), &exit_status, nullptr,
                               nullptr); // [手順] - output_fn なしで同期の実行を呼び出す。
    int grace_result =
        cplat_process_run_sync(&grace_without_descendants, cplat_test_timespan_infinity(), &exit_status, nullptr,
                               nullptr); // [手順] - 子孫の管理なしの猶予時間で同期の実行を呼び出す。
    int infinite_grace_result =
        cplat_process_run_sync(&infinite_grace, cplat_test_timespan_infinity(), &exit_status, nullptr,
                               nullptr); // [手順] - 無期限の猶予時間で同期の実行を呼び出す。
    // [手順] - 未定義の終了の範囲で cplat_process_start() を呼び出す。
    int scope_result = cplat_process_start(&invalid_scope, &process, nullptr, nullptr);
    // [手順] - 未定義の回送で cplat_process_start() を呼び出す。
    int route_result = cplat_process_start(&invalid_route, &process, nullptr, nullptr);
    // [手順] - 未定義の標準出力の指定で cplat_process_start() を呼び出す。
    int stdio_result = cplat_process_start(&invalid_stdio, &process, &stdio_stage, nullptr);
    // [手順] - 優先度 -1 で cplat_process_start() を呼び出す。
    int negative_priority_result = cplat_process_start(&negative_priority, &process, &priority_stage, nullptr);
    // [手順] - 優先度 41 で cplat_process_start() を呼び出す。
    int gap_priority_result = cplat_process_start(&gap_priority, &process, nullptr, nullptr);
    // [手順] - 優先度 200 で cplat_process_start() を呼び出す。
    int large_priority_result = cplat_process_start(&large_priority, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - 非同期の起動の CALLBACK が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, start_callback_result);
    // [確認_異常系] - 標準入力の CALLBACK が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, stdin_result);
    // [確認_異常系] - output_fn なしの CALLBACK が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, no_output_fn_result);
    // [確認_異常系] - 子孫の管理なしの猶予時間が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, grace_result);
    // [確認_異常系] - 無期限の猶予時間が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, infinite_grace_result);
    // [確認_異常系] - 未定義の終了の範囲が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, scope_result);
    // [確認_異常系] - 未定義の回送が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, route_result);
    // [確認_異常系] - 未定義の標準出力の指定が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, stdio_result);
    // [確認_異常系] - 未定義の標準出力の指定の段階が PREPARE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stdio_stage);
    // [確認_異常系] - 優先度 -1 が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, negative_priority_result);
    // [確認_異常系] - 優先度 -1 の段階が PREPARE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, priority_stage);
    // [確認_異常系] - 優先度 41 が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, gap_priority_result);
    // [確認_異常系] - 優先度 200 が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, large_priority_result);
    EXPECT_EQ(nullptr, process);                 // [確認_異常系] - process が nullptr のままであること。
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
}

// cplat_process_run_shell_sync() が不正な引数を CPLAT_ERR_INVALID_ARGUMENT とすることの確認
TEST(processTest, run_shell_sync_rejects_invalid_arguments)
{
    // Arrange
    char arg0[] = "unused";
    char *argv[] = {arg0, nullptr};
    cplat_process_options with_argv = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    with_argv.argv = argv; // [状態] - argv を指定した起動オプションを用意する。

    // Pre-Assert

    // Act
    int null_command = cplat_process_run_shell_sync(nullptr, nullptr, cplat_test_timespan_infinity(), &exit_status,
                                                    nullptr, nullptr); // [手順] - command に NULL を指定する。
    int empty_command = cplat_process_run_shell_sync("", nullptr, cplat_test_timespan_infinity(), &exit_status, nullptr,
                                                     nullptr); // [手順] - command に空文字列を指定する。
    int argv_given = cplat_process_run_shell_sync("exit 0", &with_argv, cplat_test_timespan_infinity(), &exit_status,
                                                  nullptr, nullptr); // [手順] - argv を指定した起動オプションを渡す。
    int null_exit = cplat_process_run_shell_sync("exit 0", nullptr, cplat_test_timespan_infinity(), nullptr, nullptr,
                                                 nullptr); // [手順] - status_out に NULL を指定する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_command);  // [確認_異常系] - NULL の command が拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_command); // [確認_異常系] - 空の command が拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, argv_given);    // [確認_異常系] - argv の指定が拒否されること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_exit);     // [確認_異常系] - NULL の status_out が拒否されること。
    EXPECT_THAT(exit_status, HasNoExitStatus());          // [確認_異常系] - exit_status が「値なし」であること。
}

/* ============================================================================
 *  両 OS 共通の、補助のプロセスを使うテストの部品
 * ============================================================================
 */

/** 補助のプロセスの役を指定する、コマンド ラインの第 1 引数の接頭辞です。 */
static const char kHelperRolePrefix[] = "--cplat-process-test-role=";

/** cplat_process_options の argv に渡す、書き換えのできる文字列の配列です (テストの補助。確認は含みません)。 */
struct helper_argv
{
    std::vector<std::vector<char>> storage;
    std::vector<char *> pointers;
};

/** 文字列の一覧から、NULL で終わる argv を作ります (テストの補助。確認は含みません)。 */
static void helper_build_argv(const std::vector<std::string> &args, helper_argv *out)
{
    out->storage.clear();
    out->pointers.clear();

    for (const std::string &arg : args)
    {
        std::vector<char> item(arg.begin(), arg.end());

        item.push_back('\0');
        out->storage.push_back(item);
    }

    for (std::vector<char> &item : out->storage)
    {
        out->pointers.push_back(item.data());
    }

    out->pointers.push_back(nullptr);
}

/** 補助の役を指定する引数を作ります (テストの補助。確認は含みません)。 */
static std::string helper_role_arg(const char *role)
{
    return std::string(kHelperRolePrefix) + role;
}

/** 自プロセスの実行ファイルのパス (UTF-8) を返します。取得できない場合は空文字列を返します (テストの補助。確認は含みません)。 */
static std::string helper_self_path()
{
    std::vector<char> buffer(32768U, '\0');

    if (cplat_process_get_executable_path(buffer.data(), buffer.size()) != CPLAT_OK)
    {
        return std::string();
    }

    return std::string(buffer.data());
}

/** 子孫の管理と猶予時間を指定した起動オプションを作ります (テストの補助。確認は含みません)。 */
static cplat_process_options helper_managed_options(helper_argv *argv, const int64_t grace_ms)
{
    cplat_process_options options = {};

    options.argv = argv->pointers.data();
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    options.termination_grace_period = cplat_test_timespan_from_milliseconds(grace_ms);

    return options;
}

/** 指定したミリ秒だけ待機します (テストの補助。確認は含みません)。 */
static void helper_sleep_ms(const unsigned int delay_ms)
{
#if defined(PLATFORM_WINDOWS)
    Sleep(static_cast<DWORD>(delay_ms));
#else
    std::this_thread::sleep_for(std::chrono::milliseconds(delay_ms));
#endif
}

/** 子を回収せずに、終了するまで待ちます (テストの補助。確認は含みません)。終了を確かめられた場合に true を返します。 */
static bool helper_wait_until_ended(const uint32_t pid)
{
#if defined(PLATFORM_LINUX)
    siginfo_t info = {};

    return waitid(P_PID, static_cast<id_t>(pid), &info, WEXITED | WNOWAIT) == 0;
#else
    HANDLE handle = OpenProcess(SYNCHRONIZE, FALSE, pid);
    bool ended = false;

    if (handle != nullptr)
    {
        ended = (WaitForSingleObject(handle, INFINITE) == WAIT_OBJECT_0);
        (void)CloseHandle(handle);
    }

    return ended;
#endif /* PLATFORM_ */
}

#if defined(PLATFORM_WINDOWS)
/** UTF-8 の文字列を UTF-16 へ変換します (テストの補助。確認は含みません)。 */
static std::wstring windows_widen(const std::string &text)
{
    int capacity = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, nullptr, 0);
    std::vector<wchar_t> buffer((capacity > 0) ? static_cast<size_t>(capacity) : 1U, L'\0');

    if (capacity > 0)
    {
        /* 必要な長さを確かめた後の変換のため、失敗しても空の文字列を返すだけとし、戻り値は明示的に破棄する。 */
        (void)MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, buffer.data(), capacity);
    }

    return std::wstring(buffer.data());
}

/** ファイルの内容を読みます。ファイルがない場合は空文字列を返します (テストの補助。確認は含みません)。 */
static std::string windows_read_text_file(const std::string &path)
{
    std::string text;
    HANDLE file =
        CreateFileW(windows_widen(path).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);

    if (file == INVALID_HANDLE_VALUE)
    {
        return text;
    }

    char buffer[4096];
    DWORD n = 0U;

    while (ReadFile(file, buffer, static_cast<DWORD>(sizeof(buffer)), &n, nullptr) && n > 0U)
    {
        text.append(buffer, n);
    }

    (void)CloseHandle(file); /* 読み取り専用のハンドルのため、閉じる操作の戻り値は明示的に破棄する。 */

    return text;
}
#endif /* PLATFORM_WINDOWS */

/** ファイルへ文字列を書きます。Windows では、ほかのプロセスが開いていても書けるよう、共有を許して開きます (テストの補助。確認は含みません)。 */
static bool helper_write_text_file(const std::string &path, const std::string &text)
{
#if defined(PLATFORM_WINDOWS)
    HANDLE file =
        CreateFileW(windows_widen(path).c_str(), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    DWORD written = 0U;

    if (file == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    BOOL ok = WriteFile(file, text.data(), static_cast<DWORD>(text.size()), &written, nullptr);
    (void)CloseHandle(file); /* 書き込みの結果は ok で判定するため、閉じる操作の戻り値は明示的に破棄する。 */

    return ok && written == text.size();
#else
    FILE *fp = std::fopen(path.c_str(), "w");

    if (fp == nullptr)
    {
        return false;
    }

    size_t written = std::fwrite(text.data(), 1U, text.size(), fp);
    int closed = std::fclose(fp);

    return written == text.size() && closed == 0;
#endif
}

/** ファイルに改行で終わる 1 行が書かれるまで、指定した時間 (既定は 10 秒) を上限に待って内容を返します。書かれない場合は空文字列を返します (テストの補助。確認は含みません)。 */
static std::string helper_wait_text_line(const std::string &path, const int limit_ms = 10000)
{
    for (int i = 0; i < limit_ms / 10; i++)
    {
#if defined(PLATFORM_WINDOWS)
        std::string text = windows_read_text_file(path);
#else
        std::string text = read_text_file(path);
#endif

        if (!text.empty() && text.back() == '\n')
        {
            return text;
        }

        helper_sleep_ms(10U);
    }

    return std::string();
}

#if defined(PLATFORM_WINDOWS)
// argv の各要素を、子の C ランタイムが元の引数へ分け直せるように引用したコマンド ラインを CreateProcessW へ渡すことの確認
// (二重引用符の直前のバックスラッシュ 1 個と 2 個、末尾のバックスラッシュ、空の引数、空白を含む引数を境界とする)
TEST(processTest, StartQuotesArgumentsForWindowsCommandLine)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = R"(C:\Windows\System32\cmd.exe)";
    char one_slash_quote[] = R"(a\"b)";
    char two_slash_quote[] = R"(a\\"b)";
    char slash_quote_space[] = R"(x\" y)";
    char trailing_slash[] = R"(C:\Program Files\)";
    char empty_arg[] = "";
    char space_arg[] = "a b";
    char plain_arg[] = "abc";
    char *argv[] = {arg0,      one_slash_quote, two_slash_quote, slash_quote_space, trailing_slash, empty_arg,
                    space_arg, plain_arg,       nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x830);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x831);
    std::wstring command_line;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x930));
    options.argv = argv; // [状態] - 引用の境界の値を含む argv とする。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() が受け取ったコマンド ラインを写し取り、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [process_handle, thread_handle, &command_line](
                const char *, const int, const char *, LPCWSTR, LPWSTR received_command_line, LPSECURITY_ATTRIBUTES,
                LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                if (received_command_line != nullptr)
                {
                    command_line = received_command_line;
                }

                return fill_process_information(info, process_handle, thread_handle);
            });

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - command_line が引用の規則どおりの文字列であること。(\" の前の n 個のバックスラッシュが 2n+1 個、末尾の n 個が 2n 個になり、空の引数と空白を含む引数を囲み、ほかはそのままであることの確認)
    EXPECT_EQ(
        std::wstring(LR"(C:\Windows\System32\cmd.exe "a\\\"b" "a\\\\\"b" "x\\\" y" "C:\Program Files\\" "" "a b" abc)"),
        command_line);

    // Cleanup
    cplat_process_dispose(process);
}

// TOKEN の起動が、トークンのハンドルを CreateProcessAsUserW へ渡し、CreateProcessW を呼ばないことの確認
TEST(processTest, TokenStartPassesTokenHandleToCreateProcessAsUser)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE token_handle = reinterpret_cast<HANDLE>(0x300);
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x820);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x821);
    DWORD startup_size = 0U;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x920));
    token.handle = token_handle;
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.token = &token; // [状態] - TOKEN でトークンのハンドル 0x300 を指定する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateProcessAsUserW() がトークンのハンドル、継承 TRUE、拡張 STARTUPINFO と Unicode 環境のフラグを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessAsUserW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows,
                CreateProcessAsUserW(_, _, _, token_handle, _, _, _, _, TRUE,
                                     EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT, _, _, _, _))
        .WillOnce(
            [&startup_size, process_handle, thread_handle](
                const char *, const int, const char *, HANDLE, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES,
                LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW startup, LPPROCESS_INFORMATION info)
            {
                startup_size = startup->cb;
                return fill_process_information(info, process_handle, thread_handle);
            });
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateProcessW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CreateProcessWithTokenW(_, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateProcessWithTokenW() が呼び出されないこと。

    // Act
    // [手順] - TOKEN を指定して cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process); // [確認_正常系] - process が nullptr 以外であること。
    // [確認_正常系] - STARTUPINFO の cb が STARTUPINFOEXW の大きさであること。
    EXPECT_EQ(sizeof(STARTUPINFOEXW), startup_size);

    // Cleanup
    cplat_process_dispose(process);
}

// CreateProcessAsUserW が ERROR_PRIVILEGE_NOT_HELD で失敗した場合に、CreateProcessWithTokenW を呼ばずに CPLAT_ERR_PERMISSION_DENIED を返すことの確認
TEST(processTest, TokenStartReportsPermissionDeniedWithoutPrivilege)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE token_handle = reinterpret_cast<HANDLE>(0x300);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x921));
    token.handle = token_handle;
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.token = &token; // [状態] - フラグなしの TOKEN を指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessAsUserW() がトークンのハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessAsUserW() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, token_handle, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_PRIVILEGE_NOT_HELD を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(ERROR_PRIVILEGE_NOT_HELD));
    EXPECT_CALL(mock_windows, CreateProcessWithTokenW(_, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessWithTokenW() が呼び出されないこと。

    // Act
    // [手順] - CreateProcessAsUserW() が特権不足で失敗する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, stage); // [確認_異常系] - 段階が IDENTITY であること。
    EXPECT_EQ(nullptr, process);                          // [確認_異常系] - process が nullptr であること。
}

// CreateProcessAsUserW が特権不足以外で失敗した場合に、既定の対応の結果コードを返すことの確認
TEST(processTest, TokenStartReportsOtherErrors)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x922));
    token.handle = reinterpret_cast<HANDLE>(0x300);
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.token = &token; // [状態] - フラグなしの TOKEN を指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessAsUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessAsUserW() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(ERROR_ACCESS_DENIED));
    EXPECT_CALL(mock_windows, CreateProcessWithTokenW(_, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessWithTokenW() が呼び出されないこと。

    // Act
    // [手順] - CreateProcessAsUserW() が ERROR_ACCESS_DENIED で失敗する状態で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    // [確認_異常系] - 既定の対応の CPLAT_ERR_PERMISSION_DENIED を返すこと。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage); // [確認_異常系] - 段階が EXECUTE であること。
    EXPECT_EQ(nullptr, process);                         // [確認_異常系] - process が nullptr であること。
}

// トークンを指定した起動が、1024 文字を超えるコマンド ラインを CreateProcessAsUserW へ渡すことの確認
TEST(processTest, TokenStartAcceptsCommandLineLongerThan1024Characters)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    std::string long_argument = make_long_argument(1025U); // [状態] - 1025 文字のコマンド ラインを用意する。
    char *long_argv[] = {&long_argument[0], nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x824);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x825);
    size_t command_line_len = 0U;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x923));
    token.handle = reinterpret_cast<HANDLE>(0x300);
    options.argv = long_argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.token = &token; // [状態] - フラグなしの TOKEN を指定する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateProcessAsUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessAsUserW() から、コマンド ラインの長さを記録し、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [&command_line_len, process_handle, thread_handle](
                const char *, const int, const char *, HANDLE, LPCWSTR, LPWSTR command_line, LPSECURITY_ATTRIBUTES,
                LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                command_line_len = wcslen(command_line);
                return fill_process_information(info, process_handle, thread_handle);
            });

    // Act
    // [手順] - 1025 文字のコマンド ラインで起動する。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result);        // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, process);        // [確認_正常系] - process が nullptr 以外であること。
    EXPECT_EQ(1025U, command_line_len); // [確認_正常系] - 渡したコマンド ラインが 1025 文字であること。

    // Cleanup
    cplat_process_dispose(process);
}

// フラグありの TOKEN の起動が、プロファイルの読み込み、ユーザーの環境の作成、env_overrides の適用を行い、破棄で解放することの確認
TEST(processTest, TokenStartWithUserEnvironmentLoadsAndUnloadsProfile)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_userenv> mock_userenv;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char override_entry[] = "SHARED=override";
    char *argv[] = {arg0, nullptr};
    char *overrides[] = {override_entry, nullptr};
    HANDLE token_handle = reinterpret_cast<HANDLE>(0x300);
    HANDLE duplicated_handle = reinterpret_cast<HANDLE>(0x301);
    HANDLE profile_handle = reinterpret_cast<HANDLE>(0x302);
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x826);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x827);
    const cplat_account_id token_user = make_user_id(102U); // [状態] - S-1-5-21-1-2-3-102 の USER の識別子を作る。
    wchar_t user_block[] = L"USERVAR=user\0SHARED=base\0";
    DWORD profile_info_size = 0U;
    std::wstring profile_user_name;
    std::vector<std::wstring> environment_entries;
    int unload_count = 0;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x924));
    token.handle = token_handle;
    options.argv = argv;
    options.env_overrides = overrides;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT; // [状態] - ユーザーの環境を用意する。
    options.identity.token = &token;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_internal_account_id_from_token() が、起動対象のトークンのハンドルと CPLAT_ACCOUNT_KIND_USER を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_account_id_from_token() から、S-1-5-21-1-2-3-102 の識別子を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_account_id_from_token(token_handle, CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(token_user), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - LookupAccountSidW() が、起動対象のユーザーの SID を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LookupAccountSidW() から、ユーザー名 profile-user を設定して TRUE を返す。
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _,
                                                Truly([&token_user](PSID sid)
                                                      { return EqualSid(sid, (PSID)token_user.value) != FALSE; }),
                                                _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, LPCWSTR, PSID, LPWSTR name, LPDWORD name_size, LPWSTR, LPDWORD,
               PSID_NAME_USE)
            {
                wcscpy_s(name, 257U, L"profile-user");
                *name_size = 12U;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - LoadUserProfileW() がトークンのハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LoadUserProfileW() から、プロファイルのハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_userenv, LoadUserProfileW(_, _, _, token_handle, _))
        .WillOnce(
            [&profile_info_size, &profile_user_name, profile_handle](const char *, const int, const char *, HANDLE,
                                                                     LPPROFILEINFOW info)
            {
                profile_info_size = info->dwSize;
                profile_user_name = info->lpUserName;
                info->hProfile = profile_handle;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - DuplicateHandle() がトークンのハンドルを複製元に指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から、複製したハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, token_handle, _, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<6>(duplicated_handle), Return(TRUE)));
    // [Pre-Assert確認_正常系] - CreateEnvironmentBlock() がトークンのハンドルと継承 FALSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateEnvironmentBlock() から、ユーザーの環境変数ブロックを設定して TRUE を返す。
    EXPECT_CALL(mock_userenv, CreateEnvironmentBlock(_, _, _, _, token_handle, FALSE))
        .WillOnce(DoAll(SetArgPointee<3>(static_cast<LPVOID>(user_block)), Return(TRUE)));
    // [Pre-Assert確認_正常系] - DestroyEnvironmentBlock() がユーザーの環境変数ブロックを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DestroyEnvironmentBlock() から TRUE を返す。
    EXPECT_CALL(mock_userenv, DestroyEnvironmentBlock(_, _, _, static_cast<LPVOID>(user_block))).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessAsUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessAsUserW() から、環境変数ブロックの項目を記録し、プロセス ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, token_handle, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [&environment_entries, process_handle, thread_handle](
                const char *, const int, const char *, HANDLE, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES,
                LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID block, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                environment_entries = split_environment_block(block);
                return fill_process_information(info, process_handle, thread_handle);
            });
    // [Pre-Assert確認_正常系] - UnloadUserProfile() が複製したトークンとプロファイルのハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UnloadUserProfile() から、呼び出し回数を数えて TRUE を返す。
    EXPECT_CALL(mock_userenv, UnloadUserProfile(_, _, _, duplicated_handle, profile_handle))
        .WillOnce(
            [&unload_count](const char *, const int, const char *, HANDLE, HANDLE)
            {
                unload_count++;
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - CloseHandle() が複製したトークンを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, duplicated_handle)).WillOnce(Return(TRUE));

    // Act
    // [手順] - フラグありの TOKEN で cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);
    int unload_count_after_start = unload_count;
    cplat_process_dispose(process); // [手順] - プロセス ハンドルを破棄する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - PROFILEINFOW の dwSize が構造体の大きさであること。
    EXPECT_EQ(sizeof(PROFILEINFOW), profile_info_size);
    // [確認_正常系] - lpUserName が LookupAccountSidW() で得たユーザー名であること。
    EXPECT_EQ(std::wstring(L"profile-user"), profile_user_name);
    // [確認_正常系] - 環境にユーザーの環境変数 USERVAR が入ること。
    EXPECT_NE(environment_entries.end(),
              std::find(environment_entries.begin(), environment_entries.end(), std::wstring(L"USERVAR=user")));
    // [確認_正常系] - 環境で env_overrides の SHARED が勝つこと。
    EXPECT_NE(environment_entries.end(),
              std::find(environment_entries.begin(), environment_entries.end(), std::wstring(L"SHARED=override")));
    // [確認_正常系] - 環境にユーザーの環境の SHARED が残らないこと。
    EXPECT_EQ(environment_entries.end(),
              std::find(environment_entries.begin(), environment_entries.end(), std::wstring(L"SHARED=base")));
    EXPECT_EQ(0, unload_count_after_start); // [確認_正常系] - 起動の成功では UnloadUserProfile() を呼び出さないこと。
    EXPECT_EQ(1, unload_count); // [確認_正常系] - cplat_process_dispose() が UnloadUserProfile() を 1 回呼び出すこと。
}

// 起動に失敗した場合に、読み込んだプロファイルを解放し、CreateProcessWithTokenW を呼ばないことの確認
TEST(processTest, TokenStartReleasesProfileWhenCreateProcessFails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_userenv> mock_userenv;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE token_handle = reinterpret_cast<HANDLE>(0x300);
    HANDLE duplicated_handle = reinterpret_cast<HANDLE>(0x301);
    HANDLE profile_handle = reinterpret_cast<HANDLE>(0x302);
    wchar_t user_block[] = L"USERVAR=user\0";

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x925));
    token.handle = token_handle;
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT; // [状態] - ユーザーの環境を用意する。
    options.identity.token = &token;
    ON_CALL(mock_cplat, cplat_internal_account_id_from_token(_, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<2>(make_user_id(102U)),
                             Return(CPLAT_OK))); // [状態] - トークンのユーザーの取得を成功させる。
    ON_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - ユーザー名の取得を成功させる。
    ON_CALL(mock_userenv, LoadUserProfileW(_, _, _, _, _))
        .WillByDefault(
            [profile_handle](const char *, const int, const char *, HANDLE, LPPROFILEINFOW info)
            {
                info->hProfile = profile_handle;
                return TRUE;
            }); // [状態] - プロファイルの読み込みを成功させる。
    ON_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, _, _, _))
        .WillByDefault(
            DoAll(SetArgPointee<6>(duplicated_handle), Return(TRUE))); // [状態] - トークンの複製を成功させる。
    ON_CALL(mock_userenv, CreateEnvironmentBlock(_, _, _, _, _, _))
        .WillByDefault(DoAll(
            SetArgPointee<3>(static_cast<LPVOID>(user_block)),
            Return(
                TRUE))); // [状態] - CreateEnvironmentBlock() から環境ブロックを設定して TRUE を返すように既定動作を設定する。
    ON_CALL(mock_userenv, DestroyEnvironmentBlock(_, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - DestroyEnvironmentBlock() から TRUE を返すように既定動作を設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessAsUserW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessAsUserW() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(ERROR_ACCESS_DENIED));
    // [Pre-Assert確認_異常系] - UnloadUserProfile() が複製したトークンとプロファイルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UnloadUserProfile() から TRUE を返す。
    EXPECT_CALL(mock_userenv, UnloadUserProfile(_, _, _, duplicated_handle, profile_handle)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_異常系] - CloseHandle() が複製したトークンを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, duplicated_handle)).WillOnce(Return(TRUE));
    EXPECT_CALL(mock_windows, CreateProcessWithTokenW(_, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessWithTokenW() が呼び出されないこと。

    // Act
    // [手順] - CreateProcessAsUserW() が失敗する状態で、フラグありの TOKEN を起動する。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    // [確認_異常系] - 既定の対応の CPLAT_ERR_PERMISSION_DENIED を返すこと。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage); // [確認_異常系] - 段階が EXECUTE であること。
    EXPECT_EQ(nullptr, process);                         // [確認_異常系] - process が nullptr であること。
}

// プロファイルの読み込みの各段階の失敗を報告し、読み込み済みのプロファイルを解放することの確認
TEST(processTest, TokenStartReportsProfileLoadFailures)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_userenv> mock_userenv;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage load_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage environment_stage = CPLAT_PROCESS_START_STAGE_NONE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE token_handle = reinterpret_cast<HANDLE>(0x300);
    HANDLE duplicated_handle = reinterpret_cast<HANDLE>(0x301);
    HANDLE profile_handle = reinterpret_cast<HANDLE>(0x302);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x927));
    token.handle = token_handle;
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT; // [状態] - ユーザーの環境を用意する。
    options.identity.token = &token;
    ON_CALL(mock_cplat, cplat_internal_account_id_from_token(_, _, _, _))
        .WillByDefault(DoAll(SetArgPointee<2>(make_user_id(102U)),
                             Return(CPLAT_OK))); // [状態] - トークンのユーザーの取得を成功させる。
    ON_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - ユーザー名の取得を成功させる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LoadUserProfileW() が 3 回呼び出されること。
    // [Pre-Assert手順] - LoadUserProfileW() から 1 回目は FALSE、2 回目以降はプロファイルのハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_userenv, LoadUserProfileW(_, _, _, token_handle, _))
        .WillOnce(Return(FALSE))
        .WillRepeatedly(
            [profile_handle](const char *, const int, const char *, HANDLE, LPPROFILEINFOW info)
            {
                info->hProfile = profile_handle;
                return TRUE;
            });
    // [Pre-Assert確認_異常系] - DuplicateHandle() が 2 回呼び出されること。
    // [Pre-Assert手順] - DuplicateHandle() から 1 回目は FALSE、2 回目は複製したハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, token_handle, _, _, _, _, _))
        .WillOnce(Return(FALSE))
        .WillOnce(DoAll(SetArgPointee<6>(duplicated_handle), Return(TRUE)));
    // [Pre-Assert確認_異常系] - CreateEnvironmentBlock() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateEnvironmentBlock() から FALSE を返す。
    EXPECT_CALL(mock_userenv, CreateEnvironmentBlock(_, _, _, _, token_handle, FALSE)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED、ERROR_FILE_NOT_FOUND、ERROR_INVALID_PARAMETER を順に返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _))
        .WillOnce(Return(ERROR_ACCESS_DENIED))
        .WillOnce(Return(ERROR_FILE_NOT_FOUND))
        .WillOnce(Return(ERROR_INVALID_PARAMETER));
    // [Pre-Assert確認_異常系] - 複製の失敗で、元のトークンを指定した UnloadUserProfile() が 1 回呼び出されること。
    // [Pre-Assert手順] - UnloadUserProfile() から TRUE を返す。
    EXPECT_CALL(mock_userenv, UnloadUserProfile(_, _, _, token_handle, profile_handle)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - 環境の作成の失敗で、複製したトークンを指定した UnloadUserProfile() が 1 回呼び出されること。
    // [Pre-Assert手順] - UnloadUserProfile() から TRUE を返す。
    EXPECT_CALL(mock_userenv, UnloadUserProfile(_, _, _, duplicated_handle, profile_handle)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessAsUserW() が呼び出されないこと。

    // Act
    // [手順] - LoadUserProfileW() が失敗する状態で起動する。
    int load_result = cplat_process_start(&options, &process, &load_stage, nullptr);
    // [手順] - DuplicateHandle() が失敗する状態で起動する。
    int duplicate_result = cplat_process_start(&options, &process, nullptr, nullptr);
    // [手順] - CreateEnvironmentBlock() が失敗する状態で起動する。
    int environment_result = cplat_process_start(&options, &process, &environment_stage, nullptr);

    // Assert
    // [確認_異常系] - プロファイルの読み込みの失敗を、既定の対応の CPLAT_ERR_PERMISSION_DENIED で返すこと。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, load_result);
    // [確認_異常系] - 複製の失敗を、既定の対応の CPLAT_ERR_NOT_FOUND で返すこと。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, duplicate_result);
    // [確認_異常系] - 環境の作成の失敗を、既定の対応の CPLAT_ERR_INVALID_ARGUMENT で返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, environment_result);
    // [確認_異常系] - プロファイルの読み込みの失敗の段階が IDENTITY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, load_stage);
    // [確認_異常系] - 環境の作成の失敗の段階が IDENTITY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, environment_stage);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - process が nullptr であること。
}

// 起動対象のトークンからユーザーを取得できない場合に、プロファイルを読み込まずに失敗を返すことの確認
TEST(processTest, TokenStartFailsWhenTokenUserIsUnavailable)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_userenv> mock_userenv;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token token = {};
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE token_handle = reinterpret_cast<HANDLE>(0x300);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x928));
    token.handle = token_handle;
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT; // [状態] - ユーザーの環境を用意する。
    options.identity.token = &token;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_account_id_from_token() が、起動対象のトークンのハンドルと CPLAT_ACCOUNT_KIND_USER を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_account_id_from_token() から CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_account_id_from_token(token_handle, CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    EXPECT_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - LookupAccountSidW() が呼び出されないこと。
    EXPECT_CALL(mock_userenv, LoadUserProfileW(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - LoadUserProfileW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CreateProcessAsUserW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessAsUserW() が呼び出されないこと。

    // Act
    // [手順] - トークンのユーザーを取得できない状態で、フラグありの TOKEN を起動する。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_start() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, stage); // [確認_異常系] - 段階が IDENTITY であること。
    EXPECT_EQ(nullptr, process);                          // [確認_異常系] - process が nullptr であること。
}

// Windows 専用起動関数が名前を分解して CreateProcessWithLogonW へ渡し、空パスワードや使用後の消去を行うことの確認
TEST(processTest, CredentialStartSplitsNameAndErasesPassword)
{
    // Arrange
    struct LogonCall
    {
        std::wstring user;
        bool has_domain;
        std::wstring domain;
        std::wstring password;
        const void *password_pointer;
        DWORD logon_flags;
        DWORD creation_flags;
        LPVOID environment;
        DWORD startup_size;
        DWORD startup_flags;
    };

    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_windows_logon_options options = {};
    cplat_process *process = nullptr;
    cplat_error detail = {CPLAT_ERROR_DOMAIN_WINDOWS, CPLAT_ERR_UNKNOWN, 99UL};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x82A);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x82B);
    std::vector<LogonCall> logon_calls;
    std::vector<std::pair<void *, size_t>> zero_calls;
    int results[4] = {};

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x928));
    options.process.argv = argv;
    options.process.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.password = "p@ss";

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateProcessWithLogonW() が 4 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessWithLogonW() から、受け取った引数を記録し、プロセス ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(4)
        .WillRepeatedly(
            [&logon_calls, process_handle, thread_handle](const char *, const int, const char *, LPCWSTR user,
                                                          LPCWSTR domain, LPCWSTR password, DWORD logon_flags, LPCWSTR,
                                                          LPWSTR, DWORD creation_flags, LPVOID environment, LPCWSTR,
                                                          LPSTARTUPINFOW startup, LPPROCESS_INFORMATION info)
            {
                LogonCall call;

                call.user = user;
                call.has_domain = (domain != nullptr);
                call.domain = (domain != nullptr) ? domain : L"";
                call.password = password;
                call.password_pointer = password;
                call.logon_flags = logon_flags;
                call.creation_flags = creation_flags;
                call.environment = environment;
                call.startup_size = startup->cb;
                call.startup_flags = startup->dwFlags;
                logon_calls.push_back(call);

                return fill_process_information(info, process_handle, thread_handle);
            });
    // [Pre-Assert確認_正常系] - cplat_secure_zero() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_secure_zero() から、引数を記録して製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_secure_zero(_, _))
        .Times(4)
        .WillRepeatedly(
            [&zero_calls](void *buffer, size_t size)
            {
                zero_calls.push_back(std::make_pair(buffer, size));
                delegate_real_cplat_secure_zero(buffer, size);
            });

    // Act
    options.name = "DOMAIN\\user1";
    // [手順] - ドメイン付きの名前 DOMAIN\user1 で起動する。
    results[0] = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    cplat_process_dispose(process);
    options.name = "user2@example.com";
    // [手順] - UPN の名前 user2@example.com で起動する。
    results[1] = cplat_process_windows_start_with_logon(&options, &process, nullptr, nullptr);
    cplat_process_dispose(process);
    options.name = "user3";
    // [手順] - ドメインなしの名前 user3 で起動する。
    results[2] = cplat_process_windows_start_with_logon(&options, &process, nullptr, nullptr);
    cplat_process_dispose(process);
    options.password = "";
    // [手順] - 空文字列のパスワードで起動する。
    results[3] = cplat_process_windows_start_with_logon(&options, &process, nullptr, nullptr);
    cplat_process_dispose(process);

    // Assert
    ASSERT_EQ(4U, logon_calls.size()); // [状態確認] - CreateProcessWithLogonW() の呼び出しを 4 件記録していること。
    ASSERT_EQ(4U, zero_calls.size());  // [状態確認] - cplat_secure_zero() の呼び出しを 4 件記録していること。
    EXPECT_EQ(CPLAT_OK, results[0]);   // [確認_正常系] - 1 件目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, results[1]);   // [確認_正常系] - 2 件目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, results[2]);   // [確認_正常系] - 3 件目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, results[3]);   // [確認_正常系] - 4 件目の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 成功時に詳細がクリアされること。
    EXPECT_EQ(CPLAT_OK, detail.result);                // [確認_正常系] - 成功時の詳細の結果が CPLAT_OK であること。
    cplat_error last_detail{};
    // TLS の直前値を取り出す。
    cplat_error_get_last(&last_detail);
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, last_detail.domain); // [確認_正常系] - TLS の直前値もクリアされること。
    EXPECT_EQ(std::wstring(L"user1"), logon_calls[0].user); // [確認_正常系] - 1 件目のユーザー名が user1 であること。
    // [確認_正常系] - 1 件目のドメイン名が DOMAIN であること。
    EXPECT_EQ(std::wstring(L"DOMAIN"), logon_calls[0].domain);
    // [確認_正常系] - 2 件目のユーザー名が名前の全体 (UPN) であること。
    EXPECT_EQ(std::wstring(L"user2@example.com"), logon_calls[1].user);
    EXPECT_FALSE(logon_calls[1].has_domain);                // [確認_正常系] - 2 件目のドメイン名が nullptr であること。
    EXPECT_EQ(std::wstring(L"user3"), logon_calls[2].user); // [確認_正常系] - 3 件目のユーザー名が user3 であること。
    // [確認_正常系] - 3 件目のドメイン名が "." (ローカルのアカウント データベース) であること。
    EXPECT_EQ(std::wstring(L"."), logon_calls[2].domain);
    EXPECT_EQ(std::wstring(L"p@ss"), logon_calls[0].password); // [確認_正常系] - パスワードを UTF-16 で渡すこと。
    EXPECT_EQ(std::wstring(L""), logon_calls[3].password);     // [確認_正常系] - 空文字列のパスワードを OS に渡すこと。
    // [確認_正常系] - フラグなしの場合に LOGON_WITH_PROFILE を指定しないこと。
    EXPECT_EQ(0U, logon_calls[0].logon_flags);
    // [確認_正常系] - 作成フラグが CREATE_UNICODE_ENVIRONMENT だけであること。(継承ハンドルの一覧を使わないことの確認)
    EXPECT_EQ(static_cast<DWORD>(CREATE_UNICODE_ENVIRONMENT), logon_calls[0].creation_flags);
    // [確認_正常系] - env_overrides が nullptr の場合に、環境へ nullptr を渡すこと。
    EXPECT_EQ(nullptr, logon_calls[0].environment);
    // [確認_正常系] - STARTUPINFO の cb が STARTUPINFOW の大きさであること。
    EXPECT_EQ(sizeof(STARTUPINFOW), logon_calls[0].startup_size);
    // [確認_正常系] - STARTF_USESTDHANDLES を指定すること。
    EXPECT_NE(0U, logon_calls[0].startup_flags & STARTF_USESTDHANDLES);
    // [確認_正常系] - 1 件目で、渡したパスワードの領域を消去すること。
    EXPECT_EQ(logon_calls[0].password_pointer, zero_calls[0].first);
    // [確認_正常系] - 消去する大きさが、終端を含むパスワードの大きさであること。
    EXPECT_EQ((wcslen(L"p@ss") + 1U) * sizeof(wchar_t), zero_calls[0].second);
    // [確認_正常系] - 2 件目で、渡したパスワードの領域を消去すること。
    EXPECT_EQ(logon_calls[1].password_pointer, zero_calls[1].first);
    // [確認_正常系] - 3 件目で、渡したパスワードの領域を消去すること。
    EXPECT_EQ(logon_calls[2].password_pointer, zero_calls[2].first);
    // [確認_正常系] - 4 件目で、渡したパスワードの領域を消去すること。
    EXPECT_EQ(logon_calls[3].password_pointer, zero_calls[3].first);
}

// Windows 専用起動関数のフラグが LOGON_WITH_PROFILE になり、env_overrides が環境へ入ることの確認
TEST(processTest, CredentialStartUsesProfileFlagAndEnvironmentOverrides)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_windows_logon_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char override_entry[] = "CPLAT_CREDENTIAL_TEST=value";
    char *argv[] = {arg0, nullptr};
    char *overrides[] = {override_entry, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x82C);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x82D);
    DWORD logon_flags = 0U;
    std::vector<std::wstring> environment_entries;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x929));
    options.process.argv = argv;
    options.process.env_overrides = overrides;
    options.process.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.flags = CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE;
    options.name = "user";
    options.password = "password";

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateProcessWithLogonW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessWithLogonW() から、フラグと環境変数ブロックの項目を記録し、プロセス ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [&logon_flags, &environment_entries, process_handle,
             thread_handle](const char *, const int, const char *, LPCWSTR, LPCWSTR, LPCWSTR, DWORD flags, LPCWSTR,
                            LPWSTR, DWORD, LPVOID environment, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                logon_flags = flags;
                environment_entries = split_environment_block(environment);
                return fill_process_information(info, process_handle, thread_handle);
            });

    // Act
    // [手順] - フラグありで cplat_process_windows_start_with_logon() を呼び出す。
    int result = cplat_process_windows_start_with_logon(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - ログオン フラグが LOGON_WITH_PROFILE であること。
    EXPECT_EQ(static_cast<DWORD>(LOGON_WITH_PROFILE), logon_flags);
    // [確認_正常系] - 環境に env_overrides の変数が入ること。
    EXPECT_NE(environment_entries.end(), std::find(environment_entries.begin(), environment_entries.end(),
                                                   std::wstring(L"CPLAT_CREDENTIAL_TEST=value")));

    // Cleanup
    cplat_process_dispose(process);
}

// Windows 専用起動関数の引数検査、上限、ログオン失敗、detail_out/TLS 記録、パスワード消去の確認
TEST(processTest, CredentialStartReportsInvalidNameLimitAndLogonFailures)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_account_token dummy_token = {};
    cplat_process_windows_logon_options options = {};
    cplat_process *process = nullptr;
    cplat_process *limit_process = nullptr;
    cplat_error detail = {};
    cplat_error null_detail_last = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    std::string long_argument = make_long_argument(1025U);
    std::string limit_argument = make_long_argument(1024U);
    char *long_argv[] = {&long_argument[0], nullptr};
    char *limit_argv[] = {&limit_argument[0], nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x82E);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x82F);
    int zero_calls = 0;
    cplat_process_start_stage pad_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage logon_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage other_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage limit_stage = CPLAT_PROCESS_START_STAGE_PREPARE;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x92A));
    options.process.argv = argv;
    options.process.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.name = "user";
    options.password = "password";

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessWithLogonW() が 4 回だけ呼び出されること。(引数不正と 1025 文字の場合は呼び出されないことの確認)
    // [Pre-Assert手順] - CreateProcessWithLogonW() から 1〜3 回目は FALSE、4 回目はプロセス ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(FALSE))
        .WillOnce(Return(FALSE))
        .WillOnce(Return(FALSE))
        .WillOnce([process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPCWSTR, LPCWSTR,
                                                  DWORD, LPCWSTR, LPWSTR, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW,
                                                  LPPROCESS_INFORMATION info)
                  { return fill_process_information(info, process_handle, thread_handle); });
    // [Pre-Assert確認_異常系] - GetLastError() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_LOGON_FAILURE、ERROR_LOGON_FAILURE、ERROR_FILE_NOT_FOUND を順に返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _))
        .WillOnce(Return(ERROR_LOGON_FAILURE))
        .WillOnce(Return(ERROR_LOGON_FAILURE))
        .WillOnce(Return(ERROR_FILE_NOT_FOUND));
    // [Pre-Assert確認_正常系] - UTF-16 のパスワードを確保した後の失敗と成功で cplat_secure_zero() が呼ばれること。
    // [Pre-Assert手順] - cplat_secure_zero() から、呼び出しの回数を数えて製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_secure_zero(_, _))
        .WillRepeatedly(
            [&zero_calls](void *buffer, size_t size)
            {
                zero_calls++;
                delegate_real_cplat_secure_zero(buffer, size);
            });

    // Act
    int null_options_result = cplat_process_windows_start_with_logon(nullptr, &process, nullptr, &detail);
    int null_process_result = cplat_process_windows_start_with_logon(&options, nullptr, nullptr, &detail);
    options.name = nullptr;
    int null_name_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.name = "";
    int empty_name_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.name = "user";
    options.password = nullptr;
    int null_password_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.password = "password";
    options.flags = 0x00000002U;
    int bad_flags_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.flags = 0U;
    options.pad = 1U;
    int bad_pad_result = cplat_process_windows_start_with_logon(&options, &process, &pad_stage, &detail);
    options.pad = 0U;
    options.process.identity.token = &dummy_token;
    int nonzero_identity_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.process.identity.token = nullptr;
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    int callback_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    // [状態確認] - cplat_timespan_from_milliseconds() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_timespan_from_milliseconds(100, &options.process.termination_grace_period));
    int grace_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.process.termination_grace_period = {};
    options.name = "\\user";
    // [手順] - ドメイン名が空の名前 \user で起動する。
    int empty_domain_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.name = "DOMAIN\\";
    // [手順] - ユーザー名が空の名前 DOMAIN\ で起動する。
    int empty_user_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.name = "user";
    options.process.argv = long_argv;
    // [手順] - 1025 文字で起動する。
    int long_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.process.argv = argv;
    // [手順] - ERROR_LOGON_FAILURE で失敗する。
    int logon_failure_result = cplat_process_windows_start_with_logon(&options, &process, &logon_stage, &detail);
    cplat_error logon_detail = detail;
    cplat_error logon_last{};
    cplat_error_get_last(&logon_last);
    // [手順] - detail_out が NULL で ERROR_LOGON_FAILURE になる。
    int logon_failure_null_detail_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, nullptr);
    cplat_error_get_last(&null_detail_last);
    // [手順] - ERROR_FILE_NOT_FOUND で失敗する。
    int other_failure_result = cplat_process_windows_start_with_logon(&options, &process, &other_stage, &detail);
    options.process.argv = limit_argv;
    // [手順] - 1024 文字のコマンド ラインで起動する。
    int limit_result = cplat_process_windows_start_with_logon(&options, &limit_process, &limit_stage, &detail);

    // Assert
    // [確認_異常系] - オプションに nullptr を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_options_result);
    // [確認_異常系] - プロセスの出力先に nullptr を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_process_result);
    // [確認_異常系] - 名前に nullptr を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_name_result);
    // [確認_異常系] - 名前に空文字列を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_name_result);
    // [確認_異常系] - パスワードに nullptr を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_password_result);
    // [確認_異常系] - flags に未定義のビットを指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_flags_result);
    // [確認_異常系] - pad に 0 以外を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_pad_result);
    // [確認_異常系] - identity.token を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, nonzero_identity_result);
    // [確認_異常系] - 標準出力にコールバックを指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, callback_result);
    // [確認_異常系] - 終了の猶予時間を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, grace_result);
    // [確認_異常系] - ドメイン名が空の名前を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_domain_result);
    // [確認_異常系] - ユーザー名が空の名前を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_user_result);
    // [確認_異常系] - 1025 文字のコマンド ラインを指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, long_result);
    // [確認_異常系] - ERROR_LOGON_FAILURE で失敗した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, logon_failure_result);
    // [確認_異常系] - logon_detail.domain が CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, logon_detail.domain);
    // [確認_異常系] - logon_detail.result が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, logon_detail.result);
    // [確認_異常系] - logon_detail.code が ERROR_LOGON_FAILURE であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_LOGON_FAILURE), logon_detail.code);
    // [確認_異常系] - logon_last.domain が logon_detail.domain と一致すること。(TLS の直前値にも同じ詳細が残ることの確認)
    EXPECT_EQ(logon_detail.domain, logon_last.domain);
    // [確認_異常系] - logon_last.result が logon_detail.result と一致すること。(TLS の直前値にも同じ詳細が残ることの確認)
    EXPECT_EQ(logon_detail.result, logon_last.result);
    // [確認_異常系] - logon_last.code が logon_detail.code と一致すること。(TLS の直前値にも同じ詳細が残ることの確認)
    EXPECT_EQ(logon_detail.code, logon_last.code);
    // [確認_異常系] - 詳細の出力先に nullptr を指定し、ERROR_LOGON_FAILURE で失敗した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, logon_failure_null_detail_result);
    // [確認_異常系] - null_detail_last.domain が CPLAT_ERROR_DOMAIN_WINDOWS であること。(詳細の出力先がなくても TLS の直前値に残ることの確認)
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, null_detail_last.domain);
    // [確認_異常系] - null_detail_last.code が ERROR_LOGON_FAILURE であること。(詳細の出力先がなくても TLS の直前値に残ることの確認)
    EXPECT_EQ(static_cast<unsigned long>(ERROR_LOGON_FAILURE), null_detail_last.code);
    // [確認_異常系] - ERROR_FILE_NOT_FOUND で失敗した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, other_failure_result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, pad_stage); // [確認_異常系] - 引数の誤りの段階が PREPARE であること。
    // [確認_異常系] - ログオンの失敗の段階が IDENTITY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_IDENTITY, logon_stage);
    // [確認_異常系] - プログラムがない場合の段階が EXECUTE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, other_stage);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_NONE, limit_stage); // [確認_正常系] - 成功した場合の段階が NONE であること。
    EXPECT_EQ(nullptr, process);       // [確認_異常系] - 失敗した起動の process が nullptr であること。
    EXPECT_EQ(CPLAT_OK, limit_result); // [確認_正常系] - 1024 文字で CPLAT_OK を返すこと。
    EXPECT_NE(nullptr, limit_process); // [確認_正常系] - 1024 文字の場合に process が nullptr 以外であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 成功時に詳細がクリアされること。
    EXPECT_EQ(
        5, zero_calls); // [確認_正常系] - 1025 文字・ログオン失敗 3 回・成功 1 回のすべてでパスワードが消去されること。

    // Cleanup
    cplat_process_dispose(limit_process);
}

// Windows で、作業ディレクトリの誤りを、OS のエラー値によらず段階 WORKING_DIRECTORY で返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-026; uuid=a38e8bc2-e4c4-48c7-aaee-7b26f7e562d4
TEST(processTest, StartReportsWorkingDirectoryFailure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage missing_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage invalid_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error missing_detail = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x940));
    options.argv = argv;
    options.working_directory = "C:/cplat-test"; // [状態] - 作業ディレクトリを指定する。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessW() が 2 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(2)
        .WillRepeatedly(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetFileAttributesExW() が 2 回呼び出されること。
    // [Pre-Assert手順] - GetFileAttributesExW() から 1 回目は FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock_windows, GetFileAttributesExW(_, _, _, _, _, _)).WillOnce(Return(FALSE)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - GetLastError() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED、ERROR_PATH_NOT_FOUND、ERROR_DIRECTORY を順に返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _))
        .WillOnce(Return(ERROR_ACCESS_DENIED))
        .WillOnce(Return(ERROR_PATH_NOT_FOUND))
        .WillOnce(Return(ERROR_DIRECTORY));

    // Act
    // [手順] - 作業ディレクトリが存在しない状態で cplat_process_start() を呼び出す。
    int missing_result = cplat_process_start(&options, &process, &missing_stage, &missing_detail);
    // [手順] - 作業ディレクトリが存在し、CreateProcessW() が ERROR_DIRECTORY で失敗する状態で cplat_process_start() を呼び出す。
    int invalid_result = cplat_process_start(&options, &process, &invalid_stage, nullptr);

    // Assert
    // [確認_異常系] - 作業ディレクトリが存在しない場合の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, missing_result);
    // [確認_異常系] - 作業ディレクトリが存在しない場合の段階が WORKING_DIRECTORY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY, missing_stage);
    // [確認_異常系] - 詳細のコードが CreateProcessW() の ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), missing_detail.code);
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, missing_detail.result); // [確認_異常系] - 詳細の結果コードが戻り値と同じであること。
    // [確認_異常系] - ERROR_DIRECTORY の場合の戻り値が、対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_windows_error(ERROR_DIRECTORY), invalid_result);
    // [確認_異常系] - ERROR_DIRECTORY の場合の段階が WORKING_DIRECTORY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY, invalid_stage);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - process が nullptr であること。
}

/** 作業ディレクトリの場所がないことを表す OS のエラーです。 */
struct MissingWorkingDirectoryParam
{
    const char *name;
    const char *working_directory;
    DWORD error_code;
};

void PrintTo(const MissingWorkingDirectoryParam &, std::ostream *);
void PrintTo(const MissingWorkingDirectoryParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", working_directory: \"" << p.working_directory
        << "\", error_code: " << p.error_code;
}

class processMissingWorkingDirectoryTest : public testing::TestWithParam<MissingWorkingDirectoryParam>
{
};

// Windows で、作業ディレクトリのドライブや共有フォルダーがない場合も、存在しないものとして返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-026; uuid=a38e8bc2-e4c4-48c7-aaee-7b26f7e562d4
TEST_P(processMissingWorkingDirectoryTest, StartReportsMissingLocation)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x942));
    options.argv = argv;
    options.working_directory = GetParam().working_directory; // [状態] - 作業ディレクトリに、選んだ組のパスを指定する。
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系 回数=PARAM] - GetFileAttributesExW() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetFileAttributesExW() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetFileAttributesExW(_, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系 回数=PARAM] - GetLastError() が 2 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から 1 回目は ERROR_DIRECTORY、2 回目は選んだ組のエラーを返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _))
        .WillOnce(Return(ERROR_DIRECTORY))
        .WillOnce(Return(GetParam().error_code));

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, result); // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    // [確認_異常系 回数=PARAM] - 段階が WORKING_DIRECTORY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY, stage);
    // [確認_異常系 回数=PARAM] - 詳細のコードが CreateProcessW() の ERROR_DIRECTORY であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_DIRECTORY), detail.code);
    // [確認_異常系 回数=PARAM] - 詳細の結果コードが戻り値と同じであること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    EXPECT_EQ(nullptr, process); // [確認_異常系 回数=PARAM] - process が nullptr であること。
}

INSTANTIATE_TEST_SUITE_P(
    , processMissingWorkingDirectoryTest,
    testing::Values(MissingWorkingDirectoryParam{"Drive", "Q:/work", ERROR_INVALID_DRIVE},
                    MissingWorkingDirectoryParam{"ShareServer", "//server/share", ERROR_BAD_NETPATH},
                    MissingWorkingDirectoryParam{"ShareName", "//server/share", ERROR_BAD_NET_NAME}),
    [](const testing::TestParamInfo<MissingWorkingDirectoryParam> &param_info)
    { return std::string(param_info.param.name); });

// Windows で、優先度を指定した子を止めた状態で作り、優先度を確かめてから動かすことの確認
TEST(processTest, StartResumesChildAfterPriorityIsConfirmed)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_PREPARE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x850);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x851);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x941));
    options.argv = argv;
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.priority = CPLAT_PROCESS_PRIORITY_BELOW_NORMAL; // [状態] - 優先度に BELOW_NORMAL を指定する。

    // Pre-Assert
    testing::InSequence sequence;
    // [Pre-Assert確認_正常系] - CreateProcessW() が、優先度クラスと CREATE_SUSPENDED のフラグを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _,
                                             EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT |
                                                 BELOW_NORMAL_PRIORITY_CLASS | CREATE_SUSPENDED,
                                             _, _, _, _))
        .WillOnce([process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                                  LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD, LPVOID,
                                                  LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
                  { return fill_process_information(info, process_handle, thread_handle); });
    // [Pre-Assert確認_正常系] - GetPriorityClass() が、子のプロセス ハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から BELOW_NORMAL_PRIORITY_CLASS を返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, process_handle)).WillOnce(Return(BELOW_NORMAL_PRIORITY_CLASS));
    // [Pre-Assert確認_正常系] - ResumeThread() が、子のスレッド ハンドルを指定して、GetPriorityClass() の後に 1 回呼び出されること。
    // [Pre-Assert手順] - ResumeThread() から 1 を返す。
    EXPECT_CALL(mock_windows, ResumeThread(_, _, _, thread_handle)).WillOnce(Return(1U));

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, &stage, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_NONE, stage); // [確認_正常系] - 段階が NONE であること。
    EXPECT_NE(nullptr, process);                      // [確認_正常系] - process が nullptr 以外であること。

    // Cleanup
    cplat_process_dispose(process);
}

// Windows で、OS が優先度を下げた場合と動かせない場合に、子を動かさずに終了させることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-028; uuid=868f102b-20b8-49ff-a52b-55ef34edd73e
TEST(processTest, StartTerminatesChildWhenPriorityIsNotApplied)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options real_time_options = {};
    cplat_process_options high_options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage real_time_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage high_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage resume_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error real_time_detail = {};
    cplat_error high_detail = {};
    cplat_error resume_detail = {};
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x852);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x853);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x942));
    real_time_options.argv = argv;
    real_time_options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    real_time_options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    real_time_options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    high_options = real_time_options;
    real_time_options.priority = CPLAT_PROCESS_PRIORITY_REALTIME; // [状態] - 優先度に REALTIME を指定する。
    high_options.priority = CPLAT_PROCESS_PRIORITY_HIGH; // [状態] - 別の起動オプションの優先度に HIGH を指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessW() が 3 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(3)
        .WillRepeatedly([process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPWSTR,
                                                        LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES, BOOL, DWORD,
                                                        LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
                        { return fill_process_information(info, process_handle, thread_handle); });
    // [Pre-Assert確認_異常系] - GetPriorityClass() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から HIGH、NORMAL、HIGH の優先度クラスを順に返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, process_handle))
        .WillOnce(Return(HIGH_PRIORITY_CLASS))
        .WillOnce(Return(NORMAL_PRIORITY_CLASS))
        .WillOnce(Return(HIGH_PRIORITY_CLASS));
    // [Pre-Assert確認_異常系] - ResumeThread() が、優先度が指定どおりの 3 回目の起動だけで 1 回呼び出されること。
    // [Pre-Assert手順] - ResumeThread() から失敗を表す 0xFFFFFFFF を返す。
    EXPECT_CALL(mock_windows, ResumeThread(_, _, _, thread_handle)).WillOnce(Return(0xFFFFFFFFU));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_INVALID_HANDLE を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(ERROR_INVALID_HANDLE));

    // [Pre-Assert確認_異常系] - TerminateProcess() が、子のプロセス ハンドルと CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - TerminateProcess() から TRUE を返す。
    EXPECT_CALL(mock_windows, TerminateProcess(_, _, _, process_handle, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
        .Times(3)
        .WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_異常系] - WaitForSingleObject() が、子のプロセス ハンドルを指定して 3 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, process_handle, _))
        .Times(3)
        .WillRepeatedly(Return(WAIT_OBJECT_0));

    // Act
    // [手順] - OS がリアルタイムを「高」に下げる状態で cplat_process_start() を呼び出す。
    int real_time_result = cplat_process_start(&real_time_options, &process, &real_time_stage, &real_time_detail);
    // [手順] - OS が「高」を「通常」に下げる状態で cplat_process_start() を呼び出す。
    int high_result = cplat_process_start(&high_options, &process, &high_stage, &high_detail);
    // [手順] - ResumeThread() が失敗する状態で cplat_process_start() を呼び出す。
    int resume_result = cplat_process_start(&high_options, &process, &resume_stage, &resume_detail);

    // Assert
    // [確認_異常系] - リアルタイムにならない場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, real_time_result);
    // [確認_異常系] - リアルタイムにならない場合の段階が PRIORITY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PRIORITY, real_time_stage);
    // [確認_異常系] - リアルタイムにならない場合の詳細のコードが ERROR_PRIVILEGE_NOT_HELD であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_PRIVILEGE_NOT_HELD), real_time_detail.code);
    // [確認_異常系] - 「高」にならない場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, high_result);
    // [確認_異常系] - 「高」にならない場合の段階が PRIORITY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PRIORITY, high_stage);
    // [確認_異常系] - 「高」にならない場合の詳細のコードが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), high_detail.code);
    // [確認_異常系] - 動かせない場合の戻り値が、ERROR_INVALID_HANDLE に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_windows_error(ERROR_INVALID_HANDLE), resume_result);
    // [確認_異常系] - 動かせない場合の段階が EXECUTE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, resume_stage);
    // [確認_異常系] - 動かせない場合の詳細のコードが ERROR_INVALID_HANDLE であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_INVALID_HANDLE), resume_detail.code);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - process が nullptr であること。
}

// Windows の名前とパスワードによる起動で、優先度が指定どおりにならない場合に、子を動かさずに終了させることの確認
TEST(processTest, CredentialStartTerminatesChildWhenPriorityIsLowered)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_windows_logon_options options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x854);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x855);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x943));
    options.name = "user";
    options.password = "password";
    options.process.argv = argv;
    options.process.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.priority = CPLAT_PROCESS_PRIORITY_REALTIME; // [状態] - 優先度に REALTIME を指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateProcessWithLogonW() が、優先度クラスと CREATE_SUSPENDED のフラグを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessWithLogonW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(
                                  _, _, _, _, _, _, _, _, _,
                                  CREATE_UNICODE_ENVIRONMENT | REALTIME_PRIORITY_CLASS | CREATE_SUSPENDED, _, _, _, _))
        .WillOnce([process_handle, thread_handle](const char *, const int, const char *, LPCWSTR, LPCWSTR, LPCWSTR,
                                                  DWORD, LPCWSTR, LPWSTR, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW,
                                                  LPPROCESS_INFORMATION info)
                  { return fill_process_information(info, process_handle, thread_handle); });
    // [Pre-Assert確認_異常系] - GetPriorityClass() が、子のプロセス ハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から HIGH_PRIORITY_CLASS を返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, process_handle)).WillOnce(Return(HIGH_PRIORITY_CLASS));
    // [Pre-Assert確認_異常系] - ResumeThread() が呼び出されないこと。
    EXPECT_CALL(mock_windows, ResumeThread(_, _, _, _)).Times(0);

    // [Pre-Assert確認_異常系] - TerminateProcess() が、子のプロセス ハンドルと CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - TerminateProcess() から TRUE を返す。
    EXPECT_CALL(mock_windows, TerminateProcess(_, _, _, process_handle, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_異常系] - WaitForSingleObject() が、子のプロセス ハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForSingleObject(_, _, _, process_handle, _)).WillOnce(Return(WAIT_OBJECT_0));

    // Act
    // [手順] - cplat_process_windows_start_with_logon() を呼び出す。
    int result = cplat_process_windows_start_with_logon(&options, &process, &stage, nullptr);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, result);
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PRIORITY, stage); // [確認_異常系] - 段階が PRIORITY であること。
    EXPECT_EQ(nullptr, process);                          // [確認_異常系] - process が nullptr であること。
}

// Windows 専用起動関数でバッチ ファイルの shell_route (NEVER / NON_EXECUTABLE_FILE / 拒否文字) を検証することの確認
TEST(processTest, CredentialStartHandlesBatchFileShellRoute)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_windows_logon_options options = {};
    cplat_process *process = nullptr;
    cplat_error detail = {CPLAT_ERROR_DOMAIN_WINDOWS, CPLAT_ERR_UNKNOWN, 99UL};
    char batch_path[] = "C:\\temp\\run.bat";
    char safe_arg[] = "hello";
    char bad_arg[] = "a&b";
    char *safe_argv[] = {batch_path, safe_arg, nullptr};
    char *bad_argv[] = {batch_path, bad_arg, nullptr};
    HANDLE process_handle = reinterpret_cast<HANDLE>(0x830);
    HANDLE thread_handle = reinterpret_cast<HANDLE>(0x831);
    std::wstring captured_app;
    std::wstring captured_cmd;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x92B));
    options.name = "user";
    options.password = "password";
    options.process.argv = safe_argv;
    options.process.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.process.stderr_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateProcessWithLogonW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessWithLogonW() から、アプリケーション名とコマンド ラインを記録し、プロセス ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [&captured_app, &captured_cmd, process_handle,
             thread_handle](const char *, const int, const char *, LPCWSTR, LPCWSTR, LPCWSTR, DWORD, LPCWSTR app_name,
                            LPWSTR cmd_line, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                captured_app = (app_name != nullptr) ? app_name : L"";
                captured_cmd = (cmd_line != nullptr) ? cmd_line : L"";
                return fill_process_information(info, process_handle, thread_handle);
            });

    // Act
    options.process.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NEVER;
    int never_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.process.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE;
    options.process.argv = bad_argv;
    int bad_arg_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);
    options.process.argv = safe_argv;
    int routed_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);

    // Assert
    // [確認_異常系] - shell_route が CPLAT_PROCESS_SHELL_ROUTE_NEVER の cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, never_result);
    // [確認_異常系] - 引数に "a&b" を指定した cplat_process_windows_start_with_logon() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_arg_result);
    // [確認_正常系] - shell_route が CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE の cplat_process_windows_start_with_logon() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, routed_result);
    // [確認_正常系] - L"cmd.exe" を探した captured_app.find() の戻り値が std::wstring::npos 以外であること。(cmd.exe を経由したことの確認)
    EXPECT_NE(std::wstring::npos, captured_app.find(L"cmd.exe"));
    // [確認_正常系] - L"/d /s /c" を探した captured_cmd.find() の戻り値が std::wstring::npos 以外であること。
    EXPECT_NE(std::wstring::npos, captured_cmd.find(L"/d /s /c"));
    // [確認_正常系] - process が nullptr 以外であること。
    EXPECT_NE(nullptr, process);
    // [確認_正常系] - detail.domain が CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);

    // Cleanup
    cplat_process_dispose(process);
}

/** 取り込んだ出力を std::string へ追記するコールバックです (テストの補助。確認は含みません)。 */
static void append_windows_output(cplat_process_output_stream, const char *data, size_t size, void *context)
{
    static_cast<std::string *>(context)->append(data, size);
}

/** 環境変数の値を返します。未設定の場合は空の文字列を返します (テストの補助。確認は含みません)。 */
static std::string windows_getenv(const char *name)
{
    char *value = nullptr;
    size_t size = 0;
    std::string result;

    if (_dupenv_s(&value, &size, name) == 0 && value != nullptr)
    {
        result = value;
    }

    free(value);
    return result;
}

/** 一時ディレクトリの下のファイルのパスを作ります (テストの補助。確認は含みません)。 */
static std::string windows_temp_path(const char *name)
{
    std::string path = windows_getenv("TEMP");

    if (path.empty())
    {
        path = ".";
    }

    path += "\\";
    path += name;

    return path;
}

// shell_route が NEVER のまま Windows のバッチ ファイルを指定すると、起動せずに CPLAT_ERR_UNSUPPORTED を返すことの確認
TEST(processTest, BatchFileWithoutShellRouteIsUnsupported)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    char arg0[] = "C:\\work\\build.BAT";
    char arg1[] = "x";
    char *argv[] = {arg0, arg1, nullptr};
    char cmd0[] = "C:\\work\\setup.cmd";
    char *cmd_argv[] = {cmd0, nullptr};
    cplat_process_options options = {};
    cplat_process_options cmd_options = {};
    cplat_process *process = nullptr;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;         // [状態] - 大文字の拡張子 .BAT のバッチ ファイルを、ゼロ初期化の指定で用意する。
    cmd_options.argv = cmd_argv; // [状態] - 拡張子 .cmd のバッチ ファイルを、ゼロ初期化の指定で用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateProcessW() が呼び出されないこと。

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int start_result = cplat_process_start(&options, &process, nullptr, nullptr);
    // [手順] - cplat_process_run_sync() を呼び出す。
    int run_result =
        cplat_process_run_sync(&cmd_options, cplat_test_timespan_infinity(), &exit_status, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, start_result); // [確認_正常系] - .BAT の起動が CPLAT_ERR_UNSUPPORTED であること。
    // [確認_正常系] - .cmd の同期の実行が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, run_result);
    EXPECT_EQ(nullptr, process); // [確認_正常系] - process が nullptr のままであること。
}

// バッチ ファイルへ拒否する文字を含む引数を渡すと、起動せずに CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
TEST(processTest, BatchFileRejectsSpecialCharacters)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    const char *const rejected_args[] = {"a\"b",
                                         "50%",
                                         "hi!",
                                         "a^b",
                                         "a&b",
                                         "a|b",
                                         "a<b",
                                         "a>b",
                                         "(a",
                                         "a)",
                                         "a\rb",
                                         "a\nb",
                                         "a\" & echo INJECTED & rem"};
    const size_t count = CPLAT_COUNTOF(rejected_args);
    std::vector<int> results;
    char arg0[] = "C:\\work\\run.bat";
    char path_with_amp[] = "C:\\work&co\\run.bat";

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateProcessW() が呼び出されないこと。

    // Act
    for (size_t i = 0U; i < count; i++)
    {
        std::vector<char> arg(rejected_args[i], rejected_args[i] + std::strlen(rejected_args[i]) + 1U);
        char *argv[] = {arg0, arg.data(), nullptr};
        cplat_process_options options = {};
        cplat_process *process = nullptr;

        options.argv = argv;
        options.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE;
        // [手順] - 拒否する文字を含む引数で起動する。
        results.push_back(cplat_process_start(&options, &process, nullptr, nullptr));
    }
    {
        char *argv[] = {path_with_amp, nullptr};
        cplat_process_options options = {};
        cplat_process *process = nullptr;

        options.argv = argv;
        options.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE;
        // [手順] - & を含むパスで起動する。
        results.push_back(cplat_process_start(&options, &process, nullptr, nullptr));
    }

    // Assert
    ASSERT_EQ(count + 1U, results.size()); // [確認_異常系] - すべての入力を試したこと。
    for (size_t i = 0U; i < results.size(); i++)
    {
        // [確認_異常系 回数=13+1] - 各入力の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, results[i]) << "case " << i;
    }
}

// shell_route を有効にすると、バッチ ファイルが固定の cmd.exe 経由で実行され、許可する文字がそのまま届くことの確認
TEST(processTest, BatchFileRunsThroughSystemCmdWithAllowedCharacters)
{
    // Arrange
    std::string batch_path = windows_temp_path("cplat_managed_args.bat");
    {
        FILE *fp = nullptr;
        // [状態] - 第 1 引数を角括弧で囲んで出力し、終了コード 9 で終わるバッチ ファイルを書く。
        // [状態確認] - fopen_s() の戻り値が 0 であること。
        ASSERT_EQ(0, fopen_s(&fp, batch_path.c_str(), "wb"));
        std::fputs("@echo off\r\necho [%~1]\r\nexit /b 9\r\n", fp);
        std::fclose(fp);
    }
    std::vector<char> arg0(batch_path.begin(), batch_path.end());
    arg0.push_back('\0');
    char arg1[] = "a b;c=d,e[f]{g}'h+~`";
    char *argv[] = {arg0.data(), arg1, nullptr};
    std::string output;
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.shell_route = CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = append_windows_output;
    options.output_context = &output; // [状態] - シェルへの回送を有効にし、標準出力を取り込む。

    // Pre-Assert

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(20000), &exit_status, nullptr,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(9)); // [確認_正常系] - 終了コードが 9 であること。
    // [確認_正常系] - 引数が 1 つのまま変わらずに届くこと。
    EXPECT_NE(std::string::npos, output.find("[a b;c=d,e[f]{g}'h+~`]"));

    // Cleanup
    std::remove(batch_path.c_str());
}

// 環境変数 COMSPEC を別のプログラムに変えても、システム ディレクトリの cmd.exe が使われることの確認
TEST(processTest, RunShellSyncIgnoresComspec)
{
    // Arrange
    std::string saved_value = windows_getenv("COMSPEC");
    // [状態] - COMSPEC を存在しないプログラムにする。
    // [状態確認] - _putenv_s() の戻り値が 0 であること。
    ASSERT_EQ(0, _putenv_s("COMSPEC", "C:\\cplat_nonexistent\\bogus.exe"));
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // Pre-Assert

    // Act
    int result =
        cplat_process_run_shell_sync("exit /b 7", nullptr, cplat_test_timespan_from_milliseconds(20000), &exit_status,
                                     nullptr, nullptr); // [手順] - cplat_process_run_shell_sync() を呼び出す。
    (void)_putenv_s("COMSPEC", saved_value.c_str());

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(7)); // [確認_正常系] - 終了コードが 7 であること。
}

// cplat_process_run_shell_sync() の出力の取り込みと、期限切れで CPLAT_ERR_TIMEOUT を返すことの確認
// (期限切れの後にプロセスが残らないことは、RunShellSyncTimeoutLeavesNoPipelineProcess で確かめる)
TEST(processTest, RunShellSyncCapturesOutputAndTerminatesJobOnTimeout)
{
    // Arrange
    std::string out;
    std::string err;
    cplat_process_options out_options = {};
    cplat_process_options err_options = {};
    cplat_process_exit_status out_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status err_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status late_status = cplat_test_process_exit_status_unset();

    out_options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    out_options.output_fn = append_windows_output;
    out_options.output_context = &out; // [状態] - 標準出力を取り込む。
    err_options.stderr_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    err_options.output_fn = append_windows_output;
    err_options.output_context = &err; // [状態] - 標準エラー出力を取り込む。

    // Pre-Assert

    // Act
    int out_result =
        cplat_process_run_shell_sync("echo out-text", &out_options, cplat_test_timespan_from_milliseconds(20000),
                                     &out_status, nullptr, nullptr); // [手順] - 標準出力へ書くコマンドを実行する。
    int err_result = cplat_process_run_shell_sync("echo err-text 1>&2", &err_options,
                                                  cplat_test_timespan_from_milliseconds(20000), &err_status, nullptr,
                                                  nullptr); // [手順] - 標準エラー出力へ書くコマンドを実行する。
    int late_result = cplat_process_run_shell_sync(
        "ping -n 60 127.0.0.1 >NUL", nullptr, cplat_test_timespan_from_milliseconds(300), &late_status, nullptr,
        nullptr); // [手順] - 期限 300 ms で、約 59 秒かかるコマンドを実行する。

    // Assert
    EXPECT_EQ(CPLAT_OK, out_result);                    // [確認_正常系] - 標準出力の実行が CPLAT_OK であること。
    EXPECT_NE(std::string::npos, out.find("out-text")); // [確認_正常系] - 標準出力が届くこと。
    EXPECT_EQ(CPLAT_OK, err_result);                    // [確認_正常系] - 標準エラー出力の実行が CPLAT_OK であること。
    EXPECT_NE(std::string::npos, err.find("err-text")); // [確認_正常系] - 標準エラー出力が届くこと。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, late_result);          // [確認_正常系] - 期限切れが CPLAT_ERR_TIMEOUT であること。
}

// 子孫の管理で、ジョブを作り、属性リストで起動と同時に入れ、新しいプロセス グループで起動することの確認
TEST(processTest, ManagedStartCreatesJobAndUsesJobListAttribute)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE job_handle = reinterpret_cast<HANDLE>(0x950);
    DWORD create_flags = 0U;

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x951));
    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 子孫の管理を有効にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateJobObjectW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateJobObjectW() からジョブのハンドルを返す。
    EXPECT_CALL(mock_windows, CreateJobObjectW(_, _, _, nullptr, nullptr)).WillOnce(Return(job_handle));
    EXPECT_CALL(mock_windows, InitializeProcThreadAttributeList(_, _, _, _, 2U, 0U, _))
        .Times(
            2); // [Pre-Assert確認_正常系] - InitializeProcThreadAttributeList() が属性の数 2 を指定して 2 回呼び出されること。
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が PROC_THREAD_ATTRIBUTE_HANDLE_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows, UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, _, _, _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - UpdateProcThreadAttribute() が PROC_THREAD_ATTRIBUTE_JOB_LIST を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - UpdateProcThreadAttribute() から TRUE を返す。
    EXPECT_CALL(mock_windows,
                UpdateProcThreadAttribute(_, _, _, _, 0U, PROC_THREAD_ATTRIBUTE_JOB_LIST, _, sizeof(HANDLE), _, _))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [&create_flags](const char *, const int, const char *, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES,
                            LPSECURITY_ATTRIBUTES, BOOL, DWORD flags, LPVOID, LPCWSTR, LPSTARTUPINFOW,
                            LPPROCESS_INFORMATION info)
            {
                create_flags = flags;
                return fill_process_information(info, reinterpret_cast<HANDLE>(0x952), reinterpret_cast<HANDLE>(0x953));
            });
    // [Pre-Assert確認_正常系] - CloseHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - 破棄で、ジョブのハンドルを指定して CloseHandle() が 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, job_handle)).WillOnce(Return(TRUE));

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);
    cplat_process_dispose(process); // [手順] - cplat_process_dispose() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_NE(0U, create_flags & CREATE_NEW_PROCESS_GROUP); // [確認_正常系] - CREATE_NEW_PROCESS_GROUP を指定すること。
}

// 子孫の管理で、強制終了がジョブの全体へ cplat の専用の値を渡すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, ManagedTerminatePassesDedicatedExitCodeToJob)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    HANDLE job_handle = reinterpret_cast<HANDLE>(0x954);

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x955));
    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 子孫の管理を有効にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - CreateJobObjectW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateJobObjectW() からジョブのハンドルを返す。
    EXPECT_CALL(mock_windows, CreateJobObjectW(_, _, _, nullptr, nullptr)).WillOnce(Return(job_handle));

    // [Pre-Assert確認_正常系] - CreateProcessW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateProcessW() から、プロセス ハンドルとスレッド ハンドルを設定して TRUE を返す。
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, LPCWSTR, LPWSTR, LPSECURITY_ATTRIBUTES, LPSECURITY_ATTRIBUTES,
               BOOL, DWORD, LPVOID, LPCWSTR, LPSTARTUPINFOW, LPPROCESS_INFORMATION info)
            {
                return fill_process_information(info, reinterpret_cast<HANDLE>(0x956), reinterpret_cast<HANDLE>(0x957));
            });

    // [Pre-Assert確認_正常系] - TerminateJobObject() が、ジョブのハンドルと CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - TerminateJobObject() から TRUE を返す。
    EXPECT_CALL(mock_windows, TerminateJobObject(_, _, _, job_handle, CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE))
        .WillOnce(Return(TRUE));

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int start_result = cplat_process_start(&options, &process, nullptr, nullptr);
    int terminate_result = cplat_process_terminate(process); // [手順] - cplat_process_terminate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, start_result);     // [確認_正常系] - cplat_process_start() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_process_dispose(process);
}

// 子孫の管理でジョブの作成に失敗した場合に、起動せずに OS のエラーに対応する結果コードを返すことの確認
TEST(processTest, ManagedStartReportsJobCreationFailure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};

    set_windows_start_defaults(mock_windows, mock_cplat, reinterpret_cast<HANDLE>(0x961));
    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 子孫の管理を有効にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateJobObjectW() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateJobObjectW() から NULL を返す。
    EXPECT_CALL(mock_windows, CreateJobObjectW(_, _, _, _, _)).WillOnce(Return(nullptr));
    // [状態] - GetLastError() から ERROR_ACCESS_DENIED を返すように既定動作を設定する。
    ON_CALL(mock_windows, GetLastError(_, _, _)).WillByDefault(Return(ERROR_ACCESS_DENIED));
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessW() が呼び出されないこと。

    // Act
    // [手順] - cplat_process_start() を呼び出す。
    int result = cplat_process_start(&options, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED), result);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - process が nullptr のままであること。
}

// 出力の取り込みのパイプの作成に失敗した場合に、起動せずに失敗を返すことの確認
TEST(processTest, OutputCallbackReportsCreatePipeFailure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    std::string output;
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.argv = argv;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = append_windows_output;
    options.output_context = &output; // [状態] - 標準出力の取り込みを指定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreatePipe() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreatePipe() から FALSE を返す。
    EXPECT_CALL(mock_windows, CreatePipe(_, _, _, _, _, _, _)).WillOnce(Return(FALSE));
    // [状態] - GetLastError() から ERROR_NOT_ENOUGH_MEMORY を返すように既定動作を設定する。
    ON_CALL(mock_windows, GetLastError(_, _, _)).WillByDefault(Return(ERROR_NOT_ENOUGH_MEMORY));
    EXPECT_CALL(mock_windows, CreateProcessW(_, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateProcessW() が呼び出されないこと。

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(10000), &exit_status, nullptr,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_NOT_ENOUGH_MEMORY に対応する結果コードであること。
    EXPECT_EQ(cplat_internal_result_from_windows_error(ERROR_NOT_ENOUGH_MEMORY), result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
}

// CreateProcessWithLogonW の経路と子孫の管理の組み合わせが、起動せずに CPLAT_ERR_UNSUPPORTED になることの確認
TEST(processTest, CredentialWithDescendantsIsUnsupported)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    char arg0[] = "C:\\Windows\\System32\\cmd.exe";
    char *argv[] = {arg0, nullptr};
    cplat_process_windows_logon_options options = {};
    cplat_process *process = nullptr;
    cplat_error detail = {CPLAT_ERROR_DOMAIN_WINDOWS, CPLAT_ERR_UNKNOWN, 99UL};

    options.process.argv = argv;
    options.name = "user";
    options.password = "";
    options.process.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS; // [状態] - 子孫の管理を指定する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, CreateProcessWithLogonW(_, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateProcessWithLogonW() が呼び出されないこと。
    EXPECT_CALL(mock_windows, CreateJobObjectW(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - CreateJobObjectW() が呼び出されないこと。

    // Act
    // [手順] - cplat_process_windows_start_with_logon() を呼び出す。
    int start_result = cplat_process_windows_start_with_logon(&options, &process, nullptr, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, start_result);    // [確認_正常系] - 起動が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(nullptr, process);                       // [確認_正常系] - process が nullptr のままであること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain); // [確認_正常系] - 非対応時も詳細がクリアされること。
}

/** 補助のプロセスが、コンソール制御イベントを確かめられないことを表す終了コードです。 */
static const int kWindowsRoleNoConsole = 77;

/** 補助のプロセスのコンソールに、補助のプロセスとその子孫以外のプロセスが付いているため、イベントを送らなかったことを表す出力の目印です。 */
static const char kWindowsNotIsolatedTag[] = "console-not-isolated";

/** 補助のプロセスの終了を待つ上限 [ms] です。 */
static const DWORD kWindowsHelperWaitMs = 60000U;

/** 終了要求の中継を確かめるコンソール制御イベントです。 */
static const DWORD kWindowsConsoleEvents[] = {CTRL_C_EVENT, CTRL_BREAK_EVENT};

/** 補助のプロセスの実行結果です (テストの補助。確認は含みません)。 */
struct windows_helper_result
{
    bool launched = false;
    DWORD exit_code = 0U;
    std::string output;
    DWORD grandchild_pid = 0U;
    bool grandchild_gone = false;
};

/** 取り込んだ出力を、出力元ごとに蓄えます (テストの補助。確認は含みません)。 */
struct windows_output_record
{
    std::string out;
    std::string err;
};

/** 取り込んだ出力を windows_output_record へ追記するコールバックです (テストの補助。確認は含みません)。 */
static void record_windows_output(cplat_process_output_stream stream, const char *data, size_t size, void *context)
{
    windows_output_record *record = static_cast<windows_output_record *>(context);

    if (stream == CPLAT_PROCESS_OUTPUT_STREAM_STDOUT)
    {
        record->out.append(data, size);
    }
    else
    {
        record->err.append(data, size);
    }
}

/** ファイルに書かれた PID を、書かれるまで最大 10 秒待って読みます。読めない場合は 0 を返します (テストの補助。確認は含みません)。 */
static DWORD windows_wait_pid_file(const std::string &path)
{
    std::string text = helper_wait_text_line(path);

    return static_cast<DWORD>(std::strtoul(text.c_str(), nullptr, 10));
}

/** PID のプロセスが存在しないか、最大 10 秒の間に終了することを判定します (テストの補助。確認は含みません)。 */
static bool windows_wait_process_gone(const DWORD pid)
{
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);

    if (process == nullptr)
    {
        return true;
    }

    DWORD wait_result = WaitForSingleObject(process, 10000U);
    (void)CloseHandle(process); /* 待機の結果は wait_result で判定するため、閉じる操作の戻り値は明示的に破棄する。 */

    return wait_result == WAIT_OBJECT_0;
}

/** 一時ディレクトリの下に、このテストのプロセスに固有のディレクトリを作ります。作れない場合は空文字列を返します (テストの補助。確認は含みません)。 */
static std::string windows_make_temp_dir()
{
    static unsigned int sequence = 0U;
    std::string name = "cplat_managed_" + std::to_string(GetCurrentProcessId()) + "_" + std::to_string(++sequence);
    std::string path = windows_temp_path(name.c_str());

    if (!CreateDirectoryW(windows_widen(path).c_str(), nullptr))
    {
        return std::string();
    }

    return path;
}

/** ディレクトリの直下のファイルとディレクトリ自身を削除します (テストの補助。確認は含みません)。 */
static void windows_remove_temp_dir(const std::string &dir)
{
    WIN32_FIND_DATAW data;
    HANDLE find = FindFirstFileW(windows_widen(dir + "\\*").c_str(), &data);

    if (find != INVALID_HANDLE_VALUE)
    {
        do
        {
            if ((data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0U)
            {
                /* 後始末のため、削除できないファイル (残ったプロセスが開いているものなど) は残し、戻り値は明示的に破棄する。 */
                (void)DeleteFileW((windows_widen(dir) + L"\\" + data.cFileName).c_str());
            }
        } while (FindNextFileW(find, &data));

        (void)FindClose(find); /* 後始末の経路のため、戻り値は明示的に破棄する。 */
    }

    (void)RemoveDirectoryW(windows_widen(dir).c_str()); /* 後始末の経路のため、戻り値は明示的に破棄する。 */
}

/** コンソール制御イベントを、補助の役へ渡す名前にします (テストの補助。確認は含みません)。 */
static const char *windows_event_name(const DWORD ctrl_event)
{
    return (ctrl_event == CTRL_C_EVENT) ? "c" : "break";
}

/** 補助の役へ渡された名前を、コンソール制御イベントにします (テストの補助。確認は含みません)。 */
static DWORD windows_parse_event(const std::string &name)
{
    return (name == "c") ? CTRL_C_EVENT : CTRL_BREAK_EVENT;
}

/** PID の一覧を、コンマで区切った文字列にします (テストの補助。確認は含みません)。 */
static std::string windows_join_pids(const std::vector<DWORD> &pids)
{
    std::string text;

    for (const DWORD pid : pids)
    {
        if (!text.empty())
        {
            text += ",";
        }

        text += std::to_string(pid);
    }

    return text;
}

/** PID のプロセスの実行ファイルの名前 (UTF-8) を返します。取得できない場合は "?" を返します (テストの補助。確認は含みません)。 */
static std::string windows_process_image_name(const DWORD pid)
{
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    std::vector<wchar_t> path(32768U, L'\0');
    DWORD wchar_len = static_cast<DWORD>(path.size());

    if (process == nullptr)
    {
        return "?";
    }

    BOOL ok = QueryFullProcessImageNameW(process, 0U, path.data(), &wchar_len);
    (void)CloseHandle(process); /* 名前の取得の結果は ok で判定するため、閉じる操作の戻り値は明示的に破棄する。 */

    if (!ok)
    {
        return "?";
    }

    std::wstring wide(path.data(), wchar_len);
    size_t slash = wide.find_last_of(L"\\/");
    std::wstring base = (slash == std::wstring::npos) ? wide : wide.substr(slash + 1U);
    int size = WideCharToMultiByte(CP_UTF8, 0U, base.c_str(), -1, nullptr, 0, nullptr, nullptr);

    if (size <= 0)
    {
        return "?";
    }

    std::vector<char> buffer(static_cast<size_t>(size), '\0');

    if (WideCharToMultiByte(CP_UTF8, 0U, base.c_str(), -1, buffer.data(), size, nullptr, nullptr) <= 0)
    {
        return "?";
    }

    return std::string(buffer.data());
}

/**
 * 自プロセスが接続したコンソールに付いているプロセスが、allowed_pids (補助の親とその子孫) だけであるかを調べます。
 * allowed_pids だけの場合は空文字列を返し、ほかのプロセスが 1 つでも付いている場合や一覧を取得できない場合は、
 * kWindowsNotIsolatedTag で始まる理由を返します (テストの補助。確認は含みません)。
 *
 * CTRL_C_EVENT はプロセス グループを限定できず、コンソールに付いているすべてのプロセスへ届く。
 * テストのプロセスが含まれないことだけを確かめても、同じコンソールに付いている make、シェル、OpenCppCoverage、
 * 並列に動くほかのテストへ届くことは防げないため、付いているプロセスの全体を照合する。
 * 補助の親は CREATE_NO_WINDOW で起動するが、文書はこのフラグについて「console handle is not set」とだけ記載し、
 * 新しいコンソールを作ることを定めていない。新しいコンソールを作ることを定めているのは CREATE_NEW_CONSOLE と
 * AllocConsole だけである。また、ほかのプロセスが AttachConsole であとから同じコンソールへ付くこともできる。
 * このため、起動の方法でコンソールが分かれることを前提にせず、イベントを送る直前に毎回確かめる。
 * GetConsoleProcessList は、配列が足りない場合に何も格納せずに必要な要素の数を返すため、広げて取り直す。
 * see: https://learn.microsoft.com/en-us/windows/console/generateconsolectrlevent
 * see: https://learn.microsoft.com/en-us/windows/console/getconsoleprocesslist
 * see: https://learn.microsoft.com/en-us/windows/console/attachconsole
 * see: https://learn.microsoft.com/en-us/windows/console/creation-of-a-console
 * see: https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags
 */
static std::string windows_console_foreign_processes(const std::vector<DWORD> &allowed_pids)
{
    std::vector<DWORD> list(64U, 0U);
    DWORD count = 0U;

    for (int attempt = 0; attempt < 4; attempt++)
    {
        count = GetConsoleProcessList(list.data(), static_cast<DWORD>(list.size()));
        if (count == 0U)
        {
            DWORD error = GetLastError();

            return std::string(kWindowsNotIsolatedTag) + " GetConsoleProcessList-failed error=" + std::to_string(error);
        }

        if (count <= list.size())
        {
            break;
        }

        list.assign(static_cast<size_t>(count) + 16U, 0U);
    }

    if (count > list.size())
    {
        return std::string(kWindowsNotIsolatedTag) + " GetConsoleProcessList-unstable count=" + std::to_string(count);
    }

    std::string foreign;

    for (DWORD i = 0U; i < count; i++)
    {
        bool allowed = false;

        for (const DWORD pid : allowed_pids)
        {
            allowed = allowed || (pid == list[i]);
        }

        if (!allowed)
        {
            foreign += " " + std::to_string(list[i]) + ":" + windows_process_image_name(list[i]);
        }
    }

    if (foreign.empty())
    {
        return std::string();
    }

    list.resize(count);

    return std::string(kWindowsNotIsolatedTag) + " attached=" + windows_join_pids(list) +
           " allowed=" + windows_join_pids(allowed_pids) + " foreign=" + foreign;
}

/**
 * 補助の親とその子孫の PID の一覧を返します。補助の親の PID に加え、子が準備の目印 (dir\ready) へ書いた PID と、
 * 孫が dir\grandchild.pid へ書いた PID を、書かれている場合に含めます (テストの補助。確認は含みません)。
 */
static std::vector<DWORD> windows_helper_tree_pids(const std::string &dir)
{
    std::vector<DWORD> pids = {GetCurrentProcessId()};
    const std::string files[] = {dir + "\\ready", dir + "\\grandchild.pid"};

    for (const std::string &file : files)
    {
        DWORD pid = static_cast<DWORD>(std::strtoul(windows_read_text_file(file).c_str(), nullptr, 10));

        if (pid != 0U)
        {
            pids.push_back(pid);
        }
    }

    return pids;
}

/**
 * 補助の親の役で、コンソール制御イベントを受けられるようにします。CREATE_NEW_PROCESS_GROUP で起動したプロセスは
 * CTRL+C を無視する状態で始まるため、CTRL_C_EVENT では無視を解除します (テストの補助。確認は含みません)。
 * see: https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags
 */
static void windows_enable_event(const DWORD ctrl_event)
{
    if (ctrl_event == CTRL_C_EVENT)
    {
        /* 解除できない場合は、イベントが届かずにテストが失敗して分かるため、戻り値は明示的に破棄する。 */
        (void)SetConsoleCtrlHandler(nullptr, FALSE);
    }
}

/**
 * 補助の親の役から、自分のコンソールへコンソール制御イベントを送ります。CTRL_C_EVENT はコンソールの全体へ、
 * CTRL_BREAK_EVENT は自分のプロセス グループへ送ります。送る直前に、コンソールに付いているプロセスが allowed_pids
 * (補助の親とその子孫) だけであることを確かめ、ほかのプロセスが付いている場合や送れない場合は、送らずに理由を書いて
 * 終了します (テストの補助。確認は含みません)。
 * see: https://learn.microsoft.com/en-us/windows/console/generateconsolectrlevent
 */
static void windows_send_event_to_self(const DWORD ctrl_event, const std::vector<DWORD> &allowed_pids)
{
    BOOL sent;
    const std::string foreign = windows_console_foreign_processes(allowed_pids);

    if (!foreign.empty())
    {
        std::fprintf(stderr, "%s event=%s\n", foreign.c_str(), windows_event_name(ctrl_event));
        std::fflush(stderr);
        ExitProcess(static_cast<UINT>(kWindowsRoleNoConsole));
    }

    if (ctrl_event == CTRL_C_EVENT)
    {
        sent = GenerateConsoleCtrlEvent(CTRL_C_EVENT, 0U);
    }
    else
    {
        sent = GenerateConsoleCtrlEvent(CTRL_BREAK_EVENT, GetCurrentProcessId());
    }

    if (!sent)
    {
        std::fprintf(stderr, "send-failed error=%lu\n", GetLastError());
        std::fflush(stderr);
        ExitProcess(static_cast<UINT>(kWindowsRoleNoConsole));
    }
}

/** 補助の役 probe で、コンソール制御イベントを受けたことを知らせるイベントです。 */
static HANDLE s_windows_probe_event = nullptr;

/** 補助の役 probe のコンソール制御ハンドラーです (テストの補助。確認は含みません)。 */
static BOOL WINAPI windows_probe_handler(DWORD ctrl_type)
{
    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT)
    {
        /* 知らせられない場合は、待機の期限切れで判定するため、戻り値は明示的に破棄する。 */
        (void)SetEvent(s_windows_probe_event);
        return TRUE;
    }

    return FALSE;
}

/**
 * 補助の役 probe: 自分のコンソールで CTRL_BREAK_EVENT と CTRL_C_EVENT を受けられることを確かめます。
 * 子を起動しないため、それぞれのイベントを送る直前に、コンソールに付いているのが自分だけであることを確かめます
 * (テストの補助。確認は含みません)。
 */
static int windows_role_probe(const std::vector<std::string> &)
{
    const std::vector<DWORD> allowed_pids = {GetCurrentProcessId()};

    s_windows_probe_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (s_windows_probe_event == nullptr || !SetConsoleCtrlHandler(windows_probe_handler, TRUE))
    {
        std::fprintf(stderr, "probe: コンソール制御ハンドラーを設置できません。\n");
        return kWindowsRoleNoConsole;
    }

    windows_enable_event(CTRL_C_EVENT);

    for (const DWORD ctrl_event : kWindowsConsoleEvents)
    {
        windows_send_event_to_self(ctrl_event, allowed_pids);

        if (WaitForSingleObject(s_windows_probe_event, 10000U) != WAIT_OBJECT_0)
        {
            std::fprintf(stderr, "probe: %s のコンソール制御イベントが届きません。\n", windows_event_name(ctrl_event));
            return kWindowsRoleNoConsole;
        }
    }

    return 0;
}

/** 補助の役 output: 標準出力へ 200000 byte、標準エラー出力へ "err-text" と 100000 byte を書きます (テストの補助。確認は含みません)。 */
static int windows_role_output(const std::vector<std::string> &)
{
    const std::vector<char> chunk(4096U, 'x');
    const HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    const HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    const char head[] = "err-text";
    DWORD written = 0U;

    for (size_t left = 200000U; left > 0U; left -= written)
    {
        DWORD size = static_cast<DWORD>((left < chunk.size()) ? left : chunk.size());
        if (!WriteFile(out, chunk.data(), size, &written, nullptr) || written == 0U)
        {
            return 6;
        }
    }

    if (!WriteFile(err, head, static_cast<DWORD>(sizeof(head) - 1U), &written, nullptr))
    {
        return 6;
    }

    for (size_t left = 100000U; left > 0U; left -= written)
    {
        DWORD size = static_cast<DWORD>((left < chunk.size()) ? left : chunk.size());
        if (!WriteFile(err, chunk.data(), size, &written, nullptr) || written == 0U)
        {
            return 6;
        }
    }

    return 0;
}

/** 補助の親の役 parent-timeout: 後始末をする子を、猶予時間を指定して期限切れにします (テストの補助。確認は含みません)。 */
static int windows_role_parent_timeout(const std::vector<std::string> &args)
{
    const std::string marker = args[0] + "\\cleaned";
    helper_argv child;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("child-break"), "0", "-", marker, "-"}, &child);
    cplat_process_options options = helper_managed_options(&child, 60000);
    ULONGLONG started = GetTickCount64();
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(5000), &exit_status, nullptr, nullptr);
    ULONGLONG elapsed = GetTickCount64() - started;
    std::fprintf(stderr, "returned rc=%d code=%d elapsed=%llu\n", result, exit_status.exit_code, elapsed);

    return 0;
}

/**
 * 自プロセスを、新しいコンソール (ウィンドウなし) と新しいプロセス グループで補助の役として起動し、終了を待ちます。
 * 標準出力と標準エラー出力は log_path のファイルへ書かせ、終了の後に読んで返します (テストの補助。確認は含みません)。
 *
 * CREATE_NO_WINDOW について、文書は「console handle is not set」とだけ記載し、新しいコンソールを作ることを定めていない
 * (文書の誤りとして報告された問題があり、実際の動作はウィンドウのない新しいコンソールを作るとされる)。
 * 文書が新しいコンソールを作ることを定める CREATE_NEW_CONSOLE は、CREATE_NEW_PROCESS_GROUP を無視すると記載されており、
 * 補助の親が自分のプロセス グループへ CTRL_BREAK_EVENT を送る前提が崩れるため使わない。
 * どちらの場合も、イベントを送る安全の条件は、補助の親が送る直前にコンソールに付いているプロセスを照合して確かめる
 * (windows_console_foreign_processes())。
 * see: https://learn.microsoft.com/en-us/windows/win32/procthread/process-creation-flags
 * see: https://learn.microsoft.com/en-us/windows/console/creation-of-a-console
 * see: https://github.com/MicrosoftDocs/Console-Docs/issues/119
 */
static windows_helper_result windows_run_helper_in_new_console(const std::vector<std::string> &args,
                                                               const std::string &log_path)
{
    windows_helper_result result;
    std::string command_line = "\"" + helper_self_path() + "\"";

    for (const std::string &arg : args)
    {
        command_line += " \"" + arg + "\"";
    }

    std::wstring wide_command = windows_widen(command_line);
    std::vector<wchar_t> command_buffer(wide_command.begin(), wide_command.end());
    SECURITY_ATTRIBUTES attributes = {};
    STARTUPINFOW startup = {};
    PROCESS_INFORMATION info = {};

    command_buffer.push_back(L'\0');
    attributes.nLength = static_cast<DWORD>(sizeof(attributes));
    attributes.bInheritHandle = TRUE;
    HANDLE log = CreateFileW(windows_widen(log_path).c_str(), GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &attributes, CREATE_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE)
    {
        return result;
    }

    startup.cb = static_cast<DWORD>(sizeof(startup));
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = nullptr;
    startup.hStdOutput = log;
    startup.hStdError = log;
    BOOL created = CreateProcessW(nullptr, command_buffer.data(), nullptr, nullptr, TRUE,
                                  CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP, nullptr, nullptr, &startup, &info);
    (void)CloseHandle(log); /* 子へ引き継いだ後は使わないため、戻り値は明示的に破棄する。 */

    if (!created)
    {
        return result;
    }

    result.launched = true;

    if (WaitForSingleObject(info.hProcess, kWindowsHelperWaitMs) != WAIT_OBJECT_0)
    {
        /* 終わらない補助のプロセスを止める後始末の経路のため、戻り値は明示的に破棄する。 */
        (void)TerminateProcess(info.hProcess, 1U);
        (void)WaitForSingleObject(info.hProcess, 10000U);
    }

    if (!GetExitCodeProcess(info.hProcess, &result.exit_code))
    {
        result.exit_code = static_cast<DWORD>(-1);
    }

    (void)CloseHandle(info.hThread);  /* 後始末の経路のため、戻り値は明示的に破棄する。 */
    (void)CloseHandle(info.hProcess); /* 後始末の経路のため、戻り値は明示的に破棄する。 */
    result.output = windows_read_text_file(log_path);

    return result;
}

/** 新しいコンソールで、補助のプロセスへコンソール制御イベントを届けられるかを確かめます。届けられない場合は理由を返します (テストの補助。確認は含みません)。 */
static std::string windows_console_unavailable_reason()
{
    static bool probed = false;
    static std::string reason;

    if (probed)
    {
        return reason;
    }

    probed = true;
    std::string dir = windows_make_temp_dir();
    if (dir.empty())
    {
        reason = "一時ディレクトリを作れないため、コンソール制御イベントの確認を省略します。";
        return reason;
    }

    windows_helper_result probe = windows_run_helper_in_new_console({helper_role_arg("probe")}, dir + "\\probe.log");
    if (!probe.launched)
    {
        reason = "新しいコンソールで補助のプロセスを起動できないため、コンソール制御イベントの確認を省略します。";
    }
    else if (probe.exit_code != 0U && probe.output.find(kWindowsNotIsolatedTag) != std::string::npos)
    {
        reason = "補助のプロセスのコンソールに、補助のプロセス以外のプロセスが付いているため、"
                 "コンソール制御イベントを送らずに確認を省略します。(" +
                 probe.output + ")";
    }
    else if (probe.exit_code != 0U)
    {
        reason = "補助のプロセスへコンソール制御イベントを届けられないため、確認を省略します。(" + probe.output + ")";
    }

    windows_remove_temp_dir(dir);

    return reason;
}

/** 補助の親の役を、イベントと一時ディレクトリを指定して新しいコンソールで実行し、孫の後始末を確かめます (テストの補助。確認は含みません)。 */
static windows_helper_result windows_run_console_scenario(const char *role, const DWORD ctrl_event,
                                                          const std::string &dir)
{
    const std::string pid_file = dir + "\\grandchild.pid";

    /* 前の実行の目印を消す。ない場合も続けるため、戻り値は明示的に破棄する。 */
    (void)DeleteFileW(windows_widen(dir + "\\ready").c_str());
    (void)DeleteFileW(windows_widen(pid_file).c_str());
    (void)DeleteFileW(windows_widen(dir + "\\release").c_str());

    windows_helper_result result =
        windows_run_helper_in_new_console({helper_role_arg(role), windows_event_name(ctrl_event), dir},
                                          dir + "\\" + role + "-" + windows_event_name(ctrl_event) + ".log");
    result.grandchild_pid = static_cast<DWORD>(std::strtoul(windows_read_text_file(pid_file).c_str(), nullptr, 10));
    result.grandchild_gone = (result.grandchild_pid != 0U) && windows_wait_process_gone(result.grandchild_pid);

    return result;
}

// 子孫の管理を有効にした同期の実行で、期限切れの後に孫プロセスが残らないことの確認
TEST(processTest, ManagedRunSyncLeavesNoGrandchildAfterTimeout)
{
    // Arrange
    std::string dir = windows_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "\\grandchild.pid";
    helper_argv child;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("child-break"), "0", pid_file, "-", "-"}, &child);
    // [状態] - 孫を起動する子を、子孫の管理を有効にし、猶予時間 0 で用意する。
    cplat_process_options options = helper_managed_options(&child, 0);

    // Pre-Assert

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(5000), &exit_status, nullptr,
                                        nullptr); // [手順] - 期限 5000 ms で cplat_process_run_sync() を呼び出す。
    DWORD grandchild = windows_wait_pid_file(pid_file);
    bool gone = (grandchild != 0U) && windows_wait_process_gone(grandchild);

    // Assert
    // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_正常系] - exit_status が「値なし」であること。
    // [確認_正常系] - grandchild が 0 以外であること。(孫プロセスの PID を取得できたことの確認)
    EXPECT_NE(0U, grandchild);
    // [確認_正常系] - gone が true であること。(孫プロセスがジョブごと強制終了されて残らないことの確認)
    EXPECT_TRUE(gone);

    // Cleanup
    windows_remove_temp_dir(dir);
}

// 子孫の管理を伴う実行の待ちで、タイマーを作れない場合に、OS のエラーに対応する結果コードを返し、子を残さないことの確認
TEST(processTest, ManagedRunSyncReportsTimerCreationFailure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::string dir = windows_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "\\grandchild.pid";
    helper_argv child;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("child-break"), "0", pid_file, "-", "-"}, &child);
    // [状態] - 孫を起動する子を、子孫の管理を有効にし、猶予時間 0 で用意する。
    cplat_process_options options = helper_managed_options(&child, 0);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CreateWaitableTimerExW() が 2 回呼び出されること。(子の待機と、強制終了の後の回収で 1 回ずつであることの確認)
    // [Pre-Assert手順] - CreateWaitableTimerExW() から、1 回目は孫の起動を待った後に、毎回 ERROR_NOT_ENOUGH_MEMORY を設定して NULL を返す。
    EXPECT_CALL(mock_windows, CreateWaitableTimerExW(_, _, _, _, _, _, _))
        .Times(2)
        .WillOnce(
            [&pid_file]() -> HANDLE
            {
                (void)windows_wait_pid_file(pid_file);
                SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                return nullptr;
            })
        .WillOnce(
            []() -> HANDLE
            {
                SetLastError(ERROR_NOT_ENOUGH_MEMORY);
                return nullptr;
            });

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(20000), &exit_status, nullptr,
                                        nullptr); // [手順] - 期限 20000 ms で cplat_process_run_sync() を呼び出す。
    DWORD grandchild = windows_wait_pid_file(pid_file);
    bool gone = (grandchild != 0U) && windows_wait_process_gone(grandchild);

    // Assert
    // [確認_異常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_正常系] - grandchild が 0 以外であること。(孫プロセスの PID を取得できたことの確認)
    EXPECT_NE(0U, grandchild);
    // [確認_正常系] - gone が true であること。(孫プロセスがジョブごと強制終了されて残らないことの確認)
    EXPECT_TRUE(gone);

    // Cleanup
    windows_remove_temp_dir(dir);
}

// 終了の依頼を無視する子が、猶予の後に強制終了されることの確認
TEST(processTest, ManagedRunSyncKillsChildIgnoringTerminationRequestAfterGrace)
{
    // Arrange
    std::string dir = windows_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "\\child.pid";
    helper_argv child;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("child-ignore"), "60000", "5", pid_file}, &child);
    // [状態] - コンソール制御イベントを無視し、自分の PID を書く子を、猶予時間 1000 ms で用意する。
    cplat_process_options options = helper_managed_options(&child, 1000);

    // Pre-Assert

    // Act
    ULONGLONG started = GetTickCount64();
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(5000), &exit_status, nullptr,
                                        nullptr); // [手順] - 期限 5000 ms で cplat_process_run_sync() を呼び出す。
    ULONGLONG elapsed_ms = GetTickCount64() - started;
    DWORD child_pid = windows_wait_pid_file(pid_file);
    bool gone = (child_pid != 0U) && windows_wait_process_gone(child_pid);

    // Assert
    // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    // [確認_正常系] - elapsed_ms が 5950 以上であること。(期限と猶予時間を待ってから強制終了することの確認)
    EXPECT_GE(elapsed_ms, 5950ULL);
    EXPECT_NE(0U, child_pid); // [確認_正常系] - child_pid が 0 以外であること。(子の PID を取得できたことの確認)
    // [確認_正常系] - gone が true であること。(子が猶予の後に強制終了されて残らないことの確認)
    EXPECT_TRUE(gone);

    // Cleanup
    windows_remove_temp_dir(dir);
}

// 子孫の管理を有効にしたプロセスへの cplat_process_terminate() で、孫プロセスも終了することの確認
TEST(processTest, ManagedTerminateKillsGrandchild)
{
    // Arrange
    std::string dir = windows_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = dir + "\\grandchild.pid";
    helper_argv child;
    cplat_process *process = nullptr;

    helper_build_argv({helper_self_path(), helper_role_arg("child-break"), "0", pid_file, "-", "-"}, &child);
    cplat_process_options options = helper_managed_options(&child, 0);
    // [状態] - 子孫の管理を有効にして、孫を起動する子を起動する。
    int start_result = cplat_process_start(&options, &process, nullptr, nullptr);
    ASSERT_EQ(CPLAT_OK, start_result); // [状態確認] - cplat_process_start() の戻り値が CPLAT_OK であること。
    DWORD grandchild = windows_wait_pid_file(pid_file);
    ASSERT_NE(0U, grandchild); // [状態確認] - 孫プロセスの PID を取得できること。

    // Pre-Assert

    // Act
    int terminate_result = cplat_process_terminate(process); // [手順] - cplat_process_terminate() を呼び出す。
    int wait_result = cplat_process_wait(
        process, cplat_test_timespan_from_milliseconds(10000)); // [手順] - 直接の子の終了を、期限 10000 ms で待機する。
    bool gone = windows_wait_process_gone(grandchild);

    // Assert
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, wait_result);      // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_TRUE(gone);                     // [確認_正常系] - gone が true であること。(孫プロセスが残らないことの確認)

    // Cleanup
    cplat_process_dispose(process);
    windows_remove_temp_dir(dir);
}

// cplat_process_run_shell_sync() で、パイプを含むコマンド文字列が実行できることの確認
TEST(processTest, RunShellSyncRunsPipeline)
{
    // Arrange
    std::string output;
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = append_windows_output;
    options.output_context = &output; // [状態] - 標準出力を取り込む。

    // Pre-Assert

    // Act
    int result = cplat_process_run_shell_sync(
        "(echo abc& echo def)| findstr def & exit /b 6", &options, cplat_test_timespan_from_milliseconds(20000),
        &exit_status, nullptr,
        nullptr); // [手順] - パイプを含むコマンド文字列を指定して cplat_process_run_shell_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(6)); // [確認_正常系] - exit_status が終了コード 6 の通常の終了であること。
    // [確認_正常系] - "def" を探した output.find() の戻り値が std::string::npos 以外であること。
    EXPECT_NE(std::string::npos, output.find("def"));
    // [確認_正常系] - "abc" を探した output.find() の戻り値が std::string::npos であること。(パイプの右側が左側の出力を絞り込んだことの確認)
    EXPECT_EQ(std::string::npos, output.find("abc"));
}

// cplat_process_run_shell_sync() の期限切れで、パイプの両側のプロセスが残らないことの確認
TEST(processTest, RunShellSyncTimeoutLeavesNoPipelineProcess)
{
    // Arrange
    std::string dir = windows_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string left_file = dir + "\\left.pid";
    std::string right_file = dir + "\\right.pid";
    std::string self = "\"" + helper_self_path() + "\" " + helper_role_arg("pid-sleep");
    // [状態] - パイプの両側で、自分の PID を書いて 30 秒待つコマンド文字列を用意する。
    std::string command = self + " \"" + left_file + "\" | " + self + " \"" + right_file + "\"";
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    // Pre-Assert

    // Act
    int result = cplat_process_run_shell_sync(
        command.c_str(), nullptr, cplat_test_timespan_from_milliseconds(5000), &exit_status, nullptr,
        nullptr); // [手順] - 期限 5000 ms で cplat_process_run_shell_sync() を呼び出す。
    DWORD left = windows_wait_pid_file(left_file);
    DWORD right = windows_wait_pid_file(right_file);
    bool left_gone = (left != 0U) && windows_wait_process_gone(left);
    bool right_gone = (right != 0U) && windows_wait_process_gone(right);

    // Assert
    // [確認_正常系] - cplat_process_run_shell_sync() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, result);
    EXPECT_NE(0U, left);     // [確認_正常系] - left が 0 以外であること。(パイプの左側の PID を取得できたことの確認)
    EXPECT_NE(0U, right);    // [確認_正常系] - right が 0 以外であること。(パイプの右側の PID を取得できたことの確認)
    EXPECT_TRUE(left_gone);  // [確認_正常系] - left_gone が true であること。(パイプの左側が残らないことの確認)
    EXPECT_TRUE(right_gone); // [確認_正常系] - right_gone が true であること。(パイプの右側が残らないことの確認)

    // Cleanup
    windows_remove_temp_dir(dir);
}

// 出力の取り込みで、標準出力と標準エラー出力がそれぞれの出力元でコールバックへ届き、64 KiB を超えても止まらないことの確認
TEST(processTest, OutputCallbackReceivesStdoutAndStderrWithoutStalling)
{
    // Arrange
    windows_output_record record;
    helper_argv child;
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("output")}, &child);
    options.argv = child.pointers.data();
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
    options.output_fn = record_windows_output;
    options.output_context = &record; // [状態] - 子孫の管理を有効にせず、標準出力と標準エラー出力の両方を取り込む。

    // Pre-Assert

    // Act
    int result = cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(20000), &exit_status, nullptr,
                                        nullptr); // [手順] - cplat_process_run_sync() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(0)); // [確認_正常系] - exit_status が終了コード 0 の通常の終了であること。
    EXPECT_EQ(200000U, record.out.size());   // [確認_正常系] - record.out.size() の戻り値が 200000 であること。
    EXPECT_EQ(100008U, record.err.size());   // [確認_正常系] - record.err.size() の戻り値が 100008 であること。
    // [確認_正常系] - record.err.substr() の戻り値が "err-text" であること。
    EXPECT_EQ("err-text", record.err.substr(0U, 8U));
}

// 猶予時間が 0 より大きい場合に、終了の依頼 (CTRL_BREAK_EVENT) を受けた子が後始末をしてから終了することの確認
TEST(processTest, ManagedRunSyncRequestsTerminationAndLetsChildCleanUp)
{
    // Arrange
    std::string reason = windows_console_unavailable_reason();
    if (!reason.empty())
    {
        GTEST_SKIP() << reason;
    }

    std::string dir = windows_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。

    // Pre-Assert

    // Act
    // [手順] - 新しいコンソールの補助の親で、後始末をする子を、猶予時間 60000 ms、期限 5000 ms で cplat_process_run_sync() により実行する。
    windows_helper_result helper =
        windows_run_helper_in_new_console({helper_role_arg("parent-timeout"), dir}, dir + "\\parent-timeout.log");
    std::string marker = windows_read_text_file(dir + "\\cleaned");
    std::string expected =
        "returned rc=" + std::to_string(CPLAT_ERR_TIMEOUT) + " code=" + std::to_string(EXIT_FAILURE) + " elapsed=";
    size_t pos = helper.output.find(expected);
    unsigned long long elapsed_ms =
        (pos != std::string::npos) ? std::strtoull(helper.output.c_str() + pos + expected.size(), nullptr, 10) : 0ULL;

    // Assert
    EXPECT_TRUE(helper.launched);                     // [確認_正常系] - helper.launched が true であること。
    EXPECT_EQ(0U, helper.exit_code) << helper.output; // [確認_正常系] - helper.exit_code が 0 であること。
    // [確認_正常系] - expected を探した helper.output.find() の戻り値が std::string::npos 以外であること。(cplat_process_run_sync() が CPLAT_ERR_TIMEOUT を返し、終了コードが EXIT_FAILURE のままであることの確認)
    EXPECT_NE(std::string::npos, pos) << helper.output;
    // [確認_正常系] - marker が "cleaned\n" であること。(終了の依頼が子へ届き、子が後始末をしたことの確認)
    EXPECT_EQ("cleaned\n", marker);
    // [確認_正常系] - elapsed_ms が 30000 より小さいこと。(子が終了した時点で猶予を待たずに進むことの確認)
    EXPECT_LT(elapsed_ms, 30000ULL);

    // Cleanup
    windows_remove_temp_dir(dir);
}
#endif /* PLATFORM_WINDOWS */

/* ============================================================================
 *  両 OS 共通の補助の役と、終了要求の中継の 4 シナリオのテスト
 * ============================================================================
 */

/** 補助のプロセス (親の役) の実行結果です (テストの補助。確認は含みません)。 */
struct helper_scenario_result
{
    std::string output;
    int exit_code = 0;
    int signal_number = 0;
    uint32_t grandchild_pid = 0U;
    bool launched = false;
    bool exited = false;
    bool signaled = false;
    bool not_isolated = false;
    bool grandchild_gone = false;
    unsigned char pad[7] = {}; /**< 8 byte 境界に揃える明示パディングです (-Wpadded 対策)。 */
};

/** ディレクトリとファイル名を結合します (テストの補助。確認は含みません)。 */
static std::string helper_path_join(const std::string &dir, const char *name)
{
#if defined(PLATFORM_WINDOWS)
    return dir + "\\" + name;
#else
    return dir + "/" + name;
#endif
}

/** 現在のプロセスの PID を返します (テストの補助。確認は含みません)。 */
static uint32_t helper_current_pid()
{
    return cplat_process_get_pid();
}

/** 終了要求コールバックが呼ばれたことを示す印です (テストの補助)。 */
static std::atomic<bool> s_helper_request_callback_called{false};

/** 終了要求コールバックで、呼ばれたことを標準エラー出力へ書き、印を立てます (テストの補助。確認は含みません)。 */
static void helper_print_request_callback(const cplat_shutdown_event *, void *)
{
    std::fprintf(stderr, "request-callback\n");
    std::fflush(stderr);
    s_helper_request_callback_called.store(true);
}

/**
 * 終了要求コールバックが呼ばれるまで、最大 10 秒待ちます (テストの補助。確認は含みません)。
 * Linux ではコールバックが専用スレッドで呼ばれるため、同期の実行が戻った時点で完了しているとは限りません。
 */
static void helper_wait_request_callback()
{
    for (int i = 0; i < 1000 && !s_helper_request_callback_called.load(); ++i)
    {
        helper_sleep_ms(10U);
    }
}

/** 終了コールバックで、呼ばれたことを標準エラー出力へ書きます (テストの補助。確認は含みません)。 */
static void helper_print_final_callback(const cplat_shutdown_event *event, void *)
{
    std::fprintf(stderr, "final-callback code=%d\n", event->code);
    std::fflush(stderr);
}

/** 補助の親の役で、終了要求を受けられるようにします (テストの補助。確認は含みません)。 */
static void helper_enable_termination_request(const std::string &event_name)
{
#if defined(PLATFORM_WINDOWS)
    windows_enable_event(windows_parse_event(event_name));
#else
    (void)event_name;
#endif
}

/**
 * 補助の親の役から、自プロセスへ終了要求を送ります (テストの補助。確認は含みません)。
 * OS ごとに分ける 1 点目: Linux は kill(getpid(), SIGTERM)、Windows は GenerateConsoleCtrlEvent()。
 */
static void helper_send_termination_request_to_self(const std::string &event_name, const std::string &dir)
{
#if defined(PLATFORM_WINDOWS)
    windows_send_event_to_self(windows_parse_event(event_name), windows_helper_tree_pids(dir));
#else
    (void)event_name;
    (void)dir;
    (void)kill(getpid(), SIGTERM);
#endif
}

/** 子の準備の目印 (dir/ready) を待ってから、自プロセスへ終了要求を送るスレッドを起動します (テストの補助。確認は含みません)。 */
static std::thread helper_send_termination_request_when_ready(const std::string &event_name, const std::string &dir)
{
    return std::thread(
        [event_name, dir]()
        {
            if (helper_wait_text_line(helper_path_join(dir, "ready")).empty())
            {
                std::fprintf(stderr, "ready-timeout\n");
                std::fflush(stderr);
            }

            helper_send_termination_request_to_self(event_name, dir);
        });
}

/** 補助の役 child-break が、後始末を終えてよいことを知らせる目印を待つ上限 [ms] です。 */
static const int kHelperReleaseLimitMs = 30000;

#if defined(PLATFORM_WINDOWS)
/** 補助の役 child-break で、終了の依頼を受けてから後始末を始めるまでの時間 [ms] です。 */
static DWORD s_helper_child_break_delay_ms = 0U;

/** 補助の役 child-break で、後始末を終えてよいことを親が知らせる目印のパスです。空の場合は待ちません。 */
static std::string s_helper_child_break_release;

/** 補助の役 child-break で、終了の依頼を受けたときに書く後始末の目印のパスです。空の場合は書きません。 */
static std::string s_helper_child_break_marker;

/** 補助の役 child-break のコンソール制御ハンドラーです。CTRL_BREAK_EVENT で後始末をして終了コード 3 で終了し、ほかは無視します (テストの補助。確認は含みません)。 */
static BOOL WINAPI helper_child_break_handler(DWORD ctrl_type)
{
    if (ctrl_type != CTRL_BREAK_EVENT)
    {
        return TRUE;
    }

    Sleep(s_helper_child_break_delay_ms);

    if (!s_helper_child_break_release.empty())
    {
        /* 目印がない場合も、上限まで待った後に終了するため、戻り値は明示的に破棄する。 */
        (void)helper_wait_text_line(s_helper_child_break_release, kHelperReleaseLimitMs);
    }

    if (!s_helper_child_break_marker.empty())
    {
        /* 書けない場合は、目印がないことでテストが失敗して分かるため、戻り値は明示的に破棄する。 */
        (void)helper_write_text_file(s_helper_child_break_marker, "cleaned\n");
    }

    ExitProcess(3U);
}

/** 補助の役 child-ignore のコンソール制御ハンドラーです。すべてのイベントを無視します (テストの補助。確認は含みません)。 */
static BOOL WINAPI helper_child_ignore_handler(DWORD)
{
    return TRUE;
}
#else
/** 補助の役 child-break で、SIGTERM を受けたことを表す印です。 */
static volatile sig_atomic_t s_linux_child_break_received = 0;

/** 補助の役 child-break のシグナル ハンドラーです (テストの補助。確認は含みません)。 */
static void linux_child_break_handler(int)
{
    s_linux_child_break_received = 1;
}
#endif

/**
 * 共通の補助の役 child-break: 引数は <遅延 [ms]> <孫の PID のファイル|-> <後始末の目印|-> <準備の目印|-> [後始末を終えてよい目印]。
 * 孫を起動して PID が書かれるのを待ち、準備の目印へ自分の PID を書いて終了要求を待ちます。
 * 5 番目の引数がある場合は、終了要求を受けた後、そのファイルが書かれるまで後始末を続けます (テストの補助。確認は含みません)。
 */
static int role_child_break(const std::vector<std::string> &args)
{
    const unsigned int delay_ms = static_cast<unsigned int>(std::strtoul(args[0].c_str(), nullptr, 10));
    const std::string marker_path = (args[2] != "-") ? args[2] : std::string();
    const std::string release_path = (args.size() > 4U) ? args[4] : std::string();

#if defined(PLATFORM_WINDOWS)
    s_helper_child_break_delay_ms = static_cast<DWORD>(delay_ms);
    s_helper_child_break_marker = marker_path;
    s_helper_child_break_release = release_path;

    if (!SetConsoleCtrlHandler(helper_child_break_handler, TRUE))
    {
        return 6;
    }
#else
    s_linux_child_break_received = 0;

    if (signal(SIGTERM, linux_child_break_handler) == SIG_ERR)
    {
        return 6;
    }
#endif

    if (args[1] != "-")
    {
        helper_argv grandchild;
        cplat_process_options options = {};
        cplat_process *process = nullptr;

        helper_build_argv({helper_self_path(), helper_role_arg("pid-sleep"), args[1]}, &grandchild);
        options.argv = grandchild.pointers.data();

        if (cplat_process_start(&options, &process, nullptr, nullptr) != CPLAT_OK)
        {
            return 7;
        }

        cplat_process_dispose(process);

        if (helper_wait_text_line(args[1]).empty())
        {
            return 8;
        }
    }

    if (args[3] != "-")
    {
        /*
         * 補助の親が、準備完了の待ち合わせとプロセス一覧の照合に使えるよう、自分の PID を書く。
         * 書けない場合は、親が準備の目印を待ち切れずにテストが失敗して分かるため、戻り値は明示的に破棄する。
         */
        (void)helper_write_text_file(args[3], std::to_string(helper_current_pid()) + "\n");
    }

#if defined(PLATFORM_WINDOWS)
    Sleep(30000U);
#else
    for (int i = 0; i < 3000 && s_linux_child_break_received == 0; ++i)
    {
        helper_sleep_ms(10U);
    }

    if (s_linux_child_break_received != 0)
    {
        if (delay_ms > 0U)
        {
            helper_sleep_ms(delay_ms);
        }

        if (!release_path.empty())
        {
            /* 目印がない場合も、上限まで待った後に終了するため、戻り値は明示的に破棄する。 */
            (void)helper_wait_text_line(release_path, kHelperReleaseLimitMs);
        }

        if (!marker_path.empty())
        {
            /* 書けない場合は、目印がないことでテストが失敗して分かるため、戻り値は明示的に破棄する。 */
            (void)helper_write_text_file(marker_path, "cleaned\n");
        }

        return 3;
    }
#endif

    return 5;
}

/** 共通の補助の役 child-ignore: 引数は <待つ時間 [ms]> <終了コード> <準備の目印|->。終了要求を無視して待ちます (テストの補助。確認は含みません)。 */
static int role_child_ignore(const std::vector<std::string> &args)
{
#if defined(PLATFORM_WINDOWS)
    if (!SetConsoleCtrlHandler(helper_child_ignore_handler, TRUE))
    {
        return 6;
    }
#else
    if (signal(SIGTERM, SIG_IGN) == SIG_ERR)
    {
        return 6;
    }
#endif

    if (args[2] != "-")
    {
        /*
         * 補助の親が、準備完了の待ち合わせとプロセス一覧の照合に使えるよう、自分の PID を書く。
         * 書けない場合は、親が準備の目印を待ち切れずにテストが失敗して分かるため、戻り値は明示的に破棄する。
         */
        (void)helper_write_text_file(args[2], std::to_string(helper_current_pid()) + "\n");
    }

    helper_sleep_ms(static_cast<unsigned int>(std::strtoul(args[0].c_str(), nullptr, 10)));

    return std::atoi(args[1].c_str());
}

/** 共通の補助の役 pid-sleep: 引数は <PID のファイル>。自分の PID を書いて 30 秒待ちます (テストの補助。確認は含みません)。 */
static int role_pid_sleep(const std::vector<std::string> &args)
{
    /* 書けない場合は、PID を読めないことでテストが失敗して分かるため、戻り値は明示的に破棄する。 */
    (void)helper_write_text_file(args[0], std::to_string(helper_current_pid()) + "\n");
    helper_sleep_ms(30000U);

    return 0;
}

/** 共通の補助の役 priority: 自プロセスの優先度を終了コードで返します。取得できない場合は 255 を返します (テストの補助。確認は含みません)。 */
static int role_priority(const std::vector<std::string> &)
{
    int priority = 0;

    return (cplat_process_get_priority(&priority, nullptr) == CPLAT_OK) ? priority : 255;
}

/** 共通の補助の親の役 parent-relay: 終了要求コールバックを登録し、中継の対象の待機中に終了要求を受けます (テストの補助。確認は含みません)。 */
static int role_parent_relay(const std::vector<std::string> &args)
{
    const std::string &event_name = args[0];
    const std::string &dir = args[1];
    const std::string ready = helper_path_join(dir, "ready");
    helper_argv child;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    s_helper_request_callback_called.store(false);
    helper_build_argv({helper_self_path(), helper_role_arg("child-break"), "0", "-", "-", ready}, &child);
    cplat_process_options options = helper_managed_options(&child, 10000);
    helper_enable_termination_request(event_name);
    (void)cplat_shutdown_request_register(
        helper_print_request_callback,
        nullptr); /* 失敗した場合は、出力に request-callback がないことで分かるため、戻り値は明示的に破棄する。 */
    std::thread sender = helper_send_termination_request_when_ready(event_name, dir);
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(30000), &exit_status, nullptr, nullptr);
    sender.join();
    helper_wait_request_callback();
    std::fprintf(stderr, "returned rc=%d code=%d\n", result, exit_status.exit_code);
    std::fflush(stderr);

    return 0;
}

/** 共通の補助の親の役 parent-plain: 終了要求コールバックを登録し、中継の対象でない待機中に終了要求を受けます (テストの補助。確認は含みません)。 */
static int role_parent_plain(const std::vector<std::string> &args)
{
    const std::string &event_name = args[0];
    const std::string &dir = args[1];
    const std::string ready = helper_path_join(dir, "ready");
    helper_argv child;
    cplat_process_options options = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    s_helper_request_callback_called.store(false);
    helper_build_argv({helper_self_path(), helper_role_arg("child-ignore"), "2000", "4", ready}, &child);
    options.argv = child.pointers.data();
    helper_enable_termination_request(event_name);
    (void)cplat_shutdown_request_register(
        helper_print_request_callback,
        nullptr); /* 失敗した場合は、出力に request-callback がないことで分かるため、戻り値は明示的に破棄する。 */
    std::thread sender = helper_send_termination_request_when_ready(event_name, dir);
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(30000), &exit_status, nullptr, nullptr);
    sender.join();
    helper_wait_request_callback();
    std::fprintf(stderr, "returned rc=%d code=%d\n", result, exit_status.exit_code);
    std::fflush(stderr);

    return 0;
}

/** 共通の補助の親の役 parent-deferred: 終了コールバックだけを登録し、孫を起動する子の中継の対象の待機中に終了要求を受けます (テストの補助。確認は含みません)。 */
static int role_parent_deferred(const std::vector<std::string> &args)
{
    const std::string &event_name = args[0];
    const std::string &dir = args[1];
    const std::string ready = helper_path_join(dir, "ready");
    const std::string pid_file = helper_path_join(dir, "grandchild.pid");
    helper_argv child;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("child-break"), "1000", pid_file, "-", ready}, &child);
    cplat_process_options options = helper_managed_options(&child, 10000);
    helper_enable_termination_request(event_name);
    (void)cplat_shutdown_register(
        helper_print_final_callback,
        nullptr); /* 失敗した場合は、出力に final-callback がないことで分かるため、戻り値は明示的に破棄する。 */
    std::thread sender = helper_send_termination_request_when_ready(event_name, dir);
    sender.detach();
    int result =
        cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(30000), &exit_status, nullptr, nullptr);
    std::fprintf(stderr, "returned rc=%d code=%d\n", result, exit_status.exit_code);
    std::fflush(stderr);

    return 0;
}

/** 共通の補助の親の役 parent-canceled: 終了の保留の間に、中継の対象の実行と中継の対象でない実行を呼びます (テストの補助。確認は含みません)。 */
static int role_parent_canceled(const std::vector<std::string> &args)
{
    const std::string &event_name = args[0];
    const std::string &dir = args[1];
    const std::string ready = helper_path_join(dir, "ready");
    const std::string release = helper_path_join(dir, "release");
    const std::string self = helper_self_path();

    helper_enable_termination_request(event_name);
    std::thread waiter(
        [self, ready, release]()
        {
            helper_argv child;
            cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

            helper_build_argv({self, helper_role_arg("child-break"), "0", "-", "-", ready, release}, &child);
            cplat_process_options options = helper_managed_options(&child, 60000);
            (void)cplat_process_run_sync(
                &options, cplat_test_timespan_from_milliseconds(30000), &exit_status, nullptr,
                nullptr); /* この実行は戻らないことを出力で確かめるため、戻り値は明示的に破棄する。 */
            std::fprintf(stderr, "waiter-returned\n");
            std::fflush(stderr);
        });
    if (helper_wait_text_line(ready).empty())
    {
        std::fprintf(stderr, "ready-timeout\n");
        std::fflush(stderr);
    }

    helper_send_termination_request_to_self(event_name, dir);

    helper_argv exit_argv;
    cplat_process_options managed = {};
    cplat_process_options plain = {};
    cplat_process_exit_status managed_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status plain_status = cplat_test_process_exit_status_unset();

    helper_build_argv({self, helper_role_arg("exit"), "0"}, &exit_argv);
    managed.argv = exit_argv.pointers.data();
    managed.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;
    plain.argv = exit_argv.pointers.data();
    cplat_process_start_stage canceled_stage = CPLAT_PROCESS_START_STAGE_NONE;
    int canceled = CPLAT_OK;

    /* 終了の保留は別のスレッドで始まるため、始まるまでは子が起動する。CPLAT_ERR_CANCELED が返るまで繰り返す。 */
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    do
    {
        canceled = cplat_process_run_sync(&managed, cplat_test_timespan_from_milliseconds(10000), &managed_status,
                                          &canceled_stage, nullptr);
    } while (canceled != CPLAT_ERR_CANCELED && std::chrono::steady_clock::now() < limit);
    int plain_result =
        cplat_process_run_sync(&plain, cplat_test_timespan_from_milliseconds(10000), &plain_status, nullptr, nullptr);
    std::fprintf(stderr, "canceled=%d stage=%d code=%d plain rc=%d code=%d\n", canceled,
                 static_cast<int>(canceled_stage), managed_status.exit_code, plain_result, plain_status.exit_code);
    std::fflush(stderr);
    /* 書けない場合も、子は上限まで待った後に終了するため、戻り値は明示的に破棄する。 */
    (void)helper_write_text_file(release, "release\n");
    waiter.join();

    return 0;
}

/** 補助の役を実行し、終了コードを返します (テストの補助。確認は含みません)。 */
static int run_helper_role(const std::string &role, const std::vector<std::string> &args)
{
    static const struct
    {
        const char *name;
        size_t arg_count;
        int (*run)(const std::vector<std::string> &);
    } roles[] = {
#if defined(PLATFORM_WINDOWS)
        {"probe", 0U, windows_role_probe},
        {"output", 0U, windows_role_output},
        {"parent-timeout", 1U, windows_role_parent_timeout},
#endif
        {"child-break", 4U, role_child_break},
        {"child-ignore", 3U, role_child_ignore},
        {"pid-sleep", 1U, role_pid_sleep},
        {"priority", 0U, role_priority},
        {"parent-relay", 2U, role_parent_relay},
        {"parent-plain", 2U, role_parent_plain},
        {"parent-deferred", 2U, role_parent_deferred},
        {"parent-canceled", 2U, role_parent_canceled},
    };

    if (role == "exit" && args.size() >= 1U)
    {
        return std::atoi(args[0].c_str());
    }

#if defined(PLATFORM_WINDOWS)
    if (role == "exit-process" && args.size() >= 1U)
    {
        ExitProcess(static_cast<UINT>(std::strtoul(args[0].c_str(), nullptr, 0)));
    }
#endif

    for (const auto &entry : roles)
    {
        if (role == entry.name && args.size() >= entry.arg_count)
        {
            return entry.run(args);
        }
    }

    std::fprintf(stderr, "unknown role %s\n", role.c_str());

    return 2;
}

/** 自プロセスのコマンド ライン引数を読み込みます (テストの補助。確認は含みません)。 */
static std::vector<std::string> read_self_command_line()
{
    std::vector<std::string> result;

#if defined(PLATFORM_WINDOWS)
    result.assign(__argv, __argv + __argc);
#else
    /*
     * Linux では、main() より前の静的初期化の段階で /proc/self/cmdline (NUL 区切りの引数の並び) を読む。
     * see: https://man7.org/linux/man-pages/man5/proc_pid_cmdline.5.html
     */
    const int fd = open("/proc/self/cmdline", O_RDONLY);
    if (fd < 0)
    {
        return result;
    }

    std::string raw;
    char buffer[4096];
    for (;;)
    {
        const ssize_t n = read(fd, buffer, sizeof(buffer));
        if (n < 0 && errno == EINTR)
        {
            continue;
        }
        if (n <= 0)
        {
            break;
        }
        raw.append(buffer, static_cast<size_t>(n));
    }
    (void)close(fd);

    size_t start = 0U;
    while (start < raw.size())
    {
        const size_t nul = raw.find('\0', start);
        if (nul == std::string::npos)
        {
            result.push_back(raw.substr(start));
            break;
        }
        result.push_back(raw.substr(start, nul - start));
        start = nul + 1U;
    }
#endif

    return result;
}

/**
 * コマンド ラインの第 1 引数で補助の役を指定された場合に、その役を実行してプロセスを終了します。
 * 指定がない場合は 0 を返し、テストをそのまま実行させます (テストの補助。確認は含みません)。
 */
static int dispatch_helper_role()
{
    const std::vector<std::string> cmdline = read_self_command_line();
    if (cmdline.size() < 2U || std::strncmp(cmdline[1].c_str(), kHelperRolePrefix, sizeof(kHelperRolePrefix) - 1U) != 0)
    {
        return 0;
    }

    const std::string role(cmdline[1].c_str() + (sizeof(kHelperRolePrefix) - 1U));
    const std::vector<std::string> args(cmdline.begin() + 2, cmdline.end());
    const int code = run_helper_role(role, args);

    std::fflush(nullptr);
    std::exit(code);
}

/** 補助の役の振り分けを、main() より前の静的な初期化で行います。 */
static const int s_helper_role_dispatched = dispatch_helper_role();

/** 補助のシナリオで使う一時ディレクトリを作ります (テストの補助。確認は含みません)。 */
static std::string helper_make_temp_dir()
{
#if defined(PLATFORM_WINDOWS)
    return windows_make_temp_dir();
#else
    return make_managed_temp_dir();
#endif
}

/** 補助のシナリオで使った一時ディレクトリと直下のファイルを削除します (テストの補助。確認は含みません)。 */
static void helper_remove_temp_dir(const std::string &dir)
{
#if defined(PLATFORM_WINDOWS)
    windows_remove_temp_dir(dir);
#else
    const char *names[] = {"ready", "grandchild.pid", "log", "release"};
    for (const char *name : names)
    {
        (void)std::remove(helper_path_join(dir, name).c_str());
    }
    (void)rmdir(dir.c_str());
#endif
}

/** 補助のシナリオを、現在の OS に適した起動方法で実行します (テストの補助。確認は含みません)。 */
static std::vector<helper_scenario_result> run_helper_scenario(const char *role, const std::string &dir)
{
    std::vector<helper_scenario_result> results;
    const std::string ready = helper_path_join(dir, "ready");
    const std::string pid_file = helper_path_join(dir, "grandchild.pid");

#if defined(PLATFORM_WINDOWS)
    for (const DWORD ctrl_event : kWindowsConsoleEvents)
    {
        const windows_helper_result helper = windows_run_console_scenario(role, ctrl_event, dir);
        helper_scenario_result item;

        item.launched = helper.launched;
        item.exited = true;
        item.exit_code = static_cast<int>(helper.exit_code);
        item.not_isolated = (helper.exit_code == static_cast<DWORD>(kWindowsRoleNoConsole) &&
                             helper.output.find(kWindowsNotIsolatedTag) != std::string::npos);
        item.output = helper.output;
        item.grandchild_pid = static_cast<uint32_t>(helper.grandchild_pid);
        item.grandchild_gone = helper.grandchild_gone;
        results.push_back(item);
    }
#else
    /* OS ごとに分ける 2 点目: Linux は cplat_process_start() で自プロセスを起動し直す。 */
    helper_scenario_result item;
    const std::string log_path = helper_path_join(dir, "log");
    helper_argv args;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    uint32_t child_pid = 0U;
    int status = 0;

    (void)std::remove(ready.c_str());
    (void)std::remove(pid_file.c_str());
    (void)std::remove(log_path.c_str());

    const int log_fd = open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (log_fd < 0)
    {
        results.push_back(item);
        return results;
    }

    helper_build_argv({helper_self_path(), helper_role_arg(role), "term", dir}, &args);
    options.argv = args.pointers.data();
    options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
    options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    options.stdout_spec.native_handle = static_cast<intptr_t>(log_fd);
    options.stderr_spec.mode = CPLAT_PROCESS_STDIO_NATIVE_HANDLE;
    options.stderr_spec.native_handle = static_cast<intptr_t>(log_fd);

    const int started = cplat_process_start(&options, &process, nullptr, nullptr);
    (void)close(log_fd);
    if (started != CPLAT_OK)
    {
        results.push_back(item);
        return results;
    }

    item.launched = true;
    (void)cplat_process_get_child_pid(process, &child_pid);
    cplat_process_dispose(process);

    while (waitpid(static_cast<pid_t>(child_pid), &status, 0) < 0 && errno == EINTR)
    {
    }

    item.exited = WIFEXITED(status);
    item.exit_code = item.exited ? WEXITSTATUS(status) : -1;
    item.signaled = WIFSIGNALED(status);
    item.signal_number = item.signaled ? WTERMSIG(status) : 0;
    item.output = read_text_file(log_path);
    item.grandchild_pid = static_cast<uint32_t>(std::strtoul(read_text_file(pid_file).c_str(), nullptr, 10));
    item.grandchild_gone = (item.grandchild_pid != 0U) && wait_process_gone(static_cast<pid_t>(item.grandchild_pid));
    results.push_back(item);
#endif

    return results;
}

/** 補助のシナリオを実行できない場合、またはコンソールが分離されていない場合に省略理由を返します (テストの補助。確認は含みません)。 */
static std::string helper_scenario_skip_reason()
{
#if defined(PLATFORM_WINDOWS)
    return windows_console_unavailable_reason();
#else
    return std::string();
#endif
}

/** 補助の親がコンソール非分離のためイベントを送らなかった場合に省略理由を返します (テストの補助。確認は含みません)。 */
static std::string helper_not_isolated_reason(const std::vector<helper_scenario_result> &results)
{
    for (const helper_scenario_result &helper : results)
    {
        if (helper.not_isolated)
        {
            return "補助の親のコンソールに、補助の親とその子孫以外のプロセスが付いているため、コンソール制御イベントを"
                   "送らずに確認を省略します。(" +
                   helper.output + ")";
        }
    }

    return std::string();
}

/** 出力に含まれる部分文字列の数を返します (テストの補助。確認は含みません)。 */
static size_t helper_count_text(const std::string &text, const std::string &part)
{
    size_t count = 0U;

    for (size_t pos = text.find(part); pos != std::string::npos; pos = text.find(part, pos + part.size()))
    {
        count++;
    }

    return count;
}

// 子孫の管理を有効にした同期の実行の待機中に親が終了要求を受けると、子へ終了の依頼が届き、親は動き続けることの確認
TEST(processTest, ManagedRunSyncRelaysShutdownRequestAndParentContinues)
{
    // Arrange
    std::string reason = helper_scenario_skip_reason();
    if (!reason.empty())
    {
        GTEST_SKIP() << reason;
    }

    std::string dir = helper_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。

    // Pre-Assert

    // Act
    // [手順] - 補助の親プロセスを自己再起動して終了要求コールバックを登録し、子孫の管理を有効にした同期の実行の待機中に終了要求を受けさせる。
    std::vector<helper_scenario_result> results = run_helper_scenario("parent-relay", dir);

    std::string skip_reason = helper_not_isolated_reason(results);
    if (!skip_reason.empty())
    {
        // Cleanup
        helper_remove_temp_dir(dir);
        GTEST_SKIP() << skip_reason;
    }

    // Assert
    for (const helper_scenario_result &helper : results)
    {
        EXPECT_TRUE(helper.launched);                    // [確認_正常系] - helper.launched が true であること。
        EXPECT_TRUE(helper.exited) << helper.output;     // [確認_正常系] - 親が通常終了したこと。
        EXPECT_EQ(0, helper.exit_code) << helper.output; // [確認_正常系] - helper.exit_code が 0 であること。
        // [確認_正常系] - "request-callback" が出力に含まれること。
        EXPECT_NE(std::string::npos, helper.output.find("request-callback")) << helper.output;
        // [確認_正常系] - "returned rc=0 code=3" が出力に含まれること。
        EXPECT_NE(std::string::npos, helper.output.find("returned rc=0 code=3")) << helper.output;
    }

    // Cleanup
    helper_remove_temp_dir(dir);
}

// 子孫の管理を有効にしない同期の実行では、親が受けた終了要求を中継しないことの確認
TEST(processTest, PlainRunSyncDoesNotRelayShutdownRequest)
{
    // Arrange
    std::string reason = helper_scenario_skip_reason();
    if (!reason.empty())
    {
        GTEST_SKIP() << reason;
    }

    std::string dir = helper_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。

    // Pre-Assert

    // Act
    // [手順] - 補助の親プロセスを自己再起動して終了要求コールバックを登録し、終了要求を無視する子を子孫の管理なしで実行する待機中に終了要求を受けさせる。
    std::vector<helper_scenario_result> results = run_helper_scenario("parent-plain", dir);

    std::string skip_reason = helper_not_isolated_reason(results);
    if (!skip_reason.empty())
    {
        // Cleanup
        helper_remove_temp_dir(dir);
        GTEST_SKIP() << skip_reason;
    }

    // Assert
    for (const helper_scenario_result &helper : results)
    {
        EXPECT_TRUE(helper.launched);                    // [確認_正常系] - helper.launched が true であること。
        EXPECT_TRUE(helper.exited) << helper.output;     // [確認_正常系] - 親が通常終了したこと。
        EXPECT_EQ(0, helper.exit_code) << helper.output; // [確認_正常系] - helper.exit_code が 0 であること。
        // [確認_正常系] - "request-callback" が出力に含まれること。
        EXPECT_NE(std::string::npos, helper.output.find("request-callback")) << helper.output;
        // [確認_正常系] - "returned rc=0 code=4" が出力に含まれること。
        EXPECT_NE(std::string::npos, helper.output.find("returned rc=0 code=4")) << helper.output;
    }

    // Cleanup
    helper_remove_temp_dir(dir);
}

// 終了要求コールバックを登録していない親が、中継の対象の待機中に終了要求を受けると、子と孫の終了の後に OS の既定の処理で終了することの確認
TEST(processTest, ManagedRunSyncDefersParentTerminationUntilChildrenEnd)
{
    // Arrange
    std::string reason = helper_scenario_skip_reason();
    if (!reason.empty())
    {
        GTEST_SKIP() << reason;
    }

    std::string dir = helper_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。

    // Pre-Assert

    // Act
    // [手順] - 補助の親プロセスを自己再起動して終了コールバックだけを登録し、孫を起動する子の中継の対象の待機中に終了要求を受けさせる。
    std::vector<helper_scenario_result> results = run_helper_scenario("parent-deferred", dir);

    std::string skip_reason = helper_not_isolated_reason(results);
    if (!skip_reason.empty())
    {
        // Cleanup
        helper_remove_temp_dir(dir);
        GTEST_SKIP() << skip_reason;
    }

    // Assert
    for (size_t i = 0U; i < results.size(); i++)
    {
        const helper_scenario_result &helper = results[i];
#if defined(PLATFORM_WINDOWS)
        const std::string expected_callback = "final-callback code=" + std::to_string(kWindowsConsoleEvents[i]);
#else
        const std::string expected_callback = "final-callback code=" + std::to_string(SIGTERM);
#endif

        EXPECT_TRUE(helper.launched); // [確認_正常系] - helper.launched が true であること。
#if defined(PLATFORM_WINDOWS)
        // [確認_正常系 回数=2] - 親が OS の既定の処理 (STATUS_CONTROL_C_EXIT) で終了したこと。
        EXPECT_EQ(static_cast<int>(STATUS_CONTROL_C_EXIT), helper.exit_code) << helper.output;
#else
        // [確認_正常系] - helper.signaled が true であること。(親がシグナルで終了したことの確認)
        EXPECT_TRUE(helper.signaled) << helper.output;
        // [確認_正常系] - helper.signal_number が SIGTERM であること。
        EXPECT_EQ(SIGTERM, helper.signal_number) << helper.output;
#endif
        // [確認_正常系] - 終了コールバックが 1 回だけ実行されたこと。
        EXPECT_EQ(1U, helper_count_text(helper.output, expected_callback)) << helper.output;
        // [確認_正常系] - 同期の実行が呼び出し元へ戻らないこと。
        EXPECT_EQ(std::string::npos, helper.output.find("returned")) << helper.output;
        // [確認_正常系] - 孫プロセスの PID を取得できたこと。
        EXPECT_NE(0U, helper.grandchild_pid);
        // [確認_正常系] - 孫プロセスが残らないこと。
        EXPECT_TRUE(helper.grandchild_gone);
    }

    // Cleanup
    helper_remove_temp_dir(dir);
}

// 終了を保留している間に新しく呼んだ中継の対象の同期の実行が、起動せずに CPLAT_ERR_CANCELED を返し、中継の対象でない実行は起動することの確認
TEST(processTest, ManagedRunSyncReturnsCanceledWhileParentTerminationIsPending)
{
    // Arrange
    std::string reason = helper_scenario_skip_reason();
    if (!reason.empty())
    {
        GTEST_SKIP() << reason;
    }

    std::string dir = helper_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string expected = "canceled=" + std::to_string(CPLAT_ERR_CANCELED) +
                           " stage=" + std::to_string(static_cast<int>(CPLAT_PROCESS_START_STAGE_PREPARE)) +
                           " code=" + std::to_string(EXIT_FAILURE) + " plain rc=0 code=0";

    // Pre-Assert

    // Act
    // [手順] - 補助の親プロセスを自己再起動し、中継の対象の待機中に終了要求を受けさせた後、別のスレッドから中継の対象の実行と中継の対象でない実行を呼ぶ。
    std::vector<helper_scenario_result> results = run_helper_scenario("parent-canceled", dir);

    std::string skip_reason = helper_not_isolated_reason(results);
    if (!skip_reason.empty())
    {
        // Cleanup
        helper_remove_temp_dir(dir);
        GTEST_SKIP() << skip_reason;
    }

    // Assert
    for (const helper_scenario_result &helper : results)
    {
        EXPECT_TRUE(helper.launched); // [確認_正常系] - helper.launched が true であること。
#if defined(PLATFORM_WINDOWS)
        // [確認_正常系 回数=2] - 親が OS の既定の処理 (STATUS_CONTROL_C_EXIT) で終了したこと。
        EXPECT_EQ(static_cast<int>(STATUS_CONTROL_C_EXIT), helper.exit_code) << helper.output;
#else
        // [確認_正常系] - helper.signaled が true であること。(親がシグナルで終了したことの確認)
        EXPECT_TRUE(helper.signaled) << helper.output;
        // [確認_正常系] - helper.signal_number が SIGTERM であること。
        EXPECT_EQ(SIGTERM, helper.signal_number) << helper.output;
#endif
        // [確認_正常系] - 保留の間の中継の対象の実行が CPLAT_ERR_CANCELED と段階 PREPARE を返し、中継の対象でない実行は起動すること。
        EXPECT_NE(std::string::npos, helper.output.find(expected)) << helper.output;
    }

    // Cleanup
    helper_remove_temp_dir(dir);
}

// 実 OS 上で、プログラムがない場合と作業ディレクトリがない場合に、結果コード、段階、詳細で原因が分かることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-026; uuid=a38e8bc2-e4c4-48c7-aaee-7b26f7e562d4
TEST(processTest, RealStartFailuresReportStageAndDetail)
{
    // Arrange
    std::string dir = helper_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string missing_path = helper_path_join(dir, "missing");
    helper_argv missing_argv;
    helper_argv exit_argv;
    cplat_process_options program_options = {};
    cplat_process_options directory_options = {};
    cplat_process *process = nullptr;
    cplat_process_start_stage program_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_process_start_stage directory_stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error program_detail = {};
    cplat_error program_last = {};
    cplat_error directory_detail = {};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({missing_path}, &missing_argv);
    helper_build_argv({helper_self_path(), helper_role_arg("exit"), "0"}, &exit_argv);
    program_options.argv = missing_argv.pointers.data(); // [状態] - 存在しないプログラムを指定する。
    directory_options.argv = exit_argv.pointers.data();
    directory_options.working_directory = missing_path.c_str(); // [状態] - 存在しない作業ディレクトリを指定する。

    // Pre-Assert

    // Act
    // [手順] - 存在しないプログラムを指定して cplat_process_start() を呼び出す。
    int program_result = cplat_process_start(&program_options, &process, &program_stage, &program_detail);
    cplat_error_get_last(&program_last); // [手順] - スレッド ローカルの直前値を取得する。
    // [手順] - 存在しない作業ディレクトリを指定して cplat_process_run_sync() を呼び出す。
    int directory_result = cplat_process_run_sync(&directory_options, cplat_test_timespan_from_milliseconds(10000),
                                                  &exit_status, &directory_stage, &directory_detail);
    // [手順] - 段階と詳細の格納先に nullptr を指定して cplat_process_start() を呼び出す。
    int null_output_result = cplat_process_start(&program_options, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - プログラムがない場合の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, program_result);
    // [確認_異常系] - プログラムがない場合の段階が EXECUTE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, program_stage);
    // [確認_異常系] - プログラムがない場合の詳細に、OS のエラーが記録されること。
    EXPECT_NE(CPLAT_ERROR_DOMAIN_NONE, program_detail.domain);
    // [確認_異常系] - プログラムがない場合の詳細の結果コードが戻り値と同じであること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, program_detail.result);
    // [確認_異常系] - スレッド ローカルの直前値のドメインが詳細と同じであること。
    EXPECT_EQ(program_detail.domain, program_last.domain);
    // [確認_異常系] - スレッド ローカルの直前値のコードが詳細と同じであること。
    EXPECT_EQ(program_detail.code, program_last.code);
    // [確認_異常系] - 作業ディレクトリがない場合の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, directory_result);
    // [確認_異常系] - 作業ディレクトリがない場合の段階が WORKING_DIRECTORY であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_WORKING_DIRECTORY, directory_stage);
    // [確認_異常系] - 作業ディレクトリがない場合の詳細に、OS のエラーが記録されること。
    EXPECT_NE(CPLAT_ERROR_DOMAIN_NONE, directory_detail.domain);
    EXPECT_THAT(exit_status, HasNoExitStatus()); // [確認_異常系] - exit_status が「値なし」であること。
    // [確認_異常系] - 格納先が nullptr の場合も、戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, null_output_result);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - process が nullptr のままであること。

    // Cleanup
    helper_remove_temp_dir(dir);
}

// 実 OS 上で、起動した後の失敗と成功では、段階が NONE になることの確認
TEST(processTest, RealStartReportsNoStageAfterProgramStarted)
{
    // Arrange
    std::string dir = helper_make_temp_dir();
    ASSERT_FALSE(dir.empty()); // [状態確認] - 一時ディレクトリを作成できること。
    std::string pid_file = helper_path_join(dir, "pid");
    helper_argv exit_argv;
    helper_argv sleep_argv;
    cplat_process_options exit_options = {};
    cplat_process_options sleep_options = {};
    cplat_process_start_stage exit_stage = CPLAT_PROCESS_START_STAGE_PREPARE;
    cplat_process_start_stage timeout_stage = CPLAT_PROCESS_START_STAGE_PREPARE;
    cplat_error exit_detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 1U};
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status timeout_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("exit"), "3"}, &exit_argv);
    helper_build_argv({helper_self_path(), helper_role_arg("pid-sleep"), pid_file}, &sleep_argv);
    exit_options.argv = exit_argv.pointers.data();   // [状態] - 終了コード 3 で終了する子を用意する。
    sleep_options.argv = sleep_argv.pointers.data(); // [状態] - 30 秒待機する子を用意する。

    // Pre-Assert

    // Act
    // [手順] - 終了コード 3 で終了する子を指定して cplat_process_run_sync() を呼び出す。
    int exit_result = cplat_process_run_sync(&exit_options, cplat_test_timespan_from_milliseconds(30000), &exit_status,
                                             &exit_stage, &exit_detail);
    // [手順] - 待機する子と 300 ミリ秒の期限を指定して cplat_process_run_sync() を呼び出す。
    int timeout_result = cplat_process_run_sync(&sleep_options, cplat_test_timespan_from_milliseconds(300),
                                                &timeout_status, &timeout_stage, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, exit_result);        // [確認_正常系] - 子が終了した場合の戻り値が CPLAT_OK であること。
    EXPECT_THAT(exit_status, ExitedWith(3)); // [確認_正常系] - 子の終了コードが 3 であること。
    // [確認_正常系] - 子が 0 以外で終了した場合も、段階が NONE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_NONE, exit_stage);
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, exit_detail.domain); // [確認_正常系] - 詳細がクリアされること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, timeout_result); // [確認_異常系] - 期限切れの戻り値が CPLAT_ERR_TIMEOUT であること。
    // [確認_異常系] - 期限切れの段階が NONE であること。(子を起動した後の失敗であることの確認)
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_NONE, timeout_stage);

    // [確認_異常系] - 期限切れの timeout_status が「値なし」であること。
    EXPECT_THAT(timeout_status, HasNoExitStatus());

    // Cleanup
    helper_remove_temp_dir(dir);
}

// 実 OS 上で、待機の前に終了した子への強制終了が成功し、子の終了コードが残ることの確認
TEST(processTest, RealTerminateSucceedsForEndedProcess)
{
    // Arrange
    helper_argv child;
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    uint32_t pid = 0U;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("exit"), "3"}, &child);
    options.argv = child.pointers.data(); // [状態] - 終了コード 3 で終了する子を用意する。
    // [状態確認] - 子を起動できること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process, nullptr, nullptr));
    // [状態確認] - 子の PID を取得できること。
    ASSERT_EQ(CPLAT_OK, cplat_process_get_child_pid(process, &pid));
    ASSERT_TRUE(helper_wait_until_ended(pid)); // [状態確認] - cplat に回収させずに、子の終了を待てること。

    // Pre-Assert

    // Act
    // [手順] - 終了済みの子を指定して cplat_process_terminate() を呼び出す。
    int terminate_result = cplat_process_terminate(process);

    // [手順] - 子の終了を待ち、終了の値を取得する。
    int wait_result = cplat_process_wait(process, cplat_test_timespan_infinity());
    int exit_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, wait_result);      // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, exit_result);
    EXPECT_THAT(exit_status, ExitedWith(3)); // [確認_正常系] - 子の終了コードが 3 のままであること。

    // Cleanup
    cplat_process_dispose(process);
}

// 実 OS 上で、子の終了コード 0、1、255 を通常の終了として返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, RealRunSyncReportsExitCodes)
{
    // Arrange
    const std::vector<int> exit_codes = {0, 1, 255}; // [状態] - 終了コード 0、1、255 を用意する。
    std::vector<int> results;
    std::vector<cplat_process_exit_status> statuses;

    // Pre-Assert

    // Act
    for (int exit_code : exit_codes)
    {
        helper_argv child;
        cplat_process_options options = {};
        cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

        helper_build_argv({helper_self_path(), helper_role_arg("exit"), std::to_string(exit_code)}, &child);
        options.argv = child.pointers.data();

        // [手順] - 各終了コードで終了する子を指定して cplat_process_run_sync() を呼び出す。
        results.push_back(cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(30000), &exit_status,
                                                 nullptr, nullptr));
        statuses.push_back(exit_status);
    }

    // Assert
    for (std::size_t index = 0U; index < exit_codes.size(); ++index)
    {
        // [確認_正常系 回数=3] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, results[index]) << exit_codes[index];

        // [確認_正常系 回数=3] - statuses[index] が終了コード exit_codes[index] の通常の終了であること。
        EXPECT_THAT(statuses[index], ExitedWith(exit_codes[index]));
    }
}

// 実 OS 上で、強制終了した子が、OS ごとの値を持つ異常終了になることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, RealTerminateReportsAbnormalExit)
{
    // Arrange
    helper_argv child;
    std::string dir = helper_make_temp_dir();
    cplat_process_options options = {};
    cplat_process *process = nullptr;
    cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();
#if defined(PLATFORM_LINUX)
    const uint32_t expected_code = static_cast<uint32_t>(SIGKILL);
#elif defined(PLATFORM_WINDOWS)
    const uint32_t expected_code = CPLAT_PROCESS_WINDOWS_TERMINATE_EXIT_CODE;
#endif /* PLATFORM_ */

    helper_build_argv({helper_self_path(), helper_role_arg("pid-sleep"), helper_path_join(dir, "pid")}, &child);
    options.argv = child.pointers.data(); // [状態] - 30 秒待機する子を用意する。

    // [状態確認] - 子を起動できること。
    ASSERT_EQ(CPLAT_OK, cplat_process_start(&options, &process, nullptr, nullptr));

    // Pre-Assert

    // Act
    int terminate_result = cplat_process_terminate(process); // [手順] - cplat_process_terminate() を呼び出す。

    // [手順] - 子の終了を待ち、終了の値を取得する。
    int wait_result = cplat_process_wait(process, cplat_test_timespan_infinity());
    int get_result = cplat_process_get_exit_status(process, &exit_status);

    // Assert
    EXPECT_EQ(CPLAT_OK, terminate_result); // [確認_正常系] - cplat_process_terminate() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, wait_result);      // [確認_正常系] - cplat_process_wait() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, get_result); // [確認_正常系] - cplat_process_get_exit_status() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - exit_status が、異常終了の値 expected_code の異常終了であること。
    EXPECT_THAT(exit_status, AbnormalWith(expected_code));

    // Cleanup
    cplat_process_dispose(process);
    helper_remove_temp_dir(dir);
}

#if defined(PLATFORM_WINDOWS)
// Windows の実 OS 上で、ExitProcess() に渡した値から種別を決めることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-029; uuid=acc15467-13d2-4c3b-a26f-959654bdda54
TEST(processTest, RealRunSyncClassifiesExitProcessValues)
{
    // Arrange
    // [状態] - 不正なメモリの参照、C++ の例外、-1 の値を用意する。
    const std::vector<std::string> exit_codes = {"0xC0000005", "0xE06D7363", "0xFFFFFFFF"};
    std::vector<int> results;
    std::vector<cplat_process_exit_status> statuses;

    // Pre-Assert

    // Act
    for (const std::string &exit_code : exit_codes)
    {
        helper_argv child;
        cplat_process_options options = {};
        cplat_process_exit_status exit_status = cplat_test_process_exit_status_unset();

        helper_build_argv({helper_self_path(), helper_role_arg("exit-process"), exit_code}, &child);
        options.argv = child.pointers.data();

        // [手順] - 各値を ExitProcess() に渡す子を指定して cplat_process_run_sync() を呼び出す。
        results.push_back(cplat_process_run_sync(&options, cplat_test_timespan_from_milliseconds(30000), &exit_status,
                                                 nullptr, nullptr));
        statuses.push_back(exit_status);
    }

    // Assert
    for (std::size_t index = 0U; index < exit_codes.size(); ++index)
    {
        // [確認_正常系 回数=3] - cplat_process_run_sync() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, results[index]) << exit_codes[index];
    }

    // [確認_正常系] - 0xC0000005 の子が、異常終了の値 0xC0000005 の異常終了であること。
    EXPECT_THAT(statuses[0], AbnormalWith(0xC0000005U));

    // [確認_正常系] - 0xE06D7363 の子が、異常終了の値 0xE06D7363 の異常終了であること。
    EXPECT_THAT(statuses[1], AbnormalWith(0xE06D7363U));
    EXPECT_THAT(statuses[2], ExitedWith(-1)); // [確認_正常系] - 0xFFFFFFFF の子が終了コード -1 の通常の終了であること。
}
#endif /* PLATFORM_WINDOWS */

// 実 OS 上で、優先度を指定した子が、その優先度で動くことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-028; uuid=868f102b-20b8-49ff-a52b-55ef34edd73e
TEST(processTest, RealStartAppliesPriorityToChild)
{
    // Arrange
    helper_argv child;
    cplat_process_options below_normal_options = {};
    cplat_process_options idle_options = {};
    int parent_before = 0;
    int parent_after = 0;
    cplat_process_exit_status below_normal_status = cplat_test_process_exit_status_unset();
    cplat_process_exit_status idle_status = cplat_test_process_exit_status_unset();

    helper_build_argv({helper_self_path(), helper_role_arg("priority")}, &child);
    below_normal_options.argv = child.pointers.data();
    below_normal_options.priority = CPLAT_PROCESS_PRIORITY_BELOW_NORMAL; // [状態] - 優先度に BELOW_NORMAL を指定する。
    idle_options.argv = child.pointers.data();
    idle_options.priority = CPLAT_PROCESS_PRIORITY_IDLE; // [状態] - 優先度に IDLE を指定する。
    // [状態確認] - 自プロセスの優先度を取得できること。
    ASSERT_EQ(CPLAT_OK, cplat_process_get_priority(&parent_before, nullptr));
    if (parent_before < CPLAT_PROCESS_PRIORITY_BELOW_NORMAL)
    {
        GTEST_SKIP() << "テストのプロセスの優先度が BELOW_NORMAL より低く、子の優先度を上げられないため省略します。";
    }

    // Pre-Assert

    // Act
    /* 優先度の低い子は、混んだ CPU では終わるまでに数十秒かかることがあるため、期限を設けない。 */
    // [手順] - 優先度 BELOW_NORMAL で、自プロセスの優先度を返す子を実行する。
    int below_normal_result = cplat_process_run_sync(&below_normal_options, cplat_test_timespan_infinity(),
                                                     &below_normal_status, nullptr, nullptr);
    // [手順] - 優先度 IDLE で、自プロセスの優先度を返す子を実行する。
    int idle_result =
        cplat_process_run_sync(&idle_options, cplat_test_timespan_infinity(), &idle_status, nullptr, nullptr);
    // [手順] - 起動の後の自プロセスの優先度を取得する。
    int parent_result = cplat_process_get_priority(&parent_after, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, below_normal_result); // [確認_正常系] - BELOW_NORMAL の実行の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 子の優先度が BELOW_NORMAL であること。
    EXPECT_THAT(below_normal_status, ExitedWith(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL));
    EXPECT_EQ(CPLAT_OK, idle_result); // [確認_正常系] - IDLE の実行の戻り値が CPLAT_OK であること。
    EXPECT_THAT(idle_status, ExitedWith(CPLAT_PROCESS_PRIORITY_IDLE)); // [確認_正常系] - 子の優先度が IDLE であること。
    EXPECT_EQ(CPLAT_OK, parent_result);     // [確認_正常系] - 自プロセスの優先度を取得できること。
    EXPECT_EQ(parent_before, parent_after); // [確認_正常系] - 自プロセスの優先度が変わらないこと。
}
