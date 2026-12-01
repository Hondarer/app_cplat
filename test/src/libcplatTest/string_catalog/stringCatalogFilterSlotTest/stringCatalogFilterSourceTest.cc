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
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_get_catalog_id(filter_test_trace_catalog(), &catalog_id_));
        // [状態確認] - cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_create(
                                filter_test_trace_catalog(), filter_test_trace_key_names(),
                                filter_test_trace_key_name_count(), nullptr, kLineCapacity, kLineWidth, &slot_));
        // [状態確認] - cplat_string_catalog_filter_slot_create() の戻り値が CPLAT_OK であること。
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
        EXPECT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_get_source_status(slot_, &status));
        // [状態確認] - cplat_string_catalog_filter_slot_get_source_status() の戻り値が CPLAT_OK であること。
        return status;
    }
    // [サブ手順終了]
};

// 公開した条件を、次の判定付きの組み立てで取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, format_takes_published_conditions)
{
    // Arrange
    uint64_t published_revision = 0U;
    int actual_ret;
    int actual_matched = 0;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision)); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    actual_ret =
        format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status status = source_status();
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - format_job_failed() の戻り値が CPLAT_OK であること。
    EXPECT_NE(0,
              actual_matched); // [確認_正常系] - actual_matched が 0 以外であること。(公開した条件で一致したことの確認)
    EXPECT_EQ(
        published_revision,
        status
            .taken_revision); // [確認_正常系] - status.taken_revision が published_revision と一致すること。(版番号を取り込み済みとしたことの確認)
    EXPECT_EQ(CPLAT_OK, status.last_result); // [確認_正常系] - status.last_result が CPLAT_OK であること。
    EXPECT_EQ(
        0U,
        status
            .last_invalid_count); // [確認_正常系] - status.last_invalid_count が 0U であること。(無効にした行がないことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 版番号が変わらない場合は、ロックを取らずに判定することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, unchanged_revision_skips_lock)
{
    // Arrange
    int actual_matched = 0;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched)); // [状態] - 1 回目の組み立てで取り込む。
    // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(_, _))
        .Times(
            0); // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が呼び出されないこと。(版番号が変わらない場合は取り込みのロックを試みないことの確認)

    // Act
    actual_matched = 0;
    (void)format_job_failed(&actual_matched); // [手順] - 2 回目の呼び出しとして format_job_failed() を呼び出す。

    // Assert
    EXPECT_NE(
        0,
        actual_matched); // [確認_正常系] - actual_matched が 0 以外であること。(取り込み済みの条件で一致したことの確認)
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
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &first_revision)); // [状態] - 1 回目の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched)); // [状態] - 1 回目の条件を取り込む。
    // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category >= 3", &second_revision)); // [状態] - 2 回目の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    actual_matched = 1;
    (void)format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        2U,
        first_revision); // [確認_正常系] - first_revision が 2U であること。(未公開の領域への最初の公開の版番号が 2 であることの確認)
    EXPECT_EQ(
        4U, second_revision); // [確認_正常系] - second_revision が 4U であること。(公開のたびに 2 ずつ増えたことの確認)
    EXPECT_EQ(
        0,
        actual_matched); // [確認_正常系] - actual_matched が 0 であること。(2 回目の条件で判定し、一致しないことの確認)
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
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision)); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    cplat_atomic_store_u64(&header()->published_revision, published_revision | 1U,
                           CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 書き込みの途中で中断した状態にする。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    (void)format_job_failed(
        &actual_matched_while_writing); // [手順] - 書き込み中の状態で format_job_failed() を呼び出す。
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    uint64_t taken_while_writing = source_status().taken_revision;
    int actual_ret_republish = publish_line(
        "category <= 2", &recovered_revision); // [手順] - 条件を再公開するために publish_line() を呼び出す。
    ASSERT_EQ(CPLAT_OK,
              actual_ret_republish); // [確認_正常系] - 公開し直した publish_line() の戻り値が CPLAT_OK であること。
    (void)format_job_failed(&actual_matched_after_recovery); // [手順] - 公開後の状態で format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        0,
        actual_matched_while_writing); // [確認_異常系] - actual_matched_while_writing が 0 であること。(書き込み中は取り込まず、以前の条件で判定したことの確認)
    EXPECT_EQ(
        0U,
        taken_while_writing); // [確認_異常系] - taken_while_writing が 0U であること。(書き込み中は取り込み済みとしないことの確認)
    EXPECT_EQ(
        published_revision + 2U,
        recovered_revision); // [確認_正常系] - recovered_revision が published_revision + 2U と一致すること。(中断前の版番号に 2 を加えたことの確認)
    EXPECT_NE(
        0,
        actual_matched_after_recovery); // [確認_正常系] - actual_matched_after_recovery が 0 以外であること。(公開し直した条件を取り込んだことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 複製の間に公開が重なった場合は取り込まず、次の判定で取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, torn_copy_is_discarded_and_retried)
{
    // Arrange
    int actual_matched_torn = 1;
    int actual_matched_retry = 0;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

    // Pre-Assert
    EXPECT_CALL(
        mock_cplat,
        cplat_local_lock_lock(_, _)) // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が 1 回以上呼び出されること。
        .WillOnce(Invoke(
            [this](cplat_local_lock *mtx, cplat_timespan timeout)
            {
                uint64_t revision = cplat_atomic_load_u64(&header()->published_revision, CPLAT_MEMORY_ORDER_RELAXED);
                cplat_atomic_store_u64(&header()->published_revision, revision + 2U, CPLAT_MEMORY_ORDER_RELAXED);
                return delegate_real_cplat_local_lock_lock(mtx, timeout);
            })) // [Pre-Assert手順] - cplat_local_lock_lock() から、1 回目は版番号を読んだ後に公開が重なった状態を作って製品 (prod) の処理へ委譲する。
        .WillRepeatedly(Invoke(
            delegate_real_cplat_local_lock_lock)); // [Pre-Assert手順] - cplat_local_lock_lock() から 2 回目以降は製品 (prod) の処理へ委譲する。

    // Act
    (void)format_job_failed(&actual_matched_torn); // [手順] - 公開が重なった状態で format_job_failed() を呼び出す。
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    uint64_t taken_after_torn = source_status().taken_revision;
    (void)format_job_failed(&actual_matched_retry); // [手順] - 再度 format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        0,
        actual_matched_torn); // [確認_異常系] - actual_matched_torn が 0 であること。(重なった複製を適用せず、以前の条件で判定したことの確認)
    EXPECT_EQ(
        0U,
        taken_after_torn); // [確認_異常系] - taken_after_torn が 0U であること。(重なった版番号を取り込み済みとしないことの確認)
    EXPECT_NE(
        0,
        actual_matched_retry); // [確認_正常系] - actual_matched_retry が 0 以外であること。(次の判定で取り込んだことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// ほかのスレッドが取り込み中の場合は待たずに、適用済みの条件で判定することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, busy_lock_skips_take_without_waiting)
{
    // Arrange
    int actual_ret;
    int actual_matched = 1;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_local_lock_lock(
                                _, _)) // [Pre-Assert確認_正常系] - cplat_local_lock_lock() が 1 回呼び出されること。
        .WillOnce(Return(
            CPLAT_ERR_BUSY)); // [Pre-Assert手順] - cplat_local_lock_lock() から、取り込みのロックの取得結果として CPLAT_ERR_BUSY を返す。
    // Act
    actual_ret =
        format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - format_job_failed() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        0,
        actual_matched); // [確認_正常系] - actual_matched が 0 であること。(適用済みの条件で判定し、一致しないことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 検証に失敗する公開内容は、結果を記録して繰り返し取り込まないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, corrupt_publication_is_recorded_and_not_retried)
{
    // Arrange
    uint64_t published_revision = 0U;
    int actual_matched = 0;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision)); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched)); // [状態] - 正しい条件を取り込む。
    // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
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
    EXPECT_NE(0,
              actual_matched); // [確認_異常系] - actual_matched が 0 以外であること。(以前の条件を維持したことの確認)
    EXPECT_EQ(
        published_revision + 2U,
        status
            .taken_revision); // [確認_異常系] - status.taken_revision が published_revision + 2U と一致すること。(試みた版番号を記録したことの確認)
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        status
            .last_result); // [確認_異常系] - status.last_result が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。(検証の失敗を記録したことの確認)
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
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。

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
    ASSERT_EQ(
        CPLAT_OK,
        actual_ret_attach); // [確認_正常系] - 正しい領域に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    actual_detach_ret = cplat_string_catalog_filter_slot_attach_source(
        slot_, nullptr, 0U,
        nullptr); // [手順] - 結び付けを解除するために領域に nullptr を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。
    (void)format_job_failed(&actual_matched); // [手順] - 結び付けを解除した状態で format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_misaligned_ret); // [確認_異常系] - 境界に合わない領域に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_small_ret); // [確認_異常系] - 小さい領域に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_detach_ret); // [確認_正常系] - 解除した cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, actual_matched); // [確認_正常系] - actual_matched が 0 であること。(解除後は取り込まないことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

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
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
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
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_null_ret); // [確認_異常系] - 領域に nullptr を指定した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_small_ret); // [確認_異常系] - 小さい領域を指定した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        actual_corrupt_image_ret); // [確認_異常系] - 壊れたイメージを公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        actual_foreign_ret); // [確認_異常系] - 異なる形式の領域へ公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(
        0, memcmp(expected_source, source_,
                  sizeof(source_))); // [確認_異常系] - memcmp() の戻り値が 0 であること。(領域を変更しないことの確認)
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
    EXPECT_EQ(
        CPLAT_OK,
        actual_unpublished_ret); // [確認_正常系] - 未公開の cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        0U,
        actual_unpublished
            .published_revision); // [確認_正常系] - actual_unpublished.published_revision が 0U であること。(未公開の版番号が 0 であることの確認)
    EXPECT_EQ(
        CPLAT_OK,
        actual_published_ret); // [確認_正常系] - 公開済みの cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        published_revision,
        actual_published
            .published_revision); // [確認_正常系] - actual_published.published_revision が published_revision と一致すること。(公開した版番号を返すことの確認)
    EXPECT_EQ(
        (uint32_t)kLineCapacity,
        actual_published
            .line_capacity); // [確認_正常系] - actual_published.line_capacity が kLineCapacity と一致すること。(行数の上限を返すことの確認)
    EXPECT_EQ(
        (uint32_t)kLineWidth,
        actual_published
            .line_width); // [確認_正常系] - actual_published.line_width が kLineWidth と一致すること。(行幅を返すことの確認)
    EXPECT_NE(
        0U,
        actual_published
            .publisher_process_id); // [確認_正常系] - actual_published.publisher_process_id が 0U 以外であること。(プロセス ID を返すことの確認)
    EXPECT_NE(
        0,
        (long long)actual_published.published_realtime
            .tv_sec); // [確認_正常系] - (long long)actual_published.published_realtime.tv_sec が 0 以外であること。(実時刻を返すことの確認)
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        actual_writing_ret); // [確認_異常系] - 書き込み中の cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_ERR_BUSY であること。
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        actual_foreign_ret); // [確認_異常系] - 異なる形式の cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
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
    ASSERT_EQ(CPLAT_OK, publish_line("category >= 3")); // [状態] - 以前の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    cplat_atomic_store_u64(&header()->published_revision, carried_over,
                           CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 前回の版番号を大きな値にする。
    ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                       nullptr)); // [状態] - 結び付ける。
    // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret_publish =
        publish_line("category <= 2", &actual_revision); // [手順] - 新しい条件を指定して publish_line() を呼び出す。
    ASSERT_EQ(CPLAT_OK, actual_ret_publish);  // [確認_正常系] - publish_line() の戻り値が CPLAT_OK であること。
    (void)format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        carried_over + 2U,
        actual_revision); // [確認_正常系] - actual_revision が carried_over + 2U と一致すること。(前回の値に 2 を加えたことの確認)
    EXPECT_NE(0,
              actual_matched); // [確認_正常系] - actual_matched が 0 以外であること。(新しい条件を取り込んだことの確認)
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
        ASSERT_EQ(CPLAT_OK, publish_line("category >= 3")); // [状態] - 以前の条件を上限の手前の版番号で公開する。
        // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                           nullptr)); // [状態] - 結び付ける。
        // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, format_job_failed(&actual_matched)); // [状態] - 以前の条件を取り込む。
        // [状態確認] - format_job_failed() の戻り値が CPLAT_OK であること。
        cplat_atomic_store_u64(
            &header()->published_revision, limit,
            CPLAT_MEMORY_ORDER_RELAXED); // [状態] - 版番号を上限 (偶数) または上限で書き込み中 (奇数) にする。

        // Pre-Assert

        // Act
        int actual_ret_publish = publish_line(
            "category <= 2", &actual_revision); // [手順] - 新しい条件を指定して publish_line() を呼び出す。
        ASSERT_EQ(CPLAT_OK,
                  actual_ret_publish); // [確認_正常系 回数=2] - publish_line() の戻り値が CPLAT_OK であること。
        actual_matched = 0;
        (void)format_job_failed(
            &actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

        // Assert
        EXPECT_EQ(
            2U,
            actual_revision); // [確認_正常系 回数=2] - actual_revision が 2U であること。(未公開を表す 0 を避け、最小の偶数 2 へ戻ったことの確認)
        EXPECT_NE(
            0,
            actual_matched); // [確認_正常系 回数=2] - actual_matched が 0 以外であること。(戻った版番号の条件を取り込んだことの確認)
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
        {"line_width", [](string_catalog_filter_source_header *h) { h->line_width = h->line_width + 8U; },
         CPLAT_ERR_CORRUPT_DESCRIPTOR, 0U},
    };

    for (const header_change &change : changes)
    {
        SCOPED_TRACE(change.label);

        // Arrange
        uint64_t published_revision = 0U;
        int actual_matched = 1;
        memset(source_, 0, sizeof(source_));
        ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published_revision)); // [状態] - 条件を公開する。
        // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
        change.apply(header()); // [状態] - ヘッダーを異なる版や大きさに書き換える。
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                           nullptr)); // [状態] - 結び付ける。
        // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

        // Pre-Assert

        // Act
        (void)format_job_failed(
            &actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

        // Assert
        // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status 回数=3]
        cplat_string_catalog_filter_source_status status = source_status();
        EXPECT_EQ(
            0,
            actual_matched); // [確認_異常系 回数=3] - actual_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
        EXPECT_EQ(
            published_revision,
            status
                .taken_revision); // [確認_異常系 回数=3] - status.taken_revision が published_revision と一致すること。(版番号を記録し、繰り返し試みないことの確認)
        EXPECT_EQ(
            change.expected_result,
            status
                .last_result); // [確認_異常系 回数=3] - status.last_result が change.expected_result と一致すること。(不一致の種類を記録したことの確認)
    }
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 署名が一致して形式版だけが異なる領域は、公開と情報の読み取りで CPLAT_ERR_VERSION_MISMATCH を返すことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, other_format_version_region_reports_version_mismatch)
{
    // Arrange
    unsigned char expected_source[sizeof(source_)];
    cplat_string_catalog_filter_source_info actual_info;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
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
    EXPECT_EQ(
        CPLAT_ERR_VERSION_MISMATCH,
        actual_publish_ret); // [確認_異常系] - 異なる形式版の領域へ公開した publish_line() の戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(
        0, memcmp(expected_source, source_,
                  sizeof(source_))); // [確認_異常系] - memcmp() の戻り値が 0 であること。(領域を変更しないことの確認)
    EXPECT_EQ(
        CPLAT_ERR_VERSION_MISMATCH,
        actual_info_ret); // [確認_異常系] - 情報を読んだ cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

namespace
{
/** 書き込み側の排他の代わりに、取得と解放の回数を数え、取得の時点で任意の処理を行います。 */
struct counting_lock
{
    int lock_count;
    int unlock_count;
    int lock_result;
    int pad; /**< 明示的アラインメントです。 */
    void (*on_lock)(void *);
    void *on_lock_context;
};

int counting_lock_acquire(void *context)
{
    counting_lock *lock = static_cast<counting_lock *>(context);

    lock->lock_count++;
    if ((lock->lock_result == CPLAT_OK) && (lock->on_lock != nullptr))
    {
        lock->on_lock(lock->on_lock_context);
    }
    return lock->lock_result;
}

void counting_lock_release(void *context)
{
    static_cast<counting_lock *>(context)->unlock_count++;
}
} // namespace

class stringCatalogFilterLockedSourceTest : public stringCatalogFilterSourceTest
{
  protected:
    counting_lock counter_ = {0, 0, CPLAT_OK, 0, nullptr, nullptr};
    cplat_string_catalog_filter_source_lock lock_ = {counting_lock_acquire, counting_lock_release, &counter_};

    int attach_with_lock()
    {
        return cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_), &lock_);
    }

    /** 排他を取った時点で呼び出し、待つ間に終わった公開として別の条件を公開します。 */
    static void publish_while_waiting(void *context)
    {
        (void)static_cast<stringCatalogFilterLockedSourceTest *>(context)->publish_line("category >= 3");
    }
};

// 書き込み側の排他を結び付けた場合、変化を検知したときだけ排他を取って取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, takes_under_writer_lock_only_when_changed)
{
    // Arrange
    int actual_first_matched = 0;
    int actual_second_matched = 0;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock()); // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    (void)format_job_failed(&actual_first_matched); // [手順] - 1 回目の呼び出しとして format_job_failed() を呼び出す。
    (void)format_job_failed(
        &actual_second_matched); // [手順] - 版番号が変わらない状態で 2 回目の呼び出しとして format_job_failed() を呼び出す。

    // Assert
    EXPECT_NE(
        0,
        actual_first_matched); // [確認_正常系] - actual_first_matched が 0 以外であること。(公開した条件を取り込んだことの確認)
    EXPECT_NE(
        0,
        actual_second_matched); // [確認_正常系] - actual_second_matched が 0 以外であること。(取り込み済みの条件で一致したことの確認)
    EXPECT_EQ(
        1,
        counter_
            .lock_count); // [確認_正常系] - counter_.lock_count が 1 であること。(変化を検知した 1 回目だけ排他を取ったことの確認)
    EXPECT_EQ(
        1,
        counter_
            .unlock_count); // [確認_正常系] - counter_.unlock_count が 1 であること。(取った排他を解放したことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 排他を待つ間に公開が進んだ場合、排他の下で読み直した新しい版番号を取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, rechecks_revision_under_writer_lock)
{
    // Arrange
    uint64_t first_revision = 0U;
    int actual_matched = 1;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &first_revision)); // [状態] - 1 回目の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock()); // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    counter_.on_lock =
        publish_while_waiting; // [状態] - 排他を取った時点で、待つ間に終わった公開として 2 回目の条件を公開する。
    counter_.on_lock_context = this;

    // Pre-Assert

    // Act
    (void)format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。
    cplat_string_catalog_filter_source_info info;
    int actual_ret_info = cplat_string_catalog_filter_source_get_info(
        source_, sizeof(source_),
        &info); // [手順] - 公開の情報を読むために領域を指定して cplat_string_catalog_filter_source_get_info() を呼び出す。
    ASSERT_EQ(
        CPLAT_OK,
        actual_ret_info); // [状態確認] - cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。

    // Assert
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status status = source_status();
    EXPECT_EQ(
        0,
        actual_matched); // [確認_正常系] - actual_matched が 0 であること。(2 回目の条件で判定し、一致しないことの確認)
    EXPECT_GT(
        status.taken_revision,
        first_revision); // [確認_正常系] - status.taken_revision が first_revision より大きいこと。(読み直した新しい版番号を取り込んだことの確認)
    EXPECT_EQ(
        info.published_revision,
        status
            .taken_revision); // [確認_正常系] - status.taken_revision が info.published_revision と一致すること。(最新の版番号と一致することの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 排他の下で書き込み中 (書き込み側が途中で停止した状態) が見えた場合は取り込まず、排他を解放することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, interrupted_write_seen_under_lock_is_not_taken)
{
    // Arrange
    int actual_matched = 1;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock()); // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    counter_.on_lock = [](void *context)
    {
        string_catalog_filter_source_header *h = static_cast<string_catalog_filter_source_header *>(context);
        uint64_t revision = cplat_atomic_load_u64(&h->published_revision, CPLAT_MEMORY_ORDER_RELAXED);
        cplat_atomic_store_u64(&h->published_revision, revision | 1U, CPLAT_MEMORY_ORDER_RELAXED);
    }; // [状態] - 排他を取った時点で、書き込みの途中で停止した状態にする。
    counter_.on_lock_context = header();

    // Pre-Assert

    // Act
    (void)format_job_failed(&actual_matched); // [手順] - JOB_FAILED を組み立てるために format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        0,
        actual_matched); // [確認_異常系] - actual_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    EXPECT_EQ(
        0U,
        source_status()
            .taken_revision); // [確認_異常系] - source_status().taken_revision が 0U であること。(取り込み済みとしないことの確認)
    EXPECT_EQ(
        counter_.lock_count,
        counter_
            .unlock_count); // [確認_異常系] - counter_.unlock_count が counter_.lock_count と一致すること。(取った排他を解放したことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 書き込み側の排他を取得できない場合は取り込まず、結果を記録して次の判定で改めて試みることの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, lock_failure_is_recorded_and_retried)
{
    // Arrange
    uint64_t published = 0U;
    int actual_failed_matched = 1;
    int actual_retry_matched = 0;
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published)); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock()); // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    counter_.lock_result = CPLAT_ERR_TIMEOUT; // [状態] - 排他の取得が失敗するようにする。

    // Pre-Assert

    // Act
    (void)format_job_failed(
        &actual_failed_matched); // [手順] - 排他を取得できない状態で format_job_failed() を呼び出す。
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status failed_status = source_status();
    counter_.lock_result = CPLAT_OK;                // [手順] - 排他を取得できる状態に戻す。
    (void)format_job_failed(&actual_retry_matched); // [手順] - 再度 format_job_failed() を呼び出す。

    // Assert
    EXPECT_EQ(
        0,
        actual_failed_matched); // [確認_異常系] - actual_failed_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
    EXPECT_EQ(
        0U,
        failed_status
            .taken_revision); // [確認_異常系] - failed_status.taken_revision が 0U であること。(取り込み済みとしないことの確認)
    EXPECT_EQ(
        CPLAT_ERR_TIMEOUT,
        failed_status
            .last_result); // [確認_異常系] - failed_status.last_result が CPLAT_ERR_TIMEOUT であること。(排他の取得の結果コードを記録したことの確認)
    EXPECT_EQ(
        1,
        counter_
            .unlock_count); // [確認_異常系] - counter_.unlock_count が 1 であること。(取得できなかった排他は解放せず、再試行で取得した 1 回だけ解放したことの確認)
    EXPECT_NE(
        0,
        actual_retry_matched); // [確認_正常系] - actual_retry_matched が 0 以外であること。(次の判定で取り込んだことの確認)
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    EXPECT_EQ(
        published,
        source_status()
            .taken_revision); // [確認_正常系] - source_status().taken_revision が published と一致すること。(版番号を取り込み済みとしたことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 関数が NULL の排他を結び付けられないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, attach_rejects_incomplete_lock)
{
    // Arrange
    cplat_string_catalog_filter_source_lock without_unlock = {counting_lock_acquire, nullptr, &counter_};
    cplat_string_catalog_filter_source_lock without_lock = {nullptr, counting_lock_release, &counter_};

    // Pre-Assert

    // Act
    int actual_without_unlock = cplat_string_catalog_filter_slot_attach_source(
        slot_, source_, sizeof(source_),
        &without_unlock); // [手順] - 解放の関数がない排他を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。
    int actual_without_lock = cplat_string_catalog_filter_slot_attach_source(
        slot_, source_, sizeof(source_),
        &without_lock); // [手順] - 取得の関数がない排他を指定して cplat_string_catalog_filter_slot_attach_source() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_without_unlock); // [確認_異常系] - 解放の関数がない排他に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_without_lock); // [確認_異常系] - 取得の関数がない排他に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開に排他を渡した場合、書き込みの間だけ 1 回取得して解放することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_takes_lock_once_while_writing)
{
    // Arrange
    uint64_t actual_revision = 0U;
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &lock_,
        &actual_revision); // [手順] - 排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        actual_ret); // [確認_正常系] - cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_OK であること。
    EXPECT_NE(0U,
              actual_revision); // [確認_正常系] - actual_revision が 0U 以外であること。(版番号を格納したことの確認)
    EXPECT_EQ(
        1,
        counter_
            .lock_count); // [確認_正常系] - counter_.lock_count が 1 であること。(書き込みの間に排他を 1 回取得したことの確認)
    EXPECT_EQ(
        1,
        counter_
            .unlock_count); // [確認_正常系] - counter_.unlock_count が 1 であること。(取得した排他を解放したことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開で排他を取得できない場合は、その結果コードを返し、領域を変更しないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_lock_failure_keeps_region)
{
    // Arrange
    unsigned char expected_source[sizeof(source_)];
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    counter_.lock_result = CPLAT_ERR_TIMEOUT; // [状態] - 排他の取得が失敗するようにする。
    memcpy(expected_source, source_, sizeof(source_));

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &lock_,
        nullptr); // [手順] - 排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_TIMEOUT,
        actual_ret); // [確認_異常系] - cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_TIMEOUT であること。(排他の取得の結果コードを返すことの確認)
    EXPECT_EQ(
        0,
        counter_
            .unlock_count); // [確認_異常系] - counter_.unlock_count が 0 であること。(取得できなかった排他は解放しないことの確認)
    EXPECT_EQ(
        0, memcmp(expected_source, source_,
                  sizeof(source_))); // [確認_異常系] - memcmp() の戻り値が 0 であること。(領域を変更しないことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開で異なる形式の領域を拒否した場合も、取得した排他を解放することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_rejecting_foreign_region_releases_lock)
{
    // Arrange
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    header()->signature = 0x12345678U; // [状態] - 異なる形式の署名を置く。

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &lock_,
        nullptr); // [手順] - 排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        actual_ret); // [確認_異常系] - 異なる形式の領域へ公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(
        1,
        counter_
            .lock_count); // [確認_異常系] - counter_.lock_count が 1 であること。(ヘッダーの確認のために排他を 1 回取得したことの確認)
    EXPECT_EQ(
        1,
        counter_
            .unlock_count); // [確認_異常系] - counter_.unlock_count が 1 であること。(取得した排他を解放したことの確認)
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開で関数が NULL の排他を拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_rejects_incomplete_lock)
{
    // Arrange
    cplat_string_catalog_filter_source_lock without_unlock = {counting_lock_acquire, nullptr, &counter_};
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &without_unlock,
        nullptr); // [手順] - 解放の関数がない排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_ret); // [確認_異常系] - 解放の関数がない排他で公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(0,
              counter_.lock_count); // [確認_異常系] - counter_.lock_count が 0 であること。(排他を取得しないことの確認)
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
    EXPECT_EQ(
        CPLAT_OK,
        actual_again_ret); // [確認_正常系] - 同じカタログで求め直した cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        actual_other_ret); // [確認_正常系] - 別のカタログで求めた cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
    EXPECT_NE(0U, catalog_id_); // [確認_正常系] - catalog_id_ が 0U 以外であること。(識別値が 0 にならないことの確認)
    EXPECT_EQ(
        catalog_id_,
        actual_again); // [確認_正常系] - actual_again が catalog_id_ と一致すること。(同じ定義で同じ値になることの確認)
    EXPECT_NE(
        catalog_id_,
        actual_other); // [確認_正常系] - actual_other が catalog_id_ 以外であること。(異なるカタログで異なる値になることの確認)
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_null_ret); // [確認_異常系] - nullptr を指定した cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開でカタログの識別値に 0 を指定した場合は拒否し、指定した識別値をヘッダーへ記録することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, publish_records_catalog_id_and_rejects_zero)
{
    // Arrange
    cplat_string_catalog_filter_source_info actual_info;
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。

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
    ASSERT_EQ(
        CPLAT_OK,
        actual_ret_info); // [状態確認] - cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_INVALID_ARGUMENT,
        actual_zero_ret); // [確認_異常系] - 識別値 0 で公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(
        catalog_id_,
        actual_info
            .catalog_id); // [確認_正常系] - actual_info.catalog_id が catalog_id_ と一致すること。(指定した識別値を記録したことの確認)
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
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_get_catalog_id(filter_test_catalog(), &other_catalog_id));
        // [状態確認] - cplat_string_catalog_filter_get_catalog_id() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_)); // [状態] - 条件をコンパイルする。
        // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
        ASSERT_EQ(CPLAT_OK,
                  cplat_string_catalog_filter_source_publish(source_, sizeof(source_), image_, sizeof(image_),
                                                             case_item.is_legacy ? catalog_id_ : other_catalog_id,
                                                             nullptr, &revision)); // [状態] - 公開する。
        // [状態確認] - cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_OK であること。
        if (case_item.is_legacy)
        {
            header()->catalog_id = 0U; // [状態] - 識別値を持たない以前の版の領域にする。
        }
        ASSERT_EQ(CPLAT_OK, cplat_string_catalog_filter_slot_attach_source(slot_, source_, sizeof(source_),
                                                                           nullptr)); // [状態] - 結び付ける。
        // [状態確認] - cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_OK であること。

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
        EXPECT_EQ(
            0,
            actual_matched); // [確認_異常系 回数=2] - actual_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
        EXPECT_EQ(
            revision,
            status
                .taken_revision); // [確認_異常系 回数=2] - status.taken_revision が revision と一致すること。(版番号を記録したことの確認)
        EXPECT_EQ(
            CPLAT_ERR_IDENTITY_MISMATCH,
            status
                .last_result); // [確認_異常系 回数=2] - status.last_result が CPLAT_ERR_IDENTITY_MISMATCH であること。(カタログの不一致を記録したことの確認)
    }
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 時計失敗時に公開中のフィルターと版番号を変更しないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterSourceTest, clock_failure_preserves_published_source)
{
    // Arrange
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2")); // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    unsigned char previous[kSourceSize];
    memcpy(previous, source_, sizeof(previous));
    uint64_t revision = 99;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_utc_time_now(_))
        .WillOnce(Return(
            CPLAT_ERR_UNKNOWN)); // [Pre-Assert確認_異常系] - cplat_utc_time_now() が 1 回呼び出されること。(公開時刻を 1 回取得することの確認)
    // [Pre-Assert手順] - cplat_utc_time_now() から CPLAT_ERR_UNKNOWN を返す。

    // Act
    int result = publish_line("category <= 1", &revision); // [手順] - 差し替え時の時計取得を失敗させる。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, result);                      // [確認_異常系] - 時計の失敗を返すこと。
    EXPECT_EQ(0, memcmp(previous, source_, sizeof(previous))); // [確認_異常系] - 公開済みの内容を変更しないこと。
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]
