#include <testfw.h>

#include <mock_cplat.h>
#include <mock_stdio.h>

#include <cstdlib>
#include <string>

class hashtable_required_sizeTest : public Test
{
  protected:
    hashtable_required_sizeTest()
    {
        ON_CALL(mock_cplat_, cplat_shutdown_register(_, _)).WillByDefault(Return(CPLAT_OK));
    }

    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;
};

// 必須オプションを指定して実行した場合に正常終了することの確認
TEST_F(hashtable_required_sizeTest, main_prints_required_size)
{
    // Arrange
    const char *argv[] = {"hashtable-required-size", "--capacity=4", "--key-size=8", "--value-size=8"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert

    // Act
    // [手順] - 必須オプションを指定して __real_main() を呼び出す。
    int actual_ret = __real_main(argc, const_cast<char **>(argv));

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, actual_ret); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}

// レコード時刻オプションを指定して実行した場合に正常終了することの確認
TEST_F(hashtable_required_sizeTest, main_accepts_record_timestamp_flag)
{
    // Arrange
    const char *argv[] = {"hashtable-required-size", "--capacity=4", "--key-size=8", "--value-size=8",
                          "--record-timestamp"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert

    // Act
    // [手順] - レコード時刻を指定して __real_main() を呼び出す。
    int actual_ret = __real_main(argc, const_cast<char **>(argv));

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, actual_ret); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}

// 必須オプションを省略して実行した場合に異常終了することの確認
TEST_F(hashtable_required_sizeTest, main_rejects_missing_options)
{
    // Arrange
    const char *argv[] = {"hashtable-required-size"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert

    // Act
    // [手順] - オプションを指定しない状態で __real_main() を呼び出す。
    int actual_ret = __real_main(argc, const_cast<char **>(argv));

    // Assert
    EXPECT_NE(EXIT_SUCCESS, actual_ret); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(hashtable_required_sizeTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    const char *argv[] = {"hashtable-required-size", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("failed to write stdout."));
}

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(hashtable_required_sizeTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    const char *argv[] = {"hashtable-required-size", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("failed to write stdout."));
}

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(hashtable_required_sizeTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    const char *argv[] = {"hashtable-required-size", "--help"};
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
    EXPECT_THAT(errors, HasSubstr("failed to write stdout."));
}

// --capacity と --value-align に範囲の外の値を指定した場合に、範囲を含む解析の誤りを表示して異常終了することの確認
TEST_F(hashtable_required_sizeTest, main_rejects_capacity_and_value_align_out_of_range)
{
    // Arrange
    // [状態] - --capacity に下限より小さい 0、--value-align に下限より小さい -1 を指定する引数を用意する。
    const char *capacity_argv[] = {"hashtable-required-size", "--capacity=0", "--key-size=8", "--value-size=8"};
    const char *align_argv[] = {"hashtable-required-size", "--capacity=4", "--key-size=8", "--value-size=8",
                                "--value-align=-1"};
    // [状態] - --capacity に下限の 1、--value-align に下限の 0 を指定する引数を用意する。
    const char *lower_bound_argv[] = {"hashtable-required-size", "--capacity=1", "--key-size=8", "--value-size=8",
                                      "--value-align=0"};

    // Pre-Assert

    // Act
    testing::internal::CaptureStderr();
    // [手順] - --capacity=0 を指定して __real_main() を呼び出す。
    int capacity_ret = __real_main(4, const_cast<char **>(capacity_argv));
    std::string capacity_errors = testing::internal::GetCapturedStderr();
    testing::internal::CaptureStderr();
    // [手順] - --value-align=-1 を指定して __real_main() を呼び出す。
    int align_ret = __real_main(5, const_cast<char **>(align_argv));
    std::string align_errors = testing::internal::GetCapturedStderr();
    // [手順] - --capacity=1 と --value-align=0 を指定して __real_main() を呼び出す。
    int lower_bound_ret = __real_main(5, const_cast<char **>(lower_bound_argv));

    // Assert
    EXPECT_EQ(EXIT_FAILURE,
              capacity_ret); // [確認_異常系] - --capacity=0 の __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に "error: value of '--capacity' must be at least 1" が出ること。
    EXPECT_THAT(capacity_errors, HasSubstr("error: value of '--capacity' must be at least 1"));
    EXPECT_EQ(EXIT_FAILURE,
              align_ret); // [確認_異常系] - --value-align=-1 の __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力に "error: value of '--value-align' must be at least 0" が出ること。
    EXPECT_THAT(align_errors, HasSubstr("error: value of '--value-align' must be at least 0"));
    // [確認_正常系] - 下限の値を指定した __real_main() の戻り値が EXIT_SUCCESS であること。
    EXPECT_EQ(EXIT_SUCCESS, lower_bound_ret);
}

// 選択された形式で必要な大きさのオプションを省略、または 0 以下にした場合に、引数解析の誤りと同じ書式で表示して異常終了することの確認
TEST_F(hashtable_required_sizeTest, main_reports_selected_size_errors_as_validation_errors)
{
    // Arrange
    // [状態] - 固定長のキーを使う指定のまま --key-size を省略する引数と、0 を指定する引数を用意する。
    const char *missing_key_argv[] = {"hashtable-required-size", "--capacity=4", "--value-size=8"};
    const char *zero_key_argv[] = {"hashtable-required-size", "--capacity=4", "--key-size=0", "--value-size=8"};
    // [状態] - 可変長の値を使う指定で --value-storage-size を省略する引数と、負の数を指定する引数を用意する。
    const char *missing_storage_argv[] = {"hashtable-required-size", "--capacity=4", "--key-size=8", "--variable-value",
                                          "--value-size=8"};
    const char *negative_storage_argv[] = {"hashtable-required-size", "--capacity=4", "--key-size=8",
                                           "--variable-value", "--value-storage-size=-1"};
    // [状態] - 可変長のキーと値を使う指定で、必要な大きさだけを指定する引数を用意する。
    const char *variable_argv[] = {"hashtable-required-size", "--capacity=4",     "--variable-key",
                                   "--key-storage-size=64",   "--variable-value", "--value-storage-size=64"};

    // Pre-Assert

    // Act
    testing::internal::CaptureStderr();
    // [手順] - --key-size を省略して __real_main() を呼び出す。
    int missing_key_ret = __real_main(3, const_cast<char **>(missing_key_argv));
    std::string missing_key_errors = testing::internal::GetCapturedStderr();
    testing::internal::CaptureStderr();
    // [手順] - --key-size=0 を指定して __real_main() を呼び出す。
    int zero_key_ret = __real_main(4, const_cast<char **>(zero_key_argv));
    std::string zero_key_errors = testing::internal::GetCapturedStderr();
    testing::internal::CaptureStderr();
    // [手順] - --variable-value を指定し、--value-storage-size を省略して __real_main() を呼び出す。
    int missing_storage_ret = __real_main(5, const_cast<char **>(missing_storage_argv));
    std::string missing_storage_errors = testing::internal::GetCapturedStderr();
    testing::internal::CaptureStderr();
    // [手順] - --variable-value と --value-storage-size=-1 を指定して __real_main() を呼び出す。
    int negative_storage_ret = __real_main(5, const_cast<char **>(negative_storage_argv));
    std::string negative_storage_errors = testing::internal::GetCapturedStderr();
    // [手順] - 可変長のキーと値に必要な大きさだけを指定して __real_main() を呼び出す。
    int variable_ret = __real_main(6, const_cast<char **>(variable_argv));

    // Assert
    EXPECT_EQ(
        EXIT_FAILURE,
        missing_key_ret); // [確認_異常系] - --key-size を省略した __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力が "error: '--key-size' is required\n" で始まること。
    EXPECT_THAT(missing_key_errors, StartsWith("error: '--key-size' is required\n"));
    EXPECT_EQ(EXIT_FAILURE,
              zero_key_ret); // [確認_異常系] - --key-size=0 の __real_main() の戻り値が EXIT_FAILURE であること。
    // [確認_異常系] - 標準エラー出力が "error: value of '--key-size' is out of range\n" で始まること。
    EXPECT_THAT(zero_key_errors, StartsWith("error: value of '--key-size' is out of range\n"));
    // [確認_異常系] - --value-storage-size を省略した __real_main() の戻り値が EXIT_FAILURE であること。
    EXPECT_EQ(EXIT_FAILURE, missing_storage_ret);
    // [確認_異常系] - 標準エラー出力が "error: '--value-storage-size' is required\n" で始まること。
    EXPECT_THAT(missing_storage_errors, StartsWith("error: '--value-storage-size' is required\n"));
    // [確認_異常系] - --value-storage-size=-1 の __real_main() の戻り値が EXIT_FAILURE であること。
    EXPECT_EQ(EXIT_FAILURE, negative_storage_ret);
    // [確認_異常系] - 標準エラー出力が "error: value of '--value-storage-size' is out of range\n" で始まること。
    EXPECT_THAT(negative_storage_errors, StartsWith("error: value of '--value-storage-size' is out of range\n"));
    // [確認_正常系] - 可変長のキーと値に必要な大きさだけを指定した __real_main() の戻り値が EXIT_SUCCESS であること。
    EXPECT_EQ(EXIT_SUCCESS, variable_ret);
}
