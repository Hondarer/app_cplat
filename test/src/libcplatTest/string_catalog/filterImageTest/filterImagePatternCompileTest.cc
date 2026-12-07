#include <testfw.h>
/* テスト対象が呼び出す cplat_regex_* の mock。Windows で実装オブジェクトを取り込むため、ヘッダーを取り込む */
#include <mock_cplat.h>

#include "filterTestSupport.h"

/* パターンの定数と見出しを確かめ、書き換えるため、モジュール私有ヘッダーを取り込む */
#include "filter.h"

#include <cplat/base/result.h>

#include <cstdint>
#include <cstring>

using namespace filter_test;

namespace
{
/** 行レコードの見出しと全体のハッシュ値を計算し直し、ハッシュ値の確認では拒否されない状態にします。 */
void rehash(unsigned char *image, unsigned char *record)
{
    string_catalog_filter_record_header record_header;
    string_catalog_filter_image_header image_header;

    string_catalog_filter_read_record_header(record, &record_header);
    record_header.line_hash = string_catalog_filter_compute_line_hash(record, (uint32_t)kLineWidth);
    string_catalog_filter_write_record_header(record, &record_header);
    string_catalog_filter_read_image_header(image, &image_header);
    string_catalog_filter_update_content_hash(image, &image_header);
}
} // namespace

class filterImagePatternCompileTest : public Test
{
  protected:
    unsigned char image_[kImageSize];

    // [サブ手順 名前=filterImagePatternCompileTest.SetUp]
    void SetUp() override
    {
        std::memset(image_, 0, sizeof(image_));
    }
    // [サブ手順終了]

    /** 1 行をコンパイルし、無効になった場合の原因を返します。 */
    cplat_string_catalog_filter_line_error compile_error_of(const char *text)
    {
        cplat_string_catalog_filter_diagnostic diagnostic;
        std::size_t invalid_count = 0U;

        std::memset(&diagnostic, 0, sizeof(diagnostic));
        (void)compile_single_line(text, image_, kImageSize, kLineWidth, kLineCapacity, &diagnostic, 1U, &invalid_count);
        if (invalid_count == 0U)
        {
            return CPLAT_STRING_CATALOG_FILTER_LINE_ERROR_NONE;
        }
        return diagnostic.error;
    }
};

// パターンを含む条件式をデコンパイルし、再コンパイルすると元と同じ表現になることの確認
// [サブ手順参照 名前=filterImagePatternCompileTest.SetUp]
TEST_F(filterImagePatternCompileTest, decompiled_pattern_recompiles_to_same_bytes)
{
    // Arrange
    static unsigned char recompiled[kImageSize];
    char actual_text[kLineWidth];

    ASSERT_EQ(CPLAT_OK, compile_single_line("arg.job_name matches \"^imp\\\\.[0-9]+\\\"x\" || id matches_i \"0005$\"",
                                            image_)); // [状態] - エスケープを含むパターンをコンパイルする。
    // [状態確認] - エスケープを含むパターンをコンパイルした compile_single_line() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret_decompile = cplat_string_catalog_filter_decompile_line(
        image_, kImageSize, 0U, actual_text,
        sizeof(actual_text)); // [手順] - 行 0 を指定して cplat_string_catalog_filter_decompile_line() を呼び出す。
    ASSERT_EQ(
        CPLAT_OK,
        actual_ret_decompile); // [確認_正常系] - cplat_string_catalog_filter_decompile_line() の戻り値が CPLAT_OK であること。
    int actual_ret_recompile = compile_single_line(
        actual_text, recompiled); // [手順] - 復元した条件式を指定して compile_single_line() を呼び出す。

    // Assert
    ASSERT_EQ(
        CPLAT_OK,
        actual_ret_recompile); // [確認_正常系] - 復元した条件式を再コンパイルした compile_single_line() の戻り値が CPLAT_OK であること。
    EXPECT_STREQ(
        "arg.job_name matches \"^imp\\\\.[0-9]+\\\"x\" || id matches_i \"0005$\"",
        actual_text); // [確認_正常系] - actual_text が "arg.job_name matches \"^imp\\\\.[0-9]+\\\"x\" || id matches_i \"0005$\"" であること。(元の表記へ復元したことの確認)
    EXPECT_EQ(
        0,
        std::memcmp(
            filter_test_record_address(image_, kLineWidth, 0U), filter_test_record_address(recompiled, kLineWidth, 0U),
            CPLAT_STRING_CATALOG_FILTER_RECORD_SIZE(
                kLineWidth))); // [確認_正常系] - std::memcmp() の戻り値が 0 であること。(元と同じ表現であることの確認)
}

// パターンの番号が見出しのパターンの数を超える場合は、構造の検査で拒否することの確認
// [サブ手順参照 名前=filterImagePatternCompileTest.SetUp]
TEST_F(filterImagePatternCompileTest, pattern_slot_beyond_count_is_rejected)
{
    // Arrange
    string_catalog_filter_record_header header;
    unsigned char *record;
    int actual_ret;

    ASSERT_EQ(CPLAT_OK, compile_single_line("id matches \"0005$\"",
                                            image_)); // [状態] - パターンを 1 個含む条件式をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    record = filter_test_record_address(image_, kLineWidth, 0U);

    // Pre-Assert

    // Act
    string_catalog_filter_read_record_header(record, &header);
    header.pattern_count = 0U;
    string_catalog_filter_write_record_header(
        record,
        &header); // [手順] - 見出しのパターンの数を 0 にしたヘッダーを指定して string_catalog_filter_write_record_header() を呼び出す。
    rehash(image_, record); // [手順] - 書き換えたレコードを指定して rehash() を呼び出す。
    actual_ret = cplat_string_catalog_filter_validate(
        image_,
        kImageSize); // [手順] - イメージとそのサイズを指定して cplat_string_catalog_filter_validate() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        actual_ret); // [確認_異常系] - cplat_string_catalog_filter_validate() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
}
