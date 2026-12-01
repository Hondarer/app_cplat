#include <testfw.h>
#include <mock_stdio.h>
#include <mock_cplat.h>
#include "compress-cli.h"

#include <cerrno>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <cstring>

using testing::_;
using testing::DoAll;
using testing::DoDefault;
using testing::HasSubstr;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

namespace
{

const uint8_t kPlainInput[] = {'a', 'b', 'c', 'd', 'e', 'f'};
const uint8_t kCompressedPayload[] = {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x78, 0x9c, 0x4b};
const uint8_t kDecompressedOutput[] = {'A', 'B', 'C', 'D', 'E', 'F'};
const int64_t kMaxUncompressedSize = (int64_t)UINT32_MAX;

static int return_full_path(char *path_out, size_t path_size, cplat_error *detail_out, const char *text)
{
    size_t len;

    cplat_error_clear(detail_out);

    if (path_out == nullptr || text == nullptr)
    {
        return -1;
    }

    len = std::strlen(text);
    if (len + 1u > path_size)
    {
        return -1;
    }

    std::memcpy(path_out, text, len + 1u);
    return 0;
}

// [サブ手順 名前=compress_cliTest.write_real_file]
// 実ファイルを作成し、平文データ 6 byte を書き込む。
static void write_real_file(const char *path)
{
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char *>(kPlainInput), sizeof(kPlainInput));
    stream.close();
    ASSERT_FALSE(stream.fail());
    // [状態確認] - 平文データ 6 byte の実ファイルを作成できること。
}
// [サブ手順終了]

// 実ファイルの内容を読み込んで返す。ファイルを開けない場合は空を返す。
static std::string read_real_file(const char *path)
{
    std::ifstream stream(path, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

} // namespace

class compress_cliTest : public Test
{
  protected:
    NiceMock<Mock_stdio> mock_stdio_;
    NiceMock<Mock_cplat> mock_cplat_;
};

// 未対応オプション指定時に main() が失敗終了することの確認
TEST_F(compress_cliTest, main_rejects_unknown_option)
{
    // Arrange
    const char *argv[] = {
        "compress-cli", "--unknown", "input.bin",
        "output.bin"}; // [状態] - main() に与える引数を未対応オプション "--unknown" を含む 4 つとする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。

    // Act
    int rc = __real_main(4, (char **)&argv); // [手順] - 未対応オプションを含む引数を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// help オプション指定時に usage を表示して正常終了することの確認
TEST_F(compress_cliTest, main_prints_usage_on_help)
{
    // Arrange
    const char *argv[] = {"compress-cli", "--help"}; // [状態] - main() に与える引数を "--help" のみとする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。

    // Act
    int rc = __real_main(2, (char **)&argv); // [手順] - --help を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS,
              rc); // [確認_正常系] - 必須位置引数がない場合も __real_main() の戻り値が EXIT_SUCCESS であること。
}

// 入力と出力が同じ実体を指すと判定された場合に、パスの正規化とファイルのオープンへ進まず失敗終了することの確認
TEST_F(compress_cliTest, main_rejects_same_file_detected_by_identity)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {
        "compress-cli", "--compress", "./data.bin",
        "subdir/../data.bin"}; // [状態] - 入出力パスを正規化すると同一になる "./data.bin" と "subdir/../data.bin" とする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("./data.bin"), StrEq("subdir/../data.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(1),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_異常系] - cplat_path_is_same_file() が "./data.bin" と等しい文字列、"subdir/../data.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 1 (同じ実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_path_get_full() が呼び出されないこと。(同じファイルを検出した後はパスの正規化へ進まないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_fopen() が呼び出されないこと。(同じファイルを検出した後はファイルを開かないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("同じファイル")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "同じファイル" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - 正規化すると同一になる入出力パスを指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 圧縮入力が非圧縮データの上限を超える場合に内容を読み込まず失敗終了することの確認
TEST_F(compress_cliTest, main_rejects_compress_input_over_size_limit_before_reading)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--compress", "input.bin",
                          "output.bin"}; // [状態] - 圧縮モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x1000;

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return(kMaxUncompressedSize +
                         1)); // [Pre-Assert確認_異常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして上限より 1 byte 大きい値を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .Times(
            0); // [Pre-Assert確認_異常系] - input_file、0、SEEK_SET を指定した cplat_fseek() の呼び出しがないこと。(サイズ上限を超えた後は入力ファイルの先頭へ戻さないことの確認)
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - fread() が呼び出されないこと。(上限超過時は入力ファイルの内容を読み込まないことの確認)
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - 上限超過時に fclose() が input_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_compress(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_compress() が呼び出されないこと。(サイズ上限を超えた後は圧縮処理へ進まないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("上限サイズ")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "上限サイズ" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - 上限より大きい入力ファイルの圧縮を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 圧縮モードで入力が読み込まれ圧縮結果が出力ファイルへ書き込まれることの確認
TEST_F(compress_cliTest, main_compresses_input_and_writes_output)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--compress", "input.bin",
                          "output.bin"}; // [状態] - 圧縮モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x1010;
    FILE *output_file = (FILE *)(uintptr_t)0x2020;

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            kPlainInput))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                            // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 6 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(kPlainInput), input_file))
        .WillOnce(
            [](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, kPlainInput, sizeof(kPlainInput));
                return count;
            }); // [Pre-Assert確認_正常系] - fread() が 1u、sizeof(kPlainInput)、input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで平文データ 6 byte を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - fclose() が input_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_compress(_, _, _, sizeof(kPlainInput)))
        .WillOnce(
            [](uint8_t *dst, size_t *dst_len, const uint8_t *src, size_t)
            {
                EXPECT_EQ(
                    0,
                    std::memcmp(
                        src, kPlainInput,
                        sizeof(
                            kPlainInput))); // [Pre-Assert確認_正常系] - std::memcmp() の戻り値が 0 であること。(圧縮 API に読み込んだ平文データがそのまま渡ることの確認)
                EXPECT_GE(*dst_len, sizeof(kCompressedPayload));
                // [Pre-Assert確認_正常系] - *dst_len が sizeof(kCompressedPayload) 以上であること。
                std::memcpy(dst, kCompressedPayload, sizeof(kCompressedPayload));
                *dst_len = sizeof(kCompressedPayload);
                return 0;
            }); // [Pre-Assert確認_正常系] - cplat_compress() が sizeof(kPlainInput) を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_compress() から、圧縮済みデータ 7 byte を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/output.bin"), StrEq("wb"), _))
        .WillOnce(Return(
            output_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/output.bin" と等しい文字列、"wb" と等しい文字列を指定して 1 回呼び出されること。
                           // [Pre-Assert手順] - cplat_fopen() から出力ファイルのハンドルを返す。
    EXPECT_CALL(mock_stdio_, fwrite(_, _, _, _, 1u, sizeof(kCompressedPayload), output_file))
        .WillOnce(
            [](const char *, const int, const char *, const void *ptr, size_t, size_t count, FILE *)
            {
                EXPECT_EQ(
                    0,
                    std::memcmp(
                        ptr, kCompressedPayload,
                        sizeof(
                            kCompressedPayload))); // [Pre-Assert確認_正常系] - std::memcmp() の戻り値が 0 であること。(出力ファイルへ圧縮済みデータが書き込まれることの確認)
                return count;
            }); // [Pre-Assert確認_正常系] - fwrite() が 1u、sizeof(kCompressedPayload)、output_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fwrite() から、圧縮済みデータの書き込みで要求された件数 (count) を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, output_file))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - fclose() が output_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - fclose() から、出力ファイルに対して 0 を返す。

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - 圧縮モードで入力と出力を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}

// 展開時にヘッダーの元サイズが 0 の入力が拒否されることの確認
TEST_F(compress_cliTest, main_rejects_decompress_input_when_original_size_is_zero)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x3030;
    const uint8_t invalid_input[] = {
        0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x10}; // [状態] - ヘッダーの元サイズが 0 byte の不正入力 9 byte を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            invalid_input))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 9 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(invalid_input), input_file))
        .WillOnce(
            [&](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, invalid_input, sizeof(invalid_input));
                return count;
            }); // [Pre-Assert確認_異常系] - fread() が 1u、sizeof(invalid_input)、input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで不正入力 9 byte を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - ヘッダー不正時に fclose() が input_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_decompress() が呼び出されないこと。(ヘッダーが不正な後は展開処理へ進まないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("ヘッダーの元サイズ")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "ヘッダーの元サイズ" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc,
        (char *
             *)&argv); // [手順] - 元サイズが 0 byte のヘッダーを持つ入力ファイルの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 展開時にヘッダーの元サイズが上限を超える入力がバッファー確保前に拒否されることの確認
TEST_F(compress_cliTest, main_rejects_decompress_input_when_original_size_exceeds_limit)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x3034;
    const uint8_t invalid_input[] = {
        0x00, 0x00, 0x00, 0x01, 0x00,
        0x00, 0x00, 0x00, 0x10}; // [状態] - ヘッダーの元サイズが 4 GiB の不正入力 9 byte を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            invalid_input))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 9 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(invalid_input), input_file))
        .WillOnce(
            [&](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, invalid_input, sizeof(invalid_input));
                return count;
            }); // [Pre-Assert確認_異常系] - fread() が 1u、sizeof(invalid_input)、input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで元サイズが上限を超える入力 9 byte を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - 元サイズの上限超過時に fclose() が input_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_decompress() が呼び出されないこと。(元サイズが上限を超えた後は展開処理へ進まないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/output.bin"), StrEq("wb"), _))
        .Times(
            0); // [Pre-Assert確認_異常系] - "/tmp/output.bin" と等しい文字列、"wb" と等しい文字列を指定した cplat_fopen() の呼び出しがないこと。(元サイズの上限超過時は出力ファイルを開かないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("上限を超えています")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "上限を超えています" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc,
        (char *
             *)&argv); // [手順] - 元サイズが 4 GiB のヘッダーを持つ入力ファイルの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 展開時にヘッダーの元サイズが上限ちょうどの入力がバッファー確保へ進み失敗することの確認
TEST_F(compress_cliTest, main_rejects_decompress_when_max_original_size_allocation_fails)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x3031;
    const uint8_t max_size_input[] = {
        0x00, 0x00, 0x00, 0x00, 0xFF,
        0xFF, 0xFF, 0xFF, 0x10}; // [状態] - ヘッダーの元サイズが UINT32_MAX の入力 9 byte を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            max_size_input))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                               // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 9 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(max_size_input), input_file))
        .WillOnce(
            [&](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, max_size_input, sizeof(max_size_input));
                return count;
            }); // [Pre-Assert確認_異常系] - fread() が 1u、sizeof(max_size_input), input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで元サイズが UINT32_MAX の入力 9 byte を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - バッファー確保失敗時に fclose() が input_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(
            [](size_t size)
            {
                EXPECT_EQ(
                    (size_t)UINT32_MAX,
                    size); // [Pre-Assert確認_異常系] - size が UINT32_MAX であること。(展開バッファー確保が UINT32_MAX byte で呼び出されることの確認)
                return nullptr;
            }); // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は入力バッファー用に製品 (prod) の処理へ委譲し、2 回目は nullptr を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_decompress() が呼び出されないこと。(展開バッファーの確保に失敗した後は展開処理へ進まないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/output.bin"), StrEq("wb"), _))
        .Times(
            0); // [Pre-Assert確認_異常系] - "/tmp/output.bin" と等しい文字列、"wb" と等しい文字列を指定した cplat_fopen() の呼び出しがないこと。(バッファー確保失敗時は出力ファイルを開かないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("展開バッファの確保に失敗")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "展開バッファの確保に失敗" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc,
        (char *
             *)&argv); // [手順] - 元サイズが UINT32_MAX のヘッダーを持つ入力ファイルの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 展開入力の生ファイルが上限サイズを超える場合に内容を読み込まず失敗終了することの確認
TEST_F(compress_cliTest, main_rejects_decompress_input_when_raw_file_exceeds_size_limit_before_reading)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x1000;

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return(kMaxUncompressedSize +
                         1)); // [Pre-Assert確認_異常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして上限より 1 byte 大きい値を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .Times(
            0); // [Pre-Assert確認_異常系] - input_file、0、SEEK_SET を指定した cplat_fseek() の呼び出しがないこと。(サイズ上限を超えた後は入力ファイルの先頭へ戻さないことの確認)
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - fread() が呼び出されないこと。(上限超過時は入力ファイルの内容を読み込まないことの確認)
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - 上限超過時に fclose() が input_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_decompress() が呼び出されないこと。(サイズ上限を超えた後は展開処理へ進まないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("上限サイズ")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "上限サイズ" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - 上限サイズを超える入力ファイルの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 展開時にヘッダーの元サイズが 1 byte の入力を展開して出力できることの確認
TEST_F(compress_cliTest, main_decompresses_one_byte_input)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x3032;
    FILE *output_file = (FILE *)(uintptr_t)0x3033;
    const uint8_t compressed_input[] = {
        0x00, 0x00, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x01, 0x10}; // [状態] - ヘッダーの元サイズが 1 byte の圧縮入力 9 byte を用意する。
    const uint8_t decompressed_output[] = {'A'};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            compressed_input))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                                 // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 9 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(compressed_input), input_file))
        .WillOnce(
            [&](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, compressed_input, sizeof(compressed_input));
                return count;
            }); // [Pre-Assert確認_正常系] - fread() が 1u、sizeof(compressed_input)、input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで元サイズが 1 byte の圧縮入力を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - fclose() が input_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, sizeof(compressed_input)))
        .WillOnce(
            [&](uint8_t *dst, size_t *dst_len, const uint8_t *, size_t)
            {
                EXPECT_EQ(
                    (size_t)1u,
                    *dst_len); // [Pre-Assert確認_正常系] - *dst_len が 1u であること。(展開 API にヘッダー値 1 byte が出力サイズとして渡ることの確認)
                std::memcpy(dst, decompressed_output, sizeof(decompressed_output));
                *dst_len = sizeof(decompressed_output);
                return CPLAT_OK;
            }); // [Pre-Assert確認_正常系] - cplat_decompress() が sizeof(compressed_input) を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_decompress() から、展開済みデータ 1 byte を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/output.bin"), StrEq("wb"), _))
        .WillOnce(Return(
            output_file)); // [Pre-Assert確認_正常系] - 展開成功時は cplat_fopen() が "/tmp/output.bin" と等しい文字列、"wb" と等しい文字列を指定して 1 回呼び出されること。
                           // [Pre-Assert手順] - cplat_fopen() から出力ファイルのハンドルを返す。
    EXPECT_CALL(mock_stdio_, fwrite(_, _, _, _, 1u, sizeof(decompressed_output), output_file))
        .WillOnce(
            [&](const char *, const int, const char *, const void *ptr, size_t, size_t count, FILE *)
            {
                EXPECT_EQ(
                    0,
                    std::memcmp(
                        ptr, decompressed_output,
                        sizeof(
                            decompressed_output))); // [Pre-Assert確認_正常系] - std::memcmp() の戻り値が 0 であること。(展開済みデータ 1 byte が出力されることの確認)
                return count;
            }); // [Pre-Assert確認_正常系] - fwrite() が 1u、sizeof(decompressed_output)、output_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fwrite() から、展開済みデータの書き込みで要求された件数 (count) を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, output_file))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - fclose() が output_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - fclose() から、出力ファイルに対して 0 を返す。

    // Act
    int rc = __real_main(
        argc,
        (char *
             *)&argv); // [手順] - 元サイズが 1 byte のヘッダーを持つ入力ファイルの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
}

// 展開後サイズがヘッダー値と一致しない場合に出力せず失敗終了することの確認
TEST_F(compress_cliTest, main_rejects_decompress_output_when_size_mismatches_header)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x4040;

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            kCompressedPayload))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                                   // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 7 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(kCompressedPayload), input_file))
        .WillOnce(
            [](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, kCompressedPayload, sizeof(kCompressedPayload));
                return count;
            }); // [Pre-Assert確認_異常系] - fread() が 1u、sizeof(kCompressedPayload)、input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで圧縮済みデータ 7 byte を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - サイズ不一致時に fclose() が input_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, sizeof(kCompressedPayload)))
        .WillOnce(
            [](uint8_t *dst, size_t *dst_len, const uint8_t *, size_t)
            {
                EXPECT_EQ(
                    (size_t)6u,
                    *dst_len); // [Pre-Assert確認_正常系] - *dst_len が 6u であること。(展開 API にヘッダー値 6 byte が出力サイズとして渡ることの確認)
                std::memcpy(dst, kDecompressedOutput, sizeof(kDecompressedOutput));
                *dst_len = sizeof(kDecompressedOutput) - 1u;
                return 0;
            }); // [Pre-Assert確認_異常系] - cplat_decompress() が sizeof(kCompressedPayload) を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_decompress() から、展開後サイズをヘッダー値より 1 byte 少ない 5 byte に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/output.bin"), StrEq("wb"), _))
        .Times(
            0); // [Pre-Assert確認_異常系] - "/tmp/output.bin" と等しい文字列、"wb" と等しい文字列を指定した cplat_fopen() の呼び出しがないこと。(サイズ不一致時は出力ファイルを開かないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("展開後サイズがヘッダー値と一致")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "展開後サイズがヘッダー値と一致" を含む文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc,
        (char *
             *)&argv); // [手順] - ヘッダー値と異なるサイズに展開される入力ファイルの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// 出力の書き込みが失敗した場合に部分出力ファイルが削除されることの確認
TEST_F(compress_cliTest, main_removes_partial_output_when_write_fails)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--decompress", "input.bin",
                          "output.bin"}; // [状態] - 展開モードで入力 "input.bin"、出力 "output.bin" とする。
    FILE *input_file = (FILE *)(uintptr_t)0x5050;
    FILE *output_file = (FILE *)(uintptr_t)0x6060;

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<2>(0),
            Return(
                CPLAT_OK))); // [Pre-Assert確認_正常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、same_out に 0 (異なる実体) を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/input.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "input.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、入力パスの正規化結果として "/tmp/input.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .WillOnce(
            [](char *path_out, size_t path_size, cplat_error *detail_out, const char *)
            {
                return return_full_path(path_out, path_size, detail_out, "/tmp/output.bin");
            }); // [Pre-Assert確認_正常系] - cplat_path_get_full() が "output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_get_full() から、出力パスの正規化結果として "/tmp/output.bin" を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/input.bin"), StrEq("rb"), _))
        .WillOnce(Return(
            input_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/input.bin" と等しい文字列、"rb" と等しい文字列を指定して 1 回呼び出されること。
                          // [Pre-Assert手順] - cplat_fopen() から入力ファイルのハンドルを返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_END))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_END を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル末尾への移動として 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_ftell(input_file))
        .WillOnce(Return((int64_t)sizeof(
            kCompressedPayload))); // [Pre-Assert確認_正常系] - cplat_ftell() が input_file を指定して 1 回呼び出されること。
                                   // [Pre-Assert手順] - cplat_ftell() から入力ファイルのサイズとして 7 byte を返す。
    EXPECT_CALL(mock_cplat_, cplat_fseek(input_file, 0, SEEK_SET))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - cplat_fseek() が input_file、0、SEEK_SET を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_fseek() から入力ファイル先頭への移動として 0 を返す。
    EXPECT_CALL(mock_stdio_, fread(_, _, _, _, 1u, sizeof(kCompressedPayload), input_file))
        .WillOnce(
            [](const char *, const int, const char *, void *ptr, size_t, size_t count, FILE *)
            {
                std::memcpy(ptr, kCompressedPayload, sizeof(kCompressedPayload));
                return count;
            }); // [Pre-Assert確認_異常系] - fread() が 1u、sizeof(kCompressedPayload)、input_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fread() から、入力ファイルの読み込みで圧縮済みデータ 7 byte を出力引数に設定して要求された件数を返す。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, input_file))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - fclose() が input_file を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - fclose() から、入力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_decompress(_, _, _, sizeof(kCompressedPayload)))
        .WillOnce(
            [](uint8_t *dst, size_t *dst_len, const uint8_t *, size_t)
            {
                std::memcpy(dst, kDecompressedOutput, sizeof(kDecompressedOutput));
                *dst_len = sizeof(kDecompressedOutput);
                return 0;
            }); // [Pre-Assert確認_異常系] - cplat_decompress() が sizeof(kCompressedPayload) を指定して 1 回呼び出されること。
                // [Pre-Assert手順] - cplat_decompress() から、展開済みデータ 6 byte を出力引数に設定して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_fopen(StrEq("/tmp/output.bin"), StrEq("wb"), _))
        .WillOnce(Return(
            output_file)); // [Pre-Assert確認_正常系] - cplat_fopen() が "/tmp/output.bin" と等しい文字列、"wb" と等しい文字列を指定して 1 回呼び出されること。
                           // [Pre-Assert手順] - cplat_fopen() から出力ファイルのハンドルを返す。
    EXPECT_CALL(mock_stdio_, fwrite(_, _, _, _, 1u, sizeof(kDecompressedOutput), output_file))
        .WillOnce(Return(
            sizeof(kDecompressedOutput) -
            1u)); // [Pre-Assert確認_異常系] - fwrite() が 1u、sizeof(kDecompressedOutput)、output_file を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fwrite() から、出力ファイルの書き込みで要求より 1 byte 少ない 5 byte を返して書き込み失敗を発生させる。
    EXPECT_CALL(mock_stdio_, fclose(_, _, _, output_file))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - 書き込み失敗時に fclose() が output_file を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fclose() から、出力ファイルに対して 0 を返す。
    EXPECT_CALL(mock_cplat_, cplat_remove(StrEq("/tmp/output.bin"), _))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - cplat_remove() が "/tmp/output.bin" と等しい文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - cplat_remove() から 0 を返す。
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("書き込みに失敗")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "書き込みに失敗" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - 書き込みが失敗する出力ファイルへの展開を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// パス比較 API が失敗した場合にファイルを開かず失敗終了することの確認
TEST_F(compress_cliTest, main_fails_when_path_comparison_fails)
{
    // Arrange
    int argc = 4;
    const char *argv[] = {"compress-cli", "--compress", "input.bin",
                          "output.bin"}; // [状態] - 圧縮モードで入力 "input.bin"、出力 "output.bin" とする。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq("input.bin"), StrEq("output.bin"), _, _))
        .WillOnce(DoAll(
            SetArgPointee<3>(cplat_error{CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, EIO}),
            Return(
                CPLAT_ERR_UNKNOWN))); // [Pre-Assert確認_異常系] - cplat_path_is_same_file() が "input.bin" と等しい文字列、"output.bin" と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_path_is_same_file() から、detail_out に EIO を設定して CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_path_get_full() が呼び出されないこと。(パス比較に失敗した後はパスの正規化へ進まないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("input.bin")))
        .Times(
            0); // [Pre-Assert確認_異常系] - "input.bin" と等しい文字列を指定した cplat_path_get_full() の呼び出しがないこと。(パス比較に失敗した後は入力パスの正規化へ進まないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_path_get_full(_, _, _, StrEq("output.bin")))
        .Times(
            0); // [Pre-Assert確認_異常系] - "output.bin" と等しい文字列を指定した cplat_path_get_full() の呼び出しがないこと。(パス比較に失敗した後は出力パスの正規化へ進まないことの確認)
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_fopen() が呼び出されないこと。(パス比較に失敗した後はファイルを開かないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("比較に失敗")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "比較に失敗" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc = __real_main(argc, (char **)&argv); // [手順] - パス比較が失敗する状態で __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
}

// --help の使い方の表示の関数が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(compress_cliTest, main_returns_failure_when_help_usage_print_fails)
{
    // Arrange
    const char *argv[] = {"compress-cli", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_argparser_print_usage(stdout))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_argparser_print_usage() が stdout を指定して 1 回呼び出されること。
                                 // [Pre-Assert手順] - cplat_argparser_print_usage() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - 使い方の表示が失敗する状態で --help を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    EXPECT_THAT(
        errors,
        HasSubstr(
            "標準出力へ書き込めませんでした。")); // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
}

// --help の後の fflush(stdout) が失敗した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(compress_cliTest, main_returns_failure_when_help_flush_fails)
{
    // Arrange
    const char *argv[] = {"compress-cli", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    EXPECT_CALL(mock_stdio_, fflush(_, _, _, stdout))
        .WillOnce(Return(EOF)); // [Pre-Assert確認_異常系] - fflush() が stdout を指定して 1 回呼び出されること。
                                // [Pre-Assert手順] - fflush() から EOF を返す。

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - フラッシュが失敗する状態で --help を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    EXPECT_THAT(
        errors,
        HasSubstr(
            "標準出力へ書き込めませんでした。")); // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
}

// --help の後の ferror(stdout) がエラーを示した場合に失敗の終了コードを返し、診断を出すことの確認
TEST_F(compress_cliTest, main_returns_failure_when_help_stream_has_error)
{
    // Arrange
    const char *argv[] = {"compress-cli", "--help"};
    const int argc = (int)(sizeof(argv) / sizeof(argv[0]));

    // Pre-Assert
    EXPECT_CALL(mock_stdio_, ferror(_, _, _, stdout))
        .WillOnce(Return(1)); // [Pre-Assert確認_異常系] - ferror() が stdout を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - ferror() から 1 を返す。

    // Act
    testing::internal::CaptureStderr();
    int rc = __real_main(
        argc, (char **)&argv); // [手順] - ストリームのエラーがある状態で --help を指定して __real_main() を呼び出す。
    std::string errors = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_EQ(EXIT_FAILURE, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_FAILURE であること。
    EXPECT_THAT(
        errors,
        HasSubstr(
            "標準出力へ書き込めませんでした。")); // [確認_異常系] - 標準エラー出力に書き込みの失敗の診断が出ること。
}

// 圧縮・展開モードの未指定、両方指定、重ねて指定で、error: の行の後に使い方が標準エラー出力へ出ることの確認
TEST_F(compress_cliTest, main_prints_validation_error_before_usage_on_invalid_mode_combinations)
{
    // Arrange
    const char *missing_argv[] = {"compress-cli", "input.bin", "output.bin"};
    const char *both_argv[] = {"compress-cli", "--compress", "--decompress", "input.bin", "output.bin"};
    const char *dup_argv[] = {"compress-cli", "--compress", "--compress", "input.bin", "output.bin"};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .Times(3); // [Pre-Assert確認_異常系] - cplat_console_init() が 3 回呼び出されること。

    // Act
    testing::internal::CaptureStderr();
    int rc_missing = __real_main(
        3, const_cast<char **>(
               missing_argv)); // [手順] - --compress も --decompress も指定しない状態で __real_main() を呼び出す。
    std::string err_missing = testing::internal::GetCapturedStderr();

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc_missing); // [確認_異常系] - rc_missing が EXIT_SUCCESS 以外であること。
    size_t pos_err_missing = err_missing.find("error: either --compress or --decompress is required");
    size_t pos_usage_missing = err_missing.find("Usage:");
    EXPECT_NE(
        std::string::npos,
        pos_err_missing); // [確認_異常系] - pos_err_missing が std::string::npos 以外であること。(標準エラー出力に error: の行が出たことの確認)
    EXPECT_NE(
        std::string::npos,
        pos_usage_missing); // [確認_異常系] - pos_usage_missing が std::string::npos 以外であること。(標準エラー出力に使い方が出たことの確認)
    EXPECT_LT(
        pos_err_missing,
        pos_usage_missing); // [確認_異常系] - pos_err_missing が pos_usage_missing より小さいこと。(error: の行が使い方より前に出ることの確認)

    // Act_2
    testing::internal::CaptureStderr();
    int rc_both = __real_main(
        5, const_cast<char **>(
               both_argv)); // [手順] - --compress と --decompress の両方を指定する状態で __real_main() を呼び出す。
    std::string err_both = testing::internal::GetCapturedStderr();

    // Assert_2
    EXPECT_NE(EXIT_SUCCESS, rc_both); // [確認_異常系] - rc_both が EXIT_SUCCESS 以外であること。
    size_t pos_err_both = err_both.find("error: specify only one of --compress and --decompress");
    size_t pos_usage_both = err_both.find("Usage:");
    EXPECT_NE(
        std::string::npos,
        pos_err_both); // [確認_異常系] - pos_err_both が std::string::npos 以外であること。(標準エラー出力に error: の行が出たことの確認)
    EXPECT_NE(
        std::string::npos,
        pos_usage_both); // [確認_異常系] - pos_usage_both が std::string::npos 以外であること。(標準エラー出力に使い方が出たことの確認)
    EXPECT_LT(
        pos_err_both,
        pos_usage_both); // [確認_異常系] - pos_err_both が pos_usage_both より小さいこと。(error: の行が使い方より前に出ることの確認)

    // Act_3
    testing::internal::CaptureStderr();
    int rc_dup = __real_main(
        5, const_cast<char **>(dup_argv)); // [手順] - --compress を重ねて指定する状態で __real_main() を呼び出す。
    std::string err_dup = testing::internal::GetCapturedStderr();

    // Assert_3
    EXPECT_NE(EXIT_SUCCESS, rc_dup); // [確認_異常系] - rc_dup が EXIT_SUCCESS 以外であること。
    size_t pos_err_dup = err_dup.find("error: specify only one of --compress and --decompress");
    size_t pos_usage_dup = err_dup.find("Usage:");
    EXPECT_NE(
        std::string::npos,
        pos_err_dup); // [確認_異常系] - pos_err_dup が std::string::npos 以外であること。(標準エラー出力に error: の行が出たことの確認)
    EXPECT_NE(
        std::string::npos,
        pos_usage_dup); // [確認_異常系] - pos_usage_dup が std::string::npos 以外であること。(標準エラー出力に使い方が出たことの確認)
    EXPECT_LT(
        pos_err_dup,
        pos_usage_dup); // [確認_異常系] - pos_err_dup が pos_usage_dup より小さいこと。(error: の行が使い方より前に出ることの確認)
}

// 出力に入力のハード リンクを指定した場合に、実体の比較で同じファイルと判定し、入力を書き換えずに失敗終了することの確認
TEST_F(compress_cliTest, main_rejects_output_hard_linked_to_input)
{
    // Arrange
    const char *input_path = "compress_cliTest_hard_input.bin";
    const char *output_path = "compress_cliTest_hard_output.bin";
    const char *argv[] = {"compress-cli", "--compress", input_path,
                          output_path}; // [状態] - 圧縮モードで入力を実ファイル、出力をそのハード リンクとする。
    std::error_code ec;
    (void)std::filesystem::remove(output_path, ec);
    write_real_file(input_path); // [サブ手順参照 名前=compress_cliTest.write_real_file]
    std::filesystem::create_hard_link(input_path, output_path, ec);
    ASSERT_FALSE(ec);
    // [状態確認] - 入力の実ファイルのハード リンクを、出力のパスに作成できること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq(input_path), StrEq(output_path), _, _))
        .Times(
            1); // [Pre-Assert確認_異常系] - 実体の比較の cplat_path_is_same_file() が入力と出力のパスを指定して 1 回呼び出されること。(既定の動作で実 API へ委譲する)
    EXPECT_CALL(mock_cplat_, cplat_fopen(_, _, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_fopen() が呼び出されないこと。(同じファイルを検出した後はファイルを開かないことの確認)
    EXPECT_CALL(mock_stdio_, fprintf(_, _, _, _, HasSubstr("同じファイル")))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_異常系] - fprintf() が "同じファイル" を含む文字列を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - fprintf() から 0 を返す。

    // Act
    int rc =
        __real_main(4, (char **)&argv); // [手順] - 入力と、そのハード リンクの出力を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_NE(EXIT_SUCCESS, rc); // [確認_異常系] - __real_main() の戻り値が EXIT_SUCCESS 以外であること。
    EXPECT_EQ(
        std::string(reinterpret_cast<const char *>(kPlainInput), sizeof(kPlainInput)),
        read_real_file(input_path)); // [確認_異常系] - 入力の実ファイルの内容が平文データ 6 byte のままであること。

    // Cleanup
    (void)std::filesystem::remove(output_path, ec);
    (void)std::filesystem::remove(input_path, ec);
}

// 出力のファイルがまだない場合に、実体の比較で異なるファイルと判定し、圧縮して出力を作成することの確認
TEST_F(compress_cliTest, main_compresses_when_output_does_not_exist)
{
    // Arrange
    const char *input_path = "compress_cliTest_new_input.bin";
    const char *output_path = "compress_cliTest_new_output.bin";
    const char *argv[] = {"compress-cli", "--compress", input_path,
                          output_path}; // [状態] - 圧縮モードで入力を実ファイル、出力をまだないファイルとする。
    std::error_code ec;
    (void)std::filesystem::remove(output_path, ec);
    // [状態] - 出力のファイルがない状態にする。
    write_real_file(input_path); // [サブ手順参照 名前=compress_cliTest.write_real_file]

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_console_init())
        .WillOnce(Return()); // [Pre-Assert確認_正常系] - cplat_console_init() が 1 回呼び出されること。
                             // [Pre-Assert手順] - cplat_console_init() から戻る。
    EXPECT_CALL(mock_cplat_, cplat_path_is_same_file(StrEq(input_path), StrEq(output_path), _, _))
        .Times(
            1); // [Pre-Assert確認_正常系] - 実体の比較の cplat_path_is_same_file() が入力と出力のパスを指定して 1 回呼び出されること。(既定の動作で実 API へ委譲する)

    // Act
    int rc = __real_main(4, (char **)&argv); // [手順] - 入力と、まだない出力を指定して __real_main() を呼び出す。

    // Assert
    EXPECT_EQ(EXIT_SUCCESS, rc); // [確認_正常系] - __real_main() の戻り値が EXIT_SUCCESS であること。
    EXPECT_TRUE(std::filesystem::exists(output_path, ec)); // [確認_正常系] - 出力のファイルが作成されていること。

    // Cleanup
    (void)std::filesystem::remove(output_path, ec);
    (void)std::filesystem::remove(input_path, ec);
}
