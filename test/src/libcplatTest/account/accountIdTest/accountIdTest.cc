/* Windows SDK のヘッダーを testfw.h の using namespace std より前に取り込み、byte のあいまいさを避ける。 */
#include <cplat/account/account_internal.h>
#if defined(PLATFORM_WINDOWS)
    #include <sddl.h>
#endif /* PLATFORM_WINDOWS */

#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/account/account.h>
#include <cplat/base/platform.h>
#include <cplat/base/result.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <string>

namespace
{

/** make_filled_id() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** 識別子をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
cplat_account_id make_filled_id()
{
    cplat_account_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_account_id &id)
{
    cplat_account_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** 4 [byte] の数値の識別子 (USER) を作る。 */
cplat_account_id make_number_id(uint32_t number)
{
    cplat_account_id id = {};

    id.kind = CPLAT_ACCOUNT_KIND_USER;
    id.size = 4U;
    std::memcpy(id.value, &number, sizeof(number));

    return id;
}

#if defined(PLATFORM_LINUX)
/** この OS の有効な識別子の文字列表現。 */
constexpr char kValidIdText[] = "1000";

/** この OS の有効な識別子 (USER) を作る。 */
cplat_account_id make_valid_id()
{
    return make_number_id(1000U);
}
#elif defined(PLATFORM_WINDOWS)
/** この OS の有効な識別子の文字列表現。 */
constexpr char kValidIdText[] = "S-1-5-18";

/** この OS の有効な識別子 (USER、S-1-5-18) を作る。 */
cplat_account_id make_valid_id()
{
    static const uint8_t kSid[] = {1U, 1U, 0U, 0U, 0U, 0U, 0U, 5U, 18U, 0U, 0U, 0U};
    cplat_account_id id = {};

    id.kind = CPLAT_ACCOUNT_KIND_USER;
    id.size = sizeof(kSid);
    std::memcpy(id.value, kSid, sizeof(kSid));

    return id;
}
#endif /* PLATFORM_ */

} // namespace

// 出力先が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_text_out_is_null)
{
    // Arrange
    cplat_account_id id = make_valid_id(); // [状態] - 有効な識別子を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        nullptr, CPLAT_ACCOUNT_ID_TEXT_SIZE,
        &id); // [手順] - text_out に nullptr を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 出力先の大きさが 0 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_text_size_is_zero)
{
    // Arrange
    cplat_account_id id = make_valid_id();       // [状態] - 有効な識別子を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, 0U, &id); // [手順] - text_size に 0 を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 識別子が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_id_is_null)
{
    // Arrange
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x'}; // [状態] - 出力先を、書き換わったことが分かる値で用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text), nullptr); // [手順] - id に nullptr を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', text[0]); // [確認_異常系] - 出力先の先頭が空文字列になること。
}

// kind が NONE の識別子で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_account_id id = make_valid_id();         // [状態] - 有効な識別子を用意する。
    id.kind = CPLAT_ACCOUNT_KIND_NONE;             // [状態] - kind を CPLAT_ACCOUNT_KIND_NONE にする。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x'}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 不正な識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', text[0]); // [確認_異常系] - 出力先の先頭が空文字列になること。
}

// size が 0 の識別子で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_size_is_zero)
{
    // Arrange
    cplat_account_id id = make_valid_id();         // [状態] - 有効な識別子を用意する。
    id.size = 0U;                                  // [状態] - size を 0 にする。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x'}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 不正な識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', text[0]); // [確認_異常系] - 出力先の先頭が空文字列になること。
}

// size が 69 の識別子で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_size_exceeds_max)
{
    // Arrange
    cplat_account_id id = make_valid_id();         // [状態] - 有効な識別子を用意する。
    id.size = CPLAT_ACCOUNT_ID_VALUE_SIZE + 1U;    // [状態] - size を CPLAT_ACCOUNT_ID_VALUE_SIZE + 1 (69) にする。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x'}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 不正な識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ('\0', text[0]); // [確認_異常系] - 出力先の先頭が空文字列になること。
}

// size より後ろに 0 でない値があっても受理することの確認
TEST(accountIdTest, to_string_accepts_nonzero_bytes_after_size)
{
    // Arrange
    cplat_account_id id = make_valid_id();       // [状態] - 有効な識別子を用意する。
    id.value[sizeof(id.value) - 1U] = 0xFFU;     // [状態] - size より後ろの最後の位置へ 0 でない値を置く。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text),
        &id); // [手順] - size より後ろに 0 でない値がある識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);  // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ(kValidIdText, text); // [確認_正常系] - text が有効な識別子の文字列表現と等しいこと。
}

// text が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_null)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, nullptr,
        CPLAT_ACCOUNT_KIND_USER); // [手順] - text に nullptr を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// text が空の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_empty)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - text に空文字列を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// id_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange

    // Act
    int actual_ret = cplat_account_id_from_string(
        nullptr, kValidIdText,
        CPLAT_ACCOUNT_KIND_USER); // [手順] - id_out に nullptr を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// kind が NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, kValidIdText,
        CPLAT_ACCOUNT_KIND_NONE); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 同じ値の識別子で 1 を返すことの確認
TEST(accountIdTest, equals_returns_one_when_values_are_same)
{
    // Arrange
    cplat_account_id left = make_valid_id();  // [状態] - 1 つ目の識別子を用意する。
    cplat_account_id right = make_valid_id(); // [状態] - 2 つ目の識別子を、1 つ目と同じ値で用意する。

    // Act
    int actual_ret = cplat_account_id_equals(
        &left, &right); // [手順] - 同じ値の識別子を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual_ret); // [確認_正常系] - 戻り値が 1 であること。
}

// kind だけが異なる識別子で 0 を返すことの確認
TEST(accountIdTest, equals_returns_zero_when_kind_differs)
{
    // Arrange
    cplat_account_id left = make_valid_id();  // [状態] - 1 つ目の識別子を用意する。
    cplat_account_id right = make_valid_id(); // [状態] - 2 つ目の識別子を、1 つ目と同じ値で用意する。
    right.kind = CPLAT_ACCOUNT_KIND_GROUP;    // [状態] - 2 つ目の kind だけを GROUP にする。

    // Act
    int actual_ret = cplat_account_id_equals(
        &left, &right); // [手順] - kind だけが異なる識別子を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// size が異なる識別子で 0 を返すことの確認
TEST(accountIdTest, equals_returns_zero_when_size_differs)
{
    // Arrange
    cplat_account_id left = make_valid_id();  // [状態] - 1 つ目の識別子を用意する。
    cplat_account_id right = make_valid_id(); // [状態] - 2 つ目の識別子を、1 つ目と同じ値で用意する。
    right.size = left.size - 1U;              // [状態] - 2 つ目の size を 1 小さくする。

    // Act
    int actual_ret = cplat_account_id_equals(
        &left, &right); // [手順] - size が異なる識別子を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// value が異なる識別子で 0 を返すことの確認
TEST(accountIdTest, equals_returns_zero_when_value_differs)
{
    // Arrange
    cplat_account_id left = make_valid_id();  // [状態] - 1 つ目の識別子を用意する。
    cplat_account_id right = make_valid_id(); // [状態] - 2 つ目の識別子を、1 つ目と同じ値で用意する。
    right.value[0] ^= 0x01U;                  // [状態] - 2 つ目の value の先頭の 1 bit を反転する。

    // Act
    int actual_ret = cplat_account_id_equals(
        &left, &right); // [手順] - value が異なる識別子を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// size より後ろの値の違いを無視して 1 を返すことの確認
TEST(accountIdTest, equals_ignores_bytes_after_size)
{
    // Arrange
    cplat_account_id left = make_valid_id();       // [状態] - 1 つ目の識別子を用意する。
    cplat_account_id right = make_valid_id();      // [状態] - 2 つ目の識別子を、1 つ目と同じ値で用意する。
    right.value[sizeof(right.value) - 1U] = 0xFFU; // [状態] - 2 つ目の size より後ろの最後の位置へ 0 でない値を置く。

    // Act
    int actual_ret = cplat_account_id_equals(
        &left, &right); // [手順] - size より後ろだけが異なる識別子を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(1, actual_ret); // [確認_正常系] - 戻り値が 1 であること。
}

// 1 つ目が NULL の場合に 0 を返すことの確認
TEST(accountIdTest, equals_returns_zero_when_left_is_null)
{
    // Arrange
    cplat_account_id right = make_valid_id(); // [状態] - 2 つ目の識別子を、1 つ目と同じ値で用意する。

    // Act
    int actual_ret = cplat_account_id_equals(
        nullptr, &right); // [手順] - left に nullptr を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// 2 つ目が NULL の場合に 0 を返すことの確認
TEST(accountIdTest, equals_returns_zero_when_right_is_null)
{
    // Arrange
    cplat_account_id left = make_valid_id(); // [状態] - 1 つ目の識別子を用意する。

    // Act
    int actual_ret = cplat_account_id_equals(
        &left, nullptr); // [手順] - right に nullptr を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// 両方が NULL の場合に 0 を返すことの確認
TEST(accountIdTest, equals_returns_zero_when_both_are_null)
{
    // Arrange

    // Act
    int actual_ret = cplat_account_id_equals(
        nullptr, nullptr); // [手順] - 両方に nullptr を指定して cplat_account_id_equals() を呼び出す。

    // Assert
    EXPECT_EQ(0, actual_ret); // [確認_正常系] - 戻り値が 0 であること。
}

// 数値から識別子を作ると kind、size、value が設定されることの確認
TEST(accountIdTest, internal_from_number_sets_fields)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。
    const uint32_t kNumber = 0x01020304U;   // [状態] - 数値を用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_number(
        kNumber, CPLAT_ACCOUNT_KIND_GROUP,
        &id); // [手順] - GROUP を指定して cplat_internal_account_id_from_number() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_GROUP, id.kind); // [確認_正常系] - kind が GROUP であること。
    EXPECT_EQ(4U, id.size);                       // [確認_正常系] - size が 4 であること。
    // [確認_正常系] - value の先頭 4 [byte] が数値のホストのバイト順の値であること。
    EXPECT_EQ(0, std::memcmp(id.value, &kNumber, sizeof(kNumber)));
    EXPECT_EQ(0U, id.value[sizeof(id.value) - 1U]); // [確認_正常系] - value の最後の位置が 0 であること。
}

// 数値から識別子を作るとき kind が NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_number_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_number(
        1U, CPLAT_ACCOUNT_KIND_NONE,
        &id); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_internal_account_id_from_number() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 数値から識別子を作るとき id_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_number_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange

    // Act
    int actual_ret = cplat_internal_account_id_from_number(
        1U, CPLAT_ACCOUNT_KIND_USER,
        nullptr); // [手順] - id_out に nullptr を指定して cplat_internal_account_id_from_number() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 識別子から数値を取り出せることの確認
TEST(accountIdTest, internal_to_number_returns_number)
{
    // Arrange
    cplat_account_id id = make_number_id(0x01020304U); // [状態] - 数値 0x01020304 の識別子を用意する。
    uint32_t number = 0U;                              // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_internal_account_id_to_number(
        &id, &number); // [手順] - cplat_internal_account_id_to_number() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0x01020304U, number);  // [確認_正常系] - number が 0x01020304 であること。
}

// 識別子から数値を取り出すとき、size が 4 でない識別子で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_to_number_returns_invalid_argument_when_size_is_not_four)
{
    // Arrange
    cplat_account_id id = make_number_id(1U); // [状態] - 有効な識別子を用意する。
    id.size = 8U;                             // [状態] - size を 8 にする。
    uint32_t number = 0xAAAAAAAAU;            // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_internal_account_id_to_number(
        &id, &number); // [手順] - 不正な識別子を指定して cplat_internal_account_id_to_number() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0xAAAAAAAAU, number); // [確認_異常系] - number が書き換えられていないこと。
}

// 識別子から数値を取り出すとき、kind が NONE の識別子で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_to_number_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    cplat_account_id id = make_number_id(1U); // [状態] - 有効な識別子を用意する。
    id.kind = CPLAT_ACCOUNT_KIND_NONE;        // [状態] - kind を CPLAT_ACCOUNT_KIND_NONE にする。
    uint32_t number = 0xAAAAAAAAU;            // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_internal_account_id_to_number(
        &id, &number); // [手順] - 不正な識別子を指定して cplat_internal_account_id_to_number() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(0xAAAAAAAAU, number); // [確認_異常系] - number が書き換えられていないこと。
}

// 識別子から数値を取り出すとき、引数が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_to_number_returns_invalid_argument_when_arguments_are_null)
{
    // Arrange
    cplat_account_id id = make_number_id(1U); // [状態] - 有効な識別子を用意する。
    uint32_t number = 0U;                     // [状態] - 出力先を用意する。

    // Act
    int actual_ret_id = cplat_internal_account_id_to_number(
        nullptr, &number); // [手順] - id に nullptr を指定して cplat_internal_account_id_to_number() を呼び出す。
    int actual_ret_number = cplat_internal_account_id_to_number(
        &id, nullptr); // [手順] - number_out に nullptr を指定して cplat_internal_account_id_to_number() を呼び出す。

    // Assert
    // [確認_異常系] - id が nullptr の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_id);
    // [確認_異常系] - number_out が nullptr の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret_number);
}

// SID のバイト列から識別子を作れることの確認
TEST(accountIdTest, internal_from_sid_bytes_creates_id)
{
    // Arrange
    const uint8_t kSid[] = {1U, 1U, 0U,  0U, 0U, 0U,
                            0U, 5U, 18U, 0U, 0U, 0U}; // [状態] - S-1-5-18 のバイト列を用意する。
    cplat_account_id id = make_filled_id();           // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        kSid, sizeof(kSid), CPLAT_ACCOUNT_KIND_GROUP,
        &id); // [手順] - GROUP を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                         // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_GROUP, id.kind);            // [確認_正常系] - kind が GROUP であること。
    EXPECT_EQ(sizeof(kSid), static_cast<size_t>(id.size));   // [確認_正常系] - size がバイト列の長さと等しいこと。
    EXPECT_EQ(0, std::memcmp(id.value, kSid, sizeof(kSid))); // [確認_正常系] - value の先頭がバイト列と等しいこと。
    EXPECT_EQ(0U, id.value[sizeof(kSid)]);                   // [確認_正常系] - バイト列より後ろが 0 であること。
}

// 副権限が 15 個の SID のバイト列を受理することの確認
TEST(accountIdTest, internal_from_sid_bytes_accepts_fifteen_sub_authorities)
{
    // Arrange
    uint8_t sid[68] = {1U, 15U};            // [状態] - 副権限が 15 個 (長さ 68 [byte]) のバイト列を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, sizeof(sid), CPLAT_ACCOUNT_KIND_USER,
        &id); // [手順] - cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(68U, id.size);         // [確認_正常系] - size が 68 であること。
}

// SID のバイト列から識別子を作るとき、版が 2 の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_revision_is_two)
{
    // Arrange
    uint8_t sid[72] = {1U, 1U, 0U, 0U, 0U,
                       0U, 0U, 5U, 18U};    // [状態] - S-1-5-18 のバイト列を、余裕のある配列に用意する。
    sid[0] = 2U;                            // [状態] - 版を 2 にする。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, 12U, CPLAT_ACCOUNT_KIND_USER,
        &id); // [手順] - 版が 2 のバイト列を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID のバイト列から識別子を作るとき、副権限が 0 個の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_sub_authority_count_is_zero)
{
    // Arrange
    uint8_t sid[72] = {1U, 1U, 0U, 0U, 0U,
                       0U, 0U, 5U, 18U};    // [状態] - S-1-5-18 のバイト列を、余裕のある配列に用意する。
    sid[1] = 0U;                            // [状態] - 副権限の数を 0 にする。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, 8U, CPLAT_ACCOUNT_KIND_USER,
        &id); // [手順] - 副権限が 0 個のバイト列を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID のバイト列から識別子を作るとき、副権限が 16 個の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_sub_authority_count_is_sixteen)
{
    // Arrange
    uint8_t sid[72] = {1U, 1U, 0U, 0U, 0U,
                       0U, 0U, 5U, 18U};    // [状態] - S-1-5-18 のバイト列を、余裕のある配列に用意する。
    sid[1] = 16U;                           // [状態] - 副権限の数を 16 にする。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, 72U, CPLAT_ACCOUNT_KIND_USER,
        &id); // [手順] - 副権限が 16 個 (長さ 72 [byte]) のバイト列を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID のバイト列から識別子を作るとき、長さが副権限の数と合わない場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_size_does_not_match_count)
{
    // Arrange
    uint8_t sid[72] = {1U, 1U, 0U, 0U, 0U,
                       0U, 0U, 5U, 18U};    // [状態] - S-1-5-18 のバイト列を、余裕のある配列に用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, 16U, CPLAT_ACCOUNT_KIND_USER,
        &id); // [手順] - 副権限が 1 個で長さが 16 [byte] のバイト列を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID のバイト列から識別子を作るとき、sid が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_sid_is_null)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        nullptr, 12U, CPLAT_ACCOUNT_KIND_USER,
        &id); // [手順] - sid に nullptr を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID のバイト列から識別子を作るとき、kind が NONE の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_kind_is_none)
{
    // Arrange
    uint8_t sid[72] = {1U, 1U, 0U, 0U, 0U,
                       0U, 0U, 5U, 18U};    // [状態] - S-1-5-18 のバイト列を、余裕のある配列に用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, 12U, CPLAT_ACCOUNT_KIND_NONE,
        &id); // [手順] - kind に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID のバイト列から識別子を作るとき、id_out が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, internal_from_sid_bytes_returns_invalid_argument_when_id_out_is_null)
{
    // Arrange
    uint8_t sid[72] = {1U, 1U, 0U, 0U, 0U,
                       0U, 0U, 5U, 18U}; // [状態] - S-1-5-18 のバイト列を、余裕のある配列に用意する。

    // Act
    int actual_ret = cplat_internal_account_id_from_sid_bytes(
        sid, 12U, CPLAT_ACCOUNT_KIND_USER,
        nullptr); // [手順] - id_out に nullptr を指定して cplat_internal_account_id_from_sid_bytes() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

#if defined(PLATFORM_LINUX)

// "0" が文字列と識別子の間を往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_zero)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "0", CPLAT_ACCOUNT_KIND_USER); // [手順] - "0" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(4U, id.size); // [確認_正常系] - size が 4 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("0", text); // [確認_正常系] - text が "0" であること。
}

// "1000" が文字列と識別子の間を往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_1000)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "1000", CPLAT_ACCOUNT_KIND_USER); // [手順] - "1000" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(4U, id.size); // [確認_正常系] - size が 4 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("1000", text); // [確認_正常系] - text が "1000" であること。
}

// "4294967295" が文字列と識別子の間を往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_uint32_max)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "4294967295",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "4294967295" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(4U, id.size); // [確認_正常系] - size が 4 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("4294967295", text); // [確認_正常系] - text が "4294967295" であること。
}

// GROUP を指定した識別子が往復で種別を保つことの確認
TEST(accountIdTest, from_string_and_to_string_keep_group_kind)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "1000",
        CPLAT_ACCOUNT_KIND_GROUP); // [手順] - "1000" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_GROUP, id.kind);
    EXPECT_EQ(4U, id.size); // [確認_正常系] - size が 4 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("1000", text); // [確認_正常系] - text が "1000" であること。
}

// 符号 + を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_plus_sign)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "+1", CPLAT_ACCOUNT_KIND_USER); // [手順] - "+1" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 符号 - を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_minus_sign)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "-1", CPLAT_ACCOUNT_KIND_USER); // [手順] - "-1" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 先頭に空白を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_leading_space)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, " 1", CPLAT_ACCOUNT_KIND_USER); // [手順] - " 1" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 末尾に空白を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_trailing_space)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "1 ", CPLAT_ACCOUNT_KIND_USER); // [手順] - "1 " を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 桁以外の文字を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_letter)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "1a", CPLAT_ACCOUNT_KIND_USER); // [手順] - "1a" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 16 進の表記の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_hex_prefix)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "0x10", CPLAT_ACCOUNT_KIND_USER); // [手順] - "0x10" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// SID の文字列表現の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_has_sid_text)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-5-18",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-18" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 4294967296 で OUT_OF_RANGE を返すことの確認
TEST(accountIdTest, from_string_returns_out_of_range_when_text_exceeds_uint32_max)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "4294967296",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "4294967296" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_TRUE(is_filled_id(id));                 // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 桁数の多い数値で OUT_OF_RANGE を返すことの確認
TEST(accountIdTest, from_string_returns_out_of_range_when_text_has_many_digits)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "99999999999999999999",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "99999999999999999999" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_RANGE, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_TRUE(is_filled_id(id));                 // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 必要な大きさより 1 小さい出力先で BUFFER_TOO_SMALL を返すことの確認
TEST(accountIdTest, to_string_returns_buffer_too_small_when_size_is_one_short)
{
    // Arrange
    cplat_account_id id = make_number_id(1000U);   // [状態] - uid 1000 の識別子を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x'}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, 4U,
        &id); // [手順] - 必要な大きさ (5 [byte]) より 1 小さい 4 を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ('\0', text[0]); // [確認_異常系] - 出力先の先頭が空文字列になること。
}

// 必要な大きさちょうどの出力先で成功することの確認
TEST(accountIdTest, to_string_succeeds_when_size_is_exact)
{
    // Arrange
    cplat_account_id id = make_number_id(1000U); // [状態] - uid 1000 の識別子を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, 5U, &id); // [手順] - 必要な大きさ (5 [byte]) を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("1000", text);      // [確認_正常系] - text が "1000" であること。
}

// size が 8 の識別子で INVALID_ARGUMENT を返すことの確認 (Linux)
TEST(accountIdTest, to_string_returns_invalid_argument_when_size_is_eight)
{
    // Arrange
    cplat_account_id id = make_number_id(1000U); // [状態] - uid 1000 の識別子を用意する。
    id.size = 8U;                                // [状態] - size を 8 にする。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - size が 8 の識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

#elif defined(PLATFORM_WINDOWS)

// "S-1-5-18" が文字列と識別子の間を往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_system_sid)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "S-1-5-18",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-18" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(12U, id.size); // [確認_正常系] - size が 12 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("S-1-5-18", text); // [確認_正常系] - text が "S-1-5-18" であること。
}

// "S-1-5-21-1-2-3-1001" が文字列と識別子の間を往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_domain_sid)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "S-1-5-21-1-2-3-1001",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-21-1-2-3-1001" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(28U, id.size); // [確認_正常系] - size が 28 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("S-1-5-21-1-2-3-1001", text); // [確認_正常系] - text が "S-1-5-21-1-2-3-1001" であること。
}

// 識別子権限が 2^32 の SID の文字列が往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_authority_2_pow_32)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "S-1-0x100000000-5",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-0x100000000-5" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(12U, id.size); // [確認_正常系] - size が 12 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("S-1-0x100000000-5", text); // [確認_正常系] - text が "S-1-0x100000000-5" であること。
}

// 識別子権限が 2^40 の SID の文字列が往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_authority_2_pow_40)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "S-1-0x10000000000-5",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-0x10000000000-5" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(12U, id.size); // [確認_正常系] - size が 12 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("S-1-0x10000000000-5", text); // [確認_正常系] - text が "S-1-0x10000000000-5" であること。
}

// 副権限が 15 個の SID の文字列が往復できることの確認
TEST(accountIdTest, from_string_and_to_string_round_trip_fifteen_sub_authorities)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_USER, id.kind);
    EXPECT_EQ(68U, id.size); // [確認_正常系] - size が 68 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    // [確認_正常系] - text が "S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15" であること。
    EXPECT_STREQ("S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15", text);
}

// GROUP を指定した識別子が往復で種別を保つことの確認
TEST(accountIdTest, from_string_and_to_string_keep_group_kind)
{
    // Arrange
    cplat_account_id id = {};                    // [状態] - 出力先を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    int actual_ret_parse = cplat_account_id_from_string(
        &id, "S-1-5-32-544",
        CPLAT_ACCOUNT_KIND_GROUP); // [手順] - "S-1-5-32-544" を指定して cplat_account_id_from_string() を呼び出す。
    int actual_ret_format = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系] - kind が指定した種別であること。
    EXPECT_EQ(CPLAT_ACCOUNT_KIND_GROUP, id.kind);
    EXPECT_EQ(16U, id.size); // [確認_正常系] - size が 16 であること。
    // [確認_正常系] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ("S-1-5-32-544", text); // [確認_正常系] - text が "S-1-5-32-544" であること。
}

// 版が 2 の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_revision_two)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-2-5-18",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-2-5-18" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 副権限が 0 個の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_no_sub_authority)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-5",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 副権限が 16 個の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_sixteen_sub_authorities)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15-16",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15-16" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 別名の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_alias)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "BA", CPLAT_ACCOUNT_KIND_USER); // [手順] - "BA" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 符号を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_negative)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1--5",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1--5" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 末尾に空白を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_trailing_space)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-5-18 ",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-18 " を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 先頭に空白を含む文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_leading_space)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, " S-1-5-18",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - " S-1-5-18" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 小文字の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_lower_case)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "s-1-5-18",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "s-1-5-18" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 末尾が - の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_trailing_hyphen)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-5-18-",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-18-" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 副権限が 2^32 以上の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_sub_authority_overflow)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-5-4294967296",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-5-4294967296" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 10 進の識別子権限が 2^32 以上の文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_authority_overflow)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "S-1-4294967296-5",
        CPLAT_ACCOUNT_KIND_USER); // [手順] - "S-1-4294967296-5" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 10 進の数値だけの文字列で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, from_string_returns_invalid_argument_when_text_is_number)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    int actual_ret = cplat_account_id_from_string(
        &id, "1000", CPLAT_ACCOUNT_KIND_USER); // [手順] - "1000" を指定して cplat_account_id_from_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 必要な大きさより 1 小さい出力先で BUFFER_TOO_SMALL を返すことの確認
TEST(accountIdTest, to_string_returns_buffer_too_small_when_size_is_one_short)
{
    // Arrange
    cplat_account_id id = make_valid_id();         // [状態] - S-1-5-18 の識別子を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {'x'}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, 8U,
        &id); // [手順] - 必要な大きさ (9 [byte]) より 1 小さい 8 を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ('\0', text[0]); // [確認_異常系] - 出力先の先頭が空文字列になること。
}

// 必要な大きさちょうどの出力先で成功することの確認
TEST(accountIdTest, to_string_succeeds_when_size_is_exact)
{
    // Arrange
    cplat_account_id id = make_valid_id();       // [状態] - S-1-5-18 の識別子を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, 9U, &id); // [手順] - 必要な大きさ (9 [byte]) を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ("S-1-5-18", text);  // [確認_正常系] - text が "S-1-5-18" であること。
}

// size が 4 の識別子で INVALID_ARGUMENT を返すことの確認 (Windows)
TEST(accountIdTest, to_string_returns_invalid_argument_when_size_is_four)
{
    // Arrange
    cplat_account_id id = make_number_id(1000U); // [状態] - 4 [byte] の識別子を用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text), &id); // [手順] - size が 4 の識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 副権限の数と size が合わない識別子で INVALID_ARGUMENT を返すことの確認
TEST(accountIdTest, to_string_returns_invalid_argument_when_sub_authority_count_does_not_match_size)
{
    // Arrange
    cplat_account_id id = make_valid_id();       // [状態] - S-1-5-18 の識別子を用意する。
    id.size = 16U;                               // [状態] - size を 16 にする。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 出力先を用意する。

    // Act
    int actual_ret = cplat_account_id_to_string(
        text, sizeof(text),
        &id); // [手順] - 副権限の数と size が合わない識別子を指定して cplat_account_id_to_string() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

struct AuthorityTextParam
{
    const char *name;
    const char *text;
    const char *expected; // 正規の書式。受け付けない場合は nullptr
};

void PrintTo(const AuthorityTextParam &, std::ostream *);
void PrintTo(const AuthorityTextParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", text: \"" << p.text << "\", expected: ";
    if (p.expected != nullptr)
    {
        *os << "\"" << p.expected << "\"";
    }
    else
    {
        *os << "NULL";
    }
}

class accountIdAuthorityTextTest : public testing::TestWithParam<AuthorityTextParam>
{
};

// 16 進の識別子権限を、桁数と大文字小文字によらずに読み取り、正規の書式で出力することの確認
TEST_P(accountIdAuthorityTextTest, from_string_reads_hex_authority)
{
    // Arrange
    cplat_account_id id = make_filled_id();      // [状態] - 出力先を、識別できる値で埋めて用意する。
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0}; // [状態] - 文字列の出力先を用意する。

    // Act
    // [手順] - 文字列を指定して cplat_account_id_from_string() を呼び出す。
    const int actual_ret_parse = cplat_account_id_from_string(&id, GetParam().text, CPLAT_ACCOUNT_KIND_USER);
    // [手順] - 得た識別子を指定して cplat_account_id_to_string() を呼び出す。
    const int actual_ret_format = cplat_account_id_to_string(text, sizeof(text), &id);

    // Assert
    // [確認_正常系 回数=PARAM] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_parse);
    // [確認_正常系 回数=PARAM] - cplat_account_id_to_string() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_format);
    EXPECT_STREQ(GetParam().expected, text); // [確認_正常系 回数=PARAM] - text が、正規の書式の文字列であること。
}

INSTANTIATE_TEST_SUITE_P(
    , accountIdAuthorityTextTest,
    testing::Values(AuthorityTextParam{"twelve_digits", "S-1-0x000100000000-5", "S-1-0x100000000-5"},
                    AuthorityTextParam{"nine_digits", "S-1-0x100000000-5", "S-1-0x100000000-5"},
                    AuthorityTextParam{"eleven_digits", "S-1-0x01000000000-5", "S-1-0x1000000000-5"},
                    AuthorityTextParam{"lower_case", "S-1-0xabcdef123456-5", "S-1-0xABCDEF123456-5"},
                    AuthorityTextParam{"upper_case", "S-1-0xABCDEF123456-5", "S-1-0xABCDEF123456-5"},
                    AuthorityTextParam{"mixed_case", "S-1-0xAbCdEf123456-5", "S-1-0xABCDEF123456-5"},
                    AuthorityTextParam{"upper_case_prefix", "S-1-0X100000000-5", "S-1-0x100000000-5"},
                    AuthorityTextParam{"maximum", "S-1-0xffffffffffff-5", "S-1-0xFFFFFFFFFFFF-5"},
                    AuthorityTextParam{"one_digit", "S-1-0x5-18", "S-1-5-18"},
                    AuthorityTextParam{"zero", "S-1-0x0-0", "S-1-0-0"},
                    AuthorityTextParam{"below_2_pow_32", "S-1-0xFFFFFFFF-5", "S-1-4294967295-5"}),
    [](const testing::TestParamInfo<AuthorityTextParam> &param_info) { return std::string(param_info.param.name); });

class accountIdInvalidAuthorityTextTest : public testing::TestWithParam<AuthorityTextParam>
{
};

// 16 進の識別子権限の書式が不正な文字列で INVALID_ARGUMENT を返すことの確認
TEST_P(accountIdInvalidAuthorityTextTest, from_string_rejects_invalid_hex_authority)
{
    // Arrange
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を、識別できる値で埋めて用意する。

    // Act
    // [手順] - 文字列を指定して cplat_account_id_from_string() を呼び出す。
    const int actual_ret = cplat_account_id_from_string(&id, GetParam().text, CPLAT_ACCOUNT_KIND_USER);

    // Assert
    // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系 回数=PARAM] - 出力先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, accountIdInvalidAuthorityTextTest,
                         testing::Values(AuthorityTextParam{"thirteen_digits", "S-1-0x1000000000000-5", nullptr},
                                         AuthorityTextParam{"thirteen_digits_with_leading_zero",
                                                            "S-1-0x0000100000000-5", nullptr},
                                         AuthorityTextParam{"no_digit", "S-1-0x-5", nullptr},
                                         AuthorityTextParam{"letter_after_f", "S-1-0x1G-5", nullptr},
                                         AuthorityTextParam{"hex_without_prefix", "S-1-ABCDEF123456-5", nullptr},
                                         AuthorityTextParam{"no_sub_authority", "S-1-0x100000000", nullptr}),
                         [](const testing::TestParamInfo<AuthorityTextParam> &param_info)
                         { return std::string(param_info.param.name); });

struct AuthorityBytesParam
{
    const char *name;
    SID_IDENTIFIER_AUTHORITY authority;
    const char *expected;
};

void PrintTo(const AuthorityBytesParam &, std::ostream *);
void PrintTo(const AuthorityBytesParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", authority: {";
    for (size_t i = 0U; i < sizeof(p.authority.Value); i++)
    {
        *os << (i == 0U ? "" : ", ") << static_cast<int>(p.authority.Value[i]);
    }
    *os << "}, expected: \"" << p.expected << "\"";
}

class accountIdOsSidTextTest : public testing::TestWithParam<AuthorityBytesParam>
{
};

// 識別子権限が 2^32 の前後と、16 進に英字を含む SID の文字列表現が、OS の出力と一致することの確認
TEST_P(accountIdOsSidTextTest, to_string_matches_os_text)
{
    // Arrange
    SID_IDENTIFIER_AUTHORITY authority = GetParam().authority;
    PSID sid = nullptr;
    LPWSTR os_text = nullptr;
    char expected[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0};
    const char *reference = "grammar";
    cplat_account_id id = {};
    char text[CPLAT_ACCOUNT_ID_TEXT_SIZE] = {0};
    // [状態] - 副権限が 5 の SID のバイト列を用意する。
    const uint8_t bytes[] = {1U,
                             1U,
                             authority.Value[0],
                             authority.Value[1],
                             authority.Value[2],
                             authority.Value[3],
                             authority.Value[4],
                             authority.Value[5],
                             5U,
                             0U,
                             0U,
                             0U};
    // [状態] - SID のバイト列から識別子を作る。
    // [状態確認] - cplat_internal_account_id_from_sid_bytes() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_account_id_from_sid_bytes(bytes, sizeof(bytes), CPLAT_ACCOUNT_KIND_USER, &id));
    (void)strcpy_s(expected, GetParam().expected); // [状態] - 定めた書式の文字列を期待値とする。
    // [状態] - OS が SID を文字列にできる場合は、OS の出力を期待値とする。
    if (AllocateAndInitializeSid(&authority, 1U, 5U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, &sid) &&
        ConvertSidToStringSidW(sid, &os_text))
    {
        // [状態確認] - OS の出力を UTF-8 に変換できること。
        ASSERT_NE(0, WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, os_text, -1, expected,
                                         static_cast<int>(sizeof(expected)), nullptr, nullptr));
        reference = "os";
    }
    std::cout << "sid_reference: " << reference << std::endl; // [状態] - 比較に使った期待値の種類を結果に記録する。

    // Act
    // [手順] - 識別子を指定して cplat_account_id_to_string() を呼び出す。
    const int actual_ret = cplat_account_id_to_string(text, sizeof(text), &id);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    EXPECT_STREQ(expected, text);    // [確認_正常系 回数=PARAM] - 文字列の全体が、期待値と一致すること。

    // Cleanup
    (void)LocalFree(os_text);
    if (sid != nullptr)
    {
        (void)FreeSid(sid);
    }
}

INSTANTIATE_TEST_SUITE_P(
    , accountIdOsSidTextTest,
    testing::Values(
        AuthorityBytesParam{"below_2_pow_32", {{0U, 0U, 0xFFU, 0xFFU, 0xFFU, 0xFFU}}, "S-1-4294967295-5"},
        AuthorityBytesParam{"exactly_2_pow_32", {{0U, 1U, 0U, 0U, 0U, 0U}}, "S-1-0x100000000-5"},
        AuthorityBytesParam{"exactly_2_pow_40", {{1U, 0U, 0U, 0U, 0U, 0U}}, "S-1-0x10000000000-5"},
        AuthorityBytesParam{"with_letters", {{0xABU, 0xCDU, 0xEFU, 0x12U, 0x34U, 0x56U}}, "S-1-0xABCDEF123456-5"},
        AuthorityBytesParam{"maximum", {{0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU, 0xFFU}}, "S-1-0xFFFFFFFFFFFF-5"}),
    [](const testing::TestParamInfo<AuthorityBytesParam> &param_info) { return std::string(param_info.param.name); });

#endif /* PLATFORM_ */
