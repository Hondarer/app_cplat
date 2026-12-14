#include <testfw.h>
#include <mock_cplat.h>
#include <mock_stdio.h>
#include <cplat/crt/stdio.h>
#include <cplat/crt/stdio_internal.h>
#include <cerrno>
#include <cstring>
#include <string>

class stdioFgetsTest : public testing::Test
{
  protected:
    char path[4096] = {};
    FILE *stream = nullptr;

    // [サブ手順 名前=stdioFgetsTest.SetUp]
    void SetUp() override
    {
        // [状態] - バイナリ モードで読み書きできる一時ファイルを作成する。
        stream = cplat_fopen_temp("lin", "w+b", path, sizeof(path), nullptr);
        ASSERT_NE(nullptr, stream); // [状態確認] - 一時ファイルを開けたこと。
    }
    // [サブ手順終了]

    // [サブ手順 名前=stdioFgetsTest.Prepare]
    void Prepare(const std::string &input)
    {
        // [状態] - 入力を途中の NUL も含めて書き込む。
        // [状態確認] - 入力の全バイトを書き込めたこと。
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

// LF で終わる行が改行を除去して取得されることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, reads_line_terminated_by_lf)
{
    // Arrange
    char buf[4]; // [状態] - 4 バイトの格納先バッファーを用意する。

    Prepare("abc\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_fgets(buf, sizeof(buf), stream, nullptr); // [手順] - 1 行目を読み取る条件で cplat_fgets() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_fgets() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abc", buf);        // [確認_正常系] - buf が "abc" であること。(末尾の LF が除去されたことの確認)
}

// CRLF で終わる行が CR と LF の双方を除去して取得されることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, strips_crlf)
{
    // Arrange
    char buf[4]; // [状態] - 4 バイトの格納先バッファーを用意する。

    Prepare("abc\r\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret = cplat_fgets(buf, sizeof(buf), stream,
                                 nullptr); // [手順] - CRLF で終わる行を読み取る条件で cplat_fgets() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_fgets() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abc", buf); // [確認_正常系] - buf が "abc" であること。(末尾の CR と LF が除去されたことの確認)
}

// 改行で終わらない最終行が取得できることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, reads_last_line_without_newline)
{
    // Arrange
    char buf[4]; // [状態] - 4 バイトの格納先バッファーを用意する。

    Prepare("abc"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret = cplat_fgets(buf, sizeof(buf), stream,
                                 nullptr); // [手順] - 改行のない最終行を読み取る条件で cplat_fgets() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_fgets() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("abc", buf);        // [確認_正常系] - buf が "abc" であること。
}

// 空行が空文字列として取得されることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, reads_empty_line)
{
    // Arrange
    char buf[16]; // [状態] - 16 バイトの格納先バッファーを用意する。

    Prepare("\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret = cplat_fgets(buf, sizeof(buf), stream,
                                 nullptr); // [手順] - 空行である 1 行目を読み取る条件で cplat_fgets() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_fgets() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("", buf);           // [確認_正常系] - buf が "" であること。
}

// 読み取る行がない場合に EOF を返すことの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, returns_eof_at_end_of_stream)
{
    // Arrange
    char buf[16]; // [状態] - 16 バイトの格納先バッファーを用意する。

    Prepare("abc\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int first_ret = cplat_fgets(buf, sizeof(buf), stream,
                                nullptr); // [手順] - 1 回目に唯一の行を読み取る条件で cplat_fgets() を呼び出す。
    int second_ret =
        cplat_fgets(buf, sizeof(buf), stream, nullptr); // [手順] - 2 回目を行末尾の状態で cplat_fgets() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, first_ret); // [確認_正常系] - 1 回目の cplat_fgets() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 2 回目の cplat_fgets() の戻り値が CPLAT_ERR_EOF であること。
    EXPECT_EQ(CPLAT_ERR_EOF, second_ret);
}

// 行がバッファーに収まらない場合にバッファー不足を返すことの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, returns_buffer_too_small_for_long_line)
{
    // Arrange
    char buf[4]; // [状態] - 4 バイトの格納先バッファーを用意する。

    Prepare("abcdefgh\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_fgets(buf, sizeof(buf), stream,
                    nullptr); // [手順] - 4 バイトのバッファーで 8 文字の行を読み取る条件で cplat_fgets() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_fgets() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_STREQ("", buf); // [確認_異常系] - buf が "" であること。(途中までの内容が残らないことの確認)
}

// バッファーに収まらない行を読み捨てて次の行を取得できることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, reads_next_line_after_buffer_too_small)
{
    // Arrange
    char buf[5]; // [状態] - 5 バイトの格納先バッファーを用意する。

    Prepare("abcdef\nnext\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int first_ret =
        cplat_fgets(buf, sizeof(buf), stream,
                    nullptr); // [手順] - 1 回目に先頭 4 文字分を読み取らせる条件で cplat_fgets() を呼び出す。
    int second_ret = cplat_fgets(buf, sizeof(buf), stream,
                                 nullptr); // [手順] - 2 回目に次の行を読み取る条件で cplat_fgets() を呼び出す。

    // Assert
    // [確認_異常系] - 1 回目の cplat_fgets() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, first_ret);
    EXPECT_EQ(CPLAT_OK, second_ret); // [確認_正常系] - 2 回目の cplat_fgets() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("next", buf); // [確認_正常系] - buf が "next" であること。
}

// バッファー サイズが 1 の場合にバッファー不足を返すことの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, buffer_size_one_returns_buffer_too_small)
{
    // Arrange
    char buf[1]; // [状態] - 終端の 1 バイトしか置けないバッファーを用意する。

    Prepare("abc\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_fgets(buf, sizeof(buf), stream,
                    nullptr); // [手順] - 終端の 1 バイトしか置けないバッファーを指定して cplat_fgets() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_fgets() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_STREQ("", buf); // [確認_異常系] - buf が "" であること。

    // Act_2
    int next = cplat_fgets(buf, sizeof(buf), stream, nullptr); // [手順] - 読み捨てた後にもう一度読む。

    // Assert_2
    EXPECT_EQ(CPLAT_ERR_EOF, next); // [確認_正常系] - 入力の終わりに達していること。
}

// 格納先が NULL の場合に引数エラーになることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, null_dest_returns_invalid_argument)
{
    // Arrange
    cplat_error detail = {}; // [状態] - 詳細エラーの格納先を用意する。

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_fgets(nullptr, 16u, stream, &detail); // [手順] - 格納先に nullptr を渡して cplat_fgets() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_fgets() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&detail));
}

// ストリームが NULL の場合に引数エラーになることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, null_stream_returns_invalid_argument)
{
    // Arrange
    char buf[16]; // [状態] - 16 バイトの格納先バッファーを用意する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_fgets(buf, sizeof(buf), nullptr,
                                 nullptr); // [手順] - ストリームに nullptr を渡して cplat_fgets() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_fgets() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// 成功時に詳細エラーがクリアされることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, clears_detail_on_success)
{
    // Arrange
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_NOT_FOUND,
                          ENOENT}; // [状態] - 詳細エラーへあらかじめ ENOENT を設定する。
    char buf[16];
    // [状態確認] - 呼び出し前の cplat_error_is_set() の戻り値が 0 以外であること。
    ASSERT_NE(0, cplat_error_is_set(&detail));

    Prepare("abc\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_fgets(buf, sizeof(buf), stream, &detail); // [手順] - 詳細エラー出力を指定して cplat_fgets() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_fgets() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - 呼び出し後の cplat_error_is_set() の戻り値が 0 であること。(成功時に詳細エラーがクリアされたことの確認)
    EXPECT_EQ(0, cplat_error_is_set(&detail));
}

// 途中に NUL がある長い行で、容量を超えた本文を読み捨てることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, embedded_nul_does_not_hide_truncation)
{
    // Arrange
    char dest[4];
    Prepare(std::string("a\0bc\nok\n", 8)); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 本文 4 バイトの行を 3 バイトの容量で読む。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 容量不足を返すこと。
    EXPECT_STREQ("", dest);                    // [確認_異常系] - 格納先が空であること。

    // Act_2
    rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 次の行を読む。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, rc); // [確認_正常系] - 次の行の読み取りに成功すること。
    EXPECT_STREQ("ok", dest); // [確認_正常系] - 次の行が ok であること。
}

// BOM と単独の CR を本文に残すことの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, preserves_bom_and_lone_cr)
{
    // Arrange
    char dest[5];
    Prepare("\xef\xbb\xbf\r"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 改行のない最終行を読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);              // [確認_正常系] - 読み取りに成功すること。
    EXPECT_STREQ("\xef\xbb\xbf\r", dest); // [確認_正常系] - BOM と CR が残ること。
}

// NUL だけの行と、その後に続く空行を区別することの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, consumes_exact_nul_and_newlines)
{
    // Arrange
    char dest[2];
    Prepare(std::string("\0\r\n\nx", 5)); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int first = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - NUL と CRLF を読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, first); // [確認_正常系] - NUL の行を取得できること。
    EXPECT_STREQ("", dest);     // [確認_正常系] - C の文字列として空に見えること。

    // Act_2
    int second = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 空行を読む。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, second); // [確認_正常系] - 空行を取得できること。
    EXPECT_STREQ("", dest);      // [確認_正常系] - LF が残らないこと。

    // Act_3
    int last = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 最終行を読む。

    // Assert_3
    EXPECT_EQ(CPLAT_OK, last); // [確認_正常系] - 最終行を取得できること。
    EXPECT_STREQ("x", dest);   // [確認_正常系] - 最終行が x であること。
}

class stdioLineBufferTest : public stdioFgetsTest
{
  protected:
    cplat_line_buffer line;

    // [サブ手順 名前=stdioLineBufferTest.SetUp]
    void SetUp() override
    {
        cplat_line_buffer_init(&line); // [状態] - 行の領域を初期化する。
        stdioFgetsTest::SetUp();       // [サブ手順参照 名前=stdioFgetsTest.SetUp]
    }
    // [サブ手順終了]

    void TearDown() override
    {
        cplat_line_buffer_dispose(&line);
        stdioFgetsTest::TearDown();
    }

    // [サブ手順 名前=stdioLineBufferTest.CheckEmpty]
    void CheckEmpty(const char *previous, size_t capacity, size_t count)
    {
        ASSERT_EQ(previous, line.data);     // [確認_異常系] - 確保した領域を保持すること。
        EXPECT_EQ(capacity, line.capacity); // [確認_異常系] - 確保済みの容量が変わらないこと。
        EXPECT_EQ(0U, line.length);         // [確認_異常系] - 長さが 0 であること。
        EXPECT_STREQ("", line.data);        // [確認_異常系] - 文字列が空であること。
        EXPECT_EQ(count, line.lines_read);  // [確認_異常系] - 読み終えた行数が期待値と一致すること。
    }
    // [サブ手順終了]
};

// 改行と途中の NUL を区別し、改行のない最終行と EOF を返すことの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, reads_binary_lines_and_preserves_storage_at_eof)
{
    // Arrange
    Prepare(std::string("\na\0b\r\nc\rd\r", 10)); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_line_buffer_read(&line, stream, 0, nullptr); // [手順] - LF だけの行を読む。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);     // [確認_正常系] - 空行を取得できること。
    EXPECT_EQ(0U, line.length);  // [確認_正常系] - 長さが 0 であること。
    EXPECT_STREQ("", line.data); // [確認_正常系] - 空文字列を返すこと。

    // Act_2
    rc = cplat_line_buffer_read(&line, stream, 4, nullptr); // [手順] - NUL を含む上限ちょうどの行を読む。

    // Assert_2
    ASSERT_EQ(CPLAT_OK, rc);                    // [確認_正常系] - CRLF を除いた行を取得できること。
    EXPECT_EQ(3U, line.length);                 // [確認_正常系] - NUL を含めた長さが 3 であること。
    EXPECT_EQ(0, memcmp("a\0b", line.data, 4)); // [確認_正常系] - NUL の後の b と終端を保持すること。

    // Act_3
    rc = cplat_line_buffer_read(&line, stream, 0, nullptr); // [手順] - 改行のない最終行を読む。

    // Assert_3
    ASSERT_EQ(CPLAT_OK, rc);           // [確認_正常系] - 最終行を取得できること。
    EXPECT_STREQ("c\rd\r", line.data); // [確認_正常系] - 途中と末尾の単独の CR が残ること。
    EXPECT_EQ(3U, line.lines_read);    // [確認_正常系] - 空行も含めて 3 行になること。

    // Arrange_4
    const char *previous = line.data;
    size_t capacity = line.capacity;

    // Act_4
    rc = cplat_line_buffer_read(&line, stream, 0, nullptr); // [手順] - 入力の終わりで読み込む。

    // Assert_4
    EXPECT_EQ(CPLAT_ERR_EOF, rc);       // [確認_正常系] - EOF を返すこと。
    CheckEmpty(previous, capacity, 3U); // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty 区分=正常系]
}

// 最初の行だけ BOM を除去し、破棄後は途中の行でも最初の行として扱うことの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, strips_bom_once_per_buffer)
{
    // Arrange
    Prepare("\xef\xbb\xbfx\n\xef\xbb\xbfy\n\xef\xbb\xbfz"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_line_buffer_read(&line, stream, 2, nullptr); // [手順] - 上限 2 バイトで先頭行を読む。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);      // [確認_正常系] - BOM を上限に含めずに読めること。
    EXPECT_STREQ("x", line.data); // [確認_正常系] - BOM が残らないこと。
    EXPECT_EQ(2U, line.capacity); // [確認_正常系] - 上限の 2 バイトだけを確保すること。

    // Act_2
    rc = cplat_line_buffer_read(&line, stream, 5, nullptr); // [手順] - 領域を広げて次の行を読む。

    // Assert_2
    ASSERT_EQ(CPLAT_OK, rc);                  // [確認_正常系] - 2 行目を取得できること。
    EXPECT_STREQ("\xef\xbb\xbfy", line.data); // [確認_正常系] - 2 行目の BOM を残すこと。
    EXPECT_EQ(5U, line.capacity);             // [確認_正常系] - 新しい上限で拡張を止めること。

    // Act_3
    cplat_line_buffer_dispose(nullptr); // [手順] - NULL を指定して破棄する。
    cplat_line_buffer_dispose(&line);   // [手順] - 使用中の領域を破棄する。

    // Assert_3
    EXPECT_EQ(nullptr, line.data);  // [確認_正常系] - 領域が未確保になること。
    EXPECT_EQ(0U, line.capacity);   // [確認_正常系] - 容量が 0 になること。
    EXPECT_EQ(0U, line.length);     // [確認_正常系] - 長さが 0 になること。
    EXPECT_EQ(0U, line.lines_read); // [確認_正常系] - 行数が 0 になること。

    // Act_4
    rc = cplat_line_buffer_read(&line, stream, 2, nullptr); // [手順] - 破棄した領域を再利用する。

    // Assert_4
    EXPECT_EQ(CPLAT_OK, rc);      // [確認_正常系] - 途中からでも再利用できること。
    EXPECT_STREQ("z", line.data); // [確認_正常系] - 最初に読む行の BOM を除去すること。
}

// 既定の上限を 1 バイト超えた行を読み捨てて次の行を読むことの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, discards_overlong_lines_and_reuses_capacity)
{
    // Arrange
    const std::string text(4095, 'a');            // [状態] - 終端を含めて 4096 バイトの行を用意する。
    Prepare(text + "\n" + text + "b\r\nok\nxyz"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_line_buffer_read(&line, stream, 0, nullptr); // [手順] - 上限に 0 を指定して読む。

    // Assert
    ASSERT_EQ(CPLAT_OK, rc);               // [確認_正常系] - 既定の上限ちょうどの行を取得できること。
    EXPECT_EQ(4095U, line.length);         // [確認_正常系] - 長さが 4095 であること。
    EXPECT_EQ(4096U, line.capacity);       // [確認_正常系] - 4096 バイトまで拡張したこと。
    EXPECT_STREQ(text.c_str(), line.data); // [確認_正常系] - 全文を保持すること。

    // Arrange_2
    const char *previous = line.data;

    // Act_2
    rc = cplat_line_buffer_read(&line, stream, 0, nullptr); // [手順] - 既定の上限を 1 バイト超える行を読む。

    // Assert_2
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, rc); // [確認_異常系] - 上限超過を返すこと。
    CheckEmpty(previous, 4096U, 2U);         // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty]

    // Act_3
    rc = cplat_line_buffer_read(&line, stream, 3, nullptr); // [手順] - 上限を小さくして次の行を読む。

    // Assert_3
    EXPECT_EQ(CPLAT_OK, rc);        // [確認_正常系] - 次の行を取得できること。
    EXPECT_STREQ("ok", line.data);  // [確認_正常系] - 読み捨てた行の続きが残らないこと。
    EXPECT_EQ(previous, line.data); // [確認_正常系] - 確保済みの領域を再利用すること。

    // Act_4
    rc = cplat_line_buffer_read(&line, stream, 3, nullptr); // [手順] - 改行のない上限超過の行を読む。

    // Assert_4
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, rc); // [確認_異常系] - 確保済みの容量より今回の上限を優先すること。
    CheckEmpty(previous, 4096U, 4U);         // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty]
}

// 空行の終端を格納する領域を確保できない場合に行数を増やさないことの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, does_not_count_empty_line_on_allocation_failure)
{
    // Arrange
    Prepare("\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]
    testing::NiceMock<Mock_cplat> mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 2 バイトの領域を 1 回要求すること。
    // [Pre-Assert手順] - 初回の確保を失敗させる。
    EXPECT_CALL(mock, cplat_malloc(2U)).WillOnce(testing::Return(nullptr));

    // Act
    int rc = cplat_line_buffer_read(&line, stream, 2, nullptr); // [手順] - 空行を読み取る。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - メモリ不足を返すこと。
    EXPECT_EQ(0U, line.lines_read);         // [確認_異常系] - 改行を読んでも行数が 0 のままであること。
}

// 再確保に失敗したときに元の領域を保持することの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, preserves_storage_on_reallocation_failure)
{
    // Arrange
    Prepare("x\nab\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]
    // [状態] - 先頭行を読み、2 バイトの領域を確保する。
    // [状態確認] - 先頭行を取得できたこと。
    ASSERT_EQ(CPLAT_OK, cplat_line_buffer_read(&line, stream, 2, nullptr));
    char *previous = line.data;
    testing::NiceMock<Mock_cplat> mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 元の領域を 4 バイトに広げる呼び出しが 1 回あること。
    // [Pre-Assert手順] - 再確保を失敗させる。
    EXPECT_CALL(mock, cplat_realloc(previous, 4U, 1U)).WillOnce(testing::Return(nullptr));

    // Act
    int rc = cplat_line_buffer_read(&line, stream, 8, nullptr); // [手順] - 再確保が必要な行を読む。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, rc); // [確認_異常系] - メモリ不足を返すこと。
    CheckEmpty(previous, 2U, 1U);           // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty]
}

// errno が 0 の読み取りエラーを EIO として記録することの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, clears_output_on_stream_error)
{
    // Arrange
    using testing::_;
    Prepare("x\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]
    // [状態] - 先頭行を読み、2 バイトの領域を確保する。
    // [状態確認] - 先頭行を取得できたこと。
    ASSERT_EQ(CPLAT_OK, cplat_line_buffer_read(&line, stream, 2, nullptr));
    const char *previous = line.data;
    cplat_error detail = {};
    testing::NiceMock<Mock_stdio> mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ストリームのエラー指示を 1 回確認すること。
    // [Pre-Assert手順] - エラーありを返す。
    EXPECT_CALL(mock, ferror(_, _, _, stream)).WillOnce(testing::Return(1));

    // Act
    int rc = cplat_line_buffer_read(&line, stream, 0, &detail); // [手順] - エラー詳細を指定して読む。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);               // [確認_異常系] - EIO に対応する結果コードを返すこと。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail)); // [確認_異常系] - 詳細が EIO であること。
    CheckEmpty(previous, 2U, 1U);                   // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty]
}

// 不正な引数を拒否して領域を空にすることの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, rejects_invalid_arguments)
{
    // Arrange
    Prepare("x\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]
    // [状態] - 先頭行を読み、2 バイトの領域を確保する。
    // [状態確認] - 先頭行を取得できたこと。
    ASSERT_EQ(CPLAT_OK, cplat_line_buffer_read(&line, stream, 2, nullptr));
    const char *previous = line.data;

    // Pre-Assert

    // Act
    int no_buffer = cplat_line_buffer_read(nullptr, stream, 0, nullptr); // [手順] - 領域に NULL を指定する。
    int no_stream = cplat_line_buffer_read(&line, nullptr, 0, nullptr);  // [手順] - 入力に NULL を指定する。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, no_buffer); // [確認_異常系] - NULL の領域を拒否すること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, no_stream); // [確認_異常系] - NULL の入力を拒否すること。
    CheckEmpty(previous, 2U, 1U);                     // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty]

    // Act_2
    int small = cplat_line_buffer_read(&line, stream, 1, nullptr); // [手順] - 上限に 1 を指定する。

    // Assert_2
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, small); // [確認_異常系] - 上限 1 を拒否すること。
    CheckEmpty(previous, 2U, 1U);                 // [サブ手順参照 名前=stdioLineBufferTest.CheckEmpty]
}

// 本文が容量ちょうどの場合に LF、CRLF、入力末尾の単独の CR を区別することの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, distinguishes_line_endings_at_capacity)
{
    // Arrange
    char dest[3];
    Prepare("ab\ncd\r\nef\r"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - LF で終わる行を読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);  // [確認_正常系] - LF を消費して成功すること。
    EXPECT_STREQ("ab", dest); // [確認_正常系] - 本文が ab であること。

    // Act_2
    rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - CRLF で終わる行を読む。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, rc);  // [確認_正常系] - CRLF を消費して成功すること。
    EXPECT_STREQ("cd", dest); // [確認_正常系] - 本文が cd であること。

    // Act_3
    rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 単独の CR で終わる最終行を読む。

    // Assert_3
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - CR が収まらないこと。
    EXPECT_STREQ("", dest);                    // [確認_異常系] - 格納先が空であること。
}

// 読み捨て中の読み取りエラーを容量不足より優先することの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, reports_error_while_discarding)
{
    // Arrange
    using testing::_;
    char dest[3];
    cplat_error detail = {};
    Prepare("abcde"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]
    testing::NiceMock<Mock_stdio> mock;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - 読み捨て中にストリームのエラー指示を 1 回確認すること。
    // [Pre-Assert手順] - errno が 0 のままエラーありを返す。
    EXPECT_CALL(mock, ferror(_, _, _, stream)).WillOnce(testing::Return(1));

    // Act
    int rc = cplat_fgets(dest, sizeof(dest), stream, &detail); // [手順] - 容量を超える行を読む。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, rc);               // [確認_異常系] - EIO に対応する結果コードを返すこと。
    EXPECT_EQ(EIO, cplat_error_get_errno(&detail)); // [確認_異常系] - 詳細が EIO であること。
    EXPECT_STREQ("", dest);                         // [確認_異常系] - 格納先が空であること。
}

// 容量の直後が単独の CR なら、続く本文とともに読み捨てることの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, discards_overflow_starting_with_cr)
{
    // Arrange
    char dest[3];
    Prepare("ab\rcde\nxy\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    int rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - CR の直前まで格納できる容量で読む。

    // Assert
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, rc); // [確認_異常系] - 単独の CR を本文として容量不足を返すこと。
    EXPECT_STREQ("", dest);                    // [確認_異常系] - 格納先が空であること。

    // Act_2
    rc = cplat_fgets(dest, sizeof(dest), stream, nullptr); // [手順] - 次の行を読む。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, rc);   // [確認_正常系] - 次の行を取得できること。
    EXPECT_STREQ("xy", dest); // [確認_正常系] - 次の行が xy であること。
}

// 内部関数で BOM の除去と行数の更新を止められることの確認
// [サブ手順参照 名前=stdioLineBufferTest.SetUp]
TEST_F(stdioLineBufferTest, internal_read_preserves_bom_and_count)
{
    // Arrange
    Prepare("\xef\xbb\xbfz\nxy\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]

    // Pre-Assert

    // Act
    // [手順] - BOM の除去と行数の更新を止めて読む。
    int rc = cplat_internal_line_buffer_read(&line, stream, 0, 0, 0, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, rc);                  // [確認_正常系] - 先頭行を取得できること。
    EXPECT_STREQ("\xef\xbb\xbfz", line.data); // [確認_正常系] - BOM を残すこと。
    EXPECT_EQ(0U, line.lines_read);           // [確認_正常系] - 取得した行を数えないこと。

    // Act_2
    // [手順] - 行数の更新を止めたまま上限を超える行を読む。
    rc = cplat_internal_line_buffer_read(&line, stream, 2, 0, 0, nullptr);

    // Assert_2
    EXPECT_EQ(CPLAT_ERR_LIMIT_EXCEEDED, rc); // [確認_異常系] - 上限超過を返すこと。
    EXPECT_EQ(0U, line.lines_read);          // [確認_異常系] - 読み捨てた行を数えないこと。
}

// mock の既定動作が実ライブラリへ委譲することの確認
// [サブ手順参照 名前=stdioFgetsTest.SetUp]
TEST_F(stdioFgetsTest, delegates_line_buffer_operations)
{
    // Arrange
    Prepare("abc\n"); // [サブ手順参照 名前=stdioFgetsTest.Prepare]
    testing::NiceMock<Mock_cplat> mock;
    cplat_line_buffer buffer;

    // Pre-Assert

    // Act
    mock.cplat_line_buffer_init(&buffer); // [手順] - mock 経由で領域を初期化する。

    // Assert
    EXPECT_EQ(nullptr, buffer.data);  // [確認_正常系] - 初期化時に領域を確保しないこと。
    EXPECT_EQ(0U, buffer.length);     // [確認_正常系] - 長さが 0 であること。
    EXPECT_EQ(0U, buffer.capacity);   // [確認_正常系] - 容量が 0 であること。
    EXPECT_EQ(0U, buffer.lines_read); // [確認_正常系] - 行数が 0 であること。

    // Act_2
    int rc = mock.cplat_line_buffer_read(&buffer, stream, 0, nullptr); // [手順] - mock 経由で 1 行を読む。

    // Assert_2
    EXPECT_EQ(CPLAT_OK, rc);          // [確認_正常系] - 読み取りに成功すること。
    EXPECT_STREQ("abc", buffer.data); // [確認_正常系] - 本文が abc であること。

    // Act_3
    mock.cplat_line_buffer_dispose(&buffer); // [手順] - mock 経由で領域を破棄する。

    // Assert_3
    EXPECT_EQ(nullptr, buffer.data); // [確認_正常系] - 領域が未確保に戻ること。
}
