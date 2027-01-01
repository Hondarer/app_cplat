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

class promptEditEmojiWidthTest : public testing::TestWithParam<std::tuple<const char *, size_t>>
{
};

// 補助平面の絵文字を 2 桁、幅が狭い記号を 1 桁として扱うことの確認
TEST_P(promptEditEmojiWidthTest, counts_terminal_columns)
{
    // Arrange
    const char *text = std::get<0>(GetParam());

    // Pre-Assert
    // Act
    size_t actual = cplat_internal_prompt_edit_display_width(text); // [手順] - 表示幅を求める。

    // Assert
    EXPECT_EQ(std::get<1>(GetParam()), actual); // [確認_正常系] - 表示幅が期待値と一致すること。
}
INSTANTIATE_TEST_SUITE_P(
    symbols, promptEditEmojiWidthTest,
    testing::Values(std::make_tuple("\xF0\x9F\x98\x80", 2U), std::make_tuple("\xF0\x9F\x9A\x80", 2U),
                    std::make_tuple("\xF0\x9F\x8E\x89", 2U), std::make_tuple("\xF0\x9F\x80\x84", 2U),
                    std::make_tuple("\xF0\x9D\x84\x9E", 1U), std::make_tuple("\xF0\x9F\xBF\xBF", 1U)));
