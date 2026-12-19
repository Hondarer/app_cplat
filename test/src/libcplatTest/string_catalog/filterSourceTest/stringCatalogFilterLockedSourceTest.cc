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

// 公開に排他を渡した場合、書き込みの間だけ 1 回取得して解放することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_takes_lock_once_while_writing)
{
    // Arrange
    uint64_t actual_revision = 0U;
    // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &lock_,
        &actual_revision); // [手順] - 排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    // [確認_正常系] - cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret);
    // [確認_正常系] - actual_revision が 0U 以外であること。(版番号を格納したことの確認)
    EXPECT_NE(0U, actual_revision);
    // [確認_正常系] - counter_.lock_count が 1 であること。(書き込みの間に排他を 1 回取得したことの確認)
    EXPECT_EQ(1, counter_.lock_count);
    // [確認_正常系] - counter_.unlock_count が 1 であること。(取得した排他を解放したことの確認)
    EXPECT_EQ(1, counter_.unlock_count);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開で排他を取得できない場合は、その結果コードを返し、領域を変更しないことの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_lock_failure_keeps_region)
{
    // Arrange
    unsigned char expected_source[sizeof(source_)];
    // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));
    counter_.lock_result = CPLAT_ERR_TIMEOUT; // [状態] - 排他の取得が失敗するようにする。
    memcpy(expected_source, source_, sizeof(source_));

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &lock_,
        nullptr); // [手順] - 排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_TIMEOUT であること。(排他の取得の結果コードを返すことの確認)
    EXPECT_EQ(CPLAT_ERR_TIMEOUT, actual_ret);
    // [確認_異常系] - counter_.unlock_count が 0 であること。(取得できなかった排他は解放しないことの確認)
    EXPECT_EQ(0, counter_.unlock_count);
    // [確認_異常系] - memcmp() の戻り値が 0 であること。(領域を変更しないことの確認)
    EXPECT_EQ(0, memcmp(expected_source, source_, sizeof(source_)));
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開で異なる形式の領域を拒否した場合も、取得した排他を解放することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_rejecting_foreign_region_releases_lock)
{
    // Arrange
    // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));
    header()->signature = 0x12345678U; // [状態] - 異なる形式の署名を置く。

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &lock_,
        nullptr); // [手順] - 排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    // [確認_異常系] - 異なる形式の領域へ公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(CPLAT_ERR_CORRUPT_DESCRIPTOR, actual_ret);
    // [確認_異常系] - counter_.lock_count が 1 であること。(ヘッダーの確認のために排他を 1 回取得したことの確認)
    EXPECT_EQ(1, counter_.lock_count);
    // [確認_異常系] - counter_.unlock_count が 1 であること。(取得した排他を解放したことの確認)
    EXPECT_EQ(1, counter_.unlock_count);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]

// 公開で関数が NULL の排他を拒否することの確認
// [サブ手順参照 名前=stringCatalogFilterSourceTest.SetUp]
TEST_F(stringCatalogFilterLockedSourceTest, publish_rejects_incomplete_lock)
{
    // Arrange
    cplat_string_catalog_filter_source_lock without_unlock = {counting_lock_acquire, nullptr, &counter_};
    // [状態] - 条件をコンパイルする。
    // [状態確認] - compile_single_line() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, compile_single_line("category <= 2", image_));

    // Pre-Assert

    // Act
    int actual_ret = cplat_string_catalog_filter_source_publish(
        source_, sizeof(source_), image_, sizeof(image_), catalog_id_, &without_unlock,
        nullptr); // [手順] - 解放の関数がない排他を指定して cplat_string_catalog_filter_source_publish() を呼び出す。

    // Assert
    // [確認_異常系] - 解放の関数がない排他で公開した cplat_string_catalog_filter_source_publish() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    // [確認_異常系] - counter_.lock_count が 0 であること。(排他を取得しないことの確認)
    EXPECT_EQ(0, counter_.lock_count);
}
// [サブ手順参照 名前=stringCatalogFilterSourceTest.TearDown]
