#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/string.h>

#include <stdint.h>
#include <string.h>

#include <array>
#include <string>
#include <vector>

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

// コメントのある定義ファイルを、終わりまで、または誤りのある行まで読む。
// 読み込んだ定義を entries_out へ追加し、読んだ行の数を lines_read_out へ格納する。
int read_entry_file(FILE *stream, std::vector<sample_entry> *entries_out, size_t *lines_read_out)
{
    cplat_line_buffer line;
    int rc;

    cplat_line_buffer_init(&line);
    while ((rc = cplat_line_buffer_read(&line, stream, 0U, nullptr)) == CPLAT_OK)
    {
        sample_entry entry = {};

        rc = cplat_line_strip_comment(line.data);
        if (rc != CPLAT_OK)
        {
            break;
        }
        if (cplat_line_is_blank(line.data) != 0)
        {
            continue; // 空行、行コメント、空白とコメントだけの行
        }
        rc = parse_entry_line(line.data, &entry);
        if (rc != CPLAT_OK)
        {
            break;
        }
        entries_out->push_back(entry);
    }
    *lines_read_out = line.lines_read;
    cplat_line_buffer_dispose(&line);
    return rc;
}
} // namespace

class stringLineFieldsTest : public Test
{
};

class stringLineCommentTest : public Test
{
};

class stringLineCommentFileTest : public Test
{
  protected:
    char path[4096] = {};
    FILE *stream = nullptr;

    // [サブ手順 名前=stringLineCommentFileTest.SetUp]
    void SetUp() override
    {
        // [状態] - バイナリ モードで読み書きできる一時ファイルを作成する。
        stream = cplat_fopen_temp("lin", "w+b", path, sizeof(path), nullptr);
        ASSERT_NE(nullptr, stream); // [状態確認] - 一時ファイルを開けたこと。
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringLineCommentFileTest.Prepare]
    void Prepare(const std::string &input)
    {
        // [状態] - 定義ファイルの内容を書き込む。
        // [状態確認] - 内容の全バイトを書き込めたこと。
        ASSERT_EQ(input.size(), fwrite(input.data(), 1U, input.size(), stream));
        rewind(stream); // [状態] - 読み取り位置を先頭へ戻す。
    }
    // [サブ手順終了]

    void TearDown() override
    {
        if (stream != nullptr)
        {
            cplat_fclose(stream, nullptr);
            cplat_remove(path, nullptr);
        }
    }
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

// 行コメントが取り除かれ、行頭の空白だけが残ることの確認
TEST_F(stringLineCommentTest, strip_comment_removes_line_comment)
{
    // Arrange
    char head_line[] = "# comment";         // [状態] - 行頭の # で始まる行を用意する。
    char indented_line[] = "  \t# comment"; // [状態] - 半角空白 2 個とタブの後の # で始まる行を用意する。

    // Pre-Assert

    // Act
    // [手順] - "# comment" を指定して cplat_line_strip_comment() を呼び出す。
    int head_ret = cplat_line_strip_comment(head_line);
    // [手順] - "  \t# comment" を指定して cplat_line_strip_comment() を呼び出す。
    int indented_ret = cplat_line_strip_comment(indented_line);

    // Assert
    // [確認_正常系] - "# comment" に対する cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, head_ret);
    EXPECT_STREQ("", head_line); // [確認_正常系] - head_line が長さ 0 の行であること。
    // [確認_正常系] - "  \t# comment" に対する cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, indented_ret);
    // [確認_正常系] - indented_line が "  \t" であること。(空白とタブだけの行になることの確認)
    EXPECT_STREQ("  \t", indented_line);
}

// 行末コメントが取り除かれ、# の前の空白が残り、2 回目の呼び出しで結果が変わらないことの確認
TEST_F(stringLineCommentTest, strip_comment_removes_trailing_comment_and_is_idempotent)
{
    // Arrange
    char line[] = "1 entry_no_1 100 # note"; // [状態] - 項目の後ろに行末コメントのある行を用意する。

    // Pre-Assert

    // Act
    // [手順] - "1 entry_no_1 100 # note" を指定して cplat_line_strip_comment() を呼び出す。
    int first_ret = cplat_line_strip_comment(line);
    std::string first_line = line;
    // [手順] - 同じ行を指定して、もう一度 cplat_line_strip_comment() を呼び出す。
    int second_ret = cplat_line_strip_comment(line);

    // Assert
    // [確認_正常系] - 1 回目の cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, first_ret);
    // [確認_正常系] - 1 回目の後の行が "1 entry_no_1 100 " であること。(# の前の空白が残ることの確認)
    EXPECT_EQ("1 entry_no_1 100 ", first_line);
    // [確認_正常系] - 2 回目の cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, second_ret);
    // [確認_正常系] - line が "1 entry_no_1 100 " であること。(2 回目の呼び出しで行を変更しないことの確認)
    EXPECT_STREQ("1 entry_no_1 100 ", line);
}

// コメントの開始ではない # を含む行と、# のない行が変更されないことの確認
TEST_F(stringLineCommentTest, strip_comment_keeps_lines_without_comment_start)
{
    // Arrange
    // [状態] - 項目の途中の #、項目の末尾の #、\ の直後の #、長さ 0 の行、# のない行、全角空白 (U+3000) の直後の # を用意する。
    const std::array<const char *, 6> lines = {{
        "2 color#2 200",
        "3 entry_no_3 300# note",
        "a \\# b",
        "",
        "abc",
        "a\xE3\x80\x80#x",
    }};
    std::array<int, 6> actual_ret = {};
    std::array<std::string, 6> actual_lines;

    // Pre-Assert

    // Act
    for (size_t i = 0; i < lines.size(); i++)
    {
        char line[64];

        cplat_strcpy(line, sizeof(line), lines[i]);
        // [手順] - 各行を指定して cplat_line_strip_comment() を呼び出す。
        actual_ret[i] = cplat_line_strip_comment(line);
        actual_lines[i] = line;
    }

    // Assert
    for (size_t i = 0; i < lines.size(); i++)
    {
        SCOPED_TRACE(lines[i]);
        // [確認_正常系 回数=6] - cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);
        // [確認_正常系 回数=6] - 呼び出しの後の行が、呼び出しの前の行と一致すること。(行を変更しないことの確認)
        EXPECT_EQ(lines[i], actual_lines[i]);
    }
}

// 5 文字の空白のすべてについて、直後の # がコメントの開始になることの確認
TEST_F(stringLineCommentTest, strip_comment_starts_comment_after_each_space_character)
{
    // Arrange
    const std::array<const char *, 5> lines = {{
        "a #x",
        "a\t#x",
        "a\v#x",
        "a\f#x",
        "a\r#x",
    }}; // [状態] - 半角空白、タブ、垂直タブ、改ページ、復帰の直後に # がある行を用意する。
    const std::array<const char *, 5> expected = {{
        "a ",
        "a\t",
        "a\v",
        "a\f",
        "a\r",
    }};
    std::array<int, 5> actual_ret = {};
    std::array<std::string, 5> actual_lines;

    // Pre-Assert

    // Act
    for (size_t i = 0; i < lines.size(); i++)
    {
        char line[16];

        cplat_strcpy(line, sizeof(line), lines[i]);
        // [手順] - 各行を指定して cplat_line_strip_comment() を呼び出す。
        actual_ret[i] = cplat_line_strip_comment(line);
        actual_lines[i] = line;
    }

    // Assert
    for (size_t i = 0; i < lines.size(); i++)
    {
        SCOPED_TRACE(i);
        // [確認_正常系 回数=5] - cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, actual_ret[i]);
        // [確認_正常系 回数=5] - 呼び出しの後の行が、# から後ろを取り除いた行であること。(空白は残ることの確認)
        EXPECT_EQ(expected[i], actual_lines[i]);
    }
}

// 引用符を解釈せず、最初のコメントの開始で行を切ることの確認
TEST_F(stringLineCommentTest, strip_comment_ignores_quotes_and_cuts_at_first_comment_start)
{
    // Arrange
    char quoted_line[] = "name \"a # b\" 100"; // [状態] - 引用符の中に、空白の直後の # がある行を用意する。
    char repeated_line[] = "a # b # c";        // [状態] - コメントの開始が 2 個ある行を用意する。

    // Pre-Assert

    // Act
    // [手順] - "name \"a # b\" 100" を指定して cplat_line_strip_comment() を呼び出す。
    int quoted_ret = cplat_line_strip_comment(quoted_line);
    // [手順] - "a # b # c" を指定して cplat_line_strip_comment() を呼び出す。
    int repeated_ret = cplat_line_strip_comment(repeated_line);

    // Assert
    // [確認_正常系] - 引用符のある行に対する cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, quoted_ret);
    // [確認_正常系] - quoted_line が "name \"a " であること。(引用符を解釈しないことの確認)
    EXPECT_STREQ("name \"a ", quoted_line);
    // [確認_正常系] - コメントの開始が 2 個ある行に対する cplat_line_strip_comment() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, repeated_ret);
    EXPECT_STREQ("a ", repeated_line); // [確認_正常系] - repeated_line が "a " であること。
}

// LF を含む行を拒否し、行を変更しないことの確認
TEST_F(stringLineCommentTest, strip_comment_rejects_multiple_lines)
{
    // Arrange
    char comment_lf_line[] = "a # b\nc"; // [状態] - コメントの中に LF がある行を用意する。
    char lf_line[] = "a\nb";             // [状態] - コメントがなく LF がある行を用意する。

    // Pre-Assert

    // Act
    // [手順] - "a # b\nc" を指定して cplat_line_strip_comment() を呼び出す。
    int comment_lf_ret = cplat_line_strip_comment(comment_lf_line);
    // [手順] - "a\nb" を指定して cplat_line_strip_comment() を呼び出す。
    int lf_ret = cplat_line_strip_comment(lf_line);

    // Assert
    // [確認_異常系] - "a # b\nc" に対する cplat_line_strip_comment() の戻り値が CPLAT_ERR_MULTIPLE_LINES であること。
    EXPECT_EQ(CPLAT_ERR_MULTIPLE_LINES, comment_lf_ret);
    // [確認_異常系] - comment_lf_line が "a # b\nc" であること。(行を変更しないことの確認)
    EXPECT_STREQ("a # b\nc", comment_lf_line);
    // [確認_異常系] - "a\nb" に対する cplat_line_strip_comment() の戻り値が CPLAT_ERR_MULTIPLE_LINES であること。
    EXPECT_EQ(CPLAT_ERR_MULTIPLE_LINES, lf_ret);
    EXPECT_STREQ("a\nb", lf_line); // [確認_異常系] - lf_line が "a\nb" であること。
}

// NULL の行を拒否することの確認
TEST_F(stringLineCommentTest, strip_comment_rejects_null_line)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - line に nullptr を指定して cplat_line_strip_comment() を呼び出す。
    int actual_ret = cplat_line_strip_comment(nullptr);

    // Assert
    // [確認_異常系] - cplat_line_strip_comment() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 長さ 0 の行と、5 文字の空白だけの行が空行と判定されることの確認
TEST_F(stringLineCommentTest, is_blank_returns_one_for_empty_and_space_only_lines)
{
    // Arrange

    // Pre-Assert

    // Act
    int empty_ret = cplat_line_is_blank(""); // [手順] - "" を指定して cplat_line_is_blank() を呼び出す。
    // [手順] - 半角空白、タブ、垂直タブ、改ページ、復帰だけを並べた行を指定して cplat_line_is_blank() を呼び出す。
    int spaces_ret = cplat_line_is_blank(" \t\v\f\r");

    // Assert
    EXPECT_EQ(1, empty_ret); // [確認_正常系] - "" に対する cplat_line_is_blank() の戻り値が 1 であること。
    // [確認_正常系] - 5 文字の空白だけの行に対する cplat_line_is_blank() の戻り値が 1 であること。
    EXPECT_EQ(1, spaces_ret);
}

// 空白以外の文字を含む行、LF を含む行、NULL が空行ではないと判定されることの確認
TEST_F(stringLineCommentTest, is_blank_returns_zero_for_non_blank_lines)
{
    // Arrange
    // [状態] - 項目のある行、LF だけの行、空白と LF の行、NULL、取り除く前の行コメント、全角空白 (U+3000) だけの行を用意する。
    const std::array<const char *, 6> lines = {{
        " a ",
        "\n",
        " \n",
        nullptr,
        "# comment",
        "\xE3\x80\x80",
    }};
    std::array<int, 6> actual_ret = {};

    actual_ret.fill(-1);

    // Pre-Assert

    // Act
    for (size_t i = 0; i < lines.size(); i++)
    {
        actual_ret[i] = cplat_line_is_blank(lines[i]); // [手順] - 各行を指定して cplat_line_is_blank() を呼び出す。
    }

    // Assert
    for (size_t i = 0; i < lines.size(); i++)
    {
        SCOPED_TRACE(i);
        // [確認_正常系 回数=6] - cplat_line_is_blank() の戻り値が 0 であること。(LF は空白ではなく、NULL も空行ではないことの確認)
        EXPECT_EQ(0, actual_ret[i]);
    }
}

// 空行の判定が、項目分割の項目の個数と一致することの確認
TEST_F(stringLineCommentTest, is_blank_matches_field_count_of_split_fields)
{
    // Arrange
    const std::array<const char *, 6> lines = {{
        "",
        " \t\v\f\r",
        "   ",
        " a ",
        "# comment",
        "\xE3\x80\x80",
    }}; // [状態] - 空行と判定される 3 行と、空行ではないと判定される 3 行 (LF を含まないもの) を用意する。
    const std::array<int, 6> expected_blank = {{1, 1, 1, 0, 0, 0}};
    std::array<int, 6> blank_ret = {};
    std::array<int, 6> split_ret = {};
    std::array<size_t, 6> field_counts = {};

    // Pre-Assert

    // Act
    for (size_t i = 0; i < lines.size(); i++)
    {
        char line[32];
        char *fields[4] = {};

        cplat_strcpy(line, sizeof(line), lines[i]);
        blank_ret[i] = cplat_line_is_blank(line); // [手順] - 各行を指定して cplat_line_is_blank() を呼び出す。
        field_counts[i] = 99U;
        // [手順] - 同じ行と容量 4 を指定して cplat_line_split_fields() を呼び出す。
        split_ret[i] = cplat_line_split_fields(line, fields, 4U, &field_counts[i]);
    }

    // Assert
    for (size_t i = 0; i < lines.size(); i++)
    {
        SCOPED_TRACE(i);
        // [確認_正常系 回数=6] - cplat_line_is_blank() の戻り値が、各行の期待値 (先頭の 3 行は 1、残りの 3 行は 0) と一致すること。
        EXPECT_EQ(expected_blank[i], blank_ret[i]);
        // [確認_正常系 回数=6] - cplat_line_split_fields() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, split_ret[i]);
        // [確認_正常系 回数=6] - 空行と判定された行は項目の個数が 0、空行ではないと判定された行は項目の個数が 1 以上であること。
        EXPECT_EQ(blank_ret[i] != 0, field_counts[i] == 0U);
    }
}

// 行コメント、空行、行末コメントのある定義ファイルを読み込めることの確認
// [サブ手順参照 名前=stringLineCommentFileTest.SetUp]
TEST_F(stringLineCommentFileTest, reads_entries_from_file_with_comments)
{
    // Arrange
    std::vector<sample_entry> entries;
    size_t lines_read = 0U;

    // [状態] - 行コメント、定義名 1 個の行、空行、行末コメントのある定義名 2 個の行からなる 4 行の定義ファイルを用意する。
    // [サブ手順参照 名前=stringLineCommentFileTest.Prepare]
    Prepare("# 定義ファイルの例\n"
            "1 entry_no_1 100 define_1\n"
            "\n"
            "2 entry_no_2 200 define_2-1 define2-2   # 定義名が 2 個\n");

    // Pre-Assert

    // Act
    // [手順] - 一時ファイルを指定して read_entry_file() を呼び出す。(行を読む、コメントを取り除く、空行を読み飛ばす、項目に分けるループ)
    int actual_ret = read_entry_file(stream, &entries, &lines_read);

    // Assert
    // [確認_正常系] - read_entry_file() の戻り値が CPLAT_ERR_EOF であること。(ファイルの終わりまで読めたことの確認)
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret);
    ASSERT_EQ(2U, entries.size());                   // [確認_正常系] - entries の件数が 2 であること。
    EXPECT_EQ(4U, lines_read);                       // [確認_正常系] - lines_read が 4 であること。
    EXPECT_EQ(1U, entries[0].number);                // [確認_正常系] - entries[0].number が 1 であること。
    EXPECT_STREQ("entry_no_1", entries[0].name);     // [確認_正常系] - entries[0].name が "entry_no_1" であること。
    EXPECT_EQ(100U, entries[0].value);               // [確認_正常系] - entries[0].value が 100 であること。
    ASSERT_EQ(1U, entries[0].define_count);          // [確認_正常系] - entries[0].define_count が 1 であること。
    EXPECT_STREQ("define_1", entries[0].defines[0]); // [確認_正常系] - entries[0].defines[0] が "define_1" であること。
    EXPECT_EQ(2U, entries[1].number);                // [確認_正常系] - entries[1].number が 2 であること。
    EXPECT_STREQ("entry_no_2", entries[1].name);     // [確認_正常系] - entries[1].name が "entry_no_2" であること。
    EXPECT_EQ(200U, entries[1].value);               // [確認_正常系] - entries[1].value が 200 であること。
    ASSERT_EQ(2U, entries[1].define_count);          // [確認_正常系] - entries[1].define_count が 2 であること。
    // [確認_正常系] - entries[1].defines[0] が "define_2-1" であること。
    EXPECT_STREQ("define_2-1", entries[1].defines[0]);
    // [確認_正常系] - entries[1].defines[1] が "define2-2" であること。(行末コメントが項目にならないことの確認)
    EXPECT_STREQ("define2-2", entries[1].defines[1]);
}

// コメントと空行だけの定義ファイルから 1 件も読み込まないことの確認
// [サブ手順参照 名前=stringLineCommentFileTest.SetUp]
TEST_F(stringLineCommentFileTest, reads_no_entries_from_file_with_only_comments_and_blank_lines)
{
    // Arrange
    std::vector<sample_entry> entries;
    size_t lines_read = 0U;

    // [状態] - 行コメント、長さ 0 の行、空白だけの行、空白の後の行コメントからなる 4 行の定義ファイルを用意する。
    // [サブ手順参照 名前=stringLineCommentFileTest.Prepare]
    Prepare("# comment\n"
            "\n"
            "  \t \n"
            "   # comment\n");

    // Pre-Assert

    // Act
    // [手順] - 一時ファイルを指定して read_entry_file() を呼び出す。
    int actual_ret = read_entry_file(stream, &entries, &lines_read);

    // Assert
    // [確認_正常系] - read_entry_file() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret);
    EXPECT_EQ(0U, entries.size()); // [確認_正常系] - entries の件数が 0 であること。
    EXPECT_EQ(4U, lines_read);     // [確認_正常系] - lines_read が 4 であること。
}

// # の前の空白を書き忘れた行が、数値変換の失敗として検出されることの確認
// [サブ手順参照 名前=stringLineCommentFileTest.SetUp]
TEST_F(stringLineCommentFileTest, detects_missing_space_before_comment_as_invalid_integer)
{
    // Arrange
    std::vector<sample_entry> entries;
    size_t lines_read = 0U;

    // [状態] - 3 行目に "3 entry_no_3 300# 説明" を含む 4 行の定義ファイルを用意する。
    // [サブ手順参照 名前=stringLineCommentFileTest.Prepare]
    Prepare("# 定義ファイルの例\n"
            "1 entry_no_1 100 define_1\n"
            "3 entry_no_3 300# 説明\n"
            "4 entry_no_4 400 define_4\n");

    // Pre-Assert

    // Act
    // [手順] - 一時ファイルを指定して read_entry_file() を呼び出す。
    int actual_ret = read_entry_file(stream, &entries, &lines_read);

    // Assert
    // [確認_異常系] - read_entry_file() の戻り値が CPLAT_ERR_INVALID_INTEGER であること。("300#" が項目として残ることの確認)
    EXPECT_EQ(CPLAT_ERR_INVALID_INTEGER, actual_ret);
    // [確認_異常系] - lines_read が 3 であること。(誤りのある行の番号と一致することの確認)
    EXPECT_EQ(3U, lines_read);
    // [確認_異常系] - entries の件数が 1 であること。(3 行目より前の定義だけを読み込んだことの確認)
    EXPECT_EQ(1U, entries.size());
}

// CRLF の改行と先頭の BOM を持つ定義ファイルを、LF のファイルと同じ結果で読み込めることの確認
// [サブ手順参照 名前=stringLineCommentFileTest.SetUp]
TEST_F(stringLineCommentFileTest, reads_entries_from_file_with_crlf_and_bom)
{
    // Arrange
    std::vector<sample_entry> entries;
    size_t lines_read = 0U;

    // [状態] - 先頭に UTF-8 の BOM を持ち、改行が CRLF の 4 行の定義ファイルを用意する。
    // [サブ手順参照 名前=stringLineCommentFileTest.Prepare]
    Prepare("\xEF\xBB\xBF# 定義ファイルの例\r\n"
            "1 entry_no_1 100 define_1\r\n"
            "\r\n"
            "2 entry_no_2 200 define_2-1 define2-2   # 定義名が 2 個\r\n");

    // Pre-Assert

    // Act
    // [手順] - 一時ファイルを指定して read_entry_file() を呼び出す。
    int actual_ret = read_entry_file(stream, &entries, &lines_read);

    // Assert
    // [確認_正常系] - read_entry_file() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, actual_ret);
    ASSERT_EQ(2U, entries.size()); // [確認_正常系] - entries の件数が 2 であること。
    EXPECT_EQ(4U, lines_read);     // [確認_正常系] - lines_read が 4 であること。
    // [確認_正常系] - entries[0].number が 1 であること。(BOM の後の # が行コメントになることの確認)
    EXPECT_EQ(1U, entries[0].number);
    EXPECT_STREQ("entry_no_1", entries[0].name);     // [確認_正常系] - entries[0].name が "entry_no_1" であること。
    EXPECT_EQ(100U, entries[0].value);               // [確認_正常系] - entries[0].value が 100 であること。
    ASSERT_EQ(1U, entries[0].define_count);          // [確認_正常系] - entries[0].define_count が 1 であること。
    EXPECT_STREQ("define_1", entries[0].defines[0]); // [確認_正常系] - entries[0].defines[0] が "define_1" であること。
    EXPECT_EQ(2U, entries[1].number);                // [確認_正常系] - entries[1].number が 2 であること。
    EXPECT_STREQ("entry_no_2", entries[1].name);     // [確認_正常系] - entries[1].name が "entry_no_2" であること。
    EXPECT_EQ(200U, entries[1].value);               // [確認_正常系] - entries[1].value が 200 であること。
    ASSERT_EQ(2U, entries[1].define_count);          // [確認_正常系] - entries[1].define_count が 2 であること。
    // [確認_正常系] - entries[1].defines[0] が "define_2-1" であること。
    EXPECT_STREQ("define_2-1", entries[1].defines[0]);
    // [確認_正常系] - entries[1].defines[1] が "define2-2" であること。
    EXPECT_STREQ("define2-2", entries[1].defines[1]);
}
