#include "../serviceLinuxRunSupport.h"
#include "serviceLinuxEventsFake.h"

namespace
{
cplat_local_lock *notify_lock = nullptr;

void *notification_lock()
{
    return notify_lock;
}

void reset_event_state()
{
    reset_events();
}
} // namespace

class serviceLinuxRunTest : public ServiceLinuxRunBase
{
};

// 監視スレッドを起動せず、通知の排他とサービスの段階だけを再現する。
extern "C" int cplat_internal_service_linux_events_start(const cplat_service_definition *)
{
    if (events_start_result != CPLAT_OK)
    {
        return events_start_result;
    }

    events_phase = 0;

    return cplat_local_lock_create(&notify_lock);
}

extern "C" int cplat_internal_service_linux_events_stop(void)
{
    cplat_local_lock_dispose(notify_lock);
    notify_lock = nullptr;

    return events_stop_result;
}

extern "C" void cplat_internal_service_linux_events_notify_lock(void)
{
    if (notify_lock != nullptr)
    {
        (void)cplat_local_lock_lock(notify_lock, cplat_timespan_infinity());
    }
}

extern "C" void cplat_internal_service_linux_events_notify_unlock(void)
{
    if (notify_lock != nullptr)
    {
        cplat_local_lock_unlock(notify_lock);
    }
}

extern "C" int cplat_internal_service_linux_events_loop_failed(void)
{
    return 0;
}

extern "C" int cplat_internal_service_linux_events_is_running(void)
{
    return events_phase == 1;
}

extern "C" int cplat_internal_service_linux_events_is_stopping(void)
{
    return events_phase == 2;
}

extern "C" int cplat_internal_service_linux_events_needs_watchdog_extension(void)
{
    return events_needs_watchdog_extension;
}

extern "C" void cplat_internal_service_linux_events_enter_running(void)
{
    events_phase = 1;
}

extern "C" void cplat_internal_service_linux_events_enter_stopping(void)
{
    events_phase = 2;
}

// watchdog を要求しない場合に READY=1 と STOPPING=1 を順に送り WATCHDOG=1 を送らないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_notifies_ready_and_stopping_in_order)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。

    // Pre-Assert

    // Act
    // [手順] - cplat_internal_service_os_run() を呼び出す。
    int actual_ret = cplat_internal_service_os_run(&def, &exit_code);

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, exit_code);         // [確認_正常系] - exit_code が 0 であること。
    ASSERT_EQ(3U, g_run_calls.size());     // [確認_正常系] - g_run_calls.size() の戻り値が 3U であること。
    EXPECT_EQ("on_start", g_run_calls[0]); // [確認_正常系] - g_run_calls[0] が "on_start" であること。
    EXPECT_EQ("on_run", g_run_calls[1]);   // [確認_正常系] - g_run_calls[1] が "on_run" であること。
    EXPECT_EQ("on_stop", g_run_calls[2]);  // [確認_正常系] - g_run_calls[2] が "on_stop" であること。
    int ready_index = index_of(messages, "READY=1");
    int stopping_index = index_of(messages, "STOPPING=1");
    EXPECT_NE(-1, ready_index);                     // [確認_正常系] - READY=1 が届くこと。
    EXPECT_LT(ready_index, stopping_index);         // [確認_正常系] - STOPPING=1 が READY=1 の後に届くこと。
    EXPECT_EQ(0, count_of(messages, "WATCHDOG=1")); // [確認_正常系] - WATCHDOG=1 が届かないこと。
}

// on_reload の実行中に停止が始まった場合 STOPPING=1 の後に READY=1 を送らず停止処理が callback 完了を待たないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, stopping_during_reload_suppresses_ready)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(true);
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    g_on_reload_action = []()
    {
        std::unique_lock<std::mutex> lock(g_reload_mutex);
        g_reload_entered = true;
        g_reload_cv.notify_all();

        if (!g_reload_cv.wait_for(lock, std::chrono::seconds(10), []() { return g_release_reload; }))
        {
            g_reload_timed_out = 1;
        }

        g_reload_finished = true;
        g_reload_cv.notify_all();
    };

    // イベント監視スレッドによる再読込の配送を再現する。
    std::thread reload;
    g_on_run_action = [&def, &reload]()
    {
        reload = std::thread([&def]() { cplat_internal_service_dispatch_reload(&def); });
        std::unique_lock<std::mutex> lock(g_reload_mutex);
        g_reload_started_before_stop =
            g_reload_cv.wait_for(lock, std::chrono::seconds(10), []() { return g_reload_entered; }) ? 1 : 0;
        lock.unlock();
        cplat_service_request_stop();
    };
    g_on_stop_action = [&notify, &reload]()
    {
        g_stopping_received_in_on_stop = notify.wait_for_message("STOPPING=1", 10000) ? 1 : 0;

        {
            std::lock_guard<std::mutex> lock(g_reload_mutex);
            g_release_reload = true;
        }

        g_reload_cv.notify_all();
        std::unique_lock<std::mutex> lock(g_reload_mutex);
        g_reload_finished_before_on_stop_return =
            g_reload_cv.wait_for(lock, std::chrono::seconds(10), []() { return g_reload_finished; }) ? 1 : 0;
        lock.unlock();

        // 停止処理は、on_stop の後に、再読込の配送が使うロックを破棄する。その前に、再読込のスレッドを終わらせる。
        reload.join();
    };

    // Pre-Assert

    // Act
    // [手順] - on_reload と停止が競合する状態で cplat_internal_service_os_run() を呼び出す。
    int actual_ret = cplat_internal_service_os_run(&def, &exit_code);

    if (reload.joinable())
    {
        reload.join();
    }

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    int stopping_index = index_of(messages, "STOPPING=1");
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    ASSERT_NE(-1, stopping_index);   // [確認_正常系] - STOPPING=1 が届くこと。
    EXPECT_NE(-1, index_of(messages, "RELOADING=1")); // [確認_正常系] - RELOADING=1 が届くこと。

    // [確認_正常系] - STOPPING=1 の後に READY=1 が届かないこと。
    EXPECT_EQ(-1, index_of(messages, "READY=1", static_cast<size_t>(stopping_index + 1)));
    EXPECT_EQ(1, g_reload_count.load());          // [確認_正常系] - on_reload が 1 回呼ばれること。
    EXPECT_EQ(1, g_reload_started_before_stop);   // [確認_正常系] - 停止要求の前に on_reload が始まること。
    EXPECT_EQ(1, g_stopping_received_in_on_stop); // [確認_正常系] - on_stop 中に STOPPING=1 を確認すること。

    // [確認_正常系] - on_stop 復帰前に on_reload が完了すること。
    EXPECT_EQ(1, g_reload_finished_before_on_stop_return);
    EXPECT_EQ(0, g_reload_timed_out); // [確認_正常系] - on_reload が時間切れにならないこと。
}

// 停止中の段階では再読込の開始と完了を通知せず on_reload は 1 回呼び出すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, reload_notifications_are_not_sent_while_stopping)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(true);
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    events_phase = 2;               // [状態] - サービスの段階を停止中にする。
    allow_any_trace();

    // Pre-Assert

    // Act
    // [手順] - 停止中に cplat_internal_service_dispatch_reload() を呼び出す。
    cplat_internal_service_dispatch_reload(&def);

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    EXPECT_EQ(0, count_of(messages, "RELOADING=1")); // [確認_正常系] - RELOADING=1 が届かないこと。
    EXPECT_EQ(0, count_of(messages, "READY=1"));     // [確認_正常系] - READY=1 が届かないこと。
    EXPECT_EQ(1, g_reload_count.load());             // [確認_正常系] - on_reload が 1 回呼ばれること。

    // Cleanup
    events_phase = 0;
}

// 動作中の再読込完了で READY=1 を再送しても動作段階を維持することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, ready_after_reload_keeps_running_phase)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(true);
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    g_on_run_action = [&def]()
    {
        cplat_internal_service_dispatch_reload(&def);
        g_phase_after_reload = events_phase;
    };

    // Pre-Assert

    // Act
    int actual_ret = cplat_internal_service_os_run(&def, &exit_code); // [手順] - 動作中に再読込を実行する。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    int reloading_index = index_of(messages, "RELOADING=1");
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    ASSERT_NE(-1, reloading_index);  // [確認_正常系] - RELOADING=1 が届くこと。

    // [確認_正常系] - RELOADING=1 の後に READY=1 が届くこと。
    EXPECT_NE(-1, index_of(messages, "READY=1", static_cast<size_t>(reloading_index + 1)));
    EXPECT_EQ(1, g_phase_after_reload); // [確認_正常系] - 再読込完了後も動作中段階 (1) を維持すること。
}

// 休止中に再読込が完了した場合に READY=1 と期限の延長を 1 つの通知文で送ることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, ready_after_reload_carries_watchdog_extension_while_sleeping)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(true);
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    g_on_run_action = [&def]()
    {
        events_needs_watchdog_extension = 1;
        cplat_internal_service_dispatch_reload(&def);
    }; // [状態] - on_run の実行中に休止し、休止中に再読込を行う状態とする。

    // Pre-Assert

    // Act
    int actual_ret = cplat_internal_service_os_run(&def, &exit_code); // [手順] - 休止中に再読込を実行する。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - 期限の延長が付かない READY=1 は、休止の前の 1 回だけであること。
    EXPECT_EQ(1, count_of(messages, "READY=1"));

    // [確認_正常系] - 再読込の後の READY=1 に、期限の延長が付くこと。
    EXPECT_EQ(1, count_of(messages, "READY=1\nWATCHDOG_USEC=3153600000000000"));

    // Cleanup
    events_needs_watchdog_extension = 0;
}

// 通知の抑止と sd_notify() の失敗を記録するときに通知ロックを保持していないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, notification_trace_is_written_after_unlock)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    g_on_start_action = [&notify]()
    {
        events_phase = 2;
        notify.remove_path();
    };
    allow_any_trace();

    // Pre-Assert
    // [Pre-Assert確認_正常系] - READY=1 抑止トレース時に通知ロックを保持していないこと。
    // [Pre-Assert手順] - cplat_tracer_write_with_source() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_write_with_source(_, CPLAT_TRACE_LEVEL_INFO, _, _, _, HasSubstr("READY=1 を送りません")))
        .WillOnce(
            [](auto &&...)
            {
                EXPECT_EQ(nullptr, g_notification_lock_held);
                return CPLAT_OK;
            });

    // [Pre-Assert確認_正常系] - sd_notify() 失敗トレース時に通知ロックを保持していないこと。
    // [Pre-Assert手順] - cplat_tracer_writef_at() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("STOPPING=1 の送信に失敗しました")))
        .WillOnce(
            [](auto &&...)
            {
                EXPECT_EQ(nullptr, g_notification_lock_held);
                return CPLAT_OK;
            });

    // Act
    int actual_ret = cplat_internal_service_os_run(&def, &exit_code); // [手順] - 抑止と送信失敗のトレースを発生させる。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
}

// 監視を開始できない場合のトレースと起動抑止の確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, reports_events_start_failure)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    events_start_result = CPLAT_ERR_OUT_OF_MEMORY;

    // Pre-Assert
    allow_any_trace();

    // [Pre-Assert確認_異常系] - サービスを開始しない旨を 1 回記録すること。
    expect_start_failure_trace();

    // Act
    int result = cplat_internal_service_os_run(&def, &exit_code); // [手順] - 監視の開始を失敗させる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result); // [確認_異常系] - 監視の開始失敗を通知すること。
    EXPECT_TRUE(g_run_calls.empty());     // [確認_異常系] - コールバックを呼び出さないこと。
}

// ライフサイクルが成功しても監視の停止失敗を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, reports_events_stop_failure)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    events_stop_result = CPLAT_ERR_UNKNOWN;

    // Act
    int result = cplat_internal_service_os_run(&def, &exit_code); // [手順] - 監視の停止を失敗させる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result); // [確認_異常系] - 監視の停止失敗を通知すること。
    EXPECT_EQ(3U, g_run_calls.size());    // [確認_正常系] - 開始、実行、停止の処理を呼び出すこと。
}
