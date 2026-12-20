#include <testfw.h>
#include "../promptTestLine.h"
#include <cplat/base/platform.h>
#include <mock_cplat.h>
#include <mock_stdio.h>
#include <cplat/base/result.h>
#include <cplat/prompt/pinned_prompt.h>
#include <cplat/prompt/prompt_platform.h>

#include "pinned_prompt.inject.h"

#include <string>
#include <tuple>

using testing::_;
using testing::DoAll;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;

#include "pinnedPromptTestSupport.h"

#if defined(PLATFORM_LINUX)

class pinnedPromptCompletionKeysTest : public testing::TestWithParam<std::tuple<const char *, const char *, int>>
{
};

// 固定プロンプトが補完キーと呼び出し条件を守ることの確認
TEST_P(pinnedPromptCompletionKeysTest, keys_and_trigger_conditions)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    platform.set_input_bytes(std::get<0>(GetParam()));
    auto *screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, screen); // [状態確認] - ハンドルを生成できること。
    test_pinned_prompt_set_tty(screen, 1);
    int calls = 0;
    PromptTestLine output(64U);
    cplat_pinned_prompt_completion_set(screen, pinned_completion, &calls);
    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)
    // Act
    int result = cplat_pinned_prompt_readline(screen, &output, "\033[32m\xE3\x81\x82> \033[0m");
    // [手順] - パラメーターの入力列を固定プロンプトで読み取る。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);                        // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ(std::get<1>(GetParam()), output.data); // [確認_正常系] - 入力結果が期待値と一致すること。
    EXPECT_EQ(std::get<2>(GetParam()), calls);          // [確認_正常系] - 補完の呼び出し回数が一致すること。
    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

INSTANTIATE_TEST_SUITE_P(completion, pinnedPromptCompletionKeysTest,
                         testing::Values(std::make_tuple("s\t\033[C\r", "src/file ", 3), std::make_tuple("s\r", "s", 1),
                                         std::make_tuple("s\033[D\033[C\t\r", "s", 1),
                                         std::make_tuple("s\x7F\r", "", 1),
                                         std::make_tuple("s\033[Hq\033[3~\r", "q", 2),
                                         std::make_tuple("\xE3\x81\x82\r", "\xE3\x81\x82", 1),
                                         std::make_tuple("\t\r", "", 0)));

#endif /* PLATFORM_LINUX */