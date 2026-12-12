#include <testfw.h>
#include <cplat/crt/utf8.h>

class utf8Test : public Test
{
};

// 2〜4 バイト文字の途中切り詰め、完結境界、不正な並び、空入力で適切な長さを返すことの確認
TEST_F(utf8Test, trimmed_length_handles_utf8_boundaries_and_invalid_sequences)
{
    // Arrange
    struct Utf8TrimCase
    {
        const char *name;
        const char *text;
        size_t len;
        size_t expected;
    };

    const Utf8TrimCase cases[] = {
        {"empty_zero_len", "", 0U, 0U},
        {"null_zero_len", nullptr, 0U, 0U},
        {"null_nonzero_len", nullptr, 3U, 0U},
        {"non_empty_zero_len", "abc", 0U, 0U},
        {"ascii_complete", "abc", 3U, 3U},
        {"two_byte_complete", "a\xC2\xA9", 3U, 3U},
        {"two_byte_cut_after_1", "a\xC2\xA9", 2U, 1U},
        {"three_byte_complete", "a\xE3\x81\x82", 4U, 4U},
        {"three_byte_cut_after_2", "a\xE3\x81\x82", 3U, 1U},
        {"three_byte_cut_after_1", "a\xE3\x81\x82", 2U, 1U},
        {"three_byte_at_start_cut_after_2", "\xE3\x81\x82", 2U, 0U},
        {"three_byte_at_start_cut_after_1", "\xE3\x81\x82", 1U, 0U},
        {"four_byte_complete", "a\xF0\x9F\x98\x80", 5U, 5U},
        {"four_byte_cut_after_3", "a\xF0\x9F\x98\x80", 4U, 1U},
        {"four_byte_cut_after_2", "a\xF0\x9F\x98\x80", 3U, 1U},
        {"four_byte_cut_after_1", "a\xF0\x9F\x98\x80", 2U, 1U},
        {"orphan_single_cont", "\x80", 1U, 1U},
        {"orphan_two_cont", "\x80\x80", 2U, 2U},
        {"orphan_five_cont", "\x80\x80\x80\x80\x80", 5U, 5U},
        {"ascii_then_orphan_cont", "a\x80\x80", 3U, 3U},
        {"two_byte_then_orphan_cont", "\xC2\xA9\x80", 3U, 3U},
        {"four_byte_then_orphan_cont", "\xF0\x9F\x98\x80\x80", 5U, 5U},
    }; // [状態] - 空入力、ASCII、2〜4 [byte] 文字の境界・途中切り詰め、孤立後続バイトのテスト ケース表を用意する。

    constexpr size_t case_count = sizeof(cases) / sizeof(cases[0]);
    size_t actual_lengths[case_count] = {};

    // Pre-Assert

    // Act
    for (size_t i = 0U; i < case_count; i++)
    {
        actual_lengths[i] = cplat_internal_utf8_trimmed_length(
            cases[i].text,
            cases[i]
                .len); // [手順] - 各テスト ケースの文字列と長さを指定して cplat_internal_utf8_trimmed_length() を呼び出す。
    }

    // Assert
    for (size_t i = 0U; i < case_count; i++)
    {
        SCOPED_TRACE(cases[i].name);
        // [確認_正常系 回数=22] - cplat_internal_utf8_trimmed_length() の戻り値が各ケースの期待長さと一致すること。
        EXPECT_EQ(cases[i].expected, actual_lengths[i]);
    }
}

// Table 3-7 の境界のコード ポイントと、正しい並びの組み合わせを受け入れることの確認
TEST_F(utf8Test, is_valid_accepts_well_formed_boundaries)
{
    // Arrange
    struct Utf8ValidCase
    {
        const char *name;
        const char *text;
        size_t len;
    };

    const Utf8ValidCase cases[] = {
        {"empty", "", 0U},
        {"nul_byte", "\x00", 1U},
        {"u007f", "\x7F", 1U},
        {"u0080", "\xC2\x80", 2U},
        {"u07ff", "\xDF\xBF", 2U},
        {"u0800", "\xE0\xA0\x80", 3U},
        {"ud7ff", "\xED\x9F\xBF", 3U},
        {"ue000", "\xEE\x80\x80", 3U},
        {"uffff", "\xEF\xBF\xBF", 3U},
        {"u10000", "\xF0\x90\x80\x80", 4U},
        {"u10ffff", "\xF4\x8F\xBF\xBF", 4U},
        {"u40000_lead_f1", "\xF1\x80\x80\x80", 4U},
        {"ufffff_lead_f3", "\xF3\xBF\xBF\xBF", 4U},
        {"mixed_1_to_4_bytes", "a\xC3\xA9\xE3\x81\x82\xF0\x9F\x98\x80", 10U},
        {"len_stops_at_char_boundary", "a\xE3\x81\x82", 1U},
    }; // [状態] - 空、NUL、Table 3-7 の各範囲の境界のコード ポイント、F1-F3 の先頭バイト、混在、文字の境界で止まる長さのテスト ケース表を用意する。

    constexpr size_t case_count = sizeof(cases) / sizeof(cases[0]);
    int actual_results[case_count] = {};

    // Pre-Assert

    // Act
    for (size_t i = 0U; i < case_count; i++)
    {
        // [手順] - 各テスト ケースの文字列と長さを指定して cplat_internal_utf8_is_valid() を呼び出す。
        actual_results[i] = cplat_internal_utf8_is_valid(cases[i].text, cases[i].len);
    }

    // Assert
    for (size_t i = 0U; i < case_count; i++)
    {
        SCOPED_TRACE(cases[i].name);
        // [確認_正常系 回数=15] - cplat_internal_utf8_is_valid() の戻り値が 1 であること。
        EXPECT_EQ(1, actual_results[i]);
    }
}

// 過長な表現、サロゲート、U+10FFFF を超える値、単独の後続バイト、途切れた並び、NULL を拒否することの確認
TEST_F(utf8Test, is_valid_rejects_ill_formed_sequences)
{
    // Arrange
    struct Utf8InvalidCase
    {
        const char *name;
        const char *text;
        size_t len;
    };

    const Utf8InvalidCase cases[] = {
        {"null_zero_len", nullptr, 0U},
        {"null_nonzero_len", nullptr, 2U},
        {"overlong_c0", "\xC0\x80", 2U},
        {"overlong_c1", "\xC1\xBF", 2U},
        {"overlong_e0_80", "\xE0\x80\x80", 3U},
        {"overlong_e0_9f", "\xE0\x9F\xBF", 3U},
        {"overlong_f0_80", "\xF0\x80\x80\x80", 4U},
        {"overlong_f0_8f", "\xF0\x8F\xBF\xBF", 4U},
        {"surrogate_ed_a0", "\xED\xA0\x80", 3U},
        {"surrogate_ed_bf", "\xED\xBF\xBF", 3U},
        {"above_max_f4_90", "\xF4\x90\x80\x80", 4U},
        {"above_max_f4_bf", "\xF4\xBF\xBF\xBF", 4U},
        {"above_max_f5", "\xF5\x80\x80\x80", 4U},
        {"above_max_ff", "\xFF", 1U},
        {"lone_cont_80", "\x80", 1U},
        {"lone_cont_bf", "a\xBF", 2U},
        {"cont_after_complete_char", "\xC3\xA9\x80", 3U},
        {"two_byte_truncated", "a\xC2", 2U},
        {"three_byte_truncated", "\xE3\x81", 2U},
        {"four_byte_truncated", "\xF0\x9F\x98", 3U},
        {"len_cuts_three_byte_char", "\xE3\x81\x82", 2U},
        {"second_byte_not_cont", "\xC2\x41", 2U},
        {"second_byte_above_cont", "\xC2\xC0", 2U},
        {"third_byte_not_cont", "\xE3\x81\x41", 3U},
        {"fourth_byte_not_cont", "\xF0\x9F\x98\xC0", 4U},
        {"invalid_after_valid_prefix", "abc\xC3", 4U},
    }; // [状態] - Table 3-7 から外れる並び、途切れた並び、NULL のテスト ケース表を用意する。

    constexpr size_t case_count = sizeof(cases) / sizeof(cases[0]);
    int actual_results[case_count] = {};

    // Pre-Assert

    // Act
    for (size_t i = 0U; i < case_count; i++)
    {
        // [手順] - 各テスト ケースの文字列と長さを指定して cplat_internal_utf8_is_valid() を呼び出す。
        actual_results[i] = cplat_internal_utf8_is_valid(cases[i].text, cases[i].len);
    }

    // Assert
    for (size_t i = 0U; i < case_count; i++)
    {
        SCOPED_TRACE(cases[i].name);
        // [確認_異常系 回数=26] - cplat_internal_utf8_is_valid() の戻り値が 0 であること。
        EXPECT_EQ(0, actual_results[i]);
    }
}
