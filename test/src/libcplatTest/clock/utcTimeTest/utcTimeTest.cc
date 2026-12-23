#include <testfw.h>
#include <mock_time.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/clock/utc_time.h>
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

class utcTimeTest : public Test
{
};

// UTC時刻のABI配置がLinux x86-64のtimespecと一致し、意味型が別であることの確認
TEST_F(utcTimeTest, layout_matches_linux_timespec_and_type_is_distinct)
{
    // Arrange
    static_assert(!std::is_same<cplat_utc_time, struct timespec>::value, "time types must differ");
    static_assert(!std::is_same<cplat_utc_time, cplat_timespan>::value, "time types must differ");

    // Pre-Assert

    // Act

    // Assert
    EXPECT_EQ(16U, sizeof(cplat_utc_time));           // [確認_正常系] - UTC時刻のサイズが16 byteである。
    EXPECT_EQ(8U, alignof(cplat_utc_time));           // [確認_正常系] - UTC時刻のアラインメントが8 byteである。
    EXPECT_EQ(0U, offsetof(cplat_utc_time, tv_sec));  // [確認_正常系] - 秒部の開始位置が0である。
    EXPECT_EQ(8U, offsetof(cplat_utc_time, tv_nsec)); // [確認_正常系] - ナノ秒部の開始位置が8である。
#if defined(PLATFORM_LINUX)
    EXPECT_EQ(sizeof(struct timespec), sizeof(cplat_utc_time)); // [確認_正常系] - Linux timespecとサイズが一致する。
    // [確認_正常系] - Linux timespecとアラインメントが一致する。
    EXPECT_EQ(alignof(struct timespec), alignof(cplat_utc_time));
    // [確認_正常系] - 秒部位置が一致する。
    EXPECT_EQ(offsetof(struct timespec, tv_sec), offsetof(cplat_utc_time, tv_sec));
    // [確認_正常系] - ナノ秒部位置が一致する。
    EXPECT_EQ(offsetof(struct timespec, tv_nsec), offsetof(cplat_utc_time, tv_nsec));
#endif
}

// 負の1ナノ秒を正規化されたUTC値として構築できることの確認
TEST_F(utcTimeTest, from_parts_normalizes_negative_fraction)
{
    // Arrange
    cplat_utc_time value = {7, 8}; // [状態] - 出力先を初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_utc_time_from_parts(0, -1, &value); // [手順] - epochから負の1ナノ秒を構築する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - 構築に成功する。
    EXPECT_EQ(-1, value.tv_sec);         // [確認_正常系] - UTC秒部が-1になる。
    EXPECT_EQ(999999999, value.tv_nsec); // [確認_正常系] - ナノ秒部が正規形になる。
}

// 異なるUTC時刻の比較が差分の範囲超過に依存しないことの確認
TEST_F(utcTimeTest, compare_succeeds_when_difference_is_out_of_range)
{
    // Arrange
    const cplat_utc_time left = {INT64_MAX, 0};  // [状態] - 最大秒を用意する。
    const cplat_utc_time right = {INT64_MIN, 0}; // [状態] - 最小秒を用意する。
    int order = 0;                               // [状態] - 比較結果を初期化する。
    cplat_timespan difference = {19, 29};        // [状態] - 差分の出力先を既知値で初期化する。

    // Pre-Assert

    // Act
    int actual_compare = cplat_utc_time_compare(&left, &right, &order);            // [手順] - 時刻の順序を比較する。
    int actual_difference = cplat_utc_time_difference(&left, &right, &difference); // [手順] - 同じ2値の差分を求める。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_compare);                  // [確認_正常系] - 範囲超過差分と独立して比較に成功する。
    EXPECT_EQ(1, order);                                  // [確認_正常系] - 左辺が後の時刻である。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_difference); // [確認_異常系] - 差分が時間幅に収まらない。
    EXPECT_EQ(19, difference.tv_sec);                     // [確認_異常系] - 失敗時に秒部を維持する。
    EXPECT_EQ(29, difference.tv_nsec);                    // [確認_異常系] - 失敗時にナノ秒部を維持する。
}

// RFC 3339の小数秒が指定桁数で切り捨てられることの確認
TEST_F(utcTimeTest, format_rfc3339_truncates_fractional_digits)
{
    // Arrange
    const cplat_utc_time value = {0, 987654321}; // [状態] - epochと9桁の小数秒を用意する。
    char no_fraction[21] = {};                   // [状態] - 小数なしの出力先を用意する。
    char milli_fraction[25] = {};                // [状態] - 3桁小数の出力先を用意する。
    char nano_fraction[31] = {};                 // [状態] - 9桁小数の出力先を用意する。

    // Pre-Assert

    // Act
    int actual_zero =
        cplat_utc_time_format_rfc3339(&value, 0, no_fraction, sizeof(no_fraction)); // [手順] - 小数なしで整形する。
    int actual_milli =
        cplat_utc_time_format_rfc3339(&value, 3, milli_fraction, sizeof(milli_fraction)); // [手順] - 3桁で整形する。
    int actual_nano =
        cplat_utc_time_format_rfc3339(&value, 9, nano_fraction, sizeof(nano_fraction)); // [手順] - 9桁で整形する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_zero);                              // [確認_正常系] - 小数なし整形に成功する。
    EXPECT_STREQ("1970-01-01T00:00:00Z", no_fraction);             // [確認_正常系] - 小数点を出さない。
    EXPECT_EQ(CPLAT_OK, actual_milli);                             // [確認_正常系] - 3桁整形に成功する。
    EXPECT_STREQ("1970-01-01T00:00:00.987Z", milli_fraction);      // [確認_正常系] - 下位桁を切り捨てる。
    EXPECT_EQ(CPLAT_OK, actual_nano);                              // [確認_正常系] - 9桁整形に成功する。
    EXPECT_STREQ("1970-01-01T00:00:00.987654321Z", nano_fraction); // [確認_正常系] - ナノ秒を9桁で出力する。
}

// epoch直前の負時刻とRFC 3339の年範囲を処理することの確認
TEST_F(utcTimeTest, format_rfc3339_handles_negative_epoch_and_year_boundaries)
{
    // Arrange
    const cplat_utc_time before_epoch = {-1, 999999999};          // [状態] - epoch直前のUTC時刻を用意する。
    const cplat_utc_time first_year = {INT64_C(-62135596800), 0}; // [状態] - 年0001の開始時刻を用意する。
    const cplat_utc_time year_10000 = {INT64_C(253402300800), 0}; // [状態] - 年10000の開始時刻を用意する。
    char before_text[31] = {};                                    // [状態] - epoch直前の出力先を用意する。
    char first_text[21] = {};                                     // [状態] - 年境界の出力先を用意する。
    char invalid_text[32] = "preserve";                           // [状態] - 範囲エラー確認用の文字列を用意する。

    // Pre-Assert

    // Act
    int actual_before = cplat_utc_time_format_rfc3339(&before_epoch, 9, before_text,
                                                      sizeof(before_text)); // [手順] - epoch直前を整形する。
    int actual_first =
        cplat_utc_time_format_rfc3339(&first_year, 0, first_text, sizeof(first_text)); // [手順] - 年0001を整形する。
    int actual_out = cplat_utc_time_format_rfc3339(&year_10000, 0, invalid_text,
                                                   sizeof(invalid_text)); // [手順] - 年10000を整形する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_before);                          // [確認_正常系] - epoch直前の整形に成功する。
    EXPECT_STREQ("1969-12-31T23:59:59.999999999Z", before_text); // [確認_正常系] - 負の秒を正しい暦へ変換する。
    EXPECT_EQ(CPLAT_OK, actual_first);                           // [確認_正常系] - 年0001の整形に成功する。
    EXPECT_STREQ("0001-01-01T00:00:00Z", first_text);            // [確認_正常系] - 4桁年をゼロ埋めする。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_out);               // [確認_異常系] - 年10000を拒否する。
    EXPECT_STREQ("preserve", invalid_text);                      // [確認_異常系] - 失敗時にバッファーを変更しない。
}

// バッファー不足や無効な小数桁数で出力先を変更しないことの確認
TEST_F(utcTimeTest, format_rfc3339_keeps_buffer_on_failure)
{
    // Arrange
    const cplat_utc_time value = {0, 0}; // [状態] - epochを用意する。
    char buffer[8] = "retain";           // [状態] - 失敗確認用の文字列を用意する。

    // Pre-Assert

    // Act
    int actual_small =
        cplat_utc_time_format_rfc3339(&value, 0, buffer, sizeof(buffer)); // [手順] - 不足サイズで整形する。
    int actual_digits =
        cplat_utc_time_format_rfc3339(&value, 10, buffer, sizeof(buffer)); // [手順] - 無効な桁数で整形する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_small);  // [確認_異常系] - バッファー不足を返す。
    EXPECT_STREQ("retain", buffer);                       // [確認_異常系] - バッファー不足時に内容を維持する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_digits); // [確認_異常系] - 10桁の指定を拒否する。
    EXPECT_STREQ("retain", buffer);                       // [確認_異常系] - 引数不正時も内容を維持する。
}

// 必要な容量より 1 バイト小さい出力先を拒否し、内容を変更しないことの確認
TEST_F(utcTimeTest, format_rfc3339_rejects_one_byte_short_buffers)
{
    // Arrange
    const cplat_utc_time value = {0, 987654321}; // [状態] - epochと9桁の小数秒を用意する。
    char no_fraction[20] = "preserve";           // [状態] - 小数なしの必要量 21 より 1 小さい出力先を用意する。
    char nano_fraction[30] = "preserve";         // [状態] - 9桁小数の必要量 31 より 1 小さい出力先を用意する。

    // Pre-Assert

    // Act
    int actual_zero =
        cplat_utc_time_format_rfc3339(&value, 0, no_fraction, sizeof(no_fraction)); // [手順] - 小数なしで整形する。
    int actual_nano =
        cplat_utc_time_format_rfc3339(&value, 9, nano_fraction, sizeof(nano_fraction)); // [手順] - 9桁で整形する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_zero); // [確認_異常系] - 20 バイトでは小数なしの整形を拒否する。
    EXPECT_STREQ("preserve", no_fraction);              // [確認_異常系] - 失敗時に出力先を変更しない。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_nano); // [確認_異常系] - 30 バイトでは9桁の整形を拒否する。
    EXPECT_STREQ("preserve", nano_fraction);            // [確認_異常系] - 失敗時に出力先を変更しない。
}

// 公開定数 CPLAT_UTC_TIME_RFC3339_TEXT_SIZE で宣言した配列へ9桁小数で整形できることの確認
TEST_F(utcTimeTest, format_rfc3339_succeeds_with_public_buffer_size)
{
    // Arrange
    const cplat_utc_time value = {0, 987654321};          // [状態] - epochと9桁の小数秒を用意する。
    char output[CPLAT_UTC_TIME_RFC3339_TEXT_SIZE] = {};   // [状態] - 公開定数の大きさで出力先を宣言する。

    // Pre-Assert

    // Act
    int actual_nano =
        cplat_utc_time_format_rfc3339(&value, 9, output, sizeof(output)); // [手順] - 配列の sizeof を渡して整形する。

    // Assert
    // [確認_正常系] - CPLAT_UTC_TIME_RFC3339_TEXT_SIZE が 31 以上であること。(終端込みの最大必要量を満たすことの確認)
    EXPECT_GE(CPLAT_UTC_TIME_RFC3339_TEXT_SIZE, 31U);
    EXPECT_EQ(CPLAT_OK, actual_nano);                       // [確認_正常系] - 9桁整形に成功する。
    EXPECT_STREQ("1970-01-01T00:00:00.987654321Z", output); // [確認_正常系] - ナノ秒を9桁で出力する。
}

// 非正規ナノ秒を RFC 3339 へ整形せず出力先を保持することの確認
TEST_F(utcTimeTest, format_rejects_unnormalized_nanoseconds_without_mutation)
{
    // Arrange
    const cplat_utc_time value = {0, 1000000000}; // [状態] - 1 秒以上のナノ秒部を持つ不正値を用意する。
    char output[32] = "preserve";                 // [状態] - 失敗時の出力保持を確認する文字列を用意する。

    // Pre-Assert

    // Act
    int actual_format =
        cplat_utc_time_format_rfc3339(&value, 3, output, sizeof(output)); // [手順] - 不正値を形式化する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_format); // [確認_異常系] - 非正規値を拒否する。
    EXPECT_STREQ("preserve", output);                     // [確認_異常系] - 失敗時に出力先を変更しない。
}

// UTC 時刻または出力先が NULL の場合に出力を変更しないことの確認
TEST_F(utcTimeTest, format_rejects_null_arguments_without_mutation)
{
    // Arrange
    const cplat_utc_time value = {0, 0}; // [状態] - epoch を用意する。
    char output[32] = "preserve";        // [状態] - 失敗時の出力保持を確認する文字列を用意する。

    // Pre-Assert

    // Act
    int actual_null_value = cplat_utc_time_format_rfc3339(nullptr, 3, output, sizeof(output));
    int actual_null_buffer = cplat_utc_time_format_rfc3339(&value, 3, nullptr, sizeof(output));

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_value);  // [確認_異常系] - UTC 時刻の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_buffer); // [確認_異常系] - バッファーの NULL を拒否する。
    EXPECT_STREQ("preserve", output);                          // [確認_異常系] - 失敗時に出力先を変更しない。
}

// OSの実時刻時計から正規化済みUTC時刻を取得することの確認
TEST_F(utcTimeTest, now_returns_normalized_value)
{
    // Arrange
    cplat_utc_time value = {17, 23}; // [状態] - 出力先を既知値で初期化する。
#if defined(PLATFORM_LINUX)
    Mock_time mock_time;
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    // [Pre-Assert確認_正常系] - CLOCK_REALTIME を指定して clock_gettime() が 1 回呼び出されること。
    // [Pre-Assert手順] - clock_gettime() から、出力引数に -1 秒 999999999 ナノ秒を設定して 0 を返す。
    EXPECT_CALL(mock_time, clock_gettime(_, _, _, CLOCK_REALTIME, _))
        .WillOnce(
            [](const char *, const int, const char *, clockid_t, struct timespec *timestamp)
            {
                timestamp->tv_sec = -1;
                timestamp->tv_nsec = 999999999;
                return 0;
            });
#endif

    // Act
    int actual_ret = cplat_utc_time_now(&value); // [手順] - 現在のUTCを取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - UTC取得に成功する。
#if defined(PLATFORM_LINUX)
    EXPECT_EQ(-1, value.tv_sec);         // [確認_正常系] - OSの負の秒値を保持する。
    EXPECT_EQ(999999999, value.tv_nsec); // [確認_正常系] - OSのナノ秒値を保持する。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_GE(value.tv_nsec, 0);          // [確認_正常系] - ナノ秒部が0以上である。
    EXPECT_LT(value.tv_nsec, 1000000000); // [確認_正常系] - ナノ秒部が1秒未満である。
#endif
}

// 出力先の省略を OS 時計へアクセスする前に拒否することの確認
TEST_F(utcTimeTest, now_rejects_null_output)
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
    EXPECT_CALL(mock_windows, GetSystemTimePreciseAsFileTime(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetSystemTimePreciseAsFileTime() が呼び出されないこと。
#endif

    // Act
    int actual_ret = cplat_utc_time_now(nullptr); // [手順] - 出力先を省略して取得する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret); // [確認_異常系] - 不正な出力先を拒否する。
}

#if defined(PLATFORM_WINDOWS)
// Windows FILETIME を Unix epoch UTC 秒とナノ秒へ正確に変換することの確認
TEST_F(utcTimeTest, now_converts_filetime_to_epoch_seconds_and_nanoseconds)
{
    // Arrange
    Mock_windows mock_windows;
    cplat_utc_time value = {17, 23}; // [状態] - 取得結果の格納先を初期化する。

    // Pre-Assert
    // [Pre-Assert手順] - GetSystemTimePreciseAsFileTime() から、FILETIME に 1.1234567 秒後の Unix epoch を設定して戻る。
    // [Pre-Assert確認_正常系] - FILETIME を 1.1234567 秒後の Unix epoch に設定する。
    EXPECT_CALL(mock_windows, GetSystemTimePreciseAsFileTime(_, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, LPFILETIME file_time)
            {
                ULARGE_INTEGER ticks = {};
                ticks.QuadPart = UINT64_C(116444736011234567);
                file_time->dwLowDateTime = ticks.LowPart;
                file_time->dwHighDateTime = ticks.HighPart;
            });

    // Act
    int actual_ret = cplat_utc_time_now(&value); // [手順] - Windows の現在UTC取得を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);     // [確認_正常系] - FILETIME 変換に成功する。
    EXPECT_EQ(1, value.tv_sec);          // [確認_正常系] - Unix epoch からの秒部を返す。
    EXPECT_EQ(123456700, value.tv_nsec); // [確認_正常系] - 100 ns 単位をナノ秒へ変換する。
}
#endif /* PLATFORM_WINDOWS */

#if defined(PLATFORM_LINUX)
// Linux の実時刻時計取得失敗時に出力値を維持することの確認
TEST_F(utcTimeTest, now_preserves_output_when_clock_gettime_fails)
{
    // Arrange
    Mock_time mock_time;
    cplat_utc_time value = {17, 23}; // [状態] - 失敗時の保持を確認する既知値を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - CLOCK_REALTIME の取得を 1 回試みること。
    // [Pre-Assert手順] - clock_gettime() から EIO を設定して -1 を返す。
    EXPECT_CALL(mock_time, clock_gettime(_, _, _, CLOCK_REALTIME, _))
        .WillOnce(
            [](const char *, const int, const char *, clockid_t, struct timespec *)
            {
                errno = EIO;
                return -1;
            });

    // Act
    int actual_ret = cplat_utc_time_now(&value); // [手順] - OS時計の取得を失敗させる。

    // Assert
    EXPECT_NE(CPLAT_OK, actual_ret); // [確認_異常系] - OS時計の失敗を返す。
    EXPECT_EQ(17, value.tv_sec);     // [確認_異常系] - 秒部を保持する。
    EXPECT_EQ(23, value.tv_nsec);    // [確認_異常系] - ナノ秒部を保持する。
}
#endif /* PLATFORM_LINUX */
