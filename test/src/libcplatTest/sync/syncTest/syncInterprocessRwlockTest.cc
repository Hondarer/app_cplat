#include <testfw.h>
#include "../../../cplat_test_timespan.h"

#include "syncTestHelper.h"

using testing::Assign;
using testing::DoAll;
#if defined(PLATFORM_LINUX)
using testing::StrEq;
#endif

// descriptor の出力と復元で同一の interprocess rwlock を再取得できることの確認
TEST(syncInterprocessRwlockTest, descriptor_round_trip_reopens_same_lock)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    InterprocessOsMocks os;
    const char *path = kRwlockIdentity; // [状態] - 識別子を sync.rwlock とする。
#else
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_rwlock");
    const char *path = path_buf; // [状態] - テスト用 lock file パスを用意する。
#endif
    cplat_interprocess_rwlock *lock = nullptr;
    cplat_interprocess_rwlock *restored = nullptr;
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
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd2, LOCK_SH | LOCK_NB))
        .WillOnce(DoAll(
            Assign(&errno, EWOULDBLOCK),
            Return(
                -1))); // [Pre-Assert確認_正常系] - flock() が kFakeFd2、LOCK_SH | LOCK_NB を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - flock() から、errno に EWOULDBLOCK を設定して -1 を返す。
#endif

    // Act
    int create_result = cplat_interprocess_rwlock_open(
        path, &lock); // [手順] - path を指定して cplat_interprocess_rwlock_open() を呼び出す。
    int export_result = cplat_interprocess_rwlock_export_descriptor(
        lock, descriptor,
        &descriptor_size); // [手順] - descriptor のバッファーを指定して cplat_interprocess_rwlock_export_descriptor() を呼び出す。
    int import_result = cplat_interprocess_rwlock_import_descriptor(
        descriptor, descriptor_size,
        &restored); // [手順] - descriptor を指定して cplat_interprocess_rwlock_import_descriptor() を呼び出す。
    int exclusive_lock = cplat_interprocess_rwlock_lock_exclusive(
        lock,
        cplat_test_timespan_zero()); // [手順] - 元ハンドルと cplat_test_timespan_zero() を指定して cplat_interprocess_rwlock_lock_exclusive() を呼び出す。
    int shared_try = cplat_interprocess_rwlock_lock_shared(
        restored, cplat_test_timespan_zero()); // [手順] - 復元ハンドルを指定して cplat_interprocess_rwlock_lock_shared() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              create_result); // [確認_正常系] - cplat_interprocess_rwlock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        export_result); // [確認_正常系] - cplat_interprocess_rwlock_export_descriptor() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        import_result); // [確認_正常系] - cplat_interprocess_rwlock_import_descriptor() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        exclusive_lock); // [確認_正常系] - 元ハンドルに対する cplat_interprocess_rwlock_lock_exclusive() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        shared_try); // [確認_正常系] - 復元ハンドルに対する cplat_interprocess_rwlock_lock_shared() の戻り値が CPLAT_ERR_BUSY であること。(同一の排他インスタンスを参照することの確認)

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
    (void)cplat_interprocess_rwlock_unlock(lock);
    cplat_interprocess_rwlock_dispose(restored);
    cplat_interprocess_rwlock_dispose(lock);
#if defined(PLATFORM_WINDOWS)
    TEST_INTERPROCESS_UNLINK(path);
#endif
}

// NULL バッファーの export で必要な descriptor サイズが報告されることの確認
TEST(syncInterprocessRwlockTest, export_reports_required_descriptor_size)
{
    // Arrange
#if defined(PLATFORM_LINUX)
    InterprocessOsMocks os;
    const char *path = kRwlockIdentity; // [状態] - 識別子を sync.rwlock とする。
#else
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_rwlock_size");
    const char *path = path_buf; // [状態] - テスト用 lock file パスを用意する。
#endif
    cplat_interprocess_rwlock *lock = nullptr;
    size_t descriptor_size = 0U;
    const size_t expected_size = 3U + strlen(path); // [状態] - stub の必要サイズは種別・backend・長さと識別子である。

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(path), O_RDWR | O_CREAT | O_CLOEXEC, 0666))
        .WillOnce(Return(
            kFakeFd)); // [Pre-Assert確認_正常系] - open() が path と等しい文字列、O_RDWR | O_CREAT | O_CLOEXEC、0666 を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
#endif

    // Act
    int create_result = cplat_interprocess_rwlock_open(
        path, &lock); // [手順] - path を指定して cplat_interprocess_rwlock_open() を呼び出す。
    int export_result = cplat_interprocess_rwlock_export_descriptor(
        lock, nullptr,
        &descriptor_size); // [手順] - 必要サイズを問い合わせるため、バッファーに nullptr を指定して cplat_interprocess_rwlock_export_descriptor() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK,
              create_result); // [確認_正常系] - cplat_interprocess_rwlock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_BUFFER_TOO_SMALL,
        export_result); // [確認_正常系] - nullptr バッファーに対する cplat_interprocess_rwlock_export_descriptor() の戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(
        expected_size,
        descriptor_size); // [確認_正常系] - descriptor_size が expected_size と一致すること。(必要な descriptor サイズが報告されたことの確認)

    // Cleanup
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd))
        .WillOnce(Return(0)); // [Pre-Assert確認_正常系] - close() が kFakeFd を指定して 1 回呼び出されること。
                              // [Pre-Assert手順] - close() から 0 を返す。
#endif
    cplat_interprocess_rwlock_dispose(lock);
#if defined(PLATFORM_WINDOWS)
    TEST_INTERPROCESS_UNLINK(path);
#endif
}

// 不正な descriptor の import が拒否されることの確認
TEST(syncInterprocessRwlockTest, corrupt_descriptor_is_rejected)
{
    // Arrange
    unsigned char descriptor[20] = {0}; // [状態] - magic を持たない descriptor を用意する。
    cplat_interprocess_rwlock *lock = nullptr;

    // Pre-Assert

    // Act
    int result = cplat_interprocess_rwlock_import_descriptor(
        descriptor, sizeof(descriptor),
        &lock); // [手順] - 不正 descriptor を指定して cplat_interprocess_rwlock_import_descriptor() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_CORRUPT_DESCRIPTOR,
        result); // [確認_異常系] - 不正な descriptor に対する cplat_interprocess_rwlock_import_descriptor() の戻り値が CPLAT_ERR_CORRUPT_DESCRIPTOR であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。
}

#if defined(PLATFORM_LINUX)

// 2 つ目のハンドルからの共有 try_lock が BUSY になることの確認
TEST(syncInterprocessRwlockTest, second_handle_observes_exclusive_lock)
{
    // Arrange
    InterprocessOsMocks os;
    const char *path = kRwlockIdentity; // [状態] - 識別子を sync.rwlock とする。
    cplat_interprocess_rwlock *lock = nullptr;
    cplat_interprocess_rwlock *other = nullptr;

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
    EXPECT_CALL(os.sys_file, flock(_, _, _, kFakeFd2, LOCK_SH | LOCK_NB))
        .WillOnce(DoAll(
            Assign(&errno, EWOULDBLOCK),
            Return(
                -1))); // [Pre-Assert確認_正常系] - flock() が kFakeFd2、LOCK_SH | LOCK_NB を指定して 1 回呼び出されること。
                       // [Pre-Assert手順] - flock() から、errno に EWOULDBLOCK を設定して -1 を返す。

    // Act
    int open_result = cplat_interprocess_rwlock_open(
        path, &lock); // [手順] - 1 つ目として path を指定して cplat_interprocess_rwlock_open() を呼び出す。
    int other_open = cplat_interprocess_rwlock_open(
        path,
        &other); // [手順] - 同一識別子 path と 2 つ目の格納先を指定して cplat_interprocess_rwlock_open() を呼び出す。
    int lock_result = cplat_interprocess_rwlock_lock_exclusive(
        lock,
        cplat_test_timespan_zero()); // [手順] - 1 つ目のハンドルと cplat_test_timespan_zero() を指定して cplat_interprocess_rwlock_lock_exclusive() を呼び出す。
    int other_try = cplat_interprocess_rwlock_lock_shared(
        other, cplat_test_timespan_zero()); // [手順] - 2 つ目のハンドルを指定して cplat_interprocess_rwlock_lock_shared() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_OK,
        open_result); // [確認_正常系] - 1 つ目の cplat_interprocess_rwlock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK,
              other_open); // [確認_正常系] - 2 つ目の cplat_interprocess_rwlock_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_OK,
        lock_result); // [確認_正常系] - 1 つ目のハンドルに対する cplat_interprocess_rwlock_lock_exclusive() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(
        CPLAT_ERR_BUSY,
        other_try); // [確認_正常系] - 2 つ目のハンドルに対する cplat_interprocess_rwlock_lock_shared() の戻り値が CPLAT_ERR_BUSY であること。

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
    (void)cplat_interprocess_rwlock_unlock(lock);
    cplat_interprocess_rwlock_dispose(other);
    cplat_interprocess_rwlock_dispose(lock);
}

#endif /* PLATFORM_LINUX */

#if defined(PLATFORM_WINDOWS)
// 識別子複製の確保失敗時に OUT_OF_MEMORY を返すことの確認 (Windows)
TEST(syncInterprocessRwlockTest, open_reports_out_of_memory_when_identity_duplication_fails_windows)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_rwlock_dup_oom");
    cplat_interprocess_rwlock *lock = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_malloc(_))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(testing::DoDefault()); // [Pre-Assert確認_異常系] - cplat_malloc() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - dup_string() 内の cplat_malloc() から nullptr を返す。

    // Act
    int actual_ret = cplat_interprocess_rwlock_open(
        path_buf, &lock); // [手順] - 識別子の複製が失敗する状態で cplat_interprocess_rwlock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_rwlock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。

    // Cleanup
    TEST_INTERPROCESS_UNLINK(path_buf);
}

// ハンドルの確保失敗時に OUT_OF_MEMORY を返すことの確認 (Windows)
TEST(syncInterprocessRwlockTest, open_reports_out_of_memory_when_allocation_fails_windows)
{
    // Arrange
    testing::NiceMock<Mock_cplat> mock_cplat;
    char path_buf[256];
    make_test_interprocess_path(path_buf, sizeof(path_buf), "interprocess_rwlock_alloc_oom");
    cplat_interprocess_rwlock *lock = nullptr;

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_calloc(_, _))
        .WillOnce(Return(nullptr))
        .WillRepeatedly(testing::DoDefault()); // [Pre-Assert確認_異常系] - cplat_calloc() が 1 回以上呼び出されること。
                                               // [Pre-Assert手順] - cplat_calloc() から nullptr を返す。

    // Act
    int actual_ret = cplat_interprocess_rwlock_open(
        path_buf, &lock); // [手順] - ハンドルの確保が失敗する状態で cplat_interprocess_rwlock_open() を呼び出す。

    // Assert
    EXPECT_EQ(
        CPLAT_ERR_OUT_OF_MEMORY,
        actual_ret); // [確認_異常系] - cplat_interprocess_rwlock_open() の戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, lock); // [確認_異常系] - lock が nullptr であること。

    // Cleanup
    TEST_INTERPROCESS_UNLINK(path_buf);
}
#endif /* PLATFORM_WINDOWS */
