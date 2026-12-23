#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include "../../../cplat_test_timespan.h"
    #include "syncTestHelper.h"
    #include "../../../cplat_test_wait_timer.h"

    #include <atomic>
    #include <string>
    #include <vector>

using testing::_;
using testing::DoAll;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;

namespace
{

// 何もせずに終了する thread
void finish_immediately(void *) {}

// 停止の指示を受けるまで終了しない thread
void run_until_stopped(void *arg)
{
    std::atomic<bool> *stop = static_cast<std::atomic<bool> *>(arg);

    while (!stop->load(std::memory_order_acquire))
    {
        cplat_thread_yield();
    }
}

} // namespace

// 休止が、高分解能タイマーを 1 つだけ作り、指定した時間を 100 ナノ秒単位の負の値で設定して待つことの確認
TEST(syncWaitTimerTest, sleep_waits_on_high_resolution_timer)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    std::vector<HANDLE> actual_handles;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。(期限の作成、待機の前、待機の後で 1 回ずつであることの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、50 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_)).Times(3).WillRepeatedly(wait_timer_clock({0, 0, 50000000}));
    expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    // [Pre-Assert確認_正常系] - SetWaitableTimer() が kFakeWaitTimer、相対時間 -500000 (50 ミリ秒)、周期 0、nullptr、nullptr、FALSE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-500000), 0, nullptr, nullptr, FALSE))
        .WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1、FALSE、INFINITE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、待つハンドルを記録して WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, INFINITE))
        .WillOnce(
            [&actual_handles](const char *, const int, const char *, DWORD count, const HANDLE *handles, BOOL, DWORD)
            {
                actual_handles.assign(handles, handles + count);
                return WAIT_OBJECT_0;
            });

    // Act
    int actual_ret = cplat_sleep(
        cplat_test_timespan_from_milliseconds(50)); // [手順] - 50 ミリ秒を指定して cplat_sleep() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_sleep() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - actual_handles が {kFakeWaitTimer} であること。(タイマーだけを待つことの確認)
    EXPECT_EQ((std::vector<HANDLE>{kFakeWaitTimer}), actual_handles);
}

// タイマーが期限より前に起きた場合に、同じタイマーで残り時間だけ待ち直し、早く戻らないことの確認
TEST(syncWaitTimerTest, sleep_waits_again_for_remaining_time)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。(期限の作成で 1 回、待機の前後で 3 回であることの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、4 ミリ秒、10 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(wait_timer_clock({0, 0, 4000000, 10000000}));
    expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer]
    {
        InSequence sequence;

        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -100000 (10 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-100000), _, _, _, _))
            .WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1 回呼び出されること。
        // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
        EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, _, _)).WillOnce(Return(WAIT_OBJECT_0));
        // [Pre-Assert確認_正常系] - SetWaitableTimer() が相対時間 -60000 (残りの 6 ミリ秒) を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - SetWaitableTimer() から TRUE を返す。
        EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, DueTimeIs(-60000), _, _, _, _))
            .WillOnce(Return(TRUE));
        // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1 回呼び出されること。
        // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
        EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, _, _)).WillOnce(Return(WAIT_OBJECT_0));
    }

    // Act
    int actual_ret = cplat_sleep(
        cplat_test_timespan_from_milliseconds(10)); // [手順] - 10 ミリ秒を指定して cplat_sleep() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_sleep() の戻り値が CPLAT_OK であること。
}

// 100 ナノ秒未満の端数を切り上げることと、表せない長さを上限に収めることの確認
TEST(syncWaitTimerTest, sleep_rounds_up_and_limits_due_time)
{
    // Arrange
    // [状態] - 100、101、199 ナノ秒と、INT32_MAX 秒を超える長さを用意する。
    const cplat_timespan durations[] = {{0, 100}, {0, 101}, {0, 199}, {INT64_C(3000000000), 0}};
    // [状態] - 期待する相対時間 (100 ナノ秒単位) を用意する。
    const std::vector<LONGLONG> expected_due_times = {-1, -2, -2, -INT64_C(21474836470000000)};
    const int64_t elapsed_ns = INT64_C(3000000000000000000); // [状態] - すべての長さを過ぎた時刻を用意する。
    std::vector<LONGLONG> actual_due_times;
    std::vector<int> actual_rets;
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 12 回呼び出されること。(4 回の休止で 3 回ずつであることの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、1 回の休止ごとに、時刻 0、0、すべての長さを過ぎた時刻を順に返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(12)
        .WillRepeatedly(wait_timer_clock({0, 0, elapsed_ns, 0, 0, elapsed_ns, 0, 0, elapsed_ns, 0, 0, elapsed_ns}));
    // [Pre-Assert確認_正常系] - CreateWaitableTimerExW() が 4 回呼び出されること。
    // [Pre-Assert手順] - CreateWaitableTimerExW() から kFakeWaitTimer を返す。
    EXPECT_CALL(mock_windows, CreateWaitableTimerExW(_, _, _, _, _, _, _))
        .Times(4)
        .WillRepeatedly(Return(kFakeWaitTimer));
    // [Pre-Assert確認_正常系] - CloseHandle() が kFakeWaitTimer を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFakeWaitTimer)).Times(4).WillRepeatedly(Return(TRUE));
    // [Pre-Assert確認_正常系] - SetWaitableTimer() が 4 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から、設定した相対時間を記録して TRUE を返す。
    EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, _, _, _, _, _))
        .Times(4)
        .WillRepeatedly(
            [&actual_due_times](const char *, const int, const char *, HANDLE, const LARGE_INTEGER *due_time, LONG,
                                PTIMERAPCROUTINE, LPVOID, BOOL)
            {
                actual_due_times.push_back(due_time->QuadPart);
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 4 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, _, _))
        .Times(4)
        .WillRepeatedly(Return(WAIT_OBJECT_0));

    // Act
    for (const cplat_timespan &duration : durations)
    {
        actual_rets.push_back(cplat_sleep(duration)); // [手順] - durations の長さを指定して cplat_sleep() を呼び出す。
    }

    // Assert
    // [確認_正常系] - actual_rets が 4 個の CPLAT_OK であること。
    EXPECT_EQ((std::vector<int>(4U, CPLAT_OK)), actual_rets);
    // [確認_正常系] - actual_due_times が expected_due_times と一致すること。
    EXPECT_EQ(expected_due_times, actual_due_times);
}

// 時間幅 0 の休止で、タイマーを作らないことの確認
TEST(syncWaitTimerTest, sleep_does_not_create_timer_for_zero_duration)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    expect_no_wait_timer(mock_windows);                    // [サブ手順参照 名前=waitTimer.expect_no_timer]
    EXPECT_CALL(mock_windows, Sleep(_, _, _, _)).Times(0); // [Pre-Assert確認_正常系] - Sleep() が呼び出されないこと。

    // Act
    int actual_ret = cplat_sleep(cplat_test_timespan_zero()); // [手順] - 時間幅 0 を指定して cplat_sleep() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_sleep() の戻り値が CPLAT_OK であること。
}

// 時間切れのあるスレッドの待ち合わせが、スレッドを先、タイマーを最後に並べて待ち、期限の前なら待ち直すことの確認
TEST(syncWaitTimerTest, join_waits_on_thread_and_timer)
{
    // Arrange
    std::atomic<bool> stop{false};
    cplat_thread *thread = nullptr;
    // [状態] - 停止の指示を受けるまで終了しない thread を生成する。
    // [状態確認] - cplat_thread_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_thread_create(&thread, run_until_stopped, &stop));
    int actual_ret;
    std::vector<DWORD> actual_counts;
    std::vector<HANDLE> actual_last_handles;

    {
        NiceMock<Mock_windows> mock_windows;
        NiceMock<Mock_cplat> mock_cplat;

        // Pre-Assert
        // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
        // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、4 ミリ秒、10 ミリ秒を順に返す。
        EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
            .Times(4)
            .WillRepeatedly(wait_timer_clock({0, 0, 4000000, 10000000}));
        expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer]
        {
            InSequence sequence;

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
        // [Pre-Assert手順] - WaitForMultipleObjects() から、ハンドルの数と最後のハンドルを記録し、タイマーがある場合は末尾のタイマーの通知、ない場合は WAIT_TIMEOUT を返す。
        EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, _, _, FALSE, _))
            .Times(3)
            .WillRepeatedly(
                [&](const char *, const int, const char *, DWORD count, const HANDLE *handles, BOOL, DWORD wait_ms)
                {
                    actual_counts.push_back(count);
                    actual_last_handles.push_back(handles[count - 1U]);
                    return (wait_ms == INFINITE) ? (WAIT_OBJECT_0 + count - 1U) : static_cast<DWORD>(WAIT_TIMEOUT);
                });

        // Act
        actual_ret =
            cplat_thread_join(thread, cplat_test_timespan_from_milliseconds(
                                          10)); // [手順] - 期限 10 ミリ秒を指定して cplat_thread_join() を呼び出す。
    }

    // Assert
    // [確認_異常系] - cplat_thread_join() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [確認_正常系] - actual_counts が {2, 2, 1} であること。(期限の後の確認ではタイマーを使わないことの確認)
    EXPECT_EQ((std::vector<DWORD>{2U, 2U, 1U}), actual_counts);
    // [確認_正常系] - 1 回目の最後のハンドルが kFakeWaitTimer であること。
    EXPECT_EQ(kFakeWaitTimer, actual_last_handles[0]);
    // [確認_正常系] - 3 回目の最後のハンドルが kFakeWaitTimer 以外であること。
    EXPECT_NE(kFakeWaitTimer, actual_last_handles[2]);

    // Cleanup
    stop.store(true, std::memory_order_release);
    (void)cplat_thread_join(thread, cplat_test_timespan_infinity());
}

// 無期限と時間幅 0 の待ち合わせが、タイマーを作らずにスレッドだけを待つことの確認
TEST(syncWaitTimerTest, join_does_not_create_timer_without_finite_timeout)
{
    // Arrange
    std::atomic<bool> stop{false};
    cplat_thread *thread = nullptr;
    // [状態] - 停止の指示を受けるまで終了しない thread を生成する。
    // [状態確認] - cplat_thread_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_thread_create(&thread, run_until_stopped, &stop));
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    expect_no_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_no_timer]
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1、FALSE、0 を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, 0U)).Times(1);
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 1、FALSE、INFINITE を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, INFINITE)).Times(1);

    // Act
    int actual_ret_zero = cplat_thread_join(
        thread, cplat_test_timespan_zero());     // [手順] - 時間幅 0 を指定して cplat_thread_join() を呼び出す。
    stop.store(true, std::memory_order_release); // [手順] - thread へ停止を指示する。
    int actual_ret_infinite = cplat_thread_join(
        thread, cplat_test_timespan_infinity()); // [手順] - 無期限を指定して cplat_thread_join() を呼び出す。

    // Assert
    // [確認_異常系] - 時間幅 0 の cplat_thread_join() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret_zero);
    // [確認_正常系] - 無期限の cplat_thread_join() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_infinite);
}

// スレッドの終了と時間切れが同時の場合に、成功を返すことの確認
TEST(syncWaitTimerTest, join_prefers_finished_thread_over_timer)
{
    // Arrange
    cplat_thread *thread = nullptr;
    // [状態] - すぐに終了する thread を生成する。
    // [状態確認] - cplat_thread_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_thread_create(&thread, finish_immediately, nullptr));
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;
    DWORD actual_timer_status = WAIT_FAILED;
    DWORD actual_status = WAIT_FAILED;

    // Pre-Assert
    // [Pre-Assert手順] - cplat_monotonic_time_now() から常に起点の時刻を返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
    ON_CALL(mock_cplat, cplat_monotonic_time_now(_)).WillByDefault(wait_timer_clock({0}));
    // [Pre-Assert確認_正常系] - WaitForMultipleObjects() が 2、FALSE、INFINITE を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から、thread の終了とタイマーの通知の両方を待ち、タイマーを設定し直して再び通知させた後に、OS の処理へ委譲する。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 2U, _, FALSE, INFINITE))
        .WillOnce(
            [&](const char *file, const int line, const char *func, DWORD count, const HANDLE *handles, BOOL wait_all,
                DWORD wait_ms)
            {
                LARGE_INTEGER due_time;

                due_time.QuadPart = -1;
                (void)delegate_real_WaitForSingleObject(file, line, func, handles[0], INFINITE);
                actual_timer_status = delegate_real_WaitForSingleObject(file, line, func, handles[1], INFINITE);
                (void)delegate_real_SetWaitableTimer(file, line, func, handles[1], &due_time, 0, nullptr, nullptr,
                                                     FALSE);
                delegate_real_Sleep(file, line, func, 50U);
                actual_status =
                    delegate_real_WaitForMultipleObjects(file, line, func, count, handles, wait_all, wait_ms);
                return actual_status;
            });

    // Act
    int actual_ret = cplat_thread_join(
        thread,
        cplat_test_timespan_from_milliseconds(1)); // [手順] - 期限 1 ミリ秒を指定して cplat_thread_join() を呼び出す。

    // Assert
    // [確認_正常系] - actual_timer_status が WAIT_OBJECT_0 であること。(時間が過ぎたことの確認)
    EXPECT_EQ(static_cast<DWORD>(WAIT_OBJECT_0), actual_timer_status);
    // [確認_正常系] - actual_status が WAIT_OBJECT_0 であること。(両方が通知された状態で thread の添字が返ったことの確認)
    EXPECT_EQ(static_cast<DWORD>(WAIT_OBJECT_0), actual_status);
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_thread_join() の戻り値が CPLAT_OK であること。

    // Cleanup
    if (actual_ret != CPLAT_OK)
    {
        cplat_thread_detach(thread);
    }
}

class syncWaitTimerFailureTest : public testing::TestWithParam<WaitTimerFailureParam>
{
};

// 休止で、タイマーの作成、設定、待機のそれぞれの失敗を返し、Sleep() に切り替えず、タイマーを残さないことの確認
TEST_P(syncWaitTimerFailureTest, sleep_reports_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    // [Pre-Assert手順] - cplat_monotonic_time_now() から常に起点の時刻を返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
    ON_CALL(mock_cplat, cplat_monotonic_time_now(_)).WillByDefault(wait_timer_clock({0}));
    inject_wait_timer_failure(mock_windows, GetParam()); // [サブ手順参照 名前=waitTimer.inject_failure 回数=PARAM]

    // Act
    int actual_ret = cplat_sleep(
        cplat_test_timespan_from_milliseconds(10)); // [手順] - 10 ミリ秒を指定して cplat_sleep() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - cplat_sleep() の戻り値が expected_result と一致すること。
    EXPECT_EQ(GetParam().expected_result, actual_ret);
}

// スレッドの待ち合わせで、タイマーの失敗を返した後も、もう一度待てることの確認
TEST_P(syncWaitTimerFailureTest, join_reports_failure_and_can_wait_again)
{
    // Arrange
    std::atomic<bool> stop{false};
    cplat_thread *thread = nullptr;
    // [状態] - 停止の指示を受けるまで終了しない thread を生成する。
    // [状態確認] - cplat_thread_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_thread_create(&thread, run_until_stopped, &stop));
    int actual_ret;

    {
        NiceMock<Mock_windows> mock_windows;
        NiceMock<Mock_cplat> mock_cplat;

        // Pre-Assert
        // [Pre-Assert手順] - cplat_monotonic_time_now() から常に起点の時刻を返す。(実行が遅れても、待つ前に期限へ達しないようにするため)
        ON_CALL(mock_cplat, cplat_monotonic_time_now(_)).WillByDefault(wait_timer_clock({0}));
        inject_wait_timer_failure(mock_windows, GetParam()); // [サブ手順参照 名前=waitTimer.inject_failure 回数=PARAM]

        // Act
        actual_ret =
            cplat_thread_join(thread, cplat_test_timespan_from_milliseconds(
                                          10)); // [手順] - 期限 10 ミリ秒を指定して cplat_thread_join() を呼び出す。
    }

    // Assert
    // [確認_異常系 回数=PARAM] - cplat_thread_join() の戻り値が expected_result と一致すること。
    ASSERT_EQ(GetParam().expected_result, actual_ret);

    // Act_2
    stop.store(true, std::memory_order_release); // [手順] - thread へ停止を指示する。
    int actual_ret_again = cplat_thread_join(
        thread,
        cplat_test_timespan_infinity()); // [手順] - 同じ thread を指定して、もう一度 cplat_thread_join() を呼び出す。

    // Assert_2
    // [確認_正常系 回数=PARAM] - 2 回目の cplat_thread_join() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_again);
}

INSTANTIATE_TEST_SUITE_P(, syncWaitTimerFailureTest, testing::ValuesIn(kWaitTimerFailures),
                         [](const testing::TestParamInfo<WaitTimerFailureParam> &param_info)
                         { return std::string(param_info.param.name); });

#endif /* PLATFORM_WINDOWS */
