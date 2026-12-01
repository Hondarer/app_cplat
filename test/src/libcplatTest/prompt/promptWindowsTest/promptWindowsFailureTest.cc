#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>
#include "prompt_platform.h"
#if defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
    #include "prompt_windows.inject.h"

// 復元失敗時は保存値を維持し、成功した再試行で義務を解除することの確認
TEST(promptWindowsFailureTest, restoration_failure_keeps_saved_mode)
{
    // Arrange
    NiceMock<Mock_windows> mock;
    prompt_platform_context context = {};
    context.stdin_handle = (HANDLE)0x1234;
    context.orig_in_mode = 7U;
    context.raw_active = 1;
    // Pre-Assert
    EXPECT_CALL(mock, SetConsoleMode(_, _, _, context.stdin_handle, 7U))
        .WillOnce(Return(FALSE))
        .WillOnce(Return(
            TRUE)); // [Pre-Assert確認_異常系] - SetConsoleMode() が context.stdin_handle と 7 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - SetConsoleMode() から 1 回目は FALSE、2 回目は TRUE を返す。
    EXPECT_CALL(mock, GetConsoleMode(_, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - GetConsoleMode() が呼び出されないこと。(保存値の再取得をしないことの確認)
    // Act
    int failed = prompt_platform_enter_raw(&context); // [手順] - 復元未完の再入力を試みる。
    int pending = context.raw_active;
    int retry = prompt_platform_leave_raw(&context); // [手順] - 保存値で再復元する。
    // Assert
    EXPECT_EQ(-1, failed);            // [確認_異常系] - 復元未完を返すこと。
    EXPECT_EQ(1, pending);            // [確認_異常系] - 復元義務を残すこと。
    EXPECT_EQ(0, retry);              // [確認_正常系] - 再復元できること。
    EXPECT_EQ(0, context.raw_active); // [確認_正常系] - 成功したら義務を解除すること。
}

// OS の読取り・待機失敗を EOF やタイムアウトと区別することの確認
TEST(promptWindowsFailureTest, console_read_and_short_wait_report_os_errors)
{
    // Arrange
    NiceMock<Mock_windows> mock;
    prompt_platform_context context = {};
    // Pre-Assert
    EXPECT_CALL(mock, WaitForSingleObject(_, _, _, _, 100U))
        .WillOnce(Return(
            WAIT_OBJECT_0)); // [Pre-Assert確認_異常系] - WaitForSingleObject() が 100 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock, ReadConsoleW(_, _, _, _, _, _, _, _))
        .WillOnce(Return(
            FALSE)); // [Pre-Assert確認_異常系] - ReadConsoleW() が 1 回呼び出されること。(読取り失敗を返すことの確認)
    // [Pre-Assert手順] - ReadConsoleW() から FALSE を返す。
    EXPECT_CALL(mock, WaitForSingleObject(_, _, _, _, 50U))
        .WillOnce(Return(
            WAIT_FAILED)); // [Pre-Assert確認_異常系] - WaitForSingleObject() が 50 を指定して 1 回呼び出されること。(短時間待機失敗を返すことの確認)
    // [Pre-Assert手順] - WaitForSingleObject() から WAIT_FAILED を返す。
    // Act
    int read_error = prompt_platform_read_char(&context);    // [手順] - 読取り失敗を取得する。
    int wait_error = prompt_platform_read_char_nb(&context); // [手順] - 待機失敗を取得する。
    // Assert
    EXPECT_EQ(PROMPT_PLATFORM_ERROR, read_error); // [確認_異常系] - 読取り失敗を通知すること。
    EXPECT_EQ(PROMPT_PLATFORM_ERROR, wait_error); // [確認_異常系] - 待機失敗を通知すること。
}

namespace
{

BOOL WINAPI fake_cancel_access_denied(HANDLE thread_handle)
{
    (void)thread_handle;
    SetLastError(ERROR_ACCESS_DENIED);
    return FALSE;
}

BOOL WINAPI fake_cancel_not_found(HANDLE thread_handle)
{
    (void)thread_handle;
    SetLastError(ERROR_NOT_FOUND);

    return FALSE;
}

BOOL WINAPI fake_cancel_true(HANDLE thread_handle)
{
    (void)thread_handle;

    return TRUE;
}

} // namespace

// CancelSynchronousIo の非 ERROR_NOT_FOUND エラー・DuplicateHandle 失敗・初期化失敗を検証する
TEST(promptWindowsFailureTest, stop_input_and_init_report_sync_io_and_resource_failures)
{
    // Arrange: NULL 引数拒否
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        prompt_platform_stop_input(
            nullptr)); // [確認_異常系] - nullptr を指定した prompt_platform_stop_input() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        -1,
        prompt_platform_init_cancelable(
            nullptr)); // [確認_異常系] - nullptr を指定した prompt_platform_init_cancelable() の戻り値が -1 であること。

    // init_cancelable の condvar / lock 作成失敗時にリークなく失敗すること
    {
        NiceMock<Mock_cplat> mock_cplat;
        prompt_platform_context fail_ctx = {};
        // Pre-Assert
        EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
            .WillOnce(Return(
                CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_local_lock_create() から CPLAT_ERR_UNKNOWN を返す。
        EXPECT_EQ(
            -1,
            prompt_platform_init_cancelable(
                &fail_ctx)); // [確認_異常系] - ロック作成失敗時の prompt_platform_init_cancelable() の戻り値が -1 であること。

        // Pre-Assert_2
        EXPECT_CALL(mock_cplat, cplat_local_lock_create(_))
            .WillOnce(Invoke(
                delegate_real_cplat_local_lock_create)); // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_local_lock_create() から製品 (prod) の処理へ委譲する。
        EXPECT_CALL(mock_cplat, cplat_condvar_create(_))
            .WillOnce(Return(
                CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_condvar_create() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_condvar_create() から CPLAT_ERR_UNKNOWN を返す。
        EXPECT_CALL(mock_cplat, cplat_local_lock_dispose(_))
            .WillOnce(Invoke(
                delegate_real_cplat_local_lock_dispose)); // [Pre-Assert確認_異常系] - cplat_local_lock_dispose() が 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_local_lock_dispose() から製品 (prod) の処理へ委譲する。
        EXPECT_EQ(
            -1,
            prompt_platform_init_cancelable(
                &fail_ctx)); // [確認_異常系] - 条件変数作成失敗時の prompt_platform_init_cancelable() の戻り値が -1 であること。
        EXPECT_EQ(nullptr, fail_ctx.input_lock); // [確認_異常系] - fail_ctx.input_lock が nullptr であること。
    }

    // DuplicateHandle 失敗は PROMPT_PLATFORM_ERROR となり CancelSynchronousIo を呼ばない
    prompt_platform_context ctx = {};
    ASSERT_EQ(0, prompt_platform_init_cancelable(
                     &ctx)); // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    {
        NiceMock<Mock_windows> mock_windows;
        // Pre-Assert_3
        EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, THREAD_TERMINATE, FALSE, 0U))
            .WillOnce(Return(
                FALSE)); // [Pre-Assert確認_異常系] - DuplicateHandle() が THREAD_TERMINATE、FALSE、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - DuplicateHandle() から FALSE を返す。
        EXPECT_EQ(
            PROMPT_PLATFORM_ERROR,
            test_prompt_windows_begin_sync_input(
                &ctx)); // [確認_異常系] - test_prompt_windows_begin_sync_input() の戻り値が PROMPT_PLATFORM_ERROR であること。
    }

    // 入力区間在籍中に CancelSynchronousIo が ERROR_NOT_FOUND 以外を返したら CPLAT_ERR_UNKNOWN を返す
    {
        NiceMock<Mock_windows> mock_windows;
        HANDLE dup_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x5555U));
        // Pre-Assert_4
        EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, THREAD_TERMINATE, FALSE, 0U))
            .WillOnce(DoAll(
                SetArgPointee<6>(dup_handle),
                Return(
                    TRUE))); // [Pre-Assert確認_異常系] - DuplicateHandle() が THREAD_TERMINATE、FALSE、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - DuplicateHandle() から、出力引数に dup_handle を設定して TRUE を返す。
        EXPECT_CALL(mock_windows, CloseHandle(_, _, _, dup_handle))
            .WillOnce(Return(
                TRUE)); // [Pre-Assert確認_異常系] - CloseHandle() が dup_handle を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
        ASSERT_EQ(0, test_prompt_windows_begin_sync_input(
                         &ctx)); // [状態確認] - test_prompt_windows_begin_sync_input() の戻り値が 0 であること。
        test_prompt_windows_set_cancel_sync_io_fn(fake_cancel_access_denied);
        EXPECT_EQ(
            CPLAT_ERR_UNKNOWN,
            prompt_platform_stop_input(
                &ctx)); // [確認_異常系] - ERROR_NOT_FOUND 以外の失敗を返す状態の prompt_platform_stop_input() の戻り値が CPLAT_ERR_UNKNOWN であること。
        test_prompt_windows_reset_cancel_sync_io_fn();
        EXPECT_EQ(1, test_prompt_windows_end_sync_input(
                         &ctx)); // [確認_正常系] - test_prompt_windows_end_sync_input() の戻り値が 1 であること。
    }

    // ERROR_NOT_FOUND / TRUE 後の cplat_condvar_wait 失敗時は待機ループを止め、中止状態を保って UNKNOWN を返す
    {
        NiceMock<Mock_windows> mock_windows;
        NiceMock<Mock_cplat> mock_cplat;
        prompt_platform_context wait_fail_ctx = {};
        ASSERT_EQ(0, prompt_platform_init_cancelable(
                         &wait_fail_ctx)); // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
        HANDLE dup_handle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x6666U));
        // Pre-Assert_5
        EXPECT_CALL(mock_windows, DuplicateHandle(_, _, _, _, _, _, _, THREAD_TERMINATE, FALSE, 0U))
            .WillOnce(DoAll(
                SetArgPointee<6>(dup_handle),
                Return(
                    TRUE))); // [Pre-Assert確認_異常系] - DuplicateHandle() が THREAD_TERMINATE、FALSE、0 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - DuplicateHandle() から、出力引数に dup_handle を設定して TRUE を返す。
        EXPECT_CALL(mock_windows, CloseHandle(_, _, _, dup_handle))
            .WillOnce(Return(
                TRUE)); // [Pre-Assert確認_異常系] - CloseHandle() が dup_handle を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
        EXPECT_CALL(mock_cplat, cplat_condvar_wait(_, _,
                                                   testing::Truly(
                                                       [=](const cplat_timespan timeout)
                                                       {
                                                           return cplat_test_timespan_equals_milliseconds(
                                                               timeout, PROMPT_PLATFORM_SHORT_WAIT_MS);
                                                       })))
            .WillOnce(Return(CPLAT_ERR_UNKNOWN))
            .WillOnce(Return(
                CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_condvar_wait() が PROMPT_PLATFORM_SHORT_WAIT_MS ミリ秒の待機時間を指定して 2 回呼び出されること。
        // [Pre-Assert手順] - cplat_condvar_wait() から 1 回目、2 回目とも CPLAT_ERR_UNKNOWN を返す。

        ASSERT_EQ(0,
                  test_prompt_windows_begin_sync_input(
                      &wait_fail_ctx)); // [状態確認] - test_prompt_windows_begin_sync_input() の戻り値が 0 であること。
        test_prompt_windows_set_cancel_sync_io_fn(fake_cancel_not_found);
        EXPECT_EQ(
            CPLAT_ERR_UNKNOWN,
            prompt_platform_stop_input(
                &wait_fail_ctx)); // [確認_異常系] - ERROR_NOT_FOUND を返す状態の prompt_platform_stop_input() の戻り値が CPLAT_ERR_UNKNOWN であること。
        EXPECT_EQ(
            1,
            prompt_platform_is_input_canceled(
                &wait_fail_ctx)); // [確認_異常系] - 1 回目の prompt_platform_is_input_canceled() の戻り値が 1 であること。(待機失敗後も中止状態が保たれることの確認)

        test_prompt_windows_set_cancel_sync_io_fn(fake_cancel_true);
        EXPECT_EQ(
            CPLAT_ERR_UNKNOWN,
            prompt_platform_stop_input(
                &wait_fail_ctx)); // [確認_異常系] - TRUE を返す状態の prompt_platform_stop_input() の戻り値が CPLAT_ERR_UNKNOWN であること。
        EXPECT_EQ(
            1,
            prompt_platform_is_input_canceled(
                &wait_fail_ctx)); // [確認_異常系] - 2 回目の prompt_platform_is_input_canceled() の戻り値が 1 であること。(待機失敗後も中止状態が保たれることの確認)
        test_prompt_windows_reset_cancel_sync_io_fn();
        EXPECT_EQ(
            1, test_prompt_windows_end_sync_input(
                   &wait_fail_ctx)); // [確認_正常系] - test_prompt_windows_end_sync_input() の戻り値が 1 であること。
        prompt_platform_dispose(&wait_fail_ctx);
    }

    prompt_platform_dispose(&ctx);
    prompt_platform_dispose(nullptr);
}
#endif
