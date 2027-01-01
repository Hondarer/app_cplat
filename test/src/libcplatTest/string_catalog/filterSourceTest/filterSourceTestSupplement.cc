#include <testfw.h>

#include <cplat/base/result.h>
#include <cplat/string_catalog/filter.h>

#include <cstdint>

// 分割により filterSlotTest 側へ移ったソース領域の NULL 検査経路を補う確認
TEST(filterSourceTestSupplement, publish_rejects_null_source_pointer)
{
    // Arrange
    alignas(8) unsigned char source[256] = {};
    unsigned char image[64] = {};

    // Pre-Assert

    // Act
    int ret =
        cplat_string_catalog_filter_source_publish(source + 1, sizeof(source) - 1U, image, sizeof(image), 1U, nullptr,
                                                   nullptr); // [手順] - 未整列のソース領域で publish() を呼ぶ。

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, ret); // [確認_異常系] - NULL ソース領域で INVALID_ARGUMENT を返すこと。
}
