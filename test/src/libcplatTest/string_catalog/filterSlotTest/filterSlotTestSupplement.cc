#include <testfw.h>

#include "filterTestSupport.h"
#include "gen/filter_test_trace.h"

#include <cplat/base/result.h>
#include <cplat/string_catalog/filter.h>

#include <cstring>

using namespace filter_test;

// 分割により別ディレクトリへ移った describe_line() の基本経路と、
// 論理演算の簡約・不正ソース ヘッダー寸法の検出経路を補う確認
TEST(filterSlotTestSupplement, describe_line_logic_and_mismatched_source_header)
{
    // Arrange
    cplat_string_catalog_filter_slot *slot = nullptr;
    unsigned char image[kImageSize] = {};
    char buf[256] = {};
    // [状態] - フィルター スロットを作成する。
    // [状態確認] - filter_test_trace_create_filter() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, filter_test_trace_create_filter(nullptr, kLineCapacity, kLineSize, &slot));
    // [状態] - 論理和を含む条件式をコンパイルする。
    // [状態確認] - compile_single_line() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK,
              compile_single_line("!(key == FILTER_TEST_TRACE_KEY_JOB_FAILED) || "
                                  "(category <= 2 && category >= 1)",
                                  image));
    // [状態] - 条件式をスロットに適用する。
    // [状態確認] - cplat_string_catalog_filter_slot_apply() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK,
              cplat_string_catalog_filter_slot_apply(slot, image, sizeof(image), nullptr, 0U, nullptr));

    // 寸法の異なるヘッダーを持つソース領域を結び付けて取り込み時のエラーを記録させる。
    alignas(8) unsigned char source[CPLAT_STRING_CATALOG_FILTER_SOURCE_SIZE(kLineCapacity, kLineSize)] = {};
    uint64_t catalog_id = 0U;
    // [状態] - カタログ ID を取得する。
    // [状態確認] - cplat_string_catalog_filter_get_catalog_id() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_get_catalog_id(filter_test_trace_catalog(), &catalog_id));
    // [状態] - 条件式をソース領域に書き込む。
    // [状態確認] - cplat_string_catalog_filter_source_publish() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_source_publish(source, sizeof(source), image, sizeof(image),
                                                                   catalog_id, nullptr, nullptr));
    // 別ライン幅で作り直したスロットに結び付けて、取り込み時に寸法不一致を記録させる。
    cplat_string_catalog_filter_slot *small_slot = nullptr;
    // [状態] - 行幅を半分にしたスロットを作成する。
    // [状態確認] - filter_test_trace_create_filter() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, filter_test_trace_create_filter(nullptr, kLineCapacity, kLineSize / 2U, &small_slot));

    // Pre-Assert

    // Act
    int ret_null = cplat_string_catalog_filter_slot_describe_line(nullptr, 0U, buf, sizeof(buf)); // [手順] - NULL スロットで describe_line() を呼ぶ。
    int ret_oob = cplat_string_catalog_filter_slot_describe_line(slot, 99U, buf, sizeof(buf)); // [手順] - 範囲外行番号で describe_line() を呼ぶ。
    int ret_ok = cplat_string_catalog_filter_slot_describe_line(slot, 0U, buf, sizeof(buf)); // [手順] - 有効な行で describe_line() を呼ぶ。

    int ret_attach = cplat_string_catalog_filter_slot_attach_source(small_slot, source, sizeof(source), nullptr); // [手順] - 寸法が異なるソース領域で attach_source() を呼ぶ。
    int matched = 0;
    (void)cplat_string_catalog_filter_slot_format(small_slot, buf, sizeof(buf), &matched,
                                                   FILTER_TEST_TRACE_KEY_JOB_FAILED, (uint64_t)1U, 2,
                                                   FILTER_TEST_CONTEXT_ARGS(1)); // [手順] - 取り込みを発生させるために format() を呼ぶ。
    cplat_string_catalog_filter_source_status st = {};
    // [手順] - 行幅を半分にしたスロットを作成する。
    // [確認_正常系] - cplat_string_catalog_filter_slot_get_source_status() が CPLAT_OK を返すこと。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_get_source_status(small_slot, &st));

    // Assert
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, ret_null); // [確認_異常系] - NULL スロットで INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, ret_oob); // [確認_異常系] - 範囲外行番号で INVALID_ARGUMENT を返すこと。
    EXPECT_EQ(CPLAT_OK, ret_ok); // [確認_正常系] - 有効な行の説明文取得が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, ret_attach); // [確認_正常系] - 領域自体が十分なため attach_source() は CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, st.last_result); // [確認_異常系] - 取り込み時の寸法不一致が CORRUPT_DESCRIPTOR として記録されること。

    // Cleanup
    cplat_string_catalog_filter_slot_dispose(&small_slot);
    cplat_string_catalog_filter_slot_dispose(&slot);
}
