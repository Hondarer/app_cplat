#include "../serviceLinuxRunSupport.h"
#include "service_linux_events.inject.h"

namespace
{
void *notification_lock()
{
    return test_svc_linux_events_notify_lock();
}

void reset_event_state()
{
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_reset_watchdog();
    test_svc_linux_events_set_definition(nullptr);
}
} // namespace

namespace
{
class serviceLinuxRunTest : public ServiceLinuxRunBase
{
};

void wait_repeatedly(const int timeout_ms, const int count)
{
    for (int i = 0; i < count; i++)
    {
        if (cplat_service_wait_for_stop(cplat_test_timespan_from_milliseconds(timeout_ms)) != CPLAT_ERR_TIMEOUT)
        {
            break;
        }
    }
}

/** 印が立つまで、待機の API を呼ばずに、最長 10 秒待つ (テストの補助。確認は含まない)。 */
void block_until_set(const std::atomic<bool> &flag)
{
    const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);

    while (!flag.load() && std::chrono::steady_clock::now() < limit)
    {
        sleep_ms(10);
    }
}

sd_bus *const k_dummy_bus = reinterpret_cast<sd_bus *>(static_cast<uintptr_t>(0x10));
sd_bus_message *const k_dummy_reply = reinterpret_cast<sd_bus_message *>(static_cast<uintptr_t>(0x30));
sd_bus_slot *const k_dummy_slot = reinterpret_cast<sd_bus_slot *>(static_cast<uintptr_t>(0x40));
constexpr uint64_t k_inhibit_timeout_usec = 10000ULL * 1000ULL;

void prevent_real_dbus(Mock_systemd &mock)
{
    ON_CALL(mock, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _)).WillByDefault(Return(-EIO));
    ON_CALL(mock, sd_bus_message_append_basic(_, _, _, _, _, _)).WillByDefault(Return(-EIO));
    ON_CALL(mock, sd_bus_message_read_basic(_, _, _, _, _, _)).WillByDefault(Return(-EIO));
    ON_CALL(mock, sd_bus_message_unref(_, _, _, _)).WillByDefault(Return(nullptr));
    ON_CALL(mock, sd_bus_call(_, _, _, _, _, _, _, _)).WillByDefault(Return(-EIO));
    ON_CALL(mock, sd_bus_call_async(_, _, _, _, _, _, _, _, _)).WillByDefault(Return(-EIO));
    ON_CALL(mock, sd_bus_slot_unref(_, _, _, _)).WillByDefault(Return(nullptr));
    ON_CALL(mock, sd_bus_error_free(_, _, _, _)).WillByDefault(Return());
    ON_CALL(mock, sd_bus_message_is_method_error(_, _, _, _, _)).WillByDefault(Return(0));
    ON_CALL(mock, sd_bus_message_get_error(_, _, _, _)).WillByDefault(Return(nullptr));
}

void expect_inhibit_message_built(Mock_systemd &mock)
{
    EXPECT_CALL(mock, sd_bus_message_new_method_call(_, _, _, k_dummy_bus, _, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(k_dummy_message), Return(0)));
    EXPECT_CALL(mock, sd_bus_message_append_basic(_, _, _, k_dummy_message, 's', _)).Times(4).WillRepeatedly(Return(0));
}

int read_basic_writes_fd(sd_bus_message *, char type, void *out, int fd_value, int result)
{
    EXPECT_EQ('h', type);
    if (result > 0)
    {
        *static_cast<int *>(out) = fd_value;
    }
    return result;
}

} // namespace

// 監視の開始と停止で停止指示用の eventfd を 1 回解放することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, stop_closes_eventfd_once)
{
    // Arrange
    cplat_service_definition def = make_run_def();

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_close(_, _))
        .Times(1); // [Pre-Assert確認_正常系] - cplat_close() が eventfd の 1 回だけ呼び出されること。

    // Act
    int start = cplat_internal_service_linux_events_start(&def); // [手順] - 監視を開始する。
    int stop = cplat_internal_service_linux_events_stop(); // [手順] - 監視を停止する。

    // Assert
    EXPECT_EQ(CPLAT_OK, start); // [確認_正常系] - 監視を開始できること。
    EXPECT_EQ(CPLAT_OK, stop); // [確認_正常系] - 監視を停止できること。
}

/* ============================================================
 *  cplat_internal_service_os_run とイベント監視スレッドのテスト
 * ============================================================ */

// イベント監視スレッドを生成できない場合に on_start を呼ばず CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_events_thread_cannot_start)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。

    // Pre-Assert
    allow_any_trace();
    expect_start_failure_trace();
    // [Pre-Assert確認_異常系] - cplat_thread_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_thread_create() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_thread_create(_, _, _)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_TRUE(g_run_calls.empty());             // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
    EXPECT_EQ(-1, index_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
}

// WATCHDOG_USEC が不正な場合に on_start を呼ばず CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_watchdog_setting_is_invalid)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready());            // [状態確認] - 通知を受け取るソケットを準備できること。
    (void)::setenv("WATCHDOG_USEC", "abc", 1); // [状態] - 数値として解釈できない WATCHDOG_USEC を設定する。

    // Pre-Assert
    allow_any_trace();
    expect_start_failure_trace();

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_TRUE(g_run_calls.empty());             // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
    EXPECT_EQ(-1, index_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
}

// 停止監視を登録できない場合に on_start を呼ばず CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_stop_watch_cannot_be_registered)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。

    // Pre-Assert
    allow_any_trace();
    expect_start_failure_trace();
    // [Pre-Assert確認_異常系] - sd_event_add_io() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_add_io() から -ENOMEM を返す。
    EXPECT_CALL(mock_systemd_, sd_event_add_io(_, _, _, _, _, _, _, _, _)).WillOnce(Return(-ENOMEM));

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_TRUE(g_run_calls.empty());             // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
    EXPECT_EQ(-1, index_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
}

// watchdog のタイマーを登録できない場合に on_start を呼ばず CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_watchdog_timer_cannot_be_registered)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready());                // [状態確認] - 通知を受け取るソケットを準備できること。
    (void)::setenv("WATCHDOG_USEC", "2000000", 1); // [状態] - watchdog を要求する状態とする。

    // Pre-Assert
    allow_any_trace();
    expect_start_failure_trace();
    // [Pre-Assert確認_異常系] - sd_event_add_time() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_add_time() から -ENOMEM を返す。
    EXPECT_CALL(mock_systemd_, sd_event_add_time(_, _, _, _, _, _, _, _, _, _)).WillOnce(Return(-ENOMEM));

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_TRUE(g_run_calls.empty());             // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
    EXPECT_EQ(-1, index_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
}

// 実行中にイベント ループが異常終了した場合に停止を要求し on_stop の後に CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_event_loop_ends_abnormally)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready());                        // [状態確認] - 通知を受け取るソケットを準備できること。
    g_on_run_action = []() { wait_repeatedly(100, 100); }; // [状態] - on_run は停止要求が届くまで待つ。

    // Pre-Assert
    allow_any_trace();
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_ERROR, _,
                                                    HasSubstr("イベント ループがエラーで終了したため")))
        .Times(1); // [Pre-Assert確認_異常系] - イベント ループの異常終了を示す ERROR トレースが 1 回出力されること。
    // [Pre-Assert確認_異常系] - sd_event_loop() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_loop() から -EIO を返す。
    EXPECT_CALL(mock_systemd_, sd_event_loop(_, _, _, _)).WillOnce(Return(-EIO));

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    ASSERT_EQ(3U, g_run_calls.size());    // [確認_異常系] - g_run_calls.size() の戻り値が 3U であること。
    EXPECT_EQ("on_run", g_run_calls[1]);  // [確認_異常系] - g_run_calls[1] が "on_run" であること。
    EXPECT_EQ("on_stop", g_run_calls[2]); // [確認_異常系] - g_run_calls[2] が "on_stop" であること。
}

// on_run が cplat_service_wait_for_stop() を繰り返している間は WATCHDOG=1 を送ることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_sends_watchdog_while_on_run_waits)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready());                // [状態確認] - 通知を受け取るソケットを準備できること。
    (void)::setenv("WATCHDOG_USEC", "2000000", 1); // [状態] - watchdog の期限を 2 [s] (確認周期 500 [ms]) とする。
    // [状態] - on_run は、WATCHDOG=1 が届くまで、cplat_service_wait_for_stop(100) を最大 100 回繰り返す。
    g_on_run_action = [&notify]()
    {
        for (int i = 0; (i < 100) && (count_of(notify.receive_all(), "WATCHDOG=1") == 0); i++)
        {
            wait_repeatedly(100, 1);
        }
    };

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    int ready_index = index_of(messages, "READY=1");
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    ASSERT_NE(-1, ready_index);      // [確認_正常系] - READY=1 が届くこと。
    // [確認_正常系] - READY=1 の後に WATCHDOG=1 が届くこと。
    EXPECT_NE(-1, index_of(messages, "WATCHDOG=1", static_cast<size_t>(ready_index)));
}

// on_run が cplat_service_wait_for_stop() を呼ばずに止まっている間は WATCHDOG=1 を送らず WARNING を 1 回出すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_does_not_send_watchdog_while_on_run_is_blocked)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready());                // [状態確認] - 通知を受け取るソケットを準備できること。
    (void)::setenv("WATCHDOG_USEC", "2000000", 1); // [状態] - watchdog の期限を 2 [s] とする。
    std::atomic<bool> is_warned(false);
    // [状態] - on_run は、WARNING トレースが出力されるまで、待機 API を呼ばずに最長 10 [s] 止まる。
    g_on_run_action = [&is_warned]() { block_until_set(is_warned); };

    // Pre-Assert
    allow_any_trace();
    // [Pre-Assert確認_異常系] - cplat_tracer_write_with_source() が CPLAT_TRACE_LEVEL_WARNING、"WATCHDOG=1 を送りません" を含む文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_write_with_source() から、is_warned を true に設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_write_with_source(_, CPLAT_TRACE_LEVEL_WARNING, _, _, _,
                                                            HasSubstr("WATCHDOG=1 を送りません")))
        .WillOnce(
            [&is_warned]() -> int
            {
                is_warned = true;
                return CPLAT_OK;
            });

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, count_of(messages, "WATCHDOG=1")); // [確認_異常系] - WATCHDOG=1 が届かないこと。
}

// 動作中の段階の外 (on_start と on_stop の実行中) は WATCHDOG=1 を送らないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_does_not_send_watchdog_outside_running)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready());                // [状態確認] - 通知を受け取るソケットを準備できること。
    (void)::setenv("WATCHDOG_USEC", "2000000", 1); // [状態] - watchdog の期限を 2 [s] とする。
    g_on_start_action = []() { sleep_ms(1500); };  // [状態] - on_start は 1500 [ms] 止まる。
    g_on_stop_action = []() { sleep_ms(1500); };   // [状態] - on_stop は 1500 [ms] 止まる。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    int ready_index = index_of(messages, "READY=1");
    int stopping_index = index_of(messages, "STOPPING=1");
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    ASSERT_NE(-1, ready_index);      // [確認_正常系] - READY=1 が届くこと。
    ASSERT_NE(-1, stopping_index);   // [確認_正常系] - STOPPING=1 が届くこと。
    // [確認_正常系] - READY=1 の前に WATCHDOG=1 が届かないこと。
    EXPECT_EQ(-1, index_of(std::vector<std::string>(messages.begin(), messages.begin() + ready_index), "WATCHDOG=1"));
    // [確認_正常系] - STOPPING=1 の後に WATCHDOG=1 が届かないこと。
    EXPECT_EQ(-1, index_of(messages, "WATCHDOG=1", static_cast<size_t>(stopping_index)));
}

// 停止の時にイベント監視スレッドが時間内に終了しない場合に資源を解放せずに異常終了することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_aborts_when_events_thread_does_not_stop)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ON_CALL(mock_cplat_, cplat_thread_join(_, _))
        .WillByDefault(Return(CPLAT_ERR_TIMEOUT)); // [状態] - イベント監視スレッドが時間内に終了しない状態とする。
    ON_CALL(mock_cplat_, cplat_thread_detach(_))
        .WillByDefault(
            [](cplat_thread *)
            {
                g_detach_calls++;
            }); // [状態] - cplat_thread_detach() から、g_detach_calls を加算して戻るように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_close(_, _))
        .WillByDefault(
            [](int fd, cplat_error *detail_out) -> int
            {
                g_close_calls++;
                return delegate_real_cplat_close(fd, detail_out);
            }); // [状態] - cplat_close() から、g_close_calls を加算し、製品 (prod) の処理へ委譲するように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_abort_at(_, _, _, _, _))
        .WillByDefault(
            [](cplat_abort_kind, const char *, const char *, int, const char *func)
            {
                (void)std::fprintf(stderr, "aborted in %s detach=%d close=%d\n", func, g_detach_calls.load(),
                                   g_close_calls.load());
                (void)std::fflush(stderr);
                std::_Exit(3);
            }); // [状態] - cplat_abort_at() から、g_detach_calls と g_close_calls の値を標準エラーへ出力し、std::_Exit(3) でプロセスを終了するように既定動作を設定する。

    // Pre-Assert

    // Act
    // Assert
    // [確認_異常系] - cplat_internal_service_linux_events_stop() から異常終了し "detach=0 close=0" であること。
    EXPECT_DEATH((void)cplat_internal_service_os_run(&def, &exit_code),
                 "aborted in cplat_internal_service_linux_events_stop detach=0 close=0");
}

// on_start の実行中の SIGHUP は配送せず on_run の実行中の SIGHUP だけを on_reload へ配送することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, reload_is_dispatched_only_while_running)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(true);
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    int reload_count_after_start = -1;
    g_on_start_action = [&reload_count_after_start]()
    {
        (void)::kill(::getpid(), SIGHUP);
        sleep_ms(300);
        reload_count_after_start = g_reload_count.load();
    };
    g_on_run_action = []()
    {
        (void)::kill(::getpid(), SIGHUP);
        for (int i = 0; (i < 100) && (g_reload_count.load() == 0); i++)
        {
            (void)cplat_service_wait_for_stop(cplat_test_timespan_from_milliseconds(100));
        }
    };

    // Pre-Assert

    // Act
    int actual_ret = cplat_internal_service_os_run(
        &def, &exit_code); // [手順] - on_reload がある定義で cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    int reloading_index = index_of(messages, "RELOADING=1");
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - on_start 実行中の SIGHUP では on_reload が呼ばれないこと。
    EXPECT_EQ(0, reload_count_after_start);
    EXPECT_EQ(1, g_reload_count.load()); // [確認_正常系] - on_reload が 1 回だけ呼ばれること。
    ASSERT_NE(-1, reloading_index);      // [確認_正常系] - RELOADING=1 が届くこと。
    // [確認_正常系] - RELOADING=1 の後に READY=1 が届くこと。
    EXPECT_NE(-1, index_of(messages, "READY=1", static_cast<size_t>(reloading_index)));
}

// 停止段階への遷移を待っていた watchdog が遷移後に WATCHDOG=1 を送らないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, watchdog_is_not_sent_after_stopping)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    g_on_run_action = []()
    {
        (void)cplat_service_wait_for_stop(cplat_test_timespan_from_milliseconds(1));
        cplat_internal_service_linux_events_notify_lock();
        g_track_watchdog_lock = 1;
        std::thread watchdog_thread(
            []()
            {
                test_svc_linux_events_run_watchdog_timer();
                g_watchdog_finished = 1;
            });
        const auto limit = std::chrono::steady_clock::now() + std::chrono::seconds(10);
        while ((g_watchdog_lock_attempted.load() == 0) && (std::chrono::steady_clock::now() < limit))
        {
            std::this_thread::yield();
        }
        g_watchdog_waited_for_lock =
            (g_watchdog_lock_attempted.load() != 0) && (g_watchdog_finished.load() == 0) ? 1 : 0;
        cplat_internal_service_linux_events_enter_stopping();
        g_track_watchdog_lock = 0;
        cplat_internal_service_linux_events_notify_unlock();
        watchdog_thread.join();
    };
    ON_CALL(mock_systemd_, sd_event_now(_, _, _, _, _, _))
        .WillByDefault(Return(0)); // [状態] - 現在の時刻を取得できる状態とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sd_event_source_set_time() が nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_source_set_time() から 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_event_source_set_time(_, _, _, testing::IsNull(), _)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - sd_event_source_set_enabled() が nullptr を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_source_set_enabled() から 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_event_source_set_enabled(_, _, _, testing::IsNull(), SD_EVENT_ONESHOT))
        .WillOnce(Return(0));

    // Act
    int actual_ret = cplat_internal_service_os_run(
        &def, &exit_code); // [手順] - watchdog の競合を作って cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_watchdog_waited_for_lock);       // [確認_正常系] - watchdog が通知ロックを待つこと。
    EXPECT_EQ(1, g_watchdog_finished.load());       // [確認_正常系] - ロック解放後に watchdog callback が終了すること。
    EXPECT_EQ(0, count_of(messages, "WATCHDOG=1")); // [確認_正常系] - 停止段階の後に WATCHDOG=1 が届かないこと。
}

// 通知ロックの生成に失敗した場合はイベント監視スレッドとサービスを開始しないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, notification_lock_creation_failure_fails_run_service)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    allow_any_trace();

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_local_lock_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_create() から CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat_, cplat_local_lock_create(_)).WillOnce(Return(CPLAT_ERR_OUT_OF_MEMORY));
    EXPECT_CALL(mock_cplat_, cplat_thread_create(_, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_thread_create() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_service_os_run(
        &def, &exit_code); // [手順] - 通知ロック生成を失敗させて cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(0, count_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
    EXPECT_TRUE(g_run_calls.empty());            // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
}

// 動作中の段階でだけ OS イベントを on_event へ配送することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, event_is_not_dispatched_outside_running)
{
    // Arrange
    cplat_service_definition def = make_run_def(false, true);
    cplat_service_event_info info = {};
    info.type = CPLAT_SERVICE_EVENT_POWER_SUSPEND;
    test_svc_linux_events_set_definition(&def);

    // Pre-Assert

    // Act
    test_svc_linux_events_set_phase(0);
    test_svc_linux_events_dispatch_event(&info); // [手順] - 起動中段階で配送関数を呼び出す。
    size_t count_while_starting = g_dispatched_events.size();
    test_svc_linux_events_set_phase(1);
    test_svc_linux_events_dispatch_event(&info); // [手順] - 動作中段階で配送関数を呼び出す。
    size_t count_while_running = g_dispatched_events.size();
    test_svc_linux_events_set_phase(2);
    test_svc_linux_events_dispatch_event(&info); // [手順] - 停止中段階で配送関数を呼び出す。
    size_t count_while_stopping = g_dispatched_events.size();

    // Assert
    EXPECT_EQ(0U, count_while_starting); // [確認_正常系] - 起動中段階では on_event が呼ばれないこと。
    EXPECT_EQ(1U, count_while_running);  // [確認_正常系] - 動作中段階では on_event が 1 回呼ばれること。
    EXPECT_EQ(1U, count_while_stopping); // [確認_正常系] - 停止中段階では on_event が呼ばれないこと。

    // Cleanup
    test_svc_linux_events_set_phase(0);
    test_svc_linux_events_set_definition(nullptr);
}

// on_reload がない場合に SIGHUP でプロセスが終了せず WARNING トレースを出すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, sighup_without_on_reload_is_traced)
{
    // Arrange
    cplat_service_definition def = make_run_def(false);
    int exit_code = -1;
    std::atomic<bool> is_warned(false);
    // [状態] - on_run は、SIGHUP を送った後、WARNING トレースが出力されるまで、待機 API を呼ばずに最長 10 [s] 止まる。
    g_on_run_action = [&is_warned]()
    {
        (void)::kill(::getpid(), SIGHUP);
        block_until_set(is_warned);
    };

    // Pre-Assert
    allow_any_trace();
    // [Pre-Assert確認_異常系] - cplat_tracer_write_with_source() が CPLAT_TRACE_LEVEL_WARNING、"SIGHUP を無視します" を含む文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_write_with_source() から、is_warned を true に設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_write_with_source(_, CPLAT_TRACE_LEVEL_WARNING, _, _, _, HasSubstr("SIGHUP を無視します")))
        .WillOnce(
            [&is_warned]() -> int
            {
                is_warned = true;
                return CPLAT_OK;
            });

    // Act
    int actual_ret = cplat_internal_service_os_run(
        &def, &exit_code); // [手順] - on_reload が nullptr の定義で cplat_internal_service_os_run() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
}

// SIGHUP の受信を登録できない場合に on_start を呼ばず CPLAT_ERR_UNKNOWN を返すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_sighup_source_cannot_be_registered)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。

    // Pre-Assert
    allow_any_trace();
    expect_start_failure_trace();
    // [Pre-Assert確認_異常系] - sd_event_add_signal() が SIGHUP を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_add_signal() から -ENOMEM を返す。
    EXPECT_CALL(mock_systemd_, sd_event_add_signal(_, _, _, _, _, SIGHUP, _, _)).WillOnce(Return(-ENOMEM));

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_TRUE(g_run_calls.empty());             // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
    EXPECT_EQ(-1, index_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
}

// SIGHUP がブロックされていない場合に実物の sd_event_add_signal() が起動を失敗させることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, run_service_fails_when_sighup_is_not_blocked)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = 99;
    sigset_t unblock_set;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - notify.is_ready() の戻り値が true であること。
    // [状態] - シグナル集合を空にする。
    // [状態確認] - sigemptyset() の戻り値が 0 であること。
    ASSERT_EQ(0, ::sigemptyset(&unblock_set));
    // [状態] - シグナル集合に SIGHUP を加える。
    // [状態確認] - sigaddset() の戻り値が 0 であること。
    ASSERT_EQ(0, ::sigaddset(&unblock_set, SIGHUP));
    // [状態] - SIGHUP のブロックを外す。
    // [状態確認] - pthread_sigmask() の戻り値が 0 であること。
    ASSERT_EQ(0, ::pthread_sigmask(SIG_UNBLOCK, &unblock_set, nullptr));

    // Pre-Assert
    allow_any_trace();
    expect_start_failure_trace();

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    // [確認_異常系] - cplat_internal_service_os_run() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_TRUE(g_run_calls.empty());             // [確認_異常系] - g_run_calls.empty() の戻り値が true であること。
    EXPECT_EQ(-1, index_of(messages, "READY=1")); // [確認_異常系] - READY=1 が届かないこと。
}

// 停止の処理の後の SIGHUP でプロセスが終了せずシグナルが保留されることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, sighup_after_stop_does_not_terminate_process)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    int exit_code = -1;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_internal_service_os_run(&def, &exit_code); // [手順] - cplat_internal_service_os_run() を呼び出す。
    // [手順] - 停止後にプロセス宛てへ SIGHUP を送る。
    // [状態確認] - kill() の戻り値が 0 であること。
    ASSERT_EQ(0, ::kill(::getpid(), SIGHUP));
    sigset_t pending;
    // [手順] - 保留中のシグナルを読む。
    // [状態確認] - sigpending() の戻り値が 0 であること。
    ASSERT_EQ(0, ::sigpending(&pending));

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, ::sigismember(&pending, SIGHUP)); // [確認_正常系] - SIGHUP が保留のままであること。
}

/* ============================================================
 *  logind D-Bus inhibitor lock のテスト
 * ============================================================ */

// 要求メッセージの作成に失敗した場合に作成済みメッセージを 1 回だけ解放することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, build_inhibit_message_cleans_partial_message)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    prevent_real_dbus(mock_systemd_);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_bus_message_new_method_call() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_new_method_call() から -ENOMEM を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _)).WillOnce(Return(-ENOMEM));
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_message_unref() が呼び出されないこと。

    // Act
    void *message = k_dummy_message;
    int actual_ret = test_svc_linux_events_build_inhibit_message("sleep", &message); // [手順] - 要求メッセージを作る。

    // Assert
    EXPECT_EQ(-ENOMEM, actual_ret); // [確認_異常系] - 戻り値が -ENOMEM であること。
    EXPECT_EQ(nullptr, message);    // [確認_異常系] - message が nullptr であること。
    // [確認_異常系] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));

    for (int fail_at = 0; fail_at < 4; fail_at++)
    {
        // Arrange_2
        int seen = 0;
        prevent_real_dbus(mock_systemd_);

        // Pre-Assert_2
        // [Pre-Assert確認_異常系 回数=4] - sd_bus_message_new_method_call() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_new_method_call() から、要求メッセージに k_dummy_message を設定して 0 を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(k_dummy_message), Return(0)));
        // [Pre-Assert確認_異常系 回数=4] - k_dummy_message、's' を指定して sd_bus_message_append_basic() が fail_at + 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_append_basic() から、fail_at 番目の呼び出しで -EINVAL、それ以外で 0 を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_append_basic(_, _, _, k_dummy_message, 's', _))
            .Times(fail_at + 1)
            .WillRepeatedly(
                [&seen, &fail_at](const char *, const int, const char *, sd_bus_message *, char, const void *) -> int
                {
                    int current = seen;
                    seen++;
                    return (current == fail_at) ? -EINVAL : 0;
                });
        // [Pre-Assert確認_異常系 回数=4] - k_dummy_message を指定して sd_bus_message_unref() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, k_dummy_message)).WillOnce(Return(nullptr));

        // Act_2
        message = k_dummy_message;
        actual_ret = test_svc_linux_events_build_inhibit_message("sleep", &message);

        // Assert_2
        EXPECT_EQ(-EINVAL, actual_ret); // [確認_異常系] - append 失敗時の戻り値が -EINVAL であること。
        EXPECT_EQ(nullptr, message);    // [確認_異常系] - append 失敗時の message が nullptr であること。
        // [確認_異常系 回数=4] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
    }

    // Cleanup
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// 起動時の同期呼び出しが成功と失敗のすべての経路で資源を 1 回解放することの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, startup_sync_call_cleans_resources_on_all_results)
{
    // Arrange
    NiceMock<Mock_fcntl> mock_fcntl;
    cplat_service_definition def = make_run_def();
    int pipe_fd[2] = {-1, -1};
    ASSERT_EQ(0, ::pipe(pipe_fd)); // [状態確認] - パイプを開けること。
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    const int call_results[] = {-EIO, -ETIMEDOUT};
    for (int call_result : call_results)
    {
        // Pre-Assert
        expect_inhibit_message_built(mock_systemd_);
        // [Pre-Assert確認_異常系 回数=2] - k_dummy_bus、k_dummy_message、k_inhibit_timeout_usec を指定して sd_bus_call() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_call() から、応答に k_dummy_reply を設定して call_result を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_call(_, _, _, k_dummy_bus, k_dummy_message, k_inhibit_timeout_usec, _, _))
            .WillOnce(DoAll(SetArgPointee<7>(k_dummy_reply), Return(call_result)));
        EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - sd_bus_message_read_basic() が呼び出されないこと。
        EXPECT_CALL(mock_fcntl, fcntl(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - fcntl() が呼び出されないこと。
        // [Pre-Assert確認_異常系 回数=2] - sd_bus_message_unref() が 2 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _)).Times(2).WillRepeatedly(Return(nullptr));
        EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
            .Times(1); // [Pre-Assert確認_異常系 回数=2] - sd_bus_error_free() が 1 回呼び出されること。
        EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("inhibitor lock")))
            .Times(
                1); // [Pre-Assert確認_異常系 回数=2] - CPLAT_TRACE_LEVEL_WARNING、"inhibitor lock" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

        // Act
        test_svc_linux_events_acquire_inhibit_sync(0); // [手順] - sleep の lock を同期で取得する。

        // Assert
        EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0)); // [確認_異常系] - fd が -1 のままであること。
        // [確認_異常系 回数=2] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
        // [確認_異常系 回数=2] - mock_fcntl を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_fcntl));
        // [確認_異常系 回数=2] - mock_cplat_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat_));
        prevent_real_dbus(mock_systemd_);
        allow_any_trace();
    }

    const int read_results[] = {-EINVAL, 0};
    for (int read_result : read_results)
    {
        // Pre-Assert_2
        expect_inhibit_message_built(mock_systemd_);
        // [Pre-Assert確認_異常系 回数=2] - k_inhibit_timeout_usec を指定して sd_bus_call() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_call() から、応答に k_dummy_reply を設定して 0 を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_call(_, _, _, _, _, k_inhibit_timeout_usec, _, _))
            .WillOnce(DoAll(SetArgPointee<7>(k_dummy_reply), Return(0)));
        // [Pre-Assert確認_異常系 回数=2] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に -1 を書き込んで read_result を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
            .WillOnce([read_result](const char *, const int, const char *, sd_bus_message *message, char type,
                                    void *out) -> int
                      { return read_basic_writes_fd(message, type, out, -1, read_result); });
        EXPECT_CALL(mock_fcntl, fcntl(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - fcntl() が呼び出されないこと。
        // [Pre-Assert確認_異常系 回数=2] - sd_bus_message_unref() が 2 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _)).Times(2).WillRepeatedly(Return(nullptr));
        EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
            .Times(1); // [Pre-Assert確認_異常系 回数=2] - sd_bus_error_free() が 1 回呼び出されること。
        EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("inhibitor lock")))
            .Times(
                1); // [Pre-Assert確認_異常系 回数=2] - CPLAT_TRACE_LEVEL_WARNING、"inhibitor lock" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

        // Act_2
        test_svc_linux_events_acquire_inhibit_sync(0);

        // Assert_2
        EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0)); // [確認_異常系] - 読み取り失敗時の fd が -1 であること。
        // [確認_異常系 回数=2] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
        // [確認_異常系 回数=2] - mock_fcntl を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_fcntl));
        // [確認_異常系 回数=2] - mock_cplat_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat_));
        prevent_real_dbus(mock_systemd_);
        allow_any_trace();
    }

    // Pre-Assert_3
    expect_inhibit_message_built(mock_systemd_);
    // [Pre-Assert確認_異常系] - k_inhibit_timeout_usec を指定して sd_bus_call() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_call() から、応答に k_dummy_reply を設定して 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_call(_, _, _, _, _, k_inhibit_timeout_usec, _, _))
        .WillOnce(DoAll(SetArgPointee<7>(k_dummy_reply), Return(0)));
    // [Pre-Assert確認_異常系] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に pipe_fd[0] を書き込んで 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
        .WillOnce(
            [&pipe_fd](const char *, const int, const char *, sd_bus_message *message, char type,
                       void *out) -> int { return read_basic_writes_fd(message, type, out, pipe_fd[0], 1); });
    // [Pre-Assert確認_異常系] - pipe_fd[0]、F_DUPFD_CLOEXEC を指定して fcntl() が 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から -1 を返す。
    EXPECT_CALL(mock_fcntl, fcntl(_, _, _, pipe_fd[0], F_DUPFD_CLOEXEC, _)).WillOnce(Return(-1));
    // [Pre-Assert確認_異常系] - sd_bus_message_unref() が 2 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _)).Times(2).WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
        .Times(1); // [Pre-Assert確認_異常系] - sd_bus_error_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("inhibitor lock")))
        .Times(
            1); // [Pre-Assert確認_異常系] - CPLAT_TRACE_LEVEL_WARNING、"inhibitor lock" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

    // Act_3
    test_svc_linux_events_acquire_inhibit_sync(0);

    // Assert_3
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0)); // [確認_異常系] - fcntl() 失敗時の fd が -1 であること。
    // [確認_異常系] - 借用 fd が閉じられていないこと。
    EXPECT_NE(-1, delegate_real_fcntl(__FILE__, __LINE__, __func__, pipe_fd[0], F_GETFD, 0));
    // [確認_異常系] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
    // [確認_異常系] - mock_fcntl を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_fcntl));
    prevent_real_dbus(mock_systemd_);

    // Pre-Assert_4
    expect_inhibit_message_built(mock_systemd_);
    // [Pre-Assert確認_正常系] - k_inhibit_timeout_usec を指定して sd_bus_call() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_call() から、応答に k_dummy_reply を設定して 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_call(_, _, _, _, _, k_inhibit_timeout_usec, _, _))
        .WillOnce(DoAll(SetArgPointee<7>(k_dummy_reply), Return(0)));
    // [Pre-Assert確認_正常系] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に pipe_fd[0] を書き込んで 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
        .WillOnce(
            [&pipe_fd](const char *, const int, const char *, sd_bus_message *message, char type,
                       void *out) -> int { return read_basic_writes_fd(message, type, out, pipe_fd[0], 1); });
    // [Pre-Assert確認_正常系] - sd_bus_message_unref() が 2 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _)).Times(2).WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - sd_bus_error_free() が 1 回呼び出されること。

    // Act_4
    test_svc_linux_events_acquire_inhibit_sync(0);

    // Assert_4
    int stored_fd = test_svc_linux_events_inhibit_fd(0);
    int stored_flags = delegate_real_fcntl(__FILE__, __LINE__, __func__, stored_fd, F_GETFD, 0);
    EXPECT_GE(stored_fd, 3);                 // [確認_正常系] - 複製した fd が 3 以上であること。
    EXPECT_NE(pipe_fd[0], stored_fd);        // [確認_正常系] - 複製した fd が借用 fd と異なること。
    EXPECT_NE(0, stored_flags & FD_CLOEXEC); // [確認_正常系] - 複製した fd に FD_CLOEXEC が付くこと。
    // [確認_正常系] - 借用 fd が閉じられていないこと。
    EXPECT_NE(-1, delegate_real_fcntl(__FILE__, __LINE__, __func__, pipe_fd[0], F_GETFD, 0));

    // Cleanup
    (void)delegate_real_cplat_close(stored_fd, nullptr);
    (void)::close(pipe_fd[0]);
    (void)::close(pipe_fd[1]);
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// sleep の inhibit 要求に what、サービス名、理由、mode の文字列そのものを渡すことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, acquire_inhibit_sync_appends_string_values_in_order)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();
    std::vector<std::string> appended_values;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - k_dummy_bus を指定して sd_bus_message_new_method_call() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_new_method_call() から、要求メッセージに k_dummy_message を設定して 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, k_dummy_bus, _, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(k_dummy_message), Return(0)));
    // [Pre-Assert確認_正常系] - k_dummy_message、's' を指定して sd_bus_message_append_basic() が 4 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_append_basic() から、渡された文字列を std::string へ複製して記録し、0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_append_basic(_, _, _, k_dummy_message, 's', _))
        .Times(4)
        .WillRepeatedly(
            [&appended_values](const char *, const int, const char *, sd_bus_message *, char, const void *value) -> int
            {
                appended_values.push_back(std::string(static_cast<const char *>(value)));
                return 0;
            });
    // [Pre-Assert確認_正常系] - k_dummy_bus、k_dummy_message、k_inhibit_timeout_usec を指定して sd_bus_call() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_call() から、応答に k_dummy_reply を設定して -EIO を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_call(_, _, _, k_dummy_bus, k_dummy_message, k_inhibit_timeout_usec, _, _))
        .WillOnce(DoAll(SetArgPointee<7>(k_dummy_reply), Return(-EIO)));
    // [Pre-Assert確認_正常系] - sd_bus_message_unref() が 2 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _)).Times(2).WillRepeatedly(Return(nullptr));
    EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
        .Times(1); // [Pre-Assert確認_正常系] - sd_bus_error_free() が 1 回呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("inhibitor lock")))
        .Times(
            1); // [Pre-Assert確認_正常系] - CPLAT_TRACE_LEVEL_WARNING、"inhibitor lock" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

    // Act
    test_svc_linux_events_acquire_inhibit_sync(0); // [手順] - sleep の lock を同期で取得する。

    // Assert
    ASSERT_EQ(4u, appended_values.size());  // [確認_正常系] - 記録した文字列が 4 個であること。
    EXPECT_EQ("sleep", appended_values[0]); // [確認_正常系] - 1 番目の文字列が "sleep" であること。
    // [確認_正常系] - 2 番目の文字列がサービス定義の名前であること。
    EXPECT_EQ(std::string(def.name), appended_values[1]);
    EXPECT_FALSE(appended_values[2].empty()); // [確認_正常系] - 3 番目の理由の文字列が空でないこと。
    EXPECT_EQ("delay", appended_values[3]);   // [確認_正常系] - 4 番目の文字列が "delay" であること。
    // [確認_正常系] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
    // [確認_正常系] - mock_cplat_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat_));

    // Cleanup
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// 読み取りが 0 または負値のとき fcntl() を呼ばず fd を未取得のままにすることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, store_inhibit_fd_does_not_duplicate_failed_or_empty_read)
{
    // Arrange
    NiceMock<Mock_fcntl> mock_fcntl;
    test_svc_linux_events_reset_inhibit();
    prevent_real_dbus(mock_systemd_);
    const int read_results[] = {-EINVAL, 0};

    for (int read_result : read_results)
    {
        test_svc_linux_events_set_inhibit_fd(0, -1);

        // Pre-Assert
        // [Pre-Assert確認_異常系 回数=2] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に -1 を書き込んで read_result を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
            .WillOnce([read_result](const char *, const int, const char *, sd_bus_message *message, char type,
                                    void *out) -> int
                      { return read_basic_writes_fd(message, type, out, -1, read_result); });
        EXPECT_CALL(mock_fcntl, fcntl(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - fcntl() が呼び出されないこと。

        // Act
        int actual_ret = test_svc_linux_events_store_inhibit_fd(0, k_dummy_reply); // [手順] - fd の保存を呼ぶ。

        // Assert
        EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);           // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
        EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0)); // [確認_異常系] - fd が -1 のままであること。
        // [確認_異常系 回数=2] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
        // [確認_異常系 回数=2] - mock_fcntl を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_fcntl));
        prevent_real_dbus(mock_systemd_);
    }

    // Cleanup
    test_svc_linux_events_reset_inhibit();
}

// fcntl() が失敗した場合に借用 fd を閉じず lock を未取得のままにすることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, store_inhibit_fd_leaves_lock_unacquired_when_fcntl_fails)
{
    // Arrange
    NiceMock<Mock_fcntl> mock_fcntl;
    int pipe_fd[2] = {-1, -1};
    ASSERT_EQ(0, ::pipe(pipe_fd)); // [状態確認] - パイプを開けること。
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_inhibit_fd(0, -1);
    prevent_real_dbus(mock_systemd_);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に pipe_fd[0] を書き込んで 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
        .WillOnce(
            [&pipe_fd](const char *, const int, const char *, sd_bus_message *message, char type,
                       void *out) -> int { return read_basic_writes_fd(message, type, out, pipe_fd[0], 1); });
    // [Pre-Assert確認_異常系] - pipe_fd[0]、F_DUPFD_CLOEXEC を指定して fcntl() が 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から -1 を返す。
    EXPECT_CALL(mock_fcntl, fcntl(_, _, _, pipe_fd[0], F_DUPFD_CLOEXEC, _)).WillOnce(Return(-1));

    // Act
    int actual_ret = test_svc_linux_events_store_inhibit_fd(0, k_dummy_reply); // [手順] - fd の保存を呼ぶ。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);           // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0)); // [確認_異常系] - fd が -1 のままであること。
    // [確認_異常系] - 借用 fd が閉じられていないこと。
    EXPECT_NE(-1, delegate_real_fcntl(__FILE__, __LINE__, __func__, pipe_fd[0], F_GETFD, 0));

    // Cleanup
    (void)::close(pipe_fd[0]);
    (void)::close(pipe_fd[1]);
    test_svc_linux_events_reset_inhibit();
}

// 復帰時に明示した期限の非同期要求だけを行い応答前は fd を持たないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, resume_requests_inhibit_asynchronously_with_explicit_timeout)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    // Pre-Assert
    expect_inhibit_message_built(mock_systemd_);
    EXPECT_CALL(mock_systemd_, sd_bus_call(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - 同期の sd_bus_call() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - sd_bus_call_async() が 10 [s] の期限で 1 回呼び出されること。
    // [Pre-Assert手順] - slot を設定して 0 を返す。
    EXPECT_CALL(mock_systemd_,
                sd_bus_call_async(_, _, _, k_dummy_bus, _, k_dummy_message, _, _, k_inhibit_timeout_usec))
        .WillOnce(DoAll(SetArgPointee<4>(k_dummy_slot), Return(0)));
    // [Pre-Assert確認_正常系] - 要求メッセージを 1 回 unref すること。
    // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, k_dummy_message)).WillOnce(Return(nullptr));

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 復帰 (starting == 0) を処理する。

    // Assert
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));             // [確認_正常系] - 応答前の fd が -1 であること。
    EXPECT_EQ(k_dummy_slot, test_svc_linux_events_inhibit_slot(0)); // [確認_正常系] - 応答待ちの slot が残ること。

    // Cleanup
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// 正常な非同期応答で複製した fd を保持し借用した引数を解放しないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, inhibit_reply_stores_duplicated_fd)
{
    // Arrange
    int pipe_fd[2] = {-1, -1};
    sd_bus_error borrowed_error = SD_BUS_ERROR_NULL;
    ASSERT_EQ(0, ::pipe(pipe_fd)); // [状態確認] - パイプを開けること。
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
    test_svc_linux_events_set_inhibit_fd(0, -1);
    prevent_real_dbus(mock_systemd_);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - k_dummy_slot を指定して sd_bus_slot_unref() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_正常系] - k_dummy_reply、nullptr を指定して sd_bus_message_is_method_error() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_is_method_error() から 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_is_method_error(_, _, _, k_dummy_reply, nullptr)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に pipe_fd[0] を書き込んで 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
        .WillOnce(
            [&pipe_fd](const char *, const int, const char *, sd_bus_message *message, char type,
                       void *out) -> int { return read_basic_writes_fd(message, type, out, pipe_fd[0], 1); });
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - sd_bus_message_unref() が呼び出されないこと。
    EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - sd_bus_error_free() が呼び出されないこと。

    // Act
    int actual_ret = test_svc_linux_events_on_inhibit_reply(0, k_dummy_reply,
                                                            &borrowed_error); // [手順] - 正常応答のコールバックを呼ぶ。

    // Assert
    int stored_fd = test_svc_linux_events_inhibit_fd(0);
    int stored_flags = delegate_real_fcntl(__FILE__, __LINE__, __func__, stored_fd, F_GETFD, 0);
    EXPECT_EQ(0, actual_ret);                                  // [確認_正常系] - コールバックの戻り値が 0 であること。
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_正常系] - slot が nullptr であること。
    EXPECT_GE(stored_fd, 3);                                   // [確認_正常系] - 複製した fd が 3 以上であること。
    EXPECT_NE(pipe_fd[0], stored_fd);                          // [確認_正常系] - 複製した fd が借用 fd と異なること。
    EXPECT_NE(0, stored_flags & FD_CLOEXEC);                   // [確認_正常系] - 複製した fd に FD_CLOEXEC が付くこと。
    // [確認_正常系] - 借用 fd が閉じられていないこと。
    EXPECT_NE(-1, delegate_real_fcntl(__FILE__, __LINE__, __func__, pipe_fd[0], F_GETFD, 0));

    // Cleanup
    (void)delegate_real_cplat_close(stored_fd, nullptr);
    (void)::close(pipe_fd[0]);
    (void)::close(pipe_fd[1]);
    test_svc_linux_events_reset_inhibit();
}

// method error の応答で lock を未取得のままにし借用したエラーを解放しないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, inhibit_reply_error_leaves_lock_unacquired)
{
    // Arrange
    sd_bus_error borrowed_error = SD_BUS_ERROR_NULL;
    borrowed_error.name = "org.freedesktop.DBus.Error.NoReply";
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
    test_svc_linux_events_set_inhibit_fd(0, -1);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    // Pre-Assert
    // [Pre-Assert確認_異常系] - k_dummy_slot を指定して sd_bus_slot_unref() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - k_dummy_reply、nullptr を指定して sd_bus_message_is_method_error() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_is_method_error() から 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_is_method_error(_, _, _, k_dummy_reply, nullptr)).WillOnce(Return(1));
    // [Pre-Assert確認_異常系] - k_dummy_reply を指定して sd_bus_message_get_error() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_get_error() から &borrowed_error を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_get_error(_, _, _, k_dummy_reply)).WillOnce(Return(&borrowed_error));
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_message_unref() が呼び出されないこと。
    EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_error_free() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("応答がエラーです")))
        .Times(
            1); // [Pre-Assert確認_異常系] - CPLAT_TRACE_LEVEL_WARNING、"応答がエラーです" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

    // Act
    int actual_ret = test_svc_linux_events_on_inhibit_reply(
        0, k_dummy_reply, &borrowed_error); // [手順] - method error のコールバックを呼ぶ。

    // Assert
    EXPECT_EQ(0, actual_ret);                                  // [確認_異常系] - コールバックの戻り値が 0 であること。
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_異常系] - fd が -1 のままであること。
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - slot が nullptr であること。

    // Cleanup
    test_svc_linux_events_reset_inhibit();
}

// 非同期応答の読み取りと fcntl() の失敗で slot を解除し lock を未取得のままにすることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, inhibit_reply_read_and_fcntl_failures_release_slot)
{
    // Arrange
    NiceMock<Mock_fcntl> mock_fcntl;
    int pipe_fd[2] = {-1, -1};
    sd_bus_error borrowed_error = SD_BUS_ERROR_NULL;
    ASSERT_EQ(0, ::pipe(pipe_fd)); // [状態確認] - パイプを開けること。
    test_svc_linux_events_reset_inhibit();
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    const int read_results[] = {-EINVAL, 0};
    for (int read_result : read_results)
    {
        test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
        test_svc_linux_events_set_inhibit_fd(0, -1);

        // Pre-Assert
        // [Pre-Assert確認_異常系 回数=2] - k_dummy_slot を指定して sd_bus_slot_unref() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
        // [Pre-Assert確認_異常系 回数=2] - k_dummy_reply、nullptr を指定して sd_bus_message_is_method_error() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_is_method_error() から 0 を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_is_method_error(_, _, _, k_dummy_reply, nullptr)).WillOnce(Return(0));
        // [Pre-Assert確認_異常系 回数=2] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に -1 を書き込んで read_result を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
            .WillOnce([read_result](const char *, const int, const char *, sd_bus_message *message, char type,
                                    void *out) -> int
                      { return read_basic_writes_fd(message, type, out, -1, read_result); });
        EXPECT_CALL(mock_fcntl, fcntl(_, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - fcntl() が呼び出されないこと。
        EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - sd_bus_message_unref() が呼び出されないこと。
        EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=2] - sd_bus_error_free() が呼び出されないこと。
        EXPECT_CALL(mock_cplat_,
                    cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("fd を保存できませんでした")))
            .Times(
                1); // [Pre-Assert確認_異常系 回数=2] - CPLAT_TRACE_LEVEL_WARNING、"fd を保存できませんでした" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

        // Act
        int actual_ret = test_svc_linux_events_on_inhibit_reply(0, k_dummy_reply, &borrowed_error);

        // Assert
        EXPECT_EQ(0, actual_ret);                           // [確認_異常系] - コールバックの戻り値が 0 であること。
        EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0)); // [確認_異常系] - fd が -1 のままであること。
        EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - slot が nullptr であること。
        // [確認_異常系 回数=2] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
        // [確認_異常系 回数=2] - mock_fcntl を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_fcntl));
        // [確認_異常系 回数=2] - mock_cplat_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat_));
        prevent_real_dbus(mock_systemd_);
        allow_any_trace();
    }

    // Arrange_2
    test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
    test_svc_linux_events_set_inhibit_fd(0, -1);

    // Pre-Assert_2
    // [Pre-Assert確認_異常系] - k_dummy_slot を指定して sd_bus_slot_unref() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - k_dummy_reply、nullptr を指定して sd_bus_message_is_method_error() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_is_method_error() から 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_is_method_error(_, _, _, k_dummy_reply, nullptr)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - k_dummy_reply、'h' を指定して sd_bus_message_read_basic() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_read_basic() から、fd に pipe_fd[0] を書き込んで 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_reply, 'h', _))
        .WillOnce(
            [&pipe_fd](const char *, const int, const char *, sd_bus_message *message, char type,
                       void *out) -> int { return read_basic_writes_fd(message, type, out, pipe_fd[0], 1); });
    // [Pre-Assert確認_異常系] - pipe_fd[0]、F_DUPFD_CLOEXEC を指定して fcntl() が 1 回呼び出されること。
    // [Pre-Assert手順] - fcntl() から -1 を返す。
    EXPECT_CALL(mock_fcntl, fcntl(_, _, _, pipe_fd[0], F_DUPFD_CLOEXEC, _)).WillOnce(Return(-1));
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_message_unref() が呼び出されないこと。
    EXPECT_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_error_free() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("fd を保存できませんでした")))
        .Times(
            1); // [Pre-Assert確認_異常系] - CPLAT_TRACE_LEVEL_WARNING、"fd を保存できませんでした" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

    // Act_2
    int actual_ret = test_svc_linux_events_on_inhibit_reply(
        0, k_dummy_reply, &borrowed_error); // [手順] - 複製に失敗する応答のコールバックを呼ぶ。

    // Assert_2
    EXPECT_EQ(0, actual_ret);                                  // [確認_異常系] - コールバックの戻り値が 0 であること。
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_異常系] - fd が -1 のままであること。
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - slot が nullptr であること。
    // [確認_異常系] - 借用 fd が閉じられていないこと。
    EXPECT_NE(-1, delegate_real_fcntl(__FILE__, __LINE__, __func__, pipe_fd[0], F_GETFD, 0));

    // Cleanup
    (void)::close(pipe_fd[0]);
    (void)::close(pipe_fd[1]);
    test_svc_linux_events_reset_inhibit();
}

// 非同期要求の作成と登録が失敗した場合に message と slot を残さないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, inhibit_request_failure_leaves_no_slot)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    // Pre-Assert
    // [Pre-Assert確認_異常系] - sd_bus_message_new_method_call() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_new_method_call() から、要求メッセージに k_dummy_message を設定して -ENOMEM を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<4>(k_dummy_message), Return(-ENOMEM)));
    // [Pre-Assert確認_異常系] - k_dummy_message を指定して sd_bus_message_unref() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, k_dummy_message)).WillOnce(Return(nullptr));
    EXPECT_CALL(mock_systemd_, sd_bus_call_async(_, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_call_async() が呼び出されないこと。
    EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_bus_slot_unref() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("要求の作成に失敗しました")))
        .Times(
            1); // [Pre-Assert確認_異常系] - CPLAT_TRACE_LEVEL_WARNING、"要求の作成に失敗しました" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

    // Act
    test_svc_linux_events_request_inhibit_async(0); // [手順] - sleep の lock を非同期で要求する。

    // Assert
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_異常系] - fd が -1 のままであること。
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - slot が nullptr であること。
    // [確認_異常系] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
    // [確認_異常系] - mock_cplat_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
    ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat_));
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    for (int fail_at = 0; fail_at < 4; fail_at++)
    {
        // Arrange_2
        int seen = 0;

        // Pre-Assert_2
        // [Pre-Assert確認_異常系 回数=4] - sd_bus_message_new_method_call() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_new_method_call() から、要求メッセージに k_dummy_message を設定して 0 を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _))
            .WillOnce(DoAll(SetArgPointee<4>(k_dummy_message), Return(0)));
        // [Pre-Assert確認_異常系 回数=4] - k_dummy_message、's' を指定して sd_bus_message_append_basic() が fail_at + 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_append_basic() から、fail_at 番目の呼び出しで -EINVAL、それ以外で 0 を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_append_basic(_, _, _, k_dummy_message, 's', _))
            .Times(fail_at + 1)
            .WillRepeatedly(
                [&seen, &fail_at](const char *, const int, const char *, sd_bus_message *, char, const void *) -> int
                {
                    int current = seen;
                    seen++;
                    return (current == fail_at) ? -EINVAL : 0;
                });
        // [Pre-Assert確認_異常系 回数=4] - k_dummy_message を指定して sd_bus_message_unref() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, k_dummy_message)).WillOnce(Return(nullptr));
        EXPECT_CALL(mock_systemd_, sd_bus_call_async(_, _, _, _, _, _, _, _, _))
            .Times(0); // [Pre-Assert確認_異常系 回数=4] - sd_bus_call_async() が呼び出されないこと。
        EXPECT_CALL(mock_cplat_,
                    cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("要求の作成に失敗しました")))
            .Times(
                1); // [Pre-Assert確認_異常系 回数=4] - CPLAT_TRACE_LEVEL_WARNING、"要求の作成に失敗しました" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

        // Act_2
        test_svc_linux_events_request_inhibit_async(0);

        // Assert_2
        EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_異常系] - fd が -1 のままであること。
        EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - slot が nullptr であること。
        // [確認_異常系 回数=4] - mock_systemd_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_systemd_));
        // [確認_異常系 回数=4] - mock_cplat_ を指定した testing::Mock::VerifyAndClearExpectations() の戻り値が true であること。(設定した呼び出し期待が満たされたことの確認)
        ASSERT_TRUE(testing::Mock::VerifyAndClearExpectations(&mock_cplat_));
        prevent_real_dbus(mock_systemd_);
        allow_any_trace();
    }

    // Pre-Assert_3
    {
        InSequence sequence;
        expect_inhibit_message_built(mock_systemd_);
        // [Pre-Assert確認_異常系] - k_dummy_bus、k_dummy_message、k_inhibit_timeout_usec を指定して sd_bus_call_async() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_call_async() から、slot に k_dummy_slot を設定して -ENOMEM を返す。
        EXPECT_CALL(mock_systemd_,
                    sd_bus_call_async(_, _, _, k_dummy_bus, _, k_dummy_message, _, _, k_inhibit_timeout_usec))
            .WillOnce(DoAll(SetArgPointee<4>(k_dummy_slot), Return(-ENOMEM)));
        // [Pre-Assert確認_異常系] - k_dummy_message を指定して sd_bus_message_unref() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_message_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, k_dummy_message)).WillOnce(Return(nullptr));
        // [Pre-Assert確認_異常系] - k_dummy_slot を指定して sd_bus_slot_unref() が 1 回呼び出されること。
        // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
    }
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _, HasSubstr("非同期の要求に失敗しました")))
        .Times(
            1); // [Pre-Assert確認_異常系] - CPLAT_TRACE_LEVEL_WARNING、"非同期の要求に失敗しました" を含む文字列を指定して cplat_tracer_writef_at() が 1 回呼び出されること。

    // Act_3
    test_svc_linux_events_request_inhibit_async(0);

    // Assert_3
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_異常系] - fd が -1 のままであること。
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - slot が nullptr であること。

    // Cleanup
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// サスペンド開始で応答待ちの slot を解除しその後にコールバックを実行しないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, suspend_start_cancels_pending_request_without_callback)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
    test_svc_linux_events_set_inhibit_fd(0, -1);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    // Pre-Assert
    // [Pre-Assert確認_正常系] - k_dummy_slot を指定して sd_bus_slot_unref() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
    EXPECT_CALL(mock_systemd_, sd_bus_message_is_method_error(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - sd_bus_message_is_method_error() が呼び出されないこと。
    EXPECT_CALL(mock_systemd_, sd_bus_call_async(_, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - sd_bus_call_async() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_, cplat_close(_, _))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_close() が呼び出されないこと。

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - サスペンド開始 (starting != 0) を処理する。

    // Assert
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_正常系] - slot が nullptr であること。
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_正常系] - fd が -1 のままであること。

    // Cleanup
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// 応答待ちまたは fd 取得済みのとき復帰を繰り返しても要求を重ねないことの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, inhibit_request_is_not_duplicated)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_bus(k_dummy_bus);
    test_svc_linux_events_set_definition(&def);
    test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
    test_svc_linux_events_set_inhibit_fd(0, -1);
    prevent_real_dbus(mock_systemd_);
    allow_any_trace();

    // Pre-Assert
    EXPECT_CALL(mock_systemd_, sd_bus_call_async(_, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - sd_bus_call_async() が呼び出されないこと。
    EXPECT_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - sd_bus_message_new_method_call() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_, cplat_close(_, _))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_close() が呼び出されないこと。

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 応答待ちのまま復帰 (starting == 0) を処理する。

    // Assert
    EXPECT_EQ(k_dummy_slot, test_svc_linux_events_inhibit_slot(0)); // [確認_正常系] - 応答待ちの slot が残ること。
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));             // [確認_正常系] - fd が -1 のままであること。

    // Arrange_2
    test_svc_linux_events_set_inhibit_slot(0, nullptr);
    test_svc_linux_events_set_inhibit_fd(0, 8); // [状態] - 取得済み fd (8) を設定する。

    // Act_2
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 取得済みのまま復帰を処理する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 同じ復帰をもう一度処理する。

    // Assert_2
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_正常系] - 新しい slot を作らないこと。
    EXPECT_EQ(8, test_svc_linux_events_inhibit_fd(0));         // [確認_正常系] - 取得済みの fd が変わらないこと。

    // Cleanup
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_definition(nullptr);
}

// 解放のとき応答待ちの slot を先に解除し close が失敗しても fd を 1 回だけ閉じることの確認
// [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
TEST_F(serviceLinuxRunTest, release_cancels_pending_requests_before_closing_fds)
{
    // Arrange
    test_svc_linux_events_reset_inhibit();
    test_svc_linux_events_set_inhibit_slot(0, k_dummy_slot);
    test_svc_linux_events_set_inhibit_fd(0, 7); // [状態] - 保持中の fd (7) を設定する。
    prevent_real_dbus(mock_systemd_);

    // Pre-Assert
    {
        InSequence sequence;
        // [Pre-Assert確認_異常系] - fd を閉じる前に slot を 1 回 unref すること。
        // [Pre-Assert手順] - sd_bus_slot_unref() から nullptr を返す。
        EXPECT_CALL(mock_systemd_, sd_bus_slot_unref(_, _, _, k_dummy_slot)).WillOnce(Return(nullptr));
        // [Pre-Assert確認_異常系] - cplat_close() が 7 を指定して 1 回呼び出されること。
        // [Pre-Assert手順] - cplat_close() から CPLAT_ERR_UNKNOWN を返す。
        EXPECT_CALL(mock_cplat_, cplat_close(7, _)).WillOnce(Return(CPLAT_ERR_UNKNOWN));
    }

    // Act
    test_svc_linux_events_release_inhibit_locks(); // [手順] - すべての inhibitor lock を解放する。

    // Assert
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(0)); // [確認_異常系] - sleep の slot が nullptr であること。
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(0));        // [確認_異常系] - sleep の fd が -1 であること。
    // [確認_異常系] - shutdown の slot が nullptr であること。
    EXPECT_EQ(nullptr, test_svc_linux_events_inhibit_slot(1));
    EXPECT_EQ(-1, test_svc_linux_events_inhibit_fd(1)); // [確認_異常系] - shutdown の fd が -1 のままであること。

    // Cleanup
    test_svc_linux_events_reset_inhibit();
}
