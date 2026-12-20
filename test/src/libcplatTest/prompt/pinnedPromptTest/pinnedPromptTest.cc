#include <testfw.h>
#include "../promptTestLine.h"
#include <cplat/base/macro.h>
#include <cplat/base/platform.h>
#include <mock_cplat.h>
#include <mock_stdio.h>
#include <cplat/base/result.h>
#include <cplat/prompt/pinned_prompt.h>
#include <cplat/prompt/prompt_platform.h>

#include "pinned_prompt.inject.h"

#include <string>
#include <thread>
#include <vector>

using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::ReturnArg;

#include "pinnedPromptTestSupport.h"

// 固定プロンプトのステータス API が不正なハンドルを分類することの確認
TEST(pinnedPromptTest, status_apis_reject_null_screen)
{
    // Arrange

    // Pre-Assert

    // Act
    int enable_result = cplat_pinned_prompt_status_enable(
        nullptr, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP,
        1); // [手順] - screen に nullptr を指定して cplat_pinned_prompt_status_enable() を呼び出す。
    int set_result = cplat_pinned_prompt_status_set(
        nullptr, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP, CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT,
        "status"); // [手順] - screen に nullptr を指定して cplat_pinned_prompt_status_set() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_pinned_prompt_status_enable() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, enable_result);
    // [確認_異常系] - cplat_pinned_prompt_status_set() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, set_result);
}

// 非 TTY の readline が共通行入力の入力を返すことの確認
TEST(pinnedPromptTest, fallback_readline_strips_newline)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_read_line_result(CPLAT_OK, "answer");
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine output(32U);

    // Pre-Assert
    // (非 TTY 行入力は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int result =
        cplat_pinned_prompt_readline(screen, &output,
                                     nullptr); // [手順] - 非 TTY の状態で cplat_pinned_prompt_readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);         // [確認_正常系] - cplat_pinned_prompt_readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("answer", output.data); // [確認_正常系] - output が "answer" であること。

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 非 TTY の readline が EOF を返すことの確認
TEST(pinnedPromptTest, fallback_readline_reports_eof)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_read_line_result(CPLAT_ERR_EOF);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine output(8U, "stale");

    // Pre-Assert
    // (非 TTY 行入力は PinnedPromptPlatformMock が CPLAT_ERR_EOF を返す)

    // Act
    int result = cplat_pinned_prompt_readline(
        screen, &output,
        "prompt"); // [手順] - EOF を返す非 TTY の状態で cplat_pinned_prompt_readline() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_pinned_prompt_readline() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, result);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 非 TTY の readline が入力の上限超過を報告することの確認
TEST(pinnedPromptTest, fallback_readline_reports_limit_exceeded)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_read_line_sequence({{CPLAT_ERR_LIMIT_EXCEEDED, ""}, {CPLAT_OK, "\xef\xbb\xbfnext"}});
    cplat_pinned_prompt_options options = {};
    options.input.input_max_size = 8U;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(&options); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine output(8U, "stale");

    // Pre-Assert
    // (1 回目は上限超過、2 回目は BOM 付きの行を PinnedPromptPlatformMock が返す)

    // Act
    int actual_ret = cplat_pinned_prompt_readline(
        screen, &output,
        nullptr); // [手順] - 行が収まらない非 TTY の状態で cplat_pinned_prompt_readline() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_pinned_prompt_readline() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, actual_ret);
    EXPECT_STREQ("", output.data); // [確認_異常系] - output が "" であること。(上限超過時に出力先が空になることの確認)
    EXPECT_EQ(0U, output.len);     // [確認_異常系] - 上限超過時に長さを 0 にすること。

    // Act_2
    // [手順] - 次の行を読み取るために cplat_pinned_prompt_readline() を呼び出す。
    int next = cplat_pinned_prompt_readline(screen, &output, nullptr);

    // Assert_2
    EXPECT_EQ(CPLAT_OK, next);                     // [確認_正常系] - 上限ちょうどの行を取得できること。
    EXPECT_STREQ("\xef\xbb\xbfnext", output.data); // [確認_正常系] - 次の行を BOM から返すこと。
    EXPECT_EQ(7U, output.len);                     // [確認_正常系] - 終端を除いて 7 バイトであること。
    EXPECT_EQ(0U, output.lines_read);              // [確認_正常系] - 行数を更新しないこと。

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 固定プロンプトのステータス API が上下左右の有効な指定を処理することの確認
TEST(pinnedPromptTest, status_apis_accept_valid_positions_and_alignments)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert

    // Act
    int top_enable = cplat_pinned_prompt_status_enable(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP,
        1); // [手順] - 上部ステータスを有効にする指定で cplat_pinned_prompt_status_enable() を呼び出す。
    int bottom_disable = cplat_pinned_prompt_status_enable(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_BOTTOM,
        0); // [手順] - 下部ステータスを無効にする指定で cplat_pinned_prompt_status_enable() を呼び出す。
    int top_left = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP, CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT,
        "top"); // [手順] - 上部左側の内容を指定して cplat_pinned_prompt_status_set() を呼び出す。
    int top_right = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP, CPLAT_PINNED_PROMPT_STATUS_ALIGN_RIGHT,
        "right"); // [手順] - 上部右側の内容を指定して cplat_pinned_prompt_status_set() を呼び出す。
    int bottom_left = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_BOTTOM, CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT,
        "bottom"); // [手順] - 下部左側の内容を指定して cplat_pinned_prompt_status_set() を呼び出す。
    int bottom_right = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_BOTTOM, CPLAT_PINNED_PROMPT_STATUS_ALIGN_RIGHT,
        nullptr); // [手順] - 下部右側の内容に nullptr を指定して cplat_pinned_prompt_status_set() を呼び出す。

    // Assert
    // [確認_正常系] - 上部を有効にした cplat_pinned_prompt_status_enable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, top_enable);
    // [確認_正常系] - 下部を無効にした cplat_pinned_prompt_status_enable() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, bottom_disable);
    // [確認_正常系] - 上部左側を指定した cplat_pinned_prompt_status_set() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, top_left);
    // [確認_正常系] - 上部右側を指定した cplat_pinned_prompt_status_set() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, top_right);
    // [確認_正常系] - 下部左側を指定した cplat_pinned_prompt_status_set() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, bottom_left);
    // [確認_正常系] - 下部右側に nullptr を指定した cplat_pinned_prompt_status_set() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, bottom_right);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 非 TTY の初期値付き readline が、初期値を使わずに共通行入力の入力を返すことの確認
TEST(pinnedPromptTest, fallback_readline_with_initial_ignores_initial_text)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_read_line_result(CPLAT_OK, "piped");
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine output(32U);

    // Pre-Assert
    // (非 TTY 行入力は PinnedPromptPlatformMock が "piped" を返す)

    // Act
    int result = cplat_pinned_prompt_readline_with_initial(
        screen, &output, nullptr,
        "initial"); // [手順] - 初期値を指定し、非 TTY の状態で cplat_pinned_prompt_readline_with_initial() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_pinned_prompt_readline_with_initial() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - output が "piped" であること。(初期値ではなく prompt_platform_read_line() の入力が格納されたことの確認)
    EXPECT_STREQ("piped", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 初期値付き readline が、制御文字を含む初期値と不正な引数を入力の前に拒否することの確認
TEST(pinnedPromptTest, readline_with_initial_rejects_invalid_initial_text_and_arguments)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine output(32U, "stale");

    // Pre-Assert
    // [Pre-Assert確認_異常系] - prompt_platform_read_line() が呼び出されないこと。
    EXPECT_CALL(platform.mock(), prompt_platform_read_line(_, _, _)).Times(0);

    // Act
    int actual_ret_control = cplat_pinned_prompt_readline_with_initial(
        screen, &output, nullptr,
        "a\tb"); // [手順] - タブを含む初期値を指定して cplat_pinned_prompt_readline_with_initial() を呼び出す。
    int actual_ret_screen = cplat_pinned_prompt_readline_with_initial(
        nullptr, &output, nullptr,
        "a"); // [手順] - ハンドルに nullptr を指定して cplat_pinned_prompt_readline_with_initial() を呼び出す。
    int actual_ret_buf = cplat_pinned_prompt_readline_with_initial(
        screen, nullptr, nullptr,
        "a"); // [手順] - 出力先に nullptr を指定して cplat_pinned_prompt_readline_with_initial() を呼び出す。

    // Assert
    // [確認_異常系] - 制御文字を含む初期値を指定した cplat_pinned_prompt_readline_with_initial() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_control);
    EXPECT_STREQ("", output.data); // [確認_異常系] - output が "" であること。(拒否時に出力先が空になることの確認)
    // [確認_異常系] - ハンドルに nullptr を指定した cplat_pinned_prompt_readline_with_initial() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_screen);
    // [確認_異常系] - 出力先に nullptr を指定した cplat_pinned_prompt_readline_with_initial() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_buf);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#if defined(PLATFORM_LINUX)

// TTY の readline が通常文字を受け取り Enter で入力を確定することの確認
TEST(pinnedPromptTest, tty_readline_accepts_character_and_enter)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    platform.set_input_bytes("a\n");
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine output(16U);

    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int result = cplat_pinned_prompt_readline(
        screen, &output,
        "prompt> "); // [手順] - 文字 a と Enter の入力がある TTY の状態で cplat_pinned_prompt_readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_pinned_prompt_readline() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - output が "a" であること。(文字 a と Enter で確定した入力であることの確認)
    EXPECT_STREQ("a", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY の readline が Ctrl-C をキャンセルとして返すことの確認
TEST(pinnedPromptTest, tty_readline_reports_canceled_on_ctrl_c)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    const unsigned char cancel = 0x03U;
    platform.set_input_bytes(&cancel, 1U);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine output(16U, "stale");

    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int result = cplat_pinned_prompt_readline(
        screen, &output,
        "prompt> "); // [手順] - Ctrl-C の入力がある TTY の状態で cplat_pinned_prompt_readline() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_pinned_prompt_readline() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED, result);
    // [確認_異常系] - output が "" であること。(Ctrl-C でキャンセルされたとき出力が空になることの確認)
    EXPECT_STREQ("", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 端末入力の各キー表現が内部キーへ分類されることの確認
TEST(pinnedPromptTest, read_key_classifies_control_and_escape_sequences)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    const unsigned char raw_input[] = {'A', '\n', 0x7FU, 0x01U, 0x80U, 0x1BU, 0x1BU, 'x', 0x1BU, '[', 'A',   0x1BU,
                                       '[', 'B',  0x1BU, '[',   'C',   0x1BU, '[',   'D', 0x1BU, '[', 'H',   0x1BU,
                                       '[', 'F',  0x1BU, '[',   '1',   '~',   0x1BU, '[', '3',   '~', 0x1BU, '[',
                                       '4', '~',  0x1BU, '[',   '1',   'x',   0x1BU, '[', 'Z'};
    std::vector<int> input;
    for (unsigned char ch : raw_input)
    {
        input.push_back(static_cast<int>(ch));
    }
    input.push_back(PROMPT_PLATFORM_RESIZE);
    input.push_back(PROMPT_PLATFORM_EOF);
    platform.set_input_results(input);
    platform.set_read_char_nb_timeout_at(1U);
    int ch = -1;

    // Pre-Assert
    // (初回の短時間待機だけ TIMEOUT を返し、それ以外は input を順に返す)

    // Act
    int char_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - ASCII 文字の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int char_value = ch;
    int enter_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 改行の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int backspace_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - DEL の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int control_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 制御文字の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int high_bit_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 8 ビット文字の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int clear_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 単独の ESC の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int unknown_escape_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 未知の ESC 文字列の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int up_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 上矢印の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int down_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 下矢印の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int right_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 右矢印の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int left_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 左矢印の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int home_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - Home の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int end_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - End の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int home_tilde_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - "\x1B[1~" の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int delete_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - "\x1B[3~" の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int end_tilde_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - "\x1B[4~" の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int invalid_tilde_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 不正な終端の入力がある状態で test_pinned_prompt_read_key() を呼び出す。
    int invalid_csi_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - 未知の CSI の入力がある状態で test_pinned_prompt_read_key() を呼び出す。

    int resize_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - リサイズ通知がある状態で test_pinned_prompt_read_key() を呼び出す。
    int eof_key = test_pinned_prompt_read_key(
        screen, &ch); // [手順] - EOF の入力がある状態で test_pinned_prompt_read_key() を呼び出す。

    // Assert
    // [確認_正常系] - ASCII 文字の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_CHAR であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_CHAR, char_key);
    // [確認_正常系] - 改行の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_ENTER であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_ENTER, enter_key);
    // [確認_正常系] - DEL の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_BACKSPACE であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_BACKSPACE, backspace_key);
    // [確認_異常系] - 制御文字の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, control_key);
    // [確認_正常系] - 8 ビット文字の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_CHAR であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_CHAR, high_bit_key);
    // [確認_正常系] - 単独の ESC の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_CLEAR であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_CLEAR, clear_key);
    // [確認_異常系] - 未知の ESC の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, unknown_escape_key);
    // [確認_正常系] - 上矢印の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UP であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UP, up_key);
    // [確認_正常系] - 下矢印の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_DOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_DOWN, down_key);
    // [確認_正常系] - 右矢印の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_RIGHT であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_RIGHT, right_key);
    // [確認_正常系] - 左矢印の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_LEFT であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_LEFT, left_key);
    // [確認_正常系] - Home の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_HOME であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_HOME, home_key);
    // [確認_正常系] - End の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_END であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_END, end_key);
    // [確認_正常系] - ESC [ 1 ~ の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_HOME であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_HOME, home_tilde_key);
    // [確認_正常系] - ESC [ 3 ~ の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_DELETE であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_DELETE, delete_key);
    // [確認_正常系] - ESC [ 4 ~ の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_END であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_END, end_tilde_key);
    // [確認_異常系] - 不正な終端の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, invalid_tilde_key);
    // [確認_異常系] - 未知の CSI の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_UNKNOWN であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_UNKNOWN, invalid_csi_key);
    // [確認_正常系] - char_value が 'A' であること。(読み取った文字が A であることの確認)
    EXPECT_EQ(char_value, static_cast<int>('A'));
    // [確認_正常系] - リサイズ通知の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_RESIZE であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_RESIZE, resize_key);
    // [確認_正常系] - EOF の test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_EOF であること。
    EXPECT_EQ(TEST_PINNED_PROMPT_KEY_EOF, eof_key);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 行編集 static 関数が UTF-8 境界とカーソル エンドポイントを処理することの確認
TEST(pinnedPromptTest, edit_helpers_update_line_at_boundaries)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert

    // Act
    test_pinned_prompt_set_edit_line(
        screen, "ab"); // [手順] - ASCII の編集行を指定して test_pinned_prompt_set_edit_line() を呼び出す。
    test_pinned_prompt_insert_byte(screen, 'X'); // [手順] - X を指定して test_pinned_prompt_insert_byte() を呼び出す。
    test_pinned_prompt_backspace(
        screen); // [手順] - 編集行末尾に X がある状態で test_pinned_prompt_backspace() を呼び出す。
    test_pinned_prompt_set_edit_line(
        screen, "ab"); // [手順] - 削除対象を持つ編集行を指定して test_pinned_prompt_set_edit_line() を呼び出す。
    test_pinned_prompt_set_cursor(screen,
                                  1U); // [手順] - b の直前の位置を指定して test_pinned_prompt_set_cursor() を呼び出す。
    test_pinned_prompt_delete(
        screen); // [手順] - カーソルが b の直前にある状態で test_pinned_prompt_delete() を呼び出す。
    test_pinned_prompt_backspace(
        screen); // [手順] - カーソルが先頭にある状態で test_pinned_prompt_backspace() を呼び出す。
    test_pinned_prompt_set_edit_line(
        screen, "\xE6\x97\xA5"); // [手順] - UTF-8 の編集行を指定して test_pinned_prompt_set_edit_line() を呼び出す。
    test_pinned_prompt_backspace(
        screen); // [手順] - 編集行が UTF-8 文字の状態で test_pinned_prompt_backspace() を呼び出す。
    test_pinned_prompt_delete(
        screen); // [手順] - カーソルが編集行末尾にある状態で test_pinned_prompt_delete() を呼び出す。

    // Assert
    // [確認_正常系] - test_pinned_prompt_edit_length() の戻り値が 0 であること。(編集操作の後に編集行が空であることの確認)
    EXPECT_EQ(0U, test_pinned_prompt_edit_length(screen));
    // [確認_正常系] - test_pinned_prompt_edit_text() の戻り値が "" であること。(編集操作の後に編集行が空であることの確認)
    EXPECT_STREQ("", test_pinned_prompt_edit_text(screen));

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

    #if defined(PLATFORM_LINUX)

// TTY 描画がステータス領域、区切り線、入力カーソルを描画することの確認
TEST(pinnedPromptTest, render_handles_status_regions_and_empty_layout)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_size(24, 8);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert
    // (端末サイズは PinnedPromptPlatformMock が 24x8 を返す)

    // Act
    test_pinned_prompt_render_state(
        screen, 1, 1, 1, 1, "P> ", "abc", "TOP", "RIGHT", "BOTTOM",
        "BR"); // [手順] - 上下ステータスと入力行を指定して test_pinned_prompt_render_state() を呼び出す。
    test_pinned_prompt_render(
        screen); // [手順] - ステータス領域を含む TTY の状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_render(
        screen); // [手順] - status_dirty が解除された状態で test_pinned_prompt_render() を呼び出す。
    test_pinned_prompt_render_state(
        screen, 1, 1, 1, 1, "", "", nullptr, nullptr, nullptr,
        nullptr); // [手順] - 空のプロンプトとステータスを指定して test_pinned_prompt_render_state() を呼び出す。
    test_pinned_prompt_render(screen); // [手順] - 空状態で test_pinned_prompt_render() を呼び出す。

    // Assert
    // [確認_正常系] - test_pinned_prompt_edit_text() の戻り値が "" であること。(空のプロンプトを描画した後も編集行が空であることの確認)
    EXPECT_STREQ("", test_pinned_prompt_edit_text(screen));

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY の編集操作と同一呼び出し元の履歴参照が入力結果へ反映されることの確認
TEST(pinnedPromptTest, tty_readline_handles_editing_and_history)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    const unsigned char input[] = {'a',   'b', 0x1BU, '[',   'D', 0x7FU, 'c',   0x1BU, '[', '3',   '~', '\n', 'd', '\n',
                                   0x1BU, '[', 'A',   0x1BU, '[', 'A',   0x1BU, '[',   'B', 0x1BU, '[', 'B',  '\n'};
    platform.set_input_bytes(input, sizeof(input));
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine first_output(16U);
    PromptTestLine second_output(16U);
    PromptTestLine third_output(16U);

    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int first_result = cplat_pinned_prompt_readline_at(
        screen, &first_output, "", "history.c",
        10); // [手順] - 編集キーを含む最初の入力がある状態で cplat_pinned_prompt_readline_at() を呼び出す。
    int second_result = cplat_pinned_prompt_readline_at(
        screen, &second_output, "", "history.c",
        10); // [手順] - 2 件目の入力を同じ呼び出し位置の履歴へ追加する状態で cplat_pinned_prompt_readline_at() を呼び出す。
    int third_result = cplat_pinned_prompt_readline_at(
        screen, &third_output, "", "history.c",
        10); // [手順] - 上下キーで履歴を参照する入力がある状態で cplat_pinned_prompt_readline_at() を呼び出す。

    // Assert
    // [確認_正常系] - 1 件目の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, first_result);
    // [確認_正常系] - first_output が "c" であること。(編集後の 1 件目の入力であることの確認)
    EXPECT_STREQ("c", first_output.data);
    // [確認_正常系] - 2 件目の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_result);
    EXPECT_STREQ("d", second_output.data); // [確認_正常系] - second_output が "d" であること。
    // [確認_正常系] - 履歴参照後の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, third_result);
    // [確認_正常系] - third_output が "" であること。(履歴の末尾から下へ移動すると保存行へ戻ったことの確認)
    EXPECT_STREQ("", third_output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY のリサイズ通知が readline の再描画後に入力を継続することの確認
TEST(pinnedPromptTest, tty_readline_continues_after_resize)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    const int inputs[] = {PROMPT_PLATFORM_RESIZE, '\n'};
    platform.set_input_results(inputs, 2U);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine output(8U);

    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int result = cplat_pinned_prompt_readline(
        screen, &output,
        ""); // [手順] - リサイズ通知後に Enter の入力がある状態で cplat_pinned_prompt_readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);   // [確認_正常系] - cplat_pinned_prompt_readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("", output.data); // [確認_正常系] - output が "" であること。(リサイズ後に確定した入力が空であることの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

    #endif /* PLATFORM_LINUX */

// 固定プロンプトの履歴補助関数が空状態と重複入力を処理することの確認
TEST(pinnedPromptTest, history_helpers_cover_empty_and_duplicate_entries)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert

    // Act
    test_pinned_prompt_history_edge_cases(
        screen); // [手順] - 空履歴、重複履歴、履歴移動の境界の状態で test_pinned_prompt_history_edge_cases() を呼び出す。

    // Assert
    // [確認_正常系] - test_pinned_prompt_edit_text() の戻り値が "same" であること。(履歴から復元した入力であることの確認)
    EXPECT_STREQ("same", test_pinned_prompt_edit_text(screen));

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 固定プロンプトの出力準備が非 TTY と表示中 TTY を処理することの確認
TEST(pinnedPromptTest, prepare_output_handles_tty_visibility)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_size(40, 8);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。

    // Pre-Assert
    // (端末サイズは PinnedPromptPlatformMock が 40x8 を返す)

    // Act
    test_pinned_prompt_set_tty(screen, 0); // [手順] - 非 TTY を指定して test_pinned_prompt_set_tty() を呼び出す。
    test_pinned_prompt_prepare_output(
        screen); // [手順] - 非 TTY の状態で test_pinned_prompt_prepare_output() を呼び出す。
    test_pinned_prompt_render_state(
        screen, 1, 1, 0, 0, "P> ", "text", nullptr, nullptr, nullptr,
        nullptr); // [手順] - 表示中の TTY 状態を指定して test_pinned_prompt_render_state() を呼び出す。
    test_pinned_prompt_prepare_output(
        screen); // [手順] - 表示中の TTY の状態で test_pinned_prompt_prepare_output() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(非 TTY と表示中の TTY の出力準備が完了したことの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

    #endif /* PLATFORM_LINUX */

// 書き込み API が引数、ストリーム、短い書き込みを分類することの確認
TEST(pinnedPromptTest, write_and_printf_handle_arguments_and_short_write)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    NiceMock<Mock_stdio> mock_stdio;
    const char data[] = "abc";
    size_t written = 99U;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fwrite() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - fwrite() から 1 回目は 2 バイト、以降は要求サイズを返す。
    EXPECT_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _)).WillOnce(Return(2U)).WillRepeatedly(ReturnArg<5>());

    // Act
    int invalid_screen = cplat_pinned_prompt_write(
        nullptr, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, data, 3U,
        &written); // [手順] - ハンドルに nullptr を指定して cplat_pinned_prompt_write() を呼び出す。
    int invalid_data = cplat_pinned_prompt_write(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, nullptr, 1U,
        &written); // [手順] - データに nullptr、サイズに正の値を指定して cplat_pinned_prompt_write() を呼び出す。
    int short_result = cplat_pinned_prompt_write(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, data, 3U,
        &written); // [手順] - 標準出力で短い書き込みになる状態で cplat_pinned_prompt_write() を呼び出す。
    int stdout_result =
        cplat_pinned_prompt_write(screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, data, 3U,
                                  &written); // [手順] - 標準出力を指定して cplat_pinned_prompt_write() を呼び出す。
    int stderr_result =
        cplat_pinned_prompt_write(screen, CPLAT_PINNED_PROMPT_CHANNEL_STDERR, data, 3U,
                                  &written); // [手順] - 標準エラーを指定して cplat_pinned_prompt_write() を呼び出す。
    int empty_result = cplat_pinned_prompt_write(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, nullptr, 0U,
        &written); // [手順] - データに nullptr、サイズに 0 を指定して cplat_pinned_prompt_write() を呼び出す。
    int printf_result =
        cplat_pinned_prompt_printf(screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, "%s-%d", "value",
                                   7); // [手順] - 書式付き文字列を指定して cplat_pinned_prompt_printf() を呼び出す。
    int null_fmt_result = cplat_pinned_prompt_printf(
        screen, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT,
        nullptr); // [手順] - 書式に nullptr を指定して cplat_pinned_prompt_printf() を呼び出す。
    int null_printf_result = cplat_pinned_prompt_printf(
        nullptr, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT,
        "x"); // [手順] - ハンドルに nullptr を指定して cplat_pinned_prompt_printf() を呼び出す。

    // Assert
    // [確認_異常系] - nullptr ハンドルの cplat_pinned_prompt_write() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_screen);
    // [確認_異常系] - nullptr データの cplat_pinned_prompt_write() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_data);
    // [確認_異常系] - 短い書き込みの cplat_pinned_prompt_write() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, short_result);
    // [確認_正常系] - 標準出力への全量の cplat_pinned_prompt_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, stdout_result);
    // [確認_正常系] - 標準エラーへの全量の cplat_pinned_prompt_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, stderr_result);
    // [確認_正常系] - サイズ 0 の cplat_pinned_prompt_write() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, empty_result);
    // [確認_正常系] - 書式付きの cplat_pinned_prompt_printf() の戻り値が 7 であること。(書式 "value-7" の 7 バイトを書き込んだことの確認)
    EXPECT_EQ(7, printf_result);
    // [確認_正常系] - nullptr 書式の cplat_pinned_prompt_printf() の戻り値が 0 であること。(空文字列を書き込んだことの確認)
    EXPECT_EQ(0, null_fmt_result);
    // [確認_異常系] - nullptr ハンドルの cplat_pinned_prompt_printf() の戻り値が -1 であること。
    EXPECT_EQ(-1, null_printf_result);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 書式付き readline がプロンプトを生成して fallback 入力へ渡すことの確認
TEST(pinnedPromptTest, readline_fmt_formats_and_accepts_null_format)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_read_line_sequence({{CPLAT_OK, "first"}, {CPLAT_OK, "second"}});
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);
    PromptTestLine first_output(16U);
    PromptTestLine second_output(16U);

    // Pre-Assert
    // (非 TTY 行入力は PinnedPromptPlatformMock が "first", "second" を順に返す)

    // Act
    int formatted_result =
        cplat_pinned_prompt_readline_fmt(screen, &first_output, "%s-%d", "p",
                                         3); // [手順] - 書式を指定して cplat_pinned_prompt_readline_fmt() を呼び出す。
    int null_format_result = cplat_pinned_prompt_readline_fmt(
        screen, &second_output,
        nullptr); // [手順] - 書式に nullptr を指定して cplat_pinned_prompt_readline_fmt() を呼び出す。
    PromptTestLine invalid_output(8U, "stale");
    int null_screen_result = cplat_pinned_prompt_readline_fmt_at(
        nullptr, &invalid_output, "file", 1, "%s",
        "x"); // [手順] - ハンドルに nullptr を指定して cplat_pinned_prompt_readline_fmt_at() を呼び出す。

    // Assert
    // [確認_正常系] - 書式付きの cplat_pinned_prompt_readline_fmt() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, formatted_result);
    EXPECT_STREQ("first", first_output.data); // [確認_正常系] - first_output が "first" であること。
    // [確認_正常系] - nullptr 書式の cplat_pinned_prompt_readline_fmt() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, null_format_result);
    EXPECT_STREQ("second", second_output.data); // [確認_正常系] - second_output が "second" であること。
    // [確認_異常系] - nullptr ハンドルの cplat_pinned_prompt_readline_fmt_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_screen_result);
    EXPECT_STREQ("", invalid_output.data); // [確認_異常系] - 以前の入力が残らないこと。

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// ステータス API が不正な位置と配置を拒否することの確認
TEST(pinnedPromptTest, status_apis_reject_invalid_position_and_alignment)
{
    // Arrange
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    int invalid_position_value = 99;
    int invalid_align_value = 99;
    const cplat_pinned_prompt_status_position invalid_position =
        static_cast<cplat_pinned_prompt_status_position>(invalid_position_value);
    const cplat_pinned_prompt_status_align invalid_align =
        static_cast<cplat_pinned_prompt_status_align>(invalid_align_value);

    // Pre-Assert

    // Act
    int invalid_enable = cplat_pinned_prompt_status_enable(
        screen, invalid_position, 1); // [手順] - 不正な位置を指定して cplat_pinned_prompt_status_enable() を呼び出す。
    int invalid_top_align = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_TOP, invalid_align,
        "x"); // [手順] - 上部と不正な配置を指定して cplat_pinned_prompt_status_set() を呼び出す。
    int invalid_bottom_align = cplat_pinned_prompt_status_set(
        screen, CPLAT_PINNED_PROMPT_STATUS_POSITION_BOTTOM, invalid_align,
        "x"); // [手順] - 下部と不正な配置を指定して cplat_pinned_prompt_status_set() を呼び出す。
    int invalid_set_position = cplat_pinned_prompt_status_set(
        screen, invalid_position, CPLAT_PINNED_PROMPT_STATUS_ALIGN_LEFT,
        "x"); // [手順] - 不正な位置を指定して cplat_pinned_prompt_status_set() を呼び出す。

    // Assert
    // [確認_異常系] - 不正な位置の cplat_pinned_prompt_status_enable() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_enable);
    // [確認_異常系] - 上部の不正な配置の cplat_pinned_prompt_status_set() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_top_align);
    // [確認_異常系] - 下部の不正な配置の cplat_pinned_prompt_status_set() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_bottom_align);
    // [確認_異常系] - 不正な位置の cplat_pinned_prompt_status_set() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_set_position);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#if defined(PLATFORM_LINUX)

// TTY の初期値付き readline で、初期値のまま Enter を押すと初期値が返ることの確認
TEST(pinnedPromptTest, tty_readline_with_initial_returns_initial_text_on_enter)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    platform.set_input_bytes("\n");
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine output(32U);

    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int result = cplat_pinned_prompt_readline_with_initial(
        screen, &output, "prompt> ",
        "edit 1 abc"); // [手順] - 初期値を指定して cplat_pinned_prompt_readline_with_initial() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_pinned_prompt_readline_with_initial() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - output が "edit 1 abc" であること。(初期値がそのまま確定したことの確認)
    EXPECT_STREQ("edit 1 abc", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY の初期値付き readline で、末尾のカーソルから初期値を編集できることの確認
TEST(pinnedPromptTest, tty_readline_with_initial_allows_editing_from_end)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    platform.set_input_bytes("\x7F-3\n");
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine output(32U);

    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)

    // Act
    int result = cplat_pinned_prompt_readline_with_initial(
        screen, &output, "prompt> ",
        "arg.priority < 0"); // [手順] - 初期値を指定して cplat_pinned_prompt_readline_with_initial() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_pinned_prompt_readline_with_initial() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - output が "arg.priority < -3" であること。(末尾の 0 が削除され、-3 が追加されたことの確認)
    EXPECT_STREQ("arg.priority < -3", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY の初期値付き readline で、履歴をさかのぼって戻ると初期値へ戻ることの確認
TEST(pinnedPromptTest, tty_readline_with_initial_restores_initial_text_after_history)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine first_output(32U);
    PromptTestLine output(32U);

    platform.set_input_bytes("first\n");
    // [状態] - "first" を履歴へ登録する。
    // [状態確認] - cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_pinned_prompt_readline_at(screen, &first_output, "", "history.c", 1));

    // Pre-Assert
    platform.set_input_bytes("\x1B[A\x1B[B\n");

    // Act
    int result = cplat_pinned_prompt_readline_with_initial_at(
        screen, &output, "", "initial", "history.c",
        1); // [手順] - 同じ呼び出し元の履歴を持つ状態で初期値を指定して cplat_pinned_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_pinned_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - output が "initial" であること。(履歴を移動した後に退避した初期値へ戻ったことの確認)
    EXPECT_STREQ("initial", output.data);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY の初期値付き readline で、初期値のための編集バッファーの拡張に失敗した場合にメモリ不足を返すことの確認
TEST(pinnedPromptTest, tty_readline_with_initial_reports_out_of_memory_when_edit_buffer_expansion_fails)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr); // [状態] - ハンドルを用意する。
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    PromptTestLine first_output(32U);
    PromptTestLine output(32U, "stale");
    std::string long_initial(300U, 'i'); // [状態] - 編集バッファーの初期容量を超える長さの初期値を用意する。

    platform.set_input_bytes("x\n");
    // [状態] - 同じ呼び出し位置で履歴のコンテキストを確保する。
    // [状態確認] - cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_pinned_prompt_readline_at(screen, &first_output, "", "alloc.c", 1));

    // Pre-Assert
    platform.set_input_bytes("\n");
    // [Pre-Assert確認_異常系] - cplat_realloc() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から nullptr を返す。
    EXPECT_CALL(platform.mock(), cplat_realloc(_, _, _)).WillOnce(Return(nullptr));

    // Act
    int result = cplat_pinned_prompt_readline_with_initial_at(
        screen, &output, "", long_initial.c_str(), "alloc.c",
        1); // [手順] - 長い初期値を指定して cplat_pinned_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_pinned_prompt_readline_with_initial_at() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, result);
    EXPECT_STREQ("", output.data); // [確認_異常系] - output が "" であること。(メモリ不足のとき出力先が空になることの確認)

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// 固定プロンプトの補完登録で NULL を拒否し、登録解除後は呼ばないことの確認
TEST(pinnedPromptTest, completion_set_rejects_null_and_unregisters)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);
    platform.set_input_bytes("s\t\r");
    auto *screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, screen); // [状態確認] - ハンドルを生成できること。
    test_pinned_prompt_set_tty(screen, 1);
    int calls = 0;
    PromptTestLine output(16U);
    cplat_pinned_prompt_completion_set(screen, pinned_completion, &calls);
    // Pre-Assert
    // (端末操作と入力列は PinnedPromptPlatformMock が mock_cplat の ON_CALL で供給する)
    // Act
    int invalid = cplat_pinned_prompt_completion_set(nullptr, nullptr, nullptr); // [手順] - NULL ハンドルへ登録する。
    int cleared = cplat_pinned_prompt_completion_set(screen, nullptr, nullptr);  // [手順] - 登録を解除する。
    int result = cplat_pinned_prompt_readline(screen, &output, "");              // [手順] - 解除後に入力する。
    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid); // [確認_異常系] - NULL ハンドルを拒否すること。
    EXPECT_EQ(CPLAT_OK, cleared);                   // [確認_正常系] - 解除が成功すること。
    EXPECT_EQ(CPLAT_OK, result);                    // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s", output.data);                 // [確認_正常系] - Tab で入力を変えないこと。
    EXPECT_EQ(0, calls);                            // [確認_正常系] - 解除後は呼び出さないこと。
    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#endif /* PLATFORM_LINUX */

// 中止 API の NULL 検証と中止用状態初期化の失敗時にハンドル生成が失敗することの確認
TEST(pinnedPromptTest, stop_input_rejects_null_and_create_cleans_up_on_init_failure)
{
    // Arrange
    PinnedPromptPlatformMock platform;

    // [確認_異常系] - nullptr を指定した cplat_pinned_prompt_stop_input() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, cplat_pinned_prompt_stop_input(nullptr));

    platform.set_init_result(-1);
    // [確認_異常系] - cplat_pinned_prompt_create() の戻り値が nullptr であること。(中止用状態の初期化失敗でハンドル生成が失敗することの確認)
    EXPECT_EQ(nullptr, cplat_pinned_prompt_create(nullptr));
}

// ESC 追加入力待ちを含む入力中止で空出力・履歴非登録・キー分類を保つことの確認
TEST(pinnedPromptTest, stop_input_cancels_escape_waits_without_registering_history)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 1);
    platform.set_raw_results(0, 0);

    // 1 回目: 正常入力を履歴へ登録する
    const int saved_input[] = {'s', 'a', 'v', 'e', 'd', '\n'};
    PromptTestLine output(32U, "stale");
    platform.set_input_results(saved_input, CPLAT_COUNTOF(saved_input));
    // [状態確認] - cplat_pinned_prompt_readline_at() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_pinned_prompt_readline_at(screen, &output, "", "stop-history.c", 1));
    ASSERT_STREQ("saved", output.data); // [状態確認] - output が "saved" であること。
    const int initial_history = test_pinned_prompt_history_count(screen);
    EXPECT_EQ(1, initial_history); // [状態確認] - initial_history が 1 であること。

    // 2 回目: 編集途中かつ ESC シーケンス待機中の中止で空文字になり、履歴を増やさないこと
    const int canceled_escape[] = {'x', 0x1B, '[', PROMPT_PLATFORM_CANCELED};
    platform.set_input_results(canceled_escape, CPLAT_COUNTOF(canceled_escape));
    // [確認_正常系] - 中止後の cplat_pinned_prompt_readline_at() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_EQ(CPLAT_ERR_CANCELED,
              cplat_pinned_prompt_readline_at(screen, &output, "", "stop-history.c", 1));
    EXPECT_STREQ("", output.data); // [確認_正常系] - output が "" であること。
    // [確認_正常系] - test_pinned_prompt_history_count() の戻り値が initial_history と一致すること。(中止した入力が履歴を増やさないことの確認)
    EXPECT_EQ(initial_history, test_pinned_prompt_history_count(screen));

    // read_key 単体でもすべての待機段階の中止を KEY_CANCELED へ分類すること
    const int key_cases[] = {PROMPT_PLATFORM_CANCELED,
                             0x1B,
                             PROMPT_PLATFORM_CANCELED,
                             0x1B,
                             '[',
                             PROMPT_PLATFORM_CANCELED,
                             0x1B,
                             '[',
                             '1',
                             PROMPT_PLATFORM_CANCELED,
                             0x1B,
                             '[',
                             '3',
                             PROMPT_PLATFORM_CANCELED,
                             0x1B,
                             '[',
                             '4',
                             PROMPT_PLATFORM_CANCELED};
    platform.set_input_results(key_cases, CPLAT_COUNTOF(key_cases));

    for (int i = 0; i < 6; ++i)
    {
        int ch = 0;
        // [確認_正常系 回数=6] - test_pinned_prompt_read_key() の戻り値が TEST_PINNED_PROMPT_KEY_CANCELED であること。
        EXPECT_EQ(TEST_PINNED_PROMPT_KEY_CANCELED, test_pinned_prompt_read_key(screen, &ch));
    }

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

#if defined(PLATFORM_LINUX)
// 別スレッドからの停止要求が描画ミューテックス非依存で永続中止を返すことの確認
// (実パイプを使った非 TTY 部分行の解除と stdin 非クローズは promptLinuxTest で確認する)
TEST(pinnedPromptTest, stop_input_unblocks_cross_thread_partial_line_without_closing_stdin_or_deadlocking)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    cplat_pinned_prompt *screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, screen); // [状態確認] - screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(screen, 0);

    // Pre-Assert

    // Act
    // 描画ミューテックス保持中でも別スレッドの stop_input がデッドロックしないこと
    test_pinned_prompt_lock(screen);
    int stop_first = CPLAT_ERR_UNKNOWN;
    int stop_second = CPLAT_ERR_UNKNOWN;
    std::thread stopper(
        [&]()
        {
            stop_first = cplat_pinned_prompt_stop_input(screen);
            stop_second = cplat_pinned_prompt_stop_input(screen);
        });
    stopper.join();
    test_pinned_prompt_unlock(screen);

    // Assert
    // [確認_正常系] - stop_first が CPLAT_OK であること。(描画ミューテックス保持中でも停止要求が成功することの確認)
    EXPECT_EQ(CPLAT_OK, stop_first);
    // [確認_正常系] - stop_second が CPLAT_OK であること。(2 回目の停止要求も成功することの確認)
    EXPECT_EQ(CPLAT_OK, stop_second);

    // Pre-Assert_2
    // 入力前に中止済みのハンドルは待機せず永続中止を返すこと
    // [Pre-Assert確認_正常系] - prompt_platform_read_line() が呼び出されないこと。(中止済みのハンドルでは待機しないことの確認)
    EXPECT_CALL(platform.mock(), prompt_platform_read_line(_, _, _)).Times(0);

    // Act_2
    PromptTestLine out(32U, "stale");
    // [手順] - 中止済みのハンドルを指定して cplat_pinned_prompt_readline() を呼び出す。
    int first_read = cplat_pinned_prompt_readline(screen, &out, nullptr);
    // [手順] - 同じ中止済みのハンドルを指定して cplat_pinned_prompt_readline() を再度呼び出す。
    int second_read = cplat_pinned_prompt_readline(screen, &out, nullptr);

    // Assert_2
    // [確認_正常系] - 中止済みのハンドルに対する cplat_pinned_prompt_readline() の戻り値が CPLAT_ERR_CANCELED であること。(待機せず中止を返すことの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, first_read);
    EXPECT_STREQ("", out.data); // [確認_正常系] - out.data が "" であること。
    // [確認_正常系] - 再度呼び出した cplat_pinned_prompt_readline() の戻り値が CPLAT_ERR_CANCELED であること。(中止が永続することの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, second_read);

    // Cleanup
    cplat_pinned_prompt_dispose(screen);
}

// TTY 編集・ESC 待機の中止で履歴非登録となり、端末復元失敗が中止より優先されることの確認
// (実入力 FD と別スレッドを使った解除は promptLinuxTest で確認する)
TEST(pinnedPromptTest, stop_input_unblocks_real_fd_tty_escape_wait_and_prioritizes_restore_failure)
{
    // Arrange
    PinnedPromptPlatformMock platform;
    platform.set_is_tty(1);
    platform.set_size(80, 24);

    // 1 回目: TTY モードで "a\x1b" 消費後に中止され、CANCELED・空出力・履歴非登録を確認
    platform.set_raw_results(0, 0);
    const int esc_inputs[] = {'a', 0x1B, PROMPT_PLATFORM_CANCELED};
    platform.set_input_results(esc_inputs, CPLAT_COUNTOF(esc_inputs));
    cplat_pinned_prompt *esc_screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, esc_screen); // [状態確認] - esc_screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(esc_screen, 1);

    PromptTestLine esc_out(32U, "stale");
    int esc_ret = cplat_pinned_prompt_readline_at(esc_screen, &esc_out, "", "real-fd-tty.c", 1);

    // [確認_正常系] - esc_ret が CPLAT_ERR_CANCELED であること。(ESC 追加入力待ちが中止されることの確認)
    EXPECT_EQ(CPLAT_ERR_CANCELED, esc_ret);
    EXPECT_STREQ("", esc_out.data); // [確認_正常系] - esc_out が "" であること。
    // [確認_正常系] - test_pinned_prompt_history_entry_count() の戻り値が 0 であること。(中止した入力が履歴に登録されないことの確認)
    EXPECT_EQ(0, test_pinned_prompt_history_entry_count(esc_screen));
    cplat_pinned_prompt_dispose(esc_screen);

    // 2 回目: TTY モードで中止されても、raw 復元失敗時は CPLAT_ERR_UNKNOWN を優先すること
    platform.set_raw_results(0, -1);
    const int restore_inputs[] = {'b', PROMPT_PLATFORM_CANCELED};
    platform.set_input_results(restore_inputs, CPLAT_COUNTOF(restore_inputs));
    cplat_pinned_prompt *restore_screen = cplat_pinned_prompt_create(nullptr);
    ASSERT_NE(nullptr, restore_screen); // [状態確認] - restore_screen が nullptr 以外であること。
    test_pinned_prompt_set_tty(restore_screen, 1);

    PromptTestLine restore_out(32U, "stale");
    int restore_ret = cplat_pinned_prompt_readline(restore_screen, &restore_out, "");

    // [確認_正常系] - restore_ret が CPLAT_ERR_UNKNOWN であること。(端末設定の復元失敗が中止より優先されることの確認)
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, restore_ret);
    EXPECT_STREQ("", restore_out.data); // [確認_正常系] - restore_out が "" であること。
    cplat_pinned_prompt_dispose(restore_screen);
}
#endif
