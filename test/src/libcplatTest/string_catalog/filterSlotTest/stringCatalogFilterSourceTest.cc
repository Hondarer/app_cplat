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

// 公開した条件を、次の判定付きの組み立てで取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, format_takes_published_conditions)
{
    // Arrange
    uint64_t published_revision = 0U;
    int actual_ret;
    int actual_matched = 0;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision));
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

    // Pre-Assert

    // Act
    actual_ret =
        format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status status = source_status();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - format_job_failed() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - actual_matched が 0 以外であること。(公開した条件で一致したことの確認)
    EXPECT_NE(0, actual_matched);
    // [確認_正常系] - status.taken_revision が published_revision と一致すること。(版番号を取り込み済みとしたことの確認)
    EXPECT_EQ(published_revision, status.taken_revision);
    EXPECT_EQ(CPLAT_OK, status.last_result); // [確認_正常系] - status.last_result が CPLAT_OK であること。
    // [確認_正常系] - status.last_invalid_count が 0U であること。(無効にした行がないことの確認)
    EXPECT_EQ(0U, status.last_invalid_count);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 版番号が変わらない場合は、ロックを取らずに判定することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, unchanged_revision_skips_lock)
{
    // Arrange
    int actual_matched = 0;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));
    // [状態] - 1 回目の組み立てで取り込む。
    // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched));

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が呼び出されないこと。(版番号が変わらない場合は取り込みのロックを試みないことの確認)

    // Act
    actual_matched = 0;
    (void)format_job_failed(&actual_matched); // [手順] - 2 回目の呼び出しとして format_job_failed() を呼び出す。

    // Assert
    // [確認_正常系] - actual_matched が 0 以外であること。(取り込み済みの条件で一致したことの確認)
    EXPECT_NE(0, actual_matched);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開し直した条件を取り込み、版番号が増加することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, republished_conditions_replace_previous)
{
    // Arrange
    uint64_t first_revision = 0U;
    uint64_t second_revision = 0U;
    int actual_matched = 0;
    // [状態] - 1 回目の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &first_revision));
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));
    // [状態] - 1 回目の条件を取り込む。
    // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched));
    // [状態] - 2 回目の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category >= 3", &second_revision));

    // Pre-Assert

    // Act
    actual_matched = 1;
    (void)format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    // [確認_正常系] - first_revision が 2U であること。(未公開の領域への最初の公開の版番号が 2 であることの確認)
    EXPECT_EQ(2U, first_revision);
    // [確認_正常系] - second_revision が 4U であること。(公開のたびに 2 ずつ増えたことの確認)
    EXPECT_EQ(4U, second_revision);
    // [確認_正常系] - actual_matched が 0 であること。(2 回目の条件で判定し、一致しないことの確認)
    EXPECT_EQ(0, actual_matched);
    EXPECT_EQ(
        second_revision,
        // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
        source_status()
            .taken_revision); // [確認_正常系] - source_status().taken_revision が second_revision と一致すること。(2 回目の版番号を取り込み済みとしたことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 版番号が奇数 (書き込み中) の間は取り込まず、次の公開で回復することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, writing_source_is_not_taken_until_next_publish)
{
    // Arrange
    uint64_t published_revision = 0U;
    uint64_t recovered_revision = 0U;
    int actual_matched_while_writing = 1;
    int actual_matched_after_recovery = 0;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision));
    cplat_atomic_store_u64(&header()->published_revision, published_revision | 1U,
                           CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 書き込みの途中で中断した状態にする。
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

    // Pre-Assert

    // Act
    (void)format_job_failed(
        &actual_matched_while_writing); // [手順] - 書き込み中の状態で format_job_failed() を呼び出す。
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    uint64_t taken_while_writing = source_status().taken_revision;
    int actual_ret_republish = publish_line(
        "category <= 2", &recovered_revision); // [手順] - 条件を再公開するために publish_line() を呼び出す。
    // [確認_正常系] - 公開し直した publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_republish);
    (void)format_job_failed(&actual_matched_after_recovery); // [手順] - 公開後の状態で format_job_failed() を呼び出す。

    // Assert
    // [確認_異常系] - actual_matched_while_writing が 0 であること。(書き込み中は取り込まず、以前の条件で判定したことの確認)
    EXPECT_EQ(0, actual_matched_while_writing);
    // [確認_異常系] - taken_while_writing が 0U であること。(書き込み中は取り込み済みとしないことの確認)
    EXPECT_EQ(0U, taken_while_writing);
    // [確認_正常系] - recovered_revision が published_revision + 2U と一致すること。(中断前の版番号に 2 を加えたことの確認)
    EXPECT_EQ(published_revision + 2U, recovered_revision);
    // [確認_正常系] - actual_matched_after_recovery が 0 以外であること。(公開し直した条件を取り込んだことの確認)
    EXPECT_NE(0, actual_matched_after_recovery);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 複製の間に公開が重なった場合は取り込まず、次の判定で取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, torn_copy_is_discarded_and_retried)
{
    // Arrange
    int actual_matched_torn = 1;
    int actual_matched_retry = 0;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_lock() から、1 回目は版番号を読んだ後に公開が重なった状態を作って製品 (prod) の処理へ委譲する。
    // [Pre-Assert手順] - cplat_local_lock_lock() から 2 回目以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .WillOnce(Invoke(
            [this](cplat_local_lock *mtx, cplat_timespan timeout)
            {
                uint64_t revision = cplat_atomic_load_u64(&header()->published_revision, CPLAT_MEMORY_ORDER_RELAXED);
                cplat_atomic_store_u64(&header()->published_revision, revision + 2U, CPLAT_MEMORY_ORDER_RELAXED);
                return delegate_real_cplat_local_lock_lock(mtx, timeout);
            }))
        .WillRepeatedly(Invoke(delegate_real_cplat_local_lock_lock));

    // Act
    (void)format_job_failed(&actual_matched_torn); // [手順] - 公開が重なった状態で format_job_failed() を呼び出す。
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    uint64_t taken_after_torn = source_status().taken_revision;
    (void)format_job_failed(&actual_matched_retry); // [手順] - 再度 format_job_failed() を呼び出す。

    // Assert
    // [確認_異常系] - actual_matched_torn が 0 であること。(重なった複製を適用せず、以前の条件で判定したことの確認)
    EXPECT_EQ(0, actual_matched_torn);
    // [確認_異常系] - taken_after_torn が 0U であること。(重なった版番号を取り込み済みとしないことの確認)
    EXPECT_EQ(0U, taken_after_torn);
    // [確認_正常系] - actual_matched_retry が 0 以外であること。(次の判定で取り込んだことの確認)
    EXPECT_NE(0, actual_matched_retry);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// ほかのスレッドが取り込み中の場合は待たずに、適用済みの条件で判定することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, busy_lock_skips_take_without_waiting)
{
    // Arrange
    int actual_ret;
    int actual_matched = 1;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_local_lock_lock() から、取り込みのロックの取得結果として CPLAT_ERR_BUSY を返す。
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _)).WillOnce(Return(CPLAT_ERR_BUSY));
    // Act
    actual_ret =
        format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - format_job_failed() の戻り値が CPLAT_OK であること。
    // [確認_正常系] - actual_matched が 0 であること。(適用済みの条件で判定し、一致しないことの確認)
    EXPECT_EQ(0, actual_matched);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 検証に失敗する公開内容は、結果を記録して繰り返し取り込まないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, corrupt_publication_is_recorded_and_not_retried)
{
    // Arrange
    uint64_t published_revision = 0U;
    int actual_matched = 0;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision));
    // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));
    // [状態] - 正しい条件を取り込む。
    // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched));
    source_[CPLAT_STRING_CATALOG_FILTER_SOURCE_HEADER_SIZE + CPLAT_STRING_CATALOG_FILTER_HEADER_SIZE +
            CPLAT_STRING_CATALOG_FILTER_RECORD_HEADER_SIZE] ^= 0xFFU; // [状態] - 行レコードを壊す。
    cplat_atomic_store_u64(&header()->published_revision, published_revision + 2U,
                           CPLAT_MEMORY_ORDER_RELEASE); // [状態] - 壊れた内容を公開済みにする。

    // Pre-Assert

    // Act
    actual_matched = 0;
    (void)format_job_failed(&actual_matched); // [手順] - 公開内容が壊れた状態で format_job_failed() を呼び出す。
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status status = source_status();

    // Assert

    // Pre-Assert_2
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .Times(
            0); // [Pre-Assert確認_異常系] - cplat_local_lock_lock() が呼び出されないこと。(同じ公開内容の取り込みを試みないことの確認)

    // Act_2
    (void)format_job_failed(&actual_matched); // [手順] - 再度 format_job_failed() を呼び出す。

    // Assert_2
    // [確認_異常系] - actual_matched が 0 以外であること。(以前の条件を維持したことの確認)
    EXPECT_NE(0, actual_matched);
    // [確認_異常系] - status.taken_revision が published_revision + 2U と一致すること。(試みた版番号を記録したことの確認)
    EXPECT_EQ(published_revision + 2U, status.taken_revision);
    // [確認_異常系] - status.last_result が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。(検証の失敗を記録したことの確認)
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, status.last_result);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 結び付けで、アラインメントと大きさを確認し、NULL で解除できることの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, attach_validates_region_and_detaches_with_null)
{
    // Arrange
    int actual_misaligned_ret;
    int actual_small_ret;
    int actual_detach_ret;
    int actual_matched = 1;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));

    // Pre-Assert

    // Act
    actual_misaligned_ret = cplat_string_catalog_filter_slot_attach_source(
        slot_, source_ + 4, sizeof(source_) - 8U,
        nullptr); // [手順] - 境界に合わない領域を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。
    actual_small_ret = cplat_string_catalog_filter_slot_attach_source(
        slot_, source_, sizeof(source_) - 1U,
        nullptr); // [手順] - 小さい領域を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。
    int actual_ret_attach = cplat_string_catalog_filter_slot_attach_source(
        slot_, source_, sizeof(source_),
        nullptr); // [手順] - 正しい領域を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。
    // [確認_正常系] - 正しい領域に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_attach);
    actual_detach_ret = cplat_string_catalog_filter_slot_attach_source(
        slot_, nullptr, 0U,
        nullptr); // [手順] - 結び付けを解除するために領域に nullptr を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。
    (void)format_job_failed(&actual_matched); // [手順] - 結び付けを解除した状態で format_job_failed() を呼び出す。

    // Assert
    // [確認_異常系] - 境界に合わない領域に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_misaligned_ret);
    // [確認_異常系] - 小さい領域に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_small_ret);
    // [確認_正常系] - 解除した cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_detach_ret);
    EXPECT_EQ(0, actual_matched); // [確認_正常系] - actual_matched が 0 であること。(解除後は取り込まないことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 署名が一致して形式版だけが異なる領域は、公開と情報の読み取りで CPLAT_ERR_VERSION_MISMATCH を返すことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, other_format_version_region_reports_version_mismatch)
{
    // Arrange
    unsigned char expected_source[sizeof(source_)];
    cplat_string_catalog_filter_source_info actual_info;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    header()->format_version = 2U; // [状態] - 異なる形式版の領域にする。
    memcpy(expected_source, source_, sizeof(source_));

    // Pre-Assert

    // Act
    int actual_publish_ret =
        publish_line("category >= 3"); // [手順] - 異なる形式版の領域を指定して publish_line() を呼び出す。
    int actual_info_ret = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &actual_info); // [手順] - 情報を読む対象の領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。

    // Assert
    // [確認_異常系] - 異なる形式版の領域へ公開した publish_line() の戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, actual_publish_ret);
    // [確認_異常系] - memcmp() の戻り値が 0 であること。(領域を変更しないことの確認)
    EXPECT_EQ(0, memcmp(expected_source, source_, sizeof(source_)));
    // [確認_異常系] - 情報を読んだ cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, actual_info_ret);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 別のカタログ向けの公開内容と、識別値を持たない以前の版の領域は取り込まず、記録して再試行しないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, publication_for_another_catalog_is_not_taken)
{
    struct publication
    {
        const char *label;
        bool is_legacy;
        unsigned char pad[7]; /**< 明示的アラインメントです。 */
    };
    const publication publications[] = {{"another catalog", false, {0}}, {"legacy region", true, {0}}};

    for (const publication &case_item : publications)
    {
        SCOPED_TRACE(case_item.label);

        // Arrange
        uint64_t other_catalog_id = 0U;
        uint64_t revision = 0U;
        int actual_matched = 1;
        memset(source_, 0, sizeof(source_));
        // [状態確認] - cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_get_catalog_id(filter_test_catalog(), &other_catalog_id));
        // [状態] - 条件をコンパイルする。
        // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));
        // [状態] - 公開する。
        // [状態確認] - cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_source_publish(
                                source_, sizeof(source_), image_, sizeof(image_),
                                case_item.is_legacy ? catalog_id_ : other_catalog_id, nullptr, &revision));
        if (case_item.is_legacy)
        {
            header()->catalog_id = 0U; // [状態] - 識別値を持たない以前の版の領域にする。
        }
        // [状態] - 結び付ける。
        // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), nullptr));

        // Pre-Assert

        // Act
        (void)format_job_failed(
            &actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。
        // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status 回数=2]
        cplat_string_catalog_filter_source_status status = source_status();

        // Assert

        // Pre-Assert_2
        EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
            .Times(
                0); // [Pre-Assert確認_異常系 回数=2] - cplat_local_lock_lock() が呼び出されないこと。(同じ公開内容の取り込みを試みないことの確認)

        // Act_2
        (void)format_job_failed(&actual_matched); // [手順] - 再度 format_job_failed() を呼び出す。
        testing::Mock::VerifyAndClearExpectations(&mock_cplat);

        // Assert_2
        // [確認_異常系 回数=2] - actual_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
        EXPECT_EQ(0, actual_matched);
        // [確認_異常系 回数=2] - status.taken_revision が revision と一致すること。(版番号を記録したことの確認)
        EXPECT_EQ(revision, status.taken_revision);
        // [確認_異常系 回数=2] - status.last_result が CPLAT_ERR_IDENTITY_MISMATCH であること。(カタログの不一致を記録したことの確認)
        EXPECT_EQ(CPLAT_ERR_IDENTITY_MISMATCH, status.last_result);
    }
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

