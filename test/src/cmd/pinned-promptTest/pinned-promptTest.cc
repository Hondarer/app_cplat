#include <testfw.h>
#include "../../cplat_test_timespan.h"
#include <mock_stdio.h>
#include <mock_cplat.h>
#include <cplat/base/macro.h>

#include <cstdint>
#include <cstdlib>
#include <string>

#include "pinned-prompt.inject.h"

class pinned_promptTest : public Test
{
  protected:
    pinned_promptTest()
    {
        // pinned-prompt.c の単体テストでは shutdown.c を対象外とし、登録 API をフェイクする。
        ON_CALL(mock_cplat_, cplat_shutdown_register(_, _)).WillByDefault(Return(CPLAT_OK));
    }

    static auto input(const std::string &text)
    {
        return [text](cplat_pinned_prompt *, cplat_line_buffer *line, const char *, const char *, int) -> int
        {
            delegate_real_cplat_line_buffer_dispose(line);
            line->data = delegate_real_cplat_strdup(text.c_str());
            if (line->data == nullptr)
            {
                return CPLAT_ERR_OUT_OF_MEMORY;
            }

            line->len = text.size();
            line->size = text.size() + 1U;
            return CPLAT_OK;
        };
    }

    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;
    cplat_pinned_prompt *screen_ = reinterpret_cast<cplat_pinned_prompt *>(static_cast<uintptr_t>(0x1234));
};

// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(pinned_promptTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    const char *argv[] = {"pinned-prompt", "--help"};
    const int argc = (int)(CPLAT_COUNTOF(argv));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_argparser_print_usage() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_argparser_print_usage() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_argparser_print_usage(stdout)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    testing::internal::CaptureStderr();

    // [手順] - 使い方の表示が失敗する状態で --help を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。

    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(pinned_promptTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    const char *argv[] = {"pinned-prompt", "--help"};
    const int argc = (int)(CPLAT_COUNTOF(argv));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fflush() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から EOF を返す。
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, stdout)).WillOnce(Return(EOF));

    // Act
    testing::internal::CaptureStderr();

    // [手順] - フラッシュが失敗する状態で --help を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。

    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(pinned_promptTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    const char *argv[] = {"pinned-prompt", "--help"};
    const int argc = (int)(CPLAT_COUNTOF(argv));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ferror() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ferror() から 1 を返す。
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, stdout)).WillOnce(Return(1));

    // Act
    testing::internal::CaptureStderr();

    // [手順] - ストリームのエラーがある状態で --help を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。

    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("標準出力へ書き込めませんでした。"));
}

// 待機が成功とタイムアウト以外の結果を返した場合に、周期の処理を止めて標準エラー出力のチャネルへ伝えることの確認
TEST_F(pinned_promptTest, worker_stops_when_timed_wait_fails)
{
    // Arrange
    int thread_running = -1;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_condvar_wait() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_condvar_wait() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_condvar_wait(_, _, _)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // [Pre-Assert確認_異常系] - cplat_pinned_prompt_printf() が STDERR のチャネルとワーカー名を含む文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_pinned_prompt_printf() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(screen_, CPLAT_PINNED_PROMPT_CHANNEL_STDERR,
                                                        HasSubstr("stdout worker stopped: wait failed")))
        .WillOnce(Return(0));

    // [Pre-Assert確認_異常系] - tick が出力されないこと。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, _)).Times(0);

    // Act
    // [手順] - 待機が失敗する状態で worker_thread_proc() を呼び出す。
    int result = test_pinned_prompt_cli_run_worker(screen_, &thread_running);

    // Assert
    EXPECT_EQ(0, result);         // [確認_異常系] - worker_thread_proc() が戻ること。
    EXPECT_EQ(0, thread_running); // [確認_異常系] - thread_running が 0 であること。
}

// ステータスを設定できない場合に、標準エラー出力のチャネルへ伝えて対話を続けることの確認
TEST_F(pinned_promptTest, process_status_reports_status_set_failure)
{
    // Arrange
    const char *subcommands[] = {"set-top-left text", "set-top-right text", "set-bottom-left text",
                                 "set-bottom-right text"};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_pinned_prompt_status_set() が "text" を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_pinned_prompt_status_set() から CPLAT_ERR_OUT_OF_MEMORY を返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_status_set(screen_, _, _, testing::StrEq("text")))
        .Times(4)
        .WillRepeatedly(Return(CPLAT_ERR_OUT_OF_MEMORY));

    // [Pre-Assert確認_異常系] - cplat_pinned_prompt_printf() が STDERR のチャネルと結果コードを含む文字列を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_pinned_prompt_printf() から 0 を返す。
    EXPECT_CALL(mock_cplat_,
                cplat_pinned_prompt_printf(screen_, CPLAT_PINNED_PROMPT_CHANNEL_STDERR, HasSubstr("failed: result=")))
        .Times(4)
        .WillRepeatedly(Return(0));

    // Act
    for (const char *subcommand : subcommands)
    {
        // [手順] - 設定が失敗する状態で 4 つの副命令を指定して process_status() を呼び出す。4 回実施。
        test_pinned_prompt_cli_process_status(screen_, subcommand);
    }

    // Assert
    // [確認_異常系] - SUCCEED() に到達すること。(設定の失敗の後も process_status() が戻り、対話を続けられることの確認)
    SUCCEED();
}

// 主入力と read の入力が互いに上書きされないことの確認
TEST_F(pinned_promptTest, main_keeps_read_argument_while_reading_answer)
{
    // Arrange
    char program[] = "pinned-prompt";
    char *argv[] = {program, nullptr};
    const std::string answer(1500U, 'x');

    // [状態] - cplat_pinned_prompt_create() から screen_ を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_create(_)).WillByDefault(Return(screen_));

    // [状態] - cplat_pinned_prompt_completion_set() から CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_completion_set(_, _, _)).WillByDefault(Return(CPLAT_OK));

    // [状態] - cplat_pinned_prompt_dispose() から戻るように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_dispose(_)).WillByDefault(Return());

    // [状態] - cplat_pinned_prompt_printf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, _, _)).WillByDefault(Return(0));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - 主入力、追加の入力、次の主入力の順に 3 回読み取ること。
    // [Pre-Assert手順] - read primary、従来の配列より長い応答、EOF の順で返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_readline_at(screen_, _, _, _, _))
        .WillOnce(input("read primary"))
        .WillOnce(input(answer))
        .WillOnce(Return(CPLAT_ERR_EOF));

    // [Pre-Assert確認_正常系] - 案内などの出力を任意の回数行うこと。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, _, _)).Times(AnyNumber());

    // [Pre-Assert確認_正常系] - 入力元と応答の全文を 1 回表示すること。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(screen_, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT,
                                                        StrEq("read primary: " + answer + "\n")))
        .Times(1);

    // Act
    int rc = __real_main(1, argv); // [手順] - 対話を開始する。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - EOF で正常終了すること。
}

// 入力行を複製できない場合は終了コマンドを実行せず、次の入力を読むことの確認
TEST_F(pinned_promptTest, main_continues_when_line_copy_fails)
{
    // Arrange
    char program[] = "pinned-prompt";
    char *argv[] = {program, nullptr};

    // [状態] - cplat_pinned_prompt_create() から screen_ を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_create(_)).WillByDefault(Return(screen_));

    // [状態] - cplat_pinned_prompt_completion_set() から CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_completion_set(_, _, _)).WillByDefault(Return(CPLAT_OK));

    // [状態] - cplat_pinned_prompt_dispose() から戻るように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_dispose(_)).WillByDefault(Return());

    // [状態] - cplat_pinned_prompt_printf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, _, _)).WillByDefault(Return(0));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - exit の入力後も次の入力を読み、合計 2 回読み取ること。
    // [Pre-Assert手順] - exit、EOF の順で返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_readline_at(screen_, _, _, _, _))
        .WillOnce(input("exit"))
        .WillOnce(Return(CPLAT_ERR_EOF));

    // [Pre-Assert確認_異常系] - exit の複製を 1 回試みること。
    // [Pre-Assert手順] - cplat_strdup() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_strdup(StrEq("exit"))).WillOnce(Return(nullptr));

    // [Pre-Assert確認_異常系] - 案内などの出力を任意の回数行うこと。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, CPLAT_PINNED_PROMPT_CHANNEL_STDOUT, _)).Times(AnyNumber());

    // [Pre-Assert確認_異常系] - 入力行の複製失敗を標準エラー用のチャネルに 1 回表示すること。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(screen_, CPLAT_PINNED_PROMPT_CHANNEL_STDERR,
                                                        HasSubstr("failed to copy input line")))
        .Times(1);

    // Act
    int rc = __real_main(1, argv); // [手順] - 対話を開始する。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_異常系] - EOF で正常終了すること。
}

// status の引数を複製できない場合はステータスを変更しないことの確認
TEST_F(pinned_promptTest, process_status_reports_argument_copy_failure)
{
    // Arrange
    const char *arg = "set-top-left text";

    // Pre-Assert
    // [Pre-Assert確認_異常系] - status の引数の複製を 1 回試みること。
    // [Pre-Assert手順] - cplat_strdup() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_strdup(StrEq(arg))).WillOnce(Return(nullptr));

    // [Pre-Assert確認_異常系] - ステータスを設定しないこと。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_status_set(_, _, _, _)).Times(0);

    // [Pre-Assert確認_異常系] - 引数の複製失敗を標準エラー用のチャネルに 1 回表示すること。
    // [Pre-Assert手順] - cplat_pinned_prompt_printf() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(screen_, CPLAT_PINNED_PROMPT_CHANNEL_STDERR,
                                                        HasSubstr("failed to copy status argument")))
        .WillOnce(Return(0));

    // Act
    test_pinned_prompt_cli_process_status(screen_, arg); // [手順] - ステータスの設定を指示する。

    // Assert
    SUCCEED(); // [確認_異常系] - 複製失敗後も呼び出し元へ戻ること。
}

// 副命令と引数の区切りに、半角空白とタブ以外の空白 (\v、\f、\r) も使えることの確認
TEST_F(pinned_promptTest, process_status_splits_subcommand_at_every_field_space)
{
    // Arrange
    // [状態] - cplat_pinned_prompt_printf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, _, _)).WillByDefault(Return(0));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_pinned_prompt_status_set() が "text" を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_pinned_prompt_status_set() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_status_set(screen_, _, _, testing::StrEq("text")))
        .WillOnce(Return(CPLAT_OK));

    // Act
    // [手順] - 副命令の前に \r、副命令と引数の間に \v と \f を置いた文字列を指定して process_status() を呼び出す。
    test_pinned_prompt_cli_process_status(screen_, "\rset-top-left\v\ftext");

    // Assert
    // [確認_正常系] - SUCCEED() に到達すること。(process_status() が戻ることの確認)
    SUCCEED();
}

// LF を含む入力行を、コマンドを実行せずに標準エラー出力のチャネルへ伝えて、次の入力を読むことの確認
TEST_F(pinned_promptTest, main_reports_line_with_line_feed)
{
    // Arrange
    char program[] = "pinned-prompt";
    char *argv[] = {program, nullptr};

    // [状態] - cplat_pinned_prompt_create() から screen_ を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_create(_)).WillByDefault(Return(screen_));

    // [状態] - cplat_pinned_prompt_completion_set() から CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_completion_set(_, _, _)).WillByDefault(Return(CPLAT_OK));

    // [状態] - cplat_pinned_prompt_dispose() から戻るように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_dispose(_)).WillByDefault(Return());

    // [状態] - cplat_pinned_prompt_printf() から 0 を返すように既定動作を設定する。
    ON_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, _, _)).WillByDefault(Return(0));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - LF を含む行、EOF の順に 2 回読み取ること。(LF を含む行の quit を実行しないことの確認)
    // [Pre-Assert手順] - "quit\nhelp"、EOF の順で返す。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_readline_at(screen_, _, _, _, _))
        .WillOnce(input("quit\nhelp"))
        .WillOnce(Return(CPLAT_ERR_EOF));

    // [Pre-Assert確認_正常系] - 案内などの出力を任意の回数行うこと。
    EXPECT_CALL(mock_cplat_, cplat_pinned_prompt_printf(_, _, _)).Times(AnyNumber());

    // [Pre-Assert確認_異常系] - cplat_pinned_prompt_printf() が STDERR のチャネルと "line feed" を含む文字列を指定して 1 回呼び出されること。
    EXPECT_CALL(mock_cplat_,
                cplat_pinned_prompt_printf(screen_, CPLAT_PINNED_PROMPT_CHANNEL_STDERR, HasSubstr("line feed")))
        .Times(1);

    // Act
    int rc = __real_main(1, argv); // [手順] - 対話を開始する。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - EOF で正常終了すること。
}
