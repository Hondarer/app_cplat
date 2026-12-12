#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/clock/local_time.h>
#include <cplat/crt/stdlib.h>
#include <cplat/clock/utc_time.h>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

static char g_local_time_saved_timezone[4096] = {};
static int g_local_time_had_timezone = 0;

#if defined(PLATFORM_LINUX)
static void set_local_time_test_timezone(const char *value)
{
    ASSERT_EQ(CPLAT_OK, cplat_setenv("TZ", value, 1, nullptr));
}
#endif /* PLATFORM_LINUX */

class localTimeTest : public Test
{
  protected:
    void SetUp() override
    {
        int exists = 0;
        ASSERT_EQ(CPLAT_OK, cplat_getenv("TZ", g_local_time_saved_timezone, sizeof(g_local_time_saved_timezone),
                                         &exists, nullptr));
        g_local_time_had_timezone = exists;
    }

    void TearDown() override
    {
        if (g_local_time_had_timezone != 0)
        {
            (void)cplat_setenv("TZ", g_local_time_saved_timezone, 1, nullptr);
        }
        else
        {
            (void)cplat_unsetenv("TZ", nullptr);
        }
    }
};

// ローカル日時型の共通 ABI 配置を確認する
TEST_F(localTimeTest, local_time_layout_matches_public_abi)
{
    // Arrange
    static_assert(!std::is_same<cplat_local_time, cplat_utc_time>::value, "local and UTC types must differ");
    static_assert(sizeof(cplat_local_time) == 40U, "local time layout size mismatch");
    static_assert(alignof(cplat_local_time) == 8U, "local time layout alignment mismatch");
    static_assert(offsetof(cplat_local_time, utc) == 0U, "local time UTC offset mismatch");
    static_assert(offsetof(cplat_local_time, utc_offset_seconds) == 16U, "local time UTC offset seconds mismatch");
    static_assert(offsetof(cplat_local_time, ambiguous) == 20U, "local time ambiguity offset mismatch");
    static_assert(offsetof(cplat_local_time, year) == 24U, "local time year offset mismatch");
    static_assert(offsetof(cplat_local_time, month) == 26U, "local time month offset mismatch");
    static_assert(offsetof(cplat_local_time, day) == 27U, "local time day offset mismatch");
    static_assert(offsetof(cplat_local_time, hour) == 28U, "local time hour offset mismatch");
    static_assert(offsetof(cplat_local_time, minute) == 29U, "local time minute offset mismatch");
    static_assert(offsetof(cplat_local_time, second) == 30U, "local time second offset mismatch");
    static_assert(offsetof(cplat_local_time, weekday) == 31U, "local time weekday offset mismatch");
    static_assert(offsetof(cplat_local_time, is_dst) == 32U, "local time DST offset mismatch");
    static_assert(offsetof(cplat_local_time, state) == 33U, "local time state offset mismatch");
    static_assert(offsetof(cplat_local_time, reserved) == 34U, "local time reserved offset mismatch");

    // Pre-Assert

    // Act

    // Assert
    EXPECT_EQ(40U, sizeof(cplat_local_time));                       // [確認_正常系] - ローカル日時型は40 byteである。
    EXPECT_EQ(8U, alignof(cplat_local_time));                       // [確認_正常系] - アラインメントは8 byteである。
    EXPECT_EQ(0U, offsetof(cplat_local_time, utc));                 // [確認_正常系] - UTC メンバーは先頭にある。
    EXPECT_EQ(16U, offsetof(cplat_local_time, utc_offset_seconds)); // [確認_正常系] - オフセットの位置を確認する。
    EXPECT_EQ(20U, offsetof(cplat_local_time, ambiguous));          // [確認_正常系] - 先後の位置を確認する。
    EXPECT_EQ(24U, offsetof(cplat_local_time, year));               // [確認_正常系] - 年の位置を確認する。
    EXPECT_EQ(26U, offsetof(cplat_local_time, month));              // [確認_正常系] - 月の位置を確認する。
    EXPECT_EQ(27U, offsetof(cplat_local_time, day));                // [確認_正常系] - 日の位置を確認する。
    EXPECT_EQ(28U, offsetof(cplat_local_time, hour));               // [確認_正常系] - 時の位置を確認する。
    EXPECT_EQ(29U, offsetof(cplat_local_time, minute));             // [確認_正常系] - 分の位置を確認する。
    EXPECT_EQ(30U, offsetof(cplat_local_time, second));             // [確認_正常系] - 秒の位置を確認する。
    EXPECT_EQ(31U, offsetof(cplat_local_time, weekday));            // [確認_正常系] - 曜日の位置を確認する。
    EXPECT_EQ(32U, offsetof(cplat_local_time, is_dst));             // [確認_正常系] - DST 状態の位置を確認する。
    EXPECT_EQ(33U, offsetof(cplat_local_time, state));              // [確認_正常系] - state の位置を確認する。
    EXPECT_EQ(34U, offsetof(cplat_local_time, reserved));           // [確認_正常系] - reserved の位置を確認する。
}

// 暦入力を遅延保持し、ナノ秒と暦属性の取得が規則照会を要求しないことの確認
TEST_F(localTimeTest, civil_builder_keeps_local_fields_lazy)
{
    // Arrange
    cplat_local_time value = {};
    int year = 0;
    int64_t nanosecond = -1;

    // Pre-Assert

    // Act
    int actual_build = cplat_local_time_from_civil(2024, 2, 29, 12, 34, 56, 123456789, &value);
    int actual_year = cplat_local_time_get_year(&value, &year);
    int actual_nanosecond = cplat_local_time_get_nanosecond(&value, &nanosecond);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_build);      // [確認_正常系] - 閏日の暦日時を保持する。
    EXPECT_EQ(CPLAT_OK, actual_year);       // [確認_正常系] - 既知の暦年をそのまま取得する。
    EXPECT_EQ(2024, year);                  // [確認_正常系] - 保持した暦年を返す。
    EXPECT_EQ(CPLAT_OK, actual_nanosecond); // [確認_正常系] - 共有ナノ秒を取得する。
    EXPECT_EQ(123456789, nanosecond);       // [確認_正常系] - 入力したナノ秒を保つ。
    EXPECT_EQ(0x02, value.state);           // [確認_正常系] - UTC や OS 属性をまだ計算しない。
}

// const のローカル日時からナノ秒を取得できることの確認
TEST_F(localTimeTest, get_nanosecond_accepts_const_value)
{
    // Arrange
    cplat_local_time source = {};
    int64_t nanosecond = -1;

    // [状態] - source に 2024-02-29 12:34:56.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 2, 29, 12, 34, 56, 123456789, &source));
    const cplat_local_time value = source; // [状態] - const の値へ複製する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_nanosecond(&value, &nanosecond); // [手順] - const の値を指定して呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                           // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(123456789, nanosecond);                          // [確認_正常系] - 保持したナノ秒を返すこと。
    EXPECT_EQ(0, std::memcmp(&source, &value, sizeof(value))); // [確認_正常系] - 値を変更しないこと。
}

// 秒への換算で桁あふれする日数を、未定義動作を起こさず範囲外として拒否することの確認
TEST_F(localTimeTest, add_days_rejects_huge_days_as_out_of_range)
{
    // Arrange
    cplat_local_time value = {};
    cplat_local_time output = {};

    // [状態] - value に 2024-01-02 03:04:05.000000006 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 6, &value));
    std::memset(&output, 0x5A, sizeof(output)); // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    const cplat_local_time before = output;

    // Pre-Assert

    // Act
    int actual_half_max =
        cplat_local_time_add_days(&value, INT64_MAX / 2, &output); // [手順] - INT64_MAX / 2 日を加算する。
    int actual_half_min =
        cplat_local_time_add_days(&value, INT64_MIN / 2, &output);          // [手順] - INT64_MIN / 2 日を加算する。
    int actual_max = cplat_local_time_add_days(&value, INT64_MAX, &output); // [手順] - INT64_MAX 日を加算する。
    int actual_min = cplat_local_time_add_days(&value, INT64_MIN, &output); // [手順] - INT64_MIN 日を加算する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_half_max); // [確認_異常系] - INT64_MAX / 2 日を範囲外として拒否する。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_half_min); // [確認_異常系] - INT64_MIN / 2 日を範囲外として拒否する。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_max);      // [確認_異常系] - INT64_MAX 日を範囲外として拒否する。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_min);      // [確認_異常系] - INT64_MIN 日を範囲外として拒否する。
    EXPECT_EQ(0, std::memcmp(&before, &output, sizeof(output))); // [確認_異常系] - 出力先を変更しない。
}

// 日数の加算が 9999-12-31 までを受け付け、その翌日を範囲外とすることの確認
TEST_F(localTimeTest, add_days_accepts_last_supported_day_and_rejects_next_day)
{
    // Arrange
    cplat_local_time value = {};
    cplat_local_time output = {};
    int year = 0;
    int month = 0;
    int day = 0;

    // [状態] - value に 9999-12-30 23:59:59 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(9999, 12, 30, 23, 59, 59, 0, &value));

    // Pre-Assert

    // Act
    int actual_last = cplat_local_time_add_days(&value, 1, &output); // [手順] - 1 日を加算する。
    // [手順] - 結果の暦年、月、日を取得する。
    int actual_year = cplat_local_time_get_year(&output, &year);
    int actual_month = cplat_local_time_get_month(&output, &month);
    int actual_day = cplat_local_time_get_day(&output, &day);
    int actual_next = cplat_local_time_add_days(&value, 2, &output); // [手順] - 2 日を加算する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_last);               // [確認_正常系] - 9999-12-31 への加算を受け付ける。
    EXPECT_EQ(CPLAT_OK, actual_year);               // [確認_正常系] - 結果の暦年を取得する。
    EXPECT_EQ(CPLAT_OK, actual_month);              // [確認_正常系] - 結果の月を取得する。
    EXPECT_EQ(CPLAT_OK, actual_day);                // [確認_正常系] - 結果の日を取得する。
    EXPECT_EQ(9999, year);                          // [確認_正常系] - 結果の暦年が 9999 であること。
    EXPECT_EQ(12, month);                           // [確認_正常系] - 結果の月が 12 であること。
    EXPECT_EQ(31, day);                             // [確認_正常系] - 結果の日が 31 であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_next); // [確認_異常系] - 10000-01-01 への加算を範囲外として拒否する。
}

// 年数の加算が、年数の範囲より先にポインターと入力の妥当性を検査することの確認
TEST_F(localTimeTest, add_years_checks_arguments_before_years_range)
{
    // Arrange
    cplat_local_time value = {};
    cplat_local_time invalid = {};
    cplat_local_time output = {};

    // [状態] - value に 2024-01-02 03:04:05 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 0, &value));
    invalid = value;
    invalid.state = 0xe0U; // [状態] - 未定義の状態のビットを立てた不正な値を作る。

    // Pre-Assert

    // Act
    // [手順] - value に nullptr、years に INT64_MAX を指定して呼び出す。
    int actual_null_value = cplat_local_time_add_years(nullptr, INT64_MAX, &output);
    // [手順] - value_out に nullptr、years に INT64_MIN を指定して呼び出す。
    int actual_null_output = cplat_local_time_add_years(&value, INT64_MIN, nullptr);
    // [手順] - 不正な値と INT64_MAX を指定して呼び出す。
    int actual_invalid = cplat_local_time_add_years(&invalid, INT64_MAX, &output);
    // [手順] - 正しい値と INT64_MAX を指定して呼び出す。
    int actual_range = cplat_local_time_add_years(&value, INT64_MAX, &output);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_value);  // [確認_異常系] - NULL の入力を不正な引数とする。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_output); // [確認_異常系] - NULL の出力先を不正な引数とする。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_invalid);     // [確認_異常系] - 不正な値を不正な引数とする。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_range);           // [確認_異常系] - 正しい値では年数を範囲外とする。
}

#if defined(PLATFORM_LINUX)

// POSIX TZ の固定オフセットを解決し、ローカル形式と曜日計算を分離することの確認
TEST_F(localTimeTest, fixed_posix_timezone_resolves_and_formats_with_numeric_offset)
{
    // Arrange
    set_local_time_test_timezone("UTC0");
    cplat_local_time value = {};
    cplat_utc_time utc = {};
    char output[40] = {};

    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));

    // Pre-Assert

    // Act
    int actual_get_utc = cplat_local_time_get_utc(&value, &utc);
    int actual_format = cplat_local_time_format_rfc3339(&value, 3, output, sizeof(output));

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_get_utc);                   // [確認_正常系] - 固定 UTC 規則で時刻を解決する。
    EXPECT_EQ(CPLAT_OK, actual_format);                    // [確認_正常系] - 3 桁の小数秒を形式化する。
    EXPECT_STREQ("2024-01-02T03:04:05.123+00:00", output); // [確認_正常系] - 0 時差も数値形式で返す。
    EXPECT_EQ(0x0f, value.state);                          // [確認_正常系] - 曜日は要求されるまで計算しない。
    EXPECT_EQ(123456789, utc.tv_nsec);                     // [確認_正常系] - 形式化で保持精度を変更しない。
}

// 固定 UTC より西のローカル時差を RFC 3339 の負オフセットで形式化することの確認
TEST_F(localTimeTest, fixed_negative_offset_formats_with_negative_sign)
{
    // Arrange
    set_local_time_test_timezone("EST5");
    cplat_local_time value = {};
    char output[40] = {};

    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));

    // Pre-Assert

    // Act
    int actual_format = cplat_local_time_format_rfc3339(&value, 3, output, sizeof(output));

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_format);                    // [確認_正常系] - 固定 UTC-5 の日時整形に成功する。
    EXPECT_STREQ("2024-01-02T03:04:05.123-05:00", output); // [確認_正常系] - 負のオフセットを保持する。
}

// RFC 3339 に表せない秒単位 UTC オフセットを拒否し、値とバッファーを保持することの確認
TEST_F(localTimeTest, format_rejects_subminute_offset_without_mutation)
{
    // Arrange
    set_local_time_test_timezone("XXX-0:19:32");
    cplat_local_time value = {};
    char output[40] = "preserve";

    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));
    const cplat_local_time original = value;

    // Pre-Assert

    // Act
    int actual_format = cplat_local_time_format_rfc3339(&value, 3, output, sizeof(output));

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_format);            // [確認_異常系] - 分単位でないオフセットを拒否する。
    EXPECT_STREQ("preserve", output);                            // [確認_異常系] - 失敗時に出力先を変更しない。
    EXPECT_EQ(0, std::memcmp(&original, &value, sizeof(value))); // [確認_異常系] - 失敗時に日時属性を変更しない。
}

// POSIX の明示ルールから重複時刻の両候補を UTC 順で選び分けることの確認
TEST_F(localTimeTest, fallback_overlap_selects_earlier_and_later_utc_candidates)
{
    // Arrange
    set_local_time_test_timezone("EST5EDT,M3.2.0/2,M11.1.0/2");
    cplat_local_time earlier = {};
    cplat_local_time later = {};
    cplat_utc_time earlier_utc = {};
    cplat_utc_time later_utc = {};
    int earlier_dst = -1;
    int later_dst = -1;
    int earlier_offset = 0;
    int later_offset = 0;

    // [状態] - earlier に 2026-11-01 01:30:00 の重複時刻の早い候補を設定する。
    // [状態確認] - cplat_local_time_from_civil_with_ambiguous() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil_with_ambiguous(2026, 11, 1, 1, 30, 0, 0,
                                                                   CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &earlier));
    // [状態] - later に 2026-11-01 01:30:00 の重複時刻の遅い候補を設定する。
    // [状態確認] - cplat_local_time_from_civil_with_ambiguous() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil_with_ambiguous(2026, 11, 1, 1, 30, 0, 0,
                                                                   CPLAT_LOCAL_TIME_AMBIGUOUS_LATER, &later));

    // Pre-Assert

    // Act
    int actual_earlier = cplat_local_time_get_utc(&earlier, &earlier_utc);
    int actual_later = cplat_local_time_get_utc(&later, &later_utc);
    int actual_earlier_dst = cplat_local_time_get_is_dst(&earlier, &earlier_dst);
    int actual_later_dst = cplat_local_time_get_is_dst(&later, &later_dst);
    int actual_earlier_offset = cplat_local_time_get_offset_seconds(&earlier, &earlier_offset);
    int actual_later_offset = cplat_local_time_get_offset_seconds(&later, &later_offset);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_earlier);                    // [確認_正常系] - 先側候補を解決する。
    EXPECT_EQ(CPLAT_OK, actual_later);                      // [確認_正常系] - 後側候補を解決する。
    EXPECT_EQ(3600, later_utc.tv_sec - earlier_utc.tv_sec); // [確認_正常系] - 先後は UTC 順に 1 時間離れる。
    EXPECT_EQ(CPLAT_OK, actual_earlier_dst);                // [確認_正常系] - 先側候補の夏時間状態を取得する。
    EXPECT_EQ(1, earlier_dst);                              // [確認_正常系] - 先側候補は夏時間である。
    EXPECT_EQ(CPLAT_OK, actual_later_dst);                  // [確認_正常系] - 後側候補の夏時間状態を取得する。
    EXPECT_EQ(0, later_dst);                                // [確認_正常系] - 後側候補は標準時である。
    EXPECT_EQ(CPLAT_OK, actual_earlier_offset);             // [確認_正常系] - 先側の時差を取得する。
    EXPECT_EQ(-14400, earlier_offset);                      // [確認_正常系] - 先側の時差は UTC-4 である。
    EXPECT_EQ(CPLAT_OK, actual_later_offset);               // [確認_正常系] - 後側の時差を取得する。
    EXPECT_EQ(-18000, later_offset);                        // [確認_正常系] - 後側の時差は UTC-5 である。
}

// 春の時差切り替えで存在しないローカル日時を拒否し値を維持することの確認
TEST_F(localTimeTest, spring_gap_is_rejected_without_mutating_value)
{
    // Arrange
    set_local_time_test_timezone("EST5EDT,M3.2.0/2,M11.1.0/2");
    cplat_local_time value = {};
    cplat_utc_time utc = {17, 23};
    // [状態] - value に 2026-03-08 02:30:00.000000777 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2026, 3, 8, 2, 30, 0, 777, &value));
    const cplat_local_time before = value;

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_utc(&value, &utc);

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);         // [確認_異常系] - 存在しない 02:30 を拒否する。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - 失敗時に値を変更しない。
    EXPECT_EQ(17, utc.tv_sec);                                 // [確認_異常系] - 失敗時に UTC 出力を変更しない。
    EXPECT_EQ(23, utc.tv_nsec);                                // [確認_異常系] - UTC ナノ秒出力も維持する。
}

// Kyiv 1990 年の重複で DST 状態が同じでも UTC 候補を先後に分けることの確認
TEST_F(localTimeTest, kyiv_1990_overlap_uses_utc_order_when_both_candidates_are_dst)
{
    // Arrange
    set_local_time_test_timezone("Europe/Kyiv");
    cplat_local_time earlier = {};
    cplat_local_time later = {};
    cplat_utc_time earlier_utc = {};
    cplat_utc_time later_utc = {};
    int earlier_dst = -1;
    int later_dst = -1;

    // [状態] - earlier に 1990-07-01 01:30:00 の重複時刻の早い候補を設定する。
    // [状態確認] - cplat_local_time_from_civil_with_ambiguous() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil_with_ambiguous(1990, 7, 1, 1, 30, 0, 0,
                                                                   CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &earlier));
    // [状態] - later に 1990-07-01 01:30:00 の重複時刻の遅い候補を設定する。
    // [状態確認] - cplat_local_time_from_civil_with_ambiguous() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil_with_ambiguous(1990, 7, 1, 1, 30, 0, 0,
                                                                   CPLAT_LOCAL_TIME_AMBIGUOUS_LATER, &later));

    // Pre-Assert

    // Act
    int actual_earlier = cplat_local_time_get_utc(&earlier, &earlier_utc);
    int actual_later = cplat_local_time_get_utc(&later, &later_utc);
    int actual_earlier_dst = cplat_local_time_get_is_dst(&earlier, &earlier_dst);
    int actual_later_dst = cplat_local_time_get_is_dst(&later, &later_dst);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_earlier);                    // [確認_正常系] - 先側 UTC 候補を解決する。
    EXPECT_EQ(CPLAT_OK, actual_later);                      // [確認_正常系] - 後側 UTC 候補を解決する。
    EXPECT_EQ(3600, later_utc.tv_sec - earlier_utc.tv_sec); // [確認_正常系] - 候補順は UTC 秒で決める。
    EXPECT_EQ(CPLAT_OK, actual_earlier_dst);                // [確認_正常系] - 先側候補の DST 状態を取得する。
    EXPECT_EQ(1, earlier_dst);                              // [確認_正常系] - 先側候補は DST である。
    EXPECT_EQ(CPLAT_OK, actual_later_dst);                  // [確認_正常系] - 後側候補の DST 状態を取得する。
    EXPECT_EQ(1, later_dst);                                // [確認_正常系] - 後側候補も DST である。
}

// TZif の末尾 POSIX 規則を使い、将来の重複時刻を解決することの確認
TEST_F(localTimeTest, explicit_posix_rules_resolve_future_time_after_tzif_horizon)
{
    // Arrange
    set_local_time_test_timezone("EST5EDT,M3.2.0/2,M11.1.0/2");
    cplat_local_time value = {};
    int offset = 0;

    // [状態] - value に 2040-07-01 12:00:00 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2040, 7, 1, 12, 0, 0, 0, &value));

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_offset_seconds(&value, &offset);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - POSIX 末尾規則を解析する。
    EXPECT_EQ(-14400, offset);       // [確認_正常系] - 2040 年 7 月は UTC-4 である。
}

// 年9999のローカル日時を POSIX UTC 規則で分解できることの確認
TEST_F(localTimeTest, supported_maximum_local_year_is_resolvable)
{
    // Arrange
    set_local_time_test_timezone("UTC0");
    cplat_local_time value = {};
    cplat_utc_time utc = {};

    // [状態] - value に 9999-12-31 23:59:59.999999999 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(9999, 12, 31, 23, 59, 59, 999999999, &value));

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_utc(&value, &utc);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 最大対応年を解決する。
    EXPECT_EQ(INT64_C(253402300799), utc.tv_sec); // [確認_正常系] - 対応年終端の POSIX 秒を返す。
    EXPECT_EQ(999999999, utc.tv_nsec);            // [確認_正常系] - ナノ秒を維持する。
}

// TZ ファイルがない場合に別規則へ置換せずに失敗することの確認
TEST_F(localTimeTest, missing_colon_zone_file_does_not_fall_back)
{
    // Arrange
    set_local_time_test_timezone(":/definitely/not/a/timezone/file");
    cplat_local_time value = {};
    cplat_utc_time utc = {13, 17};
    // [状態] - value に 2024-01-02 03:04:05 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 0, &value));
    const cplat_local_time before = value;

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_utc(&value, &utc);

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);                // [確認_異常系] - 未設定ゾーンへ置換せず失敗する。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - 失敗時に値を維持する。
    EXPECT_EQ(13, utc.tv_sec);                                 // [確認_異常系] - 出力先も維持する。
}

// ローカル規則の解決に失敗した場合に文字列と日時を変更しないことの確認
TEST_F(localTimeTest, format_preserves_buffer_and_value_when_timezone_resolution_fails)
{
    // Arrange
    set_local_time_test_timezone(":/definitely/not/a/timezone/file");
    cplat_local_time value = {};
    char output[40] = "preserve";
    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));
    const cplat_local_time before = value;

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_format_rfc3339(&value, 3, output, sizeof(output));

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 規則ファイルがないため形式化に失敗する。
    EXPECT_STREQ("preserve", output);           // [確認_異常系] - 失敗時に文字列を変更しない。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - 失敗時に日時属性を変更しない。
}

// DST 規則を省略した POSIX TZ を推測せず unsupported とすることの確認
TEST_F(localTimeTest, omitted_posix_dst_rules_are_unsupported)
{
    // Arrange
    set_local_time_test_timezone("QQQ3RRR");
    cplat_local_time value = {};
    cplat_utc_time utc = {13, 17};
    // [状態] - value に 2024-07-01 12:00:00 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 7, 1, 12, 0, 0, 0, &value));
    const cplat_local_time before = value;

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_utc(&value, &utc);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret);              // [確認_異常系] - posixrules の推測をしない。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - 失敗時に値を維持する。
    EXPECT_EQ(13, utc.tv_sec);                                 // [確認_異常系] - 出力先も維持する。
}

// 1969 UTC を現地 1970 年へ、10000 UTC を現地 9999 年へ正しく写すことの確認
TEST_F(localTimeTest, utc_year_boundary_maps_into_supported_local_year)
{
    // Arrange
    set_local_time_test_timezone("QXZ-14");
    cplat_local_time from_1969 = {};
    cplat_utc_time before_epoch_year = {-50400, 123};
    int year_1969 = 0;
    int month_1969 = 0;
    int day_1969 = 0;
    int hour_1969 = 0;
    int minute_1969 = 0;
    int second_1969 = 0;
    int64_t nanosecond_1969 = -1;

    // [状態] - from_1969 に before_epoch_year の UTC から変換した日時を設定する。
    // [状態確認] - cplat_local_time_from_utc() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_utc(&before_epoch_year, &from_1969));

    // Pre-Assert

    // Act
    int actual_1969 = cplat_local_time_get_civil(&from_1969, &year_1969, &month_1969, &day_1969, &hour_1969,
                                                 &minute_1969, &second_1969, &nanosecond_1969);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_1969); // [確認_正常系] - 1969 UTC を対応範囲の現地日付へ変換する。
    EXPECT_EQ(1970, year_1969);       // [確認_正常系] - UTC+14 で1970年になる。
    EXPECT_EQ(1, month_1969);         // [確認_正常系] - 月を維持する。
    EXPECT_EQ(1, day_1969);           // [確認_正常系] - 日を維持する。
    EXPECT_EQ(0, hour_1969);          // [確認_正常系] - 日境界を正しく越える。
    EXPECT_EQ(123, nanosecond_1969);  // [確認_正常系] - ナノ秒を維持する。

    // Arrange
    set_local_time_test_timezone("QXZ3");
    cplat_local_time from_10000 = {};
    cplat_utc_time after_maximum_year = {INT64_C(253402304400), 456};
    int year_10000 = 0;
    int month_10000 = 0;
    int day_10000 = 0;
    int hour_10000 = 0;
    int minute_10000 = 0;
    int second_10000 = 0;
    int64_t nanosecond_10000 = -1;
    // [状態] - from_10000 に after_maximum_year の UTC から変換した日時を設定する。
    // [状態確認] - cplat_local_time_from_utc() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_utc(&after_maximum_year, &from_10000));

    // Act
    int actual_10000 = cplat_local_time_get_civil(&from_10000, &year_10000, &month_10000, &day_10000, &hour_10000,
                                                  &minute_10000, &second_10000, &nanosecond_10000);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_10000); // [確認_正常系] - 10000 UTC を対応範囲の現地日付へ変換する。
    EXPECT_EQ(9999, year_10000);       // [確認_正常系] - UTC-3 で9999年になる。
    EXPECT_EQ(12, month_10000);        // [確認_正常系] - 月末へ戻る。
    EXPECT_EQ(31, day_10000);          // [確認_正常系] - 年境界の前日になる。
    EXPECT_EQ(22, hour_10000);         // [確認_正常系] - UTC-3 を適用する。
    EXPECT_EQ(456, nanosecond_10000);  // [確認_正常系] - ナノ秒を維持する。
}

// UTC-only 値から曖昧選択を変更し、暦日時を保持することの確認
TEST_F(localTimeTest, set_ambiguous_on_utc_value_keeps_civil_time)
{
    // Arrange
    set_local_time_test_timezone("EST5EDT,M3.2.0/2,M11.1.0/2");
    cplat_utc_time earlier_utc = {INT64_C(1793511000), 42};
    cplat_local_time value = {};
    cplat_utc_time selected_utc = {};
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int64_t nanosecond = -1;

    // [状態] - value に earlier_utc の UTC から変換した日時を設定する。
    // [状態確認] - cplat_local_time_from_utc() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_utc(&earlier_utc, &value));

    // Pre-Assert

    // Act
    int actual_set = cplat_local_time_set_ambiguous(&value, CPLAT_LOCAL_TIME_AMBIGUOUS_LATER);
    int actual_utc = cplat_local_time_get_utc(&value, &selected_utc);
    int actual_civil = cplat_local_time_get_civil(&value, &year, &month, &day, &hour, &minute, &second, &nanosecond);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_set);                     // [確認_正常系] - UTC-only 値へ後側選択を設定する。
    EXPECT_EQ(CPLAT_OK, actual_utc);                     // [確認_正常系] - 後側 UTC 候補を取得する。
    EXPECT_EQ(INT64_C(1793514600), selected_utc.tv_sec); // [確認_正常系] - UTC が後側候補へ切り替わる。
    EXPECT_EQ(CPLAT_OK, actual_civil);                   // [確認_正常系] - 元のローカル暦日時を保つ。
    EXPECT_EQ(2026, year);                               // [確認_正常系] - 年を維持する。
    EXPECT_EQ(11, month);                                // [確認_正常系] - 月を維持する。
    EXPECT_EQ(1, day);                                   // [確認_正常系] - 日を維持する。
    EXPECT_EQ(1, hour);                                  // [確認_正常系] - 時を維持する。
    EXPECT_EQ(30, minute);                               // [確認_正常系] - 分を維持する。
    EXPECT_EQ(42, nanosecond);                           // [確認_正常系] - ナノ秒を維持する。
}

// 完全補完後の全フラグとキャッシュが規則変更後も維持されることの確認
TEST_F(localTimeTest, complete_sets_all_flags_and_keeps_the_cached_snapshot)
{
    // Arrange
    set_local_time_test_timezone("UTC0");
    cplat_local_time value = {};
    // [状態] - value に 2024-06-15 10:20:30.000000040 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 6, 15, 10, 20, 30, 40, &value));

    // Pre-Assert

    // Act
    int actual_complete = cplat_local_time_complete(&value);
    const cplat_local_time completed = value;
    set_local_time_test_timezone("EST5");
    int actual_second_complete = cplat_local_time_complete(&value);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_complete);        // [確認_正常系] - 全属性を補完する。
    EXPECT_EQ(0x1f, completed.state);            // [確認_正常系] - 既知ビットをすべて設定する。
    EXPECT_EQ(CPLAT_OK, actual_second_complete); // [確認_正常系] - 補完済み値を返す。
    // [確認_正常系] - 規則変更後もキャッシュを更新しない。
    EXPECT_EQ(0, std::memcmp(&completed, &value, sizeof(value)));
}

// ゼロ演算が未解決要求と既知キャッシュをそのまま保持することの確認
TEST_F(localTimeTest, zero_calendar_and_span_operations_preserve_input_cache)
{
    // Arrange
    set_local_time_test_timezone("EST5EDT,M3.2.0/2,M11.1.0/2");
    cplat_local_time value = {};
    cplat_local_time output = {};
    const cplat_timespan zero = {0, 0};

    // [状態] - value に 2026-11-01 01:30:00.000000009 の重複時刻の遅い候補を設定する。
    // [状態確認] - cplat_local_time_from_civil_with_ambiguous() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil_with_ambiguous(2026, 11, 1, 1, 30, 0, 9,
                                                                   CPLAT_LOCAL_TIME_AMBIGUOUS_LATER, &value));
    const cplat_local_time before_lazy = value;

    // Pre-Assert

    // Act
    int actual_span = cplat_local_time_add_timespan(&value, &zero, &output);
    int actual_days = cplat_local_time_add_days(&value, 0, &output);
    int actual_months = cplat_local_time_add_months(&value, 0, &output);
    int actual_years = cplat_local_time_add_years(&value, 0, &output);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_span);                                 // [確認_正常系] - ゼロ時間幅を加算する。
    EXPECT_EQ(0, std::memcmp(&before_lazy, &output, sizeof(output))); // [確認_正常系] - 未解決要求を維持する。
    EXPECT_EQ(CPLAT_OK, actual_days);                                 // [確認_正常系] - ゼロ日を加算する。
    EXPECT_EQ(0, std::memcmp(&before_lazy, &output, sizeof(output))); // [確認_正常系] - 遅延キャッシュを維持する。
    EXPECT_EQ(CPLAT_OK, actual_months);                               // [確認_正常系] - ゼロ月を加算する。
    EXPECT_EQ(0, std::memcmp(&before_lazy, &output, sizeof(output))); // [確認_正常系] - 先後要求を維持する。
    EXPECT_EQ(CPLAT_OK, actual_years);                                // [確認_正常系] - ゼロ年を加算する。
    EXPECT_EQ(0, std::memcmp(&before_lazy, &output, sizeof(output))); // [確認_正常系] - 入力キャッシュを維持する。

    // Arrange_2
    // [状態] - value の UTC を output.utc へ取得する。
    // [状態確認] - cplat_local_time_get_utc() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_get_utc(&value, &output.utc));
    const cplat_local_time before_resolved = value;

    // Act
    actual_span = cplat_local_time_add_timespan(&value, &zero, &output);
    actual_days = cplat_local_time_add_days(&value, 0, &output);
    actual_months = cplat_local_time_add_months(&value, 0, &output);
    actual_years = cplat_local_time_add_years(&value, 0, &output);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_span); // [確認_正常系] - 解決済みの値へゼロ幅を加算する。
    EXPECT_EQ(0, std::memcmp(&before_resolved, &output, sizeof(output))); // [確認_正常系] - 既知キャッシュを維持する。
    EXPECT_EQ(CPLAT_OK, actual_days); // [確認_正常系] - 解決済みの値へゼロ日を加算する。
    EXPECT_EQ(0, std::memcmp(&before_resolved, &output, sizeof(output))); // [確認_正常系] - 曜日と先後を維持する。
    EXPECT_EQ(CPLAT_OK, actual_months); // [確認_正常系] - 解決済みの値へゼロ月を加算する。
    EXPECT_EQ(0, std::memcmp(&before_resolved, &output, sizeof(output))); // [確認_正常系] - 暦キャッシュを維持する。
    EXPECT_EQ(CPLAT_OK, actual_years); // [確認_正常系] - 解決済みの値へゼロ年を加算する。
    EXPECT_EQ(0, std::memcmp(&before_resolved, &output, sizeof(output))); // [確認_正常系] - 全属性を維持する。
}

// バッファー不足で文字列とローカル日時を変更しないことの確認
TEST_F(localTimeTest, format_buffer_failure_preserves_buffer_and_cache)
{
    // Arrange
    set_local_time_test_timezone("UTC0");
    cplat_local_time value = {};
    char output[8] = {'x', 'x', 'x', 'x', 'x', 'x', 'x', '\0'};
    // [状態] - value に 2024-01-02 03:04:05.000000006 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 6, &value));
    const cplat_local_time before = value;

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_format_rfc3339(&value, 0, output, 1U);

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);         // [確認_異常系] - 不足する容量を拒否する。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - ローカル日時のキャッシュを維持する。
    EXPECT_EQ('x', output[0]);                                 // [確認_異常系] - バッファーを変更しない。
}

// 小数秒 0 桁と 9 桁で、必要な容量ちょうどの出力先に整形でき、1 バイト小さい出力先を拒否することの確認
TEST_F(localTimeTest, format_boundary_buffer_sizes)
{
    // Arrange
    set_local_time_test_timezone("UTC0");
    cplat_local_time value = {};
    char exact_no_fraction[26] = {};           // [状態] - 小数なしの必要量 26 の出力先を用意する。
    char short_no_fraction[25] = "preserve";   // [状態] - 小数なしの必要量より 1 小さい出力先を用意する。
    char exact_nano_fraction[36] = {};         // [状態] - 9 桁小数の必要量 36 の出力先を用意する。
    char short_nano_fraction[35] = "preserve"; // [状態] - 9 桁小数の必要量より 1 小さい出力先を用意する。
    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));

    // Pre-Assert

    // Act
    int actual_short_no_fraction =
        cplat_local_time_format_rfc3339(&value, 0, short_no_fraction,
                                        sizeof(short_no_fraction)); // [手順] - 25 バイトで整形する。
    int actual_exact_no_fraction =
        cplat_local_time_format_rfc3339(&value, 0, exact_no_fraction,
                                        sizeof(exact_no_fraction)); // [手順] - 26 バイトで整形する。
    int actual_short_nano_fraction = cplat_local_time_format_rfc3339(
        &value, 9, short_nano_fraction, sizeof(short_nano_fraction)); // [手順] - 35 バイトで 9 桁の整形をする。
    int actual_exact_nano_fraction = cplat_local_time_format_rfc3339(
        &value, 9, exact_nano_fraction, sizeof(exact_nano_fraction)); // [手順] - 36 バイトで 9 桁の整形をする。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_short_no_fraction);   // [確認_異常系] - 25 バイトを拒否する。
    EXPECT_STREQ("preserve", short_no_fraction);                       // [確認_異常系] - 失敗時に出力先を変更しない。
    EXPECT_EQ(CPLAT_OK, actual_exact_no_fraction);                     // [確認_正常系] - 26 バイトで整形に成功する。
    EXPECT_STREQ("2024-01-02T03:04:05+00:00", exact_no_fraction);      // [確認_正常系] - 小数なしの文字列を返す。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_short_nano_fraction); // [確認_異常系] - 35 バイトを拒否する。
    EXPECT_STREQ("preserve", short_nano_fraction);                     // [確認_異常系] - 失敗時に出力先を変更しない。
    EXPECT_EQ(CPLAT_OK, actual_exact_nano_fraction); // [確認_正常系] - 36 バイトで 9 桁の整形に成功する。
    // [確認_正常系] - 9 桁小数の文字列を返す。
    EXPECT_STREQ("2024-01-02T03:04:05.123456789+00:00", exact_nano_fraction);
}

// 公開定数 CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE で宣言した配列へ 9 桁小数で整形できることの確認
TEST_F(localTimeTest, format_succeeds_with_public_buffer_size)
{
    // Arrange
    set_local_time_test_timezone("EST5");
    cplat_local_time value = {};
    char output[CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE] = {}; // [状態] - 公開定数の大きさで出力先を宣言する。
    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));

    // Pre-Assert

    // Act
    int actual_format =
        cplat_local_time_format_rfc3339(&value, 9, output, sizeof(output)); // [手順] - 配列の sizeof を渡して整形する。

    // Assert
    // [確認_正常系] - CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE が 36 以上であること。(終端込みの最大必要量を満たすことの確認)
    EXPECT_GE(CPLAT_LOCAL_TIME_RFC3339_BUFFER_SIZE, 36U);
    EXPECT_EQ(CPLAT_OK, actual_format);                          // [確認_正常系] - 9 桁小数の整形に成功する。
    EXPECT_STREQ("2024-01-02T03:04:05.123456789-05:00", output); // [確認_正常系] - 負のオフセットを含めて返す。
}

// 日時または出力先が NULL の場合に入力と出力を変更しないことの確認
TEST_F(localTimeTest, format_rejects_null_arguments_without_mutation)
{
    // Arrange
    set_local_time_test_timezone("UTC0");
    cplat_local_time value = {};
    char output[40] = "preserve";
    // [状態] - value に 2024-01-02 03:04:05.123456789 の日時を設定する。
    // [状態確認] - cplat_local_time_from_civil() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_civil(2024, 1, 2, 3, 4, 5, 123456789, &value));
    const cplat_local_time before = value;

    // Pre-Assert

    // Act
    int actual_null_value = cplat_local_time_format_rfc3339(nullptr, 3, output, sizeof(output));
    int actual_null_buffer = cplat_local_time_format_rfc3339(&value, 3, nullptr, sizeof(output));

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_value);  // [確認_異常系] - 日時の NULL を拒否する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_buffer); // [確認_異常系] - バッファーの NULL を拒否する。
    EXPECT_STREQ("preserve", output);                          // [確認_異常系] - 失敗時に出力先を変更しない。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - 失敗時に日時属性を変更しない。
}

// 対応範囲外となる UTC-only 値の一括取得が全出力先と入力キャッシュを維持することの確認
TEST_F(localTimeTest, out_of_range_get_civil_preserves_all_outputs_and_cache)
{
    // Arrange
    set_local_time_test_timezone("QXZ3");
    cplat_local_time value = {};
    const cplat_utc_time utc_outside_local_range = {-50400, 77};
    // [状態] - value に utc_outside_local_range の UTC から変換した日時を設定する。
    // [状態確認] - cplat_local_time_from_utc() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_time_from_utc(&utc_outside_local_range, &value));
    const cplat_local_time before = value;
    int year = 99;
    int month = 98;
    int day = 97;
    int hour = 96;
    int minute = 95;
    int second = 94;
    int64_t nanosecond = 93;

    // Pre-Assert

    // Act
    int actual_ret = cplat_local_time_get_civil(&value, &year, &month, &day, &hour, &minute, &second, &nanosecond);

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret);             // [確認_異常系] - 現地年1970より前を拒否する。
    EXPECT_EQ(0, std::memcmp(&before, &value, sizeof(value))); // [確認_異常系] - 入力キャッシュを維持する。
    EXPECT_EQ(99, year);                                       // [確認_異常系] - 年出力を維持する。
    EXPECT_EQ(98, month);                                      // [確認_異常系] - 月出力を維持する。
    EXPECT_EQ(97, day);                                        // [確認_異常系] - 日出力を維持する。
    EXPECT_EQ(96, hour);                                       // [確認_異常系] - 時出力を維持する。
    EXPECT_EQ(95, minute);                                     // [確認_異常系] - 分出力を維持する。
    EXPECT_EQ(94, second);                                     // [確認_異常系] - 秒出力を維持する。
    EXPECT_EQ(93, nanosecond);                                 // [確認_異常系] - ナノ秒出力を維持する。
}

#endif /* PLATFORM_LINUX */
