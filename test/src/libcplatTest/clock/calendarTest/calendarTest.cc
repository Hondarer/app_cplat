#include <testfw.h>
#include <cplat/base/result.h>
#include <cplat/clock/local_time.h>
#include <stdint.h>

extern "C"
{
    #include "clock_time_internal.h"
}

class calendarTest : public Test
{
};

// 先発グレゴリオ暦のうるう年規則が正しいことの確認
TEST_F(calendarTest, leap_year_uses_gregorian_century_rule)
{
    // Arrange
    bool leap_2024 = false; // [状態] - 2024年の判定先を初期化する。
    bool leap_2100 = true;  // [状態] - 2100年の判定先を初期化する。
    bool leap_2000 = false; // [状態] - 2000年の判定先を初期化する。

    // Pre-Assert

    // Act
    int actual_2024 = cplat_calendar_is_leap_year(2024, &leap_2024); // [手順] - 通常のうるう年を判定する。
    int actual_2100 = cplat_calendar_is_leap_year(2100, &leap_2100); // [手順] - 400で割り切れない世紀を判定する。
    int actual_2000 = cplat_calendar_is_leap_year(2000, &leap_2000); // [手順] - 400で割り切れる世紀を判定する。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_2024); // [確認_正常系] - 2024年の判定に成功する。
    EXPECT_TRUE(leap_2024);           // [確認_正常系] - 2024年はうるう年である。
    EXPECT_EQ(CPLAT_OK, actual_2100); // [確認_正常系] - 2100年の判定に成功する。
    EXPECT_FALSE(leap_2100);          // [確認_正常系] - 2100年は平年である。
    EXPECT_EQ(CPLAT_OK, actual_2000); // [確認_正常系] - 2000年の判定に成功する。
    EXPECT_TRUE(leap_2000);           // [確認_正常系] - 2000年はうるう年である。
}

// 月末の日数がうるう年を反映することの確認
TEST_F(calendarTest, days_in_month_handles_leap_february)
{
    // Arrange
    int days_2024 = 0; // [状態] - うるう年の結果を初期化する。
    int days_2023 = 0; // [状態] - 平年の結果を初期化する。

    // Pre-Assert

    // Act
    int actual_2024 = cplat_calendar_days_in_month(2024, 2, &days_2024); // [手順] - 2024年2月の日数を求める。
    int actual_2023 = cplat_calendar_days_in_month(2023, 2, &days_2023); // [手順] - 2023年2月の日数を求める。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_2024); // [確認_正常系] - 2024年2月の計算に成功する。
    EXPECT_EQ(29, days_2024);         // [確認_正常系] - うるう年の2月は29日である。
    EXPECT_EQ(CPLAT_OK, actual_2023); // [確認_正常系] - 2023年2月の計算に成功する。
    EXPECT_EQ(28, days_2023);         // [確認_正常系] - 平年の2月は28日である。
}

// 無効な月入力で日数の出力を変更しないことの確認
TEST_F(calendarTest, days_in_month_rejects_invalid_month_without_changing_output)
{
    // Arrange
    int days = 23; // [状態] - 日数の出力先に保持確認用の値を設定する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_calendar_days_in_month(2024, 13, &days); // [手順] - 不正な月で日数を求める。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret); // [確認_異常系] - 月13を拒否する。
    EXPECT_EQ(23, days);                               // [確認_異常系] - 失敗時に日数出力を維持する。
}

// 対応年代外の公開暦入力で出力を変更しないことの確認
TEST_F(calendarTest, public_calendar_rejects_year_outside_supported_range)
{
    // Arrange
    int days = 23;    // [状態] - 日数の出力先に保持確認用の値を設定する。
    bool leap = true; // [状態] - うるう年の出力先に保持確認用の値を設定する。

    // Pre-Assert

    // Act
    int actual_days = cplat_calendar_days_in_month(1969, 12, &days); // [手順] - 対応範囲外の年で月日数を求める。
    int actual_leap = cplat_calendar_is_leap_year(10000, &leap);     // [手順] - 対応範囲外の年をうるう年判定する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_days); // [確認_異常系] - 範囲外の月日数を拒否する。
    EXPECT_EQ(23, days);                                // [確認_異常系] - 失敗時に日数出力を維持する。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_leap); // [確認_異常系] - 範囲外のうるう年入力を拒否する。
    EXPECT_TRUE(leap);                                  // [確認_異常系] - 失敗時にbool出力を維持する。
}

// Unix エポック直前の日付と時刻の変換の確認
TEST_F(calendarTest, converts_last_second_before_epoch)
{
    // Arrange
    int year = 0;
    int month = 0;
    int day = 0;
    int hour = 0;
    int minute = 0;
    int second = 0;
    int day_count = 0;
    int64_t days = 0;

    // Act
    // [手順] - エポックの 1 秒前を暦へ変換し、月の日数とエポックからの日数を求める。
    int result = cplat_internal_clock_civil_from_seconds(-1, &year, &month, &day, &hour, &minute, &second);
    int month_result = cplat_internal_clock_days_in_month(year, month, &day_count);
    int days_result = cplat_internal_clock_days_from_civil(year, month, day, &days);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 暦への変換に成功する。
    EXPECT_EQ(1969, year); // [確認_正常系] - 1969 年になる。
    EXPECT_EQ(12, month); // [確認_正常系] - 12 月になる。
    EXPECT_EQ(31, day); // [確認_正常系] - 31 日になる。
    EXPECT_EQ(23, hour); // [確認_正常系] - 23 時になる。
    EXPECT_EQ(59, minute); // [確認_正常系] - 59 分になる。
    EXPECT_EQ(59, second); // [確認_正常系] - 59 秒になる。
    EXPECT_EQ(CPLAT_OK, month_result); // [確認_正常系] - 月の日数を取得できる。
    EXPECT_EQ(31, day_count);          // [確認_正常系] - 12 月は 31 日ある。
    EXPECT_EQ(CPLAT_OK, days_result); // [確認_正常系] - 日数への変換に成功する。
    EXPECT_EQ(-1, days); // [確認_正常系] - エポックの前日になる。
}
