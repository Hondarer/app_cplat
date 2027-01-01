#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/base/platform.h>
#include <cplat/crt/stdio.h>
#include <cerrno>
#include <cstring>

#if defined(PLATFORM_LINUX)
    #include <fcntl.h>
    #include <mock_stdio.h>
    #include <mock_unistd.h>
    #include <string>
    #include <vector>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/temp_dir_internal.h>
    #include <mock_stdio.h>
    #include <mock_windows.h>
    #include <cstdint>
    #include <cwchar>
    #include <string>
    #include <vector>
#endif /* PLATFORM_ */

using testing::_;
using testing::NiceMock;
using testing::Return;
using testing::StrEq;

#include "stdioTempTestSupport.h"

#if defined(PLATFORM_LINUX)

namespace
{
FILE *const kStream = reinterpret_cast<FILE *>(static_cast<uintptr_t>(0x70));
const int kFakeFd = 7;

int resolve_mkostemp(char *tmpl, const char *resolved)
{
    std::strcpy(tmpl, resolved);
    return kFakeFd;
}

int getenv_empty_tmpdir(const char *, char *buffer, size_t, int *, cplat_error *)
{
    buffer[0] = '\0';
    return CPLAT_OK;
}
} // namespace

class stdioTempTest : public testing::Test
{
  protected:
    NiceMock<Mock_unistd> mock_unistd_;
    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;

    // [サブ手順 名前=stdioTempTest.SetUp]
    void SetUp() override
    {
        // [状態] - cplat_getenv() から、TMPDIR として空文字列を書き込んで CPLAT_OK を返すように既定動作を設定する。
        ON_CALL(mock_cplat_, cplat_getenv(StrEq("TMPDIR"), _, _, _, _)).WillByDefault(getenv_empty_tmpdir);
        // [状態] - close() から 0 を返すように既定動作を設定する。
        ON_CALL(mock_unistd_, close(_, _, _, _)).WillByDefault(Return(0));
        // [状態] - unlink() から 0 を返すように既定動作を設定する。
        ON_CALL(mock_unistd_, unlink(_, _, _, _)).WillByDefault(Return(0));
    }
    // [サブ手順終了]
};

#else /* PLATFORM_LINUX */

class stdioTempTest : public testing::Test
{
};

#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_LINUX)
// 一時ファイルが開き、mkostemp が書き込んだパスが報告されることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, opens_writable_file_and_reports_path)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、パスを "/tmp/ptrAAAAAA" に書き換えてセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/ptrAAAAAA"); });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).WillOnce(Return(kStream));

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                nullptr); // [手順] - prefix "ptr"、モード "wb" で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(kStream, fp);               // [確認_正常系] - cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_STREQ("/tmp/ptrAAAAAA", path); // [確認_正常系] - path が "/tmp/ptrAAAAAA" であること。
}

// TMPDIR が空でない場合にそのディレクトリが使われることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, uses_tmpdir_when_getenv_returns_a_path)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_getenv() が "TMPDIR" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_getenv() から、"/var/tmp" を格納して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_getenv(StrEq("TMPDIR"), _, _, _, _))
        .WillOnce(
            [](const char *, char *buffer, size_t buffer_size, int *, cplat_error *)
            {
                std::strncpy(buffer, "/var/tmp", buffer_size);
                buffer[buffer_size - 1u] = '\0';
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、パスを "/var/tmp/ptrAAAAAA" に書き換えてセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/var/tmp/ptrAAAAAA"); });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).WillOnce(Return(kStream));

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                nullptr); // [手順] - TMPDIR が "/var/tmp" の状態で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(kStream, fp); // [確認_正常系] - cplat_fopen_temp() の戻り値が kStream であること。
    // [確認_正常系] - path が "/var/tmp/ptrAAAAAA" であること。(TMPDIR 配下のパスであることの確認)
    EXPECT_STREQ("/var/tmp/ptrAAAAAA", path);
}

// 繰り返し呼び出しで毎回異なるパスが返ることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, returns_unique_paths_for_repeated_calls)
{
    // Arrange
    char path1[PLATFORM_PATH_SIZE] = {};
    char path2[PLATFORM_PATH_SIZE] = {};
    char path3[PLATFORM_PATH_SIZE] = {};
    char path4[PLATFORM_PATH_SIZE] = {}; // [状態] - 4 回分のパス受け取り先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が O_CLOEXEC を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、互いに異なる 4 つのパスを順に書き込んでセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, _, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/ptrAAAAAA"); })
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/ptrBBBBBB"); })
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/ptrCCCCCC"); })
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/ptrDDDDDD"); });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 4 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).Times(4).WillRepeatedly(Return(kStream));

    // Act
    FILE *fp1 = cplat_fopen_temp("ptr", "wb", path1, sizeof(path1),
                                 nullptr); // [手順] - 1 回目の cplat_fopen_temp() を呼び出す。
    FILE *fp2 = cplat_fopen_temp("ptr", "wb", path2, sizeof(path2),
                                 nullptr); // [手順] - 2 回目の cplat_fopen_temp() を呼び出す。
    FILE *fp3 = cplat_fopen_temp("ptr", "wb", path3, sizeof(path3),
                                 nullptr); // [手順] - 3 回目の cplat_fopen_temp() を呼び出す。
    FILE *fp4 = cplat_fopen_temp("ptr", "wb", path4, sizeof(path4),
                                 nullptr); // [手順] - 4 回目の cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(kStream, fp1); // [確認_正常系] - 1 回目の cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_EQ(kStream, fp2); // [確認_正常系] - 2 回目の cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_EQ(kStream, fp3); // [確認_正常系] - 3 回目の cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_EQ(kStream, fp4); // [確認_正常系] - 4 回目の cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_STREQ("/tmp/ptrAAAAAA", path1); // [確認_正常系] - path1 が "/tmp/ptrAAAAAA" であること。
    EXPECT_STREQ("/tmp/ptrBBBBBB", path2); // [確認_正常系] - path2 が "/tmp/ptrBBBBBB" であること。
    EXPECT_STREQ("/tmp/ptrCCCCCC", path3); // [確認_正常系] - path3 が "/tmp/ptrCCCCCC" であること。
    EXPECT_STREQ("/tmp/ptrDDDDDD", path4); // [確認_正常系] - path4 が "/tmp/ptrDDDDDD" であること。
}

// prefix がファイル名 (basename) に含まれることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, prefix_is_part_of_basename)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、パスを "/tmp/abcAAAAAA" に書き換えてセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/abcAAAAAA"); });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).WillOnce(Return(kStream));

    // Act
    FILE *fp = cplat_fopen_temp("abc", "wb", path, sizeof(path),
                                nullptr); // [手順] - prefix "abc" で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(kStream, fp); // [確認_正常系] - cplat_fopen_temp() の戻り値が kStream であること。
    // [確認_正常系] - path が "/tmp/abcAAAAAA" であること。(basename に prefix "abc" が含まれることの確認)
    EXPECT_STREQ("/tmp/abcAAAAAA", path);
}

// prefix が NULL でも受理されることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, null_prefix_is_accepted)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、既定 prefix のパスを書き込んでセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/cu_AAAAAA"); });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).WillOnce(Return(kStream));

    // Act
    FILE *fp = cplat_fopen_temp(nullptr, "wb", path, sizeof(path),
                                nullptr); // [手順] - prefix に nullptr を渡して cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(kStream, fp); // [確認_正常系] - prefix が nullptr の cplat_fopen_temp() の戻り値が kStream であること。
    // [確認_正常系] - path が "/tmp/cu_AAAAAA" であること。(既定の prefix "cu_" を含むことの確認)
    EXPECT_STREQ("/tmp/cu_AAAAAA", path);
}

// 3 文字を超える prefix が先頭 3 文字に切り詰められることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, prefix_longer_than_three_chars_is_truncated)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、先頭 3 文字の prefix を含むパスを書き込んでセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/abcAAAAAA"); });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).WillOnce(Return(kStream));

    // Act
    FILE *fp = cplat_fopen_temp("abcd", "wb", path, sizeof(path),
                                nullptr); // [手順] - 4 文字の prefix "abcd" で cplat_fopen_temp() を呼び出す。

    // Assert
    // [確認_正常系] - 4 文字以上の prefix でも cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_EQ(kStream, fp);
    // [確認_正常系] - path が "/tmp/abcAAAAAA" であること。(prefix が先頭 3 文字 "abc" に切り詰められたことの確認)
    EXPECT_STREQ("/tmp/abcAAAAAA", path);
}

// prefix が空文字列の場合に、NULL と同じく既定の接頭辞 "cu_" を使うことの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, empty_prefix_uses_default_prefix)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。
    std::string template_path;          // [状態] - mkostemp() が受け取ったテンプレートの記録先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、受け取ったテンプレートを記録し、パスを書き込んでセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce(
            [&template_path](const char *, int, const char *, char *tmpl, int)
            {
                template_path = tmpl;
                return resolve_mkostemp(tmpl, "/tmp/cu_AAAAAA");
            });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).WillOnce(Return(kStream));

    // Act
    FILE *fp = cplat_fopen_temp("", "wb", path, sizeof(path),
                                nullptr); // [手順] - prefix に空文字列を渡して cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(kStream, fp); // [確認_正常系] - cplat_fopen_temp() の戻り値が kStream であること。
    // [確認_正常系] - テンプレートが "/tmp/cu_XXXXXX" であること。(既定の prefix "cu_" を使うことの確認)
    EXPECT_EQ("/tmp/cu_XXXXXX", template_path);
}

// UTF-8 の prefix を、文字の境界で先頭 3 文字に切り詰めることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, utf8_prefix_is_truncated_at_char_boundary)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};      // [状態] - パスの受け取り先バッファーを用意する。
    std::vector<std::string> template_paths; // [状態] - mkostemp() が受け取ったテンプレートの記録先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - mkostemp() が path、O_CLOEXEC を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、受け取ったテンプレートを記録し、センチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .Times(2)
        .WillRepeatedly(
            [&template_paths](const char *, int, const char *, char *tmpl, int)
            {
                template_paths.push_back(tmpl);
                return kFakeFd;
            });
    // [Pre-Assert確認_正常系] - fdopen() が kFakeFd、"wb" と等しい文字列を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、センチネル ストリームを返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("wb"))).Times(2).WillRepeatedly(Return(kStream));

    // Act
    // [手順] - 3 [byte] の文字 4 つの prefix "あいうえ" で cplat_fopen_temp() を呼び出す。
    FILE *fp_kana =
        cplat_fopen_temp("\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86\xE3\x81\x88", "wb", path, sizeof(path), nullptr);
    // [手順] - 1、2、4 [byte] の文字が混在する prefix "a\u00E9\U0001D11Eb" で cplat_fopen_temp() を呼び出す。
    FILE *fp_mixed = cplat_fopen_temp("a\xC3\xA9\xF0\x9D\x84\x9E"
                                      "b",
                                      "wb", path, sizeof(path), nullptr);

    // Assert
    EXPECT_EQ(kStream, fp_kana);  // [確認_正常系] - "あいうえ" の cplat_fopen_temp() の戻り値が kStream であること。
    EXPECT_EQ(kStream, fp_mixed); // [確認_正常系] - 混在の cplat_fopen_temp() の戻り値が kStream であること。
    ASSERT_EQ(2U, template_paths.size()); // [確認_正常系] - テンプレートが 2 件記録されていること。
    // [確認_正常系] - 1 件目のテンプレートが "/tmp/あいうXXXXXX" であること。(文字の途中で切らないことの確認)
    EXPECT_EQ("/tmp/\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86XXXXXX", template_paths[0]);
    // [確認_正常系] - 2 件目のテンプレートが "/tmp/a\u00E9\U0001D11EXXXXXX" であること。(4 [byte] の文字を 1 文字と数えることの確認)
    EXPECT_EQ("/tmp/a\xC3\xA9\xF0\x9D\x84\x9EXXXXXX", template_paths[1]);
}

// prefix が不正な UTF-8 の場合に、一時ファイルを作らず NULL を返し、EILSEQ を記録することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, invalid_utf8_prefix_returns_invalid_encoding)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {}; // [状態] - パスの受け取り先バッファーを用意する。
    cplat_error detail_cont;            // [状態] - 後続バイトだけの prefix の詳細エラーの受け取り先を用意する。
    cplat_error detail_short;           // [状態] - 後続バイトが足りない prefix の詳細エラーの受け取り先を用意する。
    cplat_error detail_tail;            // [状態] - 4 文字目が不正な prefix の詳細エラーの受け取り先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - mkostemp() が呼び出されないこと。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - fdopen() が呼び出されないこと。

    // Act
    // [手順] - 後続バイトだけが 4 つ並ぶ prefix で cplat_fopen_temp() を呼び出す。
    FILE *fp_cont = cplat_fopen_temp("\x80\x80\x80\x80", "wb", path, sizeof(path), &detail_cont);
    // [手順] - 後続バイトが足りない 3 [byte] の文字の後に "abc" が続く prefix で cplat_fopen_temp() を呼び出す。
    FILE *fp_short = cplat_fopen_temp("\xE3\x81"
                                      "abc",
                                      "wb", path, sizeof(path), &detail_short);
    // [手順] - 先頭 3 文字 "abc" の後に、後続バイトのない 2 [byte] の先頭バイトが続く prefix で cplat_fopen_temp() を呼び出す。
    FILE *fp_tail = cplat_fopen_temp("abc\xC3", "wb", path, sizeof(path), &detail_tail);

    // Assert
    EXPECT_EQ(nullptr, fp_cont); // [確認_異常系] - 後続バイトだけの prefix の戻り値が nullptr であること。
    // [確認_異常系] - 後続バイトだけの prefix の detail の errno が EILSEQ であること。
    EXPECT_EQ(EILSEQ, cplat_error_get_errno(&detail_cont));
    // [確認_異常系] - 後続バイトだけの prefix の detail の結果コードが CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, cplat_error_to_result(&detail_cont));
    EXPECT_EQ(nullptr, fp_short); // [確認_異常系] - 後続バイトが足りない prefix の戻り値が nullptr であること。
    // [確認_異常系] - 後続バイトが足りない prefix の detail の errno が EILSEQ であること。
    EXPECT_EQ(EILSEQ, cplat_error_get_errno(&detail_short));
    // [確認_異常系] - 後続バイトが足りない prefix の detail の結果コードが CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, cplat_error_to_result(&detail_short));
    // [確認_異常系] - 4 文字目が不正な prefix の戻り値が nullptr であること。(切り詰める前の全体を検査することの確認)
    EXPECT_EQ(nullptr, fp_tail);
    // [確認_異常系] - 4 文字目が不正な prefix の detail の errno が EILSEQ であること。
    EXPECT_EQ(EILSEQ, cplat_error_get_errno(&detail_tail));
    // [確認_異常系] - 4 文字目が不正な prefix の detail の結果コードが CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, cplat_error_to_result(&detail_tail));
}
#endif /* PLATFORM_LINUX */

// modes が NULL の場合に EINVAL で失敗することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, null_modes_returns_einval)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。
    cplat_error last_error;

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp("ptr", nullptr, path, sizeof(path),
                                &err); // [手順] - modes に nullptr を渡して cplat_fopen_temp() を呼び出す。
    cplat_error_get_last(
        &last_error); // [手順] - TLS に記録された詳細エラーの格納先として last_error を指定して cplat_error_get_last() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - CPLAT_CAUSE_INVALID_ARGUMENT に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&err, CPLAT_CAUSE_INVALID_ARGUMENT));
    // [確認_異常系] - cplat_error_is_set() の戻り値が 1 であること。(TLS に詳細エラーが記録されたことの確認)
    EXPECT_EQ(1, cplat_error_is_set(&last_error));
}

// path_out が NULL の場合に EINVAL で失敗することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, null_path_out_returns_einval)
{
    // Arrange
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", nullptr, 0u,
                                &err); // [手順] - path_out に nullptr を渡して cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - CPLAT_CAUSE_INVALID_ARGUMENT に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&err, CPLAT_CAUSE_INVALID_ARGUMENT));
}

// path_size が 0 の場合に EINVAL で失敗することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, zero_path_size_returns_einval)
{
    // Arrange
    char path[1] = {'x'};
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, 0u,
                                &err); // [手順] - path_size に 0 を渡して cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - CPLAT_CAUSE_INVALID_ARGUMENT に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&err, CPLAT_CAUSE_INVALID_ARGUMENT));
}

#if defined(PLATFORM_LINUX)
// path_size が必要長未満の場合に ENAMETOOLONG で失敗することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, path_size_too_small_returns_enametoolong)
{
    // Arrange
    /* "<dir>/<prefix>XXXXXX" + NUL に満たない長さ */
    char path[4] = {}; // [状態] - 必要長に満たない 4 バイトのバッファーを用意する。
    cplat_error err;   // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                &err); // [手順] - path_size に 4 を渡して cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - CPLAT_CAUSE_NAME_TOO_LONG に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&err, CPLAT_CAUSE_NAME_TOO_LONG));
}

// TMPDIR の取得結果がバッファーに収まらない場合に失敗することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, tmpdir_buffer_too_small_returns_enametoolong)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_getenv() が "TMPDIR" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_getenv() から CPLAT_ERR_BUFFER_TOO_SMALL を返す。
    EXPECT_CALL(mock_cplat_, cplat_getenv(StrEq("TMPDIR"), _, _, _, _)).WillOnce(Return(CPLAT_ERR_BUFFER_TOO_SMALL));

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                &err); // [手順] - バッファー不足を返す TMPDIR の状態で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - CPLAT_CAUSE_NAME_TOO_LONG に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&err, CPLAT_CAUSE_NAME_TOO_LONG));
}

// mkostemp の失敗が詳細エラーへ記録されることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, mkostemp_failure_reports_errno)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、errno に ENOENT を設定して -1 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce(
            [](const char *, int, const char *, char *, int)
            {
                errno = ENOENT;
                return -1;
            });

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                &err); // [手順] - mkostemp() が失敗する状態で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が ENOENT であること。
    EXPECT_EQ(ENOENT, cplat_error_get_errno(&err));
}

// fdopen の失敗が詳細エラーへ記録され、一時ファイルが削除されることの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, invalid_modes_reports_fdopen_error)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - mkostemp() が path、O_CLOEXEC を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - mkostemp() から、パスを書き込んでセンチネル記述子 7 を返す。
    EXPECT_CALL(mock_unistd_, mkostemp(_, _, _, path, O_CLOEXEC))
        .WillOnce([](const char *, int, const char *, char *tmpl, int)
                  { return resolve_mkostemp(tmpl, "/tmp/ptrAAAAAA"); });
    // [Pre-Assert確認_異常系] - fdopen() が kFakeFd、"q" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fdopen() から、errno に EINVAL を設定して nullptr を返す。
    EXPECT_CALL(mock_stdio_, fdopen(_, _, _, kFakeFd, StrEq("q")))
        .WillOnce(
            [](const char *, int, const char *, int, const char *)
            {
                errno = EINVAL;
                return static_cast<FILE *>(nullptr);
            });
    // [Pre-Assert確認_異常系] - fdopen() の失敗後に close() が kFakeFd を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(mock_unistd_, close(_, _, _, kFakeFd)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系] - fdopen() の失敗後に unlink() が "/tmp/ptrAAAAAA" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - unlink() から 0 を返す。
    EXPECT_CALL(mock_unistd_, unlink(_, _, _, StrEq("/tmp/ptrAAAAAA"))).WillOnce(Return(0));

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "q", path, sizeof(path),
                                &err); // [手順] - 不正なモードを指定して cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - cplat_error_get_errno() の戻り値が EINVAL であること。
    EXPECT_EQ(EINVAL, cplat_error_get_errno(&err));
}

// 一時ファイルのパス整形に失敗した場合に ENAMETOOLONG で失敗することの確認
// [サブ手順参照 名前=stdioTempTest.SetUp]
TEST_F(stdioTempTest, path_formatting_failure_returns_enametoolong)
{
    // Arrange
    char path[PLATFORM_PATH_SIZE] = {};
    cplat_error err; // [状態] - 詳細エラーの受け取り先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_snprintf() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_snprintf() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_snprintf(_, _, _)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                &err); // [手順] - パス整形が失敗する状態で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ((FILE *)nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - CPLAT_CAUSE_NAME_TOO_LONG に対する cplat_error_is() の戻り値が 1 であること。
    EXPECT_EQ(1, cplat_error_is(&err, CPLAT_CAUSE_NAME_TOO_LONG));
}
#elif defined(PLATFORM_WINDOWS)

namespace
{

// 一時ディレクトリの取得の差し替えで返すパス。テストごとに設定する。
std::wstring g_temp_dir;

DWORD WINAPI stdio_temp_resolver_failing(DWORD, LPWSTR)
{
    SetLastError(ERROR_ACCESS_DENIED);
    return 0U;
}

DWORD WINAPI stdio_temp_resolver_from_global(DWORD buffer_capacity, LPWSTR buffer)
{
    const DWORD len = static_cast<DWORD>(g_temp_dir.size());
    if (buffer != nullptr && buffer_capacity > len)
    {
        std::memcpy(buffer, g_temp_dir.c_str(), (g_temp_dir.size() + 1U) * sizeof(wchar_t));
    }
    return len;
}

} // namespace

// 内部の一時ディレクトリの取得が失敗した場合に NULL を返し、詳細エラーを記録することの確認
TEST_F(stdioTempTest, internal_temp_dir_failure_returns_null)
{
    // Arrange
    char path[PLATFORM_PATH_UTF8_SIZE] = {};
    cplat_error detail;
    cplat_internal_temp_dir_set_resolver_for_test(
        stdio_temp_resolver_failing); // [状態] - 一時ディレクトリの取得が ERROR_ACCESS_DENIED で失敗するように差し替える。

    // Pre-Assert

    // Act
    FILE *fp =
        cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                         &detail); // [手順] - 一時ディレクトリの取得が失敗する状態で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - detail のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, cplat_error_get_domain(&detail));
    // [確認_異常系] - detail の Win32 エラーが ERROR_ACCESS_DENIED であること。
    EXPECT_EQ((unsigned long)ERROR_ACCESS_DENIED, cplat_error_get_windows_error(&detail));

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// prefix が NULL の場合に、既定の接頭辞 "cu_" の一時ファイルを一時ディレクトリの直下に作り、
// 区切りを '/' にした UTF-8 のパスを path_out へ返すことの確認
TEST_F(stdioTempTest, reports_path_with_default_prefix_under_temp_dir)
{
    // Arrange
    TempWorkDir work(0U);             // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(work.dir().empty()); // [状態確認] - work.dir() が空でないこと。
    g_temp_dir = work.dir() + L"\\";  // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(stdio_temp_resolver_from_global);
    char path[PLATFORM_PATH_UTF8_SIZE] = {};
    int close_result = -1;
    BOOL deleted = FALSE;

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp(nullptr, "wb", path, sizeof(path),
                                nullptr); // [手順] - prefix に nullptr を渡して cplat_fopen_temp() を呼び出す。
    if (fp != nullptr)
    {
        close_result = std::fclose(fp);                                   // [手順] - ストリームを閉じる。
        deleted = DeleteFileW(utf8_path_to_backslash_wide(path).c_str()); // [手順] - 作成されたファイルを削除する。
    }

    // Assert
    EXPECT_NE(nullptr, fp); // [確認_正常系] - cplat_fopen_temp() の戻り値が nullptr 以外であること。
    // [確認_正常系] - path が、区切りを '/' にした作業用のディレクトリの直下の "cu_" + 16 進 16 文字 + ".tmp" であること。
    EXPECT_TRUE(is_temp_file_path(path, to_utf8_with_slashes(work.dir()), "cu_"));
    EXPECT_EQ(0, close_result); // [確認_正常系] - fclose() の戻り値が 0 であること。
    EXPECT_NE(FALSE, deleted);  // [確認_正常系] - 作成されたファイルを削除できたこと。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// UTF-8 の prefix を UTF-16 へ変換し、サロゲート ペアを 1 文字として先頭 3 文字を採用することの確認
TEST_F(stdioTempTest, utf8_prefix_is_converted_and_truncated_to_three_chars)
{
    // Arrange
    TempWorkDir work(0U);             // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(work.dir().empty()); // [状態確認] - work.dir() が空でないこと。
    g_temp_dir = work.dir() + L"\\";  // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(stdio_temp_resolver_from_global);
    char kana_path[PLATFORM_PATH_UTF8_SIZE] = {};
    char clef_path[PLATFORM_PATH_UTF8_SIZE] = {};
    int kana_close = -1;
    int clef_close = -1;
    BOOL kana_deleted = FALSE;
    BOOL clef_deleted = FALSE;

    // Pre-Assert

    // Act
    // [手順] - prefix "あいうえ" で cplat_fopen_temp() を呼び出す。
    FILE *kana_fp = cplat_fopen_temp("\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86\xE3\x81\x88", "wb", kana_path,
                                     sizeof(kana_path), nullptr);
    if (kana_fp != nullptr)
    {
        kana_close = std::fclose(kana_fp); // [手順] - ストリームを閉じる。
        // [手順] - 作成されたファイルを削除する。
        kana_deleted = DeleteFileW(utf8_path_to_backslash_wide(kana_path).c_str());
    }
    // [手順] - サロゲート ペアで表す文字 U+1D11E を 4 つ並べた prefix で cplat_fopen_temp() を呼び出す。
    FILE *clef_fp = cplat_fopen_temp("\xF0\x9D\x84\x9E\xF0\x9D\x84\x9E\xF0\x9D\x84\x9E\xF0\x9D\x84\x9E", "wb",
                                     clef_path, sizeof(clef_path), nullptr);
    if (clef_fp != nullptr)
    {
        clef_close = std::fclose(clef_fp); // [手順] - ストリームを閉じる。
        // [手順] - 作成されたファイルを削除する。
        clef_deleted = DeleteFileW(utf8_path_to_backslash_wide(clef_path).c_str());
    }

    // Assert
    EXPECT_NE(nullptr, kana_fp); // [確認_正常系] - "あいうえ" の cplat_fopen_temp() の戻り値が nullptr 以外であること。
    // [確認_正常系] - kana_path が、作業用のディレクトリの直下の "あいう" + 16 進 16 文字 + ".tmp" であること。
    EXPECT_TRUE(is_temp_file_path(kana_path, to_utf8_with_slashes(work.dir()), "\xE3\x81\x82\xE3\x81\x84\xE3\x81\x86"));
    EXPECT_EQ(0, kana_close);       // [確認_正常系] - 1 つ目の fclose() の戻り値が 0 であること。
    EXPECT_NE(FALSE, kana_deleted); // [確認_正常系] - 1 つ目のファイルを削除できたこと。
    EXPECT_NE(nullptr, clef_fp);    // [確認_正常系] - U+1D11E の cplat_fopen_temp() の戻り値が nullptr 以外であること。
    // [確認_正常系] - clef_path が、U+1D11E を 3 つ並べた接頭辞 + 16 進 16 文字 + ".tmp" であること。
    EXPECT_TRUE(is_temp_file_path(clef_path, to_utf8_with_slashes(work.dir()),
                                  "\xF0\x9D\x84\x9E\xF0\x9D\x84\x9E\xF0\x9D\x84\x9E"));
    EXPECT_EQ(0, clef_close);       // [確認_正常系] - 2 つ目の fclose() の戻り値が 0 であること。
    EXPECT_NE(FALSE, clef_deleted); // [確認_正常系] - 2 つ目のファイルを削除できたこと。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// prefix が不正な UTF-8 の場合に、ファイルを作らず NULL を返し、EILSEQ を記録することの確認
TEST_F(stdioTempTest, invalid_utf8_prefix_returns_invalid_encoding)
{
    // Arrange
    TempWorkDir work(0U);             // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(work.dir().empty()); // [状態確認] - work.dir() が空でないこと。
    g_temp_dir = work.dir() + L"\\";  // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(stdio_temp_resolver_from_global);
    char path[PLATFORM_PATH_UTF8_SIZE] = {};
    cplat_error detail;

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp("\xC3\x28", "wb", path, sizeof(path),
                                &detail); // [手順] - 不正な UTF-8 の prefix で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    EXPECT_EQ(EILSEQ, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EILSEQ であること。
    // [確認_異常系] - detail の結果コードが CPLAT_ERR_INVALID_ENCODING であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ENCODING, cplat_error_to_result(&detail));
    EXPECT_TRUE(work.is_empty()); // [確認_異常系] - 一時ファイルが作成されていないこと。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// path_out が変換結果に足りない場合に、作成した一時ファイルを削除して NULL を返すことの確認
TEST_F(stdioTempTest, small_path_out_deletes_created_file)
{
    // Arrange
    TempWorkDir work(0U);             // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(work.dir().empty()); // [状態確認] - work.dir() が空でないこと。
    g_temp_dir = work.dir() + L"\\";  // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(stdio_temp_resolver_from_global);
    char path[8] = {};
    cplat_error detail;

    // Pre-Assert

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                &detail); // [手順] - 8 バイトの path_out で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    // [確認_異常系] - cplat_error_is_set() の戻り値が 1 であること。(detail に詳細が記録されたことの確認)
    EXPECT_EQ(1, cplat_error_is_set(&detail));
    EXPECT_TRUE(work.is_empty()); // [確認_異常系] - 作成された一時ファイルが削除されていること。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

// _wfsopen が失敗した場合に、作成した一時ファイルを削除し、その errno で失敗を返すことの確認
TEST_F(stdioTempTest, wfsopen_failure_deletes_created_file)
{
    // Arrange
    NiceMock<Mock_stdio> mock_stdio;
    TempWorkDir work(0U);             // [状態] - 実在の一時ディレクトリの配下に、作業用のディレクトリを作成する。
    ASSERT_FALSE(work.dir().empty()); // [状態確認] - work.dir() が空でないこと。
    g_temp_dir = work.dir() + L"\\";  // [状態] - 一時ディレクトリを、作業用のディレクトリとする。
    cplat_internal_temp_dir_set_resolver_for_test(stdio_temp_resolver_from_global);
    char path[PLATFORM_PATH_UTF8_SIZE] = {};
    cplat_error detail;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - _wfsopen() が 1 回呼び出されること。
    // [Pre-Assert手順] - _wfsopen() から、errno に EACCES を設定して nullptr を返す。
    EXPECT_CALL(mock_stdio, _wfsopen(_, _, _, _, _, _))
        .WillOnce(
            [](const char *, const int, const char *, const wchar_t *, const wchar_t *, int) -> FILE *
            {
                errno = EACCES;
                return nullptr;
            });

    // Act
    FILE *fp = cplat_fopen_temp("ptr", "wb", path, sizeof(path),
                                &detail); // [手順] - _wfsopen() が失敗する状態で cplat_fopen_temp() を呼び出す。

    // Assert
    EXPECT_EQ(nullptr, fp); // [確認_異常系] - cplat_fopen_temp() の戻り値が nullptr であること。
    EXPECT_EQ(EACCES, cplat_error_get_errno(&detail)); // [確認_異常系] - detail の errno が EACCES であること。
    EXPECT_TRUE(work.is_empty());                      // [確認_異常系] - 作成された一時ファイルが削除されていること。

    // Cleanup
    cplat_internal_temp_dir_set_resolver_for_test(nullptr);
}

#endif /* PLATFORM_ */
