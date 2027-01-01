#include <testfw.h>
#include <mock_stdio.h>
#include <mock_cplat.h>
#include <cplat/base/macro.h>

#include <cstdlib>
#include <string>

class string_catalog_filter_required_sizeTest : public Test
{
  protected:
    string_catalog_filter_required_sizeTest()
    {
        // string-catalog-filter-required-size.c の単体テストでは shutdown.c を対象外とし、登録 API をフェイクする。
        ON_CALL(mock_cplat_, cplat_shutdown_register(_, _)).WillByDefault(Return(CPLAT_OK));
    }

    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;
};

// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(string_catalog_filter_required_sizeTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    const char *argv[] = {"string-catalog-filter-required-size", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("failed to write stdout."));
}

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(string_catalog_filter_required_sizeTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    const char *argv[] = {"string-catalog-filter-required-size", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("failed to write stdout."));
}

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(string_catalog_filter_required_sizeTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    const char *argv[] = {"string-catalog-filter-required-size", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("failed to write stdout."));
}

// --line-capacity と --line-width の下限と上限を受け付け、その外側の値を、範囲を含む解析の誤りとして異常終了することの確認
TEST_F(string_catalog_filter_required_sizeTest, main_checks_line_capacity_and_line_width_range)
{
    // Arrange
    // [状態] - 行数と行幅の下限 (1、8) と上限 (1024、1024) を指定する引数を用意する。
    const char *lower_argv[] = {"string-catalog-filter-required-size", "--line-capacity", "1", "--line-width", "8"};
    const char *upper_argv[] = {"string-catalog-filter-required-size", "--line-capacity", "1024", "--line-width",
                                "1024"};

    // [状態] - 行数が 0 と 1025、行幅が 7 と 1025 の引数を用意する。
    const char *capacity_low_argv[] = {"string-catalog-filter-required-size", "--line-capacity", "0", "--line-width",
                                       "8"};
    const char *capacity_high_argv[] = {"string-catalog-filter-required-size", "--line-capacity", "1025",
                                        "--line-width", "8"};
    const char *width_low_argv[] = {"string-catalog-filter-required-size", "--line-capacity", "1", "--line-width", "7"};
    const char *width_high_argv[] = {"string-catalog-filter-required-size", "--line-capacity", "1", "--line-width",
                                     "1025"};
    const char *const *out_of_range_argv[] = {capacity_low_argv, capacity_high_argv, width_low_argv, width_high_argv};
    int out_of_range_rc[4] = {0};
    std::string out_of_range_errors[4];

    // Pre-Assert

    // Act
    // [手順] - 下限の行数と行幅を指定して __real_main() を呼び出す。
    int lower_rc = __real_main(5, const_cast<char **>(lower_argv));

    // [手順] - 上限の行数と行幅を指定して __real_main() を呼び出す。
    int upper_rc = __real_main(5, const_cast<char **>(upper_argv));

    for (size_t index = 0U; index < 4U; index++)
    {
        testing::internal::CaptureStderr();

        // [手順] - 範囲の外の行数または行幅を指定して __real_main() を呼び出す。4 回実施。
        out_of_range_rc[index] = __real_main(5, const_cast<char **>(out_of_range_argv[index]));
        out_of_range_errors[index] = testing::internal::GetCapturedStderr();
    }

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, lower_rc); // [確認_正常系] - 下限の値の __real_main() の戻り値が EXIT_SUCCESS であること。
    EXPECT_EQ(EXIT_SUCCESS, upper_rc); // [確認_正常系] - 上限の値の __real_main() の戻り値が EXIT_SUCCESS であること。

    for (size_t index = 0U; index < 4U; index++)
    {
        SCOPED_TRACE(index);

        // [確認_異常系 回数=4] - __real_main() の戻り値が EXIT_FAILURE であること。
        EXPECT_EQ(EXIT_FAILURE, out_of_range_rc[index]);
    }

    // [確認_異常系] - 行数が 0 の標準エラー出力に "error: value of '--line-capacity' must be between 1 and 1024" が出ること。
    EXPECT_THAT(out_of_range_errors[0], HasSubstr("error: value of '--line-capacity' must be between 1 and 1024"));

    // [確認_異常系] - 行数が 1025 の標準エラー出力に "error: value of '--line-capacity' must be between 1 and 1024" が出ること。
    EXPECT_THAT(out_of_range_errors[1], HasSubstr("error: value of '--line-capacity' must be between 1 and 1024"));

    // [確認_異常系] - 行幅が 7 の標準エラー出力に "error: value of '--line-width' must be between 8 and 1024" が出ること。
    EXPECT_THAT(out_of_range_errors[2], HasSubstr("error: value of '--line-width' must be between 8 and 1024"));

    // [確認_異常系] - 行幅が 1025 の標準エラー出力に "error: value of '--line-width' must be between 8 and 1024" が出ること。
    EXPECT_THAT(out_of_range_errors[3], HasSubstr("error: value of '--line-width' must be between 8 and 1024"));
}
