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

class pinnedPromptResizeTest : public testing::TestWithParam<std::tuple<int, int, int>>
{
};

// 同じ端末サイズでは出力せず、幅または高さが変わったときだけ再描画することの確認
TEST_P(pinnedPromptResizeTest, redraws_only_when_dimensions_change)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    const int cols = std::get<0>(GetParam());
    const int rows = std::get<1>(GetParam());
    const int redraws = std::get<2>(GetParam());
    test_pinned_prompt_render_state(screen, 1, 1, 0, 0, "test> ", "h", "", "", "", "");
    test_pinned_prompt_set_internal_state(screen, 80, 24, 22, 1, 0, 0, 1U, 0U);
    NiceMock<Mock_stdio> mock_stdio;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_ioctl> mock_platform;
    struct winsize size = {};
    size.ws_col = static_cast<unsigned short>(cols);
    size.ws_row = static_cast<unsigned short>(rows);
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_platform;
    HANDLE out_handle = (HANDLE)0x1234;
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_platform, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillRepeatedly(DoAll(Invoke([size](const char *, int, const char *, int, unsigned long, void *arg)
                                     { *static_cast<struct winsize *>(arg) = size; }),
                              Return(0)));
    // [Pre-Assert確認_正常系] - ioctl() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 指定した幅と高さを返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_platform, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE)).WillRepeatedly(Return(out_handle));
    // [Pre-Assert確認_正常系] - GetStdHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - ダミーの出力ハンドルを返す。
    EXPECT_CALL(mock_platform, GetConsoleScreenBufferInfo(_, _, _, out_handle, _))
        .WillRepeatedly(
            [cols, rows](const char *, int, const char *, HANDLE, PCONSOLE_SCREEN_BUFFER_INFO info)
            {
                *info = {};
                info->srWindow.Right = static_cast<SHORT>(cols - 1);
                info->srWindow.Bottom = static_cast<SHORT>(rows - 1);
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - GetConsoleScreenBufferInfo() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 指定した幅と高さを返す。
#endif
    ON_CALL(mock_stdio, fflush(_, _, _, stdout)).WillByDefault(Return(0));
    // [状態] - fflush() から 0 を返すように既定動作を設定する。
    EXPECT_CALL(mock_stdio, fflush(_, _, _, stdout)).Times(redraws);
    // [Pre-Assert確認_正常系] - サイズ不変では 0 回、幅または高さが変わる場合だけ 1 回、描画出力を flush すること。

    // Act
    test_pinned_prompt_resize(screen); // [手順] - サイズの変更を確認する。
    test_pinned_prompt_resize(screen); // [手順] - 同じサイズで再度確認する。

    // Assert
    // fflush() の呼び出し回数は Pre-Assert の EXPECT_CALL で確認する。

    // Cleanup
    test_pinned_prompt_set_tty(screen, 0);
    cplat_pinned_prompt_dispose(screen);
}

// 文字入力時に固定領域を再描画せず、変更時に更新することの確認
TEST_P(pinnedPromptResizeTest, typing_preserves_fixed_area)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    const int cols = std::get<0>(GetParam());
    const int rows = std::get<1>(GetParam());
    test_pinned_prompt_render_state(screen, 1, 1, 1, 1, "test> ", "h", "", "", "", "");
    test_pinned_prompt_set_internal_state(screen, cols, rows, 22, 1, 1, 1, 1U, 0U);
    NiceMock<Mock_stdio> mock_stdio;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_ioctl> mock_platform;
    struct winsize size = {};
    size.ws_col = static_cast<unsigned short>(cols);
    size.ws_row = static_cast<unsigned short>(rows);
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_platform;
    HANDLE out_handle = (HANDLE)0x1234;
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_platform, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillRepeatedly(DoAll(Invoke([size](const char *, int, const char *, int, unsigned long, void *arg)
                                     { *static_cast<struct winsize *>(arg) = size; }),
                              Return(0)));
    // [Pre-Assert確認_正常系] - ioctl() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 指定した幅と高さを返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_platform, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE)).WillRepeatedly(Return(out_handle));
    // [Pre-Assert確認_正常系] - GetStdHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - ダミーの出力ハンドルを返す。
    EXPECT_CALL(mock_platform, GetConsoleScreenBufferInfo(_, _, _, out_handle, _))
        .WillRepeatedly(
            [cols, rows](const char *, int, const char *, HANDLE, PCONSOLE_SCREEN_BUFFER_INFO info)
            {
                *info = {};
                info->srWindow.Right = static_cast<SHORT>(cols - 1);
                info->srWindow.Bottom = static_cast<SHORT>(rows - 1);
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - GetConsoleScreenBufferInfo() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 指定した幅と高さを返す。
#endif
    int separator_draws = 0;
    const int separators = rows >= 3 ? 2 : 1;
    ON_CALL(mock_stdio, printf(_, _, testing::StrEq("pinned_prompt_render_separator"), _))
        .WillByDefault(
            [&separator_draws](const char *, int, const char *, const char *)
            {
                ++separator_draws;
                return 0;
            });
    // [状態] - セパレーターの描画回数を記録する。

    // Act 1
    test_pinned_prompt_render(screen); // [手順] - 最初の固定領域を描画する。

    // Assert 1
    EXPECT_EQ(separators, separator_draws); // [確認_正常系] - 表示可能なセパレーターを初回だけ描画すること。

    // Act 2
    test_pinned_prompt_set_edit_line(screen, "help"); // [状態] - 入力された文字列を設定する。
    test_pinned_prompt_render(screen);                // [手順] - 文字入力後の入力行を描画する。
    test_pinned_prompt_set_cursor(screen, 0U);        // [状態] - カーソルを先頭へ移す。
    test_pinned_prompt_render(screen);                // [手順] - カーソル移動後の入力行を描画する。

    // Assert 2
    EXPECT_EQ(separators, separator_draws); // [確認_正常系] - 文字入力とカーソル移動でセパレーターを描画しないこと。

    // Act 3
    int status_result = cplat_pinned_prompt_status_set(screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP,
                                                       CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT, "updated");
    // [手順] - 上部ステータスの内容を変更する。

    // Assert 3
    EXPECT_EQ(CPLAT_OK, status_result);         // [確認_正常系] - ステータス変更が成功すること。
    EXPECT_EQ(separators * 2, separator_draws); // [確認_正常系] - ステータス変更後に固定領域を描画すること。

    // Act 4
    test_pinned_prompt_render(screen); // [手順] - 同じ状態で再び入力行を描画する。

    // Assert 4
    EXPECT_EQ(separators * 2,
              separator_draws); // [確認_正常系] - 非表示のステータスがあっても固定領域を繰り返し描画しないこと。

    // Act 5
    test_pinned_prompt_cleanup_terminal(screen); // [状態] - 固定領域を消去する。
    test_pinned_prompt_set_internal_state(screen, cols, rows, 22, 1, 1, 1, 0U, 0U);
    test_pinned_prompt_render(screen); // [手順] - 消去された固定領域を再表示する。

    // Assert 5
    EXPECT_EQ(separators * 3, separator_draws); // [確認_正常系] - 固定領域を消去した後は再描画すること。

    // Act 6
    test_pinned_prompt_set_internal_state(screen, cols + 1, rows, 22, 1, 1, 1, 0U, 0U);
    test_pinned_prompt_render(screen); // [手順] - 幅変更を描画時に検出する。

    // Assert 6
    EXPECT_EQ(separators * 4, separator_draws); // [確認_正常系] - 描画時に検出した幅変更でも固定領域を描画すること。

    // Cleanup
    test_pinned_prompt_set_tty(screen, 0);
    cplat_pinned_prompt_dispose(screen);
}
// UTF-8 の入力途中には描画せず、完成後に描画することの確認
TEST_P(pinnedPromptResizeTest, utf8_renders_only_complete_characters)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    const int cols = std::get<0>(GetParam());
    const int rows = std::get<1>(GetParam());
    test_pinned_prompt_render_state(screen, 1, 1, 0, 0, "test> ", "h", "", "", "", "");
    test_pinned_prompt_set_internal_state(screen, 80, 24, 22, 1, 0, 0, 1U, 0U);
    NiceMock<Mock_stdio> mock_stdio;
#if defined(PLATFORM_LINUX)
    NiceMock<Mock_ioctl> mock_platform;
    struct winsize size = {};
    size.ws_col = static_cast<unsigned short>(cols);
    size.ws_row = static_cast<unsigned short>(rows);
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_windows> mock_platform;
    HANDLE out_handle = (HANDLE)0x1234;
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_platform, ioctl(_, _, _, STDOUT_FILENO, TIOCGWINSZ, _))
        .WillRepeatedly(DoAll(Invoke([size](const char *, int, const char *, int, unsigned long, void *arg)
                                     { *static_cast<struct winsize *>(arg) = size; }),
                              Return(0)));
    // [Pre-Assert確認_正常系] - ioctl() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 指定した幅と高さを返す。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_platform, GetStdHandle(_, _, _, STD_OUTPUT_HANDLE)).WillRepeatedly(Return(out_handle));
    // [Pre-Assert確認_正常系] - GetStdHandle() が任意の回数呼び出されること。
    // [Pre-Assert手順] - ダミーの出力ハンドルを返す。
    EXPECT_CALL(mock_platform, GetConsoleScreenBufferInfo(_, _, _, out_handle, _))
        .WillRepeatedly(
            [cols, rows](const char *, int, const char *, HANDLE, PCONSOLE_SCREEN_BUFFER_INFO info)
            {
                *info = {};
                info->srWindow.Right = static_cast<SHORT>(cols - 1);
                info->srWindow.Bottom = static_cast<SHORT>(rows - 1);
                return TRUE;
            });
    // [Pre-Assert確認_正常系] - GetConsoleScreenBufferInfo() が任意の回数呼び出されること。
    // [Pre-Assert手順] - 指定した幅と高さを返す。
#endif
    int frames = 0;
    ON_CALL(mock_stdio, fflush(_, _, _, stdout))
        .WillByDefault(
            [&frames](const char *, int, const char *, FILE *)
            {
                ++frames;
                return 0;
            });
    // [状態] - 画面更新の回数を記録する。

    // Act 1
    test_pinned_prompt_set_edit_line(screen, "\xE3");
    test_pinned_prompt_render(screen); // [手順] - 「ト」の先頭バイトだけで描画を試みる。
    test_pinned_prompt_set_edit_line(screen, "\xE3\x83");
    test_pinned_prompt_render(screen); // [手順] - 「ト」の 2 バイト目までで描画を試みる。

    // Assert 1
    EXPECT_EQ(0, frames); // [確認_正常系] - 不完全な UTF-8 を出力しないこと。

    // Act 2
    test_pinned_prompt_set_edit_line(screen, "\xE3\x83\x88");
    test_pinned_prompt_render(screen); // [手順] - 完成した「ト」を描画する。

    // Assert 2
    EXPECT_EQ(1, frames); // [確認_正常系] - 完成した文字を 1 回描画すること。

    // Act 3
    test_pinned_prompt_set_edit_line(screen, "\xE3"
                                             "ab");
    test_pinned_prompt_set_cursor(screen, 1U);
    test_pinned_prompt_render(screen); // [手順] - 行の途中に不完全な文字を挿入した状態で描画を試みる。

    // Assert 3
    EXPECT_EQ(1, frames); // [確認_正常系] - 行末が ASCII でもカーソル直前の文字が完成するまで描画しないこと。

    // Act 4
    test_pinned_prompt_set_edit_line(screen, "\xE3\x83\x88"
                                             "ab");
    test_pinned_prompt_set_cursor(screen, 3U);
    test_pinned_prompt_render(screen); // [手順] - 行途中で完成した「ト」を描画する。

    // Assert 4
    EXPECT_EQ(2, frames); // [確認_正常系] - 行途中で完成した文字を描画すること。
    EXPECT_STREQ("\xE3\x83\x88"
                 "ab",
                 test_pinned_prompt_edit_text(screen));
    // [確認_正常系] - 後続の文字列を保持すること。

    // Cleanup
    test_pinned_prompt_set_tty(screen, 0);
    cplat_pinned_prompt_dispose(screen);
}
INSTANTIATE_TEST_SUITE_P(dimensions, pinnedPromptResizeTest,
                         testing::Values(std::make_tuple(80, 24, 0), std::make_tuple(120, 24, 1),
                                         std::make_tuple(80, 40, 1), std::make_tuple(120, 40, 1),
                                         std::make_tuple(80, 2, 1), std::make_tuple(80, 1, 1)));
