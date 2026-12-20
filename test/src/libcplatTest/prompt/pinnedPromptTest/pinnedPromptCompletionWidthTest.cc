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

using testing::_;
using testing::Invoke;
using testing::NiceMock;

#include "pinnedPromptTestSupport.h"

#if defined(PLATFORM_LINUX)

class pinnedPromptCompletionWidthTest : public testing::TestWithParam<unsigned short>
{
};

// 固定プロンプトが候補を右端で切り、入力が右端に達した場合は候補を描かないことの確認
TEST_P(pinnedPromptCompletionWidthTest, clips_at_right_edge)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(static_cast<int>(GetParam()), 24);
    platform.set_input_bytes("s\r");
    auto *screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, screen); // [状態確認] - ハンドルを生成できること。
    test_pinned_prompt_set_tty(screen, 1);
    NiceMock<Mock_stdio> mock_stdio;
    int calls = 0;
    PromptTestLine output(16U);
    std::string written;
    cplat_pinned_prompt_completion_set(screen, pinned_completion, &calls);
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 描画バイト列を出力すること。
    // [Pre-Assert手順] - 出力を記録する。
    EXPECT_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _))
        .WillRepeatedly(Invoke(
            [&written](const char *, int, const char *, const void *data, size_t size, size_t count, FILE *)
            {
                written.append(static_cast<const char *>(data), size * count);
                written += '|';
                return count;
            }));
    // Act
    int result = cplat_pinned_prompt_readline(screen, &output, "\033[32m\xE3\x81\x82> \033[0m");
    // [手順] - 日本語のプロンプトでパラメーターの端末幅の入力を読む。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);    // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s", output.data); // [確認_正常系] - 表示した候補を Enter で含めないこと。
    // [確認_正常系] - 残り 1 桁の場合だけ候補の先頭 1 文字を描くこと。
    EXPECT_EQ(GetParam() == 7U, written.find("r|") != std::string::npos);
    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

INSTANTIATE_TEST_SUITE_P(completion, pinnedPromptCompletionWidthTest,
                         testing::Values(static_cast<unsigned short>(7U), static_cast<unsigned short>(6U)));

#endif /* PLATFORM_LINUX */