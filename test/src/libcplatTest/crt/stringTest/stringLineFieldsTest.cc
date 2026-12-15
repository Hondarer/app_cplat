#include <testfw.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/string.h>

#include <stdint.h>
#include <string.h>

#include <array>
#include <string>

namespace
{
// 利用側が定める「項目の個数の誤り」のエラー。cplat の結果コードと重ならない値にする。
const int kSampleErrFieldCount = -1000;

// 定義名の個数の上限。
const size_t kSampleDefineMax = 8U;

// 番号、名前、値の後に、1 個以上の定義名が続く定義行。
struct sample_entry
{
    uint32_t number;
    char name[32];
    uint32_t value;
    char defines[8][32];
    size_t define_count;
};

// 必須の項目を 1 個取り出す。項目がなければ、利用側のエラーを返す。
int next_required_field(char **cursor, char **field_out)
{
    int rc = cplat_line_next_field(cursor, field_out);
    if (rc == CPLAT_ERR_EOF)
    {
        rc = kSampleErrFieldCount;
    }
    return rc;
}

// 末尾に任意の個数の項目が続く定義行を読む。すべて成功した場合だけ entry_out へ反映する。
int parse_entry_line(char *line, sample_entry *entry_out)
{
    char *cursor = line;
    char *field = nullptr;
    sample_entry entry = {};

    int rc = next_required_field(&cursor, &field);
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint32(&entry.number, field, 10);
    }
    if (rc == CPLAT_OK)
    {
        rc = next_required_field(&cursor, &field);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_strcpy(entry.name, sizeof entry.name, field);
    }
    if (rc == CPLAT_OK)
    {
        rc = next_required_field(&cursor, &field);
    }
    if (rc == CPLAT_OK)
    {
        rc = cplat_parse_uint32(&entry.value, field, 10);
    }

    // 残りの項目を、なくなるまで取り出す。
    if (rc == CPLAT_OK)
    {
        while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
        {
            if (entry.define_count >= kSampleDefineMax)
            {
                rc = kSampleErrFieldCount;
                break;
            }
            rc = cplat_strcpy(entry.defines[entry.define_count], sizeof entry.defines[0], field);
            if (rc != CPLAT_OK)
            {
                break;
            }
            entry.define_count++;
        }
        if (rc == CPLAT_ERR_EOF)
        {
            rc = CPLAT_OK;
        }
    }
    if (rc == CPLAT_OK && entry.define_count == 0U)
    {
        rc = kSampleErrFieldCount;
    }
    if (rc == CPLAT_OK)
    {
        *entry_out = entry;
    }
    return rc;
}

// 出力を変更していないことを確かめるための、既知の内容の sample_entry を返す。
sample_entry make_marked_entry()
{
    sample_entry entry = {};

    entry.number = 9999U;
    entry.value = 8888U;
    entry.define_count = 7U;
    memcpy(entry.name, "marked", sizeof("marked"));
    return entry;
}
} // namespace

class stringLineFieldsTest : public Test
{
};

// 空白で区切られた 3 項目が分割されることの確認
TEST_F(stringLineFieldsTest, split_fields_splits_three_fields)
{
    // Arrange
    char line[] = "one two three"; // [状態] - 半角空白で区切った 3 項目の行を用意する。
    char *fields[3] = {};
    size_t field_count = 99U;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 3U,
                                &field_count); // [手順] - 容量 3 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);  // [確認_正常系] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(3U, field_count);       // [確認_正常系] - field_count が 3 であること。
    EXPECT_STREQ("one", fields[0]);   // [確認_正常系] - fields[0] が "one" であること。
    EXPECT_STREQ("two", fields[1]);   // [確認_正常系] - fields[1] が "two" であること。
    EXPECT_STREQ("three", fields[2]); // [確認_正常系] - fields[2] が "three" であること。
    EXPECT_EQ(line,
              fields[0]); // [確認_正常系] - fields[0] が line と一致すること。(項目を複製せず、行の中を指すことの確認)
}

// 5 種類の空白が区切りになり、連続する空白と行頭、行末の空白が無視されることの確認
TEST_F(stringLineFieldsTest, split_fields_treats_five_space_characters_as_separators)
{
    // Arrange
    char line[] = "  one \t two\v\fthree\r"; // [状態] - 半角空白、タブ、垂直タブ、改ページ、復帰を含む行を用意する。
    const char expected[] = "  one\0\t two\0\fthree\0";
    char *fields[3] = {};
    size_t field_count = 99U;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 3U,
                                &field_count); // [手順] - 容量 3 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);  // [確認_正常系] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(3U, field_count);       // [確認_正常系] - field_count が 3 であること。
    EXPECT_STREQ("one", fields[0]);   // [確認_正常系] - fields[0] が "one" であること。
    EXPECT_STREQ("two", fields[1]);   // [確認_正常系] - fields[1] が "two" であること。
    EXPECT_STREQ("three", fields[2]); // [確認_正常系] - fields[2] が "three" であること。
    // [確認_正常系] - memcmp() の戻り値が 0 であること。(各項目の直後の空白 1 文字だけを NUL に書き換えたことの確認)
    EXPECT_EQ(0, memcmp(expected, line, sizeof(line)));
}

// 項目が容量より少ない場合に、残りの要素を変更しないことの確認
TEST_F(stringLineFieldsTest, split_fields_keeps_unused_elements)
{
    // Arrange
    char line[] = "one two"; // [状態] - 2 項目の行を用意する。
    char marker[] = "marker";
    char *fields[3] = {marker, marker, marker}; // [状態] - fields の全要素に marker を設定しておく。
    size_t field_count = 99U;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 3U,
                                &field_count); // [手順] - 容量 3 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(2U, field_count);      // [確認_正常系] - field_count が 2 であること。
    EXPECT_STREQ("one", fields[0]);  // [確認_正常系] - fields[0] が "one" であること。
    EXPECT_STREQ("two", fields[1]);  // [確認_正常系] - fields[1] が "two" であること。
    EXPECT_EQ(marker,
              fields[2]); // [確認_正常系] - fields[2] が marker と一致すること。(残りの要素を変更しないことの確認)
}

// 項目のない行で個数 0 を返し、行を書き換えないことの確認
TEST_F(stringLineFieldsTest, split_fields_returns_zero_fields_for_blank_lines)
{
    // Arrange
    char empty_line[] = "";     // [状態] - 空の行を用意する。
    char blank_line[] = " \t "; // [状態] - 空白だけの行を用意する。
    char *fields[3] = {};
    size_t empty_count = 99U;
    size_t blank_count = 99U;

    // Pre-Assert

    // Act
    // [手順] - 空の行と容量 3 を指定して cplat_line_split_fields() を呼び出す。
    int empty_ret = cplat_line_split_fields(empty_line, fields, 3U, &empty_count);
    // [手順] - 空白だけの行と容量 3 を指定して cplat_line_split_fields() を呼び出す。
    int blank_ret = cplat_line_split_fields(blank_line, fields, 3U, &blank_count);

    // Assert
    EXPECT_EQ(CPLAT_OK,
              empty_ret); // [確認_正常系] - 空の行に対する cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0U, empty_count); // [確認_正常系] - empty_count が 0 であること。
    // [確認_正常系] - 空白だけの行に対する cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, blank_ret);
    EXPECT_EQ(0U, blank_count);       // [確認_正常系] - blank_count が 0 であること。
    EXPECT_STREQ("", empty_line);     // [確認_正常系] - empty_line が "" であること。
    EXPECT_STREQ(" \t ", blank_line); // [確認_正常系] - blank_line が " \t " であること。(行を書き換えないことの確認)
}

// 項目が容量を超える場合に失敗し、行、fields、個数を変更しないことの確認
TEST_F(stringLineFieldsTest, split_fields_rejects_too_many_fields)
{
    // Arrange
    char line[] = "a b c d"; // [状態] - 4 項目の行を用意する。
    char marker[] = "marker";
    char *fields[3] = {marker, marker, marker}; // [状態] - fields の全要素に marker を設定しておく。
    size_t field_count = 99U;                   // [状態] - 個数の格納先を 99 で初期化する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 3U,
                                &field_count); // [手順] - 容量 3 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_line_split_fields() の戻り値が CPLAT_ERR_TOO_MANY_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_ERR_TOO_MANY_ARGUMENTS, actual_ret);
    EXPECT_STREQ("a b c d", line); // [確認_異常系] - line が "a b c d" であること。(行を書き換えないことの確認)
    EXPECT_EQ(marker, fields[0]);  // [確認_異常系] - fields[0] が marker と一致すること。
    EXPECT_EQ(marker, fields[1]);  // [確認_異常系] - fields[1] が marker と一致すること。
    EXPECT_EQ(marker, fields[2]);  // [確認_異常系] - fields[2] が marker と一致すること。
    EXPECT_EQ(99U, field_count);   // [確認_異常系] - field_count が 99 であること。
}

// LF を含む行を拒否し、行、fields、個数を変更しないことの確認
TEST_F(stringLineFieldsTest, split_fields_rejects_multiple_lines)
{
    // Arrange
    char line[] = "one\ntwo";      // [状態] - LF を含み、項目が容量以下の文字列を用意する。
    char over_line[] = "a b c\nd"; // [状態] - LF を含み、項目も容量を超える文字列を用意する。
    char marker[] = "marker";
    char *fields[3] = {marker, marker, marker}; // [状態] - fields の全要素に marker を設定しておく。
    size_t field_count = 99U;                   // [状態] - 個数の格納先を 99 で初期化する。

    // Pre-Assert

    // Act
    // [手順] - "one\ntwo" と容量 3 を指定して cplat_line_split_fields() を呼び出す。
    int actual_ret = cplat_line_split_fields(line, fields, 3U, &field_count);
    // [手順] - "a b c\nd" と容量 3 を指定して cplat_line_split_fields() を呼び出す。
    int over_ret = cplat_line_split_fields(over_line, fields, 3U, &field_count);

    // Assert
    // [確認_異常系] - "one\ntwo" に対する cplat_line_split_fields() の戻り値が CPLAT_ERR_MULTIPLE_LINES であること。
    EXPECT_EQ(CPLAT_ERR_MULTIPLE_LINES, actual_ret);
    // [確認_異常系] - "a b c\nd" に対する cplat_line_split_fields() の戻り値が CPLAT_ERR_MULTIPLE_LINES であること。(LF の判定が項目の超過の判定より先であることの確認)
    EXPECT_EQ(CPLAT_ERR_MULTIPLE_LINES, over_ret);
    EXPECT_STREQ("one\ntwo", line);      // [確認_異常系] - line が "one\ntwo" であること。
    EXPECT_STREQ("a b c\nd", over_line); // [確認_異常系] - over_line が "a b c\nd" であること。
    EXPECT_EQ(marker, fields[0]);        // [確認_異常系] - fields[0] が marker と一致すること。
    EXPECT_EQ(marker, fields[1]);        // [確認_異常系] - fields[1] が marker と一致すること。
    EXPECT_EQ(marker, fields[2]);        // [確認_異常系] - fields[2] が marker と一致すること。
    EXPECT_EQ(99U, field_count);         // [確認_異常系] - field_count が 99 であること。
}

// NULL の引数と容量 0 を拒否することの確認
TEST_F(stringLineFieldsTest, split_fields_rejects_invalid_arguments)
{
    // Arrange
    char line[] = "one two"; // [状態] - 2 項目の行を用意する。
    char *fields[3] = {};
    size_t field_count = 99U; // [状態] - 個数の格納先を 99 で初期化する。

    // Pre-Assert

    // Act
    // [手順] - line に nullptr を指定して cplat_line_split_fields() を呼び出す。
    int null_line_ret = cplat_line_split_fields(nullptr, fields, 3U, &field_count);
    // [手順] - fields に nullptr を指定して cplat_line_split_fields() を呼び出す。
    int null_fields_ret = cplat_line_split_fields(line, nullptr, 3U, &field_count);
    // [手順] - 容量に 0 を指定して cplat_line_split_fields() を呼び出す。
    int zero_capacity_ret = cplat_line_split_fields(line, fields, 0U, &field_count);
    // [手順] - field_count_out に nullptr を指定して cplat_line_split_fields() を呼び出す。
    int null_count_ret = cplat_line_split_fields(line, fields, 3U, nullptr);

    // Assert
    // [確認_異常系] - line が nullptr の cplat_line_split_fields() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_line_ret);
    // [確認_異常系] - fields が nullptr の cplat_line_split_fields() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_fields_ret);
    // [確認_異常系] - 容量が 0 の cplat_line_split_fields() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, zero_capacity_ret);
    // [確認_異常系] - field_count_out が nullptr の cplat_line_split_fields() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_count_ret);
    EXPECT_STREQ("one two", line); // [確認_異常系] - line が "one two" であること。(行を書き換えないことの確認)
    EXPECT_EQ(nullptr, fields[0]); // [確認_異常系] - fields[0] が nullptr であること。
    EXPECT_EQ(99U, field_count);   // [確認_異常系] - field_count が 99 であること。
}

// 全角空白を区切りとして扱わないことの確認
TEST_F(stringLineFieldsTest, split_fields_does_not_split_at_ideographic_space)
{
    // Arrange
    // [状態] - 「名前」、全角空白 (U+3000)、「値」、半角空白、"x" を順に並べた UTF-8 の行を用意する。
    char line[] = "\xE5\x90\x8D\xE5\x89\x8D\xE3\x80\x80\xE5\x80\xA4 x";
    char *fields[3] = {};
    size_t field_count = 99U;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 3U,
                                &field_count); // [手順] - 容量 3 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(2U, field_count);      // [確認_正常系] - field_count が 2 であること。
    // [確認_正常系] - fields[0] が「名前」、全角空白、「値」を並べた UTF-8 の文字列であること。(全角空白が項目の一部であることの確認)
    EXPECT_STREQ("\xE5\x90\x8D\xE5\x89\x8D\xE3\x80\x80\xE5\x80\xA4", fields[0]);
    EXPECT_STREQ("x", fields[1]); // [確認_正常系] - fields[1] が "x" であること。
}

// 0x80 以上のバイトを空白として扱わないことの確認
TEST_F(stringLineFieldsTest, split_fields_does_not_split_at_high_bytes)
{
    // Arrange
    char line[] = "a\x85"
                  "b\xA0"
                  "c d"; // [状態] - 0x85 と 0xA0 のバイトを項目の途中に含む行を用意する。
    char *fields[3] = {};
    size_t field_count = 99U;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 3U,
                                &field_count); // [手順] - 容量 3 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(2U, field_count);      // [確認_正常系] - field_count が 2 であること。
    // [確認_正常系] - fields[0] が "a\x85" "b\xA0" "c" であること。(0x85 と 0xA0 の位置で分割しないことの確認)
    EXPECT_STREQ("a\x85"
                 "b\xA0"
                 "c",
                 fields[0]);
    EXPECT_STREQ("d", fields[1]); // [確認_正常系] - fields[1] が "d" であること。
}

// 空白のない行が 1 項目になることの確認
TEST_F(stringLineFieldsTest, split_fields_returns_single_field_without_spaces)
{
    // Arrange
    char line[] = "abcdef"; // [状態] - 空白のない行を用意する。
    char *fields[2] = {};
    size_t field_count = 99U;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_line_split_fields(line, fields, 2U,
                                &field_count); // [手順] - 容量 2 を指定して cplat_line_split_fields() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - field_count が 1 であること。(項目の不足は判定せず、利用側が個数を比べることの確認)
    ASSERT_EQ(1U, field_count);
    EXPECT_STREQ("abcdef", fields[0]); // [確認_正常系] - fields[0] が "abcdef" であること。
}

// 項目を 2 個取り出した後の現在位置が残りの文字列を指すことの確認
TEST_F(stringLineFieldsTest, next_field_leaves_rest_of_line)
{
    // Arrange
    char line[] = "insert 12   a == b"; // [状態] - コマンド名、行番号、残りの式を並べた行を用意する。
    char *cursor = line;
    char *command = nullptr;
    char *number_token = nullptr;

    // Pre-Assert

    // Act
    int command_ret =
        cplat_line_next_field(&cursor, &command); // [手順] - 1 回目の cplat_line_next_field() を呼び出す。
    int number_ret =
        cplat_line_next_field(&cursor, &number_token); // [手順] - 2 回目の cplat_line_next_field() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK,
              command_ret); // [確認_正常系] - 1 回目の cplat_line_next_field() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              number_ret); // [確認_正常系] - 2 回目の cplat_line_next_field() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("insert", command);  // [確認_正常系] - command が "insert" であること。
    EXPECT_STREQ("12", number_token); // [確認_正常系] - number_token が "12" であること。
    // [確認_正常系] - cursor が "a == b" であること。(続く空白を読み飛ばし、残りの文字列の先頭を指すことの確認)
    EXPECT_STREQ("a == b", cursor);
}

// 行末に達した後は、続けて呼び出しても CPLAT_ERR_EOF を返すことの確認
TEST_F(stringLineFieldsTest, next_field_returns_eof_repeatedly_at_end_of_line)
{
    // Arrange
    char line[] = "one"; // [状態] - 1 項目の行を用意する。
    char marker[] = "marker";
    char *cursor = line;
    char *first = marker;
    char *second = marker;
    char *third = marker; // [状態] - 項目の格納先に marker を設定しておく。

    // Pre-Assert

    // Act
    int first_ret = cplat_line_next_field(&cursor, &first); // [手順] - 1 回目の cplat_line_next_field() を呼び出す。
    const char *cursor_after_first = cursor;
    int second_ret = cplat_line_next_field(&cursor, &second); // [手順] - 2 回目の cplat_line_next_field() を呼び出す。
    int third_ret = cplat_line_next_field(&cursor, &third);   // [手順] - 3 回目の cplat_line_next_field() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_ret); // [確認_正常系] - 1 回目の cplat_line_next_field() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("one", first);     // [確認_正常系] - first が "one" であること。
    // [確認_正常系] - cursor_after_first が "" であること。(現在位置が行の終端の NUL を指すことの確認)
    EXPECT_STREQ("", cursor_after_first);
    // [確認_正常系] - 2 回目の cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, second_ret);
    EXPECT_EQ(nullptr, second); // [確認_正常系] - second が nullptr であること。
    // [確認_正常系] - 3 回目の cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, third_ret);
    EXPECT_EQ(nullptr, third); // [確認_正常系] - third が nullptr であること。
}

// 項目のない行で CPLAT_ERR_EOF を返し、行を書き換えないことの確認
TEST_F(stringLineFieldsTest, next_field_returns_eof_for_blank_lines)
{
    // Arrange
    char empty_line[] = "";     // [状態] - 空の行を用意する。
    char blank_line[] = "  \t"; // [状態] - 空白だけの行を用意する。
    char marker[] = "marker";
    char *empty_cursor = empty_line;
    char *blank_cursor = blank_line;
    char *empty_field = marker;
    char *blank_field = marker; // [状態] - 項目の格納先に marker を設定しておく。

    // Pre-Assert

    // Act
    // [手順] - 空の行を指定して cplat_line_next_field() を呼び出す。
    int empty_ret = cplat_line_next_field(&empty_cursor, &empty_field);
    // [手順] - 空白だけの行を指定して cplat_line_next_field() を呼び出す。
    int blank_ret = cplat_line_next_field(&blank_cursor, &blank_field);

    // Assert
    // [確認_正常系] - 空の行に対する cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, empty_ret);
    EXPECT_EQ(nullptr, empty_field);     // [確認_正常系] - empty_field が nullptr であること。
    EXPECT_EQ(empty_line, empty_cursor); // [確認_正常系] - empty_cursor が empty_line と一致すること。
    // [確認_正常系] - 空白だけの行に対する cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, blank_ret);
    EXPECT_EQ(nullptr, blank_field); // [確認_正常系] - blank_field が nullptr であること。
    // [確認_正常系] - blank_cursor が blank_line + 3 と一致すること。(現在位置を行の終端の NUL へ進めることの確認)
    EXPECT_EQ(blank_line + 3, blank_cursor);
    EXPECT_STREQ("  \t", blank_line); // [確認_正常系] - blank_line が "  \t" であること。(行を書き換えないことの確認)
}

// LF を含む残りを拒否し、行、現在位置、項目の格納先を変更しないことの確認
TEST_F(stringLineFieldsTest, next_field_rejects_multiple_lines)
{
    // Arrange
    char line[] = "one two\nthree"; // [状態] - 項目があり、LF を含む文字列を用意する。
    char blank_line[] = " \n";      // [状態] - 項目がなく、LF を含む文字列を用意する。
    char marker[] = "marker";
    char *cursor = line;
    char *blank_cursor = blank_line;
    char *field = marker;
    char *blank_field = marker; // [状態] - 項目の格納先に marker を設定しておく。

    // Pre-Assert

    // Act
    // [手順] - "one two\nthree" を指定して cplat_line_next_field() を呼び出す。
    int actual_ret = cplat_line_next_field(&cursor, &field);
    // [手順] - " \n" を指定して cplat_line_next_field() を呼び出す。
    int blank_ret = cplat_line_next_field(&blank_cursor, &blank_field);

    // Assert
    // [確認_異常系] - "one two\nthree" に対する cplat_line_next_field() の戻り値が CPLAT_ERR_MULTIPLE_LINES であること。
    EXPECT_EQ(CPLAT_ERR_MULTIPLE_LINES, actual_ret);
    EXPECT_STREQ("one two\nthree", line); // [確認_異常系] - line が "one two\nthree" であること。
    EXPECT_EQ(line, cursor);              // [確認_異常系] - cursor が line と一致すること。
    EXPECT_EQ(marker, field);             // [確認_異常系] - field が marker と一致すること。
    // [確認_異常系] - " \n" に対する cplat_line_next_field() の戻り値が CPLAT_ERR_MULTIPLE_LINES であること。(LF の判定が項目の有無の判定より先であることの確認)
    EXPECT_EQ(CPLAT_ERR_MULTIPLE_LINES, blank_ret);
    EXPECT_STREQ(" \n", blank_line);     // [確認_異常系] - blank_line が " \n" であること。
    EXPECT_EQ(blank_line, blank_cursor); // [確認_異常系] - blank_cursor が blank_line と一致すること。
    EXPECT_EQ(marker, blank_field);      // [確認_異常系] - blank_field が marker と一致すること。
}

// NULL の引数を拒否することの確認
TEST_F(stringLineFieldsTest, next_field_rejects_invalid_arguments)
{
    // Arrange
    char line[] = "one two"; // [状態] - 2 項目の行を用意する。
    char marker[] = "marker";
    char *cursor = line;
    char *null_cursor = nullptr;
    char *field = marker; // [状態] - 項目の格納先に marker を設定しておく。

    // Pre-Assert

    // Act
    // [手順] - cursor に nullptr を指定して cplat_line_next_field() を呼び出す。
    int null_cursor_ret = cplat_line_next_field(nullptr, &field);
    // [手順] - 現在位置が nullptr の cursor を指定して cplat_line_next_field() を呼び出す。
    int null_position_ret = cplat_line_next_field(&null_cursor, &field);
    // [手順] - field_out に nullptr を指定して cplat_line_next_field() を呼び出す。
    int null_field_ret = cplat_line_next_field(&cursor, nullptr);

    // Assert
    // [確認_異常系] - cursor が nullptr の cplat_line_next_field() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_cursor_ret);
    // [確認_異常系] - 現在位置が nullptr の cplat_line_next_field() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_position_ret);
    // [確認_異常系] - field_out が nullptr の cplat_line_next_field() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_field_ret);
    EXPECT_STREQ("one two", line); // [確認_異常系] - line が "one two" であること。(行を書き換えないことの確認)
    EXPECT_EQ(line, cursor);       // [確認_異常系] - cursor が line と一致すること。
    EXPECT_EQ(marker, field);      // [確認_異常系] - field が marker と一致すること。
}

// 項目がなくなるまで取り出すループが、全項目の後に CPLAT_ERR_EOF で抜けることの確認
TEST_F(stringLineFieldsTest, next_field_loop_reads_all_fields_until_eof)
{
    // Arrange
    char five_line[] = "2 entry_no_2 200 define_2-1 define2-2"; // [状態] - 5 項目の行を用意する。
    char four_line[] = "1 entry_no_1 100 define_1";             // [状態] - 4 項目の行を用意する。
    char three_line[] = "a b c";                                // [状態] - 3 項目の行を用意する。
    char *cursor = nullptr;
    char *field = nullptr;
    std::array<std::string, 8> five_fields;
    std::array<std::string, 8> four_fields;
    size_t five_count = 0U;
    size_t four_count = 0U;
    size_t three_count = 0U;
    int rc;

    // Pre-Assert

    // Act
    cursor = five_line;
    // [手順] - 5 項目の行に対し、戻り値が CPLAT_OK の間、cplat_line_next_field() を繰り返し呼び出す。
    while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
    {
        five_fields[five_count] = field;
        five_count++;
    }
    int five_ret = rc;
    cursor = four_line;
    // [手順] - 4 項目の行に対し、戻り値が CPLAT_OK の間、cplat_line_next_field() を繰り返し呼び出す。
    while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
    {
        four_fields[four_count] = field;
        four_count++;
    }
    int four_ret = rc;
    cursor = three_line;
    // [手順] - 3 項目の行に対し、戻り値が CPLAT_OK の間、cplat_line_next_field() を繰り返し呼び出す。
    while ((rc = cplat_line_next_field(&cursor, &field)) == CPLAT_OK)
    {
        three_count++;
    }
    int three_ret = rc;

    // Assert
    ASSERT_EQ(5U,
              five_count); // [確認_正常系] - five_count が 5 であること。(6 回目の呼び出しでループを抜けたことの確認)
    // [確認_正常系] - 5 項目の行のループを抜けた後の cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, five_ret);
    EXPECT_EQ("2", five_fields[0]);          // [確認_正常系] - five_fields[0] が "2" であること。
    EXPECT_EQ("entry_no_2", five_fields[1]); // [確認_正常系] - five_fields[1] が "entry_no_2" であること。
    EXPECT_EQ("200", five_fields[2]);        // [確認_正常系] - five_fields[2] が "200" であること。
    EXPECT_EQ("define_2-1", five_fields[3]); // [確認_正常系] - five_fields[3] が "define_2-1" であること。
    EXPECT_EQ("define2-2", five_fields[4]);  // [確認_正常系] - five_fields[4] が "define2-2" であること。
    ASSERT_EQ(4U,
              four_count); // [確認_正常系] - four_count が 4 であること。(5 回目の呼び出しでループを抜けたことの確認)
    // [確認_正常系] - 4 項目の行のループを抜けた後の cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, four_ret);
    EXPECT_EQ("1", four_fields[0]);          // [確認_正常系] - four_fields[0] が "1" であること。
    EXPECT_EQ("entry_no_1", four_fields[1]); // [確認_正常系] - four_fields[1] が "entry_no_1" であること。
    EXPECT_EQ("100", four_fields[2]);        // [確認_正常系] - four_fields[2] が "100" であること。
    EXPECT_EQ("define_1", four_fields[3]);   // [確認_正常系] - four_fields[3] が "define_1" であること。
    EXPECT_EQ(3U, three_count); // [確認_正常系] - three_count が 3 であること。(ループの本体を 3 回実行したことの確認)
    // [確認_正常系] - 3 項目の行のループを抜けた後の cplat_line_next_field() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, three_ret);
}

// 末尾に任意の個数の項目が続く定義行を、項目分割と変換で読めることの確認
TEST_F(stringLineFieldsTest, entry_line_with_trailing_fields_is_parsed)
{
    // Arrange
    char one_define_line[] = "1 entry_no_1 100 define_1";              // [状態] - 定義名が 1 個の行を用意する。
    char two_defines_line[] = "2 entry_no_2 200 define_2-1 define2-2"; // [状態] - 定義名が 2 個の行を用意する。
    sample_entry one_define = {};
    sample_entry two_defines = {};

    // Pre-Assert

    // Act
    // [手順] - 定義名が 1 個の行を指定して parse_entry_line() を呼び出す。
    int one_define_ret = parse_entry_line(one_define_line, &one_define);
    // [手順] - 定義名が 2 個の行を指定して parse_entry_line() を呼び出す。
    int two_defines_ret = parse_entry_line(two_defines_line, &two_defines);

    // Assert
    // [確認_正常系] - 定義名が 1 個の行に対する parse_entry_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, one_define_ret);
    EXPECT_EQ(1U, one_define.number);                // [確認_正常系] - one_define.number が 1 であること。
    EXPECT_STREQ("entry_no_1", one_define.name);     // [確認_正常系] - one_define.name が "entry_no_1" であること。
    EXPECT_EQ(100U, one_define.value);               // [確認_正常系] - one_define.value が 100 であること。
    ASSERT_EQ(1U, one_define.define_count);          // [確認_正常系] - one_define.define_count が 1 であること。
    EXPECT_STREQ("define_1", one_define.defines[0]); // [確認_正常系] - one_define.defines[0] が "define_1" であること。
    // [確認_正常系] - 定義名が 2 個の行に対する parse_entry_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, two_defines_ret);
    EXPECT_EQ(2U, two_defines.number);            // [確認_正常系] - two_defines.number が 2 であること。
    EXPECT_STREQ("entry_no_2", two_defines.name); // [確認_正常系] - two_defines.name が "entry_no_2" であること。
    EXPECT_EQ(200U, two_defines.value);           // [確認_正常系] - two_defines.value が 200 であること。
    ASSERT_EQ(2U, two_defines.define_count);      // [確認_正常系] - two_defines.define_count が 2 であること。
    // [確認_正常系] - two_defines.defines[0] が "define_2-1" であること。
    EXPECT_STREQ("define_2-1", two_defines.defines[0]);
    // [確認_正常系] - two_defines.defines[1] が "define2-2" であること。
    EXPECT_STREQ("define2-2", two_defines.defines[1]);
}

// 誤りのある定義行で失敗し、出力を変更しないことの確認
TEST_F(stringLineFieldsTest, entry_line_with_error_keeps_output)
{
    // Arrange
    struct error_case
    {
        const char *line;
        int expected;
        int pad = 0; // 明示的アラインメントのためのパディング。
    };
    const std::array<error_case, 5> cases = {{
        {"3 entry_no_3 300", kSampleErrFieldCount},
        {"4 entry_no_4 40x define_4", CPLAT_ERR_INVALID_INTEGER},
        {"5 entry_no_5 500 d1 d2 d3 d4 d5 d6 d7 d8 d9", kSampleErrFieldCount},
        {"6 entry_name_of_32_characters_xxxx 600 define_6", CPLAT_ERR_BUFFER_TOO_SMALL},
        {"5 entry_no_5", kSampleErrFieldCount},
    }}; // [状態] - 定義名がない行、値が数値でない行、定義名が 9 個の行、名前が 32 文字の行、必須の項目が足りない行を用意する。
    const sample_entry marked = make_marked_entry();
    std::array<sample_entry, 5> entries;
    std::array<int, 5> actual_ret = {};
    std::array<int, 5> entry_diff = {};

    entries.fill(marked); // [状態] - 出力先を既知の内容で初期化する。

    // Pre-Assert

    // Act
    for (size_t i = 0; i < cases.size(); i++)
    {
        char line[128];

        cplat_strcpy(line, sizeof(line), cases[i].line);
        actual_ret[i] = parse_entry_line(line, &entries[i]); // [手順] - 各行を指定して parse_entry_line() を呼び出す。
        entry_diff[i] = memcmp(&marked, &entries[i], sizeof(marked));
    }

    // Assert
    for (size_t i = 0; i < cases.size(); i++)
    {
        SCOPED_TRACE(cases[i].line);
        // [確認_異常系 回数=5] - parse_entry_line() の戻り値が各行の期待値と一致すること。(項目の不足では CPLAT_ERR_EOF ではなく、利用側のエラーを返すことの確認)
        EXPECT_EQ(cases[i].expected, actual_ret[i]);
        // [確認_異常系 回数=5] - entry_diff[i] が 0 であること。(出力を変更しないことの確認)
        EXPECT_EQ(0, entry_diff[i]);
    }
}
