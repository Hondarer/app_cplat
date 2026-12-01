#include <testfw.h>
#include <mock_time.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/monotonic_time.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <time.h>
#include <type_traits>

#if defined(PLATFORM_LINUX)
    #include <cerrno>
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif

class monotonicTimeTest : public Test
{
};

// 単調時刻がtimespecと同じ配置で別の型であることの確認
TEST_F(monotonicTimeTest, layout_matches_linux_timespec_and_type_is_distinct)
{
    // Arrange
    static_assert(!std::is_same<cplat_monotonic_time, struct timespec>::value, "time types must differ");
    // Pre-Assert

    // Act

    // Assert
    EXPECT_EQ(16U, sizeof(cplat_monotonic_time));           // [確認_正常系] - 単調時刻のサイズが16 byteである。
    EXPECT_EQ(8U, alignof(cplat_monotonic_time));           // [確認_正常系] - 単調時刻のアラインメントが8 byteである。
    EXPECT_EQ(0U, offsetof(cplat_monotonic_time, tv_sec));  // [確認_正常系] - 秒部の開始位置が0である。
    EXPECT_EQ(8U, offsetof(cplat_monotonic_time, tv_nsec)); // [確認_正常系] - ナノ秒部の開始位置が8である。
#if defined(PLATFORM_LINUX)
    EXPECT_EQ(sizeof(struct timespec),
              sizeof(cplat_monotonic_time)); // [確認_正常系] - Linux timespecとサイズが一致する。
    EXPECT_EQ(alignof(struct timespec),
              alignof(cplat_monotonic_time)); // [確認_正常系] - Linux timespecとアラインメントが一致する。
    EXPECT_EQ(offsetof(struct timespec, tv_sec),
              offsetof(cplat_monotonic_time, tv_sec)); // [確認_正常系] - 秒部位置が一致する。
    EXPECT_EQ(offsetof(struct timespec, tv_nsec),
              offsetof(cplat_monotonic_time, tv_nsec)); // [確認_正常系] - ナノ秒部位置が一致する。
#endif
}

// 負の秒を含む入力が有限の正規形へ正規化されることの確認
TEST_F(monotonicTimeTest, from_parts_normalizes_signed_value)
{
    // Arrange
    cplat_monotonic_time value = {7, 8}; // [状態] - 出力先を初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_monotonic_time_from_parts(-2, 1500000000, &value); // [手順] - 負秒と超過ナノ秒から構築する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 構築に成功する。
    EXPECT_EQ(-1, value.tv_sec);         // [確認_正常系] - 正規化した秒部が-1である。
    EXPECT_EQ(500000000, value.tv_nsec); // [確認_正常系] - 正規化したナノ秒部が500000000である。
}

// 時刻点と正の時間幅の加算でゼロをまたげることの確認
TEST_F(monotonicTimeTest, add_timespan_can_cross_zero)
{
    // Arrange
    const cplat_monotonic_time value = {-1, 900000000}; // [状態] - 負の0.1秒を用意する。
    const cplat_timespan span = {0, 200000000};         // [状態] - 正の0.2秒を用意する。
    cplat_monotonic_time result = {9, 10};              // [状態] - 出力先を既知値で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_monotonic_time_add_timespan(&value, &span, &result); // [手順] - 0.2秒を加算する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);      // [確認_正常系] - 加算に成功する。
    EXPECT_EQ(0, result.tv_sec);          // [確認_正常系] - 秒部が0になる。
    EXPECT_EQ(100000000, result.tv_nsec); // [確認_正常系] - 結果が0.1秒になる。
}

// 時刻点間の負の差分が時間幅の正規形で返ることの確認
TEST_F(monotonicTimeTest, difference_returns_negative_timespan)
{
    // Arrange
    const cplat_monotonic_time left = {-1, 100000000}; // [状態] - 左辺に-0.9秒を用意する。
    const cplat_monotonic_time right = {0, 600000000}; // [状態] - 右辺に0.6秒を用意する。
    cplat_timespan difference = {9, 10};               // [状態] - 出力先を既知値で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_monotonic_time_difference(&left, &right, &difference); // [手順] - 左辺から右辺を引く。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);          // [確認_正常系] - 差分計算に成功する。
    EXPECT_EQ(-2, difference.tv_sec);         // [確認_正常系] - -1.5秒の正規化秒部が-2である。
    EXPECT_EQ(500000000, difference.tv_nsec); // [確認_正常系] - ナノ秒部が500000000である。
}

// 差分が表現不能でも時刻点の順序比較ができることの確認
TEST_F(monotonicTimeTest, compare_succeeds_when_difference_is_out_of_range)
{
    // Arrange
    const cplat_monotonic_time left = {INT64_MAX, 999999999}; // [状態] - 最大側の値を用意する。
    const cplat_monotonic_time right = {INT64_MIN, 0};        // [状態] - 最小側の値を用意する。
    int order = 0;                                            // [状態] - 比較結果を初期化する。
    cplat_timespan difference = {23, 45};                     // [状態] - 差分出力を既知値で初期化する。

    // Pre-Assert

    // Act
    int actual_compare = cplat_monotonic_time_compare(&left, &right, &order); // [手順] - 秒とナノ秒で順序比較する。
    int actual_difference =
        cplat_monotonic_time_difference(&left, &right, &difference); // [手順] - 同じ値の差分を求める。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_compare);                  // [確認_正常系] - 範囲超過差分と独立して比較に成功する。
    EXPECT_EQ(1, order);                                  // [確認_正常系] - 左辺が後の時刻である。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_difference); // [確認_異常系] - 差分の表現範囲超過を返す。
    EXPECT_EQ(23, difference.tv_sec);                     // [確認_異常系] - 失敗時に秒部を変更しない。
    EXPECT_EQ(45, difference.tv_nsec);                    // [確認_異常系] - 失敗時にナノ秒部を変更しない。
}

// OSの単調時計から正規化済みの値を取得することの確認
TEST_F(monotonicTimeTest, now_returns_normalized_value)
{
    // Arrange
    cplat_monotonic_time value = {17, 23}; // [状態] - 出力先を既知値で初期化する。
#if defined(PLATFORM_LINUX)
    Mock_time mock_time;
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_time, clock_gettime(_, _, _, CLOCK_MONOTONIC, _))
        .WillOnce(
            [](const char *, const int, const char *, clockid_t, struct timespec *timestamp)
            {
                timestamp->tv_sec = 42;
                timestamp->tv_nsec = 123456789;
                return 0;
            }); // [Pre-Assert確認_正常系] - CLOCK_MONOTONIC を指定して clock_gettime() が 1 回呼び出されること。
    // [Pre-Assert手順] - clock_gettime() から、出力引数に 42 秒 123456789 ナノ秒を設定して 0 を返す。
#endif

    // Act
    int actual_ret = cplat_monotonic_time_now(&value); // [手順] - 現在の単調時刻を取得する。

    // Assert
#if defined(PLATFORM_LINUX)
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - Linuxで単調時刻を取得する。
    EXPECT_EQ(42, value.tv_sec);         // [確認_正常系] - OSの秒値を保持する。
    EXPECT_EQ(123456789, value.tv_nsec); // [確認_正常系] - OSのナノ秒値を保持する。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_TRUE(actual_ret == CPLAT_OK ||
                actual_ret ==
                    CPLAT_ERR_UNSUPPORTED); // [確認_正常系] - Windows 10以降で取得し、それ以前を未対応とする。
    if (actual_ret == CPLAT_OK)
    {
        EXPECT_GE(value.tv_sec, 0);           // [確認_正常系] - OS起動後の秒値は非負である。
        EXPECT_GE(value.tv_nsec, 0);          // [確認_正常系] - ナノ秒部が0以上である。
        EXPECT_LT(value.tv_nsec, 1000000000); // [確認_正常系] - ナノ秒部が1秒未満である。
    }
#endif
}

// 出力先の省略を OS 時計へアクセスする前に拒否することの確認
TEST_F(monotonicTimeTest, now_rejects_null_output)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    Mock_time mock_time;
#elif defined(PLATFORM_WINDOWS)
    Mock_windows mock_windows;
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_time, clock_gettime(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - clock_gettime() が呼び出されないこと。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_windows, GetProcAddress(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetProcAddress() が呼び出されないこと。
#endif

    // Act
    int actual_ret = cplat_monotonic_time_now(nullptr); // [手順] - 出力先を省略して取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret); // [確認_異常系] - 不正な出力先を拒否する。
}

#if defined(PLATFORM_LINUX)
// Linux の単調時計取得失敗時に出力値を維持することの確認
TEST_F(monotonicTimeTest, now_preserves_output_when_clock_gettime_fails)
{
    // Arrange
    Mock_time mock_time;
    cplat_monotonic_time value = {17, 23}; // [状態] - 失敗時の保持を確認する既知値を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_time, clock_gettime(_, _, _, CLOCK_MONOTONIC, _))
        .WillOnce(
            [](const char *, const int, const char *, clockid_t, struct timespec *)
            {
                errno = EIO;
                return -1;
            });
    // [Pre-Assert確認_異常系] - CLOCK_MONOTONIC の取得を 1 回試みること。
    // [Pre-Assert手順] - clock_gettime() から EIO を設定して -1 を返す。

    // Act
    int actual_ret = cplat_monotonic_time_now(&value); // [手順] - OS時計の取得を失敗させる。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - OS時計の失敗を返す。
    EXPECT_EQ(17, value.tv_sec);     // [確認_異常系] - 秒部を保持する。
    EXPECT_EQ(23, value.tv_nsec);    // [確認_異常系] - ナノ秒部を保持する。
}
#elif defined(PLATFORM_WINDOWS)
// 高精度単調時計 API が利用できない場合に出力値を維持することの確認
TEST_F(monotonicTimeTest, now_preserves_output_when_precise_clock_is_unavailable)
{
    // Arrange
    Mock_windows mock_windows;
    cplat_monotonic_time value = {17, 23}; // [状態] - 失敗時の保持を確認する既知値を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_windows, GetProcAddress(_, _, _, _, _))
        .Times(testing::AtMost(1))
        .WillRepeatedly(testing::Return(
            static_cast<FARPROC>(nullptr))); // [Pre-Assert確認_正常系] - GetProcAddress() が 1 回以下呼び出されること。
    // [Pre-Assert手順] - GetProcAddress() から nullptr を返す。

    // Act
    int actual_ret = cplat_monotonic_time_now(&value); // [手順] - API が見つからない状態で取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret); // [確認_異常系] - API 未対応を返す。
    EXPECT_EQ(17, value.tv_sec);                  // [確認_異常系] - 秒部を保持する。
    EXPECT_EQ(23, value.tv_nsec);                 // [確認_異常系] - ナノ秒部を保持する。
}
#endif /* PLATFORM_ */
