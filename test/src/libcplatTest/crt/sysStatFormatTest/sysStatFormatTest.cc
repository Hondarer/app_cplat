#include <string>
#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/result.h>
#include <cplat/crt/path.h>
#include <cplat/crt/sys/stat.h>
#include <string.h>

class sysStatFormatTest : public Test
{
};

// buf が NULL の場合に cplat_stat を呼び出さず CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
TEST_F(sysStatFormatTest, test_null_buf)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_stat(_, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_stat() が呼び出されないこと。

    // Act
    int actual_ret = cplat_stat_fmt(nullptr, nullptr, "test_%d.txt",
                                    1); // [手順] - buf に nullptr を渡して cplat_stat_fmt() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_stat_fmt() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// format が NULL の場合に cplat_stat を呼び出さず CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
TEST_F(sysStatFormatTest, test_null_format)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file_stat_t st;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_stat(_, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_stat() が呼び出されないこと。

    // Act
    int actual_ret =
        cplat_stat_fmt(&st, nullptr, nullptr); // [手順] - format に nullptr を渡して cplat_stat_fmt() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_stat_fmt() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// フォーマット結果がバッファー サイズを超える場合に cplat_stat を呼び出さず CPLAT_ERR_BUFFER_TOO_SMALL を返すことの確認
TEST_F(sysStatFormatTest, test_buffer_overflow)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file_stat_t st;
    // [状態] - 書式化のバッファー (PLATFORM_LONG_PATH_UTF8_SIZE バイト) を超えるファイル名を用意する。
    std::string long_string((size_t)PLATFORM_LONG_PATH_UTF8_SIZE, 'a');

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_stat(_, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_stat() が呼び出されないこと。

    // Act
    int actual_ret = cplat_stat_fmt(
        &st, nullptr, "%s.txt",
        long_string.c_str()); // [手順] - バッファー サイズを超えるファイル名を指定して cplat_stat_fmt() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_stat_fmt() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
}

// フォーマット文字列を展開したファイル名で cplat_stat が呼び出されることの確認
TEST_F(sysStatFormatTest, test_successful_call_with_format)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file_stat_t st;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_stat() が &st、"test_123.txt" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_stat() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_stat(&st, _, StrEq("test_123.txt"))).WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_stat_fmt(
        &st, nullptr, "test_%d.txt",
        123); // [手順] - フォーマット文字列 "test_%d.txt" と引数 123 を指定して cplat_stat_fmt() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_stat_fmt() の戻り値が CPLAT_OK であること。
}

// 複数のフォーマット パラメーターを展開したファイル名で cplat_stat が呼び出されることの確認
TEST_F(sysStatFormatTest, test_successful_call_with_multiple_parameters)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file_stat_t st;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_stat() が &st、"output_1_2_3.txt" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_stat() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_stat(&st, _, StrEq("output_1_2_3.txt"))).WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_stat_fmt(
        &st, nullptr, "output_%d_%d_%d.txt", 1, 2,
        3); // [手順] - フォーマット文字列 "output_%d_%d_%d.txt" と引数 1, 2, 3 を指定して cplat_stat_fmt() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_stat_fmt() の戻り値が CPLAT_OK であること。
}

// cplat_stat が失敗した場合に、その結果コードをそのまま返すことの確認
TEST_F(sysStatFormatTest, test_stat_returns_error)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file_stat_t st;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_stat() が &st、"nonexistent.txt" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_stat() から CPLAT_ERR_NOT_FOUND を返す。
    EXPECT_CALL(mock_cplat, cplat_stat(&st, _, StrEq("nonexistent.txt"))).WillOnce(Return(CPLAT_ERR_NOT_FOUND));

    // Act
    int actual_ret = cplat_stat_fmt(
        &st, nullptr,
        "nonexistent.txt"); // [手順] - 存在しないファイル名 "nonexistent.txt" を指定して cplat_stat_fmt() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_stat_fmt() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
}

// format が NULL の場合に cplat_mkdir を呼び出さず CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
TEST_F(sysStatFormatTest, mkdir_fmt_rejects_null_format)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_mkdir(_, _))
        .Times(0); // [Pre-Assert確認_異常系] - cplat_mkdir() が呼び出されないこと。

    // Act
    const int result =
        cplat_mkdir_fmt(nullptr, nullptr); // [手順] - format に nullptr を指定して cplat_mkdir_fmt() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_mkdir_fmt() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
}

// フォーマット文字列を展開したパスで cplat_mkdir が呼び出されることの確認
TEST_F(sysStatFormatTest, mkdir_fmt_passes_formatted_path)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_mkdir() が "temporary_42" と等しい文字列、&detail を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_mkdir() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_mkdir(StrEq("temporary_42"), &detail)).WillOnce(Return(CPLAT_OK));

    // Act
    const int result =
        cplat_mkdir_fmt(&detail, "temporary_%d", 42); // [手順] - 書式引数 42 を指定して cplat_mkdir_fmt() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_mkdir_fmt() の戻り値が CPLAT_OK であること。
}

#if defined(PLATFORM_WINDOWS)
// 260 バイト超かつ UTF-16 で 260 文字未満の非 ASCII パスが展開されることの確認 (Windows)
TEST_F(sysStatFormatTest, mkdir_fmt_accepts_non_ascii_path_over_260_bytes_windows)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    std::string base = "C:/";
    for (int i = 0; i < 100; ++i)
    {
        base += "\xE3\x81\x82";
    }
    std::string expected_path = base + "_dir"; // [状態] - 260 バイト超・UTF-16 260 文字未満の期待パスを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_mkdir() が書式展開されたパスを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_mkdir() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_mkdir(StrEq(expected_path.c_str()), _)).WillOnce(Return(CPLAT_OK));

    // Act
    int actual_ret = cplat_mkdir_fmt(
        nullptr, "%s_dir",
        base.c_str()); // [手順] - 260 バイト超の非 ASCII パスを書式指定して cplat_mkdir_fmt() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_mkdir_fmt() の戻り値が CPLAT_OK であること。
}
#endif /* PLATFORM_WINDOWS */
