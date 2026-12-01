#include <testfw.h>
#include "../../../cplat_test_timespan.h"

#include "syncTestHelper.h"

#if defined(PLATFORM_LINUX)

    #include <mock_pthread.h>

using testing::DoDefault;
using testing::NiceMock;
using testing::StrEq;

class syncFailureInjectionTest : public Test
{
  protected:
    InterprocessOsMocks os_;
};

/*
 * cplat_local_lock_create
 */

// ミューテックスの初期化に失敗した場合に生成が失敗することの確認
// Windows は CRITICAL_SECTION を使うため、この失敗経路は Linux のみに存在する
TEST_F(syncFailureInjectionTest, local_lock_create_fails_when_mutex_init_fails)
{
    // Arrange
    NiceMock<Mock_pthread> mock_pthread;
    cplat_local_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pthread, pthread_mutex_init(_, _, _, _, _))
        .WillOnce(Return(ENOMEM))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - pthread_mutex_init() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_mutex_init() から 1 回目は ENOMEM を返し、以降は libc の処理へ委譲する。

    // Act
    int actual_ret =
        cplat_local_lock_create(&lock); // [手順] - ハンドルの格納先を指定して cplat_local_lock_create() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              actual_ret);    // [確認_異常系] - cplat_local_lock_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

// ハンドルの確保に失敗した場合に生成が失敗することの確認
TEST_F(syncFailureInjectionTest, local_lock_create_fails_when_allocation_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_local_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret =
        cplat_local_lock_create(&lock); // [手順] - ハンドルの格納先を指定して cplat_local_lock_create() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY,
              actual_ret); // [確認_異常系] - cplat_local_lock_create() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

/*
 * cplat_interprocess_lock_open
 */

// ロック ファイルを開けない場合に取得が失敗することの確認
TEST_F(syncFailureInjectionTest, interprocess_lock_open_fails_for_unopenable_path)
{
    // Arrange
    cplat_interprocess_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(os_.fcntl, open(_, _, _, StrEq(kLockIdentity), _, _))
        .WillOnce(Return(
            -1)); // [Pre-Assert確認_異常系] - open() が kLockIdentity と等しい文字列を指定して 1 回呼び出されること。
                  // [Pre-Assert手順] - open() から -1 を返す。

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity,
        &lock); // [手順] - open() が失敗する状態で kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              actual_ret); // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

// open の失敗を注入した場合にロック取得が失敗することの確認
TEST_F(syncFailureInjectionTest, interprocess_lock_open_reports_open_failure)
{
    // Arrange
    cplat_interprocess_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(os_.fcntl, open(_, _, _, _, _, _))
        .WillOnce(Return(-1))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - open() が 1 回以上呼び出されること。
                                      // [Pre-Assert手順] - open() から 1 回目は -1 を返し、以降は既定動作へ委譲する。

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity,
        &lock); // [手順] - open() が失敗する状態で kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - open() 失敗時の cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - open() 失敗時の lock が nullptr であること。
}

// 識別子の複製に失敗した場合に取得が失敗することの確認
// Windows は識別子を CreateMutexW へ直接渡すため、この失敗経路は Linux のみに存在する
TEST_F(syncFailureInjectionTest, interprocess_lock_open_fails_when_identity_duplication_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_interprocess_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_strdup(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - cplat_strdup() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_strdup() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity, &lock); // [手順] - kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

// ハンドルの確保に失敗した場合に取得が失敗することの確認
TEST_F(syncFailureInjectionTest, interprocess_lock_open_fails_when_allocation_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_interprocess_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity, &lock); // [手順] - kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

/*
 * flock の失敗
 */

// ロック解除に失敗した場合に通知されることの確認
// Windows は ReleaseMutex を使うため、この失敗経路は Linux のみに存在する
TEST_F(syncFailureInjectionTest, interprocess_lock_unlock_reports_flock_failure)
{
    // Arrange
    cplat_interprocess_lock *lock = nullptr;

    ASSERT_EQ(CPLAT_OK,
              cplat_interprocess_lock_open(kLockIdentity, &lock)); // [状態] - interprocess lock を開いた状態とする。
    // [状態確認] - cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK,
              cplat_interprocess_lock_lock(lock, cplat_test_timespan_zero())); // [状態] - ロックを取得済みにする。
    // [状態確認] - cplat_interprocess_lock_lock() の戻り値が CPLAT_OK であること。

    // Pre-Assert
    EXPECT_CALL(os_.sys_file, flock(_, _, _, _, LOCK_UN))
        .WillOnce(Return(-1))
        .WillRepeatedly(
            DoDefault()); // [Pre-Assert確認_異常系] - flock() が LOCK_UN を指定して 1 回以上呼び出されること。
                          // [Pre-Assert手順] - flock() から 1 回目は -1 を返し、以降は既定動作へ委譲する。

    // Act
    int actual_ret = cplat_interprocess_lock_unlock(
        lock); // [手順] - ロックを取得済みのハンドルを指定して cplat_interprocess_lock_unlock() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              actual_ret); // [確認_異常系] - cplat_interprocess_lock_unlock() の戻り値が CPLAT_ERR_UNKNOWN であること。

    // Cleanup
    cplat_interprocess_lock_dispose(lock);
}

/*
 * cplat_thread_create
 */

// スレッドの生成に失敗した場合に通知されることの確認
// Windows は _beginthreadex を使うため、この失敗経路は Linux のみに存在する
TEST_F(syncFailureInjectionTest, thread_create_fails_when_pthread_create_fails)
{
    // Arrange
    NiceMock<Mock_pthread> mock_pthread;
    cplat_thread *thread = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pthread, pthread_create(_, _, _, _, _, _, _))
        .WillOnce(Return(EAGAIN))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - pthread_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_create() から 1 回目は EAGAIN を返し、以降は libc の処理へ委譲する。

    // Act
    int actual_ret = cplat_thread_create(
        &thread, [](void *) {}, nullptr); // [手順] - スレッド関数を指定して cplat_thread_create() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN,
              actual_ret);      // [確認_異常系] - cplat_thread_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// try_lock の pthread エラーを共通結果へ変換することの確認
TEST_F(syncFailureInjectionTest, local_lock_maps_pthread_failure_results)
{
    // Arrange
    cplat_local_lock *lock = nullptr;
    ASSERT_EQ(CPLAT_OK, cplat_local_lock_create(&lock)); // [状態] - local lock を生成する。
    // [状態確認] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。
    NiceMock<Mock_pthread> mock_pthread;

    // Pre-Assert
    EXPECT_CALL(mock_pthread, pthread_mutex_trylock(_, _, _, _))
        .WillOnce(Return(EACCES)); // [Pre-Assert確認_異常系] - pthread_mutex_trylock() が 1 回呼び出されること。
                                   // [Pre-Assert手順] - pthread_mutex_trylock() から EACCES を返す。

    // Act
    int try_result = cplat_local_lock_lock(
        lock,
        cplat_test_timespan_zero()); // [手順] - pthread_mutex_trylock() が EACCES を返す状態で cplat_local_lock_lock() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        try_result); // [確認_異常系] - EACCES に対する cplat_local_lock_lock() の戻り値が CPLAT_ERR_UNKNOWN であること。

    // Cleanup
    cplat_local_lock_dispose(lock);
}

// ロック取得の pthread エラーは結果コードで返し、解放のエラーは異常終了することの確認
TEST_F(syncFailureInjectionTest, local_lock_lock_returns_error_and_unlock_aborts_on_pthread_failure)
{
    // Arrange
    cplat_local_lock *lock = nullptr;
    ASSERT_EQ(CPLAT_OK, cplat_local_lock_create(&lock)); // [状態] - local lock を生成する。
    // [状態確認] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。

    // Pre-Assert

    // Act
    // [手順] - pthread_mutex_lock() / pthread_mutex_unlock() が失敗する状態で cplat_local_lock_lock() と cplat_local_lock_unlock() を呼び出す。

    // Assert
    {
        NiceMock<Mock_pthread> mock_pthread;
        ON_CALL(mock_pthread, pthread_mutex_lock(_, _, _, _))
            .WillByDefault(Return(EBUSY)); // [状態] - pthread_mutex_lock() から EBUSY を返すように既定動作を設定する。
        EXPECT_EQ(
            CPLAT_ERR_BUSY,
            cplat_local_lock_lock(
                lock,
                cplat_test_timespan_infinity())); // [確認_異常系] - pthread_mutex_lock() が EBUSY のとき CPLAT_ERR_BUSY を返すこと。
    }
    EXPECT_DEATH(
        {
            NiceMock<Mock_pthread> mock_pthread;
            ON_CALL(mock_pthread, pthread_mutex_unlock(_, _, _, _)).WillByDefault(Return(EINVAL));
            cplat_local_lock_unlock(lock);
        },
        "local lock を解放できません"); // [確認_異常系] - pthread_mutex_unlock() 失敗時の cplat_local_lock_unlock() でプロセスが異常終了すること。

    // Cleanup
    cplat_local_lock_dispose(lock);
}

// 条件変数の初期化失敗が生成失敗として報告されることの確認
TEST_F(syncFailureInjectionTest, condvar_create_reports_condition_attribute_failure)
{
    // Arrange
    NiceMock<Mock_pthread> mock_pthread;
    cplat_condvar *cv = nullptr; // [状態] - 条件変数ハンドルの格納先を用意する。

    // Pre-Assert
    EXPECT_CALL(mock_pthread, pthread_condattr_init(_, _, _, _))
        .WillOnce(Return(ENOMEM))
        .WillRepeatedly(DoDefault()); // [Pre-Assert確認_異常系] - pthread_condattr_init() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_condattr_init() から 1 回目は ENOMEM を返し、以降は libc の処理へ委譲する。

    // Act
    int actual_ret =
        cplat_condvar_create(&cv); // [手順] - 条件変数の格納先を指定して cplat_condvar_create() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_UNKNOWN,
        actual_ret); // [確認_異常系] - 属性初期化失敗時の cplat_condvar_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(nullptr, cv); // [確認_異常系] - 生成失敗時の cv が nullptr であること。
}

#endif /* PLATFORM_LINUX */
