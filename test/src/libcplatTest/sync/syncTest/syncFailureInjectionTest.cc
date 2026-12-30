#include <testfw.h>
#include "../../../cplat_test_timespan.h"

#include "syncTestHelper.h"

#if defined(PLATFORM_LINUX)

    #include <mock_dlfcn.h>
    #include <mock_pthread.h>
    #include <unistd.h>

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
    // [Pre-Assert確認_異常系] - pthread_mutex_init() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_mutex_init() から 1 回目は ENOMEM を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_pthread, pthread_mutex_init(_, _, _, _, _)).WillOnce(Return(ENOMEM)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_local_lock_create(&lock); // [手順] - ハンドルの格納先を指定して cplat_local_lock_create() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_local_lock_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

// ハンドルの確保に失敗した場合に生成が失敗することの確認
TEST_F(syncFailureInjectionTest, local_lock_create_fails_when_allocation_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_local_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_local_lock_create(&lock); // [手順] - ハンドルの格納先を指定して cplat_local_lock_create() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_local_lock_create() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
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
    // [Pre-Assert確認_異常系] - open() が kLockIdentity と等しい文字列を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - open() から -1 を返す。
    EXPECT_CALL(os_.fcntl, open(_, _, _, StrEq(kLockIdentity), _, _)).WillOnce(Return(-1));

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity, 0U,
        &lock); // [手順] - open() が失敗する状態で kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

// open の失敗を注入した場合にロック取得が失敗することの確認
TEST_F(syncFailureInjectionTest, interprocess_lock_open_reports_open_failure)
{
    // Arrange
    cplat_interprocess_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - open() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - open() から 1 回目は -1 を返し、以降は既定動作へ委譲する。
    EXPECT_CALL(os_.fcntl, open(_, _, _, _, _, _)).WillOnce(Return(-1)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity, 0U,
        &lock); // [手順] - open() が失敗する状態で kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    // [確認_異常系] - open() 失敗時の cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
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
    // [Pre-Assert確認_異常系] - cplat_strdup() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_strdup() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_strdup(_)).WillOnce(Return(nullptr)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity, 0U, &lock); // [手順] - kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

// ハンドルの確保に失敗した場合に取得が失敗することの確認
TEST_F(syncFailureInjectionTest, interprocess_lock_open_fails_when_allocation_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_interprocess_lock *lock = nullptr; // [状態] - ハンドルの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_calloc() から 1 回目は nullptr を返し、以降は製品 (prod) の処理へ委譲する。
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _)).WillOnce(Return(nullptr)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        kLockIdentity, 0U, &lock); // [手順] - kLockIdentity を指定して cplat_interprocess_lock_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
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

    // [状態] - interprocess lock を開いた状態とする。
    // [状態確認] - cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_interprocess_lock_open(kLockIdentity, 0U, &lock));
    // [状態] - ロックを取得済みにする。
    // [状態確認] - cplat_interprocess_lock_lock() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_interprocess_lock_lock(lock, cplat_test_timespan_zero()));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - flock() が LOCK_UN を指定して 1 回以上呼び出されること。
    // [Pre-Assert手順] - flock() から 1 回目は -1 を返し、以降は既定動作へ委譲する。
    EXPECT_CALL(os_.sys_file, flock(_, _, _, _, LOCK_UN)).WillOnce(Return(-1)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_interprocess_lock_unlock(
        lock); // [手順] - ロックを取得済みのハンドルを指定して cplat_interprocess_lock_unlock() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_interprocess_lock_unlock() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);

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
    // [Pre-Assert確認_異常系] - pthread_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_create() から 1 回目は EAGAIN を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_pthread, pthread_create(_, _, _, _, _, _, _)).WillOnce(Return(EAGAIN)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_thread_create(
        &thread, [](void *) {}, nullptr); // [手順] - スレッド関数を指定して cplat_thread_create() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// try_lock の pthread エラーを共通結果へ変換することの確認
TEST_F(syncFailureInjectionTest, local_lock_maps_pthread_failure_results)
{
    // Arrange
    cplat_local_lock *lock = nullptr;
    // [状態] - local lock を生成する。
    // [状態確認] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_lock_create(&lock));
    NiceMock<Mock_pthread> mock_pthread;

    // Pre-Assert
    // [Pre-Assert確認_異常系] - pthread_mutex_trylock() が 1 回呼び出されること。
    // [Pre-Assert手順] - pthread_mutex_trylock() から EACCES を返す。
    EXPECT_CALL(mock_pthread, pthread_mutex_trylock(_, _, _, _)).WillOnce(Return(EACCES));

    // Act
    int try_result = cplat_local_lock_lock(
        lock,
        cplat_test_timespan_zero()); // [手順] - pthread_mutex_trylock() が EACCES を返す状態で cplat_local_lock_lock() を呼び出す。

    // Assert
    // [確認_異常系] - EACCES に対する cplat_local_lock_lock() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, try_result);

    // Cleanup
    cplat_local_lock_dispose(lock);
}

// ロック取得の pthread エラーは結果コードで返し、解放のエラーは異常終了することの確認
TEST_F(syncFailureInjectionTest, local_lock_lock_returns_error_and_unlock_aborts_on_pthread_failure)
{
    // Arrange
    cplat_local_lock *lock = nullptr;
    // [状態] - local lock を生成する。
    // [状態確認] - cplat_local_lock_create() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_local_lock_create(&lock));

    // Pre-Assert

    // Act
    // [手順] - pthread_mutex_lock() / pthread_mutex_unlock() が失敗する状態で cplat_local_lock_lock() と cplat_local_lock_unlock() を呼び出す。

    // Assert
    {
        NiceMock<Mock_pthread> mock_pthread;
        ON_CALL(mock_pthread, pthread_mutex_lock(_, _, _, _))
            .WillByDefault(Return(EBUSY)); // [状態] - pthread_mutex_lock() から EBUSY を返すように既定動作を設定する。
        // [確認_異常系] - pthread_mutex_lock() が EBUSY のとき CPLAT_ERR_BUSY を返すこと。
        EXPECT_EQ(CPLAT_ERR_BUSY, cplat_local_lock_lock(lock, cplat_test_timespan_infinity()));
    }
    // [確認_異常系] - pthread_mutex_unlock() 失敗時の cplat_local_lock_unlock() でプロセスが異常終了すること。
    EXPECT_DEATH(
        {
            NiceMock<Mock_pthread> mock_pthread;
            ON_CALL(mock_pthread, pthread_mutex_unlock(_, _, _, _)).WillByDefault(Return(EINVAL));
            cplat_local_lock_unlock(lock);
        },
        "local lock を解放できません");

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
    // [Pre-Assert確認_異常系] - pthread_condattr_init() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_condattr_init() から 1 回目は ENOMEM を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_pthread, pthread_condattr_init(_, _, _, _)).WillOnce(Return(ENOMEM)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret =
        cplat_condvar_create(&cv); // [手順] - 条件変数の格納先を指定して cplat_condvar_create() を呼び出す。

    // Assert
    // [確認_異常系] - 属性初期化失敗時の cplat_condvar_create() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, cv); // [確認_異常系] - 生成失敗時の cv が nullptr であること。
}

/*
 * cplat_thread_create_holding_module
 */

// テスト用のダミースレッド関数
static void dummy_thread_func(void *)
{
    // 何もしない
}

// dladdr が関数アドレスを解決できない場合に失敗することの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_fails_when_dladdr_fails)
{
    // Arrange
    NiceMock<Mock_dlfcn> mock_dlfcn;
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - dladdr() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - dladdr() から 1 回目は 0 を返し (失敗)、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_dlfcn, dladdr(_, _, _, _, _)).WillOnce(Return(0)).WillRepeatedly(DoDefault());

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, dummy_thread_func,
        nullptr); // [手順] - dladdr() が失敗する状態で cplat_thread_create_holding_module() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// スレッド ハンドルの確保に失敗した場合に dlclose でクリーンアップされることの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_cleans_up_when_calloc_fails)
{
    // Arrange
    NiceMock<Mock_dlfcn> mock_dlfcn;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    void *fake_handle = reinterpret_cast<void *>(0x12345678);

    // [状態] - dladdr() から、共有ライブラリのパスを設定して 1 を返すように既定動作を設定する。
    ON_CALL(mock_dlfcn, dladdr(_, _, _, _, _))
        .WillByDefault(
            [](const char *, int, const char *, const void *, void *info)
            {
                Dl_info *dl = reinterpret_cast<Dl_info *>(info);
                dl->dli_fname = "/lib/x86_64-linux-gnu/libc.so.6";
                dl->dli_fbase = nullptr;
                dl->dli_sname = nullptr;
                dl->dli_saddr = nullptr;
                return 1;
            });
    // [状態] - dlopen() から偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_dlfcn, dlopen(_, _, _, _, _)).WillByDefault(Return(fake_handle));
    // [状態] - cplat_calloc() から nullptr を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_calloc(_, _)).WillByDefault(Return(nullptr));

    // Pre-Assert
    // 偽のハンドルを実際の dlclose に渡すとクラッシュするため、成功 (0) を返す。
    // [Pre-Assert確認_異常系] - dlclose() が 1 回呼び出されること。(クリーンアップの確認)
    // [Pre-Assert手順] - dlclose() から 0 を返す。
    EXPECT_CALL(mock_dlfcn, dlclose(_, _, _, _)).Times(1).WillRepeatedly(Return(0));

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, dummy_thread_func,
        nullptr); // [手順] - cplat_calloc() が失敗する状態で cplat_thread_create_holding_module() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// コンテキストの確保に失敗した場合に dlclose でクリーンアップされることの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_cleans_up_when_malloc_fails)
{
    // Arrange
    NiceMock<Mock_dlfcn> mock_dlfcn;
    NiceMock<Mock_cplat> mock_cplat;
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    void *fake_handle = reinterpret_cast<void *>(0x12345678);

    // [状態] - dladdr() から、共有ライブラリのパスを設定して 1 を返すように既定動作を設定する。
    ON_CALL(mock_dlfcn, dladdr(_, _, _, _, _))
        .WillByDefault(
            [](const char *, int, const char *, const void *, void *info)
            {
                Dl_info *dl = reinterpret_cast<Dl_info *>(info);
                dl->dli_fname = "/lib/x86_64-linux-gnu/libc.so.6";
                dl->dli_fbase = nullptr;
                dl->dli_sname = nullptr;
                dl->dli_saddr = nullptr;
                return 1;
            });
    // [状態] - dlopen() から偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_dlfcn, dlopen(_, _, _, _, _)).WillByDefault(Return(fake_handle));
    // cplat_calloc は製品コードへ委譲 (スレッド ハンドル用の実メモリ確保)
    // [状態] - cplat_malloc() から nullptr を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_malloc(_)).WillByDefault(Return(nullptr));

    // Pre-Assert
    // 偽のハンドルを実際の dlclose に渡すとクラッシュするため、成功 (0) を返す。
    // [Pre-Assert確認_異常系] - dlclose() が 1 回呼び出されること。(クリーンアップの確認)
    // [Pre-Assert手順] - dlclose() から 0 を返す。
    EXPECT_CALL(mock_dlfcn, dlclose(_, _, _, _)).Times(1).WillRepeatedly(Return(0));

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, dummy_thread_func,
        nullptr); // [手順] - cplat_malloc() が失敗する状態で cplat_thread_create_holding_module() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret);
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// pthread_create が失敗した場合に dlclose でクリーンアップされることの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_cleans_up_when_pthread_create_fails)
{
    // Arrange
    NiceMock<Mock_dlfcn> mock_dlfcn;
    NiceMock<Mock_pthread> mock_pthread;
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    void *fake_handle = reinterpret_cast<void *>(0x12345678);

    // [状態] - dladdr() から、共有ライブラリのパスを設定して 1 を返すように既定動作を設定する。
    ON_CALL(mock_dlfcn, dladdr(_, _, _, _, _))
        .WillByDefault(
            [](const char *, int, const char *, const void *, void *info)
            {
                Dl_info *dl = reinterpret_cast<Dl_info *>(info);
                dl->dli_fname = "/lib/x86_64-linux-gnu/libc.so.6";
                dl->dli_fbase = nullptr;
                dl->dli_sname = nullptr;
                dl->dli_saddr = nullptr;
                return 1;
            });
    // [状態] - dlopen() から偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_dlfcn, dlopen(_, _, _, _, _)).WillByDefault(Return(fake_handle));

    // Pre-Assert
    // [Pre-Assert確認_異常系] - pthread_create() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - pthread_create() から 1 回目は EAGAIN を返し、以降は libc の処理へ委譲する。
    EXPECT_CALL(mock_pthread, pthread_create(_, _, _, _, _, _, _)).WillOnce(Return(EAGAIN)).WillRepeatedly(DoDefault());
    // 偽のハンドルを実際の dlclose に渡すとクラッシュするため、成功 (0) を返す。
    // [Pre-Assert確認_異常系] - dlclose() が 1 回呼び出されること。(クリーンアップの確認)
    // [Pre-Assert手順] - dlclose() から 0 を返す。
    EXPECT_CALL(mock_dlfcn, dlclose(_, _, _, _)).Times(1).WillRepeatedly(Return(0));

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, dummy_thread_func,
        nullptr); // [手順] - pthread_create() が失敗する状態で cplat_thread_create_holding_module() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret);
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// NULL の thread 引数が拒否されることの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_rejects_null_thread)
{
    // Arrange

    // Pre-Assert

    // Act
    int actual_ret = cplat_thread_create_holding_module(nullptr, dummy_thread_func,
                                                        nullptr); // [手順] - nullptr を thread に指定して呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// NULL の func 引数が拒否されることの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_rejects_null_func)
{
    // Arrange
    cplat_thread *thread = nullptr;

    // Pre-Assert

    // Act
    int actual_ret =
        cplat_thread_create_holding_module(&thread, nullptr, nullptr); // [手順] - nullptr を func に指定して呼び出す。

    // Assert
    // [確認_異常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_EQ(nullptr, thread); // [確認_異常系] - thread が nullptr であること。
}

// スレッド関数に arg を渡す。終了の印を立てる
static void holding_module_set_flag(void *arg)
{
    *static_cast<volatile int *>(arg) = 1;
}

// 参照を保持したスレッドが関数を実行し、join で終わることと、終了後に参照を 1 回手放すことの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_runs_and_releases_after_end)
{
    // Arrange
    NiceMock<Mock_dlfcn> mock_dlfcn;
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    volatile int flag = 0;          // [状態] - スレッド関数が立てる印を用意する。

    // [状態] - dladdr() は libc のパスを返す (読み込み済みのため RTLD_NOLOAD で開ける)。
    ON_CALL(mock_dlfcn, dladdr(_, _, _, _, _))
        .WillByDefault(
            [](const char *, int, const char *, const void *, void *info)
            {
                Dl_info *dl = reinterpret_cast<Dl_info *>(info);
                dl->dli_fname = "libc.so.6";
                dl->dli_fbase = nullptr;
                dl->dli_sname = nullptr;
                dl->dli_saddr = nullptr;
                return 1;
            });

    // Pre-Assert
    // [Pre-Assert確認_正常系] - dlclose() が 1 回呼び出されること。(スレッドの終了後に参照を手放すことの確認)
    EXPECT_CALL(mock_dlfcn, dlclose(_, _, _, _)).Times(1);

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, holding_module_set_flag,
        const_cast<int *>(&flag)); // [手順] - cplat_thread_create_holding_module() を呼び出す。
    int actual_ret_join =
        cplat_thread_join(thread, cplat_test_timespan_infinity()); // [手順] - cplat_thread_join() で終了を待つ。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_join); // [確認_正常系] - cplat_thread_join() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, flag);                   // [確認_正常系] - スレッド関数が arg に印を立てていること。
}

// 実行ファイル本体の関数 (dlopen が NULL を返す) でも、参照を保持せずに成功することの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_succeeds_without_hold_for_executable)
{
    // Arrange
    NiceMock<Mock_dlfcn> mock_dlfcn;
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    volatile int flag = 0;          // [状態] - スレッド関数が立てる印を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - dlopen() が 1 回呼び出されること。
    // [Pre-Assert手順] - dlopen() から nullptr を返す。(実行ファイル本体を名前で開けない場合)
    EXPECT_CALL(mock_dlfcn, dlopen(_, _, _, _, _)).WillOnce(Return(nullptr));
    // [Pre-Assert確認_正常系] - dlclose() が呼び出されないこと。
    EXPECT_CALL(mock_dlfcn, dlclose(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_thread_create_holding_module(
        &thread, holding_module_set_flag,
        const_cast<int *>(&flag)); // [手順] - cplat_thread_create_holding_module() を呼び出す。
    int actual_ret_join =
        cplat_thread_join(thread, cplat_test_timespan_infinity()); // [手順] - cplat_thread_join() で終了を待つ。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, actual_ret_join); // [確認_正常系] - cplat_thread_join() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, flag);                   // [確認_正常系] - スレッド関数が arg に印を立てていること。
}

// 参照を保持したスレッドを detach しても、スレッド関数が実行されることの確認
TEST_F(syncFailureInjectionTest, thread_create_holding_module_can_detach)
{
    // Arrange
    cplat_thread *thread = nullptr; // [状態] - スレッド ハンドルの格納先を用意する。
    volatile int flag = 0;          // [状態] - スレッド関数が立てる印を用意する。

    // Pre-Assert

    // Act
    // [手順] - cplat_thread_create_holding_module() を呼び出す。
    int actual_ret = cplat_thread_create_holding_module(&thread, holding_module_set_flag, const_cast<int *>(&flag));
    cplat_thread_detach(thread); // [手順] - cplat_thread_detach() で切り離す。
    for (int i = 0; i < 1000 && flag == 0; i++)
    {
        cplat_thread_yield(); // [手順] - 印が立つまで (最大 1000 回、10 ミリ秒ずつ) cplat_thread_yield() で待つ。
        usleep(10000);
    }

    // Assert
    EXPECT_EQ(CPLAT_OK,
              actual_ret); // [確認_正常系] - cplat_thread_create_holding_module() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, flag);    // [確認_正常系] - 切り離した後もスレッド関数が arg に印を立てること。
}

#endif /* PLATFORM_LINUX */
