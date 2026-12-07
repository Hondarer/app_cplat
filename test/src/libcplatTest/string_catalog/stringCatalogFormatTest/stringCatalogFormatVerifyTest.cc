#include <testfw.h>

#include "fake_catalog.h"

#include <cplat/base/result.h>
#include <cplat/string_catalog/string_catalog.h>

class stringCatalogFormatVerifyTest : public Test
{
  protected:
    /** 不正を検出した文字列キーの受け取り先です。 */
    int string_key;

    /** 不正を検出した言語の受け取り先です。 */
    cplat_string_catalog_language language;

    // [サブ手順 名前=stringCatalogFormatVerifyTest.SetUp]
    void SetUp() override
    {
        string_key = FAKE_CATALOG_KEY_UNKNOWN;
        language = CPLAT_STRING_CATALOG_LANGUAGE_ENGLISH;
        fake_catalog_reset();
    }
    // [サブ手順終了]
};

// 整合したカタログが受理されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, valid_catalog)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 既定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。
}

// 必須の項目メタデータが未設定のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_entry_metadata)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_brief(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 短い説明が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - 必須メタデータが欠落している場合の cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
}

// 詳細説明が未設定でもカタログが受理されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_details_is_allowed)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_details(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 詳細説明が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - 詳細説明が欠落している場合の cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        FAKE_CATALOG_KEY_UNKNOWN,
        string_key); // [確認_正常系] - string_key が FAKE_CATALOG_KEY_UNKNOWN であること。(不正がないため文字列キーを変更しないことの確認)
}

// ID が未設定のカタログを許容することの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_id_is_allowed)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_id(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - ID が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - ID が未設定の場合の cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        FAKE_CATALOG_KEY_UNKNOWN,
        string_key); // [確認_正常系] - string_key が FAKE_CATALOG_KEY_UNKNOWN であること。(不正がないため文字列キーを変更しないことの確認)
}

// 引数定義のメタデータが未設定のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_argument_metadata)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_name(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, 0, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 引数名が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - 引数メタデータが欠落している場合の cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
}

// 引数説明が未設定のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_argument_description)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_description(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, 0, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 引数説明が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - 引数説明が欠落している場合の cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
}

// 引数定義配列が未設定のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_argument_array)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_arguments(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 引数定義配列が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - 引数定義配列が欠落している場合の cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
}

// 書式の構文が不正なカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, invalid_format)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_text(FAKE_CATALOG_INDEX_ONE_ARGUMENT, CPLAT_STRING_CATALOG_LANGUAGE_ENGLISH, "limit {2}");

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 引数個数を超える位置指定を持つカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_ONE_ARGUMENT,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_ONE_ARGUMENT であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_LANGUAGE_ENGLISH,
              language); // [確認_異常系] - language が CPLAT_STRING_CATALOG_LANGUAGE_ENGLISH であること。
}

// 引数を割り当てないインデックスを参照する書式が拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, unused_argument_index_in_format)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_kind(FAKE_CATALOG_INDEX_ONE_ARGUMENT, 0, CPLAT_STRING_CATALOG_ARGUMENT_KIND_UNUSED);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 未使用のインデックスを参照するカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_ONE_ARGUMENT,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_ONE_ARGUMENT であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL,
              language); // [確認_異常系] - language が CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL であること。
}

// 値を受け取らない引数に名前と説明が無くても受理されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, unused_argument_needs_no_metadata)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_kind(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, 1, CPLAT_STRING_CATALOG_ARGUMENT_KIND_UNUSED);
    fake_catalog_set_argument_name(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, 1, nullptr);
    fake_catalog_set_argument_description(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, 1, nullptr);
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL, "path {0}");
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE, "パス {0}");
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_ENGLISH, "path {0}");

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 名前と説明が未設定の、値を受け取らない引数を持つカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - 値を受け取らない引数に名前と説明が無い場合の cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。
}

// 引数を割り当てないインデックスを参照しない書式が受理されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, unused_argument_kind_is_allowed)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_kind(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, 1, CPLAT_STRING_CATALOG_ARGUMENT_KIND_UNUSED);
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL, "path {0}");
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_ENGLISH, "path {0}");
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE, "パス {0}");

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 未使用のインデックスを参照しないカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - 未使用のインデックスを参照しない場合の cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。
}

// ニュートラル言語以外のリソースが未定義であっても受理されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_localized_text_is_allowed)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 日本語のリソースが未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。(ニュートラル言語へフォールバックされるため、不正としないことの確認)
}

// ニュートラル言語の書式が未設定のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_neutral_text)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - ニュートラル言語の書式が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL,
              language); // [確認_異常系] - language が CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL であること。
}

// ニュートラル言語の備考が未設定のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, missing_neutral_note)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_note(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL, nullptr);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - ニュートラル言語の備考が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
    EXPECT_EQ(CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL,
              language); // [確認_異常系] - language が CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL であること。
}

// 引数個数が上限を超えたカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, argument_count_over_max)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_count(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_ARGUMENT_MAX + 1);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 引数個数が上限を超えるカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(FAKE_CATALOG_KEY_TWO_ARGUMENTS,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_TWO_ARGUMENTS であること。
    EXPECT_EQ(
        CPLAT_STRING_CATALOG_LANGUAGE_COUNT,
        language); // [確認_異常系] - language が CPLAT_STRING_CATALOG_LANGUAGE_COUNT であること。(言語に依らない不正として、言語ではない値を報告したことの確認)
}

// 文字列キーが重複したカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, duplicated_string_key)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_key(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, FAKE_CATALOG_KEY_NO_ARGUMENT);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 文字列キーが重複したカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。(検索が自分自身へ到達しないため、定義エラーを返したことの確認)
    EXPECT_EQ(FAKE_CATALOG_KEY_NO_ARGUMENT,
              string_key); // [確認_異常系] - string_key が FAKE_CATALOG_KEY_NO_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_STRING_CATALOG_LANGUAGE_COUNT,
        language); // [確認_異常系] - language が CPLAT_STRING_CATALOG_LANGUAGE_COUNT であること。(言語に依らない不正として、言語ではない値を報告したことの確認)
}

// ID が重複したカタログを許容することの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, duplicated_id_is_allowed)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_id(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, "FAKE_ID_0001");

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - ID が重複したカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - ID が重複している場合の cplat_string_catalog_verify() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        FAKE_CATALOG_KEY_UNKNOWN,
        string_key); // [確認_正常系] - string_key が FAKE_CATALOG_KEY_UNKNOWN であること。(不正がないため文字列キーを変更しないことの確認)
}

// 引数個数が負のカタログが拒否されることの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, argument_count_negative)
{
    // Arrange
    int actual_ret;
    fake_catalog_set_argument_count(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, -1);

    // Pre-Assert

    // Act
    actual_ret = cplat_string_catalog_verify(
        fake_catalog(), &string_key,
        &language); // [手順] - 引数個数が負のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret); // [確認_異常系] - cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
}

// 出力引数を省略しても結果コードを返すことの確認
// [サブ手順参照 名前=stringCatalogFormatVerifyTest.SetUp]
TEST_F(stringCatalogFormatVerifyTest, omitted_output_arguments)
{
    // Arrange
    int actual_ret_count;
    int actual_ret_text;

    // Pre-Assert

    // Act
    fake_catalog_set_argument_count(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_ARGUMENT_MAX + 1);
    actual_ret_count = cplat_string_catalog_verify(
        fake_catalog(), nullptr,
        nullptr); // [手順] - 出力引数を省略して、引数個数が不正なカタログを指定して cplat_string_catalog_verify() を呼び出す。

    fake_catalog_reset();
    fake_catalog_set_text(FAKE_CATALOG_INDEX_TWO_ARGUMENTS, CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL, nullptr);
    actual_ret_text = cplat_string_catalog_verify(
        fake_catalog(), nullptr,
        nullptr); // [手順] - 出力引数を省略して、ニュートラル言語の書式が未設定のカタログを指定して cplat_string_catalog_verify() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret_count); // [確認_異常系] - 出力引数を省略し、引数個数が不正なカタログに対する cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        actual_ret_text); // [確認_異常系] - 出力引数を省略し、ニュートラル言語の書式が未設定のカタログに対する cplat_string_catalog_verify() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
}
