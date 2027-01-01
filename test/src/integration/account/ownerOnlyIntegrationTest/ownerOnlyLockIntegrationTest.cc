#include "ownerOnlyIntegrationTestSupport.h"

#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/runtime/process.h>
#include <cplat/sync/sync.h>

#include <fstream>
#include <iterator>

namespace
{

/** 所有者限定でないファイルに書いておく内容。 */
const char kContents[] = "contents";

/** ファイルの内容を返す。 */
std::string contents_of(const std::string &path)
{
    std::ifstream stream(path, std::ios::binary);

    return std::string(std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>());
}

/** 所有者限定でない権限のファイルを、内容を書いて作る。 */
bool create_shared_file(const std::string &path)
{
    {
        std::ofstream stream(path, std::ios::binary);

        stream << kContents;
    }

    return share_file(path);
}

} // namespace

class ownerOnlyLockIntegrationTest : public Test
{
  protected:
    // [サブ手順 名前=ownerOnlyLockIntegrationTest.SetUp]
    void SetUp() override
    {
        path_ = "ownerOnlyLockIntegrationTest-" + std::to_string(cplat_process_get_pid()) + ".lock";
        remove_file(path_); // [状態] - 前回の実行のファイルを削除する。
    }
    // [サブ手順終了]

    // [サブ手順 名前=ownerOnlyLockIntegrationTest.TearDown]
    void TearDown() override
    {
        cplat_interprocess_lock_dispose(lock_);     // [手順] - ロックを破棄する。
        cplat_interprocess_lock_dispose(other_);    // [手順] - 2 つ目のロックを破棄する。
        cplat_interprocess_rwlock_dispose(rwlock_); // [手順] - 読み書きロックを破棄する。
        remove_file(path_);                         // [手順] - ファイルを削除する。
    }
    // [サブ手順終了]

    std::string path_;
    cplat_interprocess_lock *lock_ = nullptr;
    cplat_interprocess_lock *other_ = nullptr;
    cplat_interprocess_rwlock *rwlock_ = nullptr;
};

// 所有者限定で作成したロック ファイルの所有者と権限が定めたとおりで、2 つ目のハンドルから同じロックを開けることの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, lock_file_has_exact_protection_and_can_be_shared)
{
    // Arrange
    const std::string expected = owner_only_protection(true); // [状態] - 所有者を含めた所有者限定の権限を期待値とする。

    // Pre-Assert

    // Act
    // [手順] - 所有者限定を指定して cplat_interprocess_lock_open() を呼び出す。
    const int open_ret = cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock_);
    const std::string actual = protection_of(path_); // [手順] - 作成したファイルの権限を、OS の関数で読む。

    // [手順] - 同じパスと所有者限定を指定して cplat_interprocess_lock_open() を呼び出す。
    const int other_ret = cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &other_);

    // [手順] - 1 つ目のハンドルで cplat_interprocess_lock_lock() を呼び出す。
    const int lock_ret = cplat_interprocess_lock_lock(lock_, cplat_timespan_zero());

    // [手順] - 2 つ目のハンドルで cplat_interprocess_lock_lock() を呼び出す。
    const int busy_ret = cplat_interprocess_lock_lock(other_, cplat_timespan_zero());

    // Assert
    EXPECT_EQ(CPLAT_OK, open_ret);       // [確認_正常系] - 1 つ目を開いた戻り値が CPLAT_OK であること。
    EXPECT_EQ(expected, actual);         // [確認_正常系] - 所有者と権限が期待値と完全に一致すること。
    EXPECT_EQ(CPLAT_OK, other_ret);      // [確認_正常系] - 2 つ目を開いた戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, lock_ret);       // [確認_正常系] - 1 つ目のハンドルがロックを取得できること。
    EXPECT_EQ(CPLAT_ERR_BUSY, busy_ret); // [確認_正常系] - 2 つ目のハンドルの取得が CPLAT_ERR_BUSY であること。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

// 読み書きロックも、同じ所有者と権限で作成されることの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, rwlock_file_has_exact_protection)
{
    // Arrange
    const std::string expected = owner_only_protection(true); // [状態] - 所有者を含めた所有者限定の権限を期待値とする。

    // Pre-Assert

    // Act
    // [手順] - 所有者限定を指定して cplat_interprocess_rwlock_open() を呼び出す。
    const int open_ret = cplat_interprocess_rwlock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &rwlock_);
    const std::string actual = protection_of(path_); // [手順] - 作成したファイルの権限を、OS の関数で読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, open_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(expected, actual);   // [確認_正常系] - 所有者と権限が期待値と完全に一致すること。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

// 所有者限定でない既存のファイルを、内容と権限を変えずに拒否し、指定が 0 の場合は開けることの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, existing_shared_file_is_rejected_without_change)
{
    // Arrange
    // [状態] - ほかのユーザーが読めるファイルを作る。
    // [状態確認] - ファイルを作れること。
    ASSERT_TRUE(create_shared_file(path_));
    const std::string before = protection_of(path_); // [状態] - 作成したファイルの権限を記録する。

    // Pre-Assert

    // Act
    // [手順] - 所有者限定を指定して cplat_interprocess_lock_open() を呼び出す。
    const int lock_ret = cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock_);

    // [手順] - 所有者限定を指定して cplat_interprocess_rwlock_open() を呼び出す。
    const int rwlock_ret = cplat_interprocess_rwlock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &rwlock_);
    const std::string after = protection_of(path_);  // [手順] - 拒否した後の権限を読む。
    const std::string contents = contents_of(path_); // [手順] - 拒否した後の内容を読む。

    // [手順] - 指定を 0 として cplat_interprocess_lock_open() を呼び出す。
    const int plain_ret = cplat_interprocess_lock_open(path_.c_str(), 0U, &other_);

    // Assert
    // [確認_異常系] - cplat_interprocess_lock_open() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, lock_ret);

    // [確認_異常系] - cplat_interprocess_rwlock_open() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, rwlock_ret);
    EXPECT_EQ(before, after);                    // [確認_異常系] - 権限が変わらないこと。
    EXPECT_EQ(std::string(kContents), contents); // [確認_異常系] - 内容が変わらないこと。
    EXPECT_EQ(CPLAT_OK, plain_ret);              // [確認_正常系] - 指定が 0 の場合の戻り値が CPLAT_OK であること。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

// ディスクリプターで受け渡したロックも、ファイルの権限が広がった後は開かないことの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, descriptor_keeps_owner_only_check)
{
    // Arrange
    unsigned char descriptor[512];
    size_t descriptor_size = sizeof(descriptor);

    // [状態] - 所有者限定でロックを開く。
    // [状態確認] - cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock_));

    // [状態] - ロックをディスクリプターに書き出す。
    // [状態確認] - cplat_interprocess_lock_export_descriptor() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_interprocess_lock_export_descriptor(lock_, descriptor, &descriptor_size));

    // Pre-Assert

    // Act
    // [手順] - 権限を変える前に cplat_interprocess_lock_import_descriptor() を呼び出す。
    const int before_ret = cplat_interprocess_lock_import_descriptor(descriptor, descriptor_size, &other_);
    cplat_interprocess_lock_dispose(other_);
    other_ = nullptr;
    const bool shared = share_file(path_); // [手順] - ほかのユーザーが読める権限に変える。

    // [手順] - 権限を変えた後に cplat_interprocess_lock_import_descriptor() を呼び出す。
    const int after_ret = cplat_interprocess_lock_import_descriptor(descriptor, descriptor_size, &other_);

    // Assert
    EXPECT_EQ(CPLAT_OK, before_ret); // [確認_正常系] - 権限を変える前の戻り値が CPLAT_OK であること。
    EXPECT_TRUE(shared);             // [確認_正常系] - 権限を変えられること。

    // [確認_異常系] - 権限を変えた後の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, after_ret);
    EXPECT_EQ(nullptr, other_); // [確認_異常系] - ロックの格納先が書き換えられていないこと。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

// 指定を記録していない版 1 のディスクリプターを、保護なしで開かずに拒否することの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, version_1_descriptor_is_rejected)
{
    // Arrange
    unsigned char descriptor[512];
    size_t descriptor_size = sizeof(descriptor);

    // [状態] - 所有者限定でロックを開く。
    // [状態確認] - cplat_interprocess_lock_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock_));

    // [状態] - ロックをディスクリプターに書き出す。
    // [状態確認] - cplat_interprocess_lock_export_descriptor() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_interprocess_lock_export_descriptor(lock_, descriptor, &descriptor_size));
    descriptor[4] = 1U; // [状態] - 版を 1 にする。
    descriptor[7] = 0U; // [状態] - 版 1 で予約だった領域を 0 にする。

    // Pre-Assert

    // Act
    // [手順] - 版 1 のディスクリプターを指定して cplat_interprocess_lock_import_descriptor() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_import_descriptor(descriptor, descriptor_size, &other_);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_VERSION_MISMATCH であること。
    EXPECT_EQ(CPLAT_ERR_VERSION_MISMATCH, actual_ret);
    EXPECT_EQ(nullptr, other_); // [確認_異常系] - ロックの格納先が書き換えられていないこと。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

// 定義していない指定で、ファイルを作らないことの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, undefined_flags_do_not_create_file)
{
    // Arrange

    // Pre-Assert

    // Act
    // [手順] - 定義していないビットを指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(path_.c_str(), 0x00000002U, &lock_);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_FALSE(file_exists(path_)); // [確認_異常系] - ファイルが作られていないこと。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

#if defined(PLATFORM_LINUX)

// umask() で所有者の権限を禁止していても、0600 で作成されることの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, umask_does_not_change_owner_only_mode)
{
    // Arrange
    const std::string expected = owner_only_protection(true); // [状態] - 所有者限定の権限を期待値とする。
    const mode_t previous = umask(0777);                      // [状態] - umask() で 0777 を設定する。

    // Pre-Assert

    // Act
    // [手順] - 所有者限定を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock_);
    (void)umask(previous); // [手順] - umask() で元の値に戻す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);           // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(expected, protection_of(path_)); // [確認_正常系] - 権限が 0600 であること。
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

// 通常のファイルでない場合に、権限が所有者限定でも拒否することの確認
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.SetUp]
TEST_F(ownerOnlyLockIntegrationTest, fifo_is_rejected)
{
    // Arrange
    // [状態] - 0600 の FIFO を作る。
    // [状態確認] - mkfifo() の戻り値が 0 であること。
    ASSERT_EQ(0, mkfifo(path_.c_str(), 0600));

    // Pre-Assert

    // Act
    // [手順] - 所有者限定を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(path_.c_str(), CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock_);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
}
// [サブ手順参照 名前=ownerOnlyLockIntegrationTest.TearDown]

#endif /* PLATFORM_LINUX */
