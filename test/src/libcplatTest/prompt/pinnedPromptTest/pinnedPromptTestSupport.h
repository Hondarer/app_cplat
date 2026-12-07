#ifndef PINNED_PROMPT_TEST_SUPPORT_H
#define PINNED_PROMPT_TEST_SUPPORT_H

#include <testfw.h>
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

#if defined(PLATFORM_LINUX)

/**
 *  @brief          TTY の readline へ、指定したバイト列を 1 バイトずつ入力するモックを設定します。
 *  @param[in,out]  mock_ioctl 端末サイズのモックです。
 *  @param[in,out]  mock_signal シグナルのモックです。
 *  @param[in,out]  mock_termios 端末設定のモックです。
 *  @param[in,out]  mock_unistd 入力のモックです。
 *  @param[in]      bytes 入力するバイト列です。
 *  @param[in]      columns 端末の列数です。
 *
 *  端末設定、SIGWINCH、端末サイズの取得は成功として扱います。
 */
// [サブ手順 名前=pinnedPromptTest.expect_tty_input]
static void expect_tty_input(Mock_ioctl &mock_ioctl, Mock_signal &mock_signal, Mock_termios &mock_termios,
                             Mock_poll &mock_poll, Mock_unistd &mock_unistd, const std::string &bytes,
                             unsigned short columns = 80U)
{
    struct termios original = {};
    struct winsize size = {};
    auto position = std::make_shared<size_t>(0U);

    size.ws_col = columns;
    size.ws_row = 24;
    // [Pre-Assert確認_正常系] - tcgetattr() が STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - tcgetattr() から、元の端末設定を設定して 0 を返す。
    EXPECT_CALL(mock_termios, tcgetattr(_, _, _, STDIN_FILENO, _))
        .WillOnce(DoAll(SetArgPointee<4>(original), Return(0)));
    // [Pre-Assert確認_正常系] - tcsetattr() が STDIN_FILENO を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - tcsetattr() から 0 を返す。
    EXPECT_CALL(mock_termios, tcsetattr(_, _, _, STDIN_FILENO, _, _)).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - sigemptyset() が任意の回数呼び出されること。
    // [Pre-Assert手順] - sigemptyset() から 0 を返す。
    EXPECT_CALL(mock_signal, sigemptyset(_, _, _, _)).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - sigaction() が SIGWINCH を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - sigaction() から 0 を返す。
    EXPECT_CALL(mock_signal, sigaction(_, _, _, SIGWINCH, _, _)).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - ioctl() が STDOUT_FILENO、TIOCGWINSZ を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - ioctl() から、指定した列数・行数 24 の端末サイズを設定して 0 を返す。
    EXPECT_CALL(mock_ioctl, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillRepeatedly(DoAll(Invoke([size](const char *, const int, const char *, const int, const unsigned long,
                                            void *arg) { *static_cast<struct winsize *>(arg) = size; }),
                              Return(0)));
    // [Pre-Assert確認_正常系] - poll() が任意の回数呼び出されること。
    // [Pre-Assert手順] - poll() から、fds[0].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, _, _))
        .WillRepeatedly(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_正常系] - read() が STDIN_FILENO を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - read() から、指定した入力列を 1 バイトずつ設定して 1 を返し、終端では 0 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, _))
        .WillRepeatedly(Invoke(
            [bytes, position](const char *, const int, const char *, const int, void *arg, const size_t) -> ssize_t
            {
                if (*position >= bytes.size())
                {
                    return 0; /* 入力の終端 */
                }
                *static_cast<unsigned char *>(arg) = static_cast<unsigned char>(bytes[*position]);
                (*position)++;
                return 1;
            }));
}
// [サブ手順終了]

namespace
{
void pinned_completion(const char *line, size_t cursor, cplat_prompt_completions *candidates, void *user_data)
{
    auto *calls = static_cast<int *>(user_data);
    (*calls)++;
    if (std::string(line) == "s")
    {
        (void)cplat_prompt_completions_add(candidates, 0U, "src/");
    }
    else if (std::string(line) == "src/")
    {
        (void)cplat_prompt_completions_add(candidates, cursor, "file ");
    }
}
} // namespace

#endif /* PLATFORM_LINUX */

#endif /* PINNED_PROMPT_TEST_SUPPORT_H */
