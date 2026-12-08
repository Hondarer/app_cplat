#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/result.h>
#include <cplat/clock/deadline.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/timespan.h>
#include <cstddef>
#include <cstdint>

using testing::_;
using testing::DoAll;
using testing::Return;
using testing::SetArgPointee;

class deadlineTest : public Test
{
};

// 期限の型が 24 byte の公開 ABI の配置であることの確認
TEST_F(deadlineTest, deadline_layout_matches_public_abi)
{
    // Arrange
    static_assert(sizeof(cplat_deadline) == 24U, "deadline layout size mismatch");
    static_assert(alignof(cplat_deadline) == 8U, "deadline layout alignment mismatch");
    static_assert(offsetof(cplat_deadline, monotonic) == 0U, "deadline monotonic offset mismatch");
    static_assert(offsetof(cplat_deadline, infinite) == 16U, "deadline infinite offset mismatch");
    static_assert(offsetof(cplat_deadline, no_wait) == 20U, "deadline no_wait offset mismatch");

    // Pre-Assert

    // Act

    // Assert
    EXPECT_EQ(24U, sizeof(cplat_deadline)); // [確認_正常系] - 期限の型のサイズが 24 byte であること。
    EXPECT_EQ(8U, alignof(cplat_deadline)); // [確認_正常系] - 期限の型のアラインメントが 8 byte であること。
    EXPECT_EQ(16U, offsetof(cplat_deadline, infinite)); // [確認_正常系] - infinite の開始位置が 16 であること。
    EXPECT_EQ(20U, offsetof(cplat_deadline, no_wait));  // [確認_正常系] - no_wait の開始位置が 20 であること。
}

// 待機の時間として有効な時間幅を判定することの確認
TEST_F(deadlineTest, is_valid_timeout_accepts_infinity_and_non_negative_normalized_values)
{
    // Arrange
    const cplat_timespan infinity = {0, -1};              // [状態] - 無期限を用意する。
    const cplat_timespan zero = {0, 0};                   // [状態] - 時間幅 0 を用意する。
    const cplat_timespan maximum_nsec = {1, 999999999};   // [状態] - ナノ秒部が上限の有限値を用意する。
    const cplat_timespan negative = {-1, 999999999};      // [状態] - 負の時間幅を用意する。
    const cplat_timespan negative_nsec = {0, -2};         // [状態] - ナノ秒部が負の値を用意する。
    const cplat_timespan overflow_nsec = {0, 1000000000}; // [状態] - ナノ秒部が範囲外の値を用意する。

    // Pre-Assert

    // Act
    const bool actual_infinity = cplat_timespan_is_valid_timeout(infinity);    // [手順] - 無期限を判定する。
    const bool actual_zero = cplat_timespan_is_valid_timeout(zero);            // [手順] - 時間幅 0 を判定する。
    const bool actual_maximum = cplat_timespan_is_valid_timeout(maximum_nsec); // [手順] - 上限のナノ秒部を判定する。
    const bool actual_negative = cplat_timespan_is_valid_timeout(negative);    // [手順] - 負の時間幅を判定する。
    const bool actual_negative_nsec =
        cplat_timespan_is_valid_timeout(negative_nsec); // [手順] - 負のナノ秒部を判定する。
    const bool actual_overflow =
        cplat_timespan_is_valid_timeout(overflow_nsec); // [手順] - 範囲外のナノ秒部を判定する。

    // Assert
    EXPECT_TRUE(actual_infinity);       // [確認_正常系] - 無期限が有効であること。
    EXPECT_TRUE(actual_zero);           // [確認_正常系] - 時間幅 0 が有効であること。
    EXPECT_TRUE(actual_maximum);        // [確認_正常系] - ナノ秒部が 999,999,999 の値が有効であること。
    EXPECT_FALSE(actual_negative);      // [確認_異常系] - 負の時間幅が無効であること。
    EXPECT_FALSE(actual_negative_nsec); // [確認_異常系] - ナノ秒部が負の値が無効であること。
    EXPECT_FALSE(actual_overflow);      // [確認_異常系] - ナノ秒部が 1,000,000,000 の値が無効であること。
}

// 待機のミリ秒が無期限を -1 にし、端数を切り上げ、INT32_MAX で飽和することの確認
TEST_F(deadlineTest, to_wait_milliseconds_rounds_up_and_saturates)
{
    // Arrange
    const cplat_timespan infinity = {0, -1};                   // [状態] - 無期限を用意する。
    const cplat_timespan zero = {0, 0};                        // [状態] - 時間幅 0 を用意する。
    const cplat_timespan one_nanosecond = {0, 1};              // [状態] - 1 ナノ秒を用意する。
    const cplat_timespan exact = {1, 500000000};               // [状態] - 1.5 秒を用意する。
    const cplat_timespan fraction = {1, 500000001};            // [状態] - 1.5 秒と 1 ナノ秒を用意する。
    const cplat_timespan maximum = {2147483, 647000000};       // [状態] - INT32_MAX ミリ秒ちょうどの値を用意する。
    const cplat_timespan above_maximum = {2147483, 647000001}; // [状態] - INT32_MAX ミリ秒を端数で超える値を用意する。
    const cplat_timespan large_seconds = {2147484, 0};         // [状態] - 秒部で INT32_MAX ミリ秒を超える値を用意する。
    int32_t actual_infinity = 0;
    int32_t actual_zero = 7;
    int32_t actual_one_nanosecond = 0;
    int32_t actual_exact = 0;
    int32_t actual_fraction = 0;
    int32_t actual_maximum = 0;
    int32_t actual_above_maximum = 0;
    int32_t actual_large_seconds = 0;

    // Pre-Assert

    // Act
    const int result_infinity =
        cplat_timespan_to_wait_milliseconds(&infinity, &actual_infinity);             // [手順] - 無期限を変換する。
    const int result_zero = cplat_timespan_to_wait_milliseconds(&zero, &actual_zero); // [手順] - 時間幅 0 を変換する。

    // [手順] - 1 ナノ秒を変換する。
    const int result_one_nanosecond = cplat_timespan_to_wait_milliseconds(&one_nanosecond, &actual_one_nanosecond);
    const int result_exact = cplat_timespan_to_wait_milliseconds(&exact, &actual_exact); // [手順] - 1.5 秒を変換する。

    // [手順] - 1.5 秒と 1 ナノ秒を変換する。
    const int result_fraction = cplat_timespan_to_wait_milliseconds(&fraction, &actual_fraction);

    // [手順] - INT32_MAX ミリ秒ちょうどの値を変換する。
    const int result_maximum = cplat_timespan_to_wait_milliseconds(&maximum, &actual_maximum);

    // [手順] - INT32_MAX ミリ秒を端数で超える値を変換する。
    const int result_above_maximum = cplat_timespan_to_wait_milliseconds(&above_maximum, &actual_above_maximum);

    // [手順] - 秒部で INT32_MAX ミリ秒を超える値を変換する。
    const int result_large_seconds = cplat_timespan_to_wait_milliseconds(&large_seconds, &actual_large_seconds);

    // Assert
    EXPECT_EQ(CPLAT_OK, result_infinity);       // [確認_正常系] - 無期限の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(-1, actual_infinity);             // [確認_正常系] - 無期限が -1 になること。
    EXPECT_EQ(CPLAT_OK, result_zero);           // [確認_正常系] - 時間幅 0 の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(0, actual_zero);                  // [確認_正常系] - 時間幅 0 が 0 になること。
    EXPECT_EQ(CPLAT_OK, result_one_nanosecond); // [確認_正常系] - 1 ナノ秒の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(1, actual_one_nanosecond);        // [確認_正常系] - 1 ナノ秒が切り上げで 1 になること。
    EXPECT_EQ(CPLAT_OK, result_exact);          // [確認_正常系] - 1.5 秒の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(1500, actual_exact);              // [確認_正常系] - 1.5 秒が 1500 になること。
    EXPECT_EQ(CPLAT_OK, result_fraction);       // [確認_正常系] - 端数のある値の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(1501, actual_fraction);           // [確認_正常系] - 1.5 秒と 1 ナノ秒が切り上げで 1501 になること。
    EXPECT_EQ(CPLAT_OK, result_maximum);        // [確認_正常系] - 上限ちょうどの変換が CPLAT_OK を返すこと。
    EXPECT_EQ(INT32_MAX, actual_maximum);       // [確認_正常系] - 上限ちょうどの値が INT32_MAX になること。
    EXPECT_EQ(CPLAT_OK, result_above_maximum);  // [確認_正常系] - 端数で上限を超える値の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(INT32_MAX, actual_above_maximum); // [確認_正常系] - 端数で上限を超える値が INT32_MAX に飽和すること。
    EXPECT_EQ(CPLAT_OK, result_large_seconds);  // [確認_正常系] - 秒部で上限を超える値の変換が CPLAT_OK を返すこと。
    EXPECT_EQ(INT32_MAX, actual_large_seconds); // [確認_正常系] - 秒部で上限を超える値が INT32_MAX に飽和すること。
}

// 待機のミリ秒の変換が不正な引数を拒否し、出力を変更しないことの確認
TEST_F(deadlineTest, to_wait_milliseconds_rejects_invalid_arguments)
{
    // Arrange
    const cplat_timespan valid = {1, 0};     // [状態] - 有効な時間幅を用意する。
    const cplat_timespan negative = {-1, 0}; // [状態] - 負の時間幅を用意する。
    int32_t wait_ms = 123;                   // [状態] - 出力先を 123 で初期化する。

    // Pre-Assert

    // Act
    const int result_null_span =
        cplat_timespan_to_wait_milliseconds(nullptr, &wait_ms);                       // [手順] - 時間幅に NULL を渡す。
    const int result_null_out = cplat_timespan_to_wait_milliseconds(&valid, nullptr); // [手順] - 出力先に NULL を渡す。
    const int result_negative = cplat_timespan_to_wait_milliseconds(&negative, &wait_ms); // [手順] - 負の時間幅を渡す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_null_span); // [確認_異常系] - 時間幅の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_null_out);  // [確認_異常系] - 出力先の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_negative);  // [確認_異常系] - 負の時間幅を拒否すること。
    EXPECT_EQ(123, wait_ms);                                 // [確認_異常系] - 出力先が 123 のままであること。
}

// 時間幅 0 の期限が時計を読まずに待たない期限になり、残り時間とミリ秒が 0 になることの確認
TEST_F(deadlineTest, zero_timeout_creates_no_wait_deadline_without_reading_clock)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan timeout = {0, 0};    // [状態] - 時間幅 0 を用意する。
    cplat_deadline deadline = {{5, 6}, 7, 8}; // [状態] - 期限の出力先をゼロ以外の値で初期化する。
    cplat_timespan remaining = {9, 10};       // [状態] - 残り時間の出力先をゼロ以外の値で初期化する。
    int32_t wait_ms = 11;                     // [状態] - ミリ秒の出力先をゼロ以外の値で初期化する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が呼び出されないこと。

    // Act
    const int result_create = cplat_deadline_from_timespan(&timeout, &deadline);  // [手順] - 時間幅 0 から期限を作る。
    const int result_remaining = cplat_deadline_remaining(&deadline, &remaining); // [手順] - 残り時間を求める。

    // [手順] - 残り時間のミリ秒を求める。
    const int result_wait_ms = cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, result_create);       // [確認_正常系] - 期限の作成が CPLAT_OK を返すこと。
    EXPECT_EQ(0, deadline.infinite);          // [確認_正常系] - 期限が無期限でないこと。
    EXPECT_EQ(1, deadline.no_wait);           // [確認_正常系] - 期限が待たない期限であること。
    EXPECT_EQ(0, deadline.monotonic.tv_sec);  // [確認_正常系] - 期限の単調時刻の秒部が 0 であること。
    EXPECT_EQ(0, deadline.monotonic.tv_nsec); // [確認_正常系] - 期限の単調時刻のナノ秒部が 0 であること。
    EXPECT_EQ(CPLAT_OK, result_remaining);    // [確認_正常系] - 残り時間の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(0, remaining.tv_sec);           // [確認_正常系] - 残り時間の秒部が 0 であること。
    EXPECT_EQ(0, remaining.tv_nsec);          // [確認_正常系] - 残り時間のナノ秒部が 0 であること。
    EXPECT_EQ(CPLAT_OK, result_wait_ms);      // [確認_正常系] - ミリ秒の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(0, wait_ms);                    // [確認_正常系] - 残り時間のミリ秒が 0 であること。
}

// 無期限の期限が時計を読まず、残り時間が無期限、ミリ秒が -1 になることの確認
TEST_F(deadlineTest, infinite_timeout_creates_infinite_deadline_without_reading_clock)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan timeout = {0, -1};   // [状態] - 無期限を用意する。
    cplat_deadline deadline = {{5, 6}, 7, 8}; // [状態] - 期限の出力先をゼロ以外の値で初期化する。
    cplat_timespan remaining = {9, 10};       // [状態] - 残り時間の出力先を有限値で初期化する。
    int32_t wait_ms = 11;                     // [状態] - ミリ秒の出力先を正の値で初期化する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が呼び出されないこと。

    // Act
    const int result_create = cplat_deadline_from_timespan(&timeout, &deadline);  // [手順] - 無期限から期限を作る。
    const int result_remaining = cplat_deadline_remaining(&deadline, &remaining); // [手順] - 残り時間を求める。

    // [手順] - 残り時間のミリ秒を求める。
    const int result_wait_ms = cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, result_create);    // [確認_正常系] - 期限の作成が CPLAT_OK を返すこと。
    EXPECT_EQ(1, deadline.infinite);       // [確認_正常系] - 期限が無期限であること。
    EXPECT_EQ(0, deadline.no_wait);        // [確認_正常系] - 期限が待たない期限でないこと。
    EXPECT_EQ(CPLAT_OK, result_remaining); // [確認_正常系] - 残り時間の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(0, remaining.tv_sec);        // [確認_正常系] - 残り時間の秒部が無期限の 0 であること。
    EXPECT_EQ(-1, remaining.tv_nsec);      // [確認_正常系] - 残り時間のナノ秒部が無期限の -1 であること。
    EXPECT_EQ(CPLAT_OK, result_wait_ms);   // [確認_正常系] - ミリ秒の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(-1, wait_ms);                // [確認_正常系] - 無期限のミリ秒が -1 であること。
}

// 正の時間幅の期限が現在の単調時刻に時間幅を加え、期限の前のミリ秒が切り上げで 1 以上になることの確認
TEST_F(deadlineTest, finite_timeout_adds_to_now_and_rounds_remaining_up)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan timeout = {0, 200000000}; // [状態] - 200 ms を用意する。
    const cplat_monotonic_time created_at = {10, 900000000};
    const cplat_monotonic_time remaining_at = {11, 0};
    const cplat_monotonic_time wait_at = {11, 99999999};
    cplat_deadline deadline = {};
    cplat_timespan remaining = {};
    int32_t wait_ms = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、10.9 秒、11 秒、11.099999999 秒の順に返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .WillOnce(DoAll(SetArgPointee<0>(created_at), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(remaining_at), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(wait_at), Return(CPLAT_OK)));

    // Act
    const int result_create = cplat_deadline_from_timespan(&timeout, &deadline);  // [手順] - 200 ms の期限を作る。
    const int result_remaining = cplat_deadline_remaining(&deadline, &remaining); // [手順] - 11 秒で残り時間を求める。

    // [手順] - 期限の 1 ナノ秒前に、残り時間のミリ秒を求める。
    const int result_wait_ms = cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, result_create);               // [確認_正常系] - 期限の作成が CPLAT_OK を返すこと。
    EXPECT_EQ(0, deadline.infinite);                  // [確認_正常系] - 期限が無期限でないこと。
    EXPECT_EQ(0, deadline.no_wait);                   // [確認_正常系] - 期限が待たない期限でないこと。
    EXPECT_EQ(11, deadline.monotonic.tv_sec);         // [確認_正常系] - 期限の秒部が繰り上がって 11 であること。
    EXPECT_EQ(100000000, deadline.monotonic.tv_nsec); // [確認_正常系] - 期限のナノ秒部が 100000000 であること。
    EXPECT_EQ(CPLAT_OK, result_remaining);            // [確認_正常系] - 残り時間の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(0, remaining.tv_sec);                   // [確認_正常系] - 残り時間の秒部が 0 であること。
    EXPECT_EQ(100000000, remaining.tv_nsec);          // [確認_正常系] - 残り時間が 100 ms であること。
    EXPECT_EQ(CPLAT_OK, result_wait_ms);              // [確認_正常系] - ミリ秒の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(1, wait_ms);                            // [確認_正常系] - 1 ナノ秒の残りが切り上げで 1 ms であること。
}

// 期限に達した後と過ぎた後の残り時間とミリ秒が 0 になることの確認
TEST_F(deadlineTest, reached_and_passed_deadline_report_zero)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_deadline deadline = {{20, 500000000}, 0, 0}; // [状態] - 20.5 秒の有限の期限を用意する。
    const cplat_monotonic_time reached_at = {20, 500000000};
    const cplat_monotonic_time passed_at = {21, 0};
    cplat_timespan remaining = {9, 10};
    int32_t wait_ms = 11;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、期限と同じ 20.5 秒、期限を過ぎた 21 秒の順に返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .WillOnce(DoAll(SetArgPointee<0>(reached_at), Return(CPLAT_OK)))
        .WillOnce(DoAll(SetArgPointee<0>(passed_at), Return(CPLAT_OK)));

    // Act
    const int result_remaining =
        cplat_deadline_remaining(&deadline, &remaining); // [手順] - 期限の時点で残り時間を求める。

    // [手順] - 期限を過ぎた時点で残り時間のミリ秒を求める。
    const int result_wait_ms = cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, result_remaining); // [確認_正常系] - 残り時間の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(0, remaining.tv_sec);        // [確認_正常系] - 期限の時点の残り時間の秒部が 0 であること。
    EXPECT_EQ(0, remaining.tv_nsec);       // [確認_正常系] - 期限の時点の残り時間のナノ秒部が 0 であること。
    EXPECT_EQ(CPLAT_OK, result_wait_ms);   // [確認_正常系] - ミリ秒の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(0, wait_ms);                 // [確認_正常系] - 期限を過ぎた後のミリ秒が 0 であること。
}

// INT32_MAX ミリ秒を超える残り時間のミリ秒が INT32_MAX に飽和することの確認
TEST_F(deadlineTest, remaining_wait_milliseconds_saturates_at_int32_max)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_deadline deadline = {{3000000, 0}, 0, 0}; // [状態] - 3,000,000 秒の有限の期限を用意する。
    const cplat_monotonic_time now = {0, 0};
    int32_t wait_ms = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から 0 秒を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_)).WillOnce(DoAll(SetArgPointee<0>(now), Return(CPLAT_OK)));

    // Act
    // [手順] - 3,000,000 秒の残り時間のミリ秒を求める。
    const int result = cplat_deadline_remaining_wait_milliseconds(&deadline, &wait_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, result);   // [確認_正常系] - ミリ秒の計算が CPLAT_OK を返すこと。
    EXPECT_EQ(INT32_MAX, wait_ms); // [確認_正常系] - ミリ秒が INT32_MAX に飽和すること。
}

// 時計の取得に失敗した場合に結果コードを返し、出力を変更しないことの確認
TEST_F(deadlineTest, clock_failure_preserves_outputs)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan timeout = {1, 0};         // [状態] - 1 秒を用意する。
    const cplat_deadline finite = {{20, 0}, 0, 0}; // [状態] - 有限の期限を用意する。
    cplat_deadline deadline = {{5, 6}, 7, 8};      // [状態] - 期限の出力先を初期化する。
    cplat_timespan remaining = {9, 10};            // [状態] - 残り時間の出力先を初期化する。
    int32_t wait_ms = 11;                          // [状態] - ミリ秒の出力先を初期化する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が 3 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から出力を書き込まず CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_)).Times(3).WillRepeatedly(Return(CPLAT_ERR_UNKNOWN));

    // Act
    const int result_create =
        cplat_deadline_from_timespan(&timeout, &deadline); // [手順] - 期限の作成で時計の取得を失敗させる。

    // [手順] - 残り時間の計算で時計の取得を失敗させる。
    const int result_remaining = cplat_deadline_remaining(&finite, &remaining);

    // [手順] - 残り時間のミリ秒の計算で時計の取得を失敗させる。
    const int result_wait_ms = cplat_deadline_remaining_wait_milliseconds(&finite, &wait_ms);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result_create);    // [確認_異常系] - 期限の作成が CPLAT_ERR_UNKNOWN を返すこと。
    EXPECT_EQ(5, deadline.monotonic.tv_sec);        // [確認_異常系] - 期限の秒部が 5 のままであること。
    EXPECT_EQ(6, deadline.monotonic.tv_nsec);       // [確認_異常系] - 期限のナノ秒部が 6 のままであること。
    EXPECT_EQ(7, deadline.infinite);                // [確認_異常系] - infinite が 7 のままであること。
    EXPECT_EQ(8, deadline.no_wait);                 // [確認_異常系] - no_wait が 8 のままであること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result_remaining); // [確認_異常系] - 残り時間の計算が CPLAT_ERR_UNKNOWN を返すこと。
    EXPECT_EQ(9, remaining.tv_sec);                 // [確認_異常系] - 残り時間の秒部が 9 のままであること。
    EXPECT_EQ(10, remaining.tv_nsec);               // [確認_異常系] - 残り時間のナノ秒部が 10 のままであること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result_wait_ms);   // [確認_異常系] - ミリ秒の計算が CPLAT_ERR_UNKNOWN を返すこと。
    EXPECT_EQ(11, wait_ms);                         // [確認_異常系] - ミリ秒が 11 のままであること。
}

// 期限の単調時刻を表現できない場合に範囲外を返し、出力を変更しないことの確認
TEST_F(deadlineTest, from_timespan_reports_out_of_range)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan timeout = {1, 0}; // [状態] - 1 秒を用意する。
    const cplat_monotonic_time now = {INT64_MAX, 0};
    cplat_deadline deadline = {{5, 6}, 7, 8}; // [状態] - 期限の出力先を初期化する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から、秒部が INT64_MAX の単調時刻を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_)).WillOnce(DoAll(SetArgPointee<0>(now), Return(CPLAT_OK)));

    // Act
    const int result = cplat_deadline_from_timespan(&timeout, &deadline); // [手順] - 1 秒の期限を作る。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, result); // [確認_異常系] - 期限の作成が CPLAT_ERR_OUT_OF_RANGE を返すこと。
    EXPECT_EQ(5, deadline.monotonic.tv_sec);   // [確認_異常系] - 期限の秒部が 5 のままであること。
    EXPECT_EQ(6, deadline.monotonic.tv_nsec);  // [確認_異常系] - 期限のナノ秒部が 6 のままであること。
    EXPECT_EQ(7, deadline.infinite);           // [確認_異常系] - infinite が 7 のままであること。
    EXPECT_EQ(8, deadline.no_wait);            // [確認_異常系] - no_wait が 8 のままであること。
}

// 期限の関数が不正な引数を拒否し、時計を読まず、出力を変更しないことの確認
TEST_F(deadlineTest, deadline_functions_reject_invalid_arguments)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_timespan valid = {1, 0};            // [状態] - 有効な時間幅を用意する。
    const cplat_timespan invalid = {0, 1000000000}; // [状態] - ナノ秒部が範囲外の時間幅を用意する。
    const cplat_deadline finite = {{20, 0}, 0, 0};  // [状態] - 有限の期限を用意する。
    cplat_deadline deadline = {{5, 6}, 7, 8};       // [状態] - 期限の出力先を初期化する。
    cplat_timespan remaining = {9, 10};             // [状態] - 残り時間の出力先を初期化する。
    int32_t wait_ms = 11;                           // [状態] - ミリ秒の出力先を初期化する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が呼び出されないこと。

    // Act
    const int result_create_null_timeout =
        cplat_deadline_from_timespan(nullptr, &deadline); // [手順] - 時間幅に NULL を渡す。
    const int result_create_null_out =
        cplat_deadline_from_timespan(&valid, nullptr); // [手順] - 期限の出力先に NULL を渡す。
    const int result_create_invalid =
        cplat_deadline_from_timespan(&invalid, &deadline); // [手順] - 不正な時間幅を渡す。
    const int result_remaining_null_deadline =
        cplat_deadline_remaining(nullptr, &remaining); // [手順] - 期限に NULL を渡す。
    const int result_remaining_null_out =
        cplat_deadline_remaining(&finite, nullptr); // [手順] - 残り時間の出力先に NULL を渡す。

    // [手順] - ミリ秒の計算の期限に NULL を渡す。
    const int result_wait_null_deadline = cplat_deadline_remaining_wait_milliseconds(nullptr, &wait_ms);

    // [手順] - ミリ秒の出力先に NULL を渡す。
    const int result_wait_null_out = cplat_deadline_remaining_wait_milliseconds(&finite, nullptr);

    // Assert
    // [確認_異常系] - 期限の作成が時間幅の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_create_null_timeout);

    // [確認_異常系] - 期限の作成が出力先の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_create_null_out);

    // [確認_異常系] - 期限の作成が不正な時間幅を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_create_invalid);

    // [確認_異常系] - 残り時間の計算が期限の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_remaining_null_deadline);

    // [確認_異常系] - 残り時間の計算が出力先の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_remaining_null_out);

    // [確認_異常系] - ミリ秒の計算が期限の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_wait_null_deadline);

    // [確認_異常系] - ミリ秒の計算が出力先の NULL を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result_wait_null_out);
    EXPECT_EQ(5, deadline.monotonic.tv_sec);  // [確認_異常系] - 期限の秒部が 5 のままであること。
    EXPECT_EQ(6, deadline.monotonic.tv_nsec); // [確認_異常系] - 期限のナノ秒部が 6 のままであること。
    EXPECT_EQ(7, deadline.infinite);          // [確認_異常系] - infinite が 7 のままであること。
    EXPECT_EQ(8, deadline.no_wait);           // [確認_異常系] - no_wait が 8 のままであること。
    EXPECT_EQ(9, remaining.tv_sec);           // [確認_異常系] - 残り時間の秒部が 9 のままであること。
    EXPECT_EQ(10, remaining.tv_nsec);         // [確認_異常系] - 残り時間のナノ秒部が 10 のままであること。
    EXPECT_EQ(11, wait_ms);                   // [確認_異常系] - ミリ秒が 11 のままであること。
}

// 期限の単調時刻が正規形でない場合に、比較の結果コードを返すことの確認
TEST_F(deadlineTest, remaining_reports_invalid_deadline_monotonic_time)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    const cplat_deadline deadline = {{20, -5}, 0, 0}; // [状態] - ナノ秒部が負の有限の期限を用意する。
    const cplat_monotonic_time now = {10, 0};
    cplat_timespan remaining = {9, 10}; // [状態] - 残り時間の出力先を初期化する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_monotonic_time_now() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_monotonic_time_now() から 10 秒を返す。
    EXPECT_CALL(mock_cplat, cplat_monotonic_time_now(_)).WillOnce(DoAll(SetArgPointee<0>(now), Return(CPLAT_OK)));

    // Act
    const int result = cplat_deadline_remaining(&deadline, &remaining); // [手順] - 不正な期限の残り時間を求める。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              result);                // [確認_異常系] - 残り時間の計算が CPLAT_ERR_INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(9, remaining.tv_sec);   // [確認_異常系] - 残り時間の秒部が 9 のままであること。
    EXPECT_EQ(10, remaining.tv_nsec); // [確認_異常系] - 残り時間のナノ秒部が 10 のままであること。
}
