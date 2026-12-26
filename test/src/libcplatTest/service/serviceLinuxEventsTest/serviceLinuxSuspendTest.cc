#include "../serviceLinuxRunSupport.h"
#include "service_linux_events.inject.h"

/* ============================================================
 *  休止の間のウォッチドッグの期限の延長のテスト
 * ============================================================ */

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
    test_svc_linux_events_set_phase(0);
    test_svc_linux_events_set_definition(nullptr);
}

/** イベント監視スレッドの動作の段階。 */
constexpr int k_phase_starting = 0;
constexpr int k_phase_running = 1;
constexpr int k_phase_stopping = 2;

constexpr uint64_t k_watchdog_usec = 30000000ULL;
constexpr uint64_t k_watchdog_interval_usec = 7500000ULL;

const char *const k_extension = "WATCHDOG_USEC=3153600000000000";
const char *const k_restoration = "WATCHDOG_USEC=30000000";

sd_bus *const k_dummy_bus = reinterpret_cast<sd_bus *>(static_cast<uintptr_t>(0x10));

/** on_event の中で通知の到着を確かめるためのソケット。 */
NotifySocket *g_notify = nullptr;

/** on_event の呼び出しごとの、その時点までに届いた通知。 */
std::vector<std::vector<std::string>> g_messages_at_event;

extern "C"
{
    static void suspend_test_on_event(const cplat_service_event_info *info, void *user_data)
    {
        (void)user_data;
        g_dispatched_events.push_back(info->type);
        if (g_notify != nullptr)
        {
            g_messages_at_event.push_back(g_notify->receive_all());
        }
    }
}

/** 監視の開始で行った、D-Bus の操作の記録。 */
struct MonitoringRecord
{
    int open_count = 0;
    int session_list_count = 0;
    std::vector<std::string> members;
    std::vector<std::string> inhibit_targets;
    sd_bus_message_handler_t sleep_handler = nullptr;
};

class serviceLinuxSuspendTest : public ServiceLinuxRunBase
{
  protected:
    MonitoringRecord record_;

    // [サブ手順 名前=serviceLinuxSuspendTest.SetUp]
    // [サブ手順参照 名前=serviceLinuxRunTest.SetUp]
    void SetUp() override
    {
        ServiceLinuxRunBase::SetUp();
        g_notify = nullptr;
        g_messages_at_event.clear();
    }
    // [サブ手順終了]

    void TearDown() override
    {
        g_notify = nullptr;
        ServiceLinuxRunBase::TearDown();
    }

    void prepare_state(const cplat_service_definition &def, const int phase, const uint64_t watchdog_usec)
    {
        test_svc_linux_events_reset_inhibit();
        test_svc_linux_events_set_definition(&def);
        test_svc_linux_events_set_watchdog(watchdog_usec, watchdog_usec / 4U);
        test_svc_linux_events_set_phase(phase);
        ON_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _)).WillByDefault(Return(-EIO));
    }

    void install_fake_bus()
    {
        ON_CALL(mock_systemd_, sd_bus_open_system(_, _, _, _))
            .WillByDefault(Invoke(
                [this](const char *, const int, const char *, sd_bus **bus)
                {
                    record_.open_count++;
                    *bus = k_dummy_bus;
                    return 0;
                }));
        ON_CALL(mock_systemd_, sd_bus_match_signal(_, _, _, k_dummy_bus, _, _, _, _, _, _, _))
            .WillByDefault(Invoke(
                [this](const char *, const int, const char *, sd_bus *, sd_bus_slot **, const char *, const char *,
                       const char *, const char *member, sd_bus_message_handler_t handler, void *)
                {
                    record_.members.push_back(member);
                    if (std::string(member) == "PrepareForSleep")
                    {
                        record_.sleep_handler = handler;
                    }
                    return 0;
                }));
        ON_CALL(mock_systemd_, sd_bus_message_new_method_call(_, _, _, _, _, _, _, _, _))
            .WillByDefault(DoAll(SetArgPointee<4>(k_dummy_message), Return(0)));
        ON_CALL(mock_systemd_, sd_bus_message_append_basic(_, _, _, k_dummy_message, 's', _))
            .WillByDefault(Invoke(
                [this](const char *, const int, const char *, sd_bus_message *, char, const void *value)
                {
                    const std::string text = static_cast<const char *>(value);
                    if ((text == "sleep") || (text == "shutdown"))
                    {
                        record_.inhibit_targets.push_back(text);
                    }
                    return 0;
                }));
        ON_CALL(mock_systemd_, sd_bus_call(_, _, _, _, _, _, _, _)).WillByDefault(Return(-EIO));
        ON_CALL(mock_systemd_, sd_bus_call_async(_, _, _, _, _, _, _, _, _)).WillByDefault(Return(-EIO));
        ON_CALL(mock_systemd_, sd_bus_message_unref(_, _, _, _)).WillByDefault(Return(nullptr));
        ON_CALL(mock_systemd_, sd_bus_error_free(_, _, _, _)).WillByDefault(Return());
        ON_CALL(mock_systemd_, sd_get_sessions(_, _, _, _))
            .WillByDefault(Invoke(
                [this](const char *, const int, const char *, char ***)
                {
                    record_.session_list_count++;
                    return 0;
                }));
        ON_CALL(mock_systemd_, sd_bus_attach_event(_, _, _, _, _, _)).WillByDefault(Return(0));
        ON_CALL(mock_systemd_, sd_bus_flush_close_unref(_, _, _, _)).WillByDefault(Return(nullptr));
    }
};

} // namespace

// 休止の開始では on_event より先に期限を延ばし、終了では on_event より先に元の期限へ戻すことの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, sleep_extends_and_restores_watchdog_before_on_event)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    def.on_event = suspend_test_on_event;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    g_notify = &notify;
    // [状態] - 動作中の段階で、ウォッチドッグの期限を 30 [s] とする。
    prepare_state(def, k_phase_running, k_watchdog_usec);

    // Pre-Assert

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 休止の開始を処理する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 休止の終了を処理する。

    // Assert
    ASSERT_EQ(2U, g_dispatched_events.size()); // [確認_正常系] - on_event が 2 回呼び出されること。
    // [確認_正常系] - 1 回目の on_event が休止の開始であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_POWER_SUSPEND, g_dispatched_events[0]);
    // [確認_正常系] - 2 回目の on_event が休止の終了であること。
    EXPECT_EQ(CPLAT_SERVICE_EVENT_POWER_RESUME, g_dispatched_events[1]);
    // [確認_正常系] - 休止の開始の on_event の時点で、期限を延ばす通知だけが届いていること。
    EXPECT_EQ((std::vector<std::string>{k_extension}), g_messages_at_event[0]);
    // [確認_正常系] - 休止の終了の on_event の時点で、続けて元の期限の通知が届いていること。
    EXPECT_EQ((std::vector<std::string>{k_extension, k_restoration}), g_messages_at_event[1]);
    // [確認_正常系] - on_event の後に、ほかの通知が届かないこと。
    EXPECT_EQ(2U, notify.receive_all().size());
}

// on_event のないサービスでも、休止の開始と終了で期限を変えることの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, sleep_changes_watchdog_without_on_event)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    // [状態] - on_event のない定義で、動作中の段階とする。
    prepare_state(def, k_phase_running, k_watchdog_usec);

    // Pre-Assert

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 休止の開始を処理する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 休止の終了を処理する。

    // Assert
    // [確認_正常系] - 期限を延ばす通知と、元の期限の通知が順に届くこと。
    EXPECT_EQ((std::vector<std::string>{k_extension, k_restoration}), notify.receive_all());
}

// 開始中と停止中の段階では、期限の通知を送らないことの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, sleep_does_not_change_watchdog_outside_running)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。

    // Pre-Assert

    // Act
    prepare_state(def, k_phase_starting, k_watchdog_usec);
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 開始中の段階で、休止の開始を処理する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 開始中の段階で、休止の終了を処理する。
    size_t count_while_starting = notify.receive_all().size();
    test_svc_linux_events_set_phase(k_phase_stopping);
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 停止中の段階で、休止の開始を処理する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 停止中の段階で、休止の終了を処理する。
    size_t count_while_stopping = notify.receive_all().size();

    // Assert
    EXPECT_EQ(0U, count_while_starting); // [確認_正常系] - 開始中の段階で、通知が届かないこと。
    EXPECT_EQ(0U, count_while_stopping); // [確認_正常系] - 停止中の段階で、通知が届かないこと。
}

// ウォッチドッグが無効なサービスでは、期限の通知を送らずに on_event だけを呼び出すことの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, sleep_does_not_send_watchdog_when_disabled)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(false, true);
    ASSERT_TRUE(notify.is_ready());          // [状態確認] - 通知を受け取るソケットを準備できること。
    prepare_state(def, k_phase_running, 0U); // [状態] - 動作中の段階で、ウォッチドッグを無効とする。

    // Pre-Assert

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 休止の開始を処理する。
    cplat_internal_service_os_notify_ready();          // [手順] - 休止中に起動の完了を通知する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 休止の終了を処理する。

    // Assert
    EXPECT_EQ(2U, g_dispatched_events.size()); // [確認_正常系] - on_event が 2 回呼び出されること。
    // [確認_正常系] - 期限の延長が付かない READY=1 だけが届くこと。
    EXPECT_EQ((std::vector<std::string>{"READY=1"}), notify.receive_all());
}

// 休止中に起動が完了した場合に、READY=1 と期限の延長を 1 つの通知文で送ることの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, ready_carries_watchdog_extension_while_sleeping)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    // [状態] - 開始中の段階で、ウォッチドッグの期限を 30 [s] とする。
    prepare_state(def, k_phase_starting, k_watchdog_usec);

    // Pre-Assert

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 開始中の段階で、休止の開始を処理する。
    cplat_internal_service_os_notify_ready();          // [手順] - 休止中に起動の完了を通知する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 休止の終了を処理する。
    cplat_internal_service_os_notify_ready();          // [手順] - 休止の終了の後に READY=1 を再送する。

    // Assert
    std::vector<std::string> messages = notify.receive_all();
    ASSERT_EQ(3U, messages.size()); // [確認_正常系] - 通知が 3 件届くこと。
    // [確認_正常系] - 休止中の READY=1 に、期限の延長が付くこと。
    EXPECT_EQ("READY=1\nWATCHDOG_USEC=3153600000000000", messages[0]);
    EXPECT_EQ(k_restoration, messages[1]); // [確認_正常系] - 休止の終了で、元の期限の通知が届くこと。
    EXPECT_EQ("READY=1", messages[2]);     // [確認_正常系] - 休止の終了の後の READY=1 に、延長が付かないこと。
}

// 期限の通知を送れない場合に、WARNING を記録して on_event の呼び出しを続けることの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, sleep_continues_when_watchdog_notification_fails)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def(false, true);
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    prepare_state(def, k_phase_running, k_watchdog_usec);
    notify.remove_path(); // [状態] - 通知の送信が失敗する状態とする。

    // Pre-Assert
    allow_any_trace();
    // [Pre-Assert確認_異常系] - 期限を延ばせない旨の WARNING が 1 回記録されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _,
                                                    HasSubstr("休止の前にウォッチドッグの期限を延ばせません: ")))
        .Times(1);
    // [Pre-Assert確認_異常系] - 期限を戻せない旨の WARNING が 1 回記録されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _,
                                                    HasSubstr("休止の後にウォッチドッグの期限を戻せません: ")))
        .Times(1);

    // Act
    test_svc_linux_events_handle_prepare_for_sleep(1); // [手順] - 休止の開始を処理する。
    test_svc_linux_events_handle_prepare_for_sleep(0); // [手順] - 休止の終了を処理する。

    // Assert
    EXPECT_EQ(2U, g_dispatched_events.size()); // [確認_異常系] - on_event が 2 回呼び出されること。
    // [確認_異常系] - サービスの停止を要求していないこと。
    EXPECT_EQ(0, cplat_service_stop_requested());
}

// on_event のあるサービスは、ウォッチドッグの有無にかかわらず、すべての通知を購読することの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, service_with_on_event_subscribes_all_signals)
{
    // Arrange
    cplat_service_definition def = make_run_def(false, true);
    const std::vector<std::string> all_members = {"PrepareForSleep", "PrepareForShutdown", "SessionNew",
                                                  "SessionRemoved", "PropertiesChanged"};
    const std::vector<std::string> all_targets = {"sleep", "shutdown"};
    install_fake_bus();

    // Pre-Assert

    // Act
    int start_without_watchdog =
        cplat_internal_service_linux_events_start(&def); // [手順] - ウォッチドッグが無効な状態で、監視を開始する。
    (void)cplat_internal_service_linux_events_stop();
    MonitoringRecord without_watchdog = record_;
    record_ = MonitoringRecord();
    (void)::setenv("WATCHDOG_USEC", "30000000", 1);
    int start_with_watchdog =
        cplat_internal_service_linux_events_start(&def); // [手順] - ウォッチドッグが有効な状態で、監視を開始する。
    (void)cplat_internal_service_linux_events_stop();
    MonitoringRecord with_watchdog = record_;

    // Assert
    EXPECT_EQ(CPLAT_OK, start_without_watchdog); // [確認_正常系] - 無効な状態で、監視を開始できること。
    // [確認_正常系] - 無効な状態で、すべての通知を購読すること。
    EXPECT_EQ(all_members, without_watchdog.members);
    // [確認_正常系] - 無効な状態で、休止とシャットダウンの遅延のロックを要求すること。
    EXPECT_EQ(all_targets, without_watchdog.inhibit_targets);
    EXPECT_EQ(1, without_watchdog.session_list_count); // [確認_正常系] - 既存のセッションを 1 回列挙すること。
    EXPECT_EQ(CPLAT_OK, start_with_watchdog);          // [確認_正常系] - 有効な状態で、監視を開始できること。
    // [確認_正常系] - 有効な状態で、すべての通知を購読すること。
    EXPECT_EQ(all_members, with_watchdog.members);
    // [確認_正常系] - 有効な状態で、休止とシャットダウンの遅延のロックを要求すること。
    EXPECT_EQ(all_targets, with_watchdog.inhibit_targets);
    EXPECT_EQ(1, with_watchdog.session_list_count); // [確認_正常系] - 既存のセッションを 1 回列挙すること。
}

// on_event がなくウォッチドッグが有効なサービスは、休止の通知と遅延のロックだけを使うことの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, service_without_on_event_subscribes_only_sleep)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    install_fake_bus();
    (void)::setenv("WATCHDOG_USEC", "30000000", 1); // [状態] - ウォッチドッグの期限を 30 [s] とする。

    // Pre-Assert

    // Act
    int start = cplat_internal_service_linux_events_start(&def); // [手順] - 監視を開始する。
    int stop = cplat_internal_service_linux_events_stop();       // [手順] - 監視を停止する。

    // Assert
    EXPECT_EQ(CPLAT_OK, start);       // [確認_正常系] - 監視を開始できること。
    EXPECT_EQ(CPLAT_OK, stop);        // [確認_正常系] - 監視を停止できること。
    EXPECT_EQ(1, record_.open_count); // [確認_正常系] - D-Bus に 1 回接続すること。
    // [確認_正常系] - 休止の通知だけを購読すること。
    EXPECT_EQ((std::vector<std::string>{"PrepareForSleep"}), record_.members);
    // [確認_正常系] - 休止の遅延のロックだけを要求すること。
    EXPECT_EQ((std::vector<std::string>{"sleep"}), record_.inhibit_targets);
    EXPECT_EQ(0, record_.session_list_count); // [確認_正常系] - 既存のセッションを列挙しないこと。
}

// on_event がなくウォッチドッグも無効なサービスは、D-Bus に接続しないことの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, service_without_on_event_and_watchdog_does_not_connect)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    install_fake_bus();

    // Pre-Assert

    // Act
    int start = cplat_internal_service_linux_events_start(&def); // [手順] - 監視を開始する。
    int stop = cplat_internal_service_linux_events_stop();       // [手順] - 監視を停止する。

    // Assert
    EXPECT_EQ(CPLAT_OK, start);       // [確認_正常系] - 監視を開始できること。
    EXPECT_EQ(CPLAT_OK, stop);        // [確認_正常系] - 監視を停止できること。
    EXPECT_EQ(0, record_.open_count); // [確認_正常系] - D-Bus に接続しないこと。
}

// on_event のないサービスが D-Bus を使えない場合に、WARNING を記録して監視を続けることの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, service_without_on_event_continues_when_bus_is_unavailable)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    install_fake_bus();
    (void)::setenv("WATCHDOG_USEC", "30000000", 1); // [状態] - ウォッチドッグの期限を 30 [s] とする。

    // Pre-Assert
    allow_any_trace();
    // [Pre-Assert確認_異常系] - sd_bus_open_system() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は -ENOENT を返し、2 回目は接続を設定して 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_open_system(_, _, _, _))
        .WillOnce(Return(-ENOENT))
        .WillOnce(DoAll(SetArgPointee<3>(k_dummy_bus), Return(0)));
    // [Pre-Assert確認_異常系] - sd_bus_attach_event() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_bus_attach_event() から -EIO を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_attach_event(_, _, _, k_dummy_bus, _, _)).WillOnce(Return(-EIO));
    // [Pre-Assert確認_異常系] - 接続できないため、期限の延長が無効である旨の WARNING が 1 回記録されること。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _,
                                       HasSubstr("D-Bus (system bus) に接続できないため、休止の間のウォッチドッグの"
                                                 "期限の延長は無効です: ")))
        .Times(1);
    // [Pre-Assert確認_異常系] - イベント ループを使えないため、期限の延長が無効である旨の WARNING が 1 回記録されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_WARNING, _,
                                                    HasSubstr("D-Bus をイベント ループに接続できないため、休止の間の"
                                                              "ウォッチドッグの期限の延長は無効です: ")))
        .Times(1);

    // Act
    int start_without_bus = cplat_internal_service_linux_events_start(&def); // [手順] - 接続できない状態で開始する。
    int stop_without_bus = cplat_internal_service_linux_events_stop();       // [手順] - 監視を停止する。
    int start_without_loop =
        cplat_internal_service_linux_events_start(&def); // [手順] - イベント ループへの接続が失敗する状態で開始する。
    int stop_without_loop = cplat_internal_service_linux_events_stop(); // [手順] - 監視を停止する。

    // Assert
    EXPECT_EQ(CPLAT_OK, start_without_bus);  // [確認_異常系] - 1 回目の監視を開始できること。
    EXPECT_EQ(CPLAT_OK, stop_without_bus);   // [確認_異常系] - 1 回目の監視を停止できること。
    EXPECT_EQ(CPLAT_OK, start_without_loop); // [確認_異常系] - 2 回目の監視を開始できること。
    EXPECT_EQ(CPLAT_OK, stop_without_loop);  // [確認_異常系] - 2 回目の監視を停止できること。
}

// 購読した休止の通知から、期限の延長と復元までがつながることの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, sleep_signal_extends_and_restores_watchdog_while_service_runs)
{
    // Arrange
    NotifySocket notify;
    cplat_service_definition def = make_run_def();
    int exit_code = -1;
    ASSERT_TRUE(notify.is_ready()); // [状態確認] - 通知を受け取るソケットを準備できること。
    install_fake_bus();
    (void)::setenv("WATCHDOG_USEC", "30000000", 1); // [状態] - ウォッチドッグの期限を 30 [s] とする。
    g_on_run_action = [this]()
    {
        if (record_.sleep_handler != nullptr)
        {
            (void)record_.sleep_handler(k_dummy_message, nullptr, nullptr);
            (void)record_.sleep_handler(k_dummy_message, nullptr, nullptr);
        }
    }; // [状態] - on_run の実行中に、休止の開始と終了の通知を受け取る状態とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sd_bus_message_read_basic() が 2 回呼び出されること。
    // [Pre-Assert手順] - 1 回目は 1 (開始)、2 回目は 0 (終了) を設定して 1 を返す。
    EXPECT_CALL(mock_systemd_, sd_bus_message_read_basic(_, _, _, k_dummy_message, SD_BUS_TYPE_BOOLEAN, _))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, sd_bus_message *, char, void *out)
            {
                *static_cast<int *>(out) = 1;
                return 1;
            }))
        .WillOnce(Invoke(
            [](const char *, const int, const char *, sd_bus_message *, char, void *out)
            {
                *static_cast<int *>(out) = 0;
                return 1;
            }));

    // Act
    int actual_ret = cplat_internal_service_os_run(&def, &exit_code); // [手順] - サービスを実行する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_service_os_run() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 起動の完了、期限の延長、期限の復元、停止の開始の順に通知が届くこと。
    EXPECT_EQ((std::vector<std::string>{"READY=1", k_extension, k_restoration, "STOPPING=1"}), notify.receive_all());
}

// 次に進行を確かめる時刻を、予定していた時刻ではなく現在の時刻から数えることの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, next_watchdog_check_is_counted_from_current_time)
{
    // Arrange
    constexpr uint64_t current_usec = 90000000ULL;
    cplat_service_definition def = make_run_def();
    prepare_state(def, k_phase_running, k_watchdog_usec);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - sd_event_now() が CLOCK_MONOTONIC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - 90 [s] を設定して 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_event_now(_, _, _, _, CLOCK_MONOTONIC, _))
        .WillOnce(DoAll(SetArgPointee<5>(current_usec), Return(0)));
    // [Pre-Assert確認_正常系] - sd_event_source_set_time() が、現在の時刻に期限の 1/4 を加えた時刻を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_source_set_time() から 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_event_source_set_time(_, _, _, _, current_usec + k_watchdog_interval_usec))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - sd_event_source_set_enabled() が SD_EVENT_ONESHOT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_source_set_enabled() から 0 を返す。
    EXPECT_CALL(mock_systemd_, sd_event_source_set_enabled(_, _, _, _, SD_EVENT_ONESHOT)).WillOnce(Return(0));

    // Act
    test_svc_linux_events_run_watchdog_timer(); // [手順] - 予定の時刻を 0 として、進行の確認を実行する。

    // Assert
    // [確認_正常系] - サービスの停止を要求していないこと。
    EXPECT_EQ(0, cplat_service_stop_requested());
}

// 現在の時刻を取得できない場合に、ERROR を記録してサービスを停止することの確認
// [サブ手順参照 名前=serviceLinuxSuspendTest.SetUp]
TEST_F(serviceLinuxSuspendTest, watchdog_check_stops_service_when_current_time_is_unavailable)
{
    // Arrange
    cplat_service_definition def = make_run_def();
    prepare_state(def, k_phase_running, k_watchdog_usec);

    // Pre-Assert
    allow_any_trace();
    // [Pre-Assert確認_異常系] - sd_event_now() が 1 回呼び出されること。
    // [Pre-Assert手順] - sd_event_now() から -EIO を返す。
    EXPECT_CALL(mock_systemd_, sd_event_now(_, _, _, _, _, _)).WillOnce(Return(-EIO));
    EXPECT_CALL(mock_systemd_, sd_event_source_set_time(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - sd_event_source_set_time() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - タイマーを再設定できない旨の ERROR が 1 回記録されること。
    EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, CPLAT_TRACE_LEVEL_ERROR, _,
                                                    HasSubstr("watchdog のタイマーを再設定できないため")))
        .Times(1);

    // Act
    test_svc_linux_events_run_watchdog_timer(); // [手順] - 進行の確認を実行する。

    // Assert
    EXPECT_NE(0, cplat_service_stop_requested()); // [確認_異常系] - サービスの停止を要求したこと。
}
