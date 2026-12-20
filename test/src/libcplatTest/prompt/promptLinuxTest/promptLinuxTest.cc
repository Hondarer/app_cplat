#include <testfw.h>
#include "../promptTestLine.h"
#include "../../../../../prod/libsrc/cplat/prompt/prompt_state.h"
#include <mock_termios.h>
#include <mock_unistd.h>
#include <mock_poll.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <mock_ioctl.h>
#include <mock_signal.h>
#include <mock_cplat.h>

#if defined(PLATFORM_LINUX)

    #include <chrono>
    #include <signal.h>
    #include <sys/ioctl.h>
    #include <thread>
    #include <unistd.h>

    #include "prompt_linux.inject.h"

using testing::_;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;

static size_t platform_columns(void)
{
    int cols;
    int rows;
    prompt_platform_get_size(&cols, &rows);
    return (size_t)cols;
}

class promptLinuxTest : public Test
{
  protected:
    prompt_platform_context handle_ = {};

    // [サブ手順 名前=promptLinuxTest.SetUp]
    void SetUp() override
    {
        test_prompt_set_resize_pending(0);
    }
    // [サブ手順終了]
};

/*
 * prompt_platform_os_enter_raw / prompt_platform_os_leave_raw
 */

// 端末でない標準入力では raw モードへ移行しないことの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, enter_raw_does_nothing_for_non_terminal)
{
    // Arrange
    NiceMock<Mock_termios> mock_termios;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - tcgetattr() が STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - tcgetattr() から -1 を返す。
    EXPECT_CALL(mock_termios, tcgetattr(_, _, _, STDIN_FILENO, _)).WillOnce(Return(-1));

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_異常系] - handle_.raw_active が 0 であること。(tcgetattr() の失敗で raw モードへ移行しないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
}

// 端末に対して raw モードへ移行し復帰できることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, enter_and_leave_raw_on_terminal)
{
    // Arrange
    NiceMock<Mock_termios> mock_termios;
    NiceMock<Mock_signal> mock_signal;
    struct termios original = {};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - tcgetattr() が STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - tcgetattr() から、元の端末設定を設定して 0 を返す。
    EXPECT_CALL(mock_termios, tcgetattr(_, _, _, STDIN_FILENO, _))
        .WillOnce(DoAll(SetArgPointee<4>(original), Return(0)));
    // [Pre-Assert確認_正常系] - tcsetattr() が STDIN_FILENO を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - tcsetattr() から 0 を返す。
    EXPECT_CALL(mock_termios, tcsetattr(_, _, _, STDIN_FILENO, _, _)).Times(2).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - sigemptyset() が 1 回呼び出されること。
    // [Pre-Assert手順] - sigemptyset() から 0 を返す。
    EXPECT_CALL(mock_signal, sigemptyset(_, _, _, _)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - sigaction() が SIGWINCH を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - sigaction() から 0 を返す。
    EXPECT_CALL(mock_signal, sigaction(_, _, _, SIGWINCH, _, _)).Times(2).WillRepeatedly(Return(0));

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。
    int raw_after_enter = handle_.raw_active;
    int sigwinch_after_enter = test_prompt_sigwinch_installed();
    prompt_platform_os_leave_raw(&handle_); // [手順] - prompt_platform_os_leave_raw() を呼び出す。

    // Assert
    // [確認_正常系] - raw_after_enter が 1 であること。(raw モードが有効になったことの確認)
    EXPECT_EQ(1, raw_after_enter);
    // [確認_正常系] - 進入後の test_prompt_sigwinch_installed() の戻り値が 1 であること。(SIGWINCH ハンドラーが登録されたことの確認)
    EXPECT_EQ(1, sigwinch_after_enter);
    // [確認_正常系] - 復帰後の handle_.raw_active が 0 であること。(raw モードが無効になったことの確認)
    EXPECT_EQ(0, handle_.raw_active);
    // [確認_正常系] - 復帰後の test_prompt_sigwinch_installed() の戻り値が 0 であること。(SIGWINCH ハンドラーが復元されたことの確認)
    EXPECT_EQ(0, test_prompt_sigwinch_installed());
}

// 端末設定の適用に失敗した場合に raw モードへ移行しないことの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, enter_raw_does_nothing_when_tcsetattr_fails)
{
    // Arrange
    NiceMock<Mock_termios> mock_termios;
    struct termios original = {};

    // Pre-Assert
    // [Pre-Assert確認_正常系] - tcgetattr() が STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - tcgetattr() から、元の端末設定を設定して 0 を返す。
    EXPECT_CALL(mock_termios, tcgetattr(_, _, _, STDIN_FILENO, _))
        .WillOnce(DoAll(SetArgPointee<4>(original), Return(0)));
    // [Pre-Assert確認_異常系] - tcsetattr() が STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - tcsetattr() から -1 を返す。
    EXPECT_CALL(mock_termios, tcsetattr(_, _, _, STDIN_FILENO, _, _)).WillOnce(Return(-1));

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_異常系] - handle_.raw_active が 0 であること。(端末設定を適用できず raw モードへ移行しないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
    // [確認_異常系] - test_prompt_sigwinch_installed() の戻り値が 0 であること。(SIGWINCH ハンドラーが登録されないことの確認)
    EXPECT_EQ(0, test_prompt_sigwinch_installed());
}

// raw モード中の再入で二重に移行しないことの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, enter_raw_is_ignored_while_already_raw)
{
    // Arrange
    handle_.raw_active = 1; // [状態] - すでに raw モードとして扱う。

    // Pre-Assert

    // Act
    prompt_platform_os_enter_raw(&handle_); // [手順] - raw モード中に prompt_platform_os_enter_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 1 であること。(raw モードの状態が変化しないことの確認)
    EXPECT_EQ(1, handle_.raw_active);

    // Cleanup
    handle_.raw_active = 0;
}

// SIGWINCH ハンドラーの登録済み状態を保持して raw モードへ移行することの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, enter_raw_preserves_unrestored_signal_owner)
{
    // Arrange
    NiceMock<Mock_termios> mock_termios;
    test_prompt_set_sigwinch_installed(1);
    // Pre-Assert
    // [Pre-Assert確認_異常系] - tcgetattr() が呼び出されないこと。(復元未完の前ハンドラーがある場合は設定を保存し直さないことの確認)
    EXPECT_CALL(mock_termios, tcgetattr(_, _, _, _, _)).Times(0);
    // Act
    int result = prompt_platform_os_enter_raw(&handle_); // [手順] - 別の復元義務が残る状態で取得する。
    // Assert
    EXPECT_EQ(-1, result);            // [確認_異常系] - 未復元の状態を上書きしないこと。
    EXPECT_EQ(0, handle_.raw_active); // [確認_異常系] - raw モードを開始しないこと。
    // Cleanup
    test_prompt_set_sigwinch_installed(0);
}

// raw モードでないときの復帰が何もしないことの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, leave_raw_is_ignored_when_not_raw)
{
    // Arrange
    handle_.raw_active = 0; // [状態] - raw モードでない状態とする。

    // Pre-Assert

    // Act
    prompt_platform_os_leave_raw(&handle_); // [手順] - prompt_platform_os_leave_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 0 であること。(raw モードの状態が変化しないことの確認)
    EXPECT_EQ(0, handle_.raw_active);
}

// SIGWINCH ハンドラーが未登録でも raw モードを解除できることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, leave_raw_handles_uninstalled_sigwinch_handler)
{
    // Arrange
    NiceMock<Mock_termios> mock_termios;

    handle_.raw_active = 1;
    test_prompt_set_sigwinch_installed(0); // [状態] - raw モード中で SIGWINCH ハンドラーが未登録の状態とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - tcsetattr() が STDIN_FILENO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - tcsetattr() から 0 を返す。
    EXPECT_CALL(mock_termios, tcsetattr(_, _, _, STDIN_FILENO, _, _)).WillOnce(Return(0));

    // Act
    prompt_platform_os_leave_raw(&handle_); // [手順] - 未登録状態で prompt_platform_os_leave_raw() を呼び出す。

    // Assert
    // [確認_正常系] - handle_.raw_active が 0 であること。(raw モードが無効になったことの確認)
    EXPECT_EQ(0, handle_.raw_active);
    // [確認_正常系] - test_prompt_sigwinch_installed() の戻り値が 0 であること。(SIGWINCH ハンドラーの未登録状態が維持されたことの確認)
    EXPECT_EQ(0, test_prompt_sigwinch_installed());
}

// SIGWINCH の受信がリサイズ待ちとして記録されることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, sigwinch_handler_records_pending_resize)
{
    // Arrange
    NiceMock<Mock_termios> mock_termios;
    struct termios original = {};

    ON_CALL(mock_termios, tcgetattr(_, _, _, STDIN_FILENO, _))
        .WillByDefault(
            DoAll(SetArgPointee<4>(original),
                  Return(0))); // [状態] - tcgetattr() から、元の端末設定を設定して 0 を返すように既定動作を設定する。
    ON_CALL(mock_termios, tcsetattr(_, _, _, STDIN_FILENO, _, _))
        .WillByDefault(Return(0)); // [状態] - tcsetattr() から 0 を返すように既定動作を設定する。
    prompt_platform_os_enter_raw(&handle_);
    // [状態確認] - test_prompt_sigwinch_installed() の戻り値が 1 であること。
    ASSERT_EQ(1, test_prompt_sigwinch_installed());

    // Pre-Assert

    // Act
    raise(SIGWINCH); // [手順] - SIGWINCH を指定して raise() を呼び出す。

    // Assert
    // [確認_正常系] - test_prompt_resize_pending() の戻り値が 1 であること。(リサイズ待ちとして記録されたことの確認)
    EXPECT_EQ(1, test_prompt_resize_pending());

    // Cleanup
    test_prompt_set_resize_pending(0);
    prompt_platform_os_leave_raw(&handle_);
}

/*
 * prompt_platform_read_char
 */

// 標準入力から 1 バイトが読み取れることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, read_char_returns_next_byte)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - poll() が 1 と -1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds[0].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1U, -1))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_正常系] - poll() 後に read() が STDIN_FILENO、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - read() から、'A' を書き込んで 1 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1u))
        .WillOnce(
            [](const char *, int, const char *, int, void *buf, size_t) -> ssize_t
            {
                *static_cast<unsigned char *>(buf) = static_cast<unsigned char>('A');
                return 1;
            });

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    EXPECT_EQ('A', actual_ret); // [確認_正常系] - prompt_platform_read_char() の戻り値が 'A' であること。
}

// 標準入力が閉じられた場合に EOF が返ることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, read_char_returns_minus1_at_eof)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - poll() が 1 と -1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds[0].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1U, -1))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_異常系] - read() が STDIN_FILENO、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - read() から、EOF を示す 0 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1u)).WillOnce(Return(0));

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    // [確認_異常系] - prompt_platform_read_char() の戻り値が -1 であること。(EOF であることの確認)
    EXPECT_EQ(-1, actual_ret);
}

// 端末サイズ変更の通知がリサイズ結果として返ることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, read_char_reports_resize_on_interrupted_read)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;

    test_prompt_set_resize_pending(0); // [状態] - 読み取り開始前にリサイズ通知待ちを 0 にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - poll() が 1 と -1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds[0].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1U, -1))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_異常系] - read() が STDIN_FILENO、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - read() から、errno に EINTR を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1u))
        .WillOnce(Invoke(
            [](const char *, int, const char *, int, void *, size_t)
            {
                test_prompt_set_resize_pending(1);
                errno = EINTR;
                return (ssize_t)-1;
            }));

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    // [確認_正常系] - prompt_platform_read_char() の戻り値が -2 であること。(リサイズ通知であることの確認)
    EXPECT_EQ(-2, actual_ret);
    // [確認_正常系] - test_prompt_resize_pending() の戻り値が 0 であること。(リサイズ通知が消費されたことの確認)
    EXPECT_EQ(0, test_prompt_resize_pending());
    // [確認_正常系] - test_prompt_sigwinch_installed() の戻り値が 0 であること。(ハンドラー登録状態が変化しないことの確認)
    EXPECT_EQ(0, test_prompt_sigwinch_installed());
}

// 割り込みでリサイズ通知がない場合に読み取りが継続されることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, read_char_retries_after_interrupt_without_resize)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;

    test_prompt_set_resize_pending(0); // [状態] - SIGWINCH を受信していない状態にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - poll() が 1 と -1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds[0].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1U, -1))
        .Times(2)
        .WillRepeatedly(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_異常系] - read() が STDIN_FILENO、1 を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - read() から、1 回目は errno に EINTR、2 回目は errno に EIO を設定して -1 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1u))
        .WillOnce(DoAll(Assign(&errno, EINTR), Return(-1)))
        .WillOnce(DoAll(Assign(&errno, EIO), Return(-1)));

    // Act
    int actual_ret = prompt_platform_read_char(&handle_); // [手順] - prompt_platform_read_char() を呼び出す。

    // Assert
    // [確認_異常系] - prompt_platform_read_char() の戻り値が PROMPT_PLATFORM_ERROR であること。
    EXPECT_EQ(PROMPT_PLATFORM_ERROR, actual_ret);
}

/*
 * prompt_platform_read_char_nb
 */

// 入力がある場合に 1 バイトが読み取れることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, read_char_nb_returns_next_byte_when_available)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - poll() が STDIN_FILENO、1 件、50ms を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - poll() から、fds[0].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1U, PROMPT_PLATFORM_SHORT_WAIT_MS))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_正常系] - read() が STDIN_FILENO、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - read() から、'B' を書き込んで 1 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1u))
        .WillOnce(
            [](const char *, int, const char *, int, void *buf, size_t) -> ssize_t
            {
                *static_cast<unsigned char *>(buf) = static_cast<unsigned char>('B');
                return 1;
            });

    // Act
    int actual_ret = prompt_platform_read_char_nb(&handle_); // [手順] - prompt_platform_read_char_nb() を呼び出す。

    // Assert
    EXPECT_EQ('B', actual_ret); // [確認_正常系] - prompt_platform_read_char_nb() の戻り値が 'B' であること。
}

// 入力がない場合にタイムアウトすることの確認
// [サブ手順参照 名前=promptLinuxTest.SetUp]
TEST_F(promptLinuxTest, read_char_nb_reports_timeout)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - poll() が 1 と PROMPT_PLATFORM_SHORT_WAIT_MS を指定して 1 回呼び出されること。(タイムアウトを返すことの確認)
    // [Pre-Assert手順] - poll() から 0 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 1U, PROMPT_PLATFORM_SHORT_WAIT_MS)).WillOnce(Return(0));

    // Act
    int actual_ret = prompt_platform_read_char_nb(&handle_); // [手順] - prompt_platform_read_char_nb() を呼び出す。

    // Assert
    // [確認_異常系] - prompt_platform_read_char_nb() の戻り値が PROMPT_PLATFORM_TIMEOUT であること。(入力がないことの確認)
    EXPECT_EQ(PROMPT_PLATFORM_TIMEOUT, actual_ret);
}

// 出力端末の幅を取得し、失敗または幅 0 の場合は 80 桁を返すことの確認
TEST_F(promptLinuxTest, columns_use_winsize_and_fallback)
{
    // Arrange
    NiceMock<Mock_ioctl> mock_ioctl;
    struct winsize size = {};
    size.ws_col = 100;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 出力端末のサイズを 3 回取得すること。
    // [Pre-Assert手順] - 正常値、失敗、幅 0 を返す。
    EXPECT_CALL(mock_ioctl, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillOnce(DoAll(testing::Invoke([size](const char *, int, const char *, int, unsigned long, void *out)
                                        { *static_cast<struct winsize *>(out) = size; }),
                        Return(0)))
        .WillOnce(Return(-1))
        .WillOnce(DoAll(testing::Invoke([](const char *, int, const char *, int, unsigned long, void *out)
                                        { static_cast<struct winsize *>(out)->ws_col = 0; }),
                        Return(0)));
    // Act
    size_t columns = platform_columns();  // [手順] - 正常な端末幅を取得する。
    size_t fallback = platform_columns(); // [手順] - 失敗時の端末幅を取得する。
    size_t zero = platform_columns();     // [手順] - 幅 0 の端末幅を取得する。
    // Assert
    EXPECT_EQ(100U, columns); // [確認_正常系] - 100 桁を取得すること。
    EXPECT_EQ(80U, fallback); // [確認_異常系] - 失敗時は 80 桁であること。
    EXPECT_EQ(80U, zero);     // [確認_異常系] - 幅 0 では 80 桁であること。
}

namespace
{

int g_linux_test_pipe2_flags = 0;

int fake_linux_test_pipe2(int fds[2], const int flags)
{
    g_linux_test_pipe2_flags = flags;
    fds[0] = 40;
    fds[1] = 41;
    return 0;
}

} // namespace

// 中止用パイプの原子的生成・書き込み・解放で stdin を閉じないことの確認
TEST_F(promptLinuxTest, cancel_pipe_init_stop_and_dispose_never_closes_stdin)
{
    // Arrange
    NiceMock<Mock_unistd> mock_unistd;
    g_linux_test_pipe2_flags = 0;
    test_prompt_set_pipe2_fn(fake_linux_test_pipe2);

    // Pre-Assert
    // pipe2(O_NONBLOCK|O_CLOEXEC)、stop で 1 回 write、dispose で 2 FD のみ close
    // [Pre-Assert確認_正常系] - write() が 41 と 1 を指定して 1 回呼び出されること。(stop で 1 回書き込むことの確認)
    // [Pre-Assert手順] - write() から 1 を返す。
    EXPECT_CALL(mock_unistd, write(_, _, _, 41, _, 1U)).WillOnce(Return(1));
    EXPECT_CALL(mock_unistd, close(_, _, _, STDIN_FILENO))
        .Times(
            0); // [Pre-Assert確認_正常系] - STDIN_FILENO を指定した close() の呼び出しがないこと。(stdin を閉じないことの確認)
    // [Pre-Assert確認_正常系] - close() が 40 を指定して 1 回呼び出されること。(dispose で中止用パイプの 1 本目だけを閉じることの確認)
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 40)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - close() が 41 を指定して 1 回呼び出されること。(dispose で中止用パイプの 2 本目だけを閉じることの確認)
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(mock_unistd, close(_, _, _, 41)).WillOnce(Return(0));

    // Act
    int init_ret = prompt_platform_init_cancelable(&handle_);
    int before_stop = prompt_platform_is_input_canceled(&handle_);
    int stop_ret = prompt_platform_stop_input(&handle_);
    int after_stop = prompt_platform_is_input_canceled(&handle_);
    prompt_platform_dispose(&handle_);
    prompt_platform_dispose(&handle_);
    prompt_platform_dispose(NULL);
    test_prompt_set_pipe2_fn(NULL);

    // Assert
    EXPECT_EQ(0, init_ret); // [確認_正常系] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    // [確認_正常系] - g_linux_test_pipe2_flags が O_NONBLOCK | O_CLOEXEC であること。
    EXPECT_EQ(O_NONBLOCK | O_CLOEXEC, g_linux_test_pipe2_flags);
    // [確認_正常系] - 停止要求前の prompt_platform_is_input_canceled() の戻り値が 0 であること。
    EXPECT_EQ(0, before_stop);
    EXPECT_EQ(CPLAT_OK, stop_ret); // [確認_正常系] - prompt_platform_stop_input() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 停止要求後の prompt_platform_is_input_canceled() の戻り値が 1 であること。
    EXPECT_EQ(1, after_stop);
    // [確認_正常系] - handle_.cancel_pipe_active が 0 であること。(解放後に中止用パイプが無効になったことの確認)
    EXPECT_EQ(0, handle_.cancel_pipe_active);
}

// POLLHUP / POLLERR / POLLNVAL / cancel パイプ / 中止要求の poll 境界を確認する
TEST_F(promptLinuxTest, poll_distinguishes_cancel_pipe_hup_and_errors)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;
    handle_.cancel_pipe[0] = 50;
    handle_.cancel_pipe[1] = 51;
    handle_.cancel_pipe_active = 1;

    // Pre-Assert
    // POLLIN|POLLHUP -> 残存バイト読取後、POLLHUP 単体で EOF、その後パイプ通知で CANCELED
    // [Pre-Assert確認_正常系] - poll() が 2 と -1 を指定して 3 回呼び出されること。
    // [Pre-Assert手順] - poll() から 1 回目は、fds[0].revents に POLLIN | POLLHUP を設定して 1 を返し、2 回目は、fds[0].revents に POLLHUP を設定して 1 を返し、3 回目は、fds[1].revents に POLLIN を設定して 1 を返す。
    EXPECT_CALL(mock_poll, poll(_, _, _, _, 2U, -1))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN | POLLHUP;
                return 1;
            }))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLHUP;
                return 1;
            }))
        .WillOnce(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[1].revents = POLLIN;
                return 1;
            }));
    // [Pre-Assert確認_正常系] - read() が STDIN_FILENO と 1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - read() から、'Z' を書き込んで 1 を返す。
    EXPECT_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1U))
        .WillOnce(
            [](const char *, int, const char *, int, void *buf, size_t) -> ssize_t
            {
                *static_cast<unsigned char *>(buf) = 'Z';
                return 1;
            });

    // Act / Assert
    // [確認_正常系] - 1 回目の prompt_platform_read_char() の戻り値が 'Z' であること。(POLLIN と POLLHUP が同時にあるときに残りのバイトを読み取ったことの確認)
    EXPECT_EQ('Z', prompt_platform_read_char(&handle_));
    // [確認_異常系] - 2 回目の prompt_platform_read_char() の戻り値が PROMPT_PLATFORM_EOF であること。(POLLHUP だけのときに EOF になったことの確認)
    EXPECT_EQ(PROMPT_PLATFORM_EOF, prompt_platform_read_char(&handle_));
    // [確認_異常系] - 3 回目の prompt_platform_read_char() の戻り値が PROMPT_PLATFORM_CANCELED であること。(中止用パイプの通知で中止になったことの確認)
    EXPECT_EQ(PROMPT_PLATFORM_CANCELED, prompt_platform_read_char(&handle_));
}

// 非 TTY の共通行入力が CRLF 除去、空行、EOF 前部分行、超過後の残余読取を処理できることの確認
TEST_F(promptLinuxTest, read_line_matches_crlf_empty_eof_and_limit_exceeded)
{
    // Arrange
    NiceMock<Mock_poll> mock_poll;
    NiceMock<Mock_unistd> mock_unistd;
    handle_.cancel_pipe[0] = 60;
    handle_.cancel_pipe[1] = 61;
    handle_.cancel_pipe_active = 1;

    static const char kStream[] = "abcd\r\n\ncdefg\n\xef\xbb\xbfZ\nxy";
    size_t pos = 0U;

    ON_CALL(mock_poll, poll(_, _, _, _, 2U, -1))
        .WillByDefault(Invoke(
            [](const char *, int, const char *, struct pollfd *fds, nfds_t, int)
            {
                fds[0].revents = POLLIN;
                return 1;
            })); // [状態] - poll() から、fds[0].revents に POLLIN を設定して 1 を返すように既定動作を設定する。
    ON_CALL(mock_unistd, read(_, _, _, STDIN_FILENO, _, 1U))
        .WillByDefault(Invoke(
            [&pos](const char *, int, const char *, int, void *out, size_t) -> ssize_t
            {
                if (pos >= sizeof(kStream) - 1U)
                {
                    return 0;
                }
                *static_cast<unsigned char *>(out) = static_cast<unsigned char>(kStream[pos++]);
                return 1;
            })); // [状態] - read() から、kStream の次の 1 バイトを書き込んで 1 を返し、kStream の末尾では 0 を返すように既定動作を設定する。

    PromptTestLine buf(0U);

    // Act / Assert
    // [確認_正常系] - 1 回目の prompt_platform_read_line() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, prompt_platform_read_line(&handle_, &buf, 5U));
    EXPECT_STREQ("abcd", buf.data); // [確認_正常系] - buf が "abcd" であること。(CRLF を除去したことの確認)

    // [確認_正常系] - 2 回目の prompt_platform_read_line() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, prompt_platform_read_line(&handle_, &buf, 5U));
    EXPECT_STREQ("", buf.data); // [確認_正常系] - buf が "" であること。(空行を返したことの確認)

    // [確認_異常系] - 3 回目の prompt_platform_read_line() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, prompt_platform_read_line(&handle_, &buf, 5U));
    EXPECT_EQ(0U, buf.len);     // [確認_異常系] - 上限超過時に長さが 0 になること。
    EXPECT_STREQ("", buf.data); // [確認_異常系] - buf が "" であること。

    // [確認_正常系] - 4 回目の prompt_platform_read_line() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, prompt_platform_read_line(&handle_, &buf, 5U));
    EXPECT_STREQ("\xef\xbb\xbfZ", buf.data); // [確認_正常系] - 次の行の BOM を含めて返すこと。
    EXPECT_EQ(4U, buf.len);                  // [確認_正常系] - BOM を含む長さが 4 であること。
    EXPECT_EQ(0U, buf.lines_read); // [確認_正常系] - 読み捨てた行も行数に含めないこと。

    // [確認_正常系] - 5 回目の prompt_platform_read_line() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, prompt_platform_read_line(&handle_, &buf, 5U));
    EXPECT_STREQ("xy", buf.data); // [確認_正常系] - buf が "xy" であること。(EOF 前の部分行を返したことの確認)

    // [確認_異常系] - 6 回目の prompt_platform_read_line() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, prompt_platform_read_line(&handle_, &buf, 5U));
}

namespace
{

bool wait_for_stdin_pipe_drained(const int timeout_ms)
{
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeout_ms);

    for (;;)
    {
        int pending = -1;

        if ((ioctl)(STDIN_FILENO, FIONREAD, &pending) == 0 && pending == 0)
        {
            return true;
        }

        if (std::chrono::steady_clock::now() >= deadline)
        {
            return false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}

} // namespace

// prompt_platform_get_size が ioctl の正常値、失敗、0 幅/0 高さを 80x24 へ補正することの確認
TEST_F(promptLinuxTest, get_size_validates_dimensions_and_fallbacks)
{
    // Arrange
    NiceMock<Mock_ioctl> mock_ioctl;
    struct winsize valid_size = {};
    struct winsize zero_size = {};
    struct winsize col_only_size = {};
    valid_size.ws_col = 120U;
    valid_size.ws_row = 40U;
    col_only_size.ws_col = 80U;
    col_only_size.ws_row = 0U;
    int valid_cols = 0;
    int valid_rows = 0;
    int fail_cols = 0;
    int fail_rows = 0;
    int zero_cols = 0;
    int zero_rows = 0;
    int row_zero_cols = 0;
    int row_zero_rows = 0;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - ioctl() が STDOUT_FILENO、TIOCGWINSZ を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - ioctl() から 1 回目は、列数 120・行数 40 の端末サイズを設定して 0 を返し、2 回目は -1 を返す。
    EXPECT_CALL(mock_ioctl, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillOnce(DoAll(testing::Invoke([valid_size](const char *, int, const char *, int, unsigned long, void *out)
                                        { *static_cast<struct winsize *>(out) = valid_size; }),
                        Return(0)))
        .WillOnce(Return(-1));

    // Act
    // [手順] - ioctl() が成功する状態で prompt_platform_get_size() を呼び出す。
    prompt_platform_get_size(&valid_cols, &valid_rows);
    // [手順] - ioctl() が失敗する状態で prompt_platform_get_size() を呼び出す。
    prompt_platform_get_size(&fail_cols, &fail_rows);

    // Assert
    // [確認_正常系] - valid_cols が 120 であること。(ioctl() 成功時の列数が 120 であることの確認)
    EXPECT_EQ(120, valid_cols);
    // [確認_正常系] - valid_rows が 40 であること。(ioctl() 成功時の行数が 40 であることの確認)
    EXPECT_EQ(40, valid_rows);
    // [確認_異常系] - fail_cols が 80 であること。(ioctl() 失敗時の既定の列数が 80 であることの確認)
    EXPECT_EQ(80, fail_cols);
    // [確認_異常系] - fail_rows が 24 であること。(ioctl() 失敗時の既定の行数が 24 であることの確認)
    EXPECT_EQ(24, fail_rows);

    // Pre-Assert_2
    testing::Mock::VerifyAndClearExpectations(&mock_ioctl);
    // [Pre-Assert確認_異常系] - ioctl() が STDOUT_FILENO、TIOCGWINSZ を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ioctl() から、列数 0・行数 0 の端末サイズを設定して 0 を返す。
    EXPECT_CALL(mock_ioctl, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillOnce(DoAll(testing::Invoke([zero_size](const char *, int, const char *, int, unsigned long, void *out)
                                        { *static_cast<struct winsize *>(out) = zero_size; }),
                        Return(0)));

    // Act_2
    // [手順] - ioctl() が列数と行数を 0 で返す状態で prompt_platform_get_size() を呼び出す。
    prompt_platform_get_size(&zero_cols, &zero_rows);

    // Assert_2
    // [確認_異常系] - zero_cols が 80 であること。(列数 0 が既定値 80 へ置き換わることの確認)
    EXPECT_EQ(80, zero_cols);
    // [確認_異常系] - zero_rows が 24 であること。(行数 0 が既定値 24 へ置き換わることの確認)
    EXPECT_EQ(24, zero_rows);

    // Pre-Assert_3
    testing::Mock::VerifyAndClearExpectations(&mock_ioctl);
    // [Pre-Assert確認_異常系] - ioctl() が STDOUT_FILENO、TIOCGWINSZ を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ioctl() から、列数 80・行数 0 の端末サイズを設定して 0 を返す。
    EXPECT_CALL(mock_ioctl, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillOnce(DoAll(testing::Invoke([col_only_size](const char *, int, const char *, int, unsigned long, void *out)
                                        { *static_cast<struct winsize *>(out) = col_only_size; }),
                        Return(0)));

    // Act_3
    // [手順] - ioctl() が列数 80・行数 0 を返す状態で prompt_platform_get_size() を呼び出す。
    prompt_platform_get_size(&row_zero_cols, &row_zero_rows);

    // Assert_3
    // [確認_異常系] - row_zero_cols が 80 であること。(行数が 0 の ioctl() 結果で既定列数が返ったことの確認)
    EXPECT_EQ(80, row_zero_cols);
    // [確認_異常系] - row_zero_rows が 24 であること。(行数が 0 の ioctl() 結果で既定行数が返ったことの確認)
    EXPECT_EQ(24, row_zero_rows);
}

// 実パイプと別スレッドで read_line の部分行待機と read_char_nb の待機が解除され stdin を閉じないことの確認
TEST_F(promptLinuxTest, stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin)
{
    // Arrange
    int saved_stdin = dup(STDIN_FILENO); // [状態] - 元の標準入力 FD を複製する。
    ASSERT_NE(-1, saved_stdin);          // [状態確認] - dup() の戻り値が -1 以外であること。
    int stdin_pipe[2] = {-1, -1};
    // [状態] - 標準入力差し替え用のパイプを生成する。
    // [状態確認] - pipe() の戻り値が 0 であること。
    ASSERT_EQ(0, pipe(stdin_pipe));

    if (dup2(stdin_pipe[0], STDIN_FILENO) < 0)
    {
        close(stdin_pipe[0]);
        close(stdin_pipe[1]);
        close(saved_stdin);
        FAIL() << "dup2 failed";
    }

    prompt_platform_context line_ctx = {};
    // [状態] - read_line 用の中止可能状態を初期化する。
    // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    ASSERT_EQ(0, prompt_platform_init_cancelable(&line_ctx));
    static const char kPartial[] = "partial";
    // [状態] - パイプへ部分行 "partial" を書き込む。
    // [状態確認] - write() の戻り値が sizeof(kPartial) - 1 と一致すること。
    ASSERT_EQ(static_cast<ssize_t>(sizeof(kPartial) - 1U),
              write(stdin_pipe[1], kPartial, sizeof(kPartial) - 1U));

    // Pre-Assert

    // Act
    // 1 回目: 部分行 ("partial") 消費後、poll 待機中の read_line を別スレッドから解除する
    bool line_drained = false;
    int line_stop_ret = CPLAT_ERR_UNKNOWN;
    std::thread line_stopper(
        [&]()
        {
            line_drained = wait_for_stdin_pipe_drained(2000);
            line_stop_ret = prompt_platform_stop_input(&line_ctx);
        });
    PromptTestLine line_out(32U, "dirty");
    // [手順] - 別スレッドから中止する状態で prompt_platform_read_line() を呼び出す。
    int line_ret = prompt_platform_read_line(&line_ctx, &line_out, 32U);
    line_stopper.join();
    prompt_platform_dispose(&line_ctx);
    ASSERT_TRUE(line_drained); // [状態確認] - line_drained が true であること。

    // Assert
    EXPECT_EQ(CPLAT_OK, line_stop_ret); // [確認_正常系] - line_stop_ret が CPLAT_OK であること。
    // [確認_正常系] - prompt_platform_read_line() の戻り値が CPLAT_ERR_CANCELED であること。(別スレッド停止で待機解除されたことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, line_ret);
    EXPECT_STREQ("", line_out.data); // [確認_正常系] - line_out.data が "" であること。

    // Arrange_2
    // 2 回目: read_char / read_char_nb 待機中を別スレッドから解除する
    prompt_platform_context nb_ctx = {};
    // [状態] - read_char_nb 用の中止可能状態を初期化する。
    // [状態確認] - prompt_platform_init_cancelable() の戻り値が 0 であること。
    ASSERT_EQ(0, prompt_platform_init_cancelable(&nb_ctx));
    const unsigned char prefix = 'a';
    // [状態] - パイプへ先頭バイト 'a' を書き込む。
    // [状態確認] - write() の戻り値が 1 であること。
    ASSERT_EQ(static_cast<ssize_t>(1), write(stdin_pipe[1], &prefix, 1U));

    // Act_2
    int first_ch = prompt_platform_read_char(&nb_ctx); // [手順] - prompt_platform_read_char() を呼び出す。
    int nb_stop_ret = CPLAT_ERR_UNKNOWN;
    std::thread nb_stopper(
        [&]()
        {
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            nb_stop_ret = prompt_platform_stop_input(&nb_ctx);
        });
    int nb_ch = prompt_platform_read_char_nb(&nb_ctx); // [手順] - prompt_platform_read_char_nb() を呼び出す。
    nb_stopper.join();
    prompt_platform_dispose(&nb_ctx);

    // Assert_2
    // [確認_正常系] - prompt_platform_read_char() の戻り値が 'a' であること。
    EXPECT_EQ(static_cast<int>('a'), first_ch);
    EXPECT_EQ(CPLAT_OK, nb_stop_ret); // [確認_正常系] - nb_stop_ret が CPLAT_OK であること。
    // [確認_正常系] - prompt_platform_read_char_nb() の戻り値が PROMPT_PLATFORM_CANCELED であること。(別スレッド停止で待機解除されたことの確認)
    EXPECT_EQ(PROMPT_PLATFORM_CANCELED, nb_ch);

    // Arrange_3
    // dispose 後も標準入力 FD は閉じられていないこと
    unsigned char marker = 'Z';
    // [状態] - パイプへ確認用バイト 'Z' を書き込む。
    // [状態確認] - write() の戻り値が 1 であること。
    ASSERT_EQ(static_cast<ssize_t>(1), write(stdin_pipe[1], &marker, 1U));

    // Act_3
    unsigned char read_back = 0;
    ssize_t read_ret = read(STDIN_FILENO, &read_back, 1U); // [手順] - 標準入力から read() を呼び出す。

    // Assert_3
    // [確認_正常系] - read() の戻り値が 1 であること。(dispose 後も標準入力 FD が閉じられていないことの確認)
    EXPECT_EQ(static_cast<ssize_t>(1), read_ret);
    EXPECT_EQ('Z', static_cast<char>(read_back)); // [確認_正常系] - read_back が 'Z' であること。

    // Cleanup
    close(stdin_pipe[0]);
    close(stdin_pipe[1]);
    (void)dup2(saved_stdin, STDIN_FILENO);
    close(saved_stdin);
}

#endif /* PLATFORM_LINUX */
