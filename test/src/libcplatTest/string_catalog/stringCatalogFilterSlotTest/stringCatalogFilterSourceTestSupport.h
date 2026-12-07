#ifndef STRING_CATALOG_FILTER_SOURCE_TEST_SUPPORT_H
#define STRING_CATALOG_FILTER_SOURCE_TEST_SUPPORT_H

#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include <mock_cplat.h>

#include "filterTestSupport.h"

#include "filter_test_catalog.h"
#include "gen/filter_test_trace.h"

/* 版番号と署名を書き換えるため、モジュール私有ヘッダーを取り込む */
#include "filter.h"

#include <cplat/base/result.h>
#include <cplat/sync/atomic.h>

#include <cstdint>
#include <cstring>

using namespace filter_test;
using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;

namespace
{
/** テストで使用するソース領域のバイト数です。 */
constexpr std::size_t kSourceSize = CPLAT_STRING_CATALOG_FILTER_SOURCE_SIZE(kLineCapacity, kLineWidth);
} // namespace

class stringCatalogFilterSourceTest : public Test
{
  protected:
    NiceMock<Mock_cplat> mock_cplat;

    /** ソース領域です。版番号をアトミックに読み書きするため、8 バイト境界に置きます。 */
    alignas(8) unsigned char source_[kSourceSize];

    /** 公開するフィルター オブジェクトです。 */
    unsigned char image_[kImageSize];

    /** 組み立てた文字列の格納先です。 */
    char dest_[256];

    cplat_string_catalog_filter_slot *slot_ = nullptr;

    /** テスト用カタログの識別値です。公開で指定します。 */
    uint64_t catalog_id_ = 0U;

    // [サブ手順 名前=stringCatalogFilterSourceTest.SetUp]
    void SetUp() override
    {
        memset(source_, 0, sizeof(source_));
        memset(image_, 0, sizeof(image_));
        // [状態確認] - cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_get_catalog_id(filter_test_trace_catalog(), &catalog_id_));
        // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(
                                filter_test_trace_catalog(), filter_test_trace_key_names(),
                                filter_test_trace_key_name_count(), nullptr, kLineCapacity, kLineWidth, &slot_));
    }
    // [サブ手順終了]

    // [サブ手順 名前=stringCatalogFilterSourceTest.TearDown]
    void TearDown() override
    {
        cplat_string_catalog_filter_slot_dispose(&slot_);
    }
    // [サブ手順終了]

    string_catalog_filter_source_header *header()
    {
        return reinterpret_cast<string_catalog_filter_source_header *>(source_);
    }

    /** 条件式 1 行をコンパイルして、ソース領域へ公開します。 */
    int publish_line(const char *text, uint64_t *revision_out = nullptr)
    {
        int ret = compile_single_line(text, image_);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
        return cplat_string_catalog_filter_source_publish(source_, sizeof(source_), image_, sizeof(image_), catalog_id_,
                                                          nullptr, revision_out);
    }

    /** WARNING の JOB_FAILED を判定付きで組み立て、一致結果を返します。 */
    int format_job_failed(int *matched_out)
    {
        return cplat_string_catalog_filter_slot_format(slot_, dest_, sizeof(dest_), matched_out,
                                                       FILTER_TEST_TRACE_KEY_JOB_FAILED, (uint64_t)5U, 2,
                                                       FILTER_TEST_CONTEXT_ARGS(7));
    }

    // [サブ手順 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status source_status()
    {
        cplat_string_catalog_filter_source_status status;
        memset(&status, 0xFF, sizeof(status));
        // [状態確認] - cplat_string_catalog_filter_slot_get_source_status() の戻り値が CPLAT_OK であること。
        EXPECT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_get_source_status(slot_, &status));
        return status;
    }
    // [サブ手順終了]
};

#endif /* STRING_CATALOG_FILTER_SOURCE_TEST_SUPPORT_H */
