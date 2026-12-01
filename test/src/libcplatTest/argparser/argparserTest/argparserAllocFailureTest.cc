#include <testfw.h>
#include <mock_cplat.h>
#include <cplat/argparser/argparser.h>
#include <cplat/base/result.h>

#include <algorithm>
#include <cstdio>
#include <vector>

#include "argparser.inject.h"

using testing::_;
using testing::DoDefault;
using testing::NiceMock;
using testing::Return;

class argparserAllocFailureTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat_;
    cplat_argparser *parser_ = nullptr;
    const char *storage_ = nullptr;

    // [サブ手順 名前=argparserAllocFailureTest.SetUp]
    void SetUp() override
    {
        parser_ = cplat_argparser_handle_create(0, nullptr, nullptr); // [状態] - 生成済みの parser を用意する。
        ASSERT_NE(
            nullptr,
            parser_); // [状態確認] - cplat_argparser_handle_create() の戻り値が (cplat_argparser *)nullptr 以外であること。
    }
    // [サブ手順終了]

    // [サブ手順 名前=argparserAllocFailureTest.TearDown]
    void TearDown() override
    {
        cplat_argparser_handle_dispose(parser_);
        parser_ = nullptr;
    }
    // [サブ手順終了]
};

// 登録項目配列の拡張に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_fails_when_spec_array_expansion_fails)
{
    // Arrange

    // Pre-Assert
    /* 名前の複製など他の確保は製品 (prod) の処理へ委譲する。
       gMock は後から宣言した期待値を優先するため、汎用の期待値を先に宣言する */
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .Times(AnyNumber()); // [Pre-Assert確認_正常系] - cplat_malloc() が任意の回数呼び出されること。
    EXPECT_CALL(mock_cplat_, cplat_realloc(_, _, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 登録項目配列の拡張に対する cplat_realloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から 1 回目は nullptr を返し、以降 (エラー記録用の確保) は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_option_string(
        parser_, "-a", "--alpha", "VALUE", "説明", 0u,
        &storage_); // [手順] - 文字列オプション --alpha を指定して cplat_argparser_handle_register_option_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 登録項目の名前複製に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_fails_when_name_duplication_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 名前の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_option_string(
        parser_, "-a", "--alpha", "VALUE", "説明", 0u,
        &storage_); // [手順] - 文字列オプション --alpha を指定して cplat_argparser_handle_register_option_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 位置引数の登録項目配列拡張に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, positional_register_fails_when_spec_array_expansion_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_realloc(_, _, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 位置引数の登録項目配列の拡張に対する cplat_realloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_positional_string(
        parser_, "input", "説明", 0u,
        &storage_); // [手順] - 文字列位置引数 input を指定して cplat_argparser_handle_register_positional_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - 配列拡張失敗時の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 位置引数名の複製に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, positional_register_fails_when_name_duplication_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 位置引数名の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_positional_string(
        parser_, "input", nullptr, 0u,
        &storage_); // [手順] - 文字列位置引数 input を指定して cplat_argparser_handle_register_positional_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - 名前複製失敗時の cplat_argparser_handle_register_positional_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 使用方法の出力バッファー確保に失敗した場合に出力が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, print_usage_fails_when_buffer_allocation_fails)
{
    // Arrange

    ASSERT_EQ(CPLAT_OK,
              cplat_argparser_handle_register_option_string(parser_, "-a", "--alpha", "VALUE", "説明", 0u,
                                                            &storage_)); // [状態] - オプションを 1 件登録しておく。
    // [状態確認] - cplat_argparser_handle_register_option_string() の戻り値が CPLAT_OK であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 使用方法の組み立てバッファーの確保に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret =
        cplat_argparser_handle_print_usage(parser_,
                                           stdout); // [手順] - cplat_argparser_handle_print_usage() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_argparser_handle_print_usage() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// short_name の複製に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_fails_when_short_name_duplication_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - short_name の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_option_string(
        parser_, "-a", "--alpha", "VALUE", "説明", 0u,
        &storage_); // [手順] - short_name を含む文字列オプションを指定して cplat_argparser_handle_register_option_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - short_name の複製に失敗したときの cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// long_name の複製に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_fails_when_long_name_duplication_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - long_name の複製に対する cplat_malloc() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_option_string(
        parser_, "-a", "--alpha", "VALUE", "説明", 0u,
        &storage_); // [手順] - long_name を含む文字列オプションを指定して cplat_argparser_handle_register_option_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - long_name の複製に失敗したときの cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// value_name の複製に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_fails_when_value_name_duplication_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - value_name の複製に対する cplat_malloc() が 3 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目と 2 回目は製品 (prod) の処理へ委譲し、3 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_option_string(
        parser_, "-a", "--alpha", "VALUE", "説明", 0u,
        &storage_); // [手順] - value_name を含む文字列オプションを指定して cplat_argparser_handle_register_option_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - value_name の複製に失敗したときの cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// description の複製に失敗した場合に登録が失敗することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_fails_when_description_duplication_fails)
{
    // Arrange

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(DoDefault())
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - description の複製に対する cplat_malloc() が 4 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目から 3 回目は製品 (prod) の処理へ委譲し、4 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_option_string(
        parser_, "-a", "--alpha", "VALUE", "説明", 0u,
        &storage_); // [手順] - description を含む文字列オプションを指定して cplat_argparser_handle_register_option_string() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - description の複製に失敗したときの cplat_argparser_handle_register_option_string() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 登録エラー配列の realloc に失敗した場合に登録結果だけが返ることの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, register_error_is_not_recorded_when_realloc_fails)
{
    // Arrange
    int storage = 0;

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_realloc(_, _, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 登録エラー配列の確保に対する cplat_realloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_realloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_handle_register_flag(
        parser_, nullptr, nullptr, nullptr,
        &storage); // [手順] - 名前なしの登録を指定して cplat_argparser_handle_register_flag() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - 登録エラー配列の確保に失敗した後の cplat_argparser_handle_register_flag() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        (size_t)0,
        cplat_argparser_handle_get_register_error_count(
            parser_)); // [確認_異常系] - realloc に失敗したときの cplat_argparser_handle_get_register_error_count() の戻り値が 0 であること。(登録エラーが記録されていないことの確認)
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// create の program_name 複製に失敗した場合に NULL が返ることの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, create_fails_when_program_name_duplication_fails)
{
    // Arrange
    cplat_argparser_options options = {};
    options.program_name = "program";
    options.program_description = "description";

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - program_name の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    cplat_argparser *parser = cplat_argparser_handle_create(
        0, nullptr,
        &options); // [手順] - program_name と description を指定して cplat_argparser_handle_create() を呼び出す。

    // Assert
    EXPECT_EQ(
        nullptr,
        parser); // [確認_異常系] - program_name の複製に失敗したときの cplat_argparser_handle_create() の戻り値が nullptr であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// create の program_description 複製に失敗した場合に NULL が返ることの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, create_fails_when_program_description_duplication_fails)
{
    // Arrange
    cplat_argparser_options options = {};
    options.program_name = "program";
    options.program_description = "description";

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - program_description の複製に対する cplat_malloc() が 2 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    cplat_argparser *parser = cplat_argparser_handle_create(
        0, nullptr,
        &options); // [手順] - program_name と description を指定して cplat_argparser_handle_create() を呼び出す。

    // Assert
    EXPECT_EQ(
        nullptr,
        parser); // [確認_異常系] - program_description の複製に失敗したときの cplat_argparser_handle_create() の戻り値が nullptr であること。
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// argv[0] のベース名複製に失敗した場合も生成と解析が継続することの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, create_continues_when_program_name_duplication_fails)
{
    // Arrange
    char *argv[] = {const_cast<char *>("/usr/local/bin/tool")};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - argv[0] のベース名の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    cplat_argparser *parser = cplat_argparser_handle_create(
        1, argv, nullptr); // [手順] - ベース名複製が失敗する状態で cplat_argparser_handle_create() を呼び出す。

    // Assert
    ASSERT_NE(
        nullptr,
        parser); // [確認_正常系] - ベース名の複製に失敗したときの cplat_argparser_handle_create() の戻り値が nullptr 以外であること。(生成が成功したことの確認)

    // Act_2
    int actual_ret_operation_1 =
        cplat_argparser_handle_parse(parser); // [手順] - cplat_argparser_handle_parse() を呼び出す。

    // Assert_2
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret_operation_1); // [確認_正常系] - ベース名の複製に失敗したときの cplat_argparser_handle_parse() の戻り値が CPLAT_OK であること。

    // Cleanup
    cplat_argparser_handle_dispose(parser);
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 既定のパーサーの再初期化で説明の複製に失敗した場合に、パーサーを返さず初期化前の状態に戻すことの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, default_reinit_discards_parser_when_description_duplication_fails)
{
    // Arrange
    // argparser.c の単体テストでは shutdown.c の登録を使わない (argparserTest と同じ)。本物へ登録すると、
    // 後続のテストが残した既定のパーサーを、プロセス終了時にこのテストの登録が破棄して異常終了するため。
    ON_CALL(mock_cplat_, cplat_shutdown_register(_, _))
        .WillByDefault(
            Return(CPLAT_OK));      // [状態] - cplat_shutdown_register() から CPLAT_OK を返すように既定動作を設定する。
    test_argparser_reset_default(); // [状態] - 既定のパーサーを初期化前の状態にする。
    cplat_argparser *created =
        test_argparser_default_acquire(0, nullptr, nullptr, 0); // [状態] - 既定のパーサーを作る。
    ASSERT_NE(nullptr, created);                                // [状態確認] - 既定のパーサーが作られたこと。
    cplat_argparser_options options = {};
    options.program_description = "説明"; // [状態] - 説明を持つ生成オプションを用意する。
    char program[] = "argparserAllocFailureTest";
    char *argv[] = {program, nullptr};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 説明の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    cplat_argparser *reinitialized = test_argparser_default_acquire(
        1, argv, &options, 1); // [手順] - 説明の複製が失敗する状態で、再初期化を指定して既定のパーサーを取得する。
    cplat_argparser *recreated = test_argparser_default_acquire(
        0, nullptr, nullptr, 0); // [手順] - 続けて、再初期化を指定せずに既定のパーサーを取得する。

    // Assert
    EXPECT_EQ(nullptr, reinitialized); // [確認_異常系] - 再初期化の取得が nullptr を返すこと。
    ASSERT_NE(nullptr,
              recreated); // [確認_異常系] - 続く取得が nullptr 以外を返すこと。(新しいパーサーが作られることの確認)
    char *description = test_argparser_replace_program_description(recreated, nullptr);
    EXPECT_EQ(nullptr, description); // [確認_異常系] - 新しいパーサーに説明が設定されていないこと。

    // Cleanup
    test_argparser_reset_default();
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 既定のパーサーの初回の生成で確保に失敗した場合に、cplat_argparser_init() が CPLAT_ERR_OUT_OF_MEMORY を返すことの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, init_returns_out_of_memory_when_default_creation_fails)
{
    // Arrange
    // argparser.c の単体テストでは shutdown.c の登録を使わない (argparserTest と同じ)。
    ON_CALL(mock_cplat_, cplat_shutdown_register(_, _))
        .WillByDefault(
            Return(CPLAT_OK));      // [状態] - cplat_shutdown_register() から CPLAT_OK を返すように既定動作を設定する。
    test_argparser_reset_default(); // [状態] - 既定のパーサーを初期化前の状態にする。
    char program[] = "argparserAllocFailureTest";
    char *argv[] = {program, nullptr};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_calloc(_, _))
        .WillRepeatedly(Return(
            nullptr)); // [Pre-Assert確認_異常系] - 既定のパーサーの生成に対する cplat_calloc() が呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から常に nullptr を返す。

    // Act
    int actual_ret = cplat_argparser_init(
        1, argv, "説明"); // [手順] - 確保が失敗する状態で、初回の cplat_argparser_init() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY,
              actual_ret); // [確認_異常系] - cplat_argparser_init() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。

    // Cleanup
    testing::Mock::VerifyAndClearExpectations(&mock_cplat_);
    test_argparser_reset_default();
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 既定のパーサーの再初期化で説明の複製に失敗した場合に、cplat_argparser_init() が CPLAT_ERR_OUT_OF_MEMORY を返すことの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
TEST_F(argparserAllocFailureTest, init_returns_out_of_memory_when_reinit_duplication_fails)
{
    // Arrange
    // argparser.c の単体テストでは shutdown.c の登録を使わない (argparserTest と同じ)。
    ON_CALL(mock_cplat_, cplat_shutdown_register(_, _))
        .WillByDefault(
            Return(CPLAT_OK));      // [状態] - cplat_shutdown_register() から CPLAT_OK を返すように既定動作を設定する。
    test_argparser_reset_default(); // [状態] - 既定のパーサーを初期化前の状態にする。
    ASSERT_EQ(CPLAT_OK, cplat_argparser_init(0, nullptr, nullptr)); // [状態確認] - 既定のパーサーを初期化できたこと。
    char program[] = "argparserAllocFailureTest";
    char *argv[] = {program, nullptr};

    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - 説明の複製に対する cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_argparser_init(
        1, argv, "説明"); // [手順] - 説明の複製が失敗する状態で、2 回目の cplat_argparser_init() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY,
              actual_ret); // [確認_異常系] - cplat_argparser_init() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。

    // Cleanup
    testing::Mock::VerifyAndClearExpectations(&mock_cplat_);
    test_argparser_reset_default();
}
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]

// 独自の検証エラーの破棄・再初期化・既定パーサー再初期化・置き換えで対象名と文が 1 回ずつ解放されることの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]
TEST_F(argparserAllocFailureTest, validation_error_frees_strings_once_across_all_lifecycle_paths)
{
    // Arrange
    ON_CALL(mock_cplat_, cplat_shutdown_register(_, _))
        .WillByDefault(
            Return(CPLAT_OK)); // [状態] - cplat_shutdown_register() から CPLAT_OK を返すように既定動作を設定する。
    std::vector<void *> custom_ptrs;
    std::vector<void *> freed_ptrs;

    // 1) 登録して解析せず破棄
    {
        cplat_argparser *handle = cplat_argparser_handle_create(0, nullptr, nullptr);
        ASSERT_NE(nullptr, handle); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
        custom_ptrs.clear();
        freed_ptrs.clear();
        // Pre-Assert
        EXPECT_CALL(mock_cplat_, cplat_malloc(_))
            .WillRepeatedly(testing::Invoke(
                [&custom_ptrs](size_t size) -> void *
                {
                    void *ptr = delegate_real_cplat_malloc(size);
                    custom_ptrs.push_back(ptr);
                    return ptr;
                })); // [Pre-Assert確認_正常系] - cplat_malloc() が任意の回数呼び出されること。
        // [Pre-Assert手順] - cplat_malloc() から、確保したポインターを custom_ptrs に記録し、製品 (prod) の処理の結果を返す。
        EXPECT_CALL(mock_cplat_, cplat_free(_))
            .WillRepeatedly(testing::Invoke(
                [&freed_ptrs](void *ptr)
                {
                    if (ptr != nullptr)
                    {
                        freed_ptrs.push_back(ptr);
                    }
                    delegate_real_cplat_free(ptr);
                })); // [Pre-Assert確認_正常系] - cplat_free() が任意の回数呼び出されること。
        // [Pre-Assert手順] - cplat_free() から、nullptr 以外のポインターを freed_ptrs に記録し、製品 (prod) の処理へ委譲して戻る。

        ASSERT_EQ(
            CPLAT_OK,
            cplat_argparser_handle_set_validation_error(
                handle, CPLAT_ERR_OUT_OF_RANGE, "--id",
                "bad id")); // [確認_正常系] - cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(
            2U,
            custom_ptrs
                .size()); // [確認_正常系] - custom_ptrs.size() の戻り値が 2 であること。(対象名と文の 2 件を確保したことの確認)
        cplat_argparser_handle_dispose(handle);
        testing::Mock::VerifyAndClearExpectations(&mock_cplat_);
        ON_CALL(mock_cplat_, cplat_shutdown_register(_, _))
            .WillByDefault(
                Return(CPLAT_OK)); // [状態] - cplat_shutdown_register() から CPLAT_OK を返すように既定動作を設定する。

        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [0])); // [確認_正常系] - 1 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(1 回だけ解放されたことの確認)
        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [1])); // [確認_正常系] - 2 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(1 回だけ解放されたことの確認)
    }

    // 2) ハンドル再初期化、別文置き換え、自己ターゲット再登録
    {
        cplat_argparser *handle = cplat_argparser_handle_create(0, nullptr, nullptr);
        ASSERT_NE(nullptr, handle); // [状態確認] - cplat_argparser_handle_create() の戻り値が nullptr 以外であること。
        custom_ptrs.clear();
        freed_ptrs.clear();
        // Pre-Assert_2
        EXPECT_CALL(mock_cplat_, cplat_malloc(_))
            .WillRepeatedly(testing::Invoke(
                [&custom_ptrs](size_t size) -> void *
                {
                    void *ptr = delegate_real_cplat_malloc(size);
                    custom_ptrs.push_back(ptr);
                    return ptr;
                })); // [Pre-Assert確認_正常系] - cplat_malloc() が任意の回数呼び出されること。
        // [Pre-Assert手順] - cplat_malloc() から、確保したポインターを custom_ptrs に記録し、製品 (prod) の処理の結果を返す。
        EXPECT_CALL(mock_cplat_, cplat_free(_))
            .WillRepeatedly(testing::Invoke(
                [&freed_ptrs](void *ptr)
                {
                    if (ptr != nullptr)
                    {
                        freed_ptrs.push_back(ptr);
                    }
                    delegate_real_cplat_free(ptr);
                })); // [Pre-Assert確認_正常系] - cplat_free() が任意の回数呼び出されること。
        // [Pre-Assert手順] - cplat_free() から、nullptr 以外のポインターを freed_ptrs に記録し、製品 (prod) の処理へ委譲して戻る。

        ASSERT_EQ(
            CPLAT_OK,
            cplat_argparser_handle_set_validation_error(
                handle, CPLAT_ERR_OUT_OF_RANGE, "--a",
                "msg-a")); // [確認_正常系] - cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
        const char *old_target_ptr = cplat_argparser_handle_get_error_target(handle);
        ASSERT_EQ(
            CPLAT_OK,
            cplat_argparser_handle_set_validation_error(
                handle, CPLAT_ERR_INVALID_INTEGER, old_target_ptr,
                "msg-b")); // [確認_正常系] - 自己ターゲットを指定した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_OK であること。
        EXPECT_STREQ(
            "--a",
            cplat_argparser_handle_get_error_target(
                handle)); // [確認_正常系] - cplat_argparser_handle_get_error_target() の戻り値が "--a" であること。(別の文で置き換えても対象名を保持することの確認)
        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [0])); // [確認_正常系] - 1 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(1 回だけ解放されたことの確認)
        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [1])); // [確認_正常系] - 2 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(1 回だけ解放されたことの確認)

        cplat_argparser_handle_dispose(handle);
        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [2])); // [確認_正常系] - 3 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(破棄時に 1 回だけ解放されたことの確認)
        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [3])); // [確認_正常系] - 4 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(破棄時に 1 回だけ解放されたことの確認)

        testing::Mock::VerifyAndClearExpectations(&mock_cplat_);
        ON_CALL(mock_cplat_, cplat_shutdown_register(_, _))
            .WillByDefault(
                Return(CPLAT_OK)); // [状態] - cplat_shutdown_register() から CPLAT_OK を返すように既定動作を設定する。
    }

    // 3) 既定パーサーの再初期化で解放されること
    {
        test_argparser_reset_default();
        ASSERT_EQ(CPLAT_OK,
                  cplat_argparser_init(
                      0, nullptr, nullptr)); // [状態確認] - cplat_argparser_init() の戻り値が CPLAT_OK であること。
        custom_ptrs.clear();
        freed_ptrs.clear();
        // Pre-Assert_3
        EXPECT_CALL(mock_cplat_, cplat_malloc(_))
            .WillRepeatedly(testing::Invoke(
                [&custom_ptrs](size_t size) -> void *
                {
                    void *ptr = delegate_real_cplat_malloc(size);
                    custom_ptrs.push_back(ptr);
                    return ptr;
                })); // [Pre-Assert確認_正常系] - cplat_malloc() が任意の回数呼び出されること。
        // [Pre-Assert手順] - cplat_malloc() から、確保したポインターを custom_ptrs に記録し、製品 (prod) の処理の結果を返す。
        EXPECT_CALL(mock_cplat_, cplat_free(_))
            .WillRepeatedly(testing::Invoke(
                [&freed_ptrs](void *ptr)
                {
                    if (ptr != nullptr)
                    {
                        freed_ptrs.push_back(ptr);
                    }
                    delegate_real_cplat_free(ptr);
                })); // [Pre-Assert確認_正常系] - cplat_free() が任意の回数呼び出されること。
        // [Pre-Assert手順] - cplat_free() から、nullptr 以外のポインターを freed_ptrs に記録し、製品 (prod) の処理へ委譲して戻る。
        ASSERT_EQ(
            CPLAT_OK,
            cplat_argparser_set_validation_error(
                CPLAT_ERR_MISSING_REQUIRED, "--def",
                "def msg")); // [確認_正常系] - cplat_argparser_set_validation_error() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(
            2U,
            custom_ptrs
                .size()); // [確認_正常系] - custom_ptrs.size() の戻り値が 2 であること。(対象名と文の 2 件を確保したことの確認)
        ASSERT_EQ(CPLAT_OK,
                  cplat_argparser_init(
                      0, nullptr,
                      nullptr)); // [確認_正常系] - 再初期化時の cplat_argparser_init() の戻り値が CPLAT_OK であること。
        testing::Mock::VerifyAndClearExpectations(&mock_cplat_);

        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [0])); // [確認_正常系] - 1 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(再初期化で 1 回だけ解放されたことの確認)
        EXPECT_EQ(
            1,
            std::count(
                freed_ptrs.begin(), freed_ptrs.end(),
                custom_ptrs
                    [1])); // [確認_正常系] - 2 件目の確保を freed_ptrs から数えた std::count() の戻り値が 1 であること。(再初期化で 1 回だけ解放されたことの確認)
        test_argparser_reset_default();
    }
}

// 対象名または説明文の一部の複製失敗時に、保持分と既定表示・解放が契約どおりに動くことの確認
// [サブ手順参照 名前=argparserAllocFailureTest.SetUp]
// [サブ手順参照 名前=argparserAllocFailureTest.TearDown]
TEST_F(argparserAllocFailureTest, validation_error_handles_partial_and_total_strdup_failures)
{
    // Arrange
    char msg_buf[256] = {};

    // 1) target 複製失敗 + message 複製成功
    // Pre-Assert
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillOnce(DoDefault()); // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は nullptr を返し、2 回目は製品 (prod) の処理へ委譲する。
    int rc_target_fail = cplat_argparser_handle_set_validation_error(parser_, CPLAT_ERR_OUT_OF_RANGE, "--x", "custom");
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        rc_target_fail); // [確認_異常系] - 対象名の複製に失敗した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_RANGE,
        cplat_argparser_handle_get_error(
            parser_)); // [確認_異常系] - cplat_argparser_handle_get_error() の戻り値が CPLAT_ERR_OUT_OF_RANGE であること。
    EXPECT_EQ(
        nullptr,
        cplat_argparser_handle_get_error_target(
            parser_)); // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(
        CPLAT_OK,
        cplat_argparser_handle_get_error_message(
            parser_, msg_buf,
            sizeof(
                msg_buf))); // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("custom", msg_buf); // [確認_正常系] - msg_buf が "custom" であること。
    testing::Mock::VerifyAndClearExpectations(&mock_cplat_);

    // 2) target 複製成功 + message 複製失敗 -> 既定文が target を使って組み立てられる
    // Pre-Assert_2
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(DoDefault())
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目は製品 (prod) の処理へ委譲し、2 回目は nullptr を返す。
    int rc_msg_fail = cplat_argparser_handle_set_validation_error(parser_, CPLAT_ERR_OUT_OF_RANGE, "--y", "custom2");
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        rc_msg_fail); // [確認_異常系] - 文の複製に失敗した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_STREQ(
        "--y", cplat_argparser_handle_get_error_target(
                   parser_)); // [確認_正常系] - cplat_argparser_handle_get_error_target() の戻り値が "--y" であること。
    EXPECT_EQ(
        CPLAT_OK,
        cplat_argparser_handle_get_error_message(
            parser_, msg_buf,
            sizeof(
                msg_buf))); // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        "value of '--y' is out of range",
        msg_buf); // [確認_正常系] - msg_buf が "value of '--y' is out of range" であること。(既定文が対象名を使って組み立てられたことの確認)
    testing::Mock::VerifyAndClearExpectations(&mock_cplat_);

    // 3) 両方の複製失敗 -> target は ?、message は既定文
    // Pre-Assert_3
    EXPECT_CALL(mock_cplat_, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillOnce(Return(nullptr)); // [Pre-Assert確認_異常系] - cplat_malloc() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から 1 回目、2 回目とも nullptr を返す。
    int rc_both_fail =
        cplat_argparser_handle_set_validation_error(parser_, CPLAT_ERR_INVALID_INTEGER, "--z", "custom3");
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        rc_both_fail); // [確認_異常系] - 両方の複製に失敗した cplat_argparser_handle_set_validation_error() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(
        nullptr,
        cplat_argparser_handle_get_error_target(
            parser_)); // [確認_異常系] - cplat_argparser_handle_get_error_target() の戻り値が nullptr であること。
    EXPECT_EQ(
        CPLAT_OK,
        cplat_argparser_handle_get_error_message(
            parser_, msg_buf,
            sizeof(
                msg_buf))); // [確認_正常系] - cplat_argparser_handle_get_error_message() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        "value of '?' must be an integer",
        msg_buf); // [確認_正常系] - msg_buf が "value of '?' must be an integer" であること。(既定文で組み立てられたことの確認)
}