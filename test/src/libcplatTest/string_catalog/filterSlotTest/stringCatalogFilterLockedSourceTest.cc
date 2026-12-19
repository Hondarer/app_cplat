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
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock());

    // Pre-Assert

    // Act
    (void)format_job_failed(&actual_first_matched); // [手順] - 1 回目の呼び出しとして format_job_failed() を呼び出す。
    (void)format_job_failed(
        &actual_second_matched); // [手順] - 版番号が変わらない状態で 2 回目の呼び出しとして format_job_failed() を呼び出す。

    // Assert
    // [確認_正常系] - actual_first_matched が 0 以外であること。(公開した条件を取り込んだことの確認)
    EXPECT_NE(0, actual_first_matched);
    // [確認_正常系] - actual_second_matched が 0 以外であること。(取り込み済みの条件で一致したことの確認)
    EXPECT_NE(0, actual_second_matched);
    // [確認_正常系] - counter_.lock_count が 1 であること。(変化を検知した 1 回目だけ排他を取ったことの確認)
    EXPECT_EQ(1, counter_.lock_count);
    // [確認_正常系] - counter_.unlock_count が 1 であること。(取った排他を解放したことの確認)
    EXPECT_EQ(1, counter_.unlock_count);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 排他を待つ間に公開が進んだ場合、排他の下で読み直した新しい版番号を取り込むことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, rechecks_revision_under_writer_lock)
{
    // Arrange
    uint64_t first_revision = 0U;
    int actual_matched = 1;
    // [状態] - 1 回目の条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &first_revision));
    // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock());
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
    // [状態確認] - cplat_string_catalog_filter_source_get_info() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, actual_ret_info);

    // Assert
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    cplat_string_catalog_filter_source_status status = source_status();
    // [確認_正常系] - actual_matched が 0 であること。(2 回目の条件で判定し、一致しないことの確認)
    EXPECT_EQ(0, actual_matched);
    // [確認_正常系] - status.taken_revision が first_revision より大きいこと。(読み直した新しい版番号を取り込んだことの確認)
    EXPECT_GT(status.taken_revision, first_revision);
    // [確認_正常系] - status.taken_revision が info.published_revision と一致すること。(最新の版番号と一致することの確認)
    EXPECT_EQ(info.published_revision, status.taken_revision);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 排他の下で書き込み中 (書き込み側が途中で停止した状態) が見えた場合は取り込まず、排他を解放することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, interrupted_write_seen_under_lock_is_not_taken)
{
    // Arrange
    int actual_matched = 1;
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2"));
    // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock());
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
    // [確認_異常系] - actual_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
    EXPECT_EQ(0, actual_matched);
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    // [確認_異常系] - source_status().taken_revision が 0U であること。(取り込み済みとしないことの確認)
    EXPECT_EQ(0U, source_status().taken_revision);
    // [確認_異常系] - counter_.unlock_count が counter_.lock_count と一致すること。(取った排他を解放したことの確認)
    EXPECT_EQ(counter_.lock_count, counter_.unlock_count);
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
    // [状態] - 条件を公開する。
    // [状態確認] - publish_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, publish_line("category <= 2", &published));
    // [状態] - 書き込み側の排他とともに結び付ける。
    // [状態確認] - attach_with_lock() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, attach_with_lock());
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
    // [確認_異常系] - actual_failed_matched が 0 であること。(取り込まず、以前の条件で判定したことの確認)
    EXPECT_EQ(0, actual_failed_matched);
    // [確認_異常系] - failed_status.taken_revision が 0U であること。(取り込み済みとしないことの確認)
    EXPECT_EQ(0U, failed_status.taken_revision);
    // [確認_異常系] - failed_status.last_result が CPLAT_ERR_TIMEOUT であること。(排他の取得の結果コードを記録したことの確認)
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, failed_status.last_result);
    // [確認_異常系] - counter_.unlock_count が 1 であること。(取得できなかった排他は解放せず、再試行で取得した 1 回だけ解放したことの確認)
    EXPECT_EQ(1, counter_.unlock_count);
    // [確認_正常系] - actual_retry_matched が 0 以外であること。(次の判定で取り込んだことの確認)
    EXPECT_NE(0, actual_retry_matched);
    // [サブ手順参照 名前=stringCatalogFilterSourceTest.source_status]
    // [確認_正常系] - source_status().taken_revision が published と一致すること。(版番号を取り込み済みとしたことの確認)
    EXPECT_EQ(published, source_status().taken_revision);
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
    // [確認_異常系] - 解放の関数がない排他に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_without_unlock);
    // [確認_異常系] - 取得の関数がない排他に対する cplat_string_catalog_filter_slot_attach_source() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_without_lock);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

