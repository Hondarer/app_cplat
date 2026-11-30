#include <testfw.h>
#include "../../../cplat_test_timespan.h"

#include "syncTestHelper.h"

using testing::Assign;
using testing::DoAll;
#if defined(PLATFORM_LINUX)
using testing::StrEq;
#endif

// descriptor の出力と復元で同一の interprocess lock を再取得できることの確認
TEST(syncInterprocessLockTest, descriptor_round_trip_reopens_same_lock)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    InterprocessOsMocks os;
    const char *path = kLockIdentity; // [状態] - 識別子を sync.lock とする。
#else
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_lock");
    const char *path = path_buf; // [状態] - テスト用 lock file パスを用意する。
#endif
    cplat_interprocess_lock *lock = nullptr;
    cplat_interprocess_lock *restored = nullptr;
    unsigned char descriptor[512];
    size_t descriptor_size = sizeof(descriptor);

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(path), O_RDWR | O_CREAT | O_CLOEXEC, 0666))
        .WillOnce(Return(kFakeFd))
        .WillOnce(Return(
            kFakeFd2)); // [Pre-Assert確認_正常系] - open() が path と等しい文字列、O_RDWR | O_CREAT | O_CLOEXEC、0666 を指定して 2 回呼び出されること。
                        // [Pre-Assert手順] - open() から 1 回目はセンチネル記述子 7、2 回目は 8 を返す。
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd, LOCK_EX | LOCK_NB))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - flock() が kFakeFd、LOCK_EX | LOCK_NB を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - flock() から 0 を返す。
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd2, LOCK_EX | LOCK_NB))
        .WillOnce(DoAll(
            Assign(&errno, EWOULDBLOCK),
            Return(
                -1))); // [Pre-Assert確認_正常系] - flock() が kFakeFd2、LOCK_EX | LOCK_NB を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - flock() から、errno に EWOULDBLOCK を設定して -1 を返す。
#endif

    // Act
    int open_result = cplat_interprocess_lock_open(
        path, &lock); // [手順] - path を指定して cplat_interprocess_lock_open() を呼び出す。
    int export_result = cplat_interprocess_lock_export_descriptor(
        lock, descriptor,
        &descriptor_size); // [手順] - descriptor のバッファーを指定して cplat_interprocess_lock_export_descriptor() を呼び出す。
    int import_result = cplat_interprocess_lock_import_descriptor(
        descriptor, descriptor_size,
        &restored); // [手順] - descriptor を指定して cplat_interprocess_lock_import_descriptor() を呼び出す。
    int first_lock = cplat_interprocess_lock_lock(
        lock,
        cplat_test_timespan_zero()); // [手順] - 元ハンドルと cplat_test_timespan_zero() を指定して cplat_interprocess_lock_lock() を呼び出す。
    int second_try = cplat_interprocess_lock_lock(
        restored, cplat_test_timespan_zero()); // [手順] - 復元ハンドルを指定して cplat_interprocess_lock_lock() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              open_result); // [確認_正常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        export_result); // [確認_正常系] - cplat_interprocess_lock_export_descriptor() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        import_result); // [確認_正常系] - cplat_interprocess_lock_import_descriptor() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        first_lock); // [確認_正常系] - 元ハンドルに対する cplat_interprocess_lock_lock() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        second_try); // [確認_正常系] - 復元ハンドルに対する cplat_interprocess_lock_lock() の戻り値が CPLAT_ERR_BUSY であること。(同一のロック インスタンスを参照することの確認)

    // Cleanup
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd, LOCK_UN))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - flock() が kFakeFd、LOCK_UN を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - flock() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が kFakeFd を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd2))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が kFakeFd2 を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から 0 を返す。
#endif
    (void)cplat_interprocess_lock_unlock(lock);
    cplat_interprocess_lock_dispose(restored);
    cplat_interprocess_lock_dispose(lock);
#if defined(PLATFORM_WINDOWS)
    TEST_INTERPROCESS_UNLINK(path);
#endif
}

// rwlock の descriptor を interprocess lock として import できないことの確認
TEST(syncInterprocessLockTest, rejects_rwlock_descriptor)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    InterprocessOsMocks os;
    const char *path = kRwlockIdentity; // [状態] - 識別子を sync.rwlock とする。
#else
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_lock_kind");
    const char *path = path_buf; // [状態] - テスト用 lock file パスを用意する。
#endif
    cplat_interprocess_rwlock *rwlock = nullptr;
    cplat_interprocess_lock *lock = nullptr;
    unsigned char descriptor[512];
    size_t descriptor_size = sizeof(descriptor);

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(path), O_RDWR | O_CREAT | O_CLOEXEC, 0666))
        .WillOnce(Return(
            kFakeFd)); // [Pre-Assert確認_正常系] - open() が path と等しい文字列、O_RDWR | O_CREAT | O_CLOEXEC、0666 を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
#endif

    // Act
    int open_result = cplat_interprocess_rwlock_open(
        path, &rwlock); // [手順] - path を指定して cplat_interprocess_rwlock_open() を呼び出す。
    int export_result = cplat_interprocess_rwlock_export_descriptor(
        rwlock, descriptor,
        &descriptor_size); // [手順] - rwlock と descriptor のバッファーを指定して cplat_interprocess_rwlock_export_descriptor() を呼び出す。
    int import_result = cplat_interprocess_lock_import_descriptor(
        descriptor, descriptor_size,
        &lock); // [手順] - rwlock の descriptor を指定して cplat_interprocess_lock_import_descriptor() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              open_result); // [確認_正常系] - cplat_interprocess_rwlock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        export_result); // [確認_正常系] - cplat_interprocess_rwlock_export_descriptor() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        import_result); // [確認_異常系] - 種別の異なる descriptor に対する cplat_interprocess_lock_import_descriptor() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。

    // Cleanup
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd))
        .WillOnce(Return(0)); // [Pre-Assert確認_異常系] - close() が kFakeFd を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から 0 を返す。
#endif
    cplat_interprocess_rwlock_dispose(rwlock);
#if defined(PLATFORM_WINDOWS)
    TEST_INTERPROCESS_UNLINK(path);
#endif
}

#if defined(PLATFORM_LINUX)

// 2 つ目のハンドルからの try_lock が BUSY になることの確認
TEST(syncInterprocessLockTest, second_handle_observes_exclusive_lock)
{
    // Arrange
    InterprocessOsMocks os;
    const char *path = kLockIdentity; // [状態] - 識別子を sync.lock とする。
    cplat_interprocess_lock *lock = nullptr;
    cplat_interprocess_lock *other = nullptr;

    // Pre-Assert
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(path), O_RDWR | O_CREAT | O_CLOEXEC, 0666))
        .WillOnce(Return(kFakeFd))
        .WillOnce(Return(
            kFakeFd2)); // [Pre-Assert確認_正常系] - open() が path と等しい文字列、O_RDWR | O_CREAT | O_CLOEXEC、0666 を指定して 2 回呼び出されること。
                        // [Pre-Assert手順] - open() から 1 回目はセンチネル記述子 7、2 回目は 8 を返す。
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd, LOCK_EX | LOCK_NB))
        .WillOnce(Return(
            0)); // [Pre-Assert確認_正常系] - flock() が kFakeFd、LOCK_EX | LOCK_NB を指定して 1 回呼び出されること。
                 // [Pre-Assert手順] - flock() から 0 を返す。
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd2, LOCK_EX | LOCK_NB))
        .WillOnce(DoAll(
            Assign(&errno, EWOULDBLOCK),
            Return(
                -1))); // [Pre-Assert確認_正常系] - flock() が kFakeFd2、LOCK_EX | LOCK_NB を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - flock() から、errno に EWOULDBLOCK を設定して -1 を返す。

    // Act
    int open_result = cplat_interprocess_lock_open(
        path, &lock); // [手順] - 1 つ目として path を指定して cplat_interprocess_lock_open() を呼び出す。
    int other_open = cplat_interprocess_lock_open(
        path,
        &other); // [手順] - 同一識別子 path と 2 つ目の格納先を指定して cplat_interprocess_lock_open() を呼び出す。
    int lock_result = cplat_interprocess_lock_lock(
        lock,
        cplat_test_timespan_zero()); // [手順] - 1 つ目のハンドルと cplat_test_timespan_zero() を指定して cplat_interprocess_lock_lock() を呼び出す。
    int other_try = cplat_interprocess_lock_lock(
        other, cplat_test_timespan_zero()); // [手順] - 2 つ目のハンドルを指定して cplat_interprocess_lock_lock() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              open_result); // [確認_正常系] - 1 つ目の cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              other_open); // [確認_正常系] - 2 つ目の cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        lock_result); // [確認_正常系] - 1 つ目のハンドルに対する cplat_interprocess_lock_lock() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        other_try); // [確認_正常系] - 2 つ目のハンドルに対する cplat_interprocess_lock_lock() の戻り値が CPLAT_ERR_BUSY であること。

    // Cleanup
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd, LOCK_UN))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - flock() が kFakeFd、LOCK_UN を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - flock() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が kFakeFd を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd2))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が kFakeFd2 を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から 0 を返す。
    (void)cplat_interprocess_lock_unlock(lock);
    cplat_interprocess_lock_dispose(other);
    cplat_interprocess_lock_dispose(lock);
}

#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// 識別子複製の確保失敗時に OUT_OF_MEMORY を返すことの確認 (Windows)
TEST(syncInterprocessLockTest, open_reports_out_of_memory_when_identity_duplication_fails_windows)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_lock_dup_oom");
    cplat_interprocess_lock *lock = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(testing::DoDefault()); // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - 1 回目の dup_string() 内の cplat_malloc() から nullptr を返す。

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        path_buf, &lock); // [手順] - 識別子の複製が失敗する状態で cplat_interprocess_lock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。

    // Cleanup
    TEST_INTERPROCESS_UNLINK(path_buf);
}

// ハンドルの確保失敗時に OUT_OF_MEMORY を返すことの確認 (Windows)
TEST(syncInterprocessLockTest, open_reports_out_of_memory_when_allocation_fails_windows)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_lock_alloc_oom");
    cplat_interprocess_lock *lock = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(testing::DoDefault()); // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
                                               // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。

    // Act
    int actual_ret = cplat_interprocess_lock_open(
        path_buf, &lock); // [手順] - ハンドルの確保が失敗する状態で cplat_interprocess_lock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。

    // Cleanup
    TEST_INTERPROCESS_UNLINK(path_buf);
}
#endif /* PLATFORM_WINDOWS */

// descriptor のインポートで発生した OUT_OF_MEMORY が呼び出し元へ伝播することの確認
TEST(syncInterprocessLockTest, import_descriptor_propagates_out_of_memory)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
    unsigned char descriptor[8] = {1U,  1U,  4U,  'l',
                                   'o', 'c', 'k', 0U}; // [状態] - stub_cplat 形式のディスクリプターを用意する。
    cplat_interprocess_lock *lock = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(
            testing::
                DoDefault()); // [Pre-Assert確認_異常系] - stub_cplat 内の cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - cplat_malloc() から nullptr を返して CPLAT_ERR_OUT_OF_MEMORY を起こさせる。

    // Act
    int actual_ret = cplat_interprocess_lock_import_descriptor(
        descriptor, 7U,
        &lock); // [手順] - cplat_internal_interprocess_sync_descriptor_import() が CPLAT_ERR_OUT_OF_MEMORY を返す状態で cplat_interprocess_lock_import_descriptor() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_lock_import_descriptor() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}
