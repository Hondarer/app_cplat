#ifndef SERVICE_LINUX_RUN_SUPPORT_H
#define SERVICE_LINUX_RUN_SUPPORT_H

#include "serviceLinuxTestSupport.h"

namespace
{
void *notification_lock();
void reset_event_state();


/** on_reload の開始、解放、完了を同期する状態。 */
std::mutex g_reload_mutex;
std::condition_variable g_reload_cv;
bool g_reload_entered = false;
bool g_release_reload = false;
bool g_reload_finished = false;

/** 通知ロックの待機順と、ロック外トレースの確認に使う状態。 */
std::atomic<int> g_watchdog_lock_attempted(0);
std::atomic<int> g_watchdog_finished(0);
std::atomic<int> g_track_watchdog_lock(0);
int g_watchdog_waited_for_lock = 0;
int g_stopping_received_in_on_stop = 0;
int g_reload_finished_before_on_stop_return = 0;
int g_reload_started_before_stop = 0;
int g_reload_timed_out = 0;
int g_phase_after_reload = -1;
thread_local cplat_local_lock *g_notification_lock_held = nullptr;

/** cplat_thread_detach() と cplat_close() の呼び出し回数 (異常終了のテストで使う)。 */
std::atomic<int> g_detach_calls(0);
std::atomic<int> g_close_calls(0);

void sleep_ms(const int ms)
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

class NotifySocket
{
  public:
    NotifySocket()
    {
        static std::atomic<int> sequence(0);
        path_ = "/tmp/cplat-serviceLinuxTest-notify-" + std::to_string(::getpid()) + "-" + std::to_string(sequence++);
        (void)::unlink(path_.c_str());
        fd_ = ::socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
        if (fd_ >= 0)
        {
            struct sockaddr_un address;
            std::memset(&address, 0, sizeof(address));
            address.sun_family = AF_UNIX;
            (void)std::snprintf(address.sun_path, sizeof(address.sun_path), "%s", path_.c_str());
            if (::bind(fd_, reinterpret_cast<const struct sockaddr *>(&address), sizeof(address)) != 0)
            {
                (void)::close(fd_);
                fd_ = -1;
            }
        }
        (void)::setenv("NOTIFY_SOCKET", path_.c_str(), 1);
    }

    ~NotifySocket()
    {
        (void)::unsetenv("NOTIFY_SOCKET");
        if (fd_ >= 0)
        {
            (void)::close(fd_);
        }
        (void)::unlink(path_.c_str());
    }

    NotifySocket(const NotifySocket &) = delete;
    NotifySocket &operator=(const NotifySocket &) = delete;

    bool is_ready() const
    {
        return fd_ >= 0;
    }

    void remove_path()
    {
        (void)::unlink(path_.c_str());
    }

    bool wait_for_message(const std::string &message, const int timeout_ms)
    {
        for (int elapsed_ms = 0; elapsed_ms < timeout_ms; elapsed_ms += 5)
        {
            std::vector<std::string> messages = receive_all();
            if (std::find(messages.begin(), messages.end(), message) != messages.end())
            {
                return true;
            }
            sleep_ms(5);
        }

        std::vector<std::string> messages = receive_all();
        return std::find(messages.begin(), messages.end(), message) != messages.end();
    }

    std::vector<std::string> receive_all()
    {
        char buffer[4096];

        for (;;)
        {
            const ssize_t received = ::recv(fd_, buffer, sizeof(buffer), MSG_DONTWAIT);
            if (received < 0)
            {
                break;
            }
            messages_.push_back(std::string(buffer, static_cast<size_t>(received)));
        }

        return messages_;
    }

  private:
    std::string path_;
    int fd_ = -1;
    int padding_ = 0;
    std::vector<std::string> messages_;
};

inline int index_of(const std::vector<std::string> &messages, const std::string &message, const size_t from = 0U)
{
    for (size_t i = from; i < messages.size(); i++)
    {
        if (messages[i] == message)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

inline int count_of(const std::vector<std::string> &messages, const std::string &message)
{
    return static_cast<int>(std::count(messages.begin(), messages.end(), message));
}

class ServiceLinuxRunBase : public ::testing::Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    NiceMock<Mock_systemd> mock_systemd_;
    sigset_t saved_signal_mask_{};

    void install_real_sync_defaults()
    {
        ON_CALL(mock_cplat_, cplat_local_lock_create(_))
            .WillByDefault(Invoke([](cplat_local_lock **lock) { return delegate_real_cplat_local_lock_create(lock); }));
        ON_CALL(mock_cplat_, cplat_local_lock_lock(_, _))
            .WillByDefault(Invoke(
                [](cplat_local_lock *lock, cplat_timespan timeout)
                {
                    if ((g_track_watchdog_lock.load() != 0) && (lock == notification_lock()))
                    {
                        g_watchdog_lock_attempted = 1;
                    }
                    int result = delegate_real_cplat_local_lock_lock(lock, timeout);
                    if ((result == CPLAT_OK) && (lock == notification_lock()))
                    {
                        g_notification_lock_held = lock;
                    }
                    return result;
                }));
        ON_CALL(mock_cplat_, cplat_local_lock_unlock(_))
            .WillByDefault(Invoke(
                [](cplat_local_lock *lock)
                {
                    delegate_real_cplat_local_lock_unlock(lock);
                    if (lock == notification_lock())
                    {
                        g_notification_lock_held = nullptr;
                    }
                }));
        ON_CALL(mock_cplat_, cplat_local_lock_dispose(_))
            .WillByDefault(Invoke([](cplat_local_lock *lock) { delegate_real_cplat_local_lock_dispose(lock); }));
        ON_CALL(mock_cplat_, cplat_condvar_create(_))
            .WillByDefault(Invoke([](cplat_condvar **cv) { return delegate_real_cplat_condvar_create(cv); }));
        ON_CALL(mock_cplat_, cplat_condvar_wait(_, _, _))
            .WillByDefault(Invoke([](cplat_condvar *cv, cplat_local_lock *lock, cplat_timespan timeout)
                                  { return delegate_real_cplat_condvar_wait(cv, lock, timeout); }));
        ON_CALL(mock_cplat_, cplat_condvar_signal(_))
            .WillByDefault(Invoke([](cplat_condvar *cv) { delegate_real_cplat_condvar_signal(cv); }));
        ON_CALL(mock_cplat_, cplat_condvar_broadcast(_))
            .WillByDefault(Invoke([](cplat_condvar *cv) { delegate_real_cplat_condvar_broadcast(cv); }));
        ON_CALL(mock_cplat_, cplat_condvar_dispose(_))
            .WillByDefault(Invoke([](cplat_condvar *cv) { delegate_real_cplat_condvar_dispose(cv); }));
    }

    // [サブ手順 名前=serviceLinuxRunTest.SetUp]
    void SetUp() override
    {
        g_run_calls.clear();
        g_reload_count = 0;
        {
            std::lock_guard<std::mutex> lock(g_reload_mutex);
            g_reload_entered = false;
            g_release_reload = false;
            g_reload_finished = false;
        }
        g_dispatched_events.clear();
        g_on_start_action = nullptr;
        g_on_run_action = nullptr;
        g_on_stop_action = nullptr;
        g_on_reload_action = nullptr;
        g_watchdog_lock_attempted = 0;
        g_watchdog_finished = 0;
        g_track_watchdog_lock = 0;
        g_watchdog_waited_for_lock = 0;
        g_stopping_received_in_on_stop = 0;
        g_reload_finished_before_on_stop_return = 0;
        g_reload_started_before_stop = 0;
        g_reload_timed_out = 0;
        g_phase_after_reload = -1;
        g_notification_lock_held = nullptr;
        g_detach_calls = 0;
        g_close_calls = 0;
        (void)::unsetenv("WATCHDOG_USEC"); // [状態] - watchdog を要求しない状態とする。
        (void)::unsetenv("WATCHDOG_PID");  // [状態] - watchdog の対象のプロセスを限定しない状態とする。
        ON_CALL(mock_systemd_, sd_bus_open_system(_, _, _, _))
            .WillByDefault(Return(-ENOENT)); // [状態] - D-Bus に接続できない状態とする。
        install_real_sync_defaults();
        ASSERT_EQ(CPLAT_OK, cplat_internal_service_stop_init()); // [状態確認] - 停止抽象を初期化できること。
        // [状態確認] - テスト開始前のシグナル マスクを保存できること。
        ASSERT_EQ(0, ::pthread_sigmask(SIG_SETMASK, nullptr, &saved_signal_mask_));
        ASSERT_EQ(CPLAT_OK, cplat_service_prepare_run()); // [状態確認] - SIGHUP をブロックできること。
    }
    // [サブ手順終了]

    void TearDown() override
    {
        sigset_t drain_set;
        struct timespec zero_timeout = {};

        (void)::sigemptyset(&drain_set);
        (void)::sigaddset(&drain_set, SIGHUP);
        (void)::sigtimedwait(&drain_set, nullptr, &zero_timeout);
        EXPECT_EQ(0, ::pthread_sigmask(SIG_SETMASK, &saved_signal_mask_, nullptr));
        cplat_internal_service_stop_dispose();
        reset_event_state();
        (void)::unsetenv("WATCHDOG_USEC");
        g_on_start_action = nullptr;
        g_on_run_action = nullptr;
        g_on_stop_action = nullptr;
        g_on_reload_action = nullptr;
    }

    void allow_any_trace()
    {
        EXPECT_CALL(mock_cplat_, cplat_tracer_write_with_source(_, _, _, _, _, _)).Times(AnyNumber());
        EXPECT_CALL(mock_cplat_, cplat_tracer_writef_at(_, _, _, _)).Times(AnyNumber());
    }

    void expect_start_failure_trace()
    {
        EXPECT_CALL(mock_cplat_, cplat_tracer_write_with_source(_, CPLAT_TRACE_LEVEL_ERROR, _, _, _,
                                                                HasSubstr("サービスを開始しません")))
            .Times(1);
    }
};
} // namespace

#endif /* SERVICE_LINUX_RUN_SUPPORT_H */
