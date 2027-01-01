#include <testfw.h>
#include "../promptTestLine.h"
#include <mock_cplat.h>
#include <mock_stdio.h>
#include <cplat/base/result.h>
#include <cplat/prompt/prompt.h>
#include "../../../../../prod/libsrc/cplat/prompt/prompt_state.h"

#include <cstring>
#include <string>
#include <vector>

#include "promptPlatformFake.h"

class promptTest : public Test
{
  protected:
    cplat_prompt *prompt_ = nullptr;

    // [サブ手順 名前=promptTest.SetUp]
    void SetUp() override
    {
        promptFakeReset();
        prompt_ = cplat_prompt_create(nullptr);
        ASSERT_NE(nullptr, prompt_); // [状態確認] - prompt_ が nullptr 以外であること。
        /* 端末に接続していない実行環境でも対話パスを通すため、TTY 状態を直接立てる */
        prompt_->is_tty = 1;
    }
    // [サブ手順終了]

    // [サブ手順 名前=promptTest.TearDown]
    void TearDown() override
    {
        cplat_prompt_dispose(prompt_);
        prompt_ = nullptr;
    }
    // [サブ手順終了]

    /* 入力列を設定して 1 行読み取る */
    int readline(const std::string &input, cplat_line_buffer *buf, const char *file = "promptTest.cc", int line = 1)
    {
        promptFakeSetInput(input);
        return cplat_prompt_readline_at(prompt_, buf, ">> ", file, line);
    }
};

/*
 * cplat_prompt_create / cplat_prompt_dispose
 */

// 既定オプションでハンドルが生成されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, create_applies_default_options)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_prompt *handle =
        cplat_prompt_create(nullptr); // [手順] - options に nullptr を指定して cplat_prompt_create() を呼び出す。

    // Assert
    ASSERT_NE(nullptr, handle); // [確認_正常系] - cplat_prompt_create() の戻り値が nullptr 以外であること。
    // [確認_正常系] - handle->history_max が CPLAT_PROMPT_HISTORY_DEFAULT であること。
    EXPECT_EQ((size_t)CPLAT_PROMPT_HISTORY_DEFAULT, handle->history_max);
    // [確認_正常系] - handle->input_max_size が CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE であること。
    EXPECT_EQ((size_t)CPLAT_PROMPT_INPUT_DEFAULT_MAX_SIZE, handle->input_max_size);

    // Cleanup
    cplat_prompt_dispose(handle);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 指定したオプションが反映されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, create_applies_given_options)
{
    // Arrange
    cplat_prompt_options options = {};

    options.history_max = 4u;
    options.input_initial_size = 8u;
    options.input_max_size = 64u; // [状態] - 履歴 4 件、初期容量 8、入力上限 64 のオプションを用意する。

    // Pre-Assert

    // Act
    cplat_prompt *handle =
        cplat_prompt_create(&options); // [手順] - オプションを指定して cplat_prompt_create() を呼び出す。

    // Assert
    ASSERT_NE(nullptr, handle);             // [確認_正常系] - cplat_prompt_create() の戻り値が nullptr 以外であること。
    EXPECT_EQ(4u, handle->history_max);     // [確認_正常系] - handle->history_max が 4 であること。
    EXPECT_EQ(8u, handle->edit_cap);        // [確認_正常系] - handle->edit_cap が 8 であること。
    EXPECT_EQ(64u, handle->input_max_size); // [確認_正常系] - handle->input_max_size が 64 であること。

    // Cleanup
    cplat_prompt_dispose(handle);
}
// [サブ手順参照 名前=promptTest.TearDown]

// NULL ハンドルの破棄が安全であることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, dispose_accepts_null)
{
    // Arrange

    // Pre-Assert

    // Act
    cplat_prompt_dispose(nullptr); // [手順] - nullptr を指定して cplat_prompt_dispose() を呼び出す。

    // Assert
    SUCCEED(); // [確認_正常系] - SUCCEED() に到達すること。(nullptr を渡した cplat_prompt_dispose() がクラッシュしないことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

/*
 * cplat_prompt_readline_at (引数検証)
 */

// 不正な引数が拒否されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_rejects_invalid_arguments)
{
    // Arrange
    PromptTestLine buf(16U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret_null_prompt = cplat_prompt_readline_at(nullptr, &buf, ">> ", "f", 1);
    int actual_ret_null_buf = cplat_prompt_readline_at(prompt_, nullptr, ">> ", "f", 1);

    // Assert
    // [確認_異常系] - prompt が nullptr のときの cplat_prompt_readline_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_prompt);
    // [確認_異常系] - buf が nullptr のときの cplat_prompt_readline_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_buf);
}
// [サブ手順参照 名前=promptTest.TearDown]

/*
 * cplat_prompt_readline_at (キー処理)
 */

// 入力した文字列が Enter で確定することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_returns_typed_line_on_enter)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline("abc\r", &buf); // [手順] - "abc" と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abc", buf.data);   // [確認_正常系] - buf が "abc" であること。
    // [確認_正常系] - promptFakeEnterRawCount() の戻り値が 1 であること。(raw モードへ 1 回移行したことの確認)
    EXPECT_EQ(1, promptFakeEnterRawCount());
    // [確認_正常系] - promptFakeLeaveRawCount() の戻り値が 1 であること。(raw モードを 1 回解除したことの確認)
    EXPECT_EQ(1, promptFakeLeaveRawCount());
}
// [サブ手順参照 名前=promptTest.TearDown]

// EOF で入力が打ち切られることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_returns_eof_when_input_ends)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline("ab", &buf); // [手順] - Enter を含まない入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret); // [確認_異常系] - readline() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_STREQ("", buf.data);           // [確認_異常系] - buf が "" であること。(確定前の入力が残らないことの確認)
    // [確認_異常系] - promptFakeLeaveRawCount() の戻り値が 1 であること。(raw モードを 1 回解除したことの確認)
    EXPECT_EQ(1, promptFakeLeaveRawCount());
}
// [サブ手順参照 名前=promptTest.TearDown]

// Ctrl+C で入力が取り消されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_returns_canceled_on_ctrl_c)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("ab\x03", &buf); // [手順] - "ab" に続けて Ctrl+C (0x03) の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_CANCELED, actual_ret); // [確認_異常系] - readline() の戻り値が CPLAT_ERR_CANCELED であること。
    EXPECT_STREQ("", buf.data); // [確認_異常系] - buf が "" であること。(取り消した入力が残らないことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// Backspace でカーソル直前の 1 文字が削除されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_backspace_removes_previous_character)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline(
        "abc\x7F\r", &buf); // [手順] - "abc" の後に Backspace (0x7F) と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ab", buf.data);    // [確認_正常系] - buf が "ab" であること。(末尾の 1 文字を削除したことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 行頭での Backspace が何もしないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_backspace_at_head_does_nothing)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("\x7F"
                 "a\r",
                 &buf); // [手順] - 行頭の Backspace の後に "a" と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a", buf.data);     // [確認_正常系] - buf が "a" であること。(行頭の Backspace が無視されたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 左矢印と Delete でカーソル位置の文字が削除されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_delete_removes_character_at_cursor)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("abc\x1B[D\x1B[3~\r",
                 &buf); // [手順] - "abc" の後に左矢印、Delete、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ab", buf.data); // [確認_正常系] - buf が "ab" であること。(カーソル位置の 'c' を削除したことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 左矢印で戻った位置に文字が挿入されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_inserts_at_cursor_after_left_arrow)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline("ac\x1B[D"
                              "b\r",
                              &buf); // [手順] - "ac" の後に左矢印、"b"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abc", buf.data); // [確認_正常系] - buf が "abc" であること。(カーソル位置へ 'b' を挿入したことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 右矢印でカーソルが進むことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_right_arrow_moves_cursor_forward)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("ac\x1B[D\x1B[C"
                 "b\r",
                 &buf); // [手順] - "ac" の後に左矢印、右矢印、"b"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "acb" であること。(右矢印でカーソルが末尾へ戻り、'b' が末尾へ入ったことの確認)
    EXPECT_STREQ("acb", buf.data);
}
// [サブ手順参照 名前=promptTest.TearDown]

// Home と End でカーソルが行頭と行末へ移動することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_home_and_end_move_cursor_to_line_edges)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret_home =
        readline("bc\x1B[H"
                 "a\r",
                 &buf); // [手順] - "bc" の後に Home、"a"、Enter の入力を指定して readline() を呼び出す。
    std::string after_home(buf.data);
    int actual_ret_end =
        readline("bc\x1B[H\x1B[F"
                 "d\r",
                 &buf); // [手順] - "bc" の後に Home、End、"d"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_home); // [確認_正常系] - Home を含む readline() の戻り値が CPLAT_OK であること。
    EXPECT_EQ("abc", after_home); // [確認_正常系] - after_home が "abc" であること。(行頭へ 'a' を挿入したことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_end); // [確認_正常系] - End を含む readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("bcd", buf.data);       // [確認_正常系] - buf が "bcd" であること。(行末へ 'd' を挿入したことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// ESC 単押しで編集中の行が消去されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_clears_line_on_single_escape)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("abc\x1B", &buf); // [手順] - "abc" の後に ESC があり、以降の入力がない状態で readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret); // [確認_異常系] - readline() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_STREQ("", buf.data); // [確認_異常系] - buf が "" であること。(ESC で編集中の行が消去されたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 未対応のエスケープ シーケンスが無視されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_ignores_unknown_escape_sequence)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("\x1B[Z"
                 "a\r",
                 &buf); // [手順] - 未対応の ESC [ Z の後に "a" と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "a" であること。(未対応のエスケープ シーケンスが無視されたことの確認)
    EXPECT_STREQ("a", buf.data);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 数値付きエスケープ シーケンスが Home と End として扱われることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_numeric_escape_sequences_move_cursor)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret_home =
        readline("bc\x1B[1~"
                 "a\r",
                 &buf); // [手順] - "bc" の後に ESC [ 1 ~ (Home)、"a"、Enter の入力を指定して readline() を呼び出す。
    std::string after_home(buf.data);
    int actual_ret_end = readline(
        "bc\x1B[1~\x1B[4~"
        "d\r",
        &buf); // [手順] - "bc" の後に Home、ESC [ 4 ~ (End)、"d"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_home); // [確認_正常系] - Home を含む readline() の戻り値が CPLAT_OK であること。
    EXPECT_EQ("abc", after_home); // [確認_正常系] - after_home が "abc" であること。(行頭へ 'a' を挿入したことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret_end); // [確認_正常系] - End を含む readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("bcd", buf.data);       // [確認_正常系] - buf が "bcd" であること。(行末へ 'd' を挿入したことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 数値付きエスケープ シーケンスが '~' で終わらない場合に無視されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_ignores_incomplete_numeric_escape_sequence)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline(
        "\x1B[3X"
        "a\r",
        &buf); // [手順] - '~' で終わらない ESC [ 3 X の後に "a" と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a", buf.data);     // [確認_正常系] - buf が "a" であること。(未完のシーケンスが無視されたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// UTF-8 の 1 文字が Backspace でまとめて削除されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_backspace_removes_whole_utf8_character)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline(
        "a\xE3\x81\x82\x7F\r",
        &buf); // [手順] - "a" と 3 バイトの日本語 1 文字の後に Backspace と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "a" であること。(日本語 1 文字を 3 バイトまとめて削除したことの確認)
    EXPECT_STREQ("a", buf.data);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 確定した入力に合わせて行の領域を広げることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_grows_line_without_truncation)
{
    // Arrange
    PromptTestLine buf(4U); // [状態] - 終端込みで 3 文字しか収まらない出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = readline("abcdef\r", &buf); // [手順] - 6 文字と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 確定した 6 バイトを切り詰めずに返すこと。
    EXPECT_STREQ("abcdef", buf.data);
    EXPECT_EQ(6U, buf.len); // [確認_正常系] - 終端を除く長さが 6 であること。
}
// [サブ手順参照 名前=promptTest.TearDown]

// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_preserves_bom_and_line_count)
{
    // Arrange
    PromptTestLine line(0U);
    line.lines_read = 9U;

    // Pre-Assert

    // Act
    int result = readline("\xef\xbb\xbfZ\r", &line); // [手順] - 未確保の領域に BOM 付きの行を読み取る。

    // Assert
    EXPECT_EQ(CPLAT_OK, result);              // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("\xef\xbb\xbfZ", line.data); // [確認_正常系] - BOM を取り除かないこと。
    EXPECT_EQ(4U, line.len);                  // [確認_正常系] - BOM を含む長さが 4 であること。
    EXPECT_EQ(9U, line.lines_read);           // [確認_正常系] - 既存の行数を変更しないこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 入力上限を超える文字が破棄されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_stops_accepting_characters_at_input_limit)
{
    // Arrange
    PromptTestLine buf(32U);
    cplat_prompt_options options = {};

    options.input_max_size = 4u;

    cplat_prompt *limited = cplat_prompt_create(&options); // [状態] - 入力上限 4 バイトのハンドルを用意する。
    ASSERT_NE(nullptr, limited); // [状態確認] - cplat_prompt_create() の戻り値が nullptr 以外であること。
    limited->is_tty = 1;
    promptFakeSetInput("abcdef\r");

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_at(
        limited, &buf, ">> ", "promptTest.cc",
        1); // [手順] - 上限を超える 6 文字と Enter の入力を指定して cplat_prompt_readline_at() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_prompt_readline_at() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - std::strlen() の戻り値が 3 であること。(入力上限に収まる 3 文字まで受け付けたことの確認)
    EXPECT_EQ(3u, std::strlen(buf.data));

    // Cleanup
    cplat_prompt_dispose(limited);
}
// [サブ手順参照 名前=promptTest.TearDown]

/*
 * 履歴
 */

// 上矢印で直前の入力が呼び出されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_up_recalls_previous_line)
{
    // Arrange
    PromptTestLine buf(32U);

    // [状態] - "first" を履歴へ登録しておく。
    // [状態確認] - readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("first\r", &buf));

    // Pre-Assert

    // Act
    int actual_ret = readline("\x1B[A\r", &buf); // [手順] - 上矢印と Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("first", buf.data); // [確認_正常系] - buf が "first" であること。(履歴から "first" が戻ったことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 上矢印と下矢印で履歴を往復できることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_down_returns_to_newer_entry)
{
    // Arrange
    PromptTestLine buf(32U);

    // [状態] - "first" を履歴へ登録する。
    // [状態確認] - "first" を登録する readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("first\r", &buf));
    // [状態] - 履歴へ 2 件を登録しておく。
    // [状態確認] - "second" を登録する readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("second\r", &buf));

    // Pre-Assert

    // Act
    int actual_ret =
        readline("\x1B[A\x1B[A\x1B[B\r",
                 &buf); // [手順] - 上矢印 2 回、下矢印 1 回、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "second\0" であること。(新しい側の履歴 "second" が戻ったことの確認)
    EXPECT_STREQ("second\0", buf.data);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 履歴の末尾で下矢印を押すと編集前の内容へ戻ることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_down_restores_saved_line_at_newest)
{
    // Arrange
    PromptTestLine buf(32U);

    // [状態] - 履歴へ 1 件を登録しておく。
    // [状態確認] - readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("first\r", &buf));

    // Pre-Assert

    // Act
    int actual_ret = readline(
        "ab\x1B[A\x1B[B\r", &buf); // [手順] - "ab" の後に上矢印、下矢印、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("ab",
                 buf.data); // [確認_正常系] - buf が "ab" であること。(履歴へ入る前の編集内容が復元されたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 履歴がない状態で上矢印を押しても何も起きないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_up_does_nothing_when_empty)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        readline("\x1B[A"
                 "a\r",
                 &buf); // [手順] - 履歴が空の状態で上矢印、"a"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a", buf.data); // [確認_正常系] - buf が "a" であること。(履歴がないため上矢印が無視されたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 空行が履歴へ登録されないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_does_not_record_empty_line)
{
    // Arrange
    PromptTestLine buf(32U);

    // [状態] - 空行を確定しておく。
    // [状態確認] - 空行を確定する readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("\r", &buf));

    // Pre-Assert

    // Act
    int actual_ret = readline("\x1B[A"
                              "a\r",
                              &buf); // [手順] - 上矢印、"a"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a",
                 buf.data); // [確認_正常系] - buf が "a" であること。(空行は履歴に入らず、上矢印が無視されたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 呼び出し位置ごとに履歴が独立することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_is_independent_per_call_site)
{
    // Arrange
    PromptTestLine buf(32U);

    // [状態] - 呼び出し位置 a.cc:10 で履歴を作る。
    // [状態確認] - 呼び出し位置 a.cc:10 の readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("first\r", &buf, "a.cc", 10));

    // Pre-Assert

    // Act
    int actual_ret =
        readline("\x1B[A"
                 "x\r",
                 &buf, "b.cc",
                 20); // [手順] - 別の呼び出し位置 b.cc:20 で上矢印、"x"、Enter の入力を指定して readline() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - readline() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("x",
                 buf.data); // [確認_正常系] - buf が "x" であること。(別の呼び出し位置の履歴は参照されないことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 履歴上限を超えた場合に最古のエントリが破棄されることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_discards_oldest_entry_over_limit)
{
    // Arrange
    PromptTestLine buf(32U);
    cplat_prompt_options options = {};

    options.history_max = 2u;

    cplat_prompt *limited = cplat_prompt_create(&options); // [状態] - 履歴上限 2 件のハンドルを用意する。
    ASSERT_NE(nullptr, limited); // [状態確認] - cplat_prompt_create() の戻り値が nullptr 以外であること。
    limited->is_tty = 1;

    for (const char *line : {"one\r", "two\r", "three\r"})
    {
        promptFakeSetInput(line);
        // [状態] - 3 件を順に確定して上限を超えさせる。
        // [状態確認] - cplat_prompt_readline_at() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_prompt_readline_at(limited, &buf, ">> ", "promptTest.cc", 1));
    }

    // Pre-Assert

    // Act
    promptFakeSetInput("\x1B[A\x1B[A\x1B[A\r");
    int actual_ret = cplat_prompt_readline_at(
        limited, &buf, ">> ", "promptTest.cc",
        1); // [手順] - 上矢印 3 回と Enter の入力を指定して cplat_prompt_readline_at() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_prompt_readline_at() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "two" であること。(最古の "one" が破棄され、遡れる最古が "two" であることの確認)
    EXPECT_STREQ("two", buf.data);

    // Cleanup
    cplat_prompt_dispose(limited);
}
// [サブ手順参照 名前=promptTest.TearDown]

/*
 * cplat_prompt_readline_fmt_at
 */

// 書式付きプロンプトで 1 行読み取れることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_fmt_reads_line)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    promptFakeSetInput("abc\r");

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_prompt_readline_fmt_at(prompt_, &buf, "promptTest.cc", 1, "[%d] ",
                                     7); // [手順] - 書式引数 7 を指定して cplat_prompt_readline_fmt_at() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_prompt_readline_fmt_at() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abc", buf.data);   // [確認_正常系] - buf が "abc" であること。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 書式付きプロンプトが不正な引数を拒否することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_fmt_rejects_invalid_arguments)
{
    // Arrange
    PromptTestLine buf(32U); // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret_null_prompt = cplat_prompt_readline_fmt_at(nullptr, &buf, "f", 1, ">> ");
    int actual_ret_null_buf = cplat_prompt_readline_fmt_at(prompt_, nullptr, "f", 1, ">> ");

    // Assert
    // [確認_異常系] - prompt が nullptr のときの cplat_prompt_readline_fmt_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_prompt);
    // [確認_異常系] - buf が nullptr のときの cplat_prompt_readline_fmt_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_buf);
}
// [サブ手順参照 名前=promptTest.TearDown]

/*
 * TTY でない場合のフォールバック
 */

// TTY でない場合に cplat_line_buffer_read へフォールバックすることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_falls_back_to_fgets_when_not_tty)
{
    // Arrange
    PromptTestLine buf(32U);

    prompt_->is_tty = 0; // [状態] - TTY でない状態にする。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_prompt_readline_at(prompt_, &buf, nullptr, "promptTest.cc",
                                 1); // [手順] - 標準入力が空の状態で cplat_prompt_readline_at() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_prompt_readline_at() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret);
    // [確認_異常系] - promptFakeEnterRawCount() の戻り値が 0 であること。(raw モードへ移行しないことの確認)
    EXPECT_EQ(0, promptFakeEnterRawCount());
}
// [サブ手順参照 名前=promptTest.TearDown]

// 非 TTY の readline が入力の上限超過を報告することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_fallback_reports_limit_exceeded)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    PromptTestLine buf(8U, "stale");

    prompt_->is_tty = 0; // [状態] - TTY でない状態にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_line_buffer_read() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_line_buffer_read() から、空文字列を設定して CPLAT_ERR_LIMIT_EXCEEDED を返す。
    EXPECT_CALL(mock_cplat, cplat_line_buffer_read(_, _, _, _)).WillOnce(Return(CPLAT_ERR_LIMIT_EXCEEDED));

    // Act
    int actual_ret =
        cplat_prompt_readline_at(prompt_, &buf, nullptr, "promptTest.cc",
                                 1); // [手順] - 行が収まらない非 TTY の状態で cplat_prompt_readline_at() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_prompt_readline_at() の戻り値が CPLAT_ERR_LIMIT_EXCEEDED であること。
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, actual_ret);
    EXPECT_STREQ("", buf.data); // [確認_異常系] - buf が "" であること。(上限超過時に出力先が空文字列になることの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

/*
 * cplat_prompt_readline_with_initial_at
 */

// 初期値のまま Enter を押すと初期値が返ることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_returns_initial_text_on_enter)
{
    // Arrange
    PromptTestLine buf(32U);

    promptFakeSetInput("\r"); // [状態] - Enter だけを入力する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, ">> ", "edit 1 abc", "promptTest.cc",
        1); // [手順] - 初期値を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_STREQ("edit 1 abc", buf.data); // [確認_正常系] - buf が "edit 1 abc" であること。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 初期値の末尾にカーソルがあり、後退削除と入力で編集できることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_places_cursor_at_end)
{
    // Arrange
    PromptTestLine buf(32U);

    promptFakeSetInput("\x7FX\r"); // [状態] - Backspace、X、Enter を入力する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, ">> ", "abc", "promptTest.cc",
        1); // [手順] - 初期値 "abc" を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - buf が "abX" であること。(末尾の 'c' を削除し、'X' を追加したことの確認)
    EXPECT_STREQ("abX", buf.data);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 初期値の先頭へ移動して挿入できることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_allows_insert_at_head)
{
    // Arrange
    PromptTestLine buf(32U);

    promptFakeSetInput("\x1B[Ha\r"); // [状態] - Home、a、Enter を入力する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, ">> ", "bc", "promptTest.cc",
        1); // [手順] - 初期値 "bc" を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_STREQ("abc", buf.data); // [確認_正常系] - buf が "abc" であること。(先頭に 'a' を挿入したことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 履歴をさかのぼってから最新の側へ戻ると、初期値へ戻ることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_restores_initial_text_after_history)
{
    // Arrange
    PromptTestLine buf(32U);

    // [状態] - "first" を履歴へ登録しておく。
    // [状態確認] - readline() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, readline("first\r", &buf));
    promptFakeSetInput("\x1B[A\x1B[B\r"); // [状態] - 上矢印、下矢印、Enter を入力する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, ">> ", "initial", "promptTest.cc",
        1); // [手順] - 同じ呼び出し元の履歴を持つ状態で初期値を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - buf が "initial" であること。(履歴から最新へ戻ったとき、退避した初期値へ戻ったことの確認)
    EXPECT_STREQ("initial", buf.data);
}
// [サブ手順参照 名前=promptTest.TearDown]

// NULL の初期値は、初期値なしの readline と同じであることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_accepts_null_initial_text)
{
    // Arrange
    PromptTestLine buf(32U);

    promptFakeSetInput("xyz\r"); // [状態] - xyz と Enter を入力する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, ">> ", nullptr, "promptTest.cc",
        1); // [手順] - 初期値に nullptr を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_STREQ("xyz", buf.data); // [確認_正常系] - buf が "xyz" であること。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 制御文字を含む初期値を拒否し、入力を読み取らないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_rejects_control_character_without_reading)
{
    // Arrange
    PromptTestLine buf(32U, "stale");

    promptFakeSetInput("abc\r"); // [状態] - 後続の読み取りのための入力を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, ">> ", "a\nb", "promptTest.cc",
        1); // [手順] - 改行を含む初期値を指定して cplat_prompt_readline_with_initial_at() を呼び出す。
    int actual_enter_raw_count = promptFakeEnterRawCount();
    int actual_ret_next =
        cplat_prompt_readline_at(prompt_, &buf, ">> ", "promptTest.cc",
                                 1); // [手順] - 続けて初期値なしで cplat_prompt_readline_at() を呼び出す。

    // Assert
    // [確認_異常系] - 改行を含む初期値を指定した cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - actual_enter_raw_count が 0 であること。(raw モードへ移行しないことの確認)
    EXPECT_EQ(0, actual_enter_raw_count);
    // [確認_異常系] - 後続の cplat_prompt_readline_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_next);
    EXPECT_STREQ("abc", buf.data); // [確認_異常系] - buf が "abc" であること。(入力が消費されずに残っていたことの確認)
}
// [サブ手順参照 名前=promptTest.TearDown]

// 入力欄の上限を超える初期値を拒否することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_rejects_text_over_input_limit)
{
    // Arrange
    cplat_prompt_options options = {};
    PromptTestLine buf(32U, "stale");

    options.input_initial_size = 4u;
    options.input_max_size = 8u; // [状態] - 入力上限 8 バイトのハンドルを用意する。
    cplat_prompt *handle = cplat_prompt_create(&options);
    ASSERT_NE(nullptr, handle); // [状態確認] - cplat_prompt_create() の戻り値が nullptr 以外であること。
    handle->is_tty = 1;

    // Pre-Assert

    // Act
    int actual_ret_fit = cplat_prompt_readline_with_initial_at(
        handle, &buf, ">> ", "1234567", "promptTest.cc",
        1); // [手順] - NUL を含めて 8 バイトの初期値 (入力は EOF) を指定して cplat_prompt_readline_with_initial_at() を呼び出す。
    int actual_ret_over = cplat_prompt_readline_with_initial_at(
        handle, &buf, ">> ", "12345678", "promptTest.cc",
        1); // [手順] - NUL を含めて 9 バイトの初期値を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - 上限ちょうどの初期値を指定した cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret_fit);
    // [確認_異常系] - 上限を超える初期値を指定した cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret_over);
    // [確認_異常系] - buf が "" であること。(上限を超える初期値を拒否したとき、出力先が空になることの確認)
    EXPECT_STREQ("", buf.data);

    // Cleanup
    cplat_prompt_dispose(handle);
}
// [サブ手順参照 名前=promptTest.TearDown]

// TTY でない場合は初期値を使わず、読み取った行を返すことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_ignores_initial_text_when_not_tty)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    char piped[] = "piped";
    PromptTestLine buf(32U);

    prompt_->is_tty = 0; // [状態] - TTY でない状態にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_line_buffer_read() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_line_buffer_read() から、"piped" を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_line_buffer_read(_, _, _, _)).WillOnce(returnPromptInput(piped));

    // Act
    int actual_ret = cplat_prompt_readline_with_initial_at(
        prompt_, &buf, nullptr, "initial", "promptTest.cc",
        1); // [手順] - 初期値を指定し、非 TTY の状態で cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - buf が "piped" であること。(初期値ではなく、読み取った行が返ったことの確認)
    EXPECT_STREQ("piped", buf.data);
    // [確認_正常系] - promptFakeEnterRawCount() の戻り値が 0 であること。(raw モードへ移行しないことの確認)
    EXPECT_EQ(0, promptFakeEnterRawCount());
}
// [サブ手順参照 名前=promptTest.TearDown]

// 不正な引数を拒否することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, readline_with_initial_rejects_invalid_arguments)
{
    // Arrange
    PromptTestLine buf(32U);

    // Pre-Assert

    // Act
    int actual_ret_handle = cplat_prompt_readline_with_initial_at(
        nullptr, &buf, ">> ", "a", "promptTest.cc",
        1); // [手順] - ハンドルに nullptr を指定して cplat_prompt_readline_with_initial_at() を呼び出す。
    int actual_ret_buf = cplat_prompt_readline_with_initial_at(
        prompt_, nullptr, ">> ", "a", "promptTest.cc",
        1); // [手順] - 出力先に nullptr を指定して cplat_prompt_readline_with_initial_at() を呼び出す。

    // Assert
    // [確認_異常系] - ハンドルが nullptr のときの cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_handle);
    // [確認_異常系] - 出力先が nullptr のときの cplat_prompt_readline_with_initial_at() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_buf);
}
// [サブ手順参照 名前=promptTest.TearDown]

namespace
{
struct CompletionProbe
{
    size_t calls = 0U;
    std::string lines;
};
void complete_path(const char *line, size_t cursor, cplat_prompt_completions *candidates, void *user_data)
{
    auto *probe = static_cast<CompletionProbe *>(user_data);
    probe->calls++;
    probe->lines += std::string(line) + "|";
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

// Tab と行末右矢印が候補を確定し、確定直後に次の候補を求めることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_accepts_tab_then_right_and_requeries)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(64U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    // Pre-Assert
    // Act
    int result = readline("s\t\033[C\r", &output); // [手順] - 文字入力、Tab、右矢印、Enter を入力する。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);                 // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("src/file ", output.data);      // [確認_正常系] - 両方の候補が確定すること。
    EXPECT_EQ(3, probe.calls);                   // [確認_正常系] - 入力と 2 回の確定で計 3 回呼ぶこと。
    EXPECT_EQ("s|src/|src/file |", probe.lines); // [確認_正常系] - 各確定後の入力を渡すこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// Enter が灰色の候補を入力結果へ含めないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_enter_excludes_suggestion)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(32U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    // Pre-Assert
    // Act
    int result = readline("s\r", &output); // [手順] - 候補表示中に Enter を入力する。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);    // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s", output.data); // [確認_正常系] - 入力済みの部分だけ返すこと。
    EXPECT_EQ(1, probe.calls);      // [確認_正常系] - Enter では補完を呼ばないこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// カーソル移動と初期値では補完を呼ばず、編集後にだけ呼ぶことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_trigger_conditions)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(32U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    promptFakeSetInput("\033[D\033[C\033[H\033[F\t\r");
    // Pre-Assert
    // Act
    // [手順] - 初期値からカーソルだけを移動して確定する。
    int result = cplat_prompt_readline_with_initial_at(prompt_, &output, "", "s", "init", 1);
    // Assert
    EXPECT_EQ(CPLAT_OK, result);    // [確認_正常系] - 入力が成功すること。
    EXPECT_EQ(0, probe.calls);      // [確認_正常系] - 初期値と移動で候補を求めないこと。
    EXPECT_STREQ("s", output.data); // [確認_正常系] - Tab で変化しないこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// UTF-8 の入力途中と空入力と行中では補完を呼ばないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_waits_for_utf8_and_end_of_line)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(32U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    // Pre-Assert
    // Act
    // [手順] - 日本語を完成させ、行頭へ移動して挿入と削除を行う。
    int result = readline("\xE3\x81\x82\033[Dq\033[3~\x7F\r", &output);
    // Assert
    EXPECT_EQ(CPLAT_OK, result);   // [確認_正常系] - 入力が成功すること。
    EXPECT_EQ(2, probe.calls);     // [確認_正常系] - 日本語完成時と Delete 後の行末だけで呼ぶこと。
    EXPECT_STREQ("", output.data); // [確認_正常系] - 最後の削除で空入力になること。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 補完登録の NULL 検査と解除が機能することの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_registration_and_unregister)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(32U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    // Pre-Assert
    // Act
    int invalid = cplat_prompt_completion_set(nullptr, complete_path, &probe); // [手順] - NULL ハンドルへ登録する。
    int cleared = cplat_prompt_completion_set(prompt_, nullptr, nullptr);      // [手順] - 登録を解除する。
    int result = readline("s\t\033[C\r", &output); // [手順] - 解除後に Tab と右矢印を入力する。
    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid); // [確認_異常系] - NULL ハンドルを拒否すること。
    EXPECT_EQ(CPLAT_OK, cleared);                   // [確認_正常系] - 解除が成功すること。
    EXPECT_EQ(CPLAT_OK, result);                    // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s", output.data);                 // [確認_正常系] - 補完を行わないこと。
    EXPECT_EQ(0, probe.calls);                      // [確認_正常系] - 補完関数を呼ばないこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 日本語と色指定のあるプロンプトで横スクロールし、候補を右端で切ることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_render_clips_and_scrolls_in_display_columns)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(64U);
    std::string written;
    NiceMock<Mock_stdio> mock_stdio;
    promptFakeSetColumns(7U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    promptFakeSetInput("s\t\r");
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 描画する入力と候補を出力すること。
    // [Pre-Assert手順] - 出力バイト列を記録する。
    EXPECT_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _))
        .WillRepeatedly(
            [&written](const char *, int, const char *, const void *data, size_t size, size_t count, FILE *)
            {
                written.append(static_cast<const char *>(data), size * count);
                written += '|';
                return count;
            });
    // Act
    // [手順] - 幅 7 の端末で幅 4 のプロンプトを使い補完を確定する。
    int result = cplat_prompt_readline_at(prompt_, &output, "\033[32m\xE3\x81\x82> \033[0m", "width", 1);
    // Assert
    EXPECT_EQ(CPLAT_OK, result);                      // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("src/", output.data);                // [確認_正常系] - 表示で切った候補も全体を確定すること。
    EXPECT_NE(std::string::npos, written.find("r|")); // [確認_正常系] - 残り幅 1 桁の候補だけを描画すること。
    EXPECT_EQ(2U, prompt_->view_start);               // [確認_正常系] - カーソルが見える位置へ入力の先頭をずらすこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 出力が非端末の場合にも補完経路を使わないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, redirected_output_disables_interactive_input)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    CompletionProbe probe;
    PromptTestLine output(16U);
    const char input[] = "s\t";
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 入力の端末判定を行うこと。
    // [Pre-Assert手順] - cplat_isatty() から 1 を返す。
    EXPECT_CALL(mock_cplat, cplat_isatty(CPLAT_STREAM_STDIN)).WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - 出力の端末判定を行うこと。
    // [Pre-Assert手順] - cplat_isatty() から 0 を返す。
    EXPECT_CALL(mock_cplat, cplat_isatty(CPLAT_STREAM_STDOUT)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - 通常の行入力を行うこと。
    // [Pre-Assert手順] - Tab を含む行を返す。
    EXPECT_CALL(mock_cplat, cplat_line_buffer_read(_, _, _, _)).WillOnce(returnPromptInput(input));
    // Act
    auto *handle = cplat_prompt_create(nullptr);
    cplat_prompt_completion_set(handle, complete_path, &probe);
    // [手順] - 出力を端末以外へ接続して行を読む。
    int result = cplat_prompt_readline_at(handle, &output, nullptr, "pipe", 1);
    // Assert
    EXPECT_EQ(CPLAT_OK, result);      // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s\t", output.data); // [確認_正常系] - Tab を通常の文字として保つこと。
    EXPECT_EQ(0, probe.calls);        // [確認_正常系] - 補完を呼ばないこと。
    // Cleanup
    cplat_prompt_dispose(handle);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 履歴の呼び出し直後は候補を求めず、表示中の候補も消すことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_history_clears_suggestion_without_callback)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(16U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    int prepared = readline("s\r", &output);
    ASSERT_EQ(CPLAT_OK, prepared); // [状態確認] - 履歴を準備できること。
    // Pre-Assert
    // Act
    int result = readline("\033[A\t\r", &output); // [手順] - 履歴を呼び出して Tab と Enter を押す。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);    // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("s", output.data); // [確認_正常系] - 履歴へ候補を付け足さないこと。
    EXPECT_EQ(1U, probe.calls);     // [確認_正常系] - 履歴の呼び出しで補完しないこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 削除の後に候補を求め直し、Shift+Tab は補完状態を変えないことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_requeries_after_deletions_and_ignores_shift_tab)
{
    // Arrange
    CompletionProbe probe;
    PromptTestLine output(16U);
    cplat_prompt_completion_set(prompt_, complete_path, &probe);
    // Pre-Assert
    // Act
    int backspace = readline("sx\x7F\t\r", &output); // [手順] - Backspace の直後に補完を確定する。
    std::string first_output(output.data);
    // [手順] - Delete の直後に Shift+Tab を無視して補完を確定する。
    int forward_delete = readline("sx\033[D\033[3~\033[Z\t\r", &output);
    // Assert
    EXPECT_EQ(CPLAT_OK, backspace);      // [確認_正常系] - Backspace の入力が成功すること。
    EXPECT_EQ("src/", first_output);     // [確認_正常系] - Backspace の後に候補を求め直すこと。
    EXPECT_EQ(CPLAT_OK, forward_delete); // [確認_正常系] - Delete の入力が成功すること。
    EXPECT_STREQ("src/", output.data);   // [確認_正常系] - Shift+Tab 後も候補を確定できること。
    EXPECT_EQ(8U, probe.calls);          // [確認_正常系] - 文字入力、削除、確定の計 8 回だけ呼ぶこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

namespace
{
void ambiguous_completion(const char *, size_t, cplat_prompt_completions *candidates, void *)
{
    (void)cplat_prompt_completions_add(candidates, 0U, "start ");
    (void)cplat_prompt_completions_add(candidates, 0U, "stop ");
}
} // namespace

// 複数候補では共通部分も補完せず、狭い端末でも入力を返すことの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, completion_ambiguous_candidates_do_not_accept)
{
    // Arrange
    PromptTestLine output(16U);
    promptFakeSetColumns(1U);
    cplat_prompt_completion_set(prompt_, ambiguous_completion, nullptr);
    // Pre-Assert
    // Act
    int result = readline("st\t\r", &output); // [手順] - 複数の候補がある状態で Tab を押す。
    // Assert
    EXPECT_EQ(CPLAT_OK, result);     // [確認_正常系] - 入力が成功すること。
    EXPECT_STREQ("st", output.data); // [確認_正常系] - 共通部分を含めて補完しないこと。
}
// [サブ手順参照 名前=promptTest.TearDown]

// 入出力の両方が端末の場合に対話入力を有効にすることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, create_detects_input_and_output_terminals)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    // Pre-Assert
    // [Pre-Assert確認_正常系] - 入力の端末判定を 1 回行うこと。
    // [Pre-Assert手順] - 端末であることを返す。
    EXPECT_CALL(mock_cplat, cplat_isatty(CPLAT_STREAM_STDIN)).WillOnce(Return(1));
    // [Pre-Assert確認_正常系] - 出力の端末判定を 1 回行うこと。
    // [Pre-Assert手順] - 端末であることを返す。
    EXPECT_CALL(mock_cplat, cplat_isatty(CPLAT_STREAM_STDOUT)).WillOnce(Return(1));
    // Act
    cplat_prompt *handle = cplat_prompt_create(nullptr); // [手順] - 両方が端末の状態で生成する。
    // Assert
    ASSERT_NE(nullptr, handle);   // [確認_正常系] - ハンドルを生成できること。
    EXPECT_EQ(1, handle->is_tty); // [確認_正常系] - 対話入力を有効にすること。
    // Cleanup
    cplat_prompt_dispose(handle);
}
// [サブ手順参照 名前=promptTest.TearDown]

// 横スクロール後の履歴切り替えで短い入力も行頭から見えることの確認
// [サブ手順参照 名前=promptTest.SetUp]
TEST_F(promptTest, history_resets_horizontal_view_for_shorter_line)
{
    // Arrange
    PromptTestLine output(32U);
    size_t previous_view = 0U;
    promptFakeSetColumns(8U);
    ASSERT_EQ(CPLAT_OK, readline("a\r", &output)); // [状態確認] - 短い履歴を準備できること。
    // Pre-Assert
    // Act
    // [手順] - 長い入力から短い履歴を呼び出す。
    int previous = readline("0123456789\033[A\r", &output);
    previous_view = prompt_->view_start;
    // [手順] - 長い履歴を準備する。
    int prepared = readline("0123456789\r", &output);
    // [手順] - 長い履歴を呼び出してから短い編集中の入力へ戻る。
    int next = readline("a\033[A\033[B\r", &output);
    // Assert
    EXPECT_EQ(CPLAT_OK, previous);      // [確認_正常系] - 短い履歴を確定できること。
    EXPECT_EQ(0U, previous_view);       // [確認_正常系] - 短い履歴の先頭を表示すること。
    EXPECT_EQ(CPLAT_OK, prepared);      // [確認_正常系] - 長い履歴を確定できること。
    EXPECT_EQ(CPLAT_OK, next);          // [確認_正常系] - 編集中の入力へ戻れること。
    EXPECT_STREQ("a", output.data);     // [確認_正常系] - 編集中の短い入力を復元すること。
    EXPECT_EQ(0U, prompt_->view_start); // [確認_正常系] - 編集中の入力も先頭から表示すること。
}
// [サブ手順参照 名前=promptTest.TearDown]

// マルチバイト入力を文字単位で描画することの確認
TEST_F(promptTest, renders_complete_utf8_characters)
{
    // [サブ手順参照 名前=promptTest.SetUp]
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    std::vector<std::string> rendered;
    PromptTestLine output(32U);
    // Pre-Assert
    ON_CALL(mock_stdio, fwrite(_, _, _, _, _, _, _))
        .WillByDefault(
            [&rendered](const char *, int, const char *, const void *data, size_t size, size_t count, FILE *)
            {
                if (count > 0U)
                {
                    rendered.emplace_back(static_cast<const char *>(data), size * count);
                }
                return count;
            }); // [状態] - 入力行として出力したバイト列を記録する。
    // Act
    // [手順] - 「テスト」を 1 バイトずつ入力する。
    int result = readline("\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88\r", &output);
    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 入力を確定できること。
    EXPECT_STREQ("\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88",
                 output.data);                          // [確認_正常系] - 入力された文字列を保持すること。
    ASSERT_EQ(3U, rendered.size());                     // [確認_正常系] - 完成した 3 文字についてだけ描画すること。
    EXPECT_EQ("\xE3\x83\x86", rendered[0]);             // [確認_正常系] - 「テ」を描画すること。
    EXPECT_EQ("\xE3\x83\x86\xE3\x82\xB9", rendered[1]); // [確認_正常系] - 「テス」を描画すること。
    EXPECT_EQ("\xE3\x83\x86\xE3\x82\xB9\xE3\x83\x88", rendered[2]); // [確認_正常系] - 「テスト」を描画すること。
}
// [サブ手順参照 名前=promptTest.TearDown]