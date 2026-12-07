#include <testfw.h>
#include <cplat/base/result.h>
#include <cplat/crt/path.h>
#include <errno.h>
#include <string.h>

class pathNameDirnameTest : public Test
{
};

// 複数階層パスから親ディレクトリが取り出せることの確認
TEST_F(pathNameDirnameTest, returns_parent_of_nested_path)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "a/b/c"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_path_dirname() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a/b", actual);     // [確認_正常系] - actual が "a/b" であること。
}

// セパレータを含まないパスで "." が返ることの確認
TEST_F(pathNameDirnameTest, returns_dot_when_no_separator)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "c"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_path_dirname() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(".", actual);       // [確認_正常系] - actual が "." であること。
}

// ルートのみのパスでルートが返ることの確認
TEST_F(pathNameDirnameTest, returns_root_for_root_path)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "/"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_path_dirname() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("/", actual);       // [確認_正常系] - actual が "/" であること。
}

// ルート直下のパスでルートが返ることの確認
TEST_F(pathNameDirnameTest, returns_root_for_top_level_path)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "/name"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_path_dirname() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("/", actual);       // [確認_正常系] - actual が "/" であること。
}

// 末尾セパレータが除去されて親ディレクトリが取れることの確認
TEST_F(pathNameDirnameTest, strips_trailing_separator_before_computing_parent)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "a/b/"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_path_dirname() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a", actual);       // [確認_正常系] - actual が "a" であること。
}

// '\\' 区切りの入力が '/' 正規化されて返ることの確認
TEST_F(pathNameDirnameTest, normalizes_backslash_separator_in_output)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "a\\b\\c"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_path_dirname() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("a/b", actual);     // [確認_正常系] - actual が "a/b" であること。
}

// NULL path_out で EINVAL が返ることの確認
TEST_F(pathNameDirnameTest, returns_einval_for_null_path_out)
{
    // Arrange
    cplat_error err; // [状態] - 詳細エラーの格納先を用意する。
    cplat_error last_error;

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(nullptr, 16, &err,
                                        "a/b"); // [手順] - cplat_path_dirname() を呼び出す。
    cplat_error_get_last(
        &last_error); // [手順] - TLS に記録された詳細エラーの格納先として last_error を指定して cplat_error_get_last() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - cplat_path_dirname() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_INVALID_ARGUMENT)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_INVALID_ARGUMENT であることの確認)
    EXPECT_EQ(
        1,
        cplat_error_is_set(
            &last_error)); // [確認_異常系] - cplat_error_is_set() の戻り値が 1 であること。(TLS に詳細エラーが記録されたことの確認)
}

// path_size が 0 の場合に EINVAL が返ることの確認
TEST_F(pathNameDirnameTest, returns_einval_for_zero_path_size)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。
    cplat_error err;                // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, 0u, &err,
                                        "a/b"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - cplat_path_dirname() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_INVALID_ARGUMENT)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_INVALID_ARGUMENT であることの確認)
}

// NULL path で EINVAL が返ることの確認
TEST_F(pathNameDirnameTest, returns_einval_for_null_path)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。
    cplat_error err;                // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_path_dirname(actual, sizeof(actual), &err,
                           nullptr); // [手順] - path に nullptr を指定して cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - path が nullptr の cplat_path_dirname() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_INVALID_ARGUMENT)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_INVALID_ARGUMENT であることの確認)
}

// 空文字列パスで EINVAL が返ることの確認
TEST_F(pathNameDirnameTest, returns_einval_for_empty_path)
{
    // Arrange
    char actual[PLATFORM_PATH_MAX]; // [状態] - 出力バッファーを用意する。
    cplat_error err;                // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), &err,
                                        ""); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - cplat_path_dirname() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_INVALID_ARGUMENT)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_INVALID_ARGUMENT であることの確認)
}

// バッファー不足で ENAMETOOLONG が返ることの確認
TEST_F(pathNameDirnameTest, returns_enametoolong_when_buffer_too_small)
{
    // Arrange
    char actual[2];  // [状態] - "a/b" の親 "a" (2 バイト必要) に対し 2 バイトの出力バッファーを用意する。
    cplat_error err; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), &err,
                                        "ab/c"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              actual_ret); // [確認_異常系] - cplat_path_dirname() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_NAME_TOO_LONG)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_NAME_TOO_LONG であることの確認)
}

// "." の書き込みがバッファー不足になる場合に ENAMETOOLONG が返ることの確認
TEST_F(pathNameDirnameTest, returns_enametoolong_when_dot_does_not_fit)
{
    // Arrange
    char actual[1];  // [状態] - "." (終端込みで 2 バイト必要) に対し 1 バイトの出力バッファーを用意する。
    cplat_error err; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), &err,
                                        "c"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              actual_ret);    // [確認_異常系] - cplat_path_dirname() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_STREQ("", actual); // [確認_異常系] - actual が "" であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_NAME_TOO_LONG)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_NAME_TOO_LONG であることの確認)
}

// ルートの書き込みがバッファー不足になる場合に ENAMETOOLONG が返ることの確認
TEST_F(pathNameDirnameTest, returns_enametoolong_when_root_does_not_fit)
{
    // Arrange
    char actual[1];  // [状態] - ルート 1 文字 (終端込みで 2 バイト必要) に対し 1 バイトの出力バッファーを用意する。
    cplat_error err; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), &err,
                                        "/name"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              actual_ret);    // [確認_異常系] - cplat_path_dirname() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_STREQ("", actual); // [確認_異常系] - actual が "" であること。
    EXPECT_EQ(
        1,
        cplat_error_is(
            &err,
            CPLAT_CAUSE_NAME_TOO_LONG)); // [確認_異常系] - cplat_error_is() の戻り値が 1 であること。(err の要因が CPLAT_CAUSE_NAME_TOO_LONG であることの確認)
}

// detail_out に NULL を渡しても動作することの確認
TEST_F(pathNameDirnameTest, allows_null_detail_out)
{
    // Arrange
    char actual[1]; // [状態] - 意図的に不足するバッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_path_dirname(actual, sizeof(actual), nullptr,
                                        "a/b"); // [手順] - cplat_path_dirname() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        actual_ret); // [確認_異常系] - detail_out が nullptr の cplat_path_dirname() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
}
