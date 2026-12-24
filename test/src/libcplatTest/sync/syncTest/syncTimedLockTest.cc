#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include "syncTestHelper.h"
#include "../../../cplat_test_wait_timer.h"

#include <ostream>
#include <string>
#include <vector>

#if defined(PLATFORM_LINUX)
    #include <errno.h>
    #include <mock_pthread.h>
    #include <mock_time.h>
#endif

using testing::_;
using testing::Invoke;
using testing::NiceMock;

// 期限付きの待機の対象とするロックの種類
enum class TimedLockKind : int64_t
{
    Local,
    Interprocess,
    InterprocessRwlockShared,
    InterprocessRwlockExclusive
};

struct TimedLockParam
{
    const char *name;
    TimedLockKind kind;
};

void PrintTo(const TimedLockParam &, std::ostream *);
void PrintTo(const TimedLockParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", kind: " << static_cast<int64_t>(p.kind);
}

// 時計が返す時刻を、起点からの秒数で設定する。
static int set_test_time(cplat_monotonic_time *time, const int64_t seconds)
{
    time->tv_sec = seconds;
    time->tv_nsec = 0;
    return CPLAT_OK;
}

// 先に保持したロックを、時計の取得の中で解放できるようにする fixture
// 待機する側は期限を確かめるたびに時計を取得するため、別のスレッドを使わずに、待機の途中の解放を決まった順序で起こせる。
class syncTimedLockTest : public testing::TestWithParam<TimedLockParam>
{
  protected:
    // [サブ手順 名前=syncTimedLockTest.SetUp]
    void SetUp() override
    {
#if defined(PLATFORM_LINUX)
        // [状態] - open() から、1 回目は kFakeFd、2 回目以降は kFakeFd2 を返すように既定動作を設定する。
        ON_CALL(os_.fcntl, open(_, _, _, _, _, _))
            .WillByDefault(Invoke([this](const char *, int, const char *, const char *, int, mode_t)
                                  { return (open_count_++ == 0) ? kFakeFd : kFakeFd2; }));
        // [状態] - flock() から、ほかの記述子がロックを保持している間は errno に EWOULDBLOCK を設定して -1、それ以外は 0 を返すように既定動作を設定する。
        ON_CALL(sys_file_, flock(_, _, _, _, _))
            .WillByDefault(Invoke([this](const char *, int, const char *, int fd, int operation)
                                  { return FakeFlock(fd, operation); }));
        const char *path = kLockIdentity;
#else
        make_test_interprocess_path(path_, sizeof(path_), "timed_lock");
        const char *path = path_;
#endif /* PLATFORM_LINUX */

        // [状態] - 対象の種類のロックを開き、排他で保持しておく。
        // [状態確認] - OpenAndHoldLock() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, OpenAndHoldLock(path));
    }
    // [サブ手順終了]

    void TearDown() override
    {
        // local lock は、保持したまま破棄できないため、先に解放する。プロセス間のロックは dispose が解放する。
        if (local_ != nullptr && held_ != 0)
        {
            cplat_local_lock_unlock(local_);
        }

        cplat_local_lock_dispose(local_);
        cplat_interprocess_lock_dispose(waiter_);
        cplat_interprocess_lock_dispose(holder_);
        cplat_interprocess_rwlock_dispose(rwlock_waiter_);
        cplat_interprocess_rwlock_dispose(rwlock_holder_);
#if defined(PLATFORM_WINDOWS)
        (void)TEST_INTERPROCESS_UNLINK(path_);
#endif /* PLATFORM_WINDOWS */
    }

    // 対象の種類のロックを開いて排他で保持し、最初に失敗した結果コードを返す。
    int OpenAndHoldLock(const char *path)
    {
        int actual_ret;

        if (GetParam().kind == TimedLockKind::Local)
        {
            actual_ret = cplat_local_lock_create(&local_);
            if (actual_ret == CPLAT_OK)
            {
                actual_ret = cplat_local_lock_lock(local_, cplat_test_timespan_zero());
            }
        }
        else if (GetParam().kind == TimedLockKind::Interprocess)
        {
            actual_ret = cplat_interprocess_lock_open(path, 0U, &holder_);
            if (actual_ret == CPLAT_OK)
            {
                actual_ret = cplat_interprocess_lock_open(path, 0U, &waiter_);
            }
            if (actual_ret == CPLAT_OK)
            {
                actual_ret = cplat_interprocess_lock_lock(holder_, cplat_test_timespan_zero());
            }
        }
        else
        {
            actual_ret = cplat_interprocess_rwlock_open(path, 0U, &rwlock_holder_);
            if (actual_ret == CPLAT_OK)
            {
                actual_ret = cplat_interprocess_rwlock_open(path, 0U, &rwlock_waiter_);
            }
            if (actual_ret == CPLAT_OK)
            {
                actual_ret = cplat_interprocess_rwlock_lock_exclusive(rwlock_holder_, cplat_test_timespan_zero());
            }
        }

        held_ = (actual_ret == CPLAT_OK) ? 1 : 0;

        return actual_ret;
    }

    // 保持しているロックを解放する。
    void ReleaseHeldLock()
    {
        if (GetParam().kind == TimedLockKind::Local)
        {
            cplat_local_lock_unlock(local_);
        }
        else if (GetParam().kind == TimedLockKind::Interprocess)
        {
            (void)cplat_interprocess_lock_unlock(holder_);
        }
        else
        {
            (void)cplat_interprocess_rwlock_unlock(rwlock_holder_);
        }

        held_ = 0;
    }

    // 対象の種類の取得関数を呼び出す。
    int LockWithTimeout(const cplat_timespan timeout)
    {
        int actual_ret;

        if (GetParam().kind == TimedLockKind::Local)
        {
            actual_ret = cplat_local_lock_lock(local_, timeout);
        }
        else if (GetParam().kind == TimedLockKind::Interprocess)
        {
            actual_ret = cplat_interprocess_lock_lock(waiter_, timeout);
        }
        else if (GetParam().kind == TimedLockKind::InterprocessRwlockShared)
        {
            actual_ret = cplat_interprocess_rwlock_lock_shared(rwlock_waiter_, timeout);
        }
        else
        {
            actual_ret = cplat_interprocess_rwlock_lock_exclusive(rwlock_waiter_, timeout);
        }

        if (actual_ret == CPLAT_OK)
        {
            held_ = 1;
        }

        return actual_ret;
    }

#if defined(PLATFORM_LINUX)
    // 排他の保持者が 1 つだけの flock() を模擬する。
    int FakeFlock(const int fd, const int operation)
    {
        if (operation == LOCK_UN)
        {
            if (flock_owner_ == fd)
            {
                flock_owner_ = -1;
            }
            return 0;
        }

        if (flock_owner_ != -1 && flock_owner_ != fd)
        {
            errno = EWOULDBLOCK;
            return -1;
        }

        flock_owner_ = fd;
        return 0;
    }

    InterprocessOpenMocks os_;
    NiceMock<Mock_sys_file> sys_file_;
    int open_count_ = 0;
    int flock_owner_ = -1;
#else
    char path_[256] = {};
#endif /* PLATFORM_LINUX */

    NiceMock<Mock_cplat> mock_cplat_;
    int clock_count_ = 0;
    int held_ = 0; // 保持側と待機側のどちらかがロックを保持している間は 1

  private:
    cplat_local_lock *local_ = nullptr;
    cplat_interprocess_lock *holder_ = nullptr;
    cplat_interprocess_lock *waiter_ = nullptr;
    cplat_interprocess_rwlock *rwlock_holder_ = nullptr;
    cplat_interprocess_rwlock *rwlock_waiter_ = nullptr;
};

// 長い期限で待機している途中に解放されたロックを取得できることの確認
// 残り時間の全部を 1 回で待機する実装では、解放を起こす 5 回目の時計の取得より先に期限に達し、CPLAT_ERR_TIMEOUT になる。
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, acquires_lock_released_during_wait)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_monotonic_time_now() が 5 回呼び出されること。(期限の作成で 1 回、待機の前の期限の確認で 4 回であることの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から製品 (prod) の処理へ委譲し、5 回目は保持しているロックを解放してから委譲する。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(5)
        .WillRepeatedly(Invoke(
            [this](cplat_monotonic_time *time)
            {
                clock_count_++;
                if (clock_count_ == 5)
                {
                    ReleaseHeldLock();
                }
                return delegate_real_cplat_monotonic_time_now(time);
            }));

    // Act
    // 期限は、4 回の短い待機が CI の負荷で延びても達しない長さにする。取得できた時点で戻るため、所要時間は延びない。
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(10000)); // [手順] - 期限 10 秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_OK であること。
}

// 最後の待機の間に解放されたロックを、期限を過ぎた後でも取得できることの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, acquires_lock_released_during_last_wait)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_monotonic_time_now() が 2 回呼び出されること。(待機の後は、期限の確認より先に取得を試みることの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、2 回目までは時刻 0、3 回目以降は時刻 1 秒を設定して CPLAT_OK を返す。2 回目は、保持しているロックを解放してから返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(2)
        .WillRepeatedly(Invoke(
            [this](cplat_monotonic_time *time)
            {
                clock_count_++;
                if (clock_count_ == 2)
                {
                    ReleaseHeldLock();
                }
                return set_test_time(time, (clock_count_ <= 2) ? 0 : 1);
            }));

    // Act
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(1)); // [手順] - 期限 1 ミリ秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_OK であること。
}

// 解放されないロックの待機が、期限の後に CPLAT_ERR_TIMEOUT を返すことの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, reports_timeout_when_lock_is_not_released)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_monotonic_time_now() が 3 回呼び出されること。(期限の作成、待機の前、待機の後の再試行の後で 1 回ずつであることの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、2 回目までは時刻 0、3 回目は時刻 1 秒を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(3)
        .WillRepeatedly(Invoke(
            [this](cplat_monotonic_time *time)
            {
                clock_count_++;
                return set_test_time(time, (clock_count_ <= 2) ? 0 : 1);
            }));

    // Act
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(1)); // [手順] - 期限 1 ミリ秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
}

// 期限 0 の指定では待機せずに CPLAT_ERR_BUSY を返すことの確認
// 待機の前には必ず期限を確認するため、時計を取得しないことで、待機に入らないことを判定する。
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, reports_busy_without_waiting_when_timeout_is_zero)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_monotonic_time_now() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_)).Times(0);

    // Act
    int actual_ret =
        LockWithTimeout(cplat_test_timespan_zero()); // [手順] - 期限 0 を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, actual_ret);
}

#if defined(PLATFORM_WINDOWS)
// すぐに取得できるロックと、期限 0 で取得できないロックで、タイマーを作らないことの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, does_not_create_timer_without_waiting)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    expect_no_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_no_timer 回数=PARAM]
    EXPECT_CALL(mock_windows, Sleep(_, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系 回数=PARAM] - Sleep() が呼び出されないこと。

    // Act
    int actual_ret_busy =
        LockWithTimeout(cplat_test_timespan_zero()); // [手順] - 期限 0 を指定して LockWithTimeout() を呼び出す。
    ReleaseHeldLock();                               // [手順] - 保持しているロックを解放する。
    int actual_ret_free = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(10000)); // [手順] - 期限 10 秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - 期限 0 の LockWithTimeout() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, actual_ret_busy);
    // [確認_正常系 回数=PARAM] - 解放の後の LockWithTimeout() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_free);
}

// 待機の長さが残り時間と 1 ミリ秒の短いほうになり、再試行の間に 1 つのタイマーを使い回すことの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, waits_for_shorter_of_remaining_and_interval_with_one_timer)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;
    std::vector<LONGLONG> actual_due_times;

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、時刻 0、0、1.6、2 ミリ秒を順に返す。
    EXPECT_CALL(mock_cplat_, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(wait_timer_clock({0, 0, 1600000, 2000000}));
    expect_one_wait_timer(mock_windows); // [サブ手順参照 名前=waitTimer.expect_one_timer 回数=PARAM]
    // [Pre-Assert確認_正常系 回数=PARAM] - SetWaitableTimer() が kFakeWaitTimer を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - SetWaitableTimer() から、設定した相対時間を記録して TRUE を返す。
    EXPECT_CALL(mock_windows, SetWaitableTimer(_, _, _, kFakeWaitTimer, _, _, _, _, _))
        .Times(2)
        .WillRepeatedly(
            [&actual_due_times](const char *, const int, const char *, HANDLE, const LARGE_INTEGER *due_time, LONG,
                                PTIMERAPCROUTINE, LPVOID, BOOL)
            {
                actual_due_times.push_back(due_time->QuadPart);
                return TRUE;
            });
    // [Pre-Assert確認_正常系 回数=PARAM] - WaitForMultipleObjects() が 1、FALSE、INFINITE を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - WaitForMultipleObjects() から WAIT_OBJECT_0 を返す。
    EXPECT_CALL(mock_windows, WaitForMultipleObjects(_, _, _, 1U, _, FALSE, INFINITE))
        .Times(2)
        .WillRepeatedly(testing::Return(WAIT_OBJECT_0));

    // Act
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(2)); // [手順] - 期限 2 ミリ秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [確認_正常系 回数=PARAM] - actual_due_times が {-10000, -4000} であること。(残り 2 ミリ秒では 1 ミリ秒、残り 0.4 ミリ秒では 0.4 ミリ秒を待つことの確認)
    EXPECT_EQ((std::vector<LONGLONG>{-10000, -4000}), actual_due_times);
}

// タイマーの作成に失敗した場合に、取得せずにエラーを返し、Sleep() に切り替えないことの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, reports_timer_creation_failure_without_acquiring)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    inject_wait_timer_failure(mock_windows,
                              kWaitTimerFailures[0]); // [サブ手順参照 名前=waitTimer.inject_failure 回数=PARAM]

    // Act
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(1000)); // [手順] - 期限 1 秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);

    // Act_2
    ReleaseHeldLock(); // [手順] - 保持しているロックを解放する。
    int actual_ret_again =
        LockWithTimeout(cplat_test_timespan_zero()); // [手順] - 期限 0 を指定して LockWithTimeout() を呼び出す。

    // Assert_2
    // [確認_正常系 回数=PARAM] - 解放の後の LockWithTimeout() の戻り値が CPLAT_OK であること。(失敗したときに取得していないことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_again);
}

// 時間の設定に失敗した場合に、取得せずにエラーを返し、タイマーを閉じることの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, reports_timer_setting_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    inject_wait_timer_failure(mock_windows,
                              kWaitTimerFailures[1]); // [サブ手順参照 名前=waitTimer.inject_failure 回数=PARAM]

    // Act
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(1000)); // [手順] - 期限 1 秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
}

// 待機に失敗した場合に、取得せずにエラーを返し、タイマーを閉じることの確認
// [サブ手順参照 名前=syncTimedLockTest.SetUp 回数=PARAM]
TEST_P(syncTimedLockTest, reports_timer_wait_failure)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;

    // Pre-Assert
    inject_wait_timer_failure(mock_windows,
                              kWaitTimerFailures[2]); // [サブ手順参照 名前=waitTimer.inject_failure 回数=PARAM]

    // Act
    int actual_ret = LockWithTimeout(
        cplat_test_timespan_from_milliseconds(1000)); // [手順] - 期限 1 秒を指定して LockWithTimeout() を呼び出す。

    // Assert
    // [確認_異常系 回数=PARAM] - LockWithTimeout() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret);
}
#endif /* PLATFORM_WINDOWS */

INSTANTIATE_TEST_SUITE_P(
    , syncTimedLockTest,
    testing::Values(TimedLockParam{"local", TimedLockKind::Local},
                    TimedLockParam{"interprocess", TimedLockKind::Interprocess},
                    TimedLockParam{"interprocess_rwlock_shared", TimedLockKind::InterprocessRwlockShared},
                    TimedLockParam{"interprocess_rwlock_exclusive", TimedLockKind::InterprocessRwlockExclusive}),
    [](const testing::TestParamInfo<TimedLockParam> &param_info) { return std::string(param_info.param.name); });

#if defined(PLATFORM_LINUX)

// 待機の長さが、残り時間と 1 ミリ秒の短いほうになることの確認
TEST(syncTimedLockIntervalTest, waits_for_shorter_of_remaining_and_interval)
{
    // Arrange
    cplat_local_lock *lock = nullptr;
    // [状態] - local lock を生成する。
    // [状態確認] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_lock_create(&lock));
    // [状態] - local lock を保持しておく。
    // [状態確認] - cplat_local_lock_lock() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_lock_lock(lock, cplat_test_timespan_zero()));
    NiceMock<Mock_time> mock_time;
    NiceMock<Mock_cplat> mock_cplat;
    const int64_t clock_ns[] = {0, 0, 1600000, 2000000}; // [状態] - 時計が返す時刻を 0、0、1.6、2 ミリ秒とする。
    size_t clock_count = 0;
    std::vector<long> actual_waits;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、clock_ns の時刻を順に設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(4)
        .WillRepeatedly(Invoke(
            [&clock_count, &clock_ns](cplat_monotonic_time *time)
            {
                time->tv_sec = 0;
                time->tv_nsec = clock_ns[(clock_count < 3) ? clock_count : 3];
                clock_count++;
                return CPLAT_OK;
            }));
    // [Pre-Assert確認_正常系] - nanosleep() が 2 回呼び出されること。
    // [Pre-Assert手順] - nanosleep() から、指定された長さを記録して 0 を返す。
    EXPECT_CALL(mock_time, nanosleep(_, _, _, _, _))
        .Times(2)
        .WillRepeatedly(Invoke(
            [&actual_waits](const char *, int, const char *, const struct timespec *req, struct timespec *)
            {
                actual_waits.push_back(req->tv_sec * 1000000000L + req->tv_nsec);
                return 0;
            }));

    // Act
    int actual_ret =
        cplat_local_lock_lock(lock, cplat_test_timespan_from_milliseconds(
                                        2)); // [手順] - 期限 2 ミリ秒を指定して cplat_local_lock_lock() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_local_lock_lock() の戻り値が CPLAT_ERR_TIMEOUT であること。
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [確認_正常系] - actual_waits が {1000000, 400000} であること。(残り 2 ミリ秒では 1 ミリ秒、残り 0.4 ミリ秒では 0.4 ミリ秒を待つことの確認)
    EXPECT_EQ((std::vector<long>{1000000L, 400000L}), actual_waits);

    // Cleanup
    cplat_local_lock_unlock(lock);
    cplat_local_lock_dispose(lock);
}

// 最後の待機の間に終了した thread を、期限を過ぎた後でも回収できることの確認
TEST(syncTimedJoinTest, joins_thread_finished_during_last_wait)
{
    // Arrange
    cplat_thread *thread = nullptr;
    // [状態] - thread を生成する。
    // [状態確認] - cplat_thread_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_thread_create(&thread, [](void *) {}, nullptr));
    NiceMock<Mock_pthread> mock_pthread;
    NiceMock<Mock_cplat> mock_cplat;
    int clock_count = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - pthread_tryjoin_np() が 2 回呼び出されること。
    // [Pre-Assert手順] - pthread_tryjoin_np() から、時計の 2 回目の取得より前は EBUSY を返し、以降は thread の終了を待って回収した結果を返す。
    EXPECT_CALL(mock_pthread, pthread_tryjoin_np(_, _, _, _, _))
        .Times(2)
        .WillRepeatedly(Invoke(
            [&clock_count](const char *file, int line, const char *func, pthread_t native, void **value) -> int
            { return (clock_count < 2) ? EBUSY : delegate_real_pthread_join(file, line, func, native, value); }));
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 2 回呼び出されること。(待機の後は、期限の確認より先に終了を確認することの確認)
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、2 回目までは時刻 0、3 回目以降は時刻 1 秒を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(2)
        .WillRepeatedly(Invoke(
            [&clock_count](cplat_monotonic_time *time)
            {
                clock_count++;
                return set_test_time(time, (clock_count <= 2) ? 0 : 1);
            }));

    // Act
    int actual_ret = cplat_thread_join(
        thread,
        cplat_test_timespan_from_milliseconds(1)); // [手順] - 期限 1 ミリ秒を指定して cplat_thread_join() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_thread_join() の戻り値が CPLAT_OK であること。

    // Cleanup
    if (actual_ret != CPLAT_OK)
    {
        cplat_thread_detach(thread);
    }
}

// 終了しない thread の待ち合わせが、待機の後にもう一度終了を確認してから CPLAT_ERR_TIMEOUT を返すことの確認
TEST(syncTimedJoinTest, reports_timeout_after_final_check)
{
    // Arrange
    cplat_thread *thread = nullptr;
    // [状態] - thread を生成する。
    // [状態確認] - cplat_thread_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_thread_create(&thread, [](void *) {}, nullptr));
    NiceMock<Mock_pthread> mock_pthread;
    NiceMock<Mock_cplat> mock_cplat;
    int clock_count = 0;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - pthread_tryjoin_np() が 2 回呼び出されること。
    // [Pre-Assert手順] - pthread_tryjoin_np() から 2 回とも EBUSY を返す。
    EXPECT_CALL(mock_pthread, pthread_tryjoin_np(_, _, _, _, _)).Times(2).WillRepeatedly(Return(EBUSY));
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、2 回目までは時刻 0、3 回目は時刻 1 秒を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(3)
        .WillRepeatedly(Invoke(
            [&clock_count](cplat_monotonic_time *time)
            {
                clock_count++;
                return set_test_time(time, (clock_count <= 2) ? 0 : 1);
            }));

    // Act
    int actual_ret = cplat_thread_join(
        thread,
        cplat_test_timespan_from_milliseconds(1)); // [手順] - 期限 1 ミリ秒を指定して cplat_thread_join() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_TIMEOUT,
              actual_ret); // [確認_異常系] - cplat_thread_join() の戻り値が CPLAT_ERR_TIMEOUT であること。

    // Cleanup
    cplat_thread_detach(thread);
}

#endif /* PLATFORM_LINUX */
