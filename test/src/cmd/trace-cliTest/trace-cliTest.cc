#include <testfw.h>
#include <mock_stdio.h>
#include <mock_cplat.h>
#include "trace-cli.h"

#include <vector>
#include <string>
#include <cstring>
#include <cstdint>
#include <cstdlib>

using testing::_;
using testing::AnyNumber;
using testing::AtLeast;
using testing::HasSubstr;
using testing::NiceMock;
using testing::Pointee;
using testing::Return;
using testing::StrEq;

namespace
{

static const char *const kRcSuccessTty = "\033[32mrc=0\033[0m\n";
static const char *const kRcErrorTty = "\033[31mrc=-1\033[0m\n";

static int copy_line(cplat_line_buffer *line, const char *src)
{
    delegate_real_cplat_line_buffer_dispose(line);
    line->data = delegate_real_cplat_strdup(src);
    if (line->data == nullptr)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    line->length = std::strlen(src);
    line->capacity = line->length + 1U;
    return CPLAT_OK;
}

} // namespace

class trace_cliTest : public Test
{
  protected:
    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;
    trace_cli_session session_{};
    cplat_tracer *handle_ = reinterpret_cast<cplat_tracer *>(static_cast<uintptr_t>(0x1234));

    // [サブ手順 名前=trace_cliTest.SetUp]
    void SetUp() override
    {
        trace_cli_session_init(&session_);
        // [状態] - cplat_isatty() から 1 を返すように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_isatty(CPLAT_STREAM_STDOUT)).WillByDefault(Return(1));
        // [状態] - cplat_tracer_dispose() から戻るように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_tracer_dispose(_)).WillByDefault(Return());
        // [状態] - printf() から 0 を返すように既定動作を設定する。
        ON_CALL(mock_stdio_, printf(_, _, _, _)).WillByDefault(Return(0));
        // [状態] - fprintf() から 0 を返すように既定動作を設定する。
        ON_CALL(mock_stdio_, fprintf(_, _, _, _, _)).WillByDefault(Return(0));
    }
    // [サブ手順終了]

    // [サブ手順 名前=trace_cliTest.TearDown]
    void TearDown() override
    {
        trace_cli_session_dispose(&session_);
    }
    // [サブ手順終了]
};

// 行の複製に失敗した場合はコマンドを実行しないことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_reports_copy_failure)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_異常系] - "exit" の複製を 1 回試みること。
    // [Pre-Assert手順] - cplat_strdup() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_strdup(StrEq("exit"))).WillOnce(Return(nullptr));
    // [Pre-Assert確認_異常系] - 複製失敗の診断を標準エラー出力に 1 回書くこと。
    // [Pre-Assert手順] - fprintf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, stderr, HasSubstr("入力行の複製に失敗"))).WillOnce(Return(0));

    // Act
    int rc = trace_cli_process_line(&session_, "exit"); // [手順] - 終了コマンドを渡す。

    // Assert
    EXPECT_EQ(-1, rc);                      // [確認_異常系] - エラーを返すこと。
    EXPECT_EQ(0, session_.exit_requested); // [確認_異常系] - 終了要求が設定されないこと。
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// create で handle が生成され、2 回目の create が拒否されることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_create_and_reject_second_create)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_tracer_create() が CPLAT_TRACER_CONCURRENCY_CALLER_MANAGED を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_create() から handle_ を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_create(CPLAT_TRACER_CONCURRENCY_CALLER_MANAGED)).WillOnce(Return(handle_));
    // [Pre-Assert確認_正常系] - create 成功時に printf() が "handle=created\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("handle=created\n"))).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - 2 回目の create で fprintf() が "既存の handle" を含む文字列を指定して 1 回呼び出されること。(操作エラーが出力されることの確認)
    // [Pre-Assert手順] - fprintf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("既存の handle"))).WillOnce(Return(0));

    // Act
    // [手順] - 1 回目の "create" を指定して trace_cli_process_line() を呼び出す。
    int first = trace_cli_process_line(&session_, "create");
    // [手順] - 続けて 2 回目の "create" を指定して trace_cli_process_line() を呼び出す。
    int second = trace_cli_process_line(&session_, "create");

    // Assert
    // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(1 回目が継続であることの確認)
    EXPECT_EQ(0, first);
    // [確認_異常系] - trace_cli_process_line() の戻り値が 0 より小さいこと。(2 回目がエラーであることの確認)
    EXPECT_LT(second, 0);
    // [確認_正常系] - session_.handle が handle_ と一致すること。(生成した handle が保持されることの確認)
    EXPECT_EQ(handle_, session_.handle);
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// set-file-level の null キーワードが NULL パスとして tracer API へ渡されることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_set_file_level_accepts_null_keyword)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_tracer_set_file_level() が handle_、nullptr、CPLAT_TRACE_LEVEL_INFO、0U、0、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_set_file_level() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_set_file_level(handle_, nullptr, CPLAT_TRACE_LEVEL_INFO, 0U, 0, 0))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が kRcSuccessTty と等しい文字列を指定して 1 回呼び出されること。(正常戻り値が緑の "rc=0" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcSuccessTty))).WillOnce(Return(0));

    // Act
    // [手順] - "set-file-level null INFO" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "set-file-level null INFO");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// set-os-level で tracer API がエラーの場合に赤の rc 表示となることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_set_os_level_colors_error_rc)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_tracer_set_os_level() が handle_、CPLAT_TRACE_LEVEL_INFO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_set_os_level() から -1 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_set_os_level(handle_, CPLAT_TRACE_LEVEL_INFO)).WillOnce(Return(-1));
    // [Pre-Assert確認_異常系] - printf() が kRcErrorTty と等しい文字列を指定して 1 回呼び出されること。(エラー戻り値が赤の "rc=-1" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcErrorTty))).WillOnce(Return(0));

    // Act
    // [手順] - "set-os-level INFO" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "set-os-level INFO");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// stdout が TTY でない場合に rc 表示へ ANSI 色を付けないことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_set_os_level_keeps_plain_rc_when_stdout_is_not_tty)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_isatty() が CPLAT_STREAM_STDOUT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_isatty() から 0 (非 TTY) を返す。
    EXPECT_CALL(mock_cplat_, cplat_isatty(CPLAT_STREAM_STDOUT)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - cplat_tracer_set_os_level() が handle_、CPLAT_TRACE_LEVEL_INFO を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_set_os_level() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_set_os_level(handle_, CPLAT_TRACE_LEVEL_INFO)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が "rc=0\n" と等しい文字列を指定して 1 回呼び出されること。(ANSI 色なしの "rc=0" が表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("rc=0\n"))).WillOnce(Return(0));

    // Act
    // [手順] - "set-os-level INFO" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "set-os-level INFO");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// dispose で保持中の handle が解放され session から外れることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_dispose_releases_handle)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_tracer_dispose() が任意の回数呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_dispose() から、後処理で発生する nullptr ハンドルの dispose に対して戻る。
    EXPECT_CALL(mock_cplat_, cplat_tracer_dispose(_)).Times(AnyNumber()).WillRepeatedly(Return());
    // [Pre-Assert確認_正常系] - cplat_tracer_dispose() が指す先が handle_ であるポインターを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_dispose() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_tracer_dispose(Pointee(handle_))).WillOnce(Return());
    // [Pre-Assert確認_正常系] - dispose 結果として printf() が "handle=disposed\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("handle=disposed\n"))).WillOnce(Return(0));

    // Act
    // [手順] - "dispose" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "dispose");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
    // [確認_正常系] - session_.handle が nullptr であること。(nullptr に戻ることの確認)
    EXPECT_EQ(nullptr, session_.handle);
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// write-hex の引用付き 16 進文字列とラベルが解析されて API へ渡されることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_write_hex_parses_quoted_hex_and_label)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_write_hex_at(handle_, CPLAT_TRACE_LEVEL_INFO, nullptr, _, 3U, StrEq("payload bytes")))
        .WillOnce(
            [](cplat_tracer *, cplat_trace_level, const cplat_utc_time *, const void *data, size_t size, const char *)
            {
                const unsigned char *bytes = static_cast<const unsigned char *>(data);
                EXPECT_EQ(
                    (size_t)3,
                    size); // [Pre-Assert確認_正常系] - size が 3 であること。(変換後データ長が 3 byte であることの確認)
                EXPECT_EQ(
                    (unsigned char)0x01,
                    bytes[0]); // [Pre-Assert確認_正常系] - bytes[0] が 0x01 であること。(先頭 byte であることの確認)
                EXPECT_EQ(
                    (unsigned char)0xAB,
                    bytes[1]); // [Pre-Assert確認_正常系] - bytes[1] が 0xAB であること。(2 byte 目であることの確認)
                EXPECT_EQ(
                    (unsigned char)0xFF,
                    bytes[2]); // [Pre-Assert確認_正常系] - bytes[2] が 0xFF であること。(3 byte 目であることの確認)
                return 0;
            }); // [Pre-Assert確認_正常系] - cplat_tracer_write_hex_at() が handle_、CPLAT_TRACE_LEVEL_INFO、nullptr、3U、"payload bytes" と等しい文字列を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_tracer_write_hex_at() から 0 を返す。
    // [Pre-Assert確認_正常系] - printf() が kRcSuccessTty と等しい文字列を指定して 1 回呼び出されること。(正常戻り値が緑の "rc=0" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcSuccessTty))).WillOnce(Return(0));

    // Act
    // [手順] - "write-hex INFO \"01 AB FF\" payload bytes" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "write-hex INFO \"01 AB FF\" payload bytes");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// writef が行末までを 1 つの message 文字列として API へ渡すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_writef_uses_message_as_single_string)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_tracer_writef_at() が handle_、CPLAT_TRACE_LEVEL_DEBUG、nullptr、"message with spaces" と等しい文字列を指定して 1 回呼び出されること。(空白を含む message 全体が渡されることの確認)
    // [Pre-Assert手順] - cplat_tracer_writef_at() から 0 を返す。
    EXPECT_CALL(mock_cplat_,
                cplat_tracer_writef_at(handle_, CPLAT_TRACE_LEVEL_DEBUG, nullptr, StrEq("message with spaces")))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が kRcSuccessTty と等しい文字列を指定して 1 回呼び出されること。(正常戻り値が緑の "rc=0" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcSuccessTty))).WillOnce(Return(0));

    // Act
    // [手順] - "writef DEBUG message with spaces" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "writef DEBUG message with spaces");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// handle 未生成でも get-os-level が NULL handle のまま API を呼び出すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_get_os_level_calls_api_with_null_handle)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_tracer_get_os_level() が nullptr を指定して 1 回呼び出されること。(handle 未生成の nullptr のまま呼び出されることの確認)
    // [Pre-Assert手順] - cplat_tracer_get_os_level() から WARNING を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_get_os_level(nullptr)).WillOnce(Return(CPLAT_TRACE_LEVEL_WARNING));
    // [Pre-Assert確認_正常系] - 取得結果として printf() が "level=WARNING(2)\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("level=WARNING(2)\n"))).WillOnce(Return(0));

    // Act
    // [手順] - "get-os-level" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "get-os-level");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// help でコマンド一覧が stdout に出力されることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_help_prints_command_list)
{
    // Arrange

    // Pre-Assert
    // [Pre-Assert確認_正常系] - printf() が任意の回数呼び出されること。
    // [Pre-Assert手順] - printf() から、help の複数行 stdout 出力に対して 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, _)).Times(AnyNumber()).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - printf() が "trace-cli" を含む文字列を指定して 1 回呼び出されること。(help 見出しが出力されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, HasSubstr("trace-cli"))).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が "write-hexf" を含む文字列を指定して 1 回呼び出されること。(コマンド一覧が出力されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, HasSubstr("write-hexf"))).WillOnce(Return(0));

    // Act
    // [手順] - "help" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "help");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// quit が終了要求として処理されることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_quit_requests_exit)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - "quit" を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "quit");

    // Assert
    EXPECT_EQ(1, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 1 であること。(終了要求であることの確認)
    // [確認_正常系] - session_.exit_requested が 1 であること。(終了要求が記録されることの確認)
    EXPECT_EQ(1, session_.exit_requested);
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// --help 指定時に usage を表示して正常終了することの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_prints_usage_on_help)
{
    // Arrange
    int argc = 2;
    const char *argv[] = {"trace-cli", "--help"}; // [状態] - main() に与える引数を "trace-cli", "--help" とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - 引数に "--help" を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// 対話モードで create から exit までの一連のコマンドが処理され handle が解放されることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_runs_interactive_sequence_and_disposes_handle)
{
    // Arrange
    int argc = 1;
    const char *argv[] = {
        "trace-cli"}; // [状態] - main() に与える引数をプログラム名 "trace-cli" のみとし、対話モードで起動する。
    std::vector<std::string> lines = {
        // [状態] - 対話入力として "create", "start", "write INFO hello world", "stop", "dispose", "exit" を順に供給する入力列を用意する。
        "create", "start", "write INFO hello world", "stop", "dispose", "exit",
    };
    size_t index = 0U;
    cplat_prompt *prompt_handle = reinterpret_cast<cplat_prompt *>(static_cast<uintptr_t>(0x5678));

    testing::Sequence io_seq;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_console_init()).WillOnce(Return());
    // [Pre-Assert確認_正常系] - cplat_prompt_create() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_prompt_create() から prompt_handle を返す。
    EXPECT_CALL(mock_cplat_, cplat_prompt_create(_)).WillOnce(Return(prompt_handle));
    // [Pre-Assert確認_正常系] - cplat_prompt_dispose() が prompt_handle を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_prompt_dispose() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_prompt_dispose(prompt_handle)).WillOnce(Return());
    // [Pre-Assert確認_正常系] - cplat_tracer_dispose() が任意の回数呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_dispose() から、後処理で発生する nullptr ハンドルの dispose に対して戻る。
    EXPECT_CALL(mock_cplat_, cplat_tracer_dispose(_)).Times(AnyNumber()).WillRepeatedly(Return());
    // [Pre-Assert確認_正常系] - create コマンドで cplat_tracer_create() が CPLAT_TRACER_CONCURRENCY_CALLER_MANAGED を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_create() から handle_ を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_create(CPLAT_TRACER_CONCURRENCY_CALLER_MANAGED)).WillOnce(Return(handle_));
    // [Pre-Assert確認_正常系] - cplat_tracer_get_state() が handle_ を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_get_state() から 1 回目は STOPPED、2 回目と 3 回目は STARTED、4 回目は STOPPED を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_get_state(handle_))
        .WillOnce(Return(CPLAT_TRACER_STATE_STOPPED))
        .WillOnce(Return(CPLAT_TRACER_STATE_STARTED))
        .WillOnce(Return(CPLAT_TRACER_STATE_STARTED))
        .WillOnce(Return(CPLAT_TRACER_STATE_STOPPED));
    // [Pre-Assert確認_正常系] - start コマンドで cplat_tracer_start() が handle_ を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_start() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_start(handle_)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - write コマンドで cplat_tracer_write_at() が handle_、CPLAT_TRACE_LEVEL_INFO、nullptr、"hello world" と等しい文字列を指定して 1 回呼び出されること。(message がそのまま渡されることの確認)
    // [Pre-Assert手順] - cplat_tracer_write_at() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_write_at(handle_, CPLAT_TRACE_LEVEL_INFO, nullptr, StrEq("hello world")))
        .WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - stop コマンドで cplat_tracer_stop() が handle_ を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_stop() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_stop(handle_)).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - dispose コマンドで cplat_tracer_dispose() が指す先が handle_ であるポインターを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_dispose() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_tracer_dispose(Pointee(handle_))).WillOnce(Return());
    // [Pre-Assert確認_正常系] - cplat_prompt_readline_fmt_at() が prompt_handle を指定して任意の回数呼び出されること。
    // [Pre-Assert手順] - cplat_prompt_readline_fmt_at() から、入力列を 1 行ずつ出力引数に設定して CPLAT_OK を返し、尽きたら CPLAT_ERR_EOF を返す。
    EXPECT_CALL(mock_cplat_, cplat_prompt_readline_fmt_at(prompt_handle, _, _, _, _, _))
        .WillRepeatedly(
            [&](cplat_prompt *, cplat_line_buffer *line, const char *, int, const char *, va_list) -> int
            {
                if (index >= lines.size())
                {
                    return CPLAT_ERR_EOF;
                }
                return copy_line(line, lines[index++].c_str());
            });
    // [Pre-Assert確認_正常系] - printf() が任意の回数呼び出されること。
    // [Pre-Assert手順] - printf() から、help を含むその他の stdout 出力に対して 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, _)).Times(AnyNumber()).WillRepeatedly(Return(0));
    // [Pre-Assert確認_正常系] - create 結果として printf() が "handle=created\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("handle=created\n"))).InSequence(io_seq).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が kRcSuccessTty と等しい文字列を指定して 1 回呼び出されること。(start の戻り値が緑の "rc=0" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcSuccessTty))).InSequence(io_seq).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が kRcSuccessTty と等しい文字列を指定して 1 回呼び出されること。(write の戻り値が緑の "rc=0" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcSuccessTty))).InSequence(io_seq).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - printf() が kRcSuccessTty と等しい文字列を指定して 1 回呼び出されること。(stop の戻り値が緑の "rc=0" として表示されることの確認)
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq(kRcSuccessTty))).InSequence(io_seq).WillOnce(Return(0));
    // [Pre-Assert確認_正常系] - dispose 結果として printf() が "handle=disposed\n" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - printf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, printf(_, _, _, StrEq("handle=disposed\n"))).InSequence(io_seq).WillOnce(Return(0));

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - 追加の引数なしの対話モードで __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    ON_CALL(mock_stdio_, fprintf(_, _, _, stderr, _))
        .WillByDefault(Invoke(
            delegate_real_fprintf)); // [状態] - 標準エラー出力への fprintf() を libc の処理へ委譲するように既定動作を設定する。
    const char *argv[] = {"trace-cli", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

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
    EXPECT_THAT(errors, HasSubstr("エラー: 標準出力へ書き込めませんでした。"));
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    ON_CALL(mock_stdio_, fprintf(_, _, _, stderr, _))
        .WillByDefault(Invoke(
            delegate_real_fprintf)); // [状態] - 標準エラー出力への fprintf() を libc の処理へ委譲するように既定動作を設定する。
    const char *argv[] = {"trace-cli", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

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
    EXPECT_THAT(errors, HasSubstr("エラー: 標準出力へ書き込めませんでした。"));
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    ON_CALL(mock_stdio_, fprintf(_, _, _, stderr, _))
        .WillByDefault(Invoke(
            delegate_real_fprintf)); // [状態] - 標準エラー出力への fprintf() を libc の処理へ委譲するように既定動作を設定する。
    const char *argv[] = {"trace-cli", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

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
    EXPECT_THAT(errors, HasSubstr("エラー: 標準出力へ書き込めませんでした。"));
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// 対話の終了の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_returns_failure_when_final_flush_fails)
{
    // Arrange
    ON_CALL(mock_stdio_, fprintf(_, _, _, stderr, _))
        .WillByDefault(Invoke(
            delegate_real_fprintf)); // [状態] - 標準エラー出力への fprintf() を libc の処理へ委譲するように既定動作を設定する。
    cplat_prompt *prompt_handle = reinterpret_cast<cplat_prompt *>(static_cast<uintptr_t>(0x5678));
    ON_CALL(mock_cplat_, cplat_prompt_create(_))
        .WillByDefault(Return(prompt_handle)); // [状態] - cplat_prompt_create() から prompt_handle を返す。
    ON_CALL(mock_cplat_, cplat_prompt_dispose(prompt_handle))
        .WillByDefault(Return()); // [状態] - cplat_prompt_dispose() から戻る。
    ON_CALL(mock_cplat_, cplat_prompt_readline_fmt_at(prompt_handle, _, _, _, _, _))
        .WillByDefault(
            [](cplat_prompt *, cplat_line_buffer *line, const char *, int, const char *, va_list) -> int
            {
                return copy_line(line, "exit");
            }); // [状態] - cplat_prompt_readline_fmt_at() から、入力行 "exit" を設定して CPLAT_OK を返す。
    const char *argv[] = {"trace-cli"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - fflush() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fflush() から EOF を返す。
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, stdout)).WillOnce(Return(EOF));

    // Act
    testing::internal::CaptureStderr();
    // [手順] - フラッシュが失敗する状態で、成功の経路の引数を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("エラー: 標準出力へ書き込めませんでした。"));
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// 対話の終了の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, main_returns_failure_when_final_stream_has_error)
{
    // Arrange
    ON_CALL(mock_stdio_, fprintf(_, _, _, stderr, _))
        .WillByDefault(Invoke(
            delegate_real_fprintf)); // [状態] - 標準エラー出力への fprintf() を libc の処理へ委譲するように既定動作を設定する。
    cplat_prompt *prompt_handle = reinterpret_cast<cplat_prompt *>(static_cast<uintptr_t>(0x5678));
    ON_CALL(mock_cplat_, cplat_prompt_create(_))
        .WillByDefault(Return(prompt_handle)); // [状態] - cplat_prompt_create() から prompt_handle を返す。
    ON_CALL(mock_cplat_, cplat_prompt_dispose(prompt_handle))
        .WillByDefault(Return()); // [状態] - cplat_prompt_dispose() から戻る。
    ON_CALL(mock_cplat_, cplat_prompt_readline_fmt_at(prompt_handle, _, _, _, _, _))
        .WillByDefault(
            [](cplat_prompt *, cplat_line_buffer *line, const char *, int, const char *, va_list) -> int
            {
                return copy_line(line, "exit");
            }); // [状態] - cplat_prompt_readline_fmt_at() から、入力行 "exit" を設定して CPLAT_OK を返す。
    const char *argv[] = {"trace-cli"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ferror() が stdout を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ferror() から 1 を返す。
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, stdout)).WillOnce(Return(1));

    // Act
    testing::internal::CaptureStderr();
    // [手順] - ストリームのエラーがある状態で、成功の経路の引数を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("エラー: 標準出力へ書き込めませんでした。"));
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// 項目の区切りの 5 文字 (半角空白、\t、\v、\f、\r) のどれでも字句を区切れることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_splits_tokens_at_every_field_space)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_tracer_set_file_level() が handle_、nullptr、CPLAT_TRACE_LEVEL_INFO、0U、0、0 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_tracer_set_file_level() から 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_tracer_set_file_level(handle_, nullptr, CPLAT_TRACE_LEVEL_INFO, 0U, 0, 0))
        .WillOnce(Return(0));

    // Act
    // [手順] - 行頭に \t と \v、字句の間に \f と \r、行末に半角空白と \t を置いた行を指定して trace_cli_process_line() を呼び出す。
    int rc = trace_cli_process_line(&session_, "\t\vset-file-level\fnull\rINFO \t");

    // Assert
    EXPECT_EQ(0, rc); // [確認_正常系] - trace_cli_process_line() の戻り値が 0 であること。(継続であることの確認)
}
// [サブ手順参照 名前=trace_cliTest.TearDown]

// 行の途中に LF を含む入力を、コマンドを実行せずにエラーにすることの確認
// [サブ手順参照 名前=trace_cliTest.SetUp]
TEST_F(trace_cliTest, process_line_rejects_line_with_line_feed)
{
    // Arrange
    session_.handle = handle_; // [状態] - 既存 handle を持つ session とする。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_tracer_set_file_level() が呼び出されないこと。
    EXPECT_CALL(mock_cplat_, cplat_tracer_set_file_level(_, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - fprintf() が "改行を含めることはできません" を含む文字列を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - fprintf() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("改行を含めることはできません")))
        .Times(2)
        .WillRepeatedly(Return(0));

    // Act
    // [手順] - 字句の間に LF がある行を指定して trace_cli_process_line() を呼び出す。
    int unquoted_rc = trace_cli_process_line(&session_, "set-file-level null\nINFO");
    // [手順] - 引用符で囲んだ字句の中に LF がある行を指定して trace_cli_process_line() を呼び出す。
    int quoted_rc = trace_cli_process_line(&session_, "set-file-level \"a\nb\" INFO");

    // Assert
    // [確認_異常系] - 字句の間に LF がある行の trace_cli_process_line() の戻り値が 0 より小さいこと。
    EXPECT_LT(unquoted_rc, 0);
    // [確認_異常系] - 引用符の中に LF がある行の trace_cli_process_line() の戻り値が 0 より小さいこと。
    EXPECT_LT(quoted_rc, 0);
}
// [サブ手順参照 名前=trace_cliTest.TearDown]
