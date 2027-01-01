#include <testfw.h>
#include <cplat/crt/stdlib.h>

#include <array>
#include <cstdint>

// cplat_parse_int8_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, int8_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-128", -128LL, 127LL, -128LL},
        {"127", -128LL, 127LL, 127LL},
        {"-128", -128LL, -128LL, -128LL},
        {"127", 127LL, 127LL, 127LL},
    }};
    std::array<int8_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_int8_range() を呼び出す。
        actual_ret[i] = cplat_parse_int8_range(&values[i], cases[i].text, 10, static_cast<int8_t>(cases[i].min_value),
                                               static_cast<int8_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_int8_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<int8_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_int8_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, int8_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"128", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"128", -128LL, 127LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-129", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-129", -128LL, 127LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<int8_t, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<int8_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_int8_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_int8_range(&values[i], cases[i].text, cases[i].base, static_cast<int8_t>(cases[i].min_value),
                                   static_cast<int8_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_int8_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<int8_t>(42), values[i]);
    }
}

// cplat_parse_int8_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, int8_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_int8_range() を呼び出す。
    int actual_ret = cplat_parse_int8_range(nullptr, "3", 10, static_cast<int8_t>(-5LL), static_cast<int8_t>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_int8_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_int8_range の結果が cplat_parse_int8 と同じであることの確認
TEST(stdlibRangeParseTest, int8_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "-128",
        "127",
        "128",
        "-129",
        "3",
        "12abc",
        "",
    }};
    std::array<int8_t, 7> range_values;
    std::array<int8_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<int8_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<int8_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_int8_range() を呼び出す。
        range_ret[i] = cplat_parse_int8_range(&range_values[i], texts[i], 10, static_cast<int8_t>(-128LL),
                                              static_cast<int8_t>(127LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_int8() を呼び出す。
        plain_ret[i] = cplat_parse_int8(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<int8_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_int8_range() の戻り値が cplat_parse_int8() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_int16_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, int16_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-32768", -32768LL, 32767LL, -32768LL},
        {"32767", -32768LL, 32767LL, 32767LL},
        {"-32768", -32768LL, -32768LL, -32768LL},
        {"32767", 32767LL, 32767LL, 32767LL},
    }};
    std::array<int16_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_int16_range() を呼び出す。
        actual_ret[i] = cplat_parse_int16_range(&values[i], cases[i].text, 10, static_cast<int16_t>(cases[i].min_value),
                                                static_cast<int16_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_int16_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<int16_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_int16_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, int16_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"32768", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"32768", -32768LL, 32767LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-32769", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-32769", -32768LL, 32767LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<int16_t, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<int16_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_int16_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_int16_range(&values[i], cases[i].text, cases[i].base, static_cast<int16_t>(cases[i].min_value),
                                    static_cast<int16_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_int16_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<int16_t>(42), values[i]);
    }
}

// cplat_parse_int16_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, int16_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_int16_range() を呼び出す。
    int actual_ret = cplat_parse_int16_range(nullptr, "3", 10, static_cast<int16_t>(-5LL), static_cast<int16_t>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_int16_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_int16_range の結果が cplat_parse_int16 と同じであることの確認
TEST(stdlibRangeParseTest, int16_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "-32768",
        "32767",
        "32768",
        "-32769",
        "3",
        "12abc",
        "",
    }};
    std::array<int16_t, 7> range_values;
    std::array<int16_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<int16_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<int16_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_int16_range() を呼び出す。
        range_ret[i] = cplat_parse_int16_range(&range_values[i], texts[i], 10, static_cast<int16_t>(-32768LL),
                                               static_cast<int16_t>(32767LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_int16() を呼び出す。
        plain_ret[i] = cplat_parse_int16(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<int16_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_int16_range() の戻り値が cplat_parse_int16() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_int32_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, int32_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-2147483648", -2147483648LL, 2147483647LL, -2147483648LL},
        {"2147483647", -2147483648LL, 2147483647LL, 2147483647LL},
        {"-2147483648", -2147483648LL, -2147483648LL, -2147483648LL},
        {"2147483647", 2147483647LL, 2147483647LL, 2147483647LL},
    }};
    std::array<int32_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_int32_range() を呼び出す。
        actual_ret[i] = cplat_parse_int32_range(&values[i], cases[i].text, 10, static_cast<int32_t>(cases[i].min_value),
                                                static_cast<int32_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_int32_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<int32_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_int32_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, int32_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"2147483648", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"2147483648", -2147483648LL, 2147483647LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-2147483649", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-2147483649", -2147483648LL, 2147483647LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<int32_t, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<int32_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_int32_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_int32_range(&values[i], cases[i].text, cases[i].base, static_cast<int32_t>(cases[i].min_value),
                                    static_cast<int32_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_int32_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<int32_t>(42), values[i]);
    }
}

// cplat_parse_int32_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, int32_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_int32_range() を呼び出す。
    int actual_ret = cplat_parse_int32_range(nullptr, "3", 10, static_cast<int32_t>(-5LL), static_cast<int32_t>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_int32_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_int32_range の結果が cplat_parse_int32 と同じであることの確認
TEST(stdlibRangeParseTest, int32_range_with_full_range_matches_plain_parse)
{
    // Arrange
    const std::array<const char *, 7> texts = {{
        "-2147483648",
        "2147483647",
        "2147483648",
        "-2147483649",
        "3",
        "12abc",
        "",
    }}; // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    std::array<int32_t, 7> range_values;
    std::array<int32_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<int32_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<int32_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_int32_range() を呼び出す。
        range_ret[i] = cplat_parse_int32_range(&range_values[i], texts[i], 10, static_cast<int32_t>(-2147483648LL),
                                               static_cast<int32_t>(2147483647LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_int32() を呼び出す。
        plain_ret[i] = cplat_parse_int32(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<int32_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_int32_range() の戻り値が cplat_parse_int32() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_int64_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, int64_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-9223372036854775808", (-9223372036854775807LL - 1LL), 9223372036854775807LL, (-9223372036854775807LL - 1LL)},
        {"9223372036854775807", (-9223372036854775807LL - 1LL), 9223372036854775807LL, 9223372036854775807LL},
        {"-9223372036854775808", (-9223372036854775807LL - 1LL), (-9223372036854775807LL - 1LL),
         (-9223372036854775807LL - 1LL)},
        {"9223372036854775807", 9223372036854775807LL, 9223372036854775807LL, 9223372036854775807LL},
    }};
    std::array<int64_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_int64_range() を呼び出す。
        actual_ret[i] = cplat_parse_int64_range(&values[i], cases[i].text, 10, static_cast<int64_t>(cases[i].min_value),
                                                static_cast<int64_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_int64_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<int64_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_int64_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, int64_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"9223372036854775808", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"9223372036854775808", (-9223372036854775807LL - 1LL), 9223372036854775807LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-9223372036854775809", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-9223372036854775809", (-9223372036854775807LL - 1LL), 9223372036854775807LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<int64_t, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<int64_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_int64_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_int64_range(&values[i], cases[i].text, cases[i].base, static_cast<int64_t>(cases[i].min_value),
                                    static_cast<int64_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_int64_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<int64_t>(42), values[i]);
    }
}

// cplat_parse_int64_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, int64_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_int64_range() を呼び出す。
    int actual_ret = cplat_parse_int64_range(nullptr, "3", 10, static_cast<int64_t>(-5LL), static_cast<int64_t>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_int64_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_int64_range の結果が cplat_parse_int64 と同じであることの確認
TEST(stdlibRangeParseTest, int64_range_with_full_range_matches_plain_parse)
{
    // Arrange
    const std::array<const char *, 7> texts = {{
        "-9223372036854775808",
        "9223372036854775807",
        "9223372036854775808",
        "-9223372036854775809",
        "3",
        "12abc",
        "",
    }}; // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    std::array<int64_t, 7> range_values;
    std::array<int64_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<int64_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<int64_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_int64_range() を呼び出す。
        range_ret[i] = cplat_parse_int64_range(&range_values[i], texts[i], 10,
                                               static_cast<int64_t>((-9223372036854775807LL - 1LL)),
                                               static_cast<int64_t>(9223372036854775807LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_int64() を呼び出す。
        plain_ret[i] = cplat_parse_int64(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<int64_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_int64_range() の戻り値が cplat_parse_int64() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_uint8_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, uint8_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 255ULL, 0ULL},
        {"255", 0ULL, 255ULL, 255ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"255", 255ULL, 255ULL, 255ULL},
    }};
    std::array<uint8_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_uint8_range() を呼び出す。
        actual_ret[i] = cplat_parse_uint8_range(&values[i], cases[i].text, 10, static_cast<uint8_t>(cases[i].min_value),
                                                static_cast<uint8_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_uint8_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<uint8_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_uint8_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, uint8_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"256", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"256", 0ULL, 255ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 255ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 255ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<uint8_t, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<uint8_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_uint8_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_uint8_range(&values[i], cases[i].text, cases[i].base, static_cast<uint8_t>(cases[i].min_value),
                                    static_cast<uint8_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_uint8_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<uint8_t>(42), values[i]);
    }
}

// cplat_parse_uint8_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, uint8_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_uint8_range() を呼び出す。
    int actual_ret = cplat_parse_uint8_range(nullptr, "7", 10, static_cast<uint8_t>(5ULL), static_cast<uint8_t>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_uint8_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_uint8_range の結果が cplat_parse_uint8 と同じであることの確認
TEST(stdlibRangeParseTest, uint8_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "0",
        "255",
        "256",
        "-1",
        "7",
        "12abc",
        "",
    }};
    std::array<uint8_t, 7> range_values;
    std::array<uint8_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<uint8_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<uint8_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_uint8_range() を呼び出す。
        range_ret[i] = cplat_parse_uint8_range(&range_values[i], texts[i], 10, static_cast<uint8_t>(0ULL),
                                               static_cast<uint8_t>(255ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_uint8() を呼び出す。
        plain_ret[i] = cplat_parse_uint8(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<uint8_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_uint8_range() の戻り値が cplat_parse_uint8() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_uint16_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, uint16_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 65535ULL, 0ULL},
        {"65535", 0ULL, 65535ULL, 65535ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"65535", 65535ULL, 65535ULL, 65535ULL},
    }};
    std::array<uint16_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_uint16_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_uint16_range(&values[i], cases[i].text, 10, static_cast<uint16_t>(cases[i].min_value),
                                     static_cast<uint16_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_uint16_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<uint16_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_uint16_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, uint16_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"65536", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"65536", 0ULL, 65535ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 65535ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 65535ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<uint16_t, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<uint16_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_uint16_range() を呼び出す。
        actual_ret[i] = cplat_parse_uint16_range(&values[i], cases[i].text, cases[i].base,
                                                 static_cast<uint16_t>(cases[i].min_value),
                                                 static_cast<uint16_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_uint16_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<uint16_t>(42), values[i]);
    }
}

// cplat_parse_uint16_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, uint16_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_uint16_range() を呼び出す。
    int actual_ret =
        cplat_parse_uint16_range(nullptr, "7", 10, static_cast<uint16_t>(5ULL), static_cast<uint16_t>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_uint16_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_uint16_range の結果が cplat_parse_uint16 と同じであることの確認
TEST(stdlibRangeParseTest, uint16_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "0",
        "65535",
        "65536",
        "-1",
        "7",
        "12abc",
        "",
    }};
    std::array<uint16_t, 7> range_values;
    std::array<uint16_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<uint16_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<uint16_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_uint16_range() を呼び出す。
        range_ret[i] = cplat_parse_uint16_range(&range_values[i], texts[i], 10, static_cast<uint16_t>(0ULL),
                                                static_cast<uint16_t>(65535ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_uint16() を呼び出す。
        plain_ret[i] = cplat_parse_uint16(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<uint16_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_uint16_range() の戻り値が cplat_parse_uint16() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_uint32_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, uint32_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 4294967295ULL, 0ULL},
        {"4294967295", 0ULL, 4294967295ULL, 4294967295ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"4294967295", 4294967295ULL, 4294967295ULL, 4294967295ULL},
    }};
    std::array<uint32_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_uint32_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_uint32_range(&values[i], cases[i].text, 10, static_cast<uint32_t>(cases[i].min_value),
                                     static_cast<uint32_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_uint32_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<uint32_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_uint32_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, uint32_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"4294967296", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"4294967296", 0ULL, 4294967295ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 4294967295ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 4294967295ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<uint32_t, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<uint32_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_uint32_range() を呼び出す。
        actual_ret[i] = cplat_parse_uint32_range(&values[i], cases[i].text, cases[i].base,
                                                 static_cast<uint32_t>(cases[i].min_value),
                                                 static_cast<uint32_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_uint32_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<uint32_t>(42), values[i]);
    }
}

// cplat_parse_uint32_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, uint32_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_uint32_range() を呼び出す。
    int actual_ret =
        cplat_parse_uint32_range(nullptr, "7", 10, static_cast<uint32_t>(5ULL), static_cast<uint32_t>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_uint32_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_uint32_range の結果が cplat_parse_uint32 と同じであることの確認
TEST(stdlibRangeParseTest, uint32_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "0",
        "4294967295",
        "4294967296",
        "-1",
        "7",
        "12abc",
        "",
    }};
    std::array<uint32_t, 7> range_values;
    std::array<uint32_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<uint32_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<uint32_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_uint32_range() を呼び出す。
        range_ret[i] = cplat_parse_uint32_range(&range_values[i], texts[i], 10, static_cast<uint32_t>(0ULL),
                                                static_cast<uint32_t>(4294967295ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_uint32() を呼び出す。
        plain_ret[i] = cplat_parse_uint32(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<uint32_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_uint32_range() の戻り値が cplat_parse_uint32() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_uint64_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, uint64_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 18446744073709551615ULL, 0ULL},
        {"18446744073709551615", 0ULL, 18446744073709551615ULL, 18446744073709551615ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"18446744073709551615", 18446744073709551615ULL, 18446744073709551615ULL, 18446744073709551615ULL},
    }};
    std::array<uint64_t, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_uint64_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_uint64_range(&values[i], cases[i].text, 10, static_cast<uint64_t>(cases[i].min_value),
                                     static_cast<uint64_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_uint64_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<uint64_t>(cases[i].expected), values[i]);
    }
}

// cplat_parse_uint64_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, uint64_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"18446744073709551616", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"18446744073709551616", 0ULL, 18446744073709551615ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 18446744073709551615ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 18446744073709551615ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<uint64_t, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<uint64_t>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_uint64_range() を呼び出す。
        actual_ret[i] = cplat_parse_uint64_range(&values[i], cases[i].text, cases[i].base,
                                                 static_cast<uint64_t>(cases[i].min_value),
                                                 static_cast<uint64_t>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_uint64_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<uint64_t>(42), values[i]);
    }
}

// cplat_parse_uint64_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, uint64_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_uint64_range() を呼び出す。
    int actual_ret =
        cplat_parse_uint64_range(nullptr, "7", 10, static_cast<uint64_t>(5ULL), static_cast<uint64_t>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_uint64_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_uint64_range の結果が cplat_parse_uint64 と同じであることの確認
TEST(stdlibRangeParseTest, uint64_range_with_full_range_matches_plain_parse)
{
    // Arrange
    const std::array<const char *, 7> texts = {{
        "0",
        "18446744073709551615",
        "18446744073709551616",
        "-1",
        "7",
        "12abc",
        "",
    }}; // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    std::array<uint64_t, 7> range_values;
    std::array<uint64_t, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<uint64_t>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<uint64_t>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_uint64_range() を呼び出す。
        range_ret[i] = cplat_parse_uint64_range(&range_values[i], texts[i], 10, static_cast<uint64_t>(0ULL),
                                                static_cast<uint64_t>(18446744073709551615ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_uint64() を呼び出す。
        plain_ret[i] = cplat_parse_uint64(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<uint64_t>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_uint64_range() の戻り値が cplat_parse_uint64() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_char_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, char_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-128", -128LL, 127LL, -128LL},
        {"127", -128LL, 127LL, 127LL},
        {"-128", -128LL, -128LL, -128LL},
        {"127", 127LL, 127LL, 127LL},
    }};
    std::array<char, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_char_range() を呼び出す。
        actual_ret[i] = cplat_parse_char_range(&values[i], cases[i].text, 10, static_cast<char>(cases[i].min_value),
                                               static_cast<char>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_char_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<char>(cases[i].expected), values[i]);
    }
}

// cplat_parse_char_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, char_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"128", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"128", -128LL, 127LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-129", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-129", -128LL, 127LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<char, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<char>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_char_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_char_range(&values[i], cases[i].text, cases[i].base, static_cast<char>(cases[i].min_value),
                                   static_cast<char>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_char_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<char>(42), values[i]);
    }
}

// cplat_parse_char_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, char_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_char_range() を呼び出す。
    int actual_ret = cplat_parse_char_range(nullptr, "3", 10, static_cast<char>(-5LL), static_cast<char>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_char_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_char_range の結果が cplat_parse_char と同じであることの確認
TEST(stdlibRangeParseTest, char_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "-128",
        "127",
        "128",
        "-129",
        "3",
        "12abc",
        "",
    }};
    std::array<char, 7> range_values;
    std::array<char, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<char>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<char>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_char_range() を呼び出す。
        range_ret[i] =
            cplat_parse_char_range(&range_values[i], texts[i], 10, static_cast<char>(-128LL), static_cast<char>(127LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_char() を呼び出す。
        plain_ret[i] = cplat_parse_char(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<char>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_char_range() の戻り値が cplat_parse_char() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_schar_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, schar_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-128", -128LL, 127LL, -128LL},
        {"127", -128LL, 127LL, 127LL},
        {"-128", -128LL, -128LL, -128LL},
        {"127", 127LL, 127LL, 127LL},
    }};
    std::array<signed char, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_schar_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_schar_range(&values[i], cases[i].text, 10, static_cast<signed char>(cases[i].min_value),
                                    static_cast<signed char>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_schar_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<signed char>(cases[i].expected), values[i]);
    }
}

// cplat_parse_schar_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, schar_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"128", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"128", -128LL, 127LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-129", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-129", -128LL, 127LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<signed char, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<signed char>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_schar_range() を呼び出す。
        actual_ret[i] = cplat_parse_schar_range(&values[i], cases[i].text, cases[i].base,
                                                static_cast<signed char>(cases[i].min_value),
                                                static_cast<signed char>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_schar_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<signed char>(42), values[i]);
    }
}

// cplat_parse_schar_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, schar_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_schar_range() を呼び出す。
    int actual_ret =
        cplat_parse_schar_range(nullptr, "3", 10, static_cast<signed char>(-5LL), static_cast<signed char>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_schar_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_schar_range の結果が cplat_parse_schar と同じであることの確認
TEST(stdlibRangeParseTest, schar_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "-128",
        "127",
        "128",
        "-129",
        "3",
        "12abc",
        "",
    }};
    std::array<signed char, 7> range_values;
    std::array<signed char, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<signed char>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<signed char>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_schar_range() を呼び出す。
        range_ret[i] = cplat_parse_schar_range(&range_values[i], texts[i], 10, static_cast<signed char>(-128LL),
                                               static_cast<signed char>(127LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_schar() を呼び出す。
        plain_ret[i] = cplat_parse_schar(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<signed char>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_schar_range() の戻り値が cplat_parse_schar() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_uchar_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, uchar_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 255ULL, 0ULL},
        {"255", 0ULL, 255ULL, 255ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"255", 255ULL, 255ULL, 255ULL},
    }};
    std::array<unsigned char, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_uchar_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_uchar_range(&values[i], cases[i].text, 10, static_cast<unsigned char>(cases[i].min_value),
                                    static_cast<unsigned char>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_uchar_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<unsigned char>(cases[i].expected), values[i]);
    }
}

// cplat_parse_uchar_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, uchar_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"256", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"256", 0ULL, 255ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 255ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 255ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<unsigned char, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<unsigned char>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_uchar_range() を呼び出す。
        actual_ret[i] = cplat_parse_uchar_range(&values[i], cases[i].text, cases[i].base,
                                                static_cast<unsigned char>(cases[i].min_value),
                                                static_cast<unsigned char>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_uchar_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<unsigned char>(42), values[i]);
    }
}

// cplat_parse_uchar_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, uchar_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_uchar_range() を呼び出す。
    int actual_ret =
        cplat_parse_uchar_range(nullptr, "7", 10, static_cast<unsigned char>(5ULL), static_cast<unsigned char>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_uchar_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_uchar_range の結果が cplat_parse_uchar と同じであることの確認
TEST(stdlibRangeParseTest, uchar_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "0",
        "255",
        "256",
        "-1",
        "7",
        "12abc",
        "",
    }};
    std::array<unsigned char, 7> range_values;
    std::array<unsigned char, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<unsigned char>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<unsigned char>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_uchar_range() を呼び出す。
        range_ret[i] = cplat_parse_uchar_range(&range_values[i], texts[i], 10, static_cast<unsigned char>(0ULL),
                                               static_cast<unsigned char>(255ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_uchar() を呼び出す。
        plain_ret[i] = cplat_parse_uchar(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<unsigned char>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_uchar_range() の戻り値が cplat_parse_uchar() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_short_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, short_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-32768", -32768LL, 32767LL, -32768LL},
        {"32767", -32768LL, 32767LL, 32767LL},
        {"-32768", -32768LL, -32768LL, -32768LL},
        {"32767", 32767LL, 32767LL, 32767LL},
    }};
    std::array<short, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_short_range() を呼び出す。
        actual_ret[i] = cplat_parse_short_range(&values[i], cases[i].text, 10, static_cast<short>(cases[i].min_value),
                                                static_cast<short>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_short_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<short>(cases[i].expected), values[i]);
    }
}

// cplat_parse_short_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, short_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"32768", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"32768", -32768LL, 32767LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-32769", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-32769", -32768LL, 32767LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<short, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<short>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_short_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_short_range(&values[i], cases[i].text, cases[i].base, static_cast<short>(cases[i].min_value),
                                    static_cast<short>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_short_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<short>(42), values[i]);
    }
}

// cplat_parse_short_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, short_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_short_range() を呼び出す。
    int actual_ret = cplat_parse_short_range(nullptr, "3", 10, static_cast<short>(-5LL), static_cast<short>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_short_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_short_range の結果が cplat_parse_short と同じであることの確認
TEST(stdlibRangeParseTest, short_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "-32768",
        "32767",
        "32768",
        "-32769",
        "3",
        "12abc",
        "",
    }};
    std::array<short, 7> range_values;
    std::array<short, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<short>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<short>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_short_range() を呼び出す。
        range_ret[i] = cplat_parse_short_range(&range_values[i], texts[i], 10, static_cast<short>(-32768LL),
                                               static_cast<short>(32767LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_short() を呼び出す。
        plain_ret[i] = cplat_parse_short(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<short>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_short_range() の戻り値が cplat_parse_short() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_ushort_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, ushort_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 65535ULL, 0ULL},
        {"65535", 0ULL, 65535ULL, 65535ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"65535", 65535ULL, 65535ULL, 65535ULL},
    }};
    std::array<unsigned short, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_ushort_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_ushort_range(&values[i], cases[i].text, 10, static_cast<unsigned short>(cases[i].min_value),
                                     static_cast<unsigned short>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_ushort_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<unsigned short>(cases[i].expected), values[i]);
    }
}

// cplat_parse_ushort_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, ushort_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"65536", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"65536", 0ULL, 65535ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 65535ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 65535ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<unsigned short, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<unsigned short>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_ushort_range() を呼び出す。
        actual_ret[i] = cplat_parse_ushort_range(&values[i], cases[i].text, cases[i].base,
                                                 static_cast<unsigned short>(cases[i].min_value),
                                                 static_cast<unsigned short>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_ushort_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<unsigned short>(42), values[i]);
    }
}

// cplat_parse_ushort_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, ushort_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_ushort_range() を呼び出す。
    int actual_ret = cplat_parse_ushort_range(nullptr, "7", 10, static_cast<unsigned short>(5ULL),
                                              static_cast<unsigned short>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_ushort_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_ushort_range の結果が cplat_parse_ushort と同じであることの確認
TEST(stdlibRangeParseTest, ushort_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "0",
        "65535",
        "65536",
        "-1",
        "7",
        "12abc",
        "",
    }};
    std::array<unsigned short, 7> range_values;
    std::array<unsigned short, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<unsigned short>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<unsigned short>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_ushort_range() を呼び出す。
        range_ret[i] = cplat_parse_ushort_range(&range_values[i], texts[i], 10, static_cast<unsigned short>(0ULL),
                                                static_cast<unsigned short>(65535ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_ushort() を呼び出す。
        plain_ret[i] = cplat_parse_ushort(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<unsigned short>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_ushort_range() の戻り値が cplat_parse_ushort() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_int_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, int_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-2147483648", -2147483648LL, 2147483647LL, -2147483648LL},
        {"2147483647", -2147483648LL, 2147483647LL, 2147483647LL},
        {"-2147483648", -2147483648LL, -2147483648LL, -2147483648LL},
        {"2147483647", 2147483647LL, 2147483647LL, 2147483647LL},
    }};
    std::array<int, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_int_range() を呼び出す。
        actual_ret[i] = cplat_parse_int_range(&values[i], cases[i].text, 10, static_cast<int>(cases[i].min_value),
                                              static_cast<int>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_int_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<int>(cases[i].expected), values[i]);
    }
}

// cplat_parse_int_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, int_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"2147483648", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"2147483648", -2147483648LL, 2147483647LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-2147483649", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-2147483649", -2147483648LL, 2147483647LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<int, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<int>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_int_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_int_range(&values[i], cases[i].text, cases[i].base, static_cast<int>(cases[i].min_value),
                                  static_cast<int>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_int_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<int>(42), values[i]);
    }
}

// cplat_parse_int_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, int_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_int_range() を呼び出す。
    int actual_ret = cplat_parse_int_range(nullptr, "3", 10, static_cast<int>(-5LL), static_cast<int>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_int_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_int_range の結果が cplat_parse_int と同じであることの確認
TEST(stdlibRangeParseTest, int_range_with_full_range_matches_plain_parse)
{
    // Arrange
    const std::array<const char *, 7> texts = {{
        "-2147483648",
        "2147483647",
        "2147483648",
        "-2147483649",
        "3",
        "12abc",
        "",
    }}; // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    std::array<int, 7> range_values;
    std::array<int, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<int>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<int>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_int_range() を呼び出す。
        range_ret[i] = cplat_parse_int_range(&range_values[i], texts[i], 10, static_cast<int>(-2147483648LL),
                                             static_cast<int>(2147483647LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_int() を呼び出す。
        plain_ret[i] = cplat_parse_int(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<int>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_int_range() の戻り値が cplat_parse_int() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_uint_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, uint_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 4294967295ULL, 0ULL},
        {"4294967295", 0ULL, 4294967295ULL, 4294967295ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"4294967295", 4294967295ULL, 4294967295ULL, 4294967295ULL},
    }};
    std::array<unsigned int, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_uint_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_uint_range(&values[i], cases[i].text, 10, static_cast<unsigned int>(cases[i].min_value),
                                   static_cast<unsigned int>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_uint_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<unsigned int>(cases[i].expected), values[i]);
    }
}

// cplat_parse_uint_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, uint_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"4294967296", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"4294967296", 0ULL, 4294967295ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 4294967295ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 4294967295ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<unsigned int, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<unsigned int>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_uint_range() を呼び出す。
        actual_ret[i] = cplat_parse_uint_range(&values[i], cases[i].text, cases[i].base,
                                               static_cast<unsigned int>(cases[i].min_value),
                                               static_cast<unsigned int>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_uint_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<unsigned int>(42), values[i]);
    }
}

// cplat_parse_uint_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, uint_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_uint_range() を呼び出す。
    int actual_ret =
        cplat_parse_uint_range(nullptr, "7", 10, static_cast<unsigned int>(5ULL), static_cast<unsigned int>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_uint_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_uint_range の結果が cplat_parse_uint と同じであることの確認
TEST(stdlibRangeParseTest, uint_range_with_full_range_matches_plain_parse)
{
    // Arrange
    // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    const std::array<const char *, 7> texts = {{
        "0",
        "4294967295",
        "4294967296",
        "-1",
        "7",
        "12abc",
        "",
    }};
    std::array<unsigned int, 7> range_values;
    std::array<unsigned int, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<unsigned int>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<unsigned int>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_uint_range() を呼び出す。
        range_ret[i] = cplat_parse_uint_range(&range_values[i], texts[i], 10, static_cast<unsigned int>(0ULL),
                                              static_cast<unsigned int>(4294967295ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_uint() を呼び出す。
        plain_ret[i] = cplat_parse_uint(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<unsigned int>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_uint_range() の戻り値が cplat_parse_uint() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_longlong_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, longlong_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"-5", -5LL, 10LL, -5LL},
        {"10", -5LL, 10LL, 10LL},
        {"3", -5LL, 10LL, 3LL},
        {"3", 3LL, 3LL, 3LL},
        {"-9223372036854775808", (-9223372036854775807LL - 1LL), 9223372036854775807LL, (-9223372036854775807LL - 1LL)},
        {"9223372036854775807", (-9223372036854775807LL - 1LL), 9223372036854775807LL, 9223372036854775807LL},
        {"-9223372036854775808", (-9223372036854775807LL - 1LL), (-9223372036854775807LL - 1LL),
         (-9223372036854775807LL - 1LL)},
        {"9223372036854775807", 9223372036854775807LL, 9223372036854775807LL, 9223372036854775807LL},
    }};
    std::array<long long, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_longlong_range() を呼び出す。
        actual_ret[i] =
            cplat_parse_longlong_range(&values[i], cases[i].text, 10, static_cast<long long>(cases[i].min_value),
                                       static_cast<long long>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_longlong_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<long long>(cases[i].expected), values[i]);
    }
}

// cplat_parse_longlong_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, longlong_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        int64_t min_value;
        int64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 14> cases = {{
        {"-6", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"9223372036854775808", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"9223372036854775808", (-9223372036854775807LL - 1LL), 9223372036854775807LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-9223372036854775809", -5LL, 10LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-9223372036854775809", (-9223372036854775807LL - 1LL), 9223372036854775807LL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", -5LL, 10LL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"3", 10LL, -5LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", 4LL, 3LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, -5LL, 10LL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"3", -5LL, 10LL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<long long, 14> values;
    std::array<int, 14> actual_ret = {};

    values.fill(static_cast<long long>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_longlong_range() を呼び出す。
        actual_ret[i] = cplat_parse_longlong_range(&values[i], cases[i].text, cases[i].base,
                                                   static_cast<long long>(cases[i].min_value),
                                                   static_cast<long long>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=14] - cplat_parse_longlong_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=14] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<long long>(42), values[i]);
    }
}

// cplat_parse_longlong_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, longlong_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_longlong_range() を呼び出す。
    int actual_ret =
        cplat_parse_longlong_range(nullptr, "3", 10, static_cast<long long>(-5LL), static_cast<long long>(10LL));

    // Assert
    // [確認_異常系] - cplat_parse_longlong_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_longlong_range の結果が cplat_parse_longlong と同じであることの確認
TEST(stdlibRangeParseTest, longlong_range_with_full_range_matches_plain_parse)
{
    // Arrange
    const std::array<const char *, 7> texts = {{
        "-9223372036854775808",
        "9223372036854775807",
        "9223372036854775808",
        "-9223372036854775809",
        "3",
        "12abc",
        "",
    }}; // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    std::array<long long, 7> range_values;
    std::array<long long, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<long long>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<long long>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_longlong_range() を呼び出す。
        range_ret[i] = cplat_parse_longlong_range(&range_values[i], texts[i], 10,
                                                  static_cast<long long>((-9223372036854775807LL - 1LL)),
                                                  static_cast<long long>(9223372036854775807LL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_longlong() を呼び出す。
        plain_ret[i] = cplat_parse_longlong(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<long long>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_longlong_range() の戻り値が cplat_parse_longlong() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}

// cplat_parse_ulonglong_range が下限、上限、その間の値を受け付けることの確認
TEST(stdlibRangeParseTest, ulonglong_range_accepts_values_within_range)
{
    // Arrange
    struct valid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        uint64_t expected;
    };

    // [状態] - 下限と等しい値、上限と等しい値、その間の値、下限と上限が等しい範囲、型の最小値と最大値の範囲を用意する。
    const std::array<valid_case, 8> cases = {{
        {"5", 5ULL, 10ULL, 5ULL},
        {"10", 5ULL, 10ULL, 10ULL},
        {"7", 5ULL, 10ULL, 7ULL},
        {"7", 7ULL, 7ULL, 7ULL},
        {"0", 0ULL, 18446744073709551615ULL, 0ULL},
        {"18446744073709551615", 0ULL, 18446744073709551615ULL, 18446744073709551615ULL},
        {"0", 0ULL, 0ULL, 0ULL},
        {"18446744073709551615", 18446744073709551615ULL, 18446744073709551615ULL, 18446744073709551615ULL},
    }};
    std::array<unsigned long long, 8> values = {};
    std::array<int, 8> actual_ret = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数 10、下限、上限を指定して cplat_parse_ulonglong_range() を呼び出す。
        actual_ret[i] = cplat_parse_ulonglong_range(&values[i], cases[i].text, 10,
                                                    static_cast<unsigned long long>(cases[i].min_value),
                                                    static_cast<unsigned long long>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=8] - cplat_parse_ulonglong_range() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);

        // [確認_正常系 回数=8] - values[i] が各入力の期待値と一致すること。
        EXPECT_EQ(static_cast<unsigned long long>(cases[i].expected), values[i]);
    }
}

// cplat_parse_ulonglong_range が範囲外の値、不正な文字列、不正な引数を拒否し、出力先を変更しないことの確認
TEST(stdlibRangeParseTest, ulonglong_range_rejects_invalid_values_and_preserves_output)
{
    // Arrange
    struct invalid_case
    {
        const char *text;
        uint64_t min_value;
        uint64_t max_value;
        int base;
        int expected;
    };

    // [状態] - 下限より 1 小さい値、上限より 1 大きい値、型の範囲を超える値、符号 - で始まる値、不正な文字列、下限が上限より大きい範囲、nullptr の文字列、範囲外の基数を用意する。
    const std::array<invalid_case, 16> cases = {{
        {"4", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"11", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"18446744073709551616", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"18446744073709551616", 0ULL, 18446744073709551615ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 5ULL, 10ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-1", 0ULL, 18446744073709551615ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"-0", 0ULL, 18446744073709551615ULL, 10, CPLAT_ERR_OUT_OF_RANGE},
        {"", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"12abc", 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_INTEGER},
        {"7", 10ULL, 5ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 8ULL, 7ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {nullptr, 5ULL, 10ULL, 10, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 1, CPLAT_ERR_INVALID_ARGUMENT},
        {"7", 5ULL, 10ULL, 37, CPLAT_ERR_INVALID_ARGUMENT},
    }};
    std::array<unsigned long long, 16> values;
    std::array<int, 16> actual_ret = {};

    values.fill(static_cast<unsigned long long>(42)); // [状態] - 出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        // [手順] - 各入力、基数、下限、上限を指定して cplat_parse_ulonglong_range() を呼び出す。
        actual_ret[i] = cplat_parse_ulonglong_range(&values[i], cases[i].text, cases[i].base,
                                                    static_cast<unsigned long long>(cases[i].min_value),
                                                    static_cast<unsigned long long>(cases[i].max_value));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_異常系 回数=16] - cplat_parse_ulonglong_range() の戻り値が各入力の期待値と一致すること。
        EXPECT_EQ(cases[i].expected, actual_ret[i]);

        // [確認_異常系 回数=16] - values[i] が 42 であること。(失敗時に出力先を変更しないことの確認)
        EXPECT_EQ(static_cast<unsigned long long>(42), values[i]);
    }
}

// cplat_parse_ulonglong_range が NULL の出力先を拒否することの確認
TEST(stdlibRangeParseTest, ulonglong_range_null_output)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 出力先に nullptr を指定して cplat_parse_ulonglong_range() を呼び出す。
    int actual_ret = cplat_parse_ulonglong_range(nullptr, "7", 10, static_cast<unsigned long long>(5ULL),
                                                 static_cast<unsigned long long>(10ULL));

    // Assert
    // [確認_異常系] - cplat_parse_ulonglong_range() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 型の最小値と最大値を範囲とする cplat_parse_ulonglong_range の結果が cplat_parse_ulonglong と同じであることの確認
TEST(stdlibRangeParseTest, ulonglong_range_with_full_range_matches_plain_parse)
{
    // Arrange
    const std::array<const char *, 7> texts = {{
        "0",
        "18446744073709551615",
        "18446744073709551616",
        "-1",
        "7",
        "12abc",
        "",
    }}; // [状態] - 型の最小値、最大値、型の範囲を超える値、範囲の中の値、不正な文字列、空文字列を用意する。
    std::array<unsigned long long, 7> range_values;
    std::array<unsigned long long, 7> plain_values;
    std::array<int, 7> range_ret = {};
    std::array<int, 7> plain_ret = {};

    range_values.fill(static_cast<unsigned long long>(42)); // [状態] - 範囲付きの関数の出力先を 42 で初期化する。
    plain_values.fill(static_cast<unsigned long long>(42)); // [状態] - 範囲のない関数の出力先を 42 で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < texts.size(); i++)
    {
        // [手順] - 各入力、基数 10、型の最小値、型の最大値を指定して cplat_parse_ulonglong_range() を呼び出す。
        range_ret[i] =
            cplat_parse_ulonglong_range(&range_values[i], texts[i], 10, static_cast<unsigned long long>(0ULL),
                                        static_cast<unsigned long long>(18446744073709551615ULL));

        // [手順] - 同じ入力と基数 10 を指定して cplat_parse_ulonglong() を呼び出す。
        plain_ret[i] = cplat_parse_ulonglong(&plain_values[i], texts[i], 10);
        if (plain_ret[i] != CPLAT_OK)
        {
            // 範囲のない関数は、失敗時の出力先の内容を定めない型がある。戻り値だけを比べるため、比較用の値へ戻す。
            plain_values[i] = static_cast<unsigned long long>(42);
        }
    }

    // Assert
    for (size_t i = 0; i < texts.size(); i++)
    {
        SCOPED_TRACE(i);

        // [確認_正常系 回数=7] - cplat_parse_ulonglong_range() の戻り値が cplat_parse_ulonglong() の戻り値と一致すること。
        EXPECT_EQ(plain_ret[i], range_ret[i]);

        // [確認_正常系 回数=7] - range_values[i] が plain_values[i] と一致すること。(成功時の値が同じで、失敗時は 42 のままであることの確認)
        EXPECT_EQ(plain_values[i], range_values[i]);
    }
}
