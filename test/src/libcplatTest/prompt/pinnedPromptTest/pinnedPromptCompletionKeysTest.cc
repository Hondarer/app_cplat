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

class pinnedPromptCompletionKeysTest : public testing::TestWithParam<std::tuple<const char *, const char *, int>>
{
};

// 固定プロンプトが補完キーと呼び出し条件を守ることの確認
TEST_P(pinnedPromptCompletionKeysTest, keys_and_trigger_conditions)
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
    int calls = 0;
    PromptTestLine output(64U);
    cplat_pinned_prompt_completion_set(screen, pinned_completion, &calls);
    // Pre-Assert
    expect_tty_input(mock_ioctl, mock_signal, mock_termios, mock_poll, mock_unistd, std::get<0>(GetParam()));
    // [サブ手順参照 名前=pinnedPromptTest.expect_tty_input]
    // Act
    int result = cplat_pinned_prompt_readline(screen, &output, "\033[32m\xE3\x81\x82> \033[0m");
    // [手順] - パラメーターの入力列を固定プロンプトで読み取る。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);                   // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ(std::get<1>(GetParam()), output.data); // [確認_正常系] - 入力結果が期待値と一致すること。
    EXPECT_EQ(std::get<2>(GetParam()), calls);     // [確認_正常系] - 補完の呼び出し回数が一致すること。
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
