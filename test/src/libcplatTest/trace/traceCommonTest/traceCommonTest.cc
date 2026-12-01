#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/trace/trace_common.h>

using namespace testing;

// 有効な明示タイムスタンプを変更せず採用することの確認
TEST(traceCommonTest, resolves_valid_explicit_timestamp)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time timestamp = {123, 456};
    cplat_utc_time resolved = {0, 0};
    int fallback_used = -1;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_utc_time_now() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_trace_resolve_timestamp(
        &timestamp, &resolved,
        &fallback_used); // [手順] - 有効な明示タイムスタンプを指定して cplat_internal_trace_resolve_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_internal_trace_resolve_timestamp() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(timestamp.tv_sec,
              resolved.tv_sec); // [確認_正常系] - resolved.tv_sec が timestamp.tv_sec と一致すること。
    EXPECT_EQ(timestamp.tv_nsec,
              resolved.tv_nsec); // [確認_正常系] - resolved.tv_nsec が timestamp.tv_nsec と一致すること。
    EXPECT_EQ(0, fallback_used); // [確認_正常系] - fallback_used が 0 であること。
}

// NULL タイムスタンプでは現在時刻を採用し代替扱いにしないことの確認
TEST(traceCommonTest, resolves_current_time_for_null_timestamp)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time resolved = {0, 0};
    int fallback_used = -1;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(&resolved))
        .WillOnce(
            [](cplat_utc_time *timestamp)
            {
                timestamp->tv_sec = 789;
                timestamp->tv_nsec = 123;
                return CPLAT_OK;
            }); // [Pre-Assert確認_正常系] - cplat_utc_time_now() が &resolved を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_utc_time_now() から、現在時刻として 789 秒 123 ナノ秒を設定して戻る。

    // Act
    int actual_ret = cplat_internal_trace_resolve_timestamp(
        nullptr, &resolved,
        &fallback_used); // [手順] - timestamp に nullptr を指定して cplat_internal_trace_resolve_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_internal_trace_resolve_timestamp() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(789, resolved.tv_sec);  // [確認_正常系] - resolved.tv_sec が 789 であること。
    EXPECT_EQ(123, resolved.tv_nsec); // [確認_正常系] - resolved.tv_nsec が 123 であること。
    EXPECT_EQ(
        0,
        fallback_used); // [確認_正常系] - fallback_used が 0 であること。(nullptr 指定は代替と見なさないことの確認)
}

// 無効な明示タイムスタンプでは現在時刻へ代替することの確認
TEST(traceCommonTest, falls_back_from_invalid_explicit_timestamp)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time timestamp = {123, 1000000000};
    cplat_utc_time resolved = {0, 0};
    int fallback_used = 0;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(&resolved))
        .WillOnce(
            [](cplat_utc_time *current)
            {
                current->tv_sec = 456;
                current->tv_nsec = 789;
                return CPLAT_OK;
            }); // [Pre-Assert確認_正常系] - cplat_utc_time_now() が &resolved を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_utc_time_now() から、現在時刻として 456 秒 789 ナノ秒を設定して戻る。

    // Act
    int actual_ret = cplat_internal_trace_resolve_timestamp(
        &timestamp, &resolved,
        &fallback_used); // [手順] - 無効な明示タイムスタンプを指定して cplat_internal_trace_resolve_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_internal_trace_resolve_timestamp() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(456, resolved.tv_sec);  // [確認_正常系] - resolved.tv_sec が 456 であること。
    EXPECT_EQ(789, resolved.tv_nsec); // [確認_正常系] - resolved.tv_nsec が 789 であること。
    EXPECT_EQ(1, fallback_used);      // [確認_正常系] - fallback_used が 1 であること。
}

// 取得した現在時刻も無効な場合に失敗することの確認
TEST(traceCommonTest, rejects_invalid_current_time)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time resolved = {0, 0};
    int fallback_used = -1;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(&resolved))
        .WillOnce(
            [](cplat_utc_time *timestamp)
            {
                timestamp->tv_sec = 0;
                timestamp->tv_nsec = -1;
                return CPLAT_OK;
            }); // [Pre-Assert確認_異常系] - cplat_utc_time_now() が &resolved を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_utc_time_now() から、無効なナノ秒値 -1 を設定して戻る。

    // Act
    int actual_ret = cplat_internal_trace_resolve_timestamp(
        nullptr, &resolved,
        &fallback_used); // [手順] - 取得時刻が無効になる条件で cplat_internal_trace_resolve_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - cplat_internal_trace_resolve_timestamp() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(
        0,
        fallback_used); // [確認_異常系] - fallback_used が 0 であること。(nullptr 指定は代替と見なさないことの確認)
}

// resolved が NULL の場合に出力へ触れず失敗することの確認
TEST(traceCommonTest, rejects_null_resolved)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time timestamp = {123, 456};
    int fallback_used = 77;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_utc_time_now() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_trace_resolve_timestamp(
        &timestamp, nullptr,
        &fallback_used); // [手順] - resolved に nullptr を指定して cplat_internal_trace_resolve_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - cplat_internal_trace_resolve_timestamp() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        77, fallback_used); // [確認_異常系] - fallback_used が 77 であること。(fallback_used が変更されないことの確認)
}

// fallback_used が NULL でも現在時刻へ代替できることの確認
TEST(traceCommonTest, allows_null_fallback_used)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time timestamp = {123, -1};
    cplat_utc_time resolved = {0, 0};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(&resolved))
        .WillOnce(
            [](cplat_utc_time *current)
            {
                current->tv_sec = 456;
                current->tv_nsec = 789;
                return CPLAT_OK;
            }); // [Pre-Assert確認_正常系] - cplat_utc_time_now() が &resolved を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_utc_time_now() から、有効な現在時刻を設定して戻る。

    // Act
    int actual_ret = cplat_internal_trace_resolve_timestamp(
        &timestamp, &resolved,
        nullptr); // [手順] - fallback_used に nullptr を指定して cplat_internal_trace_resolve_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_internal_trace_resolve_timestamp() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(456, resolved.tv_sec);  // [確認_正常系] - resolved.tv_sec が 456 であること。
    EXPECT_EQ(789, resolved.tv_nsec); // [確認_正常系] - resolved.tv_nsec が 789 であること。
}

// 有効なタイムスタンプを書式化して結果を返すことの確認
TEST(traceCommonTest, formats_valid_timestamp)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char buf[32] = "";
    cplat_utc_time timestamp = {123, 456};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_time_from_utc(&timestamp, _))
        .WillOnce(DoAll(
            SetArgPointee<1>(cplat_local_time{}),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - &timestamp を指定した cplat_local_time_from_utc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_time_from_utc() から、出力引数にローカル時刻を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, 3, buf, sizeof(buf)))
        .WillOnce(
            [](cplat_local_time *, int, char *output, size_t output_size)
            {
                (void)cplat_strcpy(output, output_size, "formatted");
                return CPLAT_OK;
            }); // [Pre-Assert確認_正常系] - cplat_local_time_format_rfc3339() が 3 桁、buf、sizeof(buf) を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_time_format_rfc3339() から、"formatted" を格納して CPLAT_OK を返す。

    // Act
    int actual_ret = cplat_internal_trace_format_local_timestamp(
        buf, sizeof(buf),
        &timestamp); // [手順] - 有効なタイムスタンプを指定して cplat_internal_trace_format_local_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - cplat_internal_trace_format_local_timestamp() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("formatted", buf); // [確認_正常系] - buf が "formatted" であること。
}

// 無効なタイムスタンプを書式化せず拒否することの確認
TEST(traceCommonTest, rejects_invalid_timestamp_for_formatting)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char buf[32] = "before";
    cplat_utc_time timestamp = {123, 1000000000};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_local_time_format_rfc3339() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_trace_format_local_timestamp(
        buf, sizeof(buf),
        &timestamp); // [手順] - 無効なタイムスタンプを指定して cplat_internal_trace_format_local_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - cplat_internal_trace_format_local_timestamp() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// NULL タイムスタンプを書式化せず拒否することの確認
TEST(traceCommonTest, rejects_null_timestamp_for_formatting)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char buf[32] = "before";

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_local_time_format_rfc3339() が呼び出されないこと。

    // Act
    int actual_ret = cplat_internal_trace_format_local_timestamp(
        buf, sizeof(buf),
        nullptr); // [手順] - timestamp に nullptr を指定して cplat_internal_trace_format_local_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - cplat_internal_trace_format_local_timestamp() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// buf が NULL の場合に書式化関数の結果を伝搬することの確認
TEST(traceCommonTest, propagates_error_for_null_buffer)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time timestamp = {123, 456};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, 3, nullptr, 32))
        .WillOnce(Return(
            CPLAT_ERR_INVALID_ARGUMENT)); // [Pre-Assert確認_異常系] - cplat_local_time_format_rfc3339() が nullptr、32 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_time_format_rfc3339() から CPLAT_ERR_INVALID_ARGUMENT を返す。

    // Act
    int actual_ret = cplat_internal_trace_format_local_timestamp(
        nullptr, 32,
        &timestamp); // [手順] - buf に nullptr を指定して cplat_internal_trace_format_local_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - cplat_internal_trace_format_local_timestamp() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// buf_size が 0 の場合に書式化関数の結果を伝搬することの確認
TEST(traceCommonTest, propagates_error_for_zero_buffer_size)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char buf[1] = "";
    cplat_utc_time timestamp = {123, 456};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_time_format_rfc3339(_, 3, buf, 0))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_local_time_format_rfc3339() が 3 桁、buf、サイズ 0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_time_format_rfc3339() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int actual_ret = cplat_internal_trace_format_local_timestamp(
        buf, 0,
        &timestamp); // [手順] - buf_size に 0 を指定して cplat_internal_trace_format_local_timestamp() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - cplat_internal_trace_format_local_timestamp() の戻り値が CPLAT_ERR_UNKNOWN であること。
}

// 全トレース レベルと範囲外の値が対応する文字へ変換されることの確認
TEST(traceCommonTest, maps_all_trace_levels)
{
    // Arrange
    // 列挙範囲外の不正値を意図的に渡す (定数キャストは -Wconversion になるため変数経由)
    int negative_level_value = -1;
    int too_large_level_value = 999;
    const cplat_trace_level negative_level =
        (cplat_trace_level)negative_level_value; // [状態] - 範囲外の負値 -1 とする。
    const cplat_trace_level too_large_level =
        (cplat_trace_level)too_large_level_value; // [状態] - 範囲外の大きな値 999 とする。
    const cplat_trace_level levels[] = {
        CPLAT_TRACE_LEVEL_NONE, CPLAT_TRACE_LEVEL_CRITICAL, CPLAT_TRACE_LEVEL_ERROR, CPLAT_TRACE_LEVEL_WARNING,
        CPLAT_TRACE_LEVEL_INFO, CPLAT_TRACE_LEVEL_VERBOSE,  CPLAT_TRACE_LEVEL_DEBUG, negative_level,
        too_large_level};
    const char expected[] = {'D', 'C', 'E', 'W', 'I', 'V', 'D', 'D', 'D'};
    char actual[sizeof(levels) / sizeof(levels[0])] = {0};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < sizeof(levels) / sizeof(levels[0]); ++i)
    {
        actual[i] = cplat_internal_trace_level_char(
            levels[i]); // [手順] - 各トレース レベルを指定して cplat_internal_trace_level_char() を呼び出す。
    }

    // Assert
    EXPECT_EQ(
        0,
        memcmp(
            expected, actual,
            sizeof(
                expected))); // [確認_正常系] - memcmp() の戻り値が 0 であること。(全トレース レベルと範囲外の値が期待する文字へ変換されたことの確認)
}

// 時計失敗を正常なトレース時刻として使用しないことの確認
TEST(traceCommonTest, clock_failure_preserves_timestamp)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_utc_time resolved = {123, 456};

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(&resolved))
        .WillOnce(Return(
            CPLAT_ERR_UNSUPPORTED)); // [Pre-Assert確認_異常系] - &resolved を指定した cplat_utc_time_now() が 1 回呼び出されること。
                                     // [Pre-Assert手順] - cplat_utc_time_now() から CPLAT_ERR_UNSUPPORTED を返す。

    // Act
    int result = cplat_internal_trace_resolve_timestamp(nullptr, &resolved,
                                                        nullptr); // [手順] - 明示時刻を省略し時計取得を失敗させる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, result); // [確認_異常系] - 時刻解決失敗を返すこと。
    EXPECT_EQ(123, resolved.tv_sec);          // [確認_異常系] - 取得失敗前の時刻を保持すること。
    EXPECT_EQ(
        456,
        resolved
            .tv_nsec); // [確認_異常系] - resolved.tv_nsec が 456 であること。(取得失敗前のナノ秒を保持することの確認)
}
