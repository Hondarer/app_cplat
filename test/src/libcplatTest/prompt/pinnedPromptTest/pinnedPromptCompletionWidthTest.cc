#include <testfw.h>
#include "../promptTestLine.h"
#include <cplat/base/platform.h>
#if defined(PLATFORM_LINUX)
    #include <mock_ioctl.h>
    #include <mock_poll.h>
    #include <mock_signal.h>
    #include <mock_termios.h>
    #include <mock_unistd.h>
    #include <errno.h>
    #include <fcntl.h>
    #include <poll.h>
    #include <sys/ioctl.h>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
#endif
#include <mock_cplat.h>
#include <mock_stdio.h>
#include <cplat/base/result.h>
#include <cplat/prompt/pinned_prompt.h>

#include "pinned_prompt.inject.h"
#include "prompt_platform.h"

#include <chrono>
#include <memory>
#include <string>
#include <thread>
#include <tuple>

using testing::_;
using testing::DoAll;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::ReturnArg;
using testing::SaveArg;
using testing::SetArgPointee;
using testing::SetArrayArgument;

#include "pinnedPromptTestSupport.h"

#if defined(PLATFORM_LINUX)

class pinnedPromptCompletionWidthTest : public testing::TestWithParam<unsigned short>
{
};

// 固定プロンプトが候補を右端で切り、入力が右端に達した場合は候補を描かないことの確認
TEST_P(pinnedPromptCompletionWidthTest, clips_at_right_edge)
{
    // Arrange
    auto *screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, screen); // [状態確認] - ハンドルを生成できること。
    test_pinned_prompt_set_tty(screen, 1);
    test_pinned_prompt_reset_platform_state();
    NiceMock<Mock_ioctl> mock_ioctl;
    NiceMock<Mock_signal> mock_signal;
    NiceMock<Mock_termios> mock_termios;
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;
    NiceMock<Mock_stdio> mock_stdio;
    int calls = 0;
    PromptTestLine output(16U);
    std::string written;
    cplat_pinned_prompt_completion_set(screen, pinned_completion, &calls);
    // Pre-Assert
    expect_tty_input(mock_ioctl, mock_signal, mock_termios, mock_poll, mock_unistd, "s\r", GetParam());
    // [サブ手順参照 名前=pinnedPromptTest.expect_tty_input]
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
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s", output.data);   // [確認_正常系] - 表示した候補を Enter で含めないこと。
    // [確認_正常系] - 残り 1 桁の場合だけ候補の先頭 1 文字を描くこと。
    EXPECT_EQ(GetParam() == 7U, written.find("r|") != std::string::npos);
    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

INSTANTIATE_TEST_SUITE_P(completion, pinnedPromptCompletionWidthTest,
                         testing::Values(static_cast<unsigned short>(7U), static_cast<unsigned short>(6U)));

#endif /* PLATFORM_LINUX */
