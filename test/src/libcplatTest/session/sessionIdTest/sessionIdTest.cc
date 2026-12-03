#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/base/result.h>
#include <cplat/session/session.h>
#include <cplat/session/session_id.h>

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>

static_assert(sizeof(cplat_session_id) == 64U, "cplat_session_id の大きさは 64 [byte] である");
static_assert(sizeof(cplat_session_info) == 148U, "cplat_session_info の大きさは 148 [byte] である");

namespace
{

/** make_filled_id() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** 識別子をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
cplat_session_id make_filled_id()
{
    cplat_session_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_session_id &id)
{
    cplat_session_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** 文字列から識別子を作る (成功する文字列だけを渡す)。 */
cplat_session_id make_id(const char *text)
{
    cplat_session_id id = {};

    (void)std::snprintf(id.text, sizeof(id.text), "%s", text);

    return id;
}

} // namespace

// 1 桁の数字から識別子を作れ、残りが 0 で埋まることの確認
TEST(sessionIdTest, from_string_succeeds_with_single_digit)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_session_id expected = {};         // [状態] - 期待する識別子を、ゼロ初期化で用意する。
    expected.text[0] = '2';                 // [状態] - 期待する識別子の先頭を '2' にする。

    // Act
    int actual_ret =
        cplat_session_id_from_string(&id, "2"); // [手順] - "2" を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - 先頭が '2' で、残りがすべて 0 であること。
}

// 英字と数字の混在から識別子を作れることの確認
TEST(sessionIdTest, from_string_succeeds_with_letters_and_digits)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_session_id expected = {};         // [状態] - 期待する識別子を、ゼロ初期化で用意する。
    expected.text[0] = 'c';                 // [状態] - 期待する識別子の先頭を 'c' にする。
    expected.text[1] = '1';                 // [状態] - 期待する識別子の 2 文字目を '1' にする。

    // Act
    int actual_ret =
        cplat_session_id_from_string(&id, "c1"); // [手順] - "c1" を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0,
              std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - 先頭が "c1" で、残りがすべて 0 であること。
}

// 大文字を含む識別子を作れることの確認
TEST(sessionIdTest, from_string_succeeds_with_upper_case)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, "Zz09"); // [手順] - "Zz09" を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                        // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("Zz09", id.text);                          // [確認_正常系] - text が "Zz09" であること。
    EXPECT_EQ(0, id.text[4]);                               // [確認_正常系] - 終端の次の要素が 0 であること。
    EXPECT_EQ(0, id.text[CPLAT_SESSION_ID_TEXT_SIZE - 1U]); // [確認_正常系] - 末尾の要素が 0 であること。
}

// 63 文字の識別子を作れ、末尾が NUL 終端になることの確認
TEST(sessionIdTest, from_string_succeeds_with_63_characters)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    std::string text(63U, 'a');             // [状態] - 'a' が 63 文字の文字列を用意する。
    cplat_session_id expected = {};         // [状態] - 期待する識別子を、ゼロ初期化で用意する。
    std::memset(expected.text, 'a', 63U);   // [状態] - 期待する識別子の先頭 63 文字を 'a' にする。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, text.c_str()); // [手順] - 63 文字の文字列を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id,
                             sizeof(id))); // [確認_正常系] - 63 文字が格納され、末尾の 1 [byte] が 0 であること。
}

// 出力先が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    // (なし)

    // Act
    int actual_ret = cplat_session_id_from_string(
        nullptr, "2"); // [手順] - id_out に NULL を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}

// 文字列が NULL の場合に INVALID_ARGUMENT を返し、出力先を書き換えないことの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_text_is_null)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, nullptr); // [手順] - text に NULL を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 空文字列の場合に INVALID_ARGUMENT を返し、出力先を書き換えないことの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_text_is_empty)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, ""); // [手順] - 空文字列を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// ハイフンを含む場合に INVALID_ARGUMENT を返し、出力先を書き換えないことの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_text_has_hyphen)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, "a-b"); // [手順] - "a-b" を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 空白を含む場合に INVALID_ARGUMENT を返し、出力先を書き換えないことの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_text_has_space)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, "1 2"); // [手順] - "1 2" を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 先頭に空白がある場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_text_starts_with_space)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret =
        cplat_session_id_from_string(&id, " 2"); // [手順] - " 2" を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 64 文字の場合に OUT_OF_RANGE を返し、出力先を書き換えないことの確認
TEST(sessionIdTest, from_string_returns_out_of_range_when_text_has_64_characters)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    std::string text(64U, 'a');             // [状態] - 'a' が 64 文字の文字列を用意する。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id, text.c_str()); // [手順] - 64 文字の文字列を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_TRUE(is_filled_id(id));                 // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 長い文字列に英数字以外が含まれる場合は、長さより文字の不正を優先することの確認
TEST(sessionIdTest, from_string_returns_invalid_argument_when_long_text_has_invalid_character)
{
    // Arrange
    cplat_session_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    std::string text(70U, 'a');             // [状態] - 'a' が 70 文字の文字列を用意する。
    text[69] = '-';                         // [状態] - 末尾の文字を '-' にする。

    // Act
    int actual_ret = cplat_session_id_from_string(
        &id,
        text.c_str()); // [手順] - 末尾が '-' の 70 文字の文字列を指定して cplat_session_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT,
              actual_ret);         // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// text が等しい識別子で 1 を返すことの確認
TEST(sessionIdTest, equals_returns_one_when_texts_are_equal)
{
    // Arrange
    cplat_session_id left = make_id("c1");  // [状態] - "c1" の識別子を用意する。
    cplat_session_id right = make_id("c1"); // [状態] - 同じ "c1" の識別子を別の変数に用意する。

    // Act
    int actual_ret = cplat_session_id_equals(
        &left, &right); // [手順] - 等しい 2 つの識別子を指定して cplat_session_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual_ret); // [確認_正常系] - 戻り値が 1 であること。
}

// text が異なる識別子で 0 を返すことの確認
TEST(sessionIdTest, equals_returns_zero_when_texts_differ)
{
    // Arrange
    cplat_session_id left = make_id("c1");  // [状態] - "c1" の識別子を用意する。
    cplat_session_id right = make_id("c2"); // [状態] - "c2" の識別子を用意する。

    // Act
    int actual_ret = cplat_session_id_equals(
        &left, &right); // [手順] - 異なる 2 つの識別子を指定して cplat_session_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// 一方が他方の接頭辞である識別子で 0 を返すことの確認
TEST(sessionIdTest, equals_returns_zero_when_one_text_is_prefix_of_other)
{
    // Arrange
    cplat_session_id left = make_id("1");   // [状態] - "1" の識別子を用意する。
    cplat_session_id right = make_id("10"); // [状態] - "10" の識別子を用意する。

    // Act
    int actual_ret = cplat_session_id_equals(
        &left, &right); // [手順] - "1" と "10" の識別子を指定して cplat_session_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// 左が NULL の場合に 0 を返すことの確認
TEST(sessionIdTest, equals_returns_zero_when_left_is_null)
{
    // Arrange
    cplat_session_id right = make_id("c1"); // [状態] - "c1" の識別子を用意する。

    // Act
    int actual_ret = cplat_session_id_equals(
        nullptr, &right); // [手順] - left に NULL を指定して cplat_session_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_異常系] - 戻り値が 0 であること。
}

// 右が NULL の場合に 0 を返すことの確認
TEST(sessionIdTest, equals_returns_zero_when_right_is_null)
{
    // Arrange
    cplat_session_id left = make_id("c1"); // [状態] - "c1" の識別子を用意する。

    // Act
    int actual_ret = cplat_session_id_equals(
        &left, nullptr); // [手順] - right に NULL を指定して cplat_session_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_異常系] - 戻り値が 0 であること。
}

// 両方が NULL の場合に 0 を返すことの確認
TEST(sessionIdTest, equals_returns_zero_when_both_are_null)
{
    // Arrange
    // (なし)

    // Act
    int actual_ret = cplat_session_id_equals(
        nullptr, nullptr); // [手順] - 両方に NULL を指定して cplat_session_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_異常系] - 戻り値が 0 であること。
}
