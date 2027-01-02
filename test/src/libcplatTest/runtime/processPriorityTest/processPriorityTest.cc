#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/error.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/runtime/process_priority.h>

#if defined(PLATFORM_LINUX)
    #include <mock_unistd.h>
    #include <algorithm>
    #include <atomic>
    #include <cerrno>
    #include <chrono>
    #include <cstdint>
    #include <cstdlib>
    #include <cstring>
    #include <dirent.h>
    #include <map>
    #include <sched.h>
    #include <sys/resource.h>
    #include <sys/syscall.h>
    #include <sys/types.h>
    #include <sys/wait.h>
    #include <thread>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif /* PLATFORM_ */

#include <vector>

using testing::_;
using testing::NiceMock;
using testing::Return;

class processPriorityTest : public Test
{
};

// 範囲外の優先度と NULL の出力先が、OS を呼び出さずに拒否されることの確認
TEST_F(processPriorityTest, functions_reject_invalid_arguments)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_unistd> mock_unistd;
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_windows;
#endif                                                      /* PLATFORM_ */
    const int invalid_priorities[] = {-1, 0, 41, 100, 200}; // [状態] - 範囲の境界の外側の値を用意する。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - syscall() が呼び出されないこと。
    EXPECT_CALL(mock_unistd, syscall(_, _, _, _, _, _, _, _, _)).Times(0);
#elif defined(PLATFORM_WINDOWS)
    // [Pre-Assert確認_異常系] - SetPriorityClass() が呼び出されないこと。
    EXPECT_CALL(mock_windows, SetPriorityClass(_, _, _, _, _)).Times(0);

    // [Pre-Assert確認_異常系] - GetPriorityClass() が呼び出されないこと。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, _)).Times(0);
#endif /* PLATFORM_ */

    // Act & Assert
    for (const int priority : invalid_priorities)
    {
        cplat_error detail = {};

        // [手順] - 範囲外の優先度を順に指定して cplat_process_set_priority() を呼び出す。
        int actual_ret = cplat_process_set_priority(priority, &detail);

        // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret) << priority;

        // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_INVALID_ARGUMENT であること。
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, detail.result) << priority;
    }

    // [手順] - 出力先に NULL を指定して cplat_process_get_priority() を呼び出す。
    int actual_ret_get = cplat_process_get_priority(nullptr, nullptr);

    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_get);
}

#if defined(PLATFORM_LINUX)

namespace
{

constexpr uint32_t kSchedDeadline = 6U;
constexpr uint64_t kSchedFlagResetOnFork = 0x01U;
constexpr uint64_t kSchedFlagReclaim = 0x02U;

// カーネルの sched_attr の最初の版と同じ配置の構造体。
struct fake_attr
{
    uint32_t size;
    uint32_t sched_policy;
    uint64_t sched_flags;
    int32_t sched_nice;
    uint32_t sched_priority;
    uint64_t sched_runtime;
    uint64_t sched_deadline;
    uint64_t sched_period;
};

// sched_setattr() の 1 回の呼び出し。
struct set_call
{
    pid_t thread_id;
    int pad;
    fake_attr attr;
};

// スレッドごとの優先度を持ち、sched_setattr() と sched_getattr() の代わりをする。
struct fake_scheduler
{
    std::map<pid_t, fake_attr> threads; // 登録のないスレッドは、SCHED_OTHER の nice 値 0 とする。
    std::map<pid_t, int> set_errors;    // sched_setattr() を失敗させるスレッドと errno。
    std::map<pid_t, int> get_errors;    // sched_getattr() を失敗させるスレッドと errno。
    std::vector<set_call> set_calls;
    bool ignores_set = false; // true の場合は、sched_setattr() が成功しても値を変えない。
    char pad[7] = {};

    long handle(long number, pid_t thread_id, void *attr)
    {
        if (number == SYS_sched_getattr)
        {
            if (get_errors.count(thread_id) != 0U)
            {
                errno = get_errors[thread_id];
                return -1L;
            }

            fake_attr current = threads[thread_id];

            current.size = static_cast<uint32_t>(sizeof(current));
            memcpy(attr, &current, sizeof(current));
            return 0L;
        }

        set_call call = {thread_id, 0, {}};

        memcpy(&call.attr, attr, sizeof(call.attr));
        set_calls.push_back(call);

        if (set_errors.count(thread_id) != 0U)
        {
            errno = set_errors[thread_id];
            return -1L;
        }

        if (!ignores_set)
        {
            threads[thread_id] = call.attr;
        }

        return 0L;
    }

    void install(Mock_unistd &mock_unistd)
    {
        ON_CALL(mock_unistd, syscall(_, _, _, _, _, _, _, _, _))
            .WillByDefault([this](const char *, const int, const char *, long number, intptr_t thread_id, intptr_t attr,
                                  intptr_t, intptr_t, intptr_t)
                           { return handle(number, static_cast<pid_t>(thread_id), reinterpret_cast<void *>(attr)); });
    }
};

// 自プロセスのスレッドの一覧を取得する。
std::vector<pid_t> list_threads()
{
    std::vector<pid_t> ids;
    DIR *directory = opendir("/proc/self/task");

    if (directory == nullptr)
    {
        return ids;
    }

    for (struct dirent *entry = readdir(directory); entry != nullptr; entry = readdir(directory))
    {
        int id = std::atoi(entry->d_name);

        if (id > 0)
        {
            ids.push_back(static_cast<pid_t>(id));
        }
    }

    (void)closedir(directory);

    return ids;
}

// 待機するスレッドを指定した数だけ作り、破棄のときに終わらせる。
class waiting_threads
{
  public:
    explicit waiting_threads(size_t count) : ids_(count)
    {
        for (size_t i = 0U; i < count; ++i)
        {
            threads_.emplace_back(
                [this, i]()
                {
                    ids_[i].store(static_cast<pid_t>(::syscall(SYS_gettid)));
                    while (!stop_.load())
                    {
                        std::this_thread::sleep_for(std::chrono::milliseconds(1));
                    }
                });
        }

        for (const std::atomic<pid_t> &id : ids_)
        {
            while (id.load() == 0)
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    }
    waiting_threads(const waiting_threads &) = delete;
    waiting_threads &operator=(const waiting_threads &) = delete;
    ~waiting_threads()
    {
        stop_.store(true);

        for (std::thread &thread : threads_)
        {
            thread.join();
        }

        // join() が戻った後も、終わったスレッドが一覧に少し残ることがある。次のテストが数えないよう、消えるまで待つ。
        // join() を起こすのは、スレッドが終わる途中の CLONE_CHILD_CLEARTID の処理であるため。
        // see: https://man7.org/linux/man-pages/man2/clone.2.html
        for (const std::atomic<pid_t> &id : ids_)
        {
            while (is_listed(id.load()))
            {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    }
    pid_t id(size_t index) const
    {
        return ids_[index].load();
    }

  private:
    static bool is_listed(pid_t thread_id)
    {
        const std::vector<pid_t> ids = list_threads();

        return std::find(ids.begin(), ids.end(), thread_id) != ids.end();
    }

    std::vector<std::atomic<pid_t>> ids_;
    std::vector<std::thread> threads_;
    std::atomic<bool> stop_{false};
    char pad_[7] = {};
};

fake_attr make_attr(uint32_t policy, int32_t nice_value, uint32_t static_priority)
{
    fake_attr attr = {};

    attr.sched_policy = policy;
    attr.sched_nice = nice_value;
    attr.sched_priority = static_priority;

    return attr;
}

// 実際の全スレッドの nice 値が、指定した値であるかを調べる。
bool all_threads_have_nice(int nice_value)
{
    for (const pid_t id : list_threads())
    {
        errno = 0;
        if (getpriority(PRIO_PROCESS, static_cast<id_t>(id)) != nice_value || errno != 0)
        {
            return false;
        }
    }

    return true;
}

// 実際の優先度を下げて確かめ、失敗した確認のビットを返す。下げた優先度は戻せないため、fork() の子で実行する。
int check_real_priority()
{
    waiting_threads workers(2U);
    cplat_error detail = {};
    int priority = 0;
    int failures = 0;

    if (cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr) != CPLAT_OK ||
        !all_threads_have_nice(10))
    {
        failures |= 1;
    }

    if (cplat_process_get_priority(&priority, nullptr) != CPLAT_OK || priority != CPLAT_PROCESS_PRIORITY_BELOW_NORMAL)
    {
        failures |= 2;
    }

    if (cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_REALTIME, &detail) != CPLAT_ERR_PERMISSION_DENIED ||
        detail.code != static_cast<unsigned long>(EPERM))
    {
        failures |= 4;
    }

    if (!all_threads_have_nice(10) || cplat_process_get_priority(&priority, nullptr) != CPLAT_OK ||
        priority != CPLAT_PROCESS_PRIORITY_BELOW_NORMAL)
    {
        failures |= 8;
    }

    return failures;
}

} // namespace

// 優先度の値が境界ごとに方式と値へ変換され、取得で元の値に戻ることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-027; uuid=4e978578-9379-4e01-8a99-790a90b0ca89
TEST_F(processPriorityTest, linux_set_and_get_convert_boundary_values)
{
    // Arrange
    struct boundary_case
    {
        int priority;
        uint32_t policy;
        int32_t nice_value;
        uint32_t static_priority;
    };

    // [状態] - 範囲の境界と名前付きの値を用意する。
    const boundary_case cases[] = {
        {1, SCHED_OTHER, 19, 0U},   {2, SCHED_OTHER, 18, 0U},  {10, SCHED_OTHER, 10, 0U},
        {20, SCHED_OTHER, 0, 0U},   {27, SCHED_OTHER, -7, 0U}, {34, SCHED_OTHER, -14, 0U},
        {40, SCHED_OTHER, -20, 0U}, {101, SCHED_RR, 0, 1U},    {199, SCHED_RR, 0, 99U},
    };

    // Pre-Assert

    // Act & Assert
    for (const boundary_case &item : cases)
    {
        NiceMock<Mock_unistd> mock_unistd;
        fake_scheduler scheduler;
        int priority = 0;

        scheduler.threads[getpid()] = make_attr(SCHED_BATCH, 5, 0U); // [状態] - メイン スレッドを SCHED_BATCH とする。
        scheduler.install(mock_unistd);

        // [手順] - 値を順に指定して cplat_process_set_priority() を呼び出す。
        int actual_ret_set = cplat_process_set_priority(item.priority, nullptr);

        // [手順] - cplat_process_get_priority() を呼び出す。
        int actual_ret_get = cplat_process_get_priority(&priority, nullptr);
        const fake_attr actual = scheduler.threads[getpid()];

        EXPECT_EQ(CPLAT_OK, actual_ret_set) << item.priority; // [確認_正常系] - 設定の戻り値が CPLAT_OK であること。
        EXPECT_EQ(item.policy, actual.sched_policy) << item.priority; // [確認_正常系] - 方式が期待する値であること。

        // [確認_正常系] - nice 値が期待する値であること。
        EXPECT_EQ(item.nice_value, actual.sched_nice) << item.priority;

        // [確認_正常系] - 静的優先度が期待する値であること。
        EXPECT_EQ(item.static_priority, actual.sched_priority) << item.priority;
        EXPECT_EQ(CPLAT_OK, actual_ret_get) << item.priority; // [確認_正常系] - 取得の戻り値が CPLAT_OK であること。
        EXPECT_EQ(item.priority, priority) << item.priority;  // [確認_正常系] - 取得した値が設定した値であること。
    }
}

// 多数のスレッドがある場合も、全スレッドに設定することの確認
TEST_F(processPriorityTest, linux_set_applies_to_all_threads)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    waiting_threads workers(20U); // [状態] - 待機するスレッドを 20 個作る。

    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 10 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr);

    // Assert
    const std::vector<pid_t> ids = list_threads();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_process_set_priority() の戻り値が CPLAT_OK であること。
    EXPECT_LE(21U, ids.size());      // [確認_正常系] - 自プロセスのスレッドが 21 個以上あること。

    for (const pid_t id : ids)
    {
        EXPECT_EQ(10, scheduler.threads[id].sched_nice) << id; // [確認_正常系] - 各スレッドの nice 値が 10 であること。
    }

    // [確認_正常系] - 各スレッドへの設定が 1 回ずつであること。
    EXPECT_EQ(ids.size(), scheduler.set_calls.size());
}

// 優先度を上げるスレッドを先に変え、下げるスレッドを後に変えることの確認
TEST_F(processPriorityTest, linux_set_raises_before_lowering)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    waiting_threads workers(1U);

    // [状態] - メイン スレッドを nice 値 0 (下げる対象)、後から作ったスレッドを nice 値 10 (上げる対象) とする。
    scheduler.threads[getpid()] = make_attr(SCHED_OTHER, 0, 0U);
    scheduler.threads[workers.id(0U)] = make_attr(SCHED_OTHER, 10, 0U);
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 15 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL + 5, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_process_set_priority() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(2U, scheduler.set_calls.size()); // [確認_正常系] - 設定が 2 回であること。

    // [確認_正常系] - 1 回目の対象が、上げるスレッドであること。
    EXPECT_EQ(workers.id(0U), scheduler.set_calls[0].thread_id);
    EXPECT_EQ(getpid(), scheduler.set_calls[1].thread_id); // [確認_正常系] - 2 回目の対象が、下げるスレッドであること。
}

// 優先度を上げる権限がない場合に、リアルタイムのスレッドを通常の方式に変えないことの確認
// (一般ユーザーは、リアルタイムから変えた方式を元に戻せないため)
TEST_F(processPriorityTest, linux_set_raises_before_leaving_real_time)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    waiting_threads workers(1U);

    // [状態] - 一覧の先頭のメイン スレッドを SCHED_RR の 5、後から作ったスレッドを nice 値 10 (上げる対象) とする。
    scheduler.threads[getpid()] = make_attr(SCHED_RR, 0, 5U);
    scheduler.threads[workers.id(0U)] = make_attr(SCHED_OTHER, 10, 0U);
    scheduler.set_errors[workers.id(0U)] = EPERM; // [状態] - 上げる対象のスレッドへの設定を EPERM で失敗させる。
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 20 を指定して cplat_process_set_priority() を呼び出す。
    int denied_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_NORMAL, nullptr);
    const std::vector<set_call> denied_calls = scheduler.set_calls;
    scheduler.set_errors.clear();
    scheduler.set_calls.clear();

    // [手順] - 失敗をやめ、もう一度、優先度 20 を指定して cplat_process_set_priority() を呼び出す。
    int allowed_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_NORMAL, nullptr);

    // Assert
    // [確認_異常系] - 1 回目の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, denied_ret);
    ASSERT_EQ(1U, denied_calls.size()); // [確認_異常系] - 1 回目の設定が、失敗した 1 回だけであること。

    // [確認_異常系] - 失敗した設定の対象が、上げるスレッドであること。(リアルタイムのスレッドに触れていないことの確認)
    EXPECT_EQ(workers.id(0U), denied_calls[0].thread_id);
    EXPECT_EQ(CPLAT_OK, allowed_ret);          // [確認_正常系] - 2 回目の戻り値が CPLAT_OK であること。
    ASSERT_EQ(2U, scheduler.set_calls.size()); // [確認_正常系] - 2 回目の設定が 2 回であること。

    // [確認_正常系] - 1 回目の対象が、上げるスレッドであること。
    EXPECT_EQ(workers.id(0U), scheduler.set_calls[0].thread_id);

    // [確認_正常系] - 2 回目の対象が、リアルタイムのスレッドであること。
    EXPECT_EQ(getpid(), scheduler.set_calls[1].thread_id);

    // [確認_正常系] - リアルタイムのスレッドが SCHED_OTHER になること。
    EXPECT_EQ(static_cast<uint32_t>(SCHED_OTHER), scheduler.threads[getpid()].sched_policy);
}

// 途中のスレッドで権限が不足した場合に、変えたスレッドを元に戻し、ほかのスレッドを変えないことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-016; uuid=b2d649a0-78a9-4050-a075-f22bac73fb70
TEST_F(processPriorityTest, linux_set_restores_threads_when_permission_is_denied)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    waiting_threads workers(2U);
    cplat_error detail = {};

    // [状態] - 上げる対象のメイン スレッドと 1 個目のスレッド、下げる対象の 2 個目のスレッドを用意する。
    scheduler.threads[getpid()] = make_attr(SCHED_OTHER, 10, 0U);
    scheduler.threads[workers.id(0U)] = make_attr(SCHED_BATCH, 12, 0U);
    scheduler.threads[workers.id(1U)] = make_attr(SCHED_OTHER, 0, 0U);
    scheduler.set_errors[workers.id(0U)] = EPERM; // [状態] - 1 個目のスレッドへの設定を EPERM で失敗させる。
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 15 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL + 5, &detail);

    // Assert
    // [確認_異常系] - cplat_process_set_priority() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(static_cast<unsigned long>(EPERM), detail.code); // [確認_異常系] - 詳細のコードが EPERM であること。
    ASSERT_EQ(3U, scheduler.set_calls.size());            // [確認_異常系] - 設定、失敗した設定、復元の 3 回であること。
    EXPECT_EQ(5, scheduler.set_calls[0].attr.sched_nice); // [確認_異常系] - 1 回目が nice 値 5 への設定であること。
    EXPECT_EQ(getpid(), scheduler.set_calls[2].thread_id); // [確認_異常系] - 復元の対象がメイン スレッドであること。

    // [確認_異常系] - メイン スレッドの nice 値が元の 10 に戻ること。
    EXPECT_EQ(10, scheduler.threads[getpid()].sched_nice);

    // [確認_異常系] - 下げる対象のスレッドの nice 値が 0 のままであること。
    EXPECT_EQ(0, scheduler.threads[workers.id(1U)].sched_nice);
}

// 多数のスレッドを変えた後に権限が不足した場合も、変えたすべてのスレッドを元に戻すことの確認
TEST_F(processPriorityTest, linux_set_restores_many_threads)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    waiting_threads workers(20U); // [状態] - 待機するスレッドを 20 個作る。

    for (const pid_t id : list_threads())
    {
        // [状態] - 全スレッドを、上げる対象の nice 値 10 とする。
        scheduler.threads[id] = make_attr(SCHED_OTHER, 10, 0U);
    }

    // [状態] - 一覧の最後にある、最後に作ったスレッドへの設定を EPERM で失敗させる。
    scheduler.set_errors[workers.id(19U)] = EPERM;
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 15 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL + 5, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_set_priority() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_LE(41U, scheduler.set_calls.size()); // [確認_異常系] - 設定と復元が、合わせて 41 回以上であること。

    for (const pid_t id : list_threads())
    {
        // [確認_異常系] - 各スレッドの nice 値が元の 10 であること。
        EXPECT_EQ(10, scheduler.threads[id].sched_nice) << id;
    }
}

// 設定しても変えるスレッドが残り続ける場合に、10 回で打ち切って CPLAT_ERR_BUSY を返すことの確認
TEST_F(processPriorityTest, linux_set_reports_busy_after_ten_scans)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;

    scheduler.ignores_set = true; // [状態] - 設定が成功しても、変えるスレッドが残り続ける状態にする。
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 10 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr);
    size_t main_calls = 0U;

    for (const set_call &call : scheduler.set_calls)
    {
        main_calls += (call.thread_id == getpid()) ? 1U : 0U;
    }

    // Assert
    // [確認_異常系] - cplat_process_set_priority() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, actual_ret);
    EXPECT_EQ(10U, main_calls); // [確認_異常系] - メイン スレッドへの設定が 10 回であること。
}

// 途中で終了したスレッドを無視して成功することの確認
TEST_F(processPriorityTest, linux_set_ignores_finished_threads)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    waiting_threads workers(2U);

    // [状態] - 1 個目のスレッドの取得と 2 個目のスレッドの設定を、終了を表す ESRCH で失敗させる。
    scheduler.get_errors[workers.id(0U)] = ESRCH;
    scheduler.set_errors[workers.id(1U)] = ESRCH;
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 10 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_process_set_priority() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - メイン スレッドの nice 値が 10 であること。
    EXPECT_EQ(10, scheduler.threads[getpid()].sched_nice);
}

// SCHED_RESET_ON_FORK の設定だけを残して、優先度を変えることの確認
TEST_F(processPriorityTest, linux_set_keeps_reset_on_fork)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    fake_attr original = make_attr(SCHED_OTHER, 0, 0U);

    original.sched_flags = kSchedFlagResetOnFork | kSchedFlagReclaim; // [状態] - 2 つのフラグがあるスレッドとする。
    scheduler.threads[getpid()] = original;
    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    // [手順] - 優先度 10 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_process_set_priority() の戻り値が CPLAT_OK であること。

    // [確認_正常系] - フラグが SCHED_RESET_ON_FORK だけであること。
    EXPECT_EQ(kSchedFlagResetOnFork, scheduler.threads[getpid()].sched_flags);
}

// 記録の領域を確保できない場合に、優先度を変えずに失敗を返すことの確認
TEST_F(processPriorityTest, linux_set_reports_out_of_memory)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_cplat> mock_cplat;
    fake_scheduler scheduler;

    scheduler.install(mock_unistd);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr));

    // Act
    // [手順] - 優先度 10 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr);

    // Assert
    // [確認_異常系] - cplat_process_set_priority() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(0U, scheduler.set_calls.size()); // [確認_異常系] - 優先度を設定しないこと。
}

// 共通の API 以外で設定された方式も、決められた値で取得でき、取得の失敗では出力先を変えないことの確認
TEST_F(processPriorityTest, linux_get_converts_each_policy)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    fake_scheduler scheduler;
    int batch = 0;
    int idle = 0;
    int fifo = 0;
    int deadline = 0;
    int failed = 77; // [状態] - 失敗する場合の出力先に、書き換わったことが分かる値を入れる。

    scheduler.install(mock_unistd);

    // Pre-Assert

    // Act
    scheduler.threads[getpid()] = make_attr(SCHED_BATCH, 5, 0U);

    // [手順] - SCHED_BATCH の nice 値 5 の状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_batch = cplat_process_get_priority(&batch, nullptr);
    scheduler.threads[getpid()] = make_attr(SCHED_IDLE, 0, 0U);

    // [手順] - SCHED_IDLE の状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_idle = cplat_process_get_priority(&idle, nullptr);
    scheduler.threads[getpid()] = make_attr(SCHED_FIFO, 0, 10U);

    // [手順] - SCHED_FIFO の静的優先度 10 の状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_fifo = cplat_process_get_priority(&fifo, nullptr);
    scheduler.threads[getpid()] = make_attr(kSchedDeadline, 0, 0U);

    // [手順] - SCHED_DEADLINE の状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_deadline = cplat_process_get_priority(&deadline, nullptr);
    scheduler.get_errors[getpid()] = EPERM;

    // [手順] - 取得が EPERM で失敗する状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_failed = cplat_process_get_priority(&failed, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_batch);    // [確認_正常系] - SCHED_BATCH の取得の戻り値が CPLAT_OK であること。
    EXPECT_EQ(15, batch);                     // [確認_正常系] - SCHED_BATCH の値が 15 であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_idle);     // [確認_正常系] - SCHED_IDLE の取得の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, idle);                       // [確認_正常系] - SCHED_IDLE の値が 1 であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_fifo);     // [確認_正常系] - SCHED_FIFO の取得の戻り値が CPLAT_OK であること。
    EXPECT_EQ(110, fifo);                     // [確認_正常系] - SCHED_FIFO の値が 110 であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_deadline); // [確認_正常系] - SCHED_DEADLINE の取得の戻り値が CPLAT_OK であること。
    EXPECT_EQ(199, deadline);                 // [確認_正常系] - SCHED_DEADLINE の値が 199 であること。

    // [確認_異常系] - 取得の失敗の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret_failed);
    EXPECT_EQ(77, failed); // [確認_異常系] - 取得の失敗では、出力先が変わらないこと。
}

// 実 OS 上で、全スレッドの優先度が下がり、権限が不足する設定では変わらないことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-027; uuid=4e978578-9379-4e01-8a99-790a90b0ca89
TEST_F(processPriorityTest, linux_real_priority_is_lowered_and_kept_on_failure)
{
    // Arrange
    struct rlimit real_time_limit = {};
    int status = 0;

    // [状態確認] - getrlimit() の戻り値が 0 であること。
    ASSERT_EQ(0, getrlimit(RLIMIT_RTPRIO, &real_time_limit));

    if (geteuid() == 0 || real_time_limit.rlim_cur != 0U || getpriority(PRIO_PROCESS, 0U) > 10)
    {
        GTEST_SKIP() << "リアルタイムにする権限があるか、nice 値が 10 を超えているため省略します。";
    }

    // Pre-Assert

    // Act
    pid_t pid = fork(); // [手順] - 優先度を変えるプロセスを作る。
    if (pid == 0)
    {
        // [手順] - 優先度を 10 に下げ、リアルタイムの設定が失敗することを調べる。
        _exit(check_real_priority());
    }

    pid_t waited = waitpid(pid, &status, 0); // [手順] - 調べたプロセスの終了を待つ。

    // Assert
    ASSERT_GT(pid, 0);              // [状態確認] - fork() が成功すること。
    EXPECT_EQ(pid, waited);         // [確認_正常系] - 調べたプロセスを回収できること。
    EXPECT_TRUE(WIFEXITED(status)); // [確認_正常系] - 調べたプロセスが自分で終了すること。

    // [確認_正常系] - 終了コードが 0 であること。(設定、取得、失敗の結果コード、失敗の後の優先度がすべて正しいことの確認)
    EXPECT_EQ(0, WEXITSTATUS(status));
}

#elif defined(PLATFORM_WINDOWS)

// 優先度の値が境界ごとに優先度クラスへ変換され、取得では名前付きの値になることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-027; uuid=4e978578-9379-4e01-8a99-790a90b0ca89
TEST_F(processPriorityTest, windows_set_and_get_convert_boundary_values)
{
    // Arrange
    struct boundary_case
    {
        int priority;
        DWORD priority_class;
        int named_priority;
    };

    // [状態] - 優先度クラスの境界の値を用意する。
    const boundary_case cases[] = {
        {1, IDLE_PRIORITY_CLASS, 1},           {2, BELOW_NORMAL_PRIORITY_CLASS, 10},
        {10, BELOW_NORMAL_PRIORITY_CLASS, 10}, {11, NORMAL_PRIORITY_CLASS, 20},
        {20, NORMAL_PRIORITY_CLASS, 20},       {21, ABOVE_NORMAL_PRIORITY_CLASS, 27},
        {27, ABOVE_NORMAL_PRIORITY_CLASS, 27}, {28, HIGH_PRIORITY_CLASS, 34},
        {40, HIGH_PRIORITY_CLASS, 34},         {101, REALTIME_PRIORITY_CLASS, 101},
        {199, REALTIME_PRIORITY_CLASS, 101},
    };

    // Pre-Assert

    // Act & Assert
    for (const boundary_case &item : cases)
    {
        NiceMock<Mock_windows> mock_windows;
        DWORD current_class = NORMAL_PRIORITY_CLASS;
        int priority = 0;

        // [状態] - SetPriorityClass() から、指定を記録して TRUE を返すように既定動作を設定する。
        ON_CALL(mock_windows, SetPriorityClass(_, _, _, _, _))
            .WillByDefault(
                [&current_class](const char *, const int, const char *, HANDLE, DWORD priority_class)
                {
                    current_class = priority_class;
                    return TRUE;
                });

        // [状態] - GetPriorityClass() から、記録した優先度クラスを返すように既定動作を設定する。
        ON_CALL(mock_windows, GetPriorityClass(_, _, _, _))
            .WillByDefault([&current_class](const char *, const int, const char *, HANDLE) { return current_class; });

        // [手順] - 値を順に指定して cplat_process_set_priority() を呼び出す。
        int actual_ret_set = cplat_process_set_priority(item.priority, nullptr);

        // [手順] - cplat_process_get_priority() を呼び出す。
        int actual_ret_get = cplat_process_get_priority(&priority, nullptr);

        EXPECT_EQ(CPLAT_OK, actual_ret_set) << item.priority; // [確認_正常系] - 設定の戻り値が CPLAT_OK であること。

        // [確認_正常系] - 優先度クラスが期待する値であること。
        EXPECT_EQ(item.priority_class, current_class) << item.priority;
        EXPECT_EQ(CPLAT_OK, actual_ret_get) << item.priority; // [確認_正常系] - 取得の戻り値が CPLAT_OK であること。

        // [確認_正常系] - 取得した値が名前付きの値であること。
        EXPECT_EQ(item.named_priority, priority) << item.priority;
    }
}

// 指定と違う優先度クラスになった場合に、元のクラスに戻して CPLAT_ERR_PERMISSION_DENIED を返すことの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-016; uuid=b2d649a0-78a9-4050-a075-f22bac73fb70
TEST_F(processPriorityTest, windows_set_restores_class_when_priority_is_not_applied)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_error real_time_detail = {};
    cplat_error high_detail = {};
    testing::InSequence sequence;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetPriorityClass() が、最初に 1 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から NORMAL_PRIORITY_CLASS を返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, _)).WillOnce(Return(NORMAL_PRIORITY_CLASS));

    // [Pre-Assert確認_異常系] - SetPriorityClass() が REALTIME_PRIORITY_CLASS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetPriorityClass() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetPriorityClass(_, _, _, _, REALTIME_PRIORITY_CLASS)).WillOnce(Return(TRUE));

    // [Pre-Assert確認_異常系] - 設定の後に GetPriorityClass() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から、OS が下げた HIGH_PRIORITY_CLASS を返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, _)).WillOnce(Return(HIGH_PRIORITY_CLASS));

    // [Pre-Assert確認_異常系] - SetPriorityClass() が元の NORMAL_PRIORITY_CLASS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetPriorityClass() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetPriorityClass(_, _, _, _, NORMAL_PRIORITY_CLASS)).WillOnce(Return(TRUE));

    // [Pre-Assert確認_異常系] - 2 回目の設定の最初に GetPriorityClass() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から IDLE_PRIORITY_CLASS を返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, _)).WillOnce(Return(IDLE_PRIORITY_CLASS));

    // [Pre-Assert確認_異常系] - SetPriorityClass() が HIGH_PRIORITY_CLASS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetPriorityClass() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetPriorityClass(_, _, _, _, HIGH_PRIORITY_CLASS)).WillOnce(Return(TRUE));

    // [Pre-Assert確認_異常系] - 設定の後に GetPriorityClass() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から、変わっていない IDLE_PRIORITY_CLASS を返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, _)).WillOnce(Return(IDLE_PRIORITY_CLASS));

    // [Pre-Assert確認_異常系] - SetPriorityClass() が元の IDLE_PRIORITY_CLASS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - SetPriorityClass() から TRUE を返す。
    EXPECT_CALL(mock_windows, SetPriorityClass(_, _, _, _, IDLE_PRIORITY_CLASS)).WillOnce(Return(TRUE));

    // Act
    // [手順] - OS がリアルタイムを「高」に下げる状態で cplat_process_set_priority() を呼び出す。
    int actual_ret_real_time = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_REALTIME, &real_time_detail);

    // [手順] - 「高」の指定が反映されない状態で cplat_process_set_priority() を呼び出す。
    int actual_ret_high = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_HIGH, &high_detail);

    // Assert
    // [確認_異常系] - リアルタイムの設定の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret_real_time);

    // [確認_異常系] - リアルタイムの設定の詳細のコードが ERROR_PRIVILEGE_NOT_HELD であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_PRIVILEGE_NOT_HELD), real_time_detail.code);

    // [確認_異常系] - 「高」の設定の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret_high);

    // [確認_異常系] - 「高」の設定の詳細のコードが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), high_detail.code);
}

// OS の関数の失敗と、未知の優先度クラスを、結果コードと詳細で返すことの確認
TEST_F(processPriorityTest, windows_functions_report_os_failures)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    cplat_error unknown_detail = {};
    int failed = 77;  // [状態] - 失敗する場合の出力先に、書き換わったことが分かる値を入れる。
    int unknown = 77; // [状態] - 未知のクラスの場合の出力先に、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetPriorityClass() が 3 回呼び出されること。
    // [Pre-Assert手順] - GetPriorityClass() から NORMAL_PRIORITY_CLASS、失敗を表す 0、未知の値 1 を順に返す。
    EXPECT_CALL(mock_windows, GetPriorityClass(_, _, _, _))
        .WillOnce(Return(NORMAL_PRIORITY_CLASS))
        .WillOnce(Return(0U))
        .WillOnce(Return(1U));

    // [Pre-Assert確認_異常系] - SetPriorityClass() が 1 回呼び出されること。
    // [Pre-Assert手順] - SetPriorityClass() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetPriorityClass(_, _, _, _, _)).WillOnce(Return(FALSE));

    // [Pre-Assert確認_異常系] - GetLastError() が 2 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).Times(2).WillRepeatedly(Return(ERROR_ACCESS_DENIED));

    // Act
    // [手順] - SetPriorityClass() が失敗する状態で cplat_process_set_priority() を呼び出す。
    int actual_ret_set = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_HIGH, nullptr);

    // [手順] - GetPriorityClass() が失敗する状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_get = cplat_process_get_priority(&failed, nullptr);

    // [手順] - GetPriorityClass() が未知の値を返す状態で cplat_process_get_priority() を呼び出す。
    int actual_ret_unknown = cplat_process_get_priority(&unknown, &unknown_detail);

    // Assert
    // [確認_異常系] - 設定の失敗の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret_set);

    // [確認_異常系] - 取得の失敗の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret_get);
    EXPECT_EQ(77, failed);                   // [確認_異常系] - 取得の失敗では、出力先が変わらないこと。
    EXPECT_NE(CPLAT_OK, actual_ret_unknown); // [確認_異常系] - 未知のクラスの取得が失敗すること。

    // [確認_異常系] - 未知のクラスの詳細のコードが ERROR_INVALID_DATA であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_INVALID_DATA), unknown_detail.code);
    EXPECT_EQ(77, unknown); // [確認_異常系] - 未知のクラスでは、出力先が変わらないこと。
}

// 実 OS 上で、自プロセスの優先度を設定し、名前付きの値で取得できることの確認
// cplat-req: id=CPLAT-RUNTIME-FUNC-027; uuid=4e978578-9379-4e01-8a99-790a90b0ca89
TEST_F(processPriorityTest, windows_real_priority_can_be_set_and_restored)
{
    // Arrange
    int original = 0;
    int below_normal = 0;
    int calculated = 0;

    // [状態確認] - 自プロセスの優先度を取得できること。
    ASSERT_EQ(CPLAT_OK, cplat_process_get_priority(&original, nullptr));

    // Pre-Assert

    // Act
    // [手順] - 優先度 10 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret_below_normal = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, nullptr);

    // [手順] - 優先度 10 の設定の後に cplat_process_get_priority() を呼び出す。
    int actual_ret_get_below_normal = cplat_process_get_priority(&below_normal, nullptr);

    // [手順] - 計算した優先度 15 を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret_calculated = cplat_process_set_priority(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL + 5, nullptr);

    // [手順] - 優先度 15 の設定の後に cplat_process_get_priority() を呼び出す。
    int actual_ret_get_calculated = cplat_process_get_priority(&calculated, nullptr);

    // [手順] - 元の優先度を指定して cplat_process_set_priority() を呼び出す。
    int actual_ret_restore = cplat_process_set_priority(original, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_below_normal); // [確認_正常系] - 優先度 10 の設定の戻り値が CPLAT_OK であること。

    // [確認_正常系] - 優先度 10 の取得の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_get_below_normal);

    // [確認_正常系] - 優先度 10 の設定の後の値が BELOW_NORMAL であること。
    EXPECT_EQ(CPLAT_PROCESS_PRIORITY_BELOW_NORMAL, below_normal);
    EXPECT_EQ(CPLAT_OK, actual_ret_calculated);     // [確認_正常系] - 優先度 15 の設定の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_get_calculated); // [確認_正常系] - 優先度 15 の取得の戻り値が CPLAT_OK であること。

    // [確認_正常系] - 優先度 15 の設定の後の値が NORMAL であること。
    EXPECT_EQ(CPLAT_PROCESS_PRIORITY_NORMAL, calculated);
    EXPECT_EQ(CPLAT_OK, actual_ret_restore); // [確認_正常系] - 元の優先度に戻せること。
}

#endif /* PLATFORM_ */
