#include <testfw.h>

#include "filterTestSupport.h"

#include "gen/filter_test_mixed.h"

#include <cplat/base/result.h>
#include <cplat/string_catalog/string_catalog.h>

#include <cstring>

using namespace filter_test;

class stringCatalogFilterCheckTest : public Test
{
  protected:
    // [サブ手順 名前=stringCatalogFilterCheckTest.SetUp]
    void SetUp() override
    {
        saved_language_ = cplat_string_catalog_get_language();
        // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(
                                filter_test_mixed_catalog(), filter_test_mixed_key_names(),
                                filter_test_mixed_key_name_count(), nullptr, kLineCapacity, kLineSize, &slot_));
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterCheckTest.TearDown]
    void TearDown() override
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
        (void)cplat_string_catalog_set_language(saved_language_);
    }
    // [サブ手順終了]

    /** 1 行の条件式をコンパイルし、確認関数で警告を得ます。Arrange と Act の共通処理です。 */
    int check(const char *expression)
    {
        static unsigned char image[kImageSize];

        if (compile_single_line(expression, image) != CPLAT_OK)
        {
            return CPLAT_ERR_UNKNOWN;
        }
        return cplat_string_catalog_filter_slot_check(slot_, image, kImageSize, diagnostics_, 4U, &invalid_count_,
                                                      warnings_, 8U, &warning_count_);
    }

    /** 1 行の条件式を適用し、その行の説明文を得ます。 */
    int describe(const char *expression, const cplat_string_catalog_language language)
    {
        static unsigned char image[kImageSize];

        if ((compile_single_line(expression, image) != CPLAT_OK) ||
            (cplat_string_catalog_filter_slot_apply(slot_, image, kImageSize, nullptr, 0U, nullptr) != CPLAT_OK))
        {
            return CPLAT_ERR_UNKNOWN;
        }
        (void)cplat_string_catalog_set_language(language);
        return cplat_string_catalog_filter_slot_describe_line(slot_, 0U, description_, sizeof(description_));
    }

    cplat_string_catalog_filter_slot *slot_ = nullptr;
    cplat_string_catalog_filter_diagnostic diagnostics_[4] = {};
    cplat_string_catalog_filter_warning warnings_[8] = {};
    std::size_t invalid_count_ = 0U;
    std::size_t warning_count_ = 0U;
    cplat_string_catalog_language saved_language_ = CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL;
    int pad_ = 0; /**< 明示的アラインメントです。 */
    char description_[1024] = {0};
};

// 型区分が混在する引数は、日本語の説明文の末尾に注記されることの確認
// [サブ手順参照 名前=stringCatalogFilterCheckTest.SetUp]
TEST_F(stringCatalogFilterCheckTest, describe_notes_mixed_argument_in_japanese)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    actual_ret = describe(
        "arg.value == 5 && arg.value != 6",
        CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE); // [手順] - value を 2 回比較する条件式を指定して describe() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - describe() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - description_ が "引数 value が 5 である かつ 引数 value が 6 ではない (注意: 引数 value はカタログ内に文字列型と数値型が混在しているため、意図した判定結果にならない可能性があります)" であること。
    EXPECT_STREQ("引数 value が 5 である かつ 引数 value が 6 ではない"
                 " (注意: 引数 value はカタログ内に文字列型と数値型が混在しているため、"
                 "意図した判定結果にならない可能性があります)",
                 description_);
}
// [サブ手順参照 名前=stringCatalogFilterCheckTest.TearDown]

// 型区分が混在する引数は、ニュートラル言語の説明文の末尾に注記されることの確認
// [サブ手順参照 名前=stringCatalogFilterCheckTest.SetUp]
TEST_F(stringCatalogFilterCheckTest, describe_notes_mixed_argument_in_neutral)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    actual_ret = describe(
        "arg.value == null",
        CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL); // [手順] - value を null と比較する条件式を指定して describe() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - describe() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - " (Note: argument value has both string and numeric types in the catalog; the result may not be as intended.)" を探した std::strstr() の戻り値が nullptr 以外であること。
    EXPECT_NE(nullptr, std::strstr(description_, " (Note: argument value has both string and numeric types in the "
                                                 "catalog; the result may not be as intended.)"))
        << description_;
}
// [サブ手順参照 名前=stringCatalogFilterCheckTest.TearDown]

// 型区分が混在しない引数と、has だけで参照する引数には注記しないことの確認
// [サブ手順参照 名前=stringCatalogFilterCheckTest.SetUp]
TEST_F(stringCatalogFilterCheckTest, describe_does_not_note_unmixed_or_has_only_argument)
{
    // Arrange
    int actual_count_ret;
    bool actual_count_noted;
    int actual_has_ret;

    // Pre-Assert

    // Act
    actual_count_ret =
        describe("arg.count == 1",
                 CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE); // [手順] - count の条件式を指定して describe() を呼び出す。
    actual_count_noted = (std::strstr(description_, "注意") != nullptr);
    actual_has_ret =
        describe("has(arg.value)",
                 CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE); // [手順] - has() の条件式を指定して describe() を呼び出す。

    // Assert
    // [確認_正常系] - count の条件式に対する describe() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_count_ret);
    EXPECT_FALSE(actual_count_noted); // [確認_正常系] - actual_count_noted が false であること。
    // [確認_正常系] - has の条件式に対する describe() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_has_ret);
    // [確認_正常系] - "注意" を探した std::strstr() の戻り値が nullptr であること。
    EXPECT_EQ(nullptr, std::strstr(description_, "注意")) << description_;
}
// [サブ手順参照 名前=stringCatalogFilterCheckTest.TearDown]
