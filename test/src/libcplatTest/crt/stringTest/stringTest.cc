#include <testfw.h>
#include <cplat/base/macro.h>
#include <cplat/crt/string.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include <array>

static int call_cplat_vsscanf(const char *buffer, const char *format, ...)
{
    va_list args;
    int result;

    va_start(args, format);
    // 安全な scanf 書式: 書式は呼び出し元が指定する。
    result = cplat_vsscanf(buffer, format, args);
    va_end(args);
    return result;
}

class stringTest : public Test
{
};

// 文字列がコピーされることの確認
TEST_F(stringTest, strcpy_success)
{
    // Arrange
    char buf[16]; // [状態] - 16 バイトのコピー先バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strcpy(buf, sizeof(buf), "abc"); // [手順] - "abc" を指定して cplat_strcpy() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - cplat_strcpy() の戻り値が 0 であること。
    EXPECT_STREQ("abc", buf); // [確認_正常系] - buf が "abc" であること。
}

// コピー元が NULL の場合に EINVAL を返すことの確認
TEST_F(stringTest, strcpy_null_argument)
{
    // Arrange
    char buf[16]; // [状態] - 16 バイトのコピー先バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_strcpy(buf, sizeof(buf), nullptr); // [手順] - コピー元に nullptr を渡して cplat_strcpy() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_strcpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// コピー先が NULL またはサイズ 0 の場合に引数エラーになることの確認
TEST_F(stringTest, strcpy_rejects_null_destination_and_zero_size)
{
    // Arrange
    char buf[4] = "old"; // [状態] - 内容を保持した 4 バイトのバッファーを用意する。

    // Pre-Assert

    // Act
    int null_destination_result =
        cplat_strcpy(nullptr, sizeof(buf), "new"); // [手順] - コピー先に nullptr を指定して cplat_strcpy() を呼び出す。
    int zero_size_result =
        cplat_strcpy(buf, 0, "new"); // [手順] - コピー先サイズに 0 を指定して cplat_strcpy() を呼び出す。

    // Assert
    // [確認_異常系] - コピー先が nullptr の cplat_strcpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_destination_result);
    // [確認_異常系] - コピー先サイズが 0 の cplat_strcpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);
    // [確認_異常系] - buf が "old" であること。(サイズ 0 の呼び出しでコピー先が変更されないことの確認)
    EXPECT_STREQ("old", buf);
}

// バッファー不足の場合に ERANGE を返しバッファーが空になることの確認
TEST_F(stringTest, strcpy_buffer_shortage)
{
    // Arrange
    char buf[3] = "xx"; // [状態] - コピー元より小さい 3 バイトのバッファーを "xx" で初期化する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_strcpy(buf, sizeof(buf), "abcd"); // [手順] - 4 文字の "abcd" を指定して cplat_strcpy() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_strcpy() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_STREQ("", buf); // [確認_異常系] - buf が "" であること。(バッファーが空文字列にクリアされることの確認)
}

// count 指定で文字列が切り詰めてコピーされることの確認
TEST_F(stringTest, strncpy_truncates_to_count)
{
    // Arrange
    char buf[8]; // [状態] - 8 バイトのコピー先バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncpy(buf, sizeof(buf), "abcdef",
                                   3); // [手順] - "abcdef" と count=3 を指定して cplat_strncpy() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - cplat_strncpy() の戻り値が 0 であること。
    EXPECT_STREQ("abc", buf); // [確認_正常系] - buf が "abc" であること。(先頭 3 文字だけがコピーされることの確認)
}

// コピー先容量と NULL 引数が cplat_strncpy で検証されることの確認
TEST_F(stringTest, strncpy_rejects_null_and_limits_destination)
{
    // Arrange
    char buf[4] = "old"; // [状態] - 4 バイトのコピー先を用意する。

    // Pre-Assert

    // Act
    int null_destination_result = cplat_strncpy(
        nullptr, sizeof(buf), "abc", 3u); // [手順] - コピー先に nullptr を指定して cplat_strncpy() を呼び出す。
    int zero_size_result =
        cplat_strncpy(buf, 0u, "abc", 3u); // [手順] - コピー先サイズに 0 を指定して cplat_strncpy() を呼び出す。
    int null_source_result = cplat_strncpy(buf, sizeof(buf), nullptr,
                                           3u); // [手順] - コピー元に nullptr を指定して cplat_strncpy() を呼び出す。
    int limited_destination_result = cplat_strncpy(
        buf, sizeof(buf), "abcdef", 6u); // [手順] - コピー先容量を超える文字列を指定して cplat_strncpy() を呼び出す。

    // Assert
    // [確認_異常系] - コピー先が nullptr の cplat_strncpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_destination_result);
    // [確認_異常系] - コピー先サイズが 0 の cplat_strncpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);
    // [確認_異常系] - コピー元が nullptr の cplat_strncpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_source_result);
    // [確認_正常系] - コピー先容量に合わせて切り詰める cplat_strncpy() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, limited_destination_result);
    // [確認_正常系] - buf が "abc" であること。(コピー先容量に合わせて "abc" が格納されることの確認)
    EXPECT_STREQ("abc", buf);
}

// 文字列が連結されることの確認
TEST_F(stringTest, strcat_success)
{
    // Arrange
    char buf[16] = "abc"; // [状態] - 連結先バッファーを "abc" で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strcat(buf, sizeof(buf), "def"); // [手順] - "def" を指定して cplat_strcat() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret);    // [確認_正常系] - cplat_strcat() の戻り値が 0 であること。
    EXPECT_STREQ("abcdef", buf); // [確認_正常系] - buf が "abcdef" であること。
}

// count 指定で連結元が切り詰められることの確認
TEST_F(stringTest, strncat_truncates_to_count)
{
    // Arrange
    char buf[16] = "abc"; // [状態] - 連結先バッファーを "abc" で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncat(buf, sizeof(buf), "defgh",
                                   2u); // [手順] - "defgh" の先頭 2 文字を指定して cplat_strncat() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_strncat() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "abcde" であること。(連結元の先頭 2 文字だけが連結されることの確認)
    EXPECT_STREQ("abcde", buf);
}

// count が連結元の長さを超える場合に全体が連結されることの確認
TEST_F(stringTest, strncat_copies_whole_source_when_count_exceeds_length)
{
    // Arrange
    char buf[16] = "abc"; // [状態] - 連結先バッファーを "abc" で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncat(buf, sizeof(buf), "de",
                                   10u); // [手順] - 長さ 2 の "de" と count 10 を指定して cplat_strncat() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_strncat() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - buf が "abcde" であること。(count が長さを超えても連結元全体が連結されることの確認)
    EXPECT_STREQ("abcde", buf);
}

// 連結結果がちょうど収まる場合に成功することの確認
TEST_F(stringTest, strncat_exact_fit_succeeds)
{
    // Arrange
    char buf[6] = "abc"; // [状態] - 終端を含めて "abcde" がちょうど収まる 6 バイトのバッファーを "abc" で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncat(buf, sizeof(buf), "de",
                                   2u); // [手順] - 残り容量ちょうどの "de" を指定して cplat_strncat() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_strncat() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abcde", buf);      // [確認_正常系] - buf が "abcde" であること。(連結結果がちょうど収まることの確認)
}

// 連結結果が収まらない場合に連結先が変更されないことの確認
TEST_F(stringTest, strncat_buffer_shortage_keeps_dest)
{
    // Arrange
    char buf[6] = "abc"; // [状態] - 6 バイトのバッファーを "abc" で初期化する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncat(buf, sizeof(buf), "defg",
                                   4u); // [手順] - 残り容量を超える 4 文字を指定して cplat_strncat() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_strncat() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_STREQ("abc", buf); // [確認_異常系] - buf が "abc" であること。(連結先が "abc" のまま変更されないことの確認)
}

// 連結先が null 終端していない場合にバッファー不足を返すことの確認
TEST_F(stringTest, strncat_unterminated_dest_returns_buffer_too_small)
{
    // Arrange
    char buf[4] = {'a', 'b', 'c', 'd'}; // [状態] - null 終端を持たない 4 バイトのバッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncat(buf, sizeof(buf), "e",
                                   1u); // [手順] - 非終端のバッファーに "e" を指定して cplat_strncat() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_strncat() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_STREQ("", buf); // [確認_異常系] - buf が "" であること。(バッファーが空文字列にクリアされることの確認)
}

// 連結元が NULL の場合に引数エラーになることの確認
TEST_F(stringTest, strncat_null_argument)
{
    // Arrange
    char buf[16] = "abc"; // [状態] - 連結先バッファーを "abc" で初期化する。

    // Pre-Assert

    // Act
    int null_destination_result = cplat_strncat(
        nullptr, sizeof(buf), "def", 1u); // [手順] - 連結先に nullptr を指定して cplat_strncat() を呼び出す。
    int zero_size_result =
        cplat_strncat(buf, 0u, "def", 1u); // [手順] - 連結先サイズに 0 を指定して cplat_strncat() を呼び出す。
    int actual_ret =
        cplat_strncat(buf, sizeof(buf), nullptr, 1u); // [手順] - 連結元に nullptr を渡して cplat_strncat() を呼び出す。

    // Assert
    // [確認_異常系] - 連結元が nullptr の cplat_strncat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - 連結先が nullptr の cplat_strncat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_destination_result);
    // [確認_異常系] - 連結先サイズが 0 の cplat_strncat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);
}

// strcat が NULL 引数または終端のないコピー先を拒否することの確認
TEST_F(stringTest, strcat_rejects_invalid_arguments)
{
    // Arrange
    char terminated[8] = "abc";                  // [状態] - 終端済みのコピー先を用意する。
    char unterminated[4] = {'a', 'b', 'c', 'd'}; // [状態] - nullptr 終端のないコピー先を用意する。

    // Pre-Assert

    // Act
    int null_destination_result = cplat_strcat(
        nullptr, sizeof(terminated), "new"); // [手順] - コピー先に nullptr を指定して cplat_strcat() を呼び出す。
    int zero_size_result =
        cplat_strcat(terminated, 0u, "new"); // [手順] - コピー先サイズに 0 を指定して cplat_strcat() を呼び出す。
    int null_source_result = cplat_strcat(
        terminated, sizeof(terminated), nullptr); // [手順] - コピー元に nullptr を指定して cplat_strcat() を呼び出す。
    int unterminated_result = cplat_strcat(unterminated, sizeof(unterminated),
                                           "e"); // [手順] - 終端のないコピー先を指定して cplat_strcat() を呼び出す。

    // Assert
    // [確認_異常系] - コピー元が nullptr の cplat_strcat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_source_result);
    // [確認_異常系] - コピー先が nullptr の cplat_strcat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_destination_result);
    // [確認_異常系] - コピー先サイズが 0 の cplat_strcat() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);
    // [確認_異常系] - 終端のないコピー先の cplat_strcat() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, unterminated_result);
    // [確認_異常系] - unterminated[0] が '\0' であること。(終端のないコピー先が空文字列へクリアされることの確認)
    EXPECT_EQ('\0', unterminated[0]);
}

// 連結結果が収まらない場合にコピー先を変更しないことの確認
TEST_F(stringTest, strcat_returns_buffer_too_small_when_result_does_not_fit)
{
    // Arrange
    char buf[6] = "abc"; // [状態] - 連結先を用意する。

    // Pre-Assert

    // Act
    int result = cplat_strcat(buf, sizeof(buf),
                              "def"); // [手順] - 終端を含めて容量を超える文字列を指定して cplat_strcat() を呼び出す。

    // Assert
    // [確認_異常系] - 結果が収まらない cplat_strcat() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, result);
    EXPECT_STREQ("abc", buf); // [確認_異常系] - buf が "abc" であること。(容量不足時にコピー先が変更されないことの確認)
}

// 文字列がトークンへ分割されることの確認
TEST_F(stringTest, strtok_r_splits_tokens)
{
    // Arrange
    char text[] = "a,b,c"; // [状態] - カンマ区切りの文字列 "a,b,c" を用意する。
    char *saveptr = nullptr;
    char *first;
    char *second;
    char *third;
    char *fourth;

    // Pre-Assert

    // Act
    first = cplat_strtok_r(text, ",", &saveptr); // [手順] - 1 回目は対象文字列を指定して cplat_strtok_r() を呼び出す。
    second =
        cplat_strtok_r(nullptr, ",", &saveptr); // [手順] - 2 回目は nullptr を指定して cplat_strtok_r() を呼び出す。
    third =
        cplat_strtok_r(nullptr, ",", &saveptr); // [手順] - 3 回目は nullptr を指定して cplat_strtok_r() を呼び出す。
    fourth =
        cplat_strtok_r(nullptr, ",", &saveptr); // [手順] - 4 回目は nullptr を指定して cplat_strtok_r() を呼び出す。

    // Assert
    EXPECT_STREQ("a", first);  // [確認_正常系] - 1 回目の cplat_strtok_r() の戻り値が "a" であること。
    EXPECT_STREQ("b", second); // [確認_正常系] - 2 回目の cplat_strtok_r() の戻り値が "b" であること。
    EXPECT_STREQ("c", third);  // [確認_正常系] - 3 回目の cplat_strtok_r() の戻り値が "c" であること。
    // [確認_正常系] - 4 回目の cplat_strtok_r() の戻り値が nullptr であること。(これ以上トークンがないことの確認)
    EXPECT_EQ(nullptr, fourth);
}

// 区切り文字が NULL の場合に NULL を返すことの確認
TEST_F(stringTest, strtok_r_null_delimiter_returns_null)
{
    // Arrange
    char text[] = "a,b"; // [状態] - カンマ区切りの文字列 "a,b" を用意する。
    char *saveptr = nullptr;

    // Pre-Assert

    // Act
    char *token = cplat_strtok_r(text, nullptr,
                                 &saveptr); // [手順] - 区切り文字に nullptr を指定して cplat_strtok_r() を呼び出す。

    // Assert
    // [確認_異常系] - 区切り文字が nullptr の cplat_strtok_r() の戻り値が nullptr であること。(トークンを返さないことの確認)
    EXPECT_EQ(nullptr, token);
}

// saveptr が NULL の場合に NULL を返すことの確認
TEST_F(stringTest, strtok_r_null_saveptr_returns_null)
{
    // Arrange
    char text[] = "a,b"; // [状態] - カンマ区切りの文字列 "a,b" を用意する。

    // Pre-Assert

    // Act
    char *token =
        cplat_strtok_r(text, ",", nullptr); // [手順] - saveptr に nullptr を指定して cplat_strtok_r() を呼び出す。

    // Assert
    // [確認_異常系] - saveptr が nullptr の cplat_strtok_r() の戻り値が nullptr であること。(トークンを返さないことの確認)
    EXPECT_EQ(nullptr, token);
}

// 区切り文字で隣り合う 3 つの固定幅の数値が読み取られることの確認
TEST_F(stringTest, sscanf_reads_three_fixed_width_numbers)
{
    // Arrange
    int year = 0;
    int month = 0;
    int day = 0; // [状態] - 数値の受け取り先を 3 つ用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: すべての変換に幅があり、4 桁以下の 10 進数は int に収まる。
    // [手順] - 入力 "2026-12-15" と "%4d-%2d-%2d" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("2026-12-15", "%4d-%2d-%2d", &year, &month, &day);

    // Assert
    // [確認_正常系] - cplat_sscanf() の戻り値が 3 であること。(3 つの数値を読み取ったことの確認)
    EXPECT_EQ(3, count);
    EXPECT_EQ(2026, year); // [確認_正常系] - year が 2026 であること。
    EXPECT_EQ(12, month);  // [確認_正常系] - month が 12 であること。
    EXPECT_EQ(15, day);    // [確認_正常系] - day が 15 であること。
}

// 入力が不足している場合に読み取れた数だけが返ることの確認
TEST_F(stringTest, sscanf_returns_partial_count_for_short_input)
{
    // Arrange
    int first = -1;
    int second = -1; // [状態] - 数値の受け取り先を 2 つ用意し、-1 で初期化する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: すべての変換に幅があり、2 桁以下の 10 進数は int に収まる。
    // [手順] - 数値が 1 つの入力 "12" と "%2d %2d" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("12", "%2d %2d", &first, &second);

    // Assert
    // [確認_正常系] - cplat_sscanf() の戻り値が 1 であること。(標準の sscanf と同じく、読み取れた数を返すことの確認)
    EXPECT_EQ(1, count);
    EXPECT_EQ(12, first);  // [確認_正常系] - first が 12 であること。
    EXPECT_EQ(-1, second); // [確認_正常系] - second が -1 であること。(読み取れなかった格納先を変更しないことの確認)
}

// 連続する空白やタブが読み飛ばされることの確認
TEST_F(stringTest, sscanf_skips_repeated_spaces)
{
    // Arrange
    int first = 0;
    int second = 0;
    int third = 0; // [状態] - 数値の受け取り先を 3 つ用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: すべての変換に幅があり、2 桁以下の 10 進数は int に収まる。
    // [手順] - 連続空白とタブを含む入力 "  12   34\t56" と "%2d %2d %2d" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("  12   34\t56", "%2d %2d %2d", &first, &second, &third);

    // Assert
    // [確認_正常系] - cplat_sscanf() の戻り値が 3 であること。(連続する空白やタブを読み飛ばして 3 件読み取ったことの確認)
    EXPECT_EQ(3, count);
    EXPECT_EQ(12, first);  // [確認_正常系] - first が 12 であること。
    EXPECT_EQ(34, second); // [確認_正常系] - second が 34 であること。
    EXPECT_EQ(56, third);  // [確認_正常系] - third が 56 であること。
}

// 幅指定を超える桁を読み取らないことの確認
TEST_F(stringTest, sscanf_respects_width_limit)
{
    // Arrange
    int value = 0; // [状態] - 数値の受け取り先を用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 変換に幅があり、3 桁以下の 10 進数は int に収まる。
    // [手順] - 6 桁の入力 "123456" と "%3d" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("123456", "%3d", &value);

    // Assert
    EXPECT_EQ(1, count); // [確認_正常系] - cplat_sscanf() の戻り値が 1 であること。(幅指定で 1 件読み取ったことの確認)
    EXPECT_EQ(123, value); // [確認_正常系] - value が 123 であること。(先頭の 3 桁だけを読み取ったことの確認)
}

// vsscanf 版でも幅指定した数値が読み取られることの確認
TEST_F(stringTest, vsscanf_reads_width_limited_number)
{
    // Arrange
    int value = 0; // [状態] - 数値の受け取り先を用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 変換に幅があり、3 桁以下の 10 進数は int に収まる。
    // [手順] - "123456" と "%3d" を指定して call_cplat_vsscanf() を呼び出す。
    int count = call_cplat_vsscanf("123456", "%3d", &value);

    // Assert
    // [確認_正常系] - call_cplat_vsscanf() の戻り値が 1 であること。(幅指定で 1 件読み取ったことの確認)
    EXPECT_EQ(1, count);
    EXPECT_EQ(123, value); // [確認_正常系] - value が 123 であること。(先頭の 3 桁だけを読み取ったことの確認)
}

// 幅のない文字列の変換指定と割り当て修飾子を含む書式が拒否されることの確認
TEST_F(stringTest, vsscanf_rejects_unbounded_string_and_allocation_formats)
{
    // Arrange
    const std::array<const char *, 8> formats = {{
        "%s",
        "%[^,]",
        "%ls",
        "%l[a-z]",
        "%S",
        "%ms",
        "%m[a-z]",
        "%mc",
    }}; // [状態] - 幅のない %s、%[、%S (長さ修飾子付きを含む) と、割り当て修飾子 m を含む書式を用意する。
    alignas(8) char dest[64];
    char original[64];
    std::array<int, 8> actual_ret = {};
    std::array<int, 8> dest_diff = {};

    memset(dest, 'X', sizeof(dest)); // [状態] - 格納先を 'X' で埋めておく。
    memcpy(original, dest, sizeof(original));

    // Pre-Assert

    // Act
    for (size_t i = 0; i < formats.size(); i++)
    {
        // 安全な scanf 書式: 実行時に拒否される書式の確認。拒否されるため、格納先の型は書式と照合されない。
        // [手順] - 入力 "abc,def" と各書式を指定して call_cplat_vsscanf() を呼び出す。
        actual_ret[i] = call_cplat_vsscanf("abc,def", formats[i], dest);
        dest_diff[i] = memcmp(original, dest, sizeof(dest));
    }

    // Assert
    for (size_t i = 0; i < formats.size(); i++)
    {
        SCOPED_TRACE(formats[i]);
        // [確認_異常系 回数=8] - call_cplat_vsscanf() の戻り値が EOF であること。
        EXPECT_EQ(EOF, actual_ret[i]);
        // [確認_異常系 回数=8] - dest_diff[i] が 0 であること。(格納先を変更しないことの確認)
        EXPECT_EQ(0, dest_diff[i]);
    }
}

// cplat_sscanf でも幅のない %s が拒否されることの確認
TEST_F(stringTest, sscanf_rejects_unbounded_string_format)
{
    // Arrange
    char token[8] = "keep"; // [状態] - 格納先に "keep" を設定しておく。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 実行時に拒否される書式の確認。
    // [手順] - 入力 "abc" と "%s" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("abc", "%s", token);

    // Assert
    EXPECT_EQ(EOF, count);       // [確認_異常系] - cplat_sscanf() の戻り値が EOF であること。
    EXPECT_STREQ("keep", token); // [確認_異常系] - token が "keep" であること。(格納先を変更しないことの確認)
}

// 拒否する変換指定が 2 番目にある書式で、1 番目の格納先も変更しないことの確認
TEST_F(stringTest, sscanf_rejects_format_before_reading_input)
{
    // Arrange
    int value = -1;         // [状態] - 1 番目の格納先を -1 で初期化する。
    char token[8] = "keep"; // [状態] - 2 番目の格納先に "keep" を設定しておく。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 実行時に拒否される書式の確認。
    // [手順] - 入力 "1234 abc" と "%4d %s" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("1234 abc", "%4d %s", &value, token);

    // Assert
    EXPECT_EQ(EOF, count); // [確認_異常系] - cplat_sscanf() の戻り値が EOF であること。
    // [確認_異常系] - value が -1 であること。(入力を読まず、1 番目の格納先も変更しないことの確認)
    EXPECT_EQ(-1, value);
    EXPECT_STREQ("keep", token); // [確認_異常系] - token が "keep" であること。
}

// 代入を抑止した幅のない文字列の変換指定が拒否されないことの確認
TEST_F(stringTest, sscanf_accepts_suppressed_string_conversions)
{
    // Arrange
    int skipped_value = 0;
    int scanset_value = 0; // [状態] - 数値の受け取り先を 2 つ用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 文字列は読み飛ばすだけで格納しない。4 桁以下の 10 進数は int に収まる。
    // [手順] - 入力 "skip 1234" と "%*s %4d" を指定して cplat_sscanf() を呼び出す。
    int skipped_count = cplat_sscanf("skip 1234", "%*s %4d", &skipped_value);
    // 安全な scanf 書式: 文字列は読み飛ばすだけで格納しない。2 桁以下の 10 進数は int に収まる。
    // [手順] - 入力 "key,12" と "%*[^,],%2d" を指定して cplat_sscanf() を呼び出す。
    int scanset_count = cplat_sscanf("key,12", "%*[^,],%2d", &scanset_value);

    // Assert
    EXPECT_EQ(1, skipped_count);    // [確認_正常系] - "%*s %4d" に対する cplat_sscanf() の戻り値が 1 であること。
    EXPECT_EQ(1234, skipped_value); // [確認_正常系] - skipped_value が 1234 であること。
    EXPECT_EQ(1, scanset_count);    // [確認_正常系] - "%*[^,],%2d" に対する cplat_sscanf() の戻り値が 1 であること。
    EXPECT_EQ(12, scanset_value);   // [確認_正常系] - scanset_value が 12 であること。
}

// %% が変換指定として数えられないことの確認
TEST_F(stringTest, sscanf_does_not_treat_percent_literal_as_conversion)
{
    // Arrange
    int value = 0; // [状態] - 数値の受け取り先を用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: %% は文字 % との照合で、続く s は通常の文字である。2 桁以下の 10 進数は int に収まる。
    // [手順] - 入力 "%s 12" と "%%s %2d" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("%s 12", "%%s %2d", &value);

    // Assert
    EXPECT_EQ(1, count);  // [確認_正常系] - cplat_sscanf() の戻り値が 1 であること。(%%s を拒否しないことの確認)
    EXPECT_EQ(12, value); // [確認_正常系] - value が 12 であること。
}

// 文字の集合の中の ] を集合の要素として読み飛ばすことの確認
TEST_F(stringTest, sscanf_skips_scanset_containing_closing_bracket)
{
    // Arrange
    int unmatched_value = -1;
    int matched_value = -1; // [状態] - 数値の受け取り先を 2 つ用意し、-1 で初期化する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 文字列は読み飛ばすだけで格納しない。2 桁以下の 10 進数は int に収まる。
    // [手順] - 入力 "ab]12" と "%*[^]]%2d" を指定して cplat_sscanf() を呼び出す。
    int unmatched_count = cplat_sscanf("ab]12", "%*[^]]%2d", &unmatched_value);
    // 安全な scanf 書式: 文字列は読み飛ばすだけで格納しない。2 桁以下の 10 進数は int に収まる。
    // [手順] - 入力 "ab]12" と "%*[^]]]%2d" を指定して cplat_sscanf() を呼び出す。
    int matched_count = cplat_sscanf("ab]12", "%*[^]]]%2d", &matched_value);

    // Assert
    // [確認_正常系] - "%*[^]]%2d" に対する cplat_sscanf() の戻り値が 0 であること。(書式を拒否せず、標準の sscanf が入力の ] で照合を終えたことの確認)
    EXPECT_EQ(0, unmatched_count);
    EXPECT_EQ(-1, unmatched_value); // [確認_正常系] - unmatched_value が -1 であること。
    // [確認_正常系] - "%*[^]]]%2d" に対する cplat_sscanf() の戻り値が 1 であること。(集合の後の %2d を変換指定として読めたことの確認)
    EXPECT_EQ(1, matched_count);
    EXPECT_EQ(12, matched_value); // [確認_正常系] - matched_value が 12 であること。
}

// 幅付きの 16 進数で GUID の各欄が読み取られることの確認
TEST_F(stringTest, sscanf_reads_guid_fields)
{
    // Arrange
    unsigned int d[11] = {}; // [状態] - GUID の各欄の受け取り先を 11 個用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: すべての変換に幅があり、8 桁以下の 16 進数は unsigned int に収まる。文字列は格納しない。
    // [手順] - 入力 "12345678-1234-5678-9abc-def012345678" と GUID の書式を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("12345678-1234-5678-9abc-def012345678", "%8x-%4x-%4x-%2x%2x-%2x%2x%2x%2x%2x%2x", &d[0],
                             &d[1], &d[2], &d[3], &d[4], &d[5], &d[6], &d[7], &d[8], &d[9], &d[10]);

    // Assert
    EXPECT_EQ(11, count);         // [確認_正常系] - cplat_sscanf() の戻り値が 11 であること。
    EXPECT_EQ(0x12345678U, d[0]); // [確認_正常系] - d[0] が 0x12345678 であること。
    EXPECT_EQ(0x1234U, d[1]);     // [確認_正常系] - d[1] が 0x1234 であること。
    EXPECT_EQ(0x5678U, d[2]);     // [確認_正常系] - d[2] が 0x5678 であること。
    EXPECT_EQ(0x9aU, d[3]);       // [確認_正常系] - d[3] が 0x9a であること。
    EXPECT_EQ(0x78U, d[10]);      // [確認_正常系] - d[10] が 0x78 であること。
}

// %n で読んだ文字数を取得できることの確認
TEST_F(stringTest, sscanf_reports_consumed_length)
{
    // Arrange
    unsigned int year = 0U;
    unsigned int month = 0U;
    unsigned int day = 0U; // [状態] - 数値の受け取り先を 3 つ用意する。
    int consumed = -1;     // [状態] - 読んだ文字数の受け取り先を -1 で初期化する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: すべての変換に幅があり、4 桁以下の 10 進数は unsigned int に収まる。%n は int に格納する。
    // [手順] - 入力 "2026-12-15" と "%4u-%2u-%2u%n" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("2026-12-15", "%4u-%2u-%2u%n", &year, &month, &day, &consumed);

    // Assert
    // [確認_正常系] - cplat_sscanf() の戻り値が 3 であること。(%n は変換数に含まれないことの確認)
    EXPECT_EQ(3, count);
    EXPECT_EQ(2026U, year);  // [確認_正常系] - year が 2026 であること。
    EXPECT_EQ(12U, month);   // [確認_正常系] - month が 12 であること。
    EXPECT_EQ(15U, day);     // [確認_正常系] - day が 15 であること。
    EXPECT_EQ(10, consumed); // [確認_正常系] - consumed が 10 であること。(入力の全体を読んだことの確認)
}

// 幅付きの文字列の変換指定は拒否されず標準どおりに動作することの確認
TEST_F(stringTest, sscanf_does_not_reject_width_limited_string)
{
    // Arrange
    char token[8] = {}; // [状態] - 8 バイトの格納先を用意する。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 実行時に拒否されない書式の確認。幅 7 は 8 バイトの格納先に収まる。規範では使わない変換指定である。
    // [手順] - 入力 "abcdefghij" と "%7s" を指定して cplat_sscanf() を呼び出す。
    int count = cplat_sscanf("abcdefghij", "%7s", token);

    // Assert
    EXPECT_EQ(1, count);            // [確認_正常系] - cplat_sscanf() の戻り値が 1 であること。
    EXPECT_STREQ("abcdefg", token); // [確認_正常系] - token が "abcdefg" であること。(幅 7 で切れることの確認)
}

// 変換指定子のない末尾の % を含む書式が、書式の検査で拒否されないことの確認
TEST_F(stringTest, vsscanf_does_not_reject_incomplete_conversion_at_end)
{
    // Arrange
    const std::array<const char *, 1> formats = {{
        "%2d%",
    }}; // [状態] - 幅付きの数値の後に、変換指定子のない % で終わる書式を用意する。
    int value = -1; // [状態] - 格納先を -1 にしておく。

    // Pre-Assert

    // Act
    // 安全な scanf 書式: 実行時に拒否されない書式の確認。%2d は int の格納先と一致する。
    // [手順] - 入力 "12" と "%2d%" を指定して call_cplat_vsscanf() を呼び出す。
    int count = call_cplat_vsscanf("12", formats[0], &value);

    // Assert
    // [確認_正常系] - call_cplat_vsscanf() の戻り値が 1 であること。(書式の検査で拒否されず、%2d を読み取ったことの確認)
    EXPECT_EQ(1, count);
    EXPECT_EQ(12, value); // [確認_正常系] - value が 12 であること。
}

// cplat_strdup が文字列を複製することの確認
TEST_F(stringTest, strdup_duplicates_string)
{
    // Arrange
    const char *src = "hello"; // [状態] - 複製元の文字列を "hello" とする。

    // Pre-Assert

    // Act
    char *dup = cplat_strdup(src); // [手順] - "hello" を指定して cplat_strdup() を呼び出す。

    // Assert
    ASSERT_NE(nullptr, dup);    // [確認_正常系] - cplat_strdup() の戻り値が nullptr 以外であること。
    EXPECT_STREQ("hello", dup); // [確認_正常系] - cplat_strdup() の戻り値が "hello" であること。
    EXPECT_NE(src, dup); // [確認_正常系] - cplat_strdup() の戻り値が src 以外であること。(複製領域が別であることの確認)

    // Cleanup
    free(dup);
}

// cplat_strdup が NULL に対して NULL を返すことの確認
TEST_F(stringTest, strdup_null_returns_null)
{
    // Arrange

    // Pre-Assert

    // Act
    char *dup = cplat_strdup(nullptr); // [手順] - 複製元に nullptr を指定して cplat_strdup() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_strdup() の戻り値が nullptr であること。(複製元が nullptr のとき nullptr を返すことの確認)
    EXPECT_EQ(nullptr, dup);
}

// ワイド文字列がコピーされることの確認
TEST_F(stringTest, wcscpy_success)
{
    // Arrange
    wchar_t buf[8]; // [状態] - 8 要素のワイド文字列コピー先を用意する。

    // Pre-Assert

    // Act
    int result = cplat_wcscpy(buf, CPLAT_COUNTOF(buf),
                              L"abc"); // [手順] - ワイド文字列 L"abc" を指定して cplat_wcscpy() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, result); // [確認_正常系] - cplat_wcscpy() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(L"abc", buf);   // [確認_正常系] - buf が L"abc" であること。
}

// ワイド文字列の NULL 引数と容量不足が拒否されることの確認
TEST_F(stringTest, wcscpy_rejects_invalid_arguments)
{
    // Arrange
    wchar_t buf[4] = L"old"; // [状態] - 内容を保持した 4 要素のワイド文字列バッファーを用意する。

    // Pre-Assert

    // Act
    int null_destination_result = cplat_wcscpy(
        nullptr, 4u, L"abc"); // [手順] - ワイド文字列のコピー先に nullptr を指定して cplat_wcscpy() を呼び出す。
    int zero_size_result = cplat_wcscpy(
        buf, 0u, L"abc"); // [手順] - ワイド文字列のコピー先サイズに 0 を指定して cplat_wcscpy() を呼び出す。
    int null_source_result = cplat_wcscpy(
        buf, 4, nullptr); // [手順] - ワイド文字列のコピー元に nullptr を指定して cplat_wcscpy() を呼び出す。
    int short_buffer_result =
        cplat_wcscpy(buf, 4, L"abcd"); // [手順] - 終端を含めて容量を超える文字列を指定して cplat_wcscpy() を呼び出す。

    // Assert
    // [確認_異常系] - コピー元が nullptr の cplat_wcscpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_source_result);
    // [確認_異常系] - コピー先が nullptr の cplat_wcscpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_destination_result);
    // [確認_異常系] - コピー先サイズが 0 の cplat_wcscpy() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_size_result);
    // [確認_異常系] - 容量不足の cplat_wcscpy() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, short_buffer_result);
    // [確認_異常系] - buf[0] が L'\0' であること。(容量不足時にコピー先が空文字列へクリアされることの確認)
    EXPECT_EQ(L'\0', buf[0]);
}

// ASCII の大文字小文字だけが異なる文字列を一致と判定することの確認
TEST_F(stringTest, strcasecmp_ignores_ascii_case)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret = cplat_strcasecmp(
        "AbC", "aBc"); // [手順] - ASCII の大小だけが異なる文字列を指定して cplat_strcasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_strcasecmp() の戻り値が 0 であること。(ASCII の大文字小文字を無視して等しいことの確認)
    EXPECT_EQ(0, actual_ret);
}

// 大文字小文字を無視しても異なる文字列を順序付きで判定することの確認
TEST_F(stringTest, strcasecmp_orders_unequal_strings)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret_less =
        cplat_strcasecmp("abc", "abd"); // [手順] - 小さい文字列を指定して cplat_strcasecmp() を呼び出す。
    int actual_ret_greater =
        cplat_strcasecmp("abd", "abc"); // [手順] - 大きい文字列を指定して cplat_strcasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - 小さい側の cplat_strcasecmp() の戻り値が -1 であること。(左辺が右辺より小さいことの確認)
    EXPECT_EQ(-1, actual_ret_less);
    // [確認_正常系] - 大きい側の cplat_strcasecmp() の戻り値が 1 であること。(左辺が右辺より大きいことの確認)
    EXPECT_EQ(1, actual_ret_greater);
}

// 一方が他方の先頭部分である文字列を、短い側が小さいと判定することの確認
TEST_F(stringTest, strcasecmp_orders_prefix_strings)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret_shorter =
        cplat_strcasecmp("abc", "ABCD"); // [手順] - 短い側を左辺にして cplat_strcasecmp() を呼び出す。
    int actual_ret_longer =
        cplat_strcasecmp("ABCD", "abc"); // [手順] - 長い側を左辺にして cplat_strcasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - 短い側を左辺にした cplat_strcasecmp() の戻り値が -1 であること。(短い側が小さいことの確認)
    EXPECT_EQ(-1, actual_ret_shorter);
    // [確認_正常系] - 長い側を左辺にした cplat_strcasecmp() の戻り値が 1 であること。(長い側が大きいことの確認)
    EXPECT_EQ(1, actual_ret_longer);
}

// 空文字列どうしを一致と判定することの確認
TEST_F(stringTest, strcasecmp_empty_strings_are_equal)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret = cplat_strcasecmp("", ""); // [手順] - 空文字列どうしを指定して cplat_strcasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_strcasecmp() の戻り値が 0 であること。(空文字列どうしが等しいことの確認)
    EXPECT_EQ(0, actual_ret);
}

// 非 ASCII バイトは畳まず符号なしバイトとして比較することの確認
TEST_F(stringTest, strcasecmp_does_not_fold_non_ascii_bytes)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_strcasecmp("\xC1", "\xE1"); // [手順] - ASCII 外の 2 バイトを指定して cplat_strcasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_strcasecmp() の戻り値が -1 であること。(非 ASCII バイトを畳まず 0xC1 が 0xE1 より小さいことの確認)
    EXPECT_EQ(-1, actual_ret);
}

// NULL 引数を全順序で扱うことの確認
TEST_F(stringTest, strcasecmp_orders_null_arguments)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret_both_null =
        cplat_strcasecmp(nullptr, nullptr); // [手順] - 両方に nullptr を指定して cplat_strcasecmp() を呼び出す。
    int actual_ret_lhs_null =
        cplat_strcasecmp(nullptr, "a"); // [手順] - 左辺だけに nullptr を指定して cplat_strcasecmp() を呼び出す。
    int actual_ret_rhs_null =
        cplat_strcasecmp("a", nullptr); // [手順] - 右辺だけに nullptr を指定して cplat_strcasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - 両方 nullptr の cplat_strcasecmp() の戻り値が 0 であること。(nullptr どうしを等しいと扱うことの確認)
    EXPECT_EQ(0, actual_ret_both_null);
    // [確認_正常系] - 左辺だけ nullptr の cplat_strcasecmp() の戻り値が -1 であること。(nullptr を nullptr 以外より小さいと扱うことの確認)
    EXPECT_EQ(-1, actual_ret_lhs_null);
    // [確認_正常系] - 右辺だけ nullptr の cplat_strcasecmp() の戻り値が 1 であること。(nullptr 以外を nullptr より大きいと扱うことの確認)
    EXPECT_EQ(1, actual_ret_rhs_null);
}

// 指定バイト数までの大小無視比較が一致することの確認
TEST_F(stringTest, strncasecmp_compares_limited_prefix)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret_prefix =
        cplat_strncasecmp("File", "file.txt",
                          4u); // [手順] - 先頭 4 バイトだけを比較する count を指定して cplat_strncasecmp() を呼び出す。
    int actual_ret_full = cplat_strncasecmp(
        "File", "file.txt", 5u); // [手順] - 5 バイト目までを比較する count を指定して cplat_strncasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - 先頭 4 バイトの cplat_strncasecmp() の戻り値が 0 であること。(先頭 4 バイトが大文字小文字を無視して等しいことの確認)
    EXPECT_EQ(0, actual_ret_prefix);
    // [確認_正常系] - 5 バイト目までの cplat_strncasecmp() の戻り値が -1 であること。(終端が '.' より小さいことの確認)
    EXPECT_EQ(-1, actual_ret_full);
}

// 比較バイト数が 0 のとき一致と判定することの確認
TEST_F(stringTest, strncasecmp_zero_count_is_equal)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret = cplat_strncasecmp(nullptr, "abc",
                                       0u); // [手順] - count 0 と nullptr を指定して cplat_strncasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - count が 0 の cplat_strncasecmp() の戻り値が 0 であること。(比較バイト数 0 を等しいと扱うことの確認)
    EXPECT_EQ(0, actual_ret);
}

// strncasecmp が NULL 引数を全順序で扱うことの確認
TEST_F(stringTest, strncasecmp_orders_null_arguments)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret_both_null = cplat_strncasecmp(
        nullptr, nullptr, 1u); // [手順] - count 1 と両方の nullptr を指定して cplat_strncasecmp() を呼び出す。
    int actual_ret_lhs_null = cplat_strncasecmp(
        nullptr, "a", 1u); // [手順] - count 1 と左辺だけの nullptr を指定して cplat_strncasecmp() を呼び出す。
    int actual_ret_rhs_null = cplat_strncasecmp(
        "a", nullptr, 1u); // [手順] - count 1 と右辺だけの nullptr を指定して cplat_strncasecmp() を呼び出す。

    // Assert
    // [確認_正常系] - 両方 nullptr の cplat_strncasecmp() の戻り値が 0 であること。(nullptr どうしを等しいと扱うことの確認)
    EXPECT_EQ(0, actual_ret_both_null);
    // [確認_正常系] - 左辺だけ nullptr の cplat_strncasecmp() の戻り値が -1 であること。(nullptr を nullptr 以外より小さいと扱うことの確認)
    EXPECT_EQ(-1, actual_ret_lhs_null);
    // [確認_正常系] - 右辺だけ nullptr の cplat_strncasecmp() の戻り値が 1 であること。(nullptr 以外を nullptr より大きいと扱うことの確認)
    EXPECT_EQ(1, actual_ret_rhs_null);
}
