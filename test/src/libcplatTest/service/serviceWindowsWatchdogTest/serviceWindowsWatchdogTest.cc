#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>
#include "../../../cplat_test_timespan.h"

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>

    #include <atomic>
    #include <chrono>
    #include <cstdint>
    #include <cstdlib>
    #include <cstring>
    #include <thread>
    #include <vector>

    #include <cplat/service/service.h>
    #include <cplat/service/service_internal.h>
    #include <cplat/service/service_windows_watchdog.h>
    #include "service_windows_watchdog.inject.h"

using testing::_;
using testing::AnyNumber;
using testing::HasSubstr;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;

extern "C"
{
    /* 終了処理 (shutdown.c) はこのテストに取り込まないため、何もしない代替に置き換える。 */
    void cplat_internal_shutdown_set_service_connected(int connected)
    {
        (void)connected;
    }
}

namespace
{

/** 監視のスレッドが、テストの間に確認を行わない期限 [ms]。 */
const DWORD k_long_timeout_ms = 4000000U;

/** 監視のスレッドが、10 [ms] ごとに確認を行う期限 [ms]。 */
const DWORD k_short_timeout_ms = 40U;

/** 監視と記録のスレッドの動作を待つ上限。 */
const std::chrono::seconds k_wait_limit(20);

/** 条件が成り立つまで待つ。上限までに成り立たない場合は false を返す。 */
template <typename Condition> bool wait_until(Condition condition)
{
    const auto deadline = std::chrono::steady_clock::now() + k_wait_limit;
    while (!condition())
    {
        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

class serviceWindowsWatchdogTest : public Test
{
  protected:
    void SetUp() override
    {
        ON_CALL(mock_cplat_, cplat_tracer_write_with_source(_, _, _, _, _, _)).WillByDefault(Return(CPLAT_OK));
        ON_CALL(mock_cplat_, cplat_tracer_writef_at(_, _, _, _)).WillByDefault(Return(CPLAT_OK));

        /* テストのプロセスを終了させないため、終了の要求だけを記録する。 */
        ON_CALL(mock_windows_, RaiseFailFastException(_, _, _, _, _, _))
            .WillByDefault(Invoke([this](const char *, const int, const char *, PEXCEPTION_RECORD, PCONTEXT, DWORD)
                                  { fail_fast_count_++; }));
        ON_CALL(mock_windows_, TerminateProcess(_, _, _, _, _))
            .WillByDefault(Invoke(
                [this](const char *, const int, const char *, HANDLE, UINT) -> BOOL
                {
                    terminate_count_++;
                    return TRUE;
                }));

        ASSERT_EQ(CPLAT_OK, cplat_internal_service_stop_init());
    }

    void TearDown() override
    {
        cplat_internal_service_windows_watchdog_stop();
        cplat_internal_service_stop_dispose();
    }

    /** 保存された期限を読み取れる状態にして、監視を開始する。 */
    int start_with_timeout(const DWORD timeout_ms)
    {
        ON_CALL(mock_windows_, RegGetValueW(_, _, _, _, _, _, _, _, _, _))
            .WillByDefault(Invoke(
                [timeout_ms](const char *, const int, const char *, HKEY, LPCWSTR, LPCWSTR, DWORD, LPDWORD, PVOID data,
                             LPDWORD) -> LSTATUS
                {
                    std::memcpy(data, &timeout_ms, sizeof(timeout_ms));
                    return ERROR_SUCCESS;
                }));
        return cplat_internal_service_windows_watchdog_start("test-win-svc");
    }

    /** 進行の確認を指定した回数だけ行い、期限切れの判定を順に返す。 */
    static std::vector<int> check_times(const int count)
    {
        std::vector<int> results;
        for (int i = 0; i < count; i++)
        {
            results.push_back(test_service_windows_watchdog_check());
        }
        return results;
    }

    /* モックは、監視と記録のスレッドが参照するため、TearDown() での終了より後に破棄する。 */
    NiceMock<Mock_cplat> mock_cplat_;
    NiceMock<Mock_windows> mock_windows_;
    std::atomic<int> fail_fast_count_{0};
    std::atomic<int> terminate_count_{0};
};

} // namespace

// 期限が保存されていない場合に、監視を始めずに成功することの確認
TEST_F(serviceWindowsWatchdogTest, start_without_saved_timeout_does_not_monitor)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_正常系] - RegGetValueW() が 1 回呼び出されること。
    // [Pre-Assert手順] - RegGetValueW() から ERROR_FILE_NOT_FOUND を返す。
    EXPECT_CALL(mock_windows_, RegGetValueW(_, _, _, _, _, _, _, _, _, _)).WillOnce(Return(ERROR_FILE_NOT_FOUND));
    EXPECT_CALL(mock_cplat_, cplat_thread_create(_, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_thread_create() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_service_windows_watchdog_start("test-win-svc"); // [手順] - 監視を開始する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    // [確認_正常系] - 監視のスレッドが動いていないこと。
    EXPECT_EQ(0, cplat_internal_service_windows_watchdog_is_active());
}

// 監視と記録のどちらかのスレッドを作れない場合に、ERROR を記録して失敗を返すことの確認
TEST_F(serviceWindowsWatchdogTest, start_fails_when_thread_cannot_be_created)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_thread_create() が 3 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は CPLAT_ERR_UNKNOWN を返し、2 回目は実際に作成し、3 回目は CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_thread_create(_, _, _))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN))
        .WillOnce(Invoke(delegate_real_cplat_thread_create))
        .WillOnce(Return(CPLAT_ERR_UNKNOWN));
    EXPECT_CALL(mock_cplat_, cplat_thread_join(_, _))
        .Times(1); // [Pre-Assert確認_異常系] - 作成できた記録のスレッドの終了を待つこと。
    // [Pre-Assert確認_異常系] - cplat_tracer_write_with_source() が任意の回数呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_write_with_source(_, _, _, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_異常系] - 監視を開始できない旨の ERROR が 2 回記録されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_write_with_source(_, CPLAT_TRACE_LEVEL_ERROR, _, _, _,
                                                            HasSubstr("ウォッチドッグの監視を開始できません。")))
        .Times(2);

    // Act
    int actual_recorder = start_with_timeout(k_long_timeout_ms); // [手順] - 記録のスレッドを作れない状態で開始する。
    int actual_monitor = start_with_timeout(k_long_timeout_ms);  // [手順] - 監視のスレッドを作れない状態で開始する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_recorder); // [確認_異常系] - 1 回目が CPLAT_ERR_UNKNOWN を返すこと。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_monitor);  // [確認_異常系] - 2 回目が CPLAT_ERR_UNKNOWN を返すこと。
    // [確認_異常系] - 監視のスレッドが動いていないこと。
    EXPECT_EQ(0, cplat_internal_service_windows_watchdog_is_active());
}

// 進行がある間は、確認を続けても期限切れにならないことの確認
TEST_F(serviceWindowsWatchdogTest, progress_keeps_service_running)
{
    // Arrange
    std::vector<int> actual_checks;
    // [状態確認] - 監視の開始に成功すること。
    ASSERT_EQ(CPLAT_OK, start_with_timeout(k_long_timeout_ms));
    cplat_internal_service_windows_watchdog_enter_running(); // [状態] - 実行中とする。

    // Pre-Assert

    // Act
    for (int i = 0; i < 10; i++)
    {
        (void)cplat_service_wait_for_stop(
            cplat_test_timespan_zero()); // [手順] - 時間幅 0 の cplat_service_wait_for_stop() を呼び出す。
        actual_checks.push_back(test_service_windows_watchdog_check()); // [手順] - 進行を確認する。
    }

    // Assert
    // [確認_正常系] - 10 回の確認のすべてで、期限切れにならないこと。
    EXPECT_EQ(std::vector<int>(10, 0), actual_checks);
}

// 進行のない確認が続けて 4 回になったときに期限切れとし、進行または復帰の通知があれば数え直すことの確認
TEST_F(serviceWindowsWatchdogTest, stall_expires_at_fourth_check_and_restarts_on_progress_or_resume)
{
    // Arrange
    // [状態確認] - 監視の開始に成功すること。
    ASSERT_EQ(CPLAT_OK, start_with_timeout(k_long_timeout_ms));
    cplat_internal_service_windows_watchdog_enter_running(); // [状態] - 実行中とする。
    // [状態確認] - 実行中になった直後の確認は、進行のない回数に数えないこと。
    ASSERT_EQ(0, test_service_windows_watchdog_check());

    // Pre-Assert

    // Act
    std::vector<int> before_progress = check_times(3);             // [手順] - 進行のない確認を 3 回行う。
    (void)cplat_service_wait_for_stop(cplat_test_timespan_zero()); // [手順] - on_run を進行させる。
    std::vector<int> after_progress = check_times(4); // [手順] - 進行を認める確認の後、進行のない確認を 3 回行う。
    cplat_internal_service_windows_watchdog_notify_resume(); // [手順] - 休止からの復帰を通知する。
    std::vector<int> after_resume = check_times(5);          // [手順] - 数え直す確認の後、進行のない確認を 4 回行う。

    // Assert
    // [確認_正常系] - 進行のない確認が 3 回では、期限切れにならないこと。
    EXPECT_EQ((std::vector<int>{0, 0, 0}), before_progress);
    // [確認_正常系] - 進行の後に、回数を数え直すこと。
    EXPECT_EQ((std::vector<int>{0, 0, 0, 0}), after_progress);
    // [確認_正常系] - 復帰の後に回数を数え直し、続けて 4 回目の確認で期限切れになること。
    EXPECT_EQ((std::vector<int>{0, 0, 0, 0, 1}), after_resume);
}

// 実行中になる前と停止が始まった後は、進行のない確認を数えないことの確認
TEST_F(serviceWindowsWatchdogTest, stall_is_not_counted_outside_running)
{
    // Arrange
    // [状態確認] - 監視の開始に成功すること。
    ASSERT_EQ(CPLAT_OK, start_with_timeout(k_long_timeout_ms));

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - 進行がないことを記録しないこと。

    // Act
    std::vector<int> before_running = check_times(6);        // [手順] - 実行中になる前に、確認を 6 回行う。
    cplat_internal_service_windows_watchdog_enter_running(); // [手順] - 実行中とする。
    cplat_internal_service_windows_watchdog_leave_running(); // [手順] - 停止の開始を通知する。
    std::vector<int> after_running = check_times(6);         // [手順] - 停止が始まった後に、確認を 6 回行う。

    // Assert
    // [確認_正常系] - 実行中になる前は、期限切れにならないこと。
    EXPECT_EQ(std::vector<int>(6, 0), before_running);
    // [確認_正常系] - 停止が始まった後は、期限切れにならないこと。
    EXPECT_EQ(std::vector<int>(6, 0), after_running);
}

// on_run が進行しない場合に、WARNING と ERROR を 1 回ずつ記録してプロセスを異常終了させることの確認
TEST_F(serviceWindowsWatchdogTest, monitor_thread_terminates_process_after_recording)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 進行がない旨の WARNING が、期限を含めて 1 回記録されること。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _,
                                                    HasSubstr("on_run が cplat_service_wait_for_stop() "
                                                              "を呼んでいません。この状態が続くと、"
                                                              "ウォッチドッグの期限 (40 [ms])")))
        .WillOnce(Return(CPLAT_OK));
    // [Pre-Assert確認_異常系] - 期限切れの旨の ERROR が、異常終了の要求より前に 1 回記録されること。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_ERROR, _,
                                                    HasSubstr("on_run の進行がウォッチドッグの期限 (40 [ms]) "
                                                              "までなかったため、プロセスを異常終了します。")))
        .WillOnce(Invoke(
            [this](cplat_tracer *, cplat_trace_level, const cplat_utc_time *, const char *) -> int
            {
                EXPECT_EQ(0, fail_fast_count_.load());
                return CPLAT_OK;
            }));
    // [Pre-Assert確認_異常系] - TerminateProcess() が、終了コード EXIT_FAILURE で 1 回呼び出されること。
    EXPECT_CALL(mock_windows_, TerminateProcess(_, _, _, _, static_cast<UINT>(EXIT_FAILURE))).Times(1);

    // Act
    int actual_start = start_with_timeout(k_short_timeout_ms); // [手順] - 期限を 40 [ms] として監視を開始する。
    cplat_internal_service_windows_watchdog_enter_running();   // [手順] - 進行のないまま実行中とする。
    bool terminated = wait_until([this]() { return terminate_count_.load() != 0; }); // [手順] - 異常終了の要求を待つ。
    cplat_internal_service_windows_watchdog_stop();                                  // [手順] - スレッドを終了させる。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_start);     // [確認_正常系] - 監視の開始に成功すること。
    EXPECT_TRUE(terminated);               // [確認_異常系] - 異常終了を要求すること。
    EXPECT_EQ(1, fail_fast_count_.load()); // [確認_異常系] - RaiseFailFastException() を 1 回呼び出すこと。
}

// 記録が終わらない場合も、約 1 秒待った後にプロセスを異常終了させることの確認
TEST_F(serviceWindowsWatchdogTest, monitor_thread_terminates_process_even_if_record_is_blocked)
{
    // Arrange
    std::atomic<bool> release_record{false};
    std::atomic<bool> record_started{false};
    ON_CALL(mock_cplat_, cplat_tracer_writef_at(_, _, _, _))
        .WillByDefault(Invoke(
            [&release_record, &record_started](cplat_tracer *, cplat_trace_level, const cplat_utc_time *,
                                               const char *) -> int
            {
                record_started = true;
                (void)wait_until([&release_record]() { return release_record.load(); });
                return CPLAT_OK;
            })); // [状態] - on_run がトレースのロックを持ったまま止まった状態として、記録が戻らないようにする。

    // Pre-Assert

    // Act
    const auto started = std::chrono::steady_clock::now();
    int actual_start = start_with_timeout(k_short_timeout_ms); // [手順] - 期限を 40 [ms] として監視を開始する。
    cplat_internal_service_windows_watchdog_enter_running();   // [手順] - 進行のないまま実行中とする。
    // [手順] - 記録が戻らないまま、異常終了の要求を待つ。
    bool terminated = wait_until([this]() { return terminate_count_.load() != 0; });
    const auto elapsed = std::chrono::steady_clock::now() - started;
    bool blocked = record_started.load() && !release_record.load();

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_start); // [確認_正常系] - 監視の開始に成功すること。
    EXPECT_TRUE(blocked);              // [確認_異常系] - 記録が戻っていないこと。
    EXPECT_TRUE(terminated);           // [確認_異常系] - 記録が終わらなくても、異常終了を要求すること。
    // [確認_異常系] - 記録を待った後に要求すること。(1 秒から、時計の精度の誤差を除いた時間)
    EXPECT_GE(elapsed, std::chrono::milliseconds(900));
    EXPECT_EQ(1, fail_fast_count_.load()); // [確認_異常系] - RaiseFailFastException() を 1 回呼び出すこと。

    // Cleanup
    release_record = true; // [手順] - 記録のスレッドを再開させる。
    cplat_internal_service_windows_watchdog_stop();
}

// 監視のスレッドが終わらない場合に、プロセスを異常終了させることの確認
TEST_F(serviceWindowsWatchdogTest, stop_terminates_process_when_thread_does_not_finish)
{
    // Arrange
    std::vector<int64_t> timeouts_ms;
    // [状態確認] - 監視の開始に成功すること。
    ASSERT_EQ(CPLAT_OK, start_with_timeout(k_long_timeout_ms));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_thread_join() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 1 回目は待ち時間を記録して CPLAT_ERR_TIMEOUT を返し、2 回目以降は実際に終了を待つ。
    EXPECT_CALL(mock_cplat_, cplat_thread_join(_, _))
        .WillOnce(Invoke(
            [&timeouts_ms](cplat_thread *, cplat_timespan timeout) -> int
            {
                timeouts_ms.push_back(timeout.tv_sec * 1000 + timeout.tv_nsec / 1000000);
                return CPLAT_ERR_TIMEOUT;
            }))
        .WillRepeatedly(Invoke(delegate_real_cplat_thread_join));

    // Act
    cplat_internal_service_windows_watchdog_stop(); // [手順] - 監視のスレッドが終わらない状態で終了を要求する。

    // Assert
    ASSERT_EQ(1U, timeouts_ms.size());     // [確認_異常系] - 終了を 1 回だけ待つこと。
    EXPECT_LE(timeouts_ms[0], 30000);      // [確認_異常系] - 待ち時間が 30 [s] 以下であること。
    EXPECT_GT(timeouts_ms[0], 20000);      // [確認_異常系] - 待ち時間が 30 [s] に近いこと。
    EXPECT_EQ(1, fail_fast_count_.load()); // [確認_異常系] - RaiseFailFastException() を 1 回呼び出すこと。
    EXPECT_EQ(1, terminate_count_.load()); // [確認_異常系] - TerminateProcess() を 1 回呼び出すこと。

    // Cleanup
    cplat_internal_service_windows_watchdog_stop(); // [手順] - 実際にスレッドを終了させる。
    // [確認_正常系] - 監視のスレッドが動いていないこと。
    EXPECT_EQ(0, cplat_internal_service_windows_watchdog_is_active());
}

#endif /* PLATFORM_WINDOWS */
