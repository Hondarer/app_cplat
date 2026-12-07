#include <testfw.h>
#include <cplat/prompt/prompt.h>
#include <cplat/prompt/prompt_edit.h>
#include <mock_cplat.h>

#include <cstdlib>
#include <cstring>
#include <limits>
#include <tuple>
#include <vector>
#include <string>

struct promptUtf16Case
{
    std::vector<unsigned int> units;
    std::string expected;
    size_t high_surrogate;
};

// U+FFFF など XML に記載できない期待値を、パラメーターの説明へ出力しません。
static void PrintTo(const promptUtf16Case &value, std::ostream *stream)
{
    *stream << testing::PrintToString(value.units);
}

class promptEditUtf16Test : public testing::TestWithParam<promptUtf16Case>
{
};

// UTF-16 を文字単位で UTF-8 に変換し、不正なペアの後続も保持することの確認
TEST_P(promptEditUtf16Test, decodes_units_without_losing_following_input)
{
    // Arrange
    cplat_internal_prompt_utf16_input input = {};
    std::string actual;
    // Pre-Assert
    // Act
    for (unsigned int unit : GetParam().units)
    {
        cplat_internal_prompt_edit_utf16_feed(&input, unit); // [手順] - コード単位を入力する。
        while (true)
        {
            while (input.offset < input.length)
            {
                actual.push_back(static_cast<char>(input.bytes[input.offset++]));
            }
            if (input.has_pending_unit == 0U)
            {
                break;
            }
            unit = input.pending_unit;
            input.has_pending_unit = 0U;
            cplat_internal_prompt_edit_utf16_feed(&input, unit); // [手順] - 不正なペアの後続を再処理する。
        }
    }
    // Assert
    EXPECT_EQ(GetParam().expected, actual); // [確認_正常系] - UTF-8 のバイト列が期待値と一致すること。
    EXPECT_EQ(GetParam().high_surrogate,
              input.high_surrogate); // [確認_正常系] - 未完了の上位サロゲートだけを保留すること。
}

INSTANTIATE_TEST_SUITE_P(
    encoding, promptEditUtf16Test,
    testing::Values(promptUtf16Case{std::vector<unsigned int>{0U}, std::string(1U, '\0'), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0x7FU}, std::string("\x7F"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0x80U}, std::string("\xC2\x80"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0x7FFU}, std::string("\xDF\xBF"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0x800U}, std::string("\xE0\xA0\x80"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0x30C8U}, std::string("\xE3\x83\x88"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD7FFU}, std::string("\xED\x9F\xBF"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xE000U}, std::string("\xEE\x80\x80"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xFFFFU}, std::string("\xEF\xBF\xBF"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD800U, 0xDC00U}, std::string("\xF0\x90\x80\x80"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xDBFFU, 0xDFFFU}, std::string("\xF4\x8F\xBF\xBF"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD83DU, 0xDE00U}, std::string("\xF0\x9F\x98\x80"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xDC00U}, std::string("\xEF\xBF\xBD"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xDFFFU}, std::string("\xEF\xBF\xBD"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD800U, 0x41U},
                                    std::string("\xEF\xBF\xBD"
                                                "A"),
                                    0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD800U, 0xE000U},
                                    std::string("\xEF\xBF\xBD\xEE\x80\x80"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD800U, 0xDBFFU, 0xDFFFU},
                                    std::string("\xEF\xBF\xBD\xF4\x8F\xBF\xBF"), 0U},
                    promptUtf16Case{std::vector<unsigned int>{0xD800U}, std::string(), 0xD800U}));
