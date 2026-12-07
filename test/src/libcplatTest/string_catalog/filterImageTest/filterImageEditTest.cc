#include <testfw.h>

#include "filterTestSupport.h"

#include <cplat/base/result.h>

#include <cstring>

using namespace filter_test;

class filterImageEditTest : public Test
{
};

// 行の削除で、後続の行が 1 つ前へ詰まることの確認
TEST_F(filterImageEditTest, remove_line_shifts_following_lines)
{
    // Arrange
    static unsigned char image[kImageSize];
    const char *lines[] = {"key == 1", "key == 2", "key == 3"};
    cplat_string_catalog_filter_info actual_info;
    char actual_line0[kLineWidth];
    char actual_line1[kLineWidth];
    int actual_remove_ret;

    ASSERT_EQ(CPLAT_OK, compile_lines(lines, 3U, image)); // [状態] - 3 行の条件式をコンパイルする。
    // [状態確認] - compile_lines() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    actual_remove_ret = cplat_string_catalog_filter_remove_line(
        image, kImageSize,
        1U); // [手順] - 行 1 ("key == 2") を指定して cplat_string_catalog_filter_remove_line() を呼び出す。
    (void)cplat_string_catalog_filter_get_info(
        image, kImageSize,
        &actual_info); // [手順] - イメージとそのサイズを指定して cplat_string_catalog_filter_get_info() を呼び出す。
    (void)cplat_string_catalog_filter_decompile_line(
        image, kImageSize, 0U, actual_line0,
        sizeof(actual_line0)); // [手順] - 行 0 を指定して cplat_string_catalog_filter_decompile_line() を呼び出す。
    (void)cplat_string_catalog_filter_decompile_line(
        image, kImageSize, 1U, actual_line1,
        sizeof(actual_line1)); // [手順] - 行 1 を指定して cplat_string_catalog_filter_decompile_line() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_remove_ret); // [確認_正常系] - cplat_string_catalog_filter_remove_line() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        2U,
        actual_info
            .line_count); // [確認_正常系] - actual_info.line_count が 2U であること。(削除で格納数が 3 から 1 件減ったことの確認)
    EXPECT_STREQ("key == 1", actual_line0); // [確認_正常系] - actual_line0 が "key == 1" であること。
    EXPECT_STREQ("key == 3", actual_line1); // [確認_正常系] - actual_line1 が "key == 3" であること。
}
