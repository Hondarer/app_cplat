#include <testfw.h>
#include <cplat/crt/stdlib.h>
#include <mock_stdlib.h>

#include <errno.h>
#include <string.h>

class stdlibEnvTest : public Test
{
};

// cplat_setenv で設定した値が cplat_getenv で取得できることの確認
TEST_F(stdlibEnvTest, setenv_value_is_readable)
{
    // Arrange
    char buf[64] = {0}; // [状態] - 64 バイトの値格納先を 0 で初期化する。
    int exists = 0;

    // Pre-Assert

    // Act
    int actual_ret_setenv =
        cplat_setenv("CPLAT_ENV_TEST", "value1", 1,
                     nullptr); // [手順] - CPLAT_ENV_TEST と "value1" を指定して cplat_setenv() を呼び出す。
    int actual_ret_getenv = cplat_getenv("CPLAT_ENV_TEST", buf, sizeof(buf), &exists,
                                         nullptr); // [手順] - CPLAT_ENV_TEST を指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_setenv); // [確認_正常系] - cplat_setenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_getenv); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, exists); // [確認_正常系] - exists が 1 であること。(環境変数が設定済みとして報告されたことの確認)
    EXPECT_STREQ("value1", buf); // [確認_正常系] - buf が "value1" であること。

    // Cleanup
    cplat_unsetenv("CPLAT_ENV_TEST", nullptr);
}

// overwrite に 0 を指定した cplat_setenv が既存の値を保持することの確認
TEST_F(stdlibEnvTest, setenv_without_overwrite_keeps_existing_value)
{
    // Arrange
    char buf[64] = {0};

    ASSERT_EQ(CPLAT_OK,
              cplat_setenv("CPLAT_ENV_TEST", "first", 1, nullptr)); // [状態] - 事前に値 "first" を設定しておく。
    // [状態確認] - cplat_setenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret_setenv =
        cplat_setenv("CPLAT_ENV_TEST", "second", 0,
                     nullptr); // [手順] - overwrite に 0 と "second" を指定して cplat_setenv() を呼び出す。
    int actual_ret_getenv =
        cplat_getenv("CPLAT_ENV_TEST", buf, sizeof(buf), nullptr,
                     nullptr); // [手順] - 設定後の CPLAT_ENV_TEST を指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret_setenv); // [確認_正常系] - overwrite が 0 の cplat_setenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_getenv); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("first", buf); // [確認_正常系] - buf が "first" であること。(既存の値が保持されたことの確認)

    // Cleanup
    cplat_unsetenv("CPLAT_ENV_TEST", nullptr);
}

// overwrite に 0 を指定しても未設定の環境変数には値が設定されることの確認
// Windows の cplat_setenv は overwrite が 0 のとき cplat_getenv で既存を確認してから
// _putenv_s へ進むため、未設定時に設定が行われる経路をこのテストで通す
TEST_F(stdlibEnvTest, setenv_without_overwrite_sets_value_when_absent)
{
    // Arrange
    char buf[64] = {0};

    ASSERT_EQ(CPLAT_OK, cplat_unsetenv("CPLAT_ENV_TEST",
                                       nullptr)); // [状態] - 対象の環境変数を未設定の状態にしておく。
                                                  // [状態確認] - cplat_unsetenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret_setenv =
        cplat_setenv("CPLAT_ENV_TEST", "created", 0,
                     nullptr); // [手順] - overwrite に 0 と "created" を指定して cplat_setenv() を呼び出す。
    int actual_ret_getenv =
        cplat_getenv("CPLAT_ENV_TEST", buf, sizeof(buf), nullptr,
                     nullptr); // [手順] - 設定後の CPLAT_ENV_TEST を指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_setenv); // [確認_正常系] - cplat_setenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_getenv); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("created", buf);           // [確認_正常系] - buf が "created" であること。

    // Cleanup
    cplat_unsetenv("CPLAT_ENV_TEST", nullptr);
}

// cplat_unsetenv が環境変数を削除することの確認
TEST_F(stdlibEnvTest, unsetenv_removes_variable)
{
    // Arrange
    int exists = 1;

    ASSERT_EQ(CPLAT_OK,
              cplat_setenv("CPLAT_ENV_TEST", "value1", 1, nullptr)); // [状態] - 事前に値 "value1" を設定しておく。
    // [状態確認] - cplat_setenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret_unsetenv =
        cplat_unsetenv("CPLAT_ENV_TEST", nullptr); // [手順] - CPLAT_ENV_TEST を指定して cplat_unsetenv() を呼び出す。
    int actual_ret_getenv =
        cplat_getenv("CPLAT_ENV_TEST", nullptr, 0, &exists,
                     nullptr); // [手順] - 削除後の CPLAT_ENV_TEST を指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret_unsetenv); // [確認_正常系] - cplat_unsetenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_getenv);   // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, exists); // [確認_正常系] - exists が 0 であること。(環境変数が未設定として報告されたことの確認)
}

// cplat_setenv が不正な変数名と値を EINVAL で拒否することの確認
TEST_F(stdlibEnvTest, setenv_rejects_invalid_name_and_value)
{
    // Arrange
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret_null_name =
        cplat_setenv(nullptr, "value1", 1, &detail); // [手順] - 変数名に nullptr を指定して cplat_setenv() を呼び出す。
    int actual_ret_empty_name =
        cplat_setenv("", "value1", 1, nullptr); // [手順] - 変数名に空文字列を指定して cplat_setenv() を呼び出す。
    int actual_ret_equal_in_name =
        cplat_setenv("A=B", "value1", 1, nullptr); // [手順] - 変数名に "=" を含めて cplat_setenv() を呼び出す。
    int actual_ret_null_value = cplat_setenv("CPLAT_ENV_TEST", nullptr, 1,
                                             nullptr); // [手順] - 値に nullptr を指定して cplat_setenv() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_name); // [確認_異常系] - 変数名が nullptr のとき cplat_setenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERROR_DOMAIN_ERRNO,
        cplat_error_get_domain(
            &detail)); // [確認_異常系] - cplat_error_get_domain() の戻り値が CPLAT_ERROR_DOMAIN_ERRNO であること。
    EXPECT_EQ(EINVAL,
              cplat_error_get_errno(&detail)); // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_empty_name); // [確認_異常系] - 変数名が空文字列のとき cplat_setenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_equal_in_name); // [確認_異常系] - 変数名に '=' を含むとき cplat_setenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_value); // [確認_異常系] - 値が nullptr のとき cplat_setenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// cplat_unsetenv が不正な変数名を EINVAL で拒否することの確認
TEST_F(stdlibEnvTest, unsetenv_rejects_invalid_name)
{
    // Arrange
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret_null_name =
        cplat_unsetenv(nullptr, &detail); // [手順] - 変数名に nullptr を指定して cplat_unsetenv() を呼び出す。
    int actual_ret_empty_name =
        cplat_unsetenv("", nullptr); // [手順] - 変数名に空文字列を指定して cplat_unsetenv() を呼び出す。
    int actual_ret_equal_in_name =
        cplat_unsetenv("A=B", nullptr); // [手順] - 変数名に "=" を含めて cplat_unsetenv() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_null_name); // [確認_異常系] - 変数名が nullptr のとき cplat_unsetenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(EINVAL,
              cplat_error_get_errno(&detail)); // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_empty_name); // [確認_異常系] - 変数名が空文字列のとき cplat_unsetenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret_equal_in_name); // [確認_異常系] - 変数名に '=' を含むとき cplat_unsetenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// cplat_getenv が変数名に NULL を渡された場合に EINVAL を返すことの確認
TEST_F(stdlibEnvTest, getenv_returns_einval_for_null_name)
{
    // Arrange
    char buf[64] = {0};
    int exists = 1;     // [状態] - 未設定への書き換えを確認するため 1 で初期化する。
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_getenv(nullptr, buf, sizeof(buf), &exists,
                                  &detail); // [手順] - 変数名に nullptr を指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - cplat_getenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(0,
              exists); // [確認_異常系] - exists が 0 であること。(不正な変数名でも出力が未設定へ初期化されたことの確認)
    EXPECT_EQ(EINVAL,
              cplat_error_get_errno(&detail)); // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
}

// 未設定の環境変数に対して cplat_getenv が出力バッファーを空文字列にすることの確認
TEST_F(stdlibEnvTest, getenv_clears_buffer_when_variable_is_absent)
{
    // Arrange
    char buf[64];
    int exists = 1; // [状態] - 未設定への書き換えを確認するため 1 で初期化する。

    memset(buf, 'X', sizeof(buf)); // [状態] - 出力バッファーを 'X' で埋めておく。
    ASSERT_EQ(CPLAT_OK, cplat_unsetenv("CPLAT_ENV_TEST",
                                       nullptr)); // [状態] - 対象の環境変数を未設定の状態にしておく。
                                                  // [状態確認] - cplat_unsetenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret = cplat_getenv("CPLAT_ENV_TEST", buf, sizeof(buf), &exists,
                                  nullptr); // [手順] - 未設定の環境変数に対して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, exists);  // [確認_正常系] - exists が 0 であること。(環境変数が未設定として報告されたことの確認)
    EXPECT_STREQ("", buf); // [確認_正常系] - buf が "" であること。
}

// 未設定の環境変数に対して buf_size が 0 の場合に cplat_getenv が書き込まないことの確認
TEST_F(stdlibEnvTest, getenv_does_not_write_when_buffer_size_is_zero)
{
    // Arrange
    char buf[4];
    int exists = 1; // [状態] - 未設定への書き換えを確認するため 1 で初期化する。

    memset(buf, 'X', sizeof(buf)); // [状態] - 出力バッファーを 'X' で埋めておく。
    ASSERT_EQ(CPLAT_OK, cplat_unsetenv("CPLAT_ENV_TEST",
                                       nullptr)); // [状態] - 対象の環境変数を未設定の状態にしておく。
                                                  // [状態確認] - cplat_unsetenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_getenv("CPLAT_ENV_TEST", buf, 0u, &exists,
                     nullptr); // [手順] - buf は nullptr 以外、buf_size に 0 を指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, exists); // [確認_正常系] - exists が 0 であること。(環境変数が未設定として報告されたことの確認)
    EXPECT_EQ(
        'X',
        buf[0]); // [確認_正常系] - buf[0] が 'X' であること。(buf_size が 0 のため出力バッファーへ書き込まなかったことの確認)
}

// 未設定の環境変数を出力バッファーなしで照会できることの確認
TEST_F(stdlibEnvTest, getenv_accepts_null_buffer_when_variable_is_absent)
{
    // Arrange
    int exists = 1; // [状態] - 未設定への書き換えを確認するため 1 で初期化する。

    ASSERT_EQ(CPLAT_OK, cplat_unsetenv("CPLAT_ENV_TEST",
                                       nullptr)); // [状態] - 対象の環境変数を未設定の状態にしておく。
                                                  // [状態確認] - cplat_unsetenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret = cplat_getenv(
        "CPLAT_ENV_TEST", nullptr, 0u, &exists,
        nullptr); // [手順] - 未設定の環境変数と nullptr の出力バッファーを指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, exists); // [確認_正常系] - exists が 0 であること。(環境変数が未設定として報告されたことの確認)
}

// 設定済みの環境変数を出力バッファーなしで照会できることの確認
TEST_F(stdlibEnvTest, getenv_accepts_null_buffer_when_variable_exists)
{
    // Arrange
    int exists = 0; // [状態] - 設定済みへの書き換えを確認するため 0 で初期化する。

    ASSERT_EQ(CPLAT_OK,
              cplat_setenv("CPLAT_ENV_TEST", "value1", 1, nullptr)); // [状態] - 対象の環境変数へ値を設定しておく。
    // [状態確認] - cplat_setenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret = cplat_getenv(
        "CPLAT_ENV_TEST", nullptr, 0u, &exists,
        nullptr); // [手順] - 設定済みの環境変数と nullptr の出力バッファーを指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_getenv() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, exists); // [確認_正常系] - exists が 1 であること。(環境変数が設定済みとして報告されたことの確認)

    // Cleanup
    cplat_unsetenv("CPLAT_ENV_TEST", nullptr);
}

// 出力バッファーが値の長さに満たない場合に cplat_getenv が ERANGE を返すことの確認
TEST_F(stdlibEnvTest, getenv_returns_erange_when_buffer_too_small)
{
    // Arrange
    char buf[4] = {0};  // [状態] - "value1" (終端込みで 7 バイト必要) に対し 4 バイトのバッファーを用意する。
    int exists = 0;     // [状態] - 設定済みへの書き換えを確認するため 0 で初期化する。
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    ASSERT_EQ(CPLAT_OK,
              cplat_setenv("CPLAT_ENV_TEST", "value1", 1, nullptr)); // [状態] - 事前に値 "value1" を設定しておく。
    // [状態確認] - cplat_setenv() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret = cplat_getenv("CPLAT_ENV_TEST", buf, sizeof(buf), &exists,
                                  &detail); // [手順] - 4 バイトのバッファーを指定して cplat_getenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL,
              actual_ret); // [確認_異常系] - cplat_getenv() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(
        1,
        exists); // [確認_異常系] - exists が 1 であること。(バッファー不足でも環境変数が設定済みとして報告されたことの確認)
    EXPECT_EQ(ERANGE,
              cplat_error_get_errno(&detail)); // [確認_異常系] - cplat_error_get_errno() の戻り値が ERANGE であること。

    // Cleanup
    cplat_unsetenv("CPLAT_ENV_TEST", nullptr);
}

#if defined(PLATFORM_LINUX)

// setenv の失敗が errno とともに通知されることの確認
// Windows の cplat_setenv は _putenv_s を使うため、この失敗経路は Linux のみに存在する
TEST_F(stdlibEnvTest, setenv_reports_errno_when_platform_setenv_fails)
{
    // Arrange
    NiceMock<Mock_stdlib> mock_stdlib;
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_stdlib, setenv(_, _, _, StrEq("CPLAT_ENV_TEST"), StrEq("value1"), 1))
        .WillOnce(DoAll(
            Assign(&errno, ENOMEM),
            Return(
                -1))); // [Pre-Assert確認_異常系] - setenv() が "CPLAT_ENV_TEST" と等しい文字列、"value1" と等しい文字列、1 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - setenv() から、errno に ENOMEM を設定して -1 を返す。

    // Act
    int actual_ret = cplat_setenv("CPLAT_ENV_TEST", "value1", 1, &detail); // [手順] - cplat_setenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY,
              actual_ret); // [確認_異常系] - cplat_setenv() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(ENOMEM,
              cplat_error_get_errno(&detail)); // [確認_異常系] - cplat_error_get_errno() の戻り値が ENOMEM であること。
}

// unsetenv の失敗が errno とともに通知されることの確認
// Windows の cplat_unsetenv は _putenv_s を使うため、この失敗経路は Linux のみに存在する
TEST_F(stdlibEnvTest, unsetenv_reports_errno_when_platform_unsetenv_fails)
{
    // Arrange
    NiceMock<Mock_stdlib> mock_stdlib;
    cplat_error detail; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_stdlib, unsetenv(_, _, _, StrEq("CPLAT_ENV_TEST")))
        .WillOnce(DoAll(
            Assign(&errno, EINVAL),
            Return(
                -1))); // [Pre-Assert確認_異常系] - unsetenv() が "CPLAT_ENV_TEST" と等しい文字列を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - unsetenv() から、errno に EINVAL を設定して -1 を返す。

    // Act
    int actual_ret = cplat_unsetenv("CPLAT_ENV_TEST", &detail); // [手順] - cplat_unsetenv() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - cplat_unsetenv() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(EINVAL,
              cplat_error_get_errno(&detail)); // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
}

#endif /* PLATFORM_LINUX */
