#include "localTimeTestSupport.h"

extern "C"
{
    #include "clock_time_internal.h"
}

class clockLocalRulesTest : public LocalTimeTestBase
{
};

#if defined(PLATFORM_LINUX)
// POSIX の明示ルールから重複時刻の両候補を UTC 順で選び分けることの確認
TEST_F(clockLocalRulesTest, fallback_overlap_selects_earlier_and_later_utc_candidates)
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
TEST_F(clockLocalRulesTest, spring_gap_is_rejected_without_mutating_value)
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
TEST_F(clockLocalRulesTest, kyiv_1990_overlap_uses_utc_order_when_both_candidates_are_dst)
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
TEST_F(clockLocalRulesTest, explicit_posix_rules_resolve_future_time_after_tzif_horizon)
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

// 年 9999 のローカル日時を POSIX UTC 規則で分解できることの確認
TEST_F(clockLocalRulesTest, supported_maximum_local_year_is_resolvable)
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
TEST_F(clockLocalRulesTest, missing_colon_zone_file_does_not_fall_back)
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

// DST 規則を省略した POSIX TZ を推測せず unsupported とすることの確認
TEST_F(clockLocalRulesTest, omitted_posix_dst_rules_are_unsupported)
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

// 秒単位の時差を含む固定規則の確認
TEST_F(clockLocalRulesTest, resolves_subminute_offset)
{
    // Arrange
    set_local_time_test_timezone("XXX-0:19:32");
    cplat_internal_clock_local_resolution value = {};

    // Act
    // [手順] - 秒単位の時差を指定して現地日時を解決する。
    int result = cplat_internal_clock_local_resolve(2024, 1, 2, 3, 4, 5, 0, 0, 0,
                                                     CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &value);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 規則の解決に成功する。
    EXPECT_EQ(1172, value.utc_offset_seconds); // [確認_正常系] - 19 分 32 秒の時差になる。
}

// UTC から重複時刻の先後を判定することの確認
TEST_F(clockLocalRulesTest, identifies_overlap_from_known_utc)
{
    // Arrange
    set_local_time_test_timezone("EST5EDT,M3.2.0/2,M11.1.0/2");
    cplat_internal_clock_local_resolution value = {};

    // Act
    // [手順] - 重複時刻の早い候補の UTC を指定する。
    int result = cplat_internal_clock_local_resolve(0, 0, 0, 0, 0, 0, 42, 1, 1793511000,
                                                     CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &value);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 現地時刻の解決に成功する。
    EXPECT_EQ(CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, value.ambiguous); // [確認_正常系] - 早い候補になる。
    EXPECT_EQ(-14400, value.utc_offset_seconds); // [確認_正常系] - 夏時間の時差になる。
}

// 年の下限をまたぐ UTC の解決の確認
TEST_F(clockLocalRulesTest, checks_local_year_after_applying_offset)
{
    // Arrange
    cplat_internal_clock_local_resolution value = {};
    set_local_time_test_timezone("QXZ-14");

    // Act
    // [手順] - 同じ UTC を現地年が異なる 2 つの規則で解決する。
    int first = cplat_internal_clock_local_resolve(0, 0, 0, 0, 0, 0, 0, 1, -50400,
                                                    CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &value);
    set_local_time_test_timezone("QXZ3");
    int second = cplat_internal_clock_local_resolve(0, 0, 0, 0, 0, 0, 0, 1, -50400,
                                                     CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &value);

    // Assert
    EXPECT_EQ(CPLAT_OK, first); // [確認_正常系] - 現地年が 1970 年なら成功する。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, second); // [確認_異常系] - 現地年が 1969 年なら拒否する。
}
#elif defined(PLATFORM_WINDOWS)
// Windows の現在の地域規則で UTC と現地日時を往復することの確認
TEST_F(clockLocalRulesTest, windows_round_trips_known_utc)
{
    // Arrange
    cplat_internal_clock_local_resolution local = {};
    cplat_internal_clock_local_resolution restored = {};
    const int64_t utc = INT64_C(1704196800);

    // Act
    // [手順] - UTC から現地日時を取得し、同じ先後を指定して UTC に戻す。
    int result = cplat_internal_clock_local_resolve(0, 0, 0, 0, 0, 0, 0, 1, utc,
                                                     CPLAT_LOCAL_TIME_AMBIGUOUS_EARLIER, &local);
    int reverse = cplat_internal_clock_local_resolve(local.year, local.month, local.day, local.hour, local.minute,
                                                      local.second, 0, 0, 0, local.ambiguous, &restored);

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 現地日時を解決できる。
    EXPECT_EQ(CPLAT_OK, reverse); // [確認_正常系] - UTC を解決できる。
    EXPECT_EQ(utc, restored.utc_seconds); // [確認_正常系] - 元の UTC に戻る。
}
#endif /* PLATFORM_ */
