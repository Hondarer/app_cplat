#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include "syncTestHelper.h"
#if defined(PLATFORM_LINUX)
    #include <mock_time.h>
#endif

// 待機時間 0 ms の指定で待機処理に入らず CPLAT_OK を返すことの確認
// 経過時間には負荷による実行の遅れも含まれるため、待機の有無を時間では判定せず、
// 両 OS で cplat_monotonic_time_now()、Linux ではさらに nanosleep() が呼ばれないことを監視する。
// Windows のタイマーと Sleep() を使わないことは、syncWaitTimerWindowsTest.cc で確かめる。
TEST(syncSleepMsTest, zero_returns_immediately)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
#if defined(PLATFORM_LINUX)
    testing::NiceMock<Mock_time> mock_time;
#endif /* PLATFORM_LINUX */

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が呼び出されないこと。(0 ms では時計を読まず no_wait になることの確認)
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(testing::_)).Times(0);
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - nanosleep() が呼び出されないこと。(待機ループに入らないことの確認)
    EXPECT_CALL(mock_time, nanosleep(testing::_, testing::_, testing::_, testing::_, testing::_)).Times(0);
#endif /* PLATFORM_LINUX */

    // Act
    int actual_result = cplat_sleep(
        cplat_test_timespan_from_milliseconds(0)); // [手順] - 待機時間に 0 ms を指定して cplat_sleep() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_result); // [確認_正常系] - cplat_sleep() の戻り値が CPLAT_OK であること。
}

// 有限負値の待機時間の指定で待機処理に入らず CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
// 経過時間には負荷による実行の遅れも含まれるため、待機の有無を時間では判定せず、
// 両 OS で cplat_monotonic_time_now()、Linux ではさらに nanosleep() が呼ばれないことを監視する。
// Windows のタイマーと Sleep() を使わないことは、syncWaitTimerWindowsTest.cc で確かめる。
TEST(syncSleepMsTest, negative_returns_immediately)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
#if defined(PLATFORM_LINUX)
    testing::NiceMock<Mock_time> mock_time;
#endif /* PLATFORM_LINUX */

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が呼び出されないこと。(期限作成時の引数エラーで戻ることの確認)
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(testing::_)).Times(0);
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_異常系] - nanosleep() が呼び出されないこと。(待機ループに入らないことの確認)
    EXPECT_CALL(mock_time, nanosleep(testing::_, testing::_, testing::_, testing::_, testing::_)).Times(0);
#endif /* PLATFORM_LINUX */

    // Act
    int actual_result = cplat_sleep(
        cplat_test_timespan_from_milliseconds(-1)); // [手順] - 有限負値の待機時間 -1 ms を指定して cplat_sleep() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_sleep() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_result);
}

// 指定した待機時間以上が経過することの確認
TEST(syncSleepMsTest, elapses_at_least_specified_duration)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    testing::NiceMock<Mock_time> mock_time;
    testing::NiceMock<Mock_cplat> mock_cplat;
#endif                        /* PLATFORM_LINUX */
    const int target_ms = 50; // [状態] - 待機時間の指示値を 50 ms とする。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - 開始時刻、待機前、待機後の時計を指定どおり取得すること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、出力引数に 1 回目と 2 回目は 0 秒 0 ナノ秒、3 回目は 0 秒 50000000 ナノ秒を設定して、毎回 CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(3)
        .WillOnce(
            [](cplat_monotonic_time *value_out) -> int
            {
                value_out->tv_sec = 0;
                value_out->tv_nsec = 0;
                return CPLAT_OK;
            })
        .WillOnce(
            [](cplat_monotonic_time *value_out) -> int
            {
                value_out->tv_sec = 0;
                value_out->tv_nsec = 0;
                return CPLAT_OK;
            })
        .WillOnce(
            [](cplat_monotonic_time *value_out) -> int
            {
                value_out->tv_sec = 0;
                value_out->tv_nsec = 50000000;
                return CPLAT_OK;
            });
    EXPECT_CALL(mock_time, nanosleep(_, _, _, _, _))
        .WillOnce(
            [](const char *, int, const char *, const struct timespec *req, struct timespec *) -> int
            {
                EXPECT_EQ(0, req->tv_sec);
                // [Pre-Assert確認_正常系] - req->tv_sec が 0 であること。(50 ms の秒部が 0 であることの確認)
                EXPECT_EQ(50000000L, req->tv_nsec);
                // [Pre-Assert確認_正常系] - req->tv_nsec が 50000000L であること。(50 ms が 50000000 ナノ秒であることの確認)
                return 0;
            }); // [Pre-Assert確認_正常系] - nanosleep() が 1 回呼び出されること。
                // [Pre-Assert手順] - nanosleep() から 0 を返す。
#endif          /* PLATFORM_LINUX */

    // Act
#if defined(PLATFORM_LINUX)
    cplat_sleep(cplat_test_timespan_from_milliseconds(
        target_ms)); // [手順] - 待機時間に target_ms を指定して cplat_sleep() を呼び出す。
#else
    uint64_t before = test_monotonic_ms(); // [状態] - 呼び出し前の単調増加時刻を取得する。
    cplat_sleep(cplat_test_timespan_from_milliseconds(
        target_ms)); // [手順] - 待機時間に target_ms を指定して cplat_sleep() を呼び出す。
    uint64_t after =
        test_monotonic_ms(); // [手順] - 呼び出し後の単調増加時刻を得るため、test_monotonic_ms() を呼び出す。
#endif /* PLATFORM_LINUX */

    // Assert
#if defined(PLATFORM_LINUX)
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(nanosleep() が 50 ms 相当で呼び出されたことの確認)
#else
    // Windows の GetTickCount64 は ~15 ms 精度のため余裕を持って判定する。
    // [確認_正常系] - after - before が target_ms - 15U 以上であること。(GetTickCount64 の 15 ms 精度を差し引き、指定ミリ秒以上経過していることの確認)
    EXPECT_GE(after - before, (uint64_t)target_ms - 15U);
#endif /* PLATFORM_LINUX */
}
