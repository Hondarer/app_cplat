#include <testfw.h>
#include <mock_stdio.h>
#include <mock_cplat.h>

#include <cstdio>
#include <cstdlib>
#include <string>

#if defined(PLATFORM_LINUX)
extern "C"
{
#include "bench_case.h"
}
#endif

namespace
{

// 測定用ファイルと CSV を置く一時ディレクトリを返す。
std::string temp_dir()
{
#if defined(_WIN32)
    char *dir = nullptr;
    size_t length = 0;
    std::string result = ".";

    if (_dupenv_s(&dir, &length, "TEMP") == 0 && dir != nullptr && dir[0] != '\0')
    {
        result = dir;
    }
    free(dir);
    return result;
#else
    return "/tmp";
#endif
}

} // namespace

class bench_ioTest : public Test
{
  protected:
    bench_ioTest()
    {
        // bench-io.c の単体テストでは shutdown.c を対象外とし、登録 API をフェイクする。
        ON_CALL(mock_cplat_, cplat_shutdown_register(_, _)).WillByDefault(Return(CPLAT_OK));
    }

    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;
};
// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(bench_ioTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    const char *argv[] = {"bench-io", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("error: failed to write stdout"));
}

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(bench_ioTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    const char *argv[] = {"bench-io", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("error: failed to write stdout"));
}

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(bench_ioTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    const char *argv[] = {"bench-io", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("error: failed to write stdout"));
}

// 測定結果の表の出力の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(bench_ioTest, main_returns_failure_when_final_flush_fails)
{
    // Arrange
    std::string dir = temp_dir(); // [状態] - 測定用ファイルを置く一時ディレクトリを用意する。
    const char *argv[] = {"bench-io", "--sizes",   "4K",         "--trials", "1",     "--min-ms", "1",
                          "--apis",   "stdio-rec", "--patterns", "seq-read", "--dir", dir.c_str()};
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
    EXPECT_THAT(errors, HasSubstr("error: failed to write stdout"));
}

// 測定結果の表の出力の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(bench_ioTest, main_returns_failure_when_final_stream_has_error)
{
    // Arrange
    std::string dir = temp_dir(); // [状態] - 測定用ファイルを置く一時ディレクトリを用意する。
    const char *argv[] = {"bench-io", "--sizes",   "4K",         "--trials", "1",     "--min-ms", "1",
                          "--apis",   "stdio-rec", "--patterns", "seq-read", "--dir", dir.c_str()};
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
    EXPECT_THAT(errors, HasSubstr("error: failed to write stdout"));
}

// CSV の書き込みの失敗を閉じる前の ferror() で検出し、終了コード 1 と診断を返すことの確認
TEST_F(bench_ioTest, main_returns_failure_when_csv_stream_has_error)
{
    // Arrange
    std::string dir = temp_dir(); // [状態] - 測定用ファイルと CSV を置く一時ディレクトリを用意する。
    std::string csv_path = dir + "/bench-ioTest.csv";
    const char *argv[] = {"bench-io", "--sizes", "4K",        "--trials",  "1",
                          "--min-ms", "1",       "--apis",    "stdio-rec", "--patterns",
                          "seq-read", "--dir",   dir.c_str(), "--csv",     csv_path.c_str()};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_異常系] - ferror() が任意の回数呼び出されること。(標準出力の検査は libc の処理へ委譲する)
    // [Pre-Assert確認_異常系] - ferror() が CSV のストリームを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ferror() から 1 を返す。
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, Ne(stdout))).WillOnce(Return(1));

    // Act
    testing::internal::CaptureStderr();
    // [手順] - CSV のストリームにエラーがある状態で、CSV の出力を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(1, rc); // [確認_異常系] - __real_main() の戻り値が 1 であること。
    // [確認_異常系] - 標準エラー出力に CSV の書き込みの失敗の診断が出ること。
    EXPECT_THAT(errors, HasSubstr("error: failed to write " + csv_path));

    // Cleanup
    (void)std::remove(csv_path.c_str());
}

// 通常サイズのファイル作成が失敗し --huge を指定した場合に --huge 省略の診断を標準エラー出力へ出すことの確認
TEST_F(bench_ioTest, main_reports_huge_skip_when_earlier_size_fails)
{
    // Arrange
    std::string dir = temp_dir(); // [状態] - 測定用ファイルを置く一時ディレクトリを用意する。
    const char *argv[] = {"bench-io", "--sizes",   "4K",         "--trials", "1",     "--min-ms",  "1",
                          "--apis",   "stdio-rec", "--patterns", "seq-read", "--dir", dir.c_str(), "--huge"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, Not(StrEq("wb")), _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 書き込み用以外の cplat_fopen() が任意の回数呼び出されること。(Linux の環境情報の収集は実体へ委譲する)
    // [Pre-Assert確認_異常系] - 書き込み用ファイルのオープンが 1 回だけ呼び出され、1 [GiB] のファイルを作らないこと。
    // [Pre-Assert手順] - cplat_fopen() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, StrEq("wb"), _)).Times(1).WillOnce(Return(nullptr));

    // Act
    testing::internal::CaptureStderr();
    // [手順] - 通常サイズのファイル作成を失敗させ、--huge を指定して __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に --huge 省略の通知が出ること。
    EXPECT_THAT(errors, HasSubstr("error: --huge skipped due to earlier failures"));
}

// 通常サイズのファイル作成が失敗し --huge を指定しない場合に --huge 省略の診断を出さないことの確認
TEST_F(bench_ioTest, main_does_not_report_huge_skip_without_huge_option)
{
    // Arrange
    std::string dir = temp_dir(); // [状態] - 測定用ファイルを置く一時ディレクトリを用意する。
    const char *argv[] = {"bench-io", "--sizes",   "4K",         "--trials", "1",     "--min-ms", "1",
                          "--apis",   "stdio-rec", "--patterns", "seq-read", "--dir", dir.c_str()};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, Not(StrEq("wb")), _))
        .Times(
            AnyNumber()); // [Pre-Assert確認_正常系] - 書き込み用以外の cplat_fopen() が任意の回数呼び出されること。(Linux の環境情報の収集は実体へ委譲する)
    // [Pre-Assert確認_異常系] - 書き込み用ファイルのオープンが 1 回だけ呼び出されること。
    // [Pre-Assert手順] - cplat_fopen() から nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, StrEq("wb"), _)).Times(1).WillOnce(Return(nullptr));

    // Act
    testing::internal::CaptureStderr();
    // [手順] - 通常サイズのファイル作成を失敗させ、--huge を指定せずに __real_main() を呼び出す。
    int rc = __real_main(argc, (char **)&argv);
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に --huge 省略の通知が出ないこと。
    EXPECT_THAT(errors, Not(HasSubstr("error: --huge skipped due to earlier failures")));
}

#if defined(PLATFORM_LINUX)
// 上限を超えた行の途中を CPU 名と誤認せず、次の行を調べることの確認
TEST_F(bench_ioTest, collect_environment_reads_model_after_overlong_line)
{
    // Arrange
    bench_environment env{};
    FILE *stream = std::tmpfile();
    ASSERT_NE(nullptr, stream); // [状態確認] - 一時ファイルを開けたこと。
    const std::string contents = std::string(255U, 'x') + "model name: fragment" +
                                 std::string(CPLAT_LINE_BUFFER_MAX_BYTES_DEFAULT, 'x') + "\nmodel name\t: Test CPU\r\n";
    ASSERT_EQ(contents.size(), std::fwrite(contents.data(), 1U, contents.size(), stream)); // [状態確認] - 全文を書けたこと。
    std::rewind(stream);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - /proc/cpuinfo をバイナリモードで 1 回開くこと。
    // [Pre-Assert手順] - cplat_fopen() から一時ファイルを返す。収集処理が閉じる。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/proc/cpuinfo"), StrEq("rb"), _)).WillOnce(Return(stream));

    // Act
    bench_report_collect_environment("/tmp", &env); // [手順] - 測定環境を取得する。

    // Assert
    EXPECT_STREQ("Test CPU", env.cpu_model); // [確認_正常系] - 次の行から CPU 名を取得すること。
}
#endif

// --min-ms と --trials に範囲の外の値を指定した場合に、範囲を含む解析の誤りを表示して、測定せずに異常終了することの確認
TEST_F(bench_ioTest, main_rejects_min_ms_and_trials_out_of_range)
{
    // Arrange
    // [状態] - --min-ms に下限より小さい 0、--trials に下限より小さい 0 と上限より大きい 33 を指定する引数を用意する。
    const char *min_ms_argv[] = {"bench-io", "--sizes", "4K", "--min-ms", "0"};
    const char *trials_low_argv[] = {"bench-io", "--sizes", "4K", "--trials", "0"};
    const char *trials_high_argv[] = {"bench-io", "--sizes", "4K", "--trials", "33"};

    // Pre-Assert

    // Act
    testing::internal::CaptureStderr();
    // [手順] - --min-ms 0 を指定して __real_main() を呼び出す。
    int min_ms_rc = __real_main(5, const_cast<char **>(min_ms_argv));
    std::string min_ms_errors = testing::internal::GetCapturedStderr();
    testing::internal::CaptureStderr();
    // [手順] - --trials 0 を指定して __real_main() を呼び出す。
    int trials_low_rc = __real_main(5, const_cast<char **>(trials_low_argv));
    std::string trials_low_errors = testing::internal::GetCapturedStderr();
    testing::internal::CaptureStderr();
    // [手順] - --trials 33 を指定して __real_main() を呼び出す。
    int trials_high_rc = __real_main(5, const_cast<char **>(trials_high_argv));
    std::string trials_high_errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE,
              min_ms_rc); // [確認_異常系] - --min-ms 0 の __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に "error: value of '--min-ms' must be at least 1" が出ること。
    EXPECT_THAT(min_ms_errors, HasSubstr("error: value of '--min-ms' must be at least 1"));
    EXPECT_EQ(EXIT_FAILURE,
              trials_low_rc); // [確認_異常系] - --trials 0 の __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に "error: value of '--trials' must be between 1 and 32" が出ること。
    EXPECT_THAT(trials_low_errors, HasSubstr("error: value of '--trials' must be between 1 and 32"));
    EXPECT_EQ(EXIT_FAILURE,
              trials_high_rc); // [確認_異常系] - --trials 33 の __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に "error: value of '--trials' must be between 1 and 32" が出ること。
    EXPECT_THAT(trials_high_errors, HasSubstr("error: value of '--trials' must be between 1 and 32"));
}
