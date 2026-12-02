#include <testfw.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/clock/utc_time.h>
#include <limits.h>
#include <stddef.h>
#include <stdint.h>
#include <type_traits>

class timespanTest : public Test
{
};

// 時間幅と時刻点が別の16バイト型であることの確認
TEST_F(timespanTest, layout_and_types_are_distinct)
{
    // Arrange
    static_assert(!std::is_same<cplat_timespan, cplat_monotonic_time>::value, "time types must differ");
    static_assert(!std::is_same<cplat_timespan, cplat_utc_time>::value, "time types must differ");
    static_assert(sizeof(cplat_timespan) == 16U, "timespan layout size mismatch");
    static_assert(alignof(cplat_timespan) == 8U, "timespan layout alignment mismatch");
    static_assert(offsetof(cplat_timespan, tv_sec) == 0U, "timespan seconds offset mismatch");
    static_assert(offsetof(cplat_timespan, tv_nsec) == 8U, "timespan nanoseconds offset mismatch");
    static_assert(sizeof(cplat_timespan_setting) == 24U, "timespan setting layout size mismatch");
    static_assert(alignof(cplat_timespan_setting) == 8U, "timespan setting layout alignment mismatch");
    static_assert(offsetof(cplat_timespan_setting, value) == 0U, "timespan setting value offset mismatch");
    static_assert(offsetof(cplat_timespan_setting, control) == 16U, "timespan setting control offset mismatch");
    static_assert(CPLAT_TIMESPAN_CONTROL_DEFAULT == 0, "zero-initialized control must select default");

    // Pre-Assert

    // Act

    // Assert
    EXPECT_EQ(16U, sizeof(cplat_timespan));           // [確認_正常系] - 時間幅型のサイズが16 byteであること。
    EXPECT_EQ(8U, alignof(cplat_timespan));           // [確認_正常系] - 時間幅型のアラインメントが8 byteであること。
    EXPECT_EQ(0U, offsetof(cplat_timespan, tv_sec));  // [確認_正常系] - 秒部の開始位置が0であること。
    EXPECT_EQ(8U, offsetof(cplat_timespan, tv_nsec)); // [確認_正常系] - ナノ秒部の開始位置が8であること。
}

// ゼロ初期化した設定の時間項目が既定値の選択になることの確認
TEST_F(timespanTest, zero_initialized_setting_selects_default)
{
    // Arrange
    cplat_timespan_setting setting = {}; // [状態] - 設定の時間項目をゼロ初期化する。

    // Pre-Assert

    // Act

    // Assert
    EXPECT_EQ(CPLAT_TIMESPAN_CONTROL_DEFAULT,
              setting.control);          // [確認_正常系] - ゼロ初期化の制御種別が既定値の選択であること。
    EXPECT_EQ(0, setting.value.tv_sec);  // [確認_正常系] - 時間幅の秒部が0であること。
    EXPECT_EQ(0, setting.value.tv_nsec); // [確認_正常系] - 時間幅のナノ秒部が0であること。
}

// 無期限の正規表現と有限の-1ナノ秒が区別されることの確認
TEST_F(timespanTest, infinity_is_distinct_from_negative_one_nanosecond)
{
    // Arrange
    const cplat_timespan zero = cplat_timespan_zero();         // [状態] - ゼロ値を用意する。
    const cplat_timespan infinity = cplat_timespan_infinity(); // [状態] - 無期限値を用意する。
    cplat_timespan finite = {7, 8};                            // [状態] - 数値構築の出力先を用意する。
    bool equal = true;                                         // [状態] - 等値判定の出力を初期化する。

    // Pre-Assert

    // Act
    int actual_from_parts = cplat_timespan_from_parts(0, -1, &finite);     // [手順] - (0, -1)を数値として構築する。
    int actual_equals = cplat_timespan_equals(&infinity, &finite, &equal); // [手順] - 無期限と有限値を比較する。

    // Assert
    EXPECT_TRUE(cplat_timespan_is_zero(zero));         // [確認_正常系] - 既定のゼロ値をゼロと判定する。
    EXPECT_FALSE(cplat_timespan_is_infinity(zero));    // [確認_正常系] - ゼロを無期限と混同しない。
    EXPECT_TRUE(cplat_timespan_is_infinity(infinity)); // [確認_正常系] - 予約表現を無期限と判定する。
    EXPECT_EQ(CPLAT_OK, actual_from_parts);            // [確認_正常系] - 有限値の構築に成功する。
    EXPECT_EQ(-1, finite.tv_sec);                      // [確認_正常系] - -1ナノ秒の秒部が-1である。
    EXPECT_EQ(999999999, finite.tv_nsec);              // [確認_正常系] - -1ナノ秒のナノ秒部が正規形である。
    EXPECT_EQ(CPLAT_OK, actual_equals);                // [確認_正常系] - 無期限との等値判定に成功する。
    EXPECT_FALSE(equal);                               // [確認_正常系] - 無期限と有限値を等しく扱わない。
}

// 有限時間幅の正規化でナノ秒の繰り上がりと繰り下がりを処理することの確認
TEST_F(timespanTest, normalize_carries_and_borrows_nanoseconds)
{
    // Arrange
    cplat_timespan carry = {1, 2500000000}; // [状態] - 2.5 秒分のナノ秒超過を含む値を用意する。
    cplat_timespan borrow = {1, -1};        // [状態] - 負の1ナノ秒を含む値を用意する。

    // Pre-Assert

    // Act
    int actual_carry = cplat_timespan_normalize(&carry, &carry);    // [手順] - 同じ出力先で正規化する。
    int actual_borrow = cplat_timespan_normalize(&borrow, &borrow); // [手順] - 負のナノ秒を同じ出力先で正規化する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_carry);    // [確認_正常系] - 繰り上がり正規化に成功する。
    EXPECT_EQ(3, carry.tv_sec);           // [確認_正常系] - 2 秒を秒部へ加算する。
    EXPECT_EQ(500000000, carry.tv_nsec);  // [確認_正常系] - 余りのナノ秒を返す。
    EXPECT_EQ(CPLAT_OK, actual_borrow);   // [確認_正常系] - 繰り下がり正規化に成功する。
    EXPECT_EQ(0, borrow.tv_sec);          // [確認_正常系] - 秒部から1秒を借りる。
    EXPECT_EQ(999999999, borrow.tv_nsec); // [確認_正常系] - 負の1ナノ秒を正規形で返す。
}

// 秒部の範囲を超える正規化が入力と出力を維持することの確認
TEST_F(timespanTest, normalize_rejects_out_of_range_without_mutating_values)
{
    // Arrange
    const cplat_timespan upper = {INT64_MAX, 1000000000}; // [状態] - 秒部の上限を超える値を用意する。
    const cplat_timespan lower = {INT64_MIN, -1};         // [状態] - 秒部の下限を超える値を用意する。
    cplat_timespan output = {42, 43};                     // [状態] - 失敗時の出力保持を確認する値を用意する。

    // Pre-Assert

    // Act
    int actual_upper = cplat_timespan_normalize(&upper, &output); // [手順] - 上限を超える正規化を試みる。
    int actual_lower = cplat_timespan_normalize(&lower, &output); // [手順] - 下限を超える正規化を試みる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_upper); // [確認_異常系] - 秒部の上限超過を拒否する。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_lower); // [確認_異常系] - 秒部の下限超過を拒否する。
    EXPECT_EQ(INT64_MAX, upper.tv_sec);              // [確認_異常系] - 失敗時に上限入力を変更しない。
    EXPECT_EQ(1000000000, upper.tv_nsec);            // [確認_異常系] - 失敗時に上限入力のナノ秒部を変更しない。
    EXPECT_EQ(INT64_MIN, lower.tv_sec);              // [確認_異常系] - 失敗時に下限入力を変更しない。
    EXPECT_EQ(-1, lower.tv_nsec);                    // [確認_異常系] - 失敗時に下限入力のナノ秒部を変更しない。
    EXPECT_EQ(42, output.tv_sec);                    // [確認_異常系] - 失敗時に出力の秒部を変更しない。
    EXPECT_EQ(43, output.tv_nsec);                   // [確認_異常系] - 失敗時に出力のナノ秒部を変更しない。
}

// 加算、減算、符号反転が正規形と負の結果を返すことの確認
TEST_F(timespanTest, arithmetic_normalizes_results_and_supports_aliasing)
{
    // Arrange
    cplat_timespan left = {1, 600000000};            // [状態] - 左辺を用意する。
    const cplat_timespan right = {2, 700000000};     // [状態] - 右辺を用意する。
    const cplat_timespan earlier = {1, 100000000};   // [状態] - 負の差分を生む左辺を用意する。
    const cplat_timespan later = {2, 600000000};     // [状態] - 負の差分を生む右辺を用意する。
    cplat_timespan sum = {9, 10};                    // [状態] - 加算出力先を初期化する。
    cplat_timespan difference = {9, 10};             // [状態] - 減算出力先を初期化する。
    cplat_timespan negative = {9, 10};               // [状態] - 符号反転出力先を初期化する。
    cplat_timespan negative_before_negate = {9, 10}; // [状態] - 符号反転前の結果を保存する。

    // Pre-Assert

    // Act
    int actual_add = cplat_timespan_add(&left, &right, &sum);                   // [手順] - 2つの時間幅を加算する。
    int actual_subtract = cplat_timespan_subtract(&right, &left, &difference);  // [手順] - 右辺から左辺を減算する。
    int actual_alias = cplat_timespan_add(&left, &right, &left);                // [手順] - 入力と同じ出力先へ加算する。
    int actual_negative = cplat_timespan_subtract(&earlier, &later, &negative); // [手順] - 負の差分を求める。
    negative_before_negate = negative;                                          // [手順] - 符号反転前の結果を保存する。
    int actual_negate = cplat_timespan_negate(&negative, &negative); // [手順] - 負の差分を同じ出力先で反転する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_add);                      // [確認_正常系] - 加算に成功する。
    EXPECT_EQ(4, sum.tv_sec);                             // [確認_正常系] - 加算結果の秒部を返す。
    EXPECT_EQ(300000000, sum.tv_nsec);                    // [確認_正常系] - 加算結果を正規化する。
    EXPECT_EQ(CPLAT_OK, actual_alias);                    // [確認_正常系] - 入力別名の加算に成功する。
    EXPECT_EQ(sum.tv_sec, left.tv_sec);                   // [確認_正常系] - 別名出力へ秒部を格納する。
    EXPECT_EQ(sum.tv_nsec, left.tv_nsec);                 // [確認_正常系] - 別名出力へナノ秒部を格納する。
    EXPECT_EQ(CPLAT_OK, actual_subtract);                 // [確認_正常系] - 減算に成功する。
    EXPECT_EQ(1, difference.tv_sec);                      // [確認_正常系] - 秒部を正規化する。
    EXPECT_EQ(100000000, difference.tv_nsec);             // [確認_正常系] - ナノ秒部を正規化する。
    EXPECT_EQ(CPLAT_OK, actual_negative);                 // [確認_正常系] - 負の差分を求められる。
    EXPECT_EQ(-2, negative_before_negate.tv_sec);         // [確認_正常系] - -1.5秒を負の秒部へ正規化する。
    EXPECT_EQ(500000000, negative_before_negate.tv_nsec); // [確認_正常系] - 負の差分を正規形で返す。
    EXPECT_EQ(CPLAT_OK, actual_negate);                   // [確認_正常系] - 符号反転に成功する。
    EXPECT_EQ(1, negative.tv_sec);                        // [確認_正常系] - 符号反転後の秒部を返す。
    EXPECT_EQ(500000000, negative.tv_nsec);               // [確認_正常系] - 符号反転後のナノ秒部を返す。
}

// すべての整数単位変換で単位、精度、負数の0方向切り捨てを扱うことの確認
TEST_F(timespanTest, integer_unit_conversions_round_trip_and_truncate_toward_zero)
{
    // Arrange
    const cplat_timespan precise = {1, 234567890};            // [状態] - 小数秒を含む時間幅を用意する。
    const cplat_timespan negative_one = {-1, 999999999};      // [状態] - 負の1ナノ秒を用意する。
    const cplat_timespan negative_fraction = {-1, 998500000}; // [状態] - 負の1.5ミリ秒を用意する。
    cplat_timespan from_ns = {9, 10};                         // [状態] - 各単位からの構築先を初期化する。
    cplat_timespan from_us = {9, 10};
    cplat_timespan from_ms = {9, 10};
    cplat_timespan from_s = {9, 10};
    int64_t nanoseconds = 0;
    int64_t microseconds = 0;
    int64_t milliseconds = 0;
    int64_t seconds = 0;
    int64_t negative_microseconds = 1;
    int64_t negative_milliseconds = 1;
    int64_t negative_seconds = 1;
    int64_t negative_fraction_microseconds = 0;
    int64_t negative_fraction_milliseconds = 0;
    int64_t negative_fraction_seconds = 1;

    // Pre-Assert

    // Act
    int actual_from_ns = cplat_timespan_from_nanoseconds(1234, &from_ns);
    int actual_from_us = cplat_timespan_from_microseconds(1234, &from_us);
    int actual_from_ms = cplat_timespan_from_milliseconds(1234, &from_ms);
    int actual_from_s = cplat_timespan_from_seconds(1234, &from_s);
    int actual_ns = cplat_timespan_to_nanoseconds(&precise, &nanoseconds);
    int actual_us = cplat_timespan_to_microseconds(&precise, &microseconds);
    int actual_ms = cplat_timespan_to_milliseconds(&precise, &milliseconds);
    int actual_s = cplat_timespan_to_seconds(&precise, &seconds);
    int actual_negative_us = cplat_timespan_to_microseconds(&negative_one, &negative_microseconds);
    int actual_negative_ms = cplat_timespan_to_milliseconds(&negative_one, &negative_milliseconds);
    int actual_negative_s = cplat_timespan_to_seconds(&negative_one, &negative_seconds);
    int actual_negative_fraction_us =
        cplat_timespan_to_microseconds(&negative_fraction, &negative_fraction_microseconds);
    int actual_negative_fraction_ms =
        cplat_timespan_to_milliseconds(&negative_fraction, &negative_fraction_milliseconds);
    int actual_negative_fraction_s = cplat_timespan_to_seconds(&negative_fraction, &negative_fraction_seconds);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_from_ns);              // [確認_正常系] - ナノ秒から構築する。
    EXPECT_EQ(0, from_ns.tv_sec);                     // [確認_正常系] - ナノ秒入力の秒部を返す。
    EXPECT_EQ(1234, from_ns.tv_nsec);                 // [確認_正常系] - ナノ秒入力を保持する。
    EXPECT_EQ(CPLAT_OK, actual_from_us);              // [確認_正常系] - マイクロ秒から構築する。
    EXPECT_EQ(0, from_us.tv_sec);                     // [確認_正常系] - マイクロ秒入力の秒部を返す。
    EXPECT_EQ(1234000, from_us.tv_nsec);              // [確認_正常系] - マイクロ秒をナノ秒へ変換する。
    EXPECT_EQ(CPLAT_OK, actual_from_ms);              // [確認_正常系] - ミリ秒から構築する。
    EXPECT_EQ(1, from_ms.tv_sec);                     // [確認_正常系] - ミリ秒入力の秒部を返す。
    EXPECT_EQ(234000000, from_ms.tv_nsec);            // [確認_正常系] - ミリ秒をナノ秒へ変換する。
    EXPECT_EQ(CPLAT_OK, actual_from_s);               // [確認_正常系] - 秒から構築する。
    EXPECT_EQ(1234, from_s.tv_sec);                   // [確認_正常系] - 秒入力を保持する。
    EXPECT_EQ(0, from_s.tv_nsec);                     // [確認_正常系] - 秒入力のナノ秒部をゼロにする。
    EXPECT_EQ(CPLAT_OK, actual_ns);                   // [確認_正常系] - 整数ナノ秒へ変換する。
    EXPECT_EQ(INT64_C(1234567890), nanoseconds);      // [確認_正常系] - ナノ秒値を保持する。
    EXPECT_EQ(CPLAT_OK, actual_us);                   // [確認_正常系] - 整数マイクロ秒へ変換する。
    EXPECT_EQ(INT64_C(1234567), microseconds);        // [確認_正常系] - 未満の端数を切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_ms);                   // [確認_正常系] - 整数ミリ秒へ変換する。
    EXPECT_EQ(1234, milliseconds);                    // [確認_正常系] - ミリ秒未満を切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_s);                    // [確認_正常系] - 整数秒へ変換する。
    EXPECT_EQ(1, seconds);                            // [確認_正常系] - 秒未満を切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_negative_us);          // [確認_正常系] - 負のマイクロ秒変換に成功する。
    EXPECT_EQ(0, negative_microseconds);              // [確認_正常系] - 負の端数を0方向へ切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_negative_ms);          // [確認_正常系] - 負のミリ秒変換に成功する。
    EXPECT_EQ(0, negative_milliseconds);              // [確認_正常系] - 負の端数を0方向へ切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_negative_s);           // [確認_正常系] - 負の秒変換に成功する。
    EXPECT_EQ(0, negative_seconds);                   // [確認_正常系] - 負の端数を0方向へ切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_negative_fraction_us); // [確認_正常系] - 負のマイクロ秒変換に成功する。
    EXPECT_EQ(-1500, negative_fraction_microseconds); // [確認_正常系] - 負の1.5ミリ秒をマイクロ秒へ変換する。
    EXPECT_EQ(CPLAT_OK, actual_negative_fraction_ms); // [確認_正常系] - 負のミリ秒変換に成功する。
    EXPECT_EQ(-1, negative_fraction_milliseconds);    // [確認_正常系] - 負の端数を0方向へ切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_negative_fraction_s);  // [確認_正常系] - 負の秒変換に成功する。
    EXPECT_EQ(0, negative_fraction_seconds);          // [確認_正常系] - 0.002秒未満を0方向へ切り捨てる。
}

// 有限時間幅の順序比較と等値比較が秒とナノ秒を正しく扱うことの確認
TEST_F(timespanTest, compare_and_equals_check_seconds_and_nanoseconds)
{
    // Arrange
    const cplat_timespan base = {2, 500000000};    // [状態] - 基準値を用意する。
    const cplat_timespan same = {2, 500000000};    // [状態] - 等しい値を用意する。
    const cplat_timespan earlier = {1, 900000000}; // [状態] - 秒部が小さくナノ秒部が大きい値を用意する。
    const cplat_timespan later = {2, 500000001};   // [状態] - ナノ秒部が大きい値を用意する。
    int order_earlier = 0;
    int order_later = 0;
    bool equal_same = false;
    bool equal_earlier = true;

    // Pre-Assert

    // Act
    int actual_earlier = cplat_timespan_compare(&earlier, &base, &order_earlier);
    int actual_later = cplat_timespan_compare(&later, &base, &order_later);
    int actual_equal_same = cplat_timespan_equals(&base, &same, &equal_same);
    int actual_equal_earlier = cplat_timespan_equals(&base, &earlier, &equal_earlier);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_earlier);       // [確認_正常系] - 秒部の比較に成功する。
    EXPECT_EQ(-1, order_earlier);              // [確認_正常系] - 秒部を優先して小さいと判定する。
    EXPECT_EQ(CPLAT_OK, actual_later);         // [確認_正常系] - ナノ秒部の比較に成功する。
    EXPECT_EQ(1, order_later);                 // [確認_正常系] - 同秒ならナノ秒部で順序を決める。
    EXPECT_EQ(CPLAT_OK, actual_equal_same);    // [確認_正常系] - 等値判定に成功する。
    EXPECT_TRUE(equal_same);                   // [確認_正常系] - 同値を等しいと判定する。
    EXPECT_EQ(CPLAT_OK, actual_equal_earlier); // [確認_正常系] - 異なる値の判定に成功する。
    EXPECT_FALSE(equal_earlier);               // [確認_正常系] - 順序が異なる値を等しいとしない。
}

// normalizeが既存の無期限表現を維持することの確認
TEST_F(timespanTest, normalize_preserves_infinity)
{
    // Arrange
    const cplat_timespan infinity = cplat_timespan_infinity(); // [状態] - 無期限値を用意する。
    cplat_timespan normalized = {123, 456};                    // [状態] - 結果を別の値で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_timespan_normalize(&infinity, &normalized); // [手順] - 無期限を正規化する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                     // [確認_正常系] - 正規化に成功する。
    EXPECT_TRUE(cplat_timespan_is_infinity(normalized)); // [確認_正常系] - 無期限表現が維持される。
}

// 数学的な和が表現可能なら秒の中間オーバーフローを起こさず演算できることの確認
TEST_F(timespanTest, add_cancels_seconds_before_range_check)
{
    // Arrange
    const cplat_timespan left = {INT64_MIN, 999999999}; // [状態] - 下限秒と大きい端数を用意する。
    const cplat_timespan right = {-1, 999999999};       // [状態] - 2番目の有限値を用意する。
    cplat_timespan sum = {12, 34};                      // [状態] - 結果を既知値で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_timespan_add(&left, &right, &sum); // [手順] - 秒の下限付近の値を加算する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);   // [確認_正常系] - 最終結果が表現可能な加算に成功する。
    EXPECT_EQ(INT64_MIN, sum.tv_sec);  // [確認_正常系] - 秒部がint64_t下限になる。
    EXPECT_EQ(999999998, sum.tv_nsec); // [確認_正常系] - ナノ秒繰り上がり後の端数が正しい。
}

// 表現範囲を超える演算が出力先を変更しないことの確認
TEST_F(timespanTest, add_overflow_keeps_output)
{
    // Arrange
    const cplat_timespan left = {INT64_MAX, 0}; // [状態] - 最大秒を用意する。
    const cplat_timespan right = {1, 0};        // [状態] - 1秒を用意する。
    cplat_timespan sum = {17, 23};              // [状態] - 出力先に保持確認用の値を設定する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_timespan_add(&left, &right, &sum); // [手順] - 表現範囲を超える和を求める。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret); // [確認_異常系] - 範囲超過を返す。
    EXPECT_EQ(17, sum.tv_sec);                     // [確認_異常系] - 失敗時も秒部を維持する。
    EXPECT_EQ(23, sum.tv_nsec);                    // [確認_異常系] - 失敗時もナノ秒部を維持する。
}

// 整数ナノ秒変換がINT64境界と負値の0方向切り捨てに対応することの確認
TEST_F(timespanTest, nanosecond_conversion_handles_signed_boundaries)
{
    // Arrange
    // [状態] - INT64_MAXナノ秒相当を用意する。
    const cplat_timespan maximum = {INT64_C(9223372036), INT64_C(854775807)};
    // [状態] - INT64_MINナノ秒相当を用意する。
    const cplat_timespan minimum = {INT64_C(-9223372037), INT64_C(145224192)};
    const cplat_timespan negative_one = {-1, 999999999}; // [状態] - 負の1ナノ秒を用意する。
    int64_t maximum_ns = 0;                              // [状態] - 最大変換先を初期化する。
    int64_t minimum_ns = 0;                              // [状態] - 最小変換先を初期化する。
    int64_t negative_ms = 1;                             // [状態] - ミリ秒変換先を初期化する。

    // Pre-Assert

    // Act
    int actual_max = cplat_timespan_to_nanoseconds(&maximum, &maximum_ns); // [手順] - 最大ナノ秒値へ変換する。
    int actual_min = cplat_timespan_to_nanoseconds(&minimum, &minimum_ns); // [手順] - 最小ナノ秒値へ変換する。
    // [手順] - 負の1ナノ秒をミリ秒へ変換する。
    int actual_negative = cplat_timespan_to_milliseconds(&negative_one, &negative_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_max);      // [確認_正常系] - 最大値変換に成功する。
    EXPECT_EQ(INT64_MAX, maximum_ns);     // [確認_正常系] - 最大ナノ秒値が保たれる。
    EXPECT_EQ(CPLAT_OK, actual_min);      // [確認_正常系] - 最小値変換に成功する。
    EXPECT_EQ(INT64_MIN, minimum_ns);     // [確認_正常系] - 最小ナノ秒値が保たれる。
    EXPECT_EQ(CPLAT_OK, actual_negative); // [確認_正常系] - 負の端数変換に成功する。
    EXPECT_EQ(0, negative_ms);            // [確認_正常系] - 0方向へ切り捨てる。
}

// ミリ秒変換の符号付き境界と出力保持を確認
TEST_F(timespanTest, millisecond_conversion_checks_signed_boundaries)
{
    // Arrange
    const cplat_timespan maximum = {INT64_C(9223372036854775), INT64_C(807999999)};
    const cplat_timespan maximum_overflow = {INT64_C(9223372036854775), INT64_C(808000000)};
    const cplat_timespan minimum = {INT64_C(-9223372036854776), INT64_C(192000000)};
    const cplat_timespan minimum_fraction = {INT64_C(-9223372036854776), INT64_C(191999999)};
    const cplat_timespan minimum_overflow = {INT64_C(-9223372036854777), INT64_C(999999999)};
    int64_t maximum_ms = 123; // [状態] - 各変換結果を保持確認用の値で初期化する。
    int64_t maximum_overflow_ms = 123;
    int64_t minimum_ms = 123;
    int64_t minimum_fraction_ms = 123;
    int64_t minimum_overflow_ms = 123;

    // Pre-Assert

    // Act
    int actual_maximum = cplat_timespan_to_milliseconds(&maximum, &maximum_ms);
    int actual_maximum_overflow = cplat_timespan_to_milliseconds(&maximum_overflow, &maximum_overflow_ms);
    int actual_minimum = cplat_timespan_to_milliseconds(&minimum, &minimum_ms);
    int actual_minimum_fraction = cplat_timespan_to_milliseconds(&minimum_fraction, &minimum_fraction_ms);
    int actual_minimum_overflow = cplat_timespan_to_milliseconds(&minimum_overflow, &minimum_overflow_ms);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_maximum);                        // [確認_正常系] - 最大値へ変換できる。
    EXPECT_EQ(INT64_MAX, maximum_ms);                           // [確認_正常系] - 最大ミリ秒値を返す。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_maximum_overflow); // [確認_異常系] - 上限超過を拒否する。
    EXPECT_EQ(123, maximum_overflow_ms);                        // [確認_異常系] - 上限超過時に出力を変更しない。
    EXPECT_EQ(CPLAT_OK, actual_minimum);                        // [確認_正常系] - 最小値へ変換できる。
    EXPECT_EQ(INT64_MIN, minimum_ms);                           // [確認_正常系] - 最小ミリ秒値を返す。
    EXPECT_EQ(CPLAT_OK, actual_minimum_fraction);               // [確認_正常系] - 負の端数を0方向へ切り捨てて変換する。
    EXPECT_EQ(INT64_MIN, minimum_fraction_ms);                  // [確認_正常系] - 負の端数を切り捨てた下限値を返す。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_minimum_overflow); // [確認_異常系] - 下限超過を拒否する。
    EXPECT_EQ(123, minimum_overflow_ms);                        // [確認_異常系] - 下限超過時に出力を変更しない。
}

// 無期限を数値演算に渡した場合に拒否することの確認
TEST_F(timespanTest, arithmetic_rejects_infinity_without_changing_output)
{
    // Arrange
    const cplat_timespan infinity = cplat_timespan_infinity(); // [状態] - 無期限を用意する。
    const cplat_timespan finite = {1, 0};                      // [状態] - 有限値を用意する。
    cplat_timespan result = {9, 10};                           // [状態] - 結果を保持確認用に初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_timespan_add(&infinity, &finite, &result); // [手順] - 無期限を数値加算に渡す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret); // [確認_異常系] - 無期限の数値演算を拒否する。
    EXPECT_EQ(9, result.tv_sec);                       // [確認_異常系] - 失敗時に秒部を変更しない。
    EXPECT_EQ(10, result.tv_nsec);                     // [確認_異常系] - 失敗時にナノ秒部を変更しない。
}

// NULL 引数を拒否し、失敗時に出力値を維持することの確認
TEST_F(timespanTest, operations_reject_null_arguments_without_mutating_outputs)
{
    // Arrange
    const cplat_timespan value = {1, 2}; // [状態] - 有効な入力値を用意する。
    cplat_timespan result = {41, 42};    // [状態] - 失敗時の保持を確認する時間幅出力を用意する。
    int64_t integer = 43;                // [状態] - 失敗時の保持を確認する整数出力を用意する。
    int order = 44;                      // [状態] - 失敗時の保持を確認する比較出力を用意する。
    bool equal = true;                   // [状態] - 失敗時の保持を確認する等値出力を用意する。

    // Pre-Assert

    // Act
    const int actual[] = {
        // [手順] - 各公開関数の必須ポインターを NULL にして拒否を確認する。
        cplat_timespan_from_parts(1, 2, nullptr),
        cplat_timespan_normalize(nullptr, &result),
        cplat_timespan_normalize(&value, nullptr),
        cplat_timespan_from_nanoseconds(1, nullptr),
        cplat_timespan_to_nanoseconds(nullptr, &integer),
        cplat_timespan_to_nanoseconds(&value, nullptr),
        cplat_timespan_from_microseconds(1, nullptr),
        cplat_timespan_to_microseconds(nullptr, &integer),
        cplat_timespan_to_microseconds(&value, nullptr),
        cplat_timespan_from_milliseconds(1, nullptr),
        cplat_timespan_to_milliseconds(nullptr, &integer),
        cplat_timespan_to_milliseconds(&value, nullptr),
        cplat_timespan_from_seconds(1, nullptr),
        cplat_timespan_to_seconds(nullptr, &integer),
        cplat_timespan_to_seconds(&value, nullptr),
        cplat_timespan_add(nullptr, &value, &result),
        cplat_timespan_add(&value, nullptr, &result),
        cplat_timespan_add(&value, &value, nullptr),
        cplat_timespan_subtract(nullptr, &value, &result),
        cplat_timespan_subtract(&value, nullptr, &result),
        cplat_timespan_subtract(&value, &value, nullptr),
        cplat_timespan_negate(nullptr, &result),
        cplat_timespan_negate(&value, nullptr),
    };
    int actual_compare_left = cplat_timespan_compare(nullptr, &value, &order);
    int actual_compare_right = cplat_timespan_compare(&value, nullptr, &order);
    int actual_compare_output = cplat_timespan_compare(&value, &value, nullptr);
    int actual_equals_left = cplat_timespan_equals(nullptr, &value, &equal);
    int actual_equals_right = cplat_timespan_equals(&value, nullptr, &equal);
    int actual_equals_output = cplat_timespan_equals(&value, &value, nullptr);

    // Assert
    for (const int actual_ret : actual)
    {
        EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret); // [確認_異常系] - NULL 必須引数を拒否する。
    }
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_compare_left);   // [確認_異常系] - 比較左辺の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_compare_right);  // [確認_異常系] - 比較右辺の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_compare_output); // [確認_異常系] - 比較出力の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_equals_left);    // [確認_異常系] - 等値判定左辺の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_equals_right);   // [確認_異常系] - 等値判定右辺の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_equals_output);  // [確認_異常系] - 等値判定出力の NULL を拒否する。
    EXPECT_EQ(41, result.tv_sec);                                 // [確認_異常系] - 失敗時に時間幅の秒部を変更しない。
    EXPECT_EQ(42, result.tv_nsec); // [確認_異常系] - 失敗時に時間幅のナノ秒部を変更しない。
    EXPECT_EQ(43, integer);        // [確認_異常系] - 失敗時に整数出力を変更しない。
    EXPECT_EQ(44, order);          // [確認_異常系] - 失敗時に比較出力を変更しない。
    EXPECT_TRUE(equal);            // [確認_異常系] - 失敗時に等値出力を変更しない。
}
