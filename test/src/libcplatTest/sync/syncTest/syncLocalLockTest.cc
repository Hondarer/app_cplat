#include <testfw.h>
#include "../../../cplat_test_timespan.h"
#include "syncTestHelper.h"
#if defined(PLATFORM_LINUX)
    #include <errno.h>
    #include <mock_pthread.h>
#endif

// ロック取得済みの local lock への try_lock が BUSY を報告することの確認
TEST(syncLocalLockTest, try_lock_reports_busy_when_already_locked)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    testing::NiceMock<Mock_pthread> mock_pthread;
#endif                                /* PLATFORM_LINUX */
    cplat_local_lock *lock = nullptr; // [状態] - 新規 local lock ハンドルの格納先を用意する。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(mock_pthread, pthread_mutex_trylock(_, _, _, _))
        .WillOnce(testing::DoDefault())
        .WillOnce(testing::Return(EBUSY));
    // [Pre-Assert確認_正常系] - pthread_mutex_trylock() が 2 回呼び出されること。
    // [Pre-Assert手順] - pthread_mutex_trylock() の 1 回目は libc の処理へ委譲して mutex を取得し、2 回目は EBUSY を返す。
    // 1 回目を取得済みに見せるだけにすると、後続の本物の unlock が mutex の状態を壊し、破棄が EBUSY で失敗する。
#endif /* PLATFORM_LINUX */

    // Act
    int create_result =
        cplat_local_lock_create(&lock); // [手順] - ハンドルの格納先を指定して cplat_local_lock_create() を呼び出す。
    int first_lock = cplat_local_lock_lock(
        lock,
        cplat_test_timespan_zero()); // [手順] - cplat_test_timespan_zero() を指定して 1 回目の cplat_local_lock_lock() を呼び出す。
    int second_try =
        cplat_local_lock_lock(lock, cplat_test_timespan_zero()); // [手順] - ロック保持中の状態で cplat_local_lock_lock() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              create_result); // [確認_正常系] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              first_lock); // [確認_正常系] - cplat_local_lock_lock() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_ERR_BUSY, second_try);
    // [確認_正常系] - ロック保持中の cplat_local_lock_lock() の戻り値が CPLAT_ERR_BUSY であること。

    // Cleanup
    cplat_local_lock_unlock(lock);
    cplat_local_lock_dispose(lock);
}

// 負のタイムアウト指定が INVALID_ARGUMENT になることの確認
TEST(syncLocalLockTest, negative_timeout_returns_invalid_argument)
{
    // Arrange
    cplat_local_lock *lock = nullptr; // [状態] - 新規 local lock ハンドルの格納先を用意する。

    // Pre-Assert

    // Act
    int create_result =
        cplat_local_lock_create(&lock); // [手順] - ハンドルの格納先を指定して cplat_local_lock_create() を呼び出す。
    int lock_result =
        cplat_local_lock_lock(lock, cplat_test_timespan_from_milliseconds(-1)); // [手順] - 負のタイムアウト -1 を指定して cplat_local_lock_lock() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              create_result); // [確認_正常系] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, lock_result);
    // [確認_異常系] - 負のタイムアウトに対する cplat_local_lock_lock() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。

    // Cleanup
    cplat_local_lock_dispose(lock);
}
