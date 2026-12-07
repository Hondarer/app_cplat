#include <testfw.h>

#include <cplat/base/result.h>

#include "string_catalog.h"

class stringCatalogRenderValidateTest : public Test
{
};

// 正しい書式が受理されることの確認
TEST_F(stringCatalogRenderValidateTest, valid_format)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    actual_ret = string_catalog_validate_text(
        "value={{ {0} }} / {1} / {0}", nullptr,
        2); // [手順] - エスケープ、並べ替え、繰り返しを含む書式を指定して string_catalog_validate_text() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - string_catalog_validate_text() の戻り値が CPLAT_OK であること。
}

// 引数を取らない書式が受理されることの確認
TEST_F(stringCatalogRenderValidateTest, no_placeholder)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    actual_ret = string_catalog_validate_text(
        "開始しました。", nullptr,
        0); // [手順] - 位置指定を含まない書式を指定して string_catalog_validate_text() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - string_catalog_validate_text() の戻り値が CPLAT_OK であること。
}

// 構文が不正な書式が拒否されることの確認
TEST_F(stringCatalogRenderValidateTest, invalid_format)
{
    // Arrange

    // Pre-Assert

    // Act
    int ret_closing_brace = string_catalog_validate_text(
        "}", nullptr, 0); // [手順] - 対を成さない "}" だけの書式を指定して string_catalog_validate_text() を呼び出す。
    int ret_zero_index = string_catalog_validate_text(
        "{0}", nullptr,
        0); // [手順] - 引数を取らない定義に位置指定がある書式を指定して string_catalog_validate_text() を呼び出す。
    int ret_out_of_range = string_catalog_validate_text(
        "{8}", nullptr,
        8); // [手順] - 上限を超えるインデックスを持つ書式を指定して string_catalog_validate_text() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        ret_closing_brace); // [確認_異常系] - 対を成さない "}" だけの書式に対する string_catalog_validate_text() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        ret_zero_index); // [確認_異常系] - 引数を取らない定義に位置指定がある書式に対する string_catalog_validate_text() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        ret_out_of_range); // [確認_異常系] - 上限を超えるインデックスを持つ書式に対する string_catalog_validate_text() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
}

// 値を受け取らない引数を参照する書式が拒否されることの確認
TEST_F(stringCatalogRenderValidateTest, unused_argument_reference)
{
    // Arrange
    cplat_string_catalog_argument arguments[2] = {}; // [状態] - 2 個の引数定義を用意する。

    arguments[0].kind = CPLAT_STRING_CATALOG_ARGUMENT_KIND_STRING;
    arguments[1].kind = CPLAT_STRING_CATALOG_ARGUMENT_KIND_UNUSED;

    // Pre-Assert

    // Act
    int ret_valid = string_catalog_validate_text(
        "{0}", arguments,
        2); // [手順] - 値を受け取る引数だけを参照する書式を指定して string_catalog_validate_text() を呼び出す。
    int ret_unused = string_catalog_validate_text(
        "{1}", arguments,
        2); // [手順] - 値を受け取らない引数を参照する書式を指定して string_catalog_validate_text() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        ret_valid); // [確認_正常系] - 値を受け取る引数だけを参照する書式に対する string_catalog_validate_text() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_MALFORMED_DEFINITION,
        ret_unused); // [確認_異常系] - 値を受け取らない引数を参照する書式に対する string_catalog_validate_text() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
}
