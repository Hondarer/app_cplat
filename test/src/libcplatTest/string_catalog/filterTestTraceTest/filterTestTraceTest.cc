#include <testfw.h>
#include <mock_cplat.h>

#include "gen/filter_test_trace.h"

#include <cplat/base/result.h>
#include <cplat/string_catalog/string_catalog.h>

using testing::_;
using testing::NiceMock;
using testing::Return;

// 生成した filter_test_trace カタログの整合性と基本 API の確認
TEST(filterTestTraceTest, catalog_is_consistent_and_accessors_work)
{
    // Arrange
    int invalid_key = -1;
    cplat_string_catalog_language invalid_lang = CPLAT_STRING_CATALOG_LANGUAGE_NEUTRAL;

    // Pre-Assert

    // Act
    int verify_ret = filter_test_trace_verify(&invalid_key, &invalid_lang); // [手順] - 生成カタログの整合性を検証する。
    const cplat_string_catalog *catalog = filter_test_trace_catalog(); // [手順] - カタログ識別オブジェクトを取得する。
    int entry_count = filter_test_trace_entry_count();                 // [手順] - 項目数を取得する。
    size_t key_name_count = filter_test_trace_key_name_count();        // [手順] - キー名表の件数を取得する。

    // Assert
    EXPECT_EQ(CPLAT_OK, verify_ret); // [確認_正常系] - 整合性検証が CPLAT_OK を返すこと。
    EXPECT_NE(nullptr, catalog);     // [確認_正常系] - カタログ識別オブジェクトが非 NULL であること。
    EXPECT_GT(entry_count, 0);       // [確認_正常系] - 項目数が 1 以上であること。
    EXPECT_EQ(static_cast<size_t>(entry_count),
              key_name_count); // [確認_正常系] - 項目数とキー名表の件数が一致すること。
}

// 生成したトレーサー設定・取得およびフィルター スロット作成 API の確認
TEST(filterTestTraceTest, tracer_and_filter_accessors_work)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    uint64_t dummy_tracer_storage = 0U;
    auto *dummy_tracer = reinterpret_cast<cplat_tracer *>(&dummy_tracer_storage);
    cplat_string_catalog_filter_slot *slot = nullptr;
    // [状態] - cplat_tracer_write_at() の既定の戻り値を CPLAT_OK にする。
    ON_CALL(mock_cplat, cplat_tracer_write_at(_, _, _, _)).WillByDefault(Return(CPLAT_OK));

    // Pre-Assert

    // Act
    filter_test_trace_set_tracer(dummy_tracer);                // [手順] - トレーサーを設定する。
    cplat_tracer *got_tracer = filter_test_trace_get_tracer(); // [手順] - 設定したトレーサーを取得する。
    int create_ret = filter_test_trace_create_filter(nullptr, 4U, 256U, &slot); // [手順] - スロットを作成する。
    int set_ret = filter_test_trace_set_filter(slot);                           // [手順] - スロットを接続する。
    cplat_string_catalog_filter_slot *got_filter =
        filter_test_trace_get_filter();                     // [手順] - 接続中スロットを取得する。
    int detach_ret = filter_test_trace_set_filter(nullptr); // [手順] - 接続を解除する。
    filter_test_trace_set_tracer(nullptr);                  // [手順] - トレーサー設定を解除する。

    // Assert
    EXPECT_EQ(dummy_tracer, got_tracer); // [確認_正常系] - 取得したトレーサーが設定値と一致すること。
    EXPECT_EQ(CPLAT_OK, create_ret);     // [確認_正常系] - スロット作成が CPLAT_OK を返すこと。
    EXPECT_EQ(CPLAT_OK, set_ret);        // [確認_正常系] - スロット接続が CPLAT_OK を返すこと。
    EXPECT_EQ(slot, got_filter);         // [確認_正常系] - 取得したスロットが接続値と一致すること。
    EXPECT_EQ(CPLAT_OK, detach_ret);     // [確認_正常系] - 接続解除が CPLAT_OK を返すこと。

    // Cleanup
    cplat_string_catalog_filter_slot_dispose(&slot);
}
