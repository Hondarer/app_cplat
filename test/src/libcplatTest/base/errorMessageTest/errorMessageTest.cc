#include <testfw.h>
#include <cplat/base/error.h>
#include <cplat/base/error_message_internal.h>
#include <cplat/base/result.h>
#include <mock_cplat.h>
#include <mock_string.h>

#include <errno.h>

#if defined(PLATFORM_LINUX)
    #include <netdb.h>
#endif

#include <cstring>
#include <set>
#include <string>
#include <vector>

/* result.h が定義するエラー コードの一覧 (CPLAT_OK を除く)。 */
static std::vector<int> all_error_codes()
{
    return std::vector<int>{CPLAT_ERR_UNKNOWN,
                            CPLAT_ERR_INVALID_ARGUMENT,
                            CPLAT_ERR_UNSUPPORTED,
                            CPLAT_ERR_PERMISSION_DENIED,
                            CPLAT_ERR_DUPLICATE_DEFINITION,
                            CPLAT_ERR_DUPLICATE_KEY,
                            CPLAT_ERR_OUT_OF_MEMORY,
                            CPLAT_ERR_BUSY,
                            CPLAT_ERR_TIMEOUT,
                            CPLAT_ERR_LIMIT_EXCEEDED,
                            CPLAT_ERR_BUFFER_TOO_SMALL,
                            CPLAT_ERR_CORRUPT_DESCRIPTOR,
                            CPLAT_ERR_STORAGE_FULL,
                            CPLAT_ERR_UNKNOWN_OPTION,
                            CPLAT_ERR_MISSING_VALUE,
                            CPLAT_ERR_UNEXPECTED_VALUE,
                            CPLAT_ERR_INVALID_INTEGER,
                            CPLAT_ERR_OUT_OF_RANGE,
                            CPLAT_ERR_MISSING_REQUIRED,
                            CPLAT_ERR_DUPLICATE_OPTION,
                            CPLAT_ERR_TOO_MANY_ARGUMENTS,
                            CPLAT_ERR_TOO_MANY_OCCURRENCES,
                            CPLAT_ERR_INVALID_PATTERN,
                            CPLAT_ERR_INVALID_ENCODING,
                            CPLAT_ERR_MALFORMED_DEFINITION,
                            CPLAT_ERR_MULTIPLE_LINES,
                            CPLAT_ERR_EOF,
                            CPLAT_ERR_CANCELED,
                            CPLAT_ERR_IN_PROGRESS,
                            CPLAT_ERR_WOULD_BLOCK,
                            CPLAT_ERR_IDENTITY_MISMATCH,
                            CPLAT_ERR_VERSION_MISMATCH,
                            CPLAT_ERR_NOT_FOUND,
                            CPLAT_ERR_AUTHENTICATION_FAILED,
                            CPLAT_ERR_CORRUPT_DATA};
}

class errorMessageTest : public Test
{
};

// 既知の結果コードが固有の文字列へ変換されることの確認
TEST_F(errorMessageTest, known_codes_map_to_distinct_texts)
{
    // Arrange
    const std::vector<int> codes = all_error_codes(); // [状態] - CPLAT_OK を除く全エラー コードを列挙する。
    std::set<std::string> texts;

    // Pre-Assert

    // Act
    for (int code : codes)
    {
        texts.insert(std::string(cplat_result_to_string(
            code))); // [手順] - 各コードを文字列化して集合へ挿入するために texts.insert() を呼び出す。
    }

    // Assert
    // [確認_正常系] - texts.size() の戻り値が codes.size() の戻り値と一致すること。(各コードの文字列に重複がないことの確認)
    EXPECT_EQ(codes.size(), texts.size());
    // [確認_正常系] - CPLAT_OK に対する cplat_result_to_string() の戻り値が "success" であること。
    EXPECT_STREQ("success", cplat_result_to_string(CPLAT_OK));
}

// 未知の値が既定の文字列になることの確認
TEST_F(errorMessageTest, unknown_code_maps_to_default_text)
{
    // Arrange

    // Pre-Assert

    // Act
    const char *text = cplat_result_to_string(
        -9999); // [手順] - 定義されていない値 -9999 を指定して cplat_result_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_result_to_string() の戻り値が "unknown result code" であること。
    EXPECT_STREQ("unknown result code", text);
}

// 非ブロッキングのソケット結果に固有の説明を返すことの確認
TEST_F(errorMessageTest, would_block_has_specific_text)
{
    // Arrange

    // Pre-Assert

    // Act
    const char *text = cplat_result_to_string(
        CPLAT_ERR_WOULD_BLOCK); // [手順] - CPLAT_ERR_WOULD_BLOCK を指定して cplat_result_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - CPLAT_ERR_WOULD_BLOCK に対する説明が "operation would block" であること。
    EXPECT_STREQ("operation would block", text);
}

// 複数の行を含む入力を表す結果コードに固有の説明を返すことの確認
TEST_F(errorMessageTest, multiple_lines_has_specific_text)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - CPLAT_ERR_MULTIPLE_LINES を指定して cplat_result_to_string() を呼び出す。
    const char *text = cplat_result_to_string(CPLAT_ERR_MULTIPLE_LINES);

    // Assert
    // [確認_正常系] - cplat_result_to_string() の戻り値が "input contains multiple lines" であること。(未知の結果コードの文言にならないことの確認)
    EXPECT_STREQ("input contains multiple lines", text);
}

// 変換表に加えた結果コードが固有の説明になることの確認
TEST_F(errorMessageTest, added_codes_have_specific_texts)
{
    // Arrange

    // Pre-Assert

    // Act
    const char *skipped = cplat_result_to_string(
        CPLAT_SKIPPED); // [手順] - CPLAT_SKIPPED を指定して cplat_result_to_string() を呼び出す。
    const char *not_found = cplat_result_to_string(
        CPLAT_ERR_NOT_FOUND); // [手順] - CPLAT_ERR_NOT_FOUND を指定して cplat_result_to_string() を呼び出す。
    const char *authentication_failed = cplat_result_to_string(
        CPLAT_ERR_AUTHENTICATION_FAILED); // [手順] - CPLAT_ERR_AUTHENTICATION_FAILED を指定して cplat_result_to_string() を呼び出す。
    const char *corrupt_data = cplat_result_to_string(
        CPLAT_ERR_CORRUPT_DATA); // [手順] - CPLAT_ERR_CORRUPT_DATA を指定して cplat_result_to_string() を呼び出す。

    // Assert
    EXPECT_STREQ("skipped", skipped);     // [確認_正常系] - CPLAT_SKIPPED に対する説明が "skipped" であること。
    EXPECT_STREQ("not found", not_found); // [確認_正常系] - CPLAT_ERR_NOT_FOUND に対する説明が "not found" であること。
    // [確認_正常系] - CPLAT_ERR_AUTHENTICATION_FAILED に対する説明が "authentication failed" であること。
    EXPECT_STREQ("authentication failed", authentication_failed);
    // [確認_正常系] - CPLAT_ERR_CORRUPT_DATA に対する説明が "corrupt data" であること。
    EXPECT_STREQ("corrupt data", corrupt_data);
}

// errno がメッセージへ変換されることの確認
TEST_F(errorMessageTest, errno_is_converted_to_message)
{
    // Arrange
    char buf[256] = {0}; // [状態] - 256 byte の格納先を 0 で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_internal_errno_message(
        buf, sizeof(buf), ENOENT); // [手順] - ENOENT を指定して cplat_internal_errno_message() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_internal_errno_message() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - strlen() の戻り値が 0U より大きいこと。(空でないメッセージが格納されたことの確認)
    EXPECT_LT(0U, strlen(buf));
}

// 引数不正の場合に CPLAT_ERR_INVALID_ARGUMENT を返すことの確認
TEST_F(errorMessageTest, invalid_arguments_are_rejected)
{
    // Arrange
    char buf[16] = {0}; // [状態] - 16 byte の格納先を 0 で初期化する。

    // Pre-Assert

    // Act
    int actual_ret_null_buf = cplat_internal_errno_message(
        nullptr, sizeof(buf),
        ENOENT); // [手順] - 格納先に nullptr を指定して cplat_internal_errno_message() を呼び出す。
    int actual_ret_zero_size = cplat_internal_errno_message(
        buf, 0U, ENOENT); // [手順] - サイズに 0 を指定して cplat_internal_errno_message() を呼び出す。

    // Assert
    // [確認_異常系] - 格納先が nullptr の場合に cplat_internal_errno_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_null_buf);
    // [確認_異常系] - サイズが 0 の場合に cplat_internal_errno_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_zero_size);
}

// error_message がドメインごとに文字列化することの確認
TEST_F(errorMessageTest, error_message_dispatches_by_domain)
{
    // Arrange
    char buf[256] = {0}; // [状態] - 文字列の格納先を 0 で初期化する。
    cplat_error error;

    // Pre-Assert

    // Act
    cplat_error_clear(&error); // [手順] - 詳細エラーを指定して cplat_error_clear() を呼び出す。
    const int none_result = cplat_error_message(buf, sizeof(buf), &error);
    const std::string none_message(buf);
    cplat_error_capture_errno(&error, ENOENT); // [手順] - ENOENT を指定して cplat_error_capture_errno() を呼び出す。
    const int errno_result = cplat_error_message(buf, sizeof(buf), &error);
    const std::string errno_message(buf);
    error.domain = CPLAT_ERROR_DOMAIN_SOCKET_ERRNO;
    const int socket_errno_result = cplat_error_message(
        buf, sizeof(buf),
        &error); // [手順] - socket errno ドメインの詳細エラーを指定して cplat_error_message() を呼び出す。
    const std::string socket_errno_message(buf);

    // Assert
    // [確認_正常系] - 空の詳細エラーに対する cplat_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, none_result);
    EXPECT_EQ("no error", none_message); // [確認_正常系] - none_message が "no error" であること。
    // [確認_正常系] - errno ドメインに対する cplat_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, errno_result);
    EXPECT_FALSE(errno_message.empty()); // [確認_正常系] - errno_message.empty() の戻り値が false であること。
    // [確認_正常系] - socket errno ドメインに対する cplat_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, socket_errno_result);
    // [確認_正常系] - socket_errno_message.empty() の戻り値が false であること。
    EXPECT_FALSE(socket_errno_message.empty());

    // Act_2
    const int null_buffer_result = cplat_error_message(
        nullptr, sizeof(buf), &error); // [手順] - 格納先に nullptr を指定して cplat_error_message() を呼び出す。

    // Assert_2
    // [確認_異常系] - 格納先 nullptr に対する cplat_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_buffer_result);

    // Act_3
    const int zero_size_result =
        cplat_error_message(buf, 0U, &error); // [手順] - サイズに 0 を指定して cplat_error_message() を呼び出す。

    // Assert_3
    // [確認_異常系] - サイズ 0 に対する cplat_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);

    // Act_4
    const int null_error_result = cplat_error_message(
        buf, sizeof(buf), nullptr); // [手順] - 詳細エラーに nullptr を指定して cplat_error_message() を呼び出す。

    // Assert_4
    // [確認_異常系] - 詳細エラー nullptr に対する cplat_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_error_result);
}

// 空の詳細エラーが小さいバッファーへ切り詰めて格納されることの確認
TEST_F(errorMessageTest, empty_error_message_is_truncated_to_buffer)
{
    // Arrange
    char buf[4] = {'X', 'X', 'X', 'X'};
    cplat_error error;

    cplat_error_clear(&error); // [状態] - 空の詳細エラーを用意する。

    // Pre-Assert

    // Act
    int result = cplat_error_message(
        buf, sizeof(buf),
        &error); // [手順] - 4 バイトのバッファーと空の詳細エラーを指定して cplat_error_message() を呼び出す。

    // Assert
    // [確認_正常系] - 小さいバッファーに対する cplat_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    EXPECT_STREQ("no ", buf); // [確認_正常系] - buf が "no " であること。
}

#if defined(PLATFORM_LINUX)

// Windows ドメインが Linux では不正引数として拒否されることの確認
TEST_F(errorMessageTest, windows_error_domain_is_rejected_on_linux)
{
    // Arrange
    char windows_buf[32] = {'X'};
    char winsock_buf[32] = {'X'};
    const cplat_error windows_error = {CPLAT_ERROR_DOMAIN_WINDOWS, CPLAT_ERR_UNKNOWN, 1UL};
    const cplat_error winsock_error = {CPLAT_ERROR_DOMAIN_WINSOCK, CPLAT_ERR_UNKNOWN, 1UL};

    // Pre-Assert

    // Act
    const int windows_result = cplat_error_message(
        windows_buf, sizeof(windows_buf),
        &windows_error); // [手順] - Windows ドメインを持つ詳細エラーを指定して cplat_error_message() を呼び出す。
    const int winsock_result = cplat_error_message(
        winsock_buf, sizeof(winsock_buf),
        &winsock_error); // [手順] - Winsock ドメインを持つ詳細エラーを指定して cplat_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - Windows ドメインに対する cplat_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, windows_result);
    EXPECT_STREQ("", windows_buf); // [確認_異常系] - windows_buf が "" であること。
    // [確認_異常系] - Winsock ドメインに対する cplat_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, winsock_result);
    EXPECT_STREQ("", winsock_buf); // [確認_異常系] - winsock_buf が "" であること。
}

// GAI ドメインが Linux の gai_strerror() で文字列化されることの確認
TEST_F(errorMessageTest, gai_domain_is_converted_to_message_on_linux)
{
    // Arrange
    char buf[128] = {};
    const cplat_error error = {CPLAT_ERROR_DOMAIN_GAI, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(EAI_NONAME)};

    // Pre-Assert

    // Act
    int result = cplat_error_message(
        buf, sizeof(buf), &error); // [手順] - GAI ドメインの詳細エラーを指定して cplat_error_message() を呼び出す。

    // Assert
    // [確認_正常系] - GAI ドメインに対する cplat_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - buf[0] が '\0' 以外であること。(GAI エラー メッセージが格納されたことの確認)
    EXPECT_NE('\0', buf[0]);
}

// GAI ドメインのメッセージがバッファーに収まらない場合に、切り詰めて CPLAT_OK を返すことの確認
TEST_F(errorMessageTest, gai_domain_message_is_truncated_on_linux)
{
    // Arrange
    char buf[4] = {'X', 'X', 'X', 'X'};
    const cplat_error error = {CPLAT_ERROR_DOMAIN_GAI, CPLAT_ERR_UNKNOWN, static_cast<unsigned long>(EAI_NONAME)};
    const std::string expected =
        std::string(gai_strerror(EAI_NONAME)).substr(0U, sizeof(buf) - 1U); // [状態] - 期待する先頭 3 バイトを求める。

    // Pre-Assert

    // Act
    int result = cplat_error_message(
        buf, sizeof(buf),
        &error); // [手順] - 4 バイトのバッファーと GAI ドメインの詳細エラーを指定して cplat_error_message() を呼び出す。

    // Assert
    // [確認_正常系] - 小さいバッファーに対する cplat_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, result);
    // [確認_正常系] - buf が gai_strerror() のメッセージの先頭 3 バイトであること。
    EXPECT_STREQ(expected.c_str(), buf);
}

// 未知のエラー ドメインが不正引数として拒否されることの確認
TEST_F(errorMessageTest, unknown_error_domain_is_rejected)
{
    // Arrange
    char buf[32] = {'X'};
    cplat_error error = {CPLAT_ERROR_DOMAIN_NONE, CPLAT_ERR_UNKNOWN, 1UL};
    const int invalid_domain_value = 99;

    std::memcpy(&error.domain, &invalid_domain_value,
                sizeof(error.domain)); // [状態] - 未知のドメイン値を持つ不正な詳細エラーを用意する。

    // Pre-Assert

    // Act
    int result = cplat_error_message(
        buf, sizeof(buf),
        &error); // [手順] - 未知のドメインを持つ詳細エラーを指定して cplat_error_message() を呼び出す。

    // Assert
    // [確認_異常系] - 未知のドメインに対する cplat_error_message() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, result);
    EXPECT_STREQ("", buf); // [確認_異常系] - buf が "" であること。
}

#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_LINUX)

// errno 文字列の取得に失敗した場合に拒否されることの確認
// Windows の cplat_internal_errno_message は strerror_s を使うため、この失敗経路は Linux のみに存在する
TEST_F(errorMessageTest, errno_message_returns_unknown_when_strerror_r_fails)
{
    // Arrange
    NiceMock<Mock_string> mock_string;
    char buf[64];

    std::memset(buf, 'X', sizeof(buf)); // [状態] - 出力バッファーを 'X' で埋めておく。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - strerror_r() が EACCES、buf、sizeof(buf) を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - strerror_r() から EINVAL を返す。
    EXPECT_CALL(mock_string, strerror_r(_, _, _, EACCES, buf, sizeof(buf))).WillOnce(Return(EINVAL));

    // Act
    int actual_ret =
        cplat_internal_errno_message(buf, sizeof(buf), EACCES); // [手順] - cplat_internal_errno_message() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_internal_errno_message() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_STREQ("", buf); // [確認_異常系] - buf が "" であること。
}

// 切り詰めを表す ERANGE が成功として扱われることの確認
// Windows の cplat_internal_errno_message は strerror_s を使うため、この分岐は Linux のみに存在する
TEST_F(errorMessageTest, errno_message_treats_erange_as_success)
{
    // Arrange
    NiceMock<Mock_string> mock_string;
    char buf[8] = {0}; // [状態] - 8 バイトの出力バッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - strerror_r() が EACCES、buf、sizeof(buf) を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - strerror_r() から、バッファーへ切り詰め済みの文字列を書き込んで ERANGE を返す。
    EXPECT_CALL(mock_string, strerror_r(_, _, _, EACCES, buf, sizeof(buf)))
        .WillOnce(DoAll(SetArrayArgument<4>("trunc", "trunc" + 6), Return(ERANGE)));

    // Act
    int actual_ret =
        cplat_internal_errno_message(buf, sizeof(buf), EACCES); // [手順] - cplat_internal_errno_message() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_internal_errno_message() の戻り値が CPLAT_OK であること。(切り詰めを表す ERANGE が成功として扱われたことの確認)
    EXPECT_EQ(CPLAT_OK, actual_ret);
    EXPECT_STREQ("trunc", buf); // [確認_正常系] - buf が "trunc" であること。
}

#endif /* PLATFORM_LINUX */

// errno の説明を小さいバッファーへ切り詰めて成功を返すことの確認
TEST_F(errorMessageTest, errno_message_truncation_is_success)
{
    // Arrange
    char buffer[2] = {'X', 'X'};
    const cplat_error error = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_PERMISSION_DENIED, EACCES};

    // Pre-Assert

    // Act
    int result = cplat_error_message(buffer, sizeof(buffer), &error); // [手順] - errno の説明を 2 バイトへ格納する。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - 切り詰めを成功として返すこと。
    EXPECT_EQ('\0', buffer[1]);  // [確認_正常系] - 終端文字を格納すること。
}
