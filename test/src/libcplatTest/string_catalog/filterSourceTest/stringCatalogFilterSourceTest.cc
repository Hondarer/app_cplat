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

#include "../filter_test_support/stringCatalogFilterSourceTestSupport.h"

// 公開で、不正な入力と異なる形式の領域を拒否し、領域を変更しないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, publish_rejects_invalid_input_without_change)
{
    // Arrange
    unsigned char expected_source[kSourceSize];
    int actual_null_ret;
    int actual_small_ret;
    int actual_corrupt_image_ret;
    int actual_foreign_ret;
    // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));
    header()->signature = 0x12345678U; // [状態] - 異なる形式の署名を置く。
    memcpy(expected_source, source_, sizeof(source_));

    // Pre-Assert

    // Act
    actual_null_ret = cplat_string_catalog_filter_source_publish(
        nullptr, sizeof(source_), image_, sizeof(image_), catalog_id_, nullptr,
        nullptr); // [手順] - 領域に nullptr を指定して cplat_string_catalog_filter_source_publish() を呼び出す。
    actual_small_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_) - 1U, image_, sizeof(image_), catalog_id_, nullptr,
        nullptr); // [手順] - 小さい領域を指定して cplat_string_catalog_filter_source_publish() を呼び出す。
    image_[CPLAT_STRING_CATALOG_FILTER_HEADER_SIZE] ^= 0xFFU;
    actual_corrupt_image_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, nullptr,
        nullptr); // [手順] - 壊れたイメージを指定して cplat_string_catalog_filter_source_publish() を呼び出す。
    image_[CPLAT_STRING_CATALOG_FILTER_HEADER_SIZE] ^= 0xFFU;
    actual_foreign_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, nullptr,
        nullptr); // [手順] - 異なる形式の領域を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    // [確認_異常系] - 領域に nullptr を指定した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_ret);
    // [確認_異常系] - 小さい領域を指定した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_small_ret);
    // [確認_異常系] - 壊れたイメージを公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_corrupt_image_ret);
    // [確認_異常系] - 異なる形式の領域へ公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_foreign_ret);
    // [確認_異常系] - memcmp() の戻り値が 0 であること。(領域を変更しないことの確認)
    EXPECT_EQ(0, memcmp(expected_source, source_, sizeof(source_)));
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開の情報を、未公開、公開済み、書き込み中、異なる形式の各状態で返すことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, get_info_reports_each_state)
{
    // Arrange
    cplat_string_catalog_filter_source_info actual_unpublished;
    cplat_string_catalog_filter_source_info actual_published;
    cplat_string_catalog_filter_source_info actual_writing;
    cplat_string_catalog_filter_source_info actual_foreign;
    uint64_t published_revision = 0U;
    int actual_unpublished_ret;
    int actual_published_ret;
    int actual_writing_ret;
    int actual_foreign_ret;

    // Pre-Assert

    // Act
    actual_unpublished_ret = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &actual_unpublished); // [手順] - 未公開の領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。
    int actual_ret_publish =
        publish_line("category <= 2", &published_revision); // [手順] - 条件を指定して publish_line() を呼び出す。
    ASSERT_EQ(CPLAT_OK, actual_ret_publish); // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    actual_published_ret = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &actual_published); // [手順] - 公開済みの領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。
    cplat_atomic_store_u64(&header()->published_revision, published_revision | 1U, CPLAT_MEMORY_ORDER_RELAXED);
    actual_writing_ret = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &actual_writing); // [手順] - 書き込み中の領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。
    cplat_atomic_store_u64(&header()->published_revision, published_revision, CPLAT_MEMORY_ORDER_RELAXED);
    header()->signature = 0x12345678U;
    actual_foreign_ret = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &actual_foreign); // [手順] - 異なる形式の領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。

    // Assert
    // [確認_正常系] - 未公開の cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_unpublished_ret);
    // [確認_正常系] - actual_unpublished.published_revision が 0U であること。(未公開の版番号が 0 であることの確認)
    EXPECT_EQ(0U, actual_unpublished.published_revision);
    // [確認_正常系] - 公開済みの cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_published_ret);
    // [確認_正常系] - actual_published.published_revision が published_revision と一致すること。(公開した版番号を返すことの確認)
    EXPECT_EQ(published_revision, actual_published.published_revision);
    // [確認_正常系] - actual_published.line_capacity が kLineCapacity と一致すること。(行数の上限を返すことの確認)
    EXPECT_EQ((uint32_t)kLineCapacity, actual_published.line_capacity);
    // [確認_正常系] - actual_published.line_size が kLineSize と一致すること。(行幅を返すことの確認)
    EXPECT_EQ((uint32_t)kLineSize, actual_published.line_size);
    // [確認_正常系] - actual_published.publisher_process_id が 0U 以外であること。(プロセス ID を返すことの確認)
    EXPECT_NE(0U, actual_published.publisher_process_id);
    // [確認_正常系] - (long long)actual_published.published_realtime.tv_sec が 0 以外であること。(実時刻を返すことの確認)
    EXPECT_NE(0, (long long)actual_published.published_realtime.tv_sec);
    // [確認_異常系] - 書き込み中の cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, actual_writing_ret);
    // [確認_異常系] - 異なる形式の cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_foreign_ret);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 前回の版番号が大きい領域 (再起動を越えて残ったファイルのマップ) でも、版番号が前回の値から増え続けることの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, publish_continues_from_carried_over_revision)
{
    // Arrange
    const uint64_t carried_over = UINT64_C(0x4000000000000000);
    uint64_t actual_revision = 0U;
    int actual_matched = 0;
    // [状態] - 以前の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category >= 3"));
    cplat_atomic_store_u64(&header()->published_revision, carried_over,
                           CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 前回の版番号を大きな値にする。
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

    // Pre-Assert

    // Act
    int actual_ret_publish =
        publish_line("category <= 2", &actual_revision); // [手順] - 新しい条件を指定して publish_line() を呼び出す。
    ASSERT_EQ(CPLAT_OK, actual_ret_publish);  // [確認_正常系] - publish_line() の戻り値が CPLAT_OK であること。
    (void)format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    // [確認_正常系] - actual_revision が carried_over + 2U と一致すること。(前回の値に 2 を加えたことの確認)
    EXPECT_EQ(carried_over + 2U, actual_revision);
    // [確認_正常系] - actual_matched が 0 以外であること。(新しい条件を取り込んだことの確認)
    EXPECT_NE(0, actual_matched);
    EXPECT_EQ(
        actual_revision,
        // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
        source_status()
            .taken_revision); // [確認_正常系] - source_status().taken_revision が actual_revision と一致すること。(新しい版番号を取り込み済みとしたことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 版番号が上限に達した領域では、0 でない最小の偶数へ戻り、読み取り側が取り込むことの確認
// 読み取り側は上限の手前の版番号を取り込み済みとし、戻った値と一致しないようにする
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, publish_wraps_around_at_upper_limit)
{
    const uint64_t limits[] = {UINT64_MAX - 1U, UINT64_MAX};

    for (const uint64_t limit : limits)
    {
        SCOPED_TRACE(limit);

        // Arrange
        uint64_t actual_revision = 0U;
        int actual_matched = 0;
        memset(source_, 0, sizeof(source_));
        cplat_atomic_store_u64(&header()->published_revision, UINT64_MAX - 5U,
                               CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 上限の手前の版番号にする。
        // [状態] - 以前の条件を上限の手前の版番号で公開する。
        // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, publish_line("category >= 3"));
        // [状態] - 結び付ける。
        // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));
        // [状態] - 以前の条件を取り込む。
        // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched));
        cplat_atomic_store_u64(
            &header()->published_revision, limit,
            CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 版番号を上限 (偶数) または上限で書き込み中 (奇数) にする。

        // Pre-Assert

        // Act
        int actual_ret_publish = publish_line(
            "category <= 2", &actual_revision); // [手順] - 新しい条件を指定して publish_line() を呼び出す。
        // [確認_正常系 回数=2] - publish_line() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, actual_ret_publish);
        actual_matched = 0;
        (void)format_job_failed(
            &actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

        // Assert
        // [確認_正常系 回数=2] - actual_revision が 2U であること。(未公開を表す 0 を避け、最小の偶数 2 へ戻ったことの確認)
        EXPECT_EQ(2U, actual_revision);
        // [確認_正常系 回数=2] - actual_matched が 0 以外であること。(戻った版番号の条件を取り込んだことの確認)
        EXPECT_NE(0, actual_matched);
        EXPECT_EQ(
            actual_revision,
            // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status 回数=2]
            source_status()
                .taken_revision); // [確認_正常系 回数=2] - source_status().taken_revision が actual_revision と一致すること。(戻った版番号を取り込み済みとしたことの確認)
    }
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 形式版や大きさが異なるヘッダーの公開内容は、フィルター オブジェクトを読まずに記録することの確認
// 形式版の不一致は CPLAT_ERR_VERSION_MISMATCH、そのほかの不一致は CPLAT_ERR_CORRUPT_DESCRIPTOR で区別する
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, foreign_header_is_recorded_without_taking)
{
    struct header_change
    {
        const char *label;
        void (*apply)(string_catalog_filter_source_header *);
        int expected_result;
        unsigned int pad;
    };
    const header_change changes[] = {
        {"format_version", [](string_catalog_filter_source_header *h) { h->format_version = 2U; },
         CPLAT_ERR_VERSION_MISMATCH, 0U},
        {"header_size", [](string_catalog_filter_source_header *h) { h->header_size = 32U; },
         CPLAT_ERR_CORRUPT_DESCRIPTOR, 0U},
        {"line_size", [](string_catalog_filter_source_header *h) { h->line_size = h->line_size + 8U; },
         CPLAT_ERR_CORRUPT_DESCRIPTOR, 0U},
    };

    for (const header_change &change : changes)
    {
        SCOPED_TRACE(change.label);

        // Arrange
        uint64_t published_revision = 0U;
        int actual_matched = 1;
        memset(source_, 0, sizeof(source_));
        // [状態] - 条件を公開する。
        // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision));
        change.apply(header()); // [状態] - ヘッダーを異なる版や大きさに書き換える。
        // [状態] - 結び付ける。
        // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

        // Pre-Assert

        // Act
        (void)format_job_failed(
            &actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

        // Assert
        // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status 回数=3]
        cplat_string_catalog_filter_source_status status = source_status();
        // [確認_異常系 回数=3] - actual_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
        EXPECT_EQ(0, actual_matched);
        // [確認_異常系 回数=3] - status.taken_revision が published_revision と一致すること。(版番号を記録し、繰り返し試みないことの確認)
        EXPECT_EQ(published_revision, status.taken_revision);
        // [確認_異常系 回数=3] - status.last_result が change.expected_result と一致すること。(不一致の種類を記録したことの確認)
        EXPECT_EQ(change.expected_result, status.last_result);
    }
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// カタログの識別値は同じ定義で同じ値になり、異なるカタログでは異なる値になることの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, catalog_id_is_stable_and_distinguishes_catalogs)
{
    // Arrange
    uint64_t actual_again = 0U;
    uint64_t actual_other = 0U;

    // Pre-Assert

    // Act
    int actual_again_ret = cplat_string_catalog_filter_get_catalog_id(
        filter_test_trace_catalog(),
        &actual_again); // [手順] - 同じカタログを指定して再度 cplat_string_catalog_filter_get_catalog_id() を呼び出す。
    int actual_other_ret = cplat_string_catalog_filter_get_catalog_id(
        filter_test_catalog(),
        &actual_other); // [手順] - 別のカタログを指定して cplat_string_catalog_filter_get_catalog_id() を呼び出す。
    int actual_null_ret = cplat_string_catalog_filter_get_catalog_id(
        nullptr,
        &actual_other); // [手順] - nullptr を指定して cplat_string_catalog_filter_get_catalog_id() を呼び出す。

    // Assert
    // [確認_正常系] - 同じカタログで求め直した cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_again_ret);
    // [確認_正常系] - 別のカタログで求めた cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_other_ret);
    EXPECT_NE(0U, catalog_id_); // [確認_正常系] - catalog_id_ が 0U 以外であること。(識別値が 0 にならないことの確認)
    // [確認_正常系] - actual_again が catalog_id_ と一致すること。(同じ定義で同じ値になることの確認)
    EXPECT_EQ(catalog_id_, actual_again);
    // [確認_正常系] - actual_other が catalog_id_ 以外であること。(異なるカタログで異なる値になることの確認)
    EXPECT_NE(catalog_id_, actual_other);
    // [確認_異常系] - nullptr を指定した cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_null_ret);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開でカタログの識別値に 0 を指定した場合は拒否し、指定した識別値をヘッダーへ記録することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, publish_records_catalog_id_and_rejects_zero)
{
    // Arrange
    cplat_string_catalog_filter_source_info actual_info;
    // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));

    // Pre-Assert

    // Act
    int actual_zero_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), 0U, nullptr,
        nullptr); // [手順] - 識別値 0 を指定して cplat_string_catalog_filter_source_publish() を呼び出す。
    int actual_ret_publish = publish_line("category <= 2"); // [手順] - 識別値を指定して publish_line() を呼び出す。
    ASSERT_EQ(CPLAT_OK, actual_ret_publish); // [確認_正常系] - publish_line() の戻り値が CPLAT_OK であること。
    int actual_ret_info = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &actual_info); // [手順] - 公開の情報を読むために領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。
    // [状態確認] - cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_info);

    // Assert
    // [確認_異常系] - 識別値 0 で公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_zero_ret);
    // [確認_正常系] - actual_info.catalog_id が catalog_id_ と一致すること。(指定した識別値を記録したことの確認)
    EXPECT_EQ(catalog_id_, actual_info.catalog_id);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 時計失敗時に公開中のフィルターと版番号を変更しないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, clock_failure_preserves_published_source)
{
    // Arrange
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    unsigned char previous[kSourceSize];
    memcpy(previous, source_, sizeof(previous));
    uint64_t revision = 99;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_utc_time_now() が 1 回呼び出されること。(公開時刻を 1 回取得することの確認)
    // [Pre-Assert手順] - cplat_utc_time_now() から CPLAT_ERR_UNKNOWN を返す。
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_)).WillOnce(Return(CPLAT_ERR_UNKNOWN));

    // Act
    int result = publish_line("category <= 1", &revision); // [手順] - 差し替え時の時計取得を失敗させる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);                      // [確認_異常系] - 時計の失敗を返すこと。
    EXPECT_EQ(0, memcmp(previous, source_, sizeof(previous))); // [確認_異常系] - 公開済みの内容を変更しないこと。
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]
