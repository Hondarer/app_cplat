#include <testfw.h>

#include "filterTestSupport.h"

#include "gen/filter_test_trace.h"

#include <cplat/base/macro.h>
#include <cplat/base/result.h>
#include <cplat/string_catalog/string_catalog.h>

#include <cstring>

using namespace filter_test;

class stringCatalogFilterDescribeTest : public Test
{
  protected:
    // [サブ手順 名前=stringCatalogFilterDescribeTest.SetUp]
    void SetUp() override
    {
        saved_language_ = cplat_string_catalog_get_language();
        // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(
                                filter_test_trace_catalog(), filter_test_trace_key_names(),
                                filter_test_trace_key_name_count(), nullptr, kLineCapacity, kLineSize, &slot_));
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterDescribeTest.TearDown]
    void TearDown() override
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
        (void)cplat_string_catalog_set_language(saved_language_);
    }
    // [サブ手順終了]

    /** 分類値の名前を指定して、スロットを作り直します。分類値の名前は作成時にだけ指定できるためです。 */
    int recreate_slot_with_category_names(const cplat_string_catalog_filter_category_names *category_names)
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
        return cplat_string_catalog_filter_slot_create(filter_test_trace_catalog(), filter_test_trace_key_names(),
                                                       filter_test_trace_key_name_count(), category_names,
                                                       kLineCapacity, kLineSize, &slot_);
    }

    /** 1 行の条件式を適用し、その行の説明文を得ます。 */
    int describe(const char *expression, const cplat_string_catalog_language language)
    {
        static unsigned char image[kImageSize];

        if (compile_single_line(expression, image) != CPLAT_OK)
        {
            return CPLAT_ERR_UNKNOWN;
        }
        if (cplat_string_catalog_filter_slot_apply(slot_, image, kImageSize, nullptr, 0U, nullptr) != CPLAT_OK)
        {
            return CPLAT_ERR_UNKNOWN;
        }
        (void)cplat_string_catalog_set_language(language);
        return cplat_string_catalog_filter_slot_describe_line(slot_, 0U, description_, sizeof(description_));
    }

    cplat_string_catalog_filter_slot *slot_ = nullptr;
    cplat_string_catalog_language saved_language_ = CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL;
    int pad_ = 0; /**< 明示的アラインメントです。 */
    char description_[1024] = {0};
};

// 名前を解決できずに無効とした行は、説明文を作らないことの確認
// [サブ手順参照 名前=stringCatalogFilterDescribeTest.SetUp]
TEST_F(stringCatalogFilterDescribeTest, disabled_line_is_not_described)
{
    // Arrange
    int actual_ret;

    // Pre-Assert

    // Act
    actual_ret = describe(
        "key == NO_SUCH_KEY",
        CPLAT_STRING_CATALOG_LANGUAGE_JAPANESE); // [手順] - 未解決のキー名を含む行を指定して describe() を呼び出す。

    // Assert
    // [確認_異常系] - 未解決のキー名を含む場合の describe() の戻り値が CPLAT_ERR_MALFORMED_DEFINITION であること。
    EXPECT_EQ(CPLAT_ERR_MALFORMED_DEFINITION, actual_ret);
    EXPECT_STREQ("", description_); // [確認_異常系] - description_ が "" であること。
}
// [サブ手順参照 名前=stringCatalogFilterDescribeTest.TearDown]

