// プロセス間ロックと読み書きロックの、所有者限定の指定の確認

#if defined(_WIN32)
    // testfw.h が using namespace std; を行う前に Windows SDK を取り込み、byte のあいまいさを避ける。
    #include <cplat/base/windows_sdk.h>
#endif

#include <testfw.h>

#include "syncTestHelper.h"

#include <cstring>
#include <string>

#if defined(PLATFORM_LINUX)
    #include <sys/mock_stat.h>
#elif defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>
    #include <cplat/account/security_windows.h>
    #include <cplat/win32/win32.h>
#endif

using testing::_;
using testing::Assign;
using testing::DoAll;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

/** 確認に使うロック ファイルのパス。OS の関数を mock に替えるため、実体は作らない。 */
const char kIdentity[] = "syncOwnerOnlyLockTest.lock";

/** 開いたロックのうち、開いた側だけに値が入る。 */
struct AnyLock
{
    cplat_interprocess_lock *lock;
    cplat_interprocess_rwlock *rwlock;
};

/** プロセス間ロックと読み書きロックの、開くまでの関数の組。両方が同じ保護で開くことを確かめる。 */
struct LockApi
{
    int (*open)(const char *identity, unsigned int flags, AnyLock *out);
    int (*export_descriptor)(const AnyLock &lock, unsigned char *descriptor, size_t *descriptor_size);
    int (*import_descriptor)(const unsigned char *descriptor, size_t descriptor_size, AnyLock *out);
};

int lock_open(const char *identity, unsigned int flags, AnyLock *out)
{
    return cplat_interprocess_lock_open(identity, flags, &out->lock);
}

int lock_export(const AnyLock &lock, unsigned char *descriptor, size_t *descriptor_size)
{
    return cplat_interprocess_lock_export_descriptor(lock.lock, descriptor, descriptor_size);
}

int lock_import(const unsigned char *descriptor, size_t descriptor_size, AnyLock *out)
{
    return cplat_interprocess_lock_import_descriptor(descriptor, descriptor_size, &out->lock);
}

int rwlock_open(const char *identity, unsigned int flags, AnyLock *out)
{
    return cplat_interprocess_rwlock_open(identity, flags, &out->rwlock);
}

int rwlock_export(const AnyLock &lock, unsigned char *descriptor, size_t *descriptor_size)
{
    return cplat_interprocess_rwlock_export_descriptor(lock.rwlock, descriptor, descriptor_size);
}

int rwlock_import(const unsigned char *descriptor, size_t descriptor_size, AnyLock *out)
{
    return cplat_interprocess_rwlock_import_descriptor(descriptor, descriptor_size, &out->rwlock);
}

const LockApi kLockApi = {lock_open, lock_export, lock_import};
const LockApi kRwlockApi = {rwlock_open, rwlock_export, rwlock_import};

/** どちらのロックも開いていないかを返す。 */
bool has_no_lock(const AnyLock &lock)
{
    return lock.lock == nullptr && lock.rwlock == nullptr;
}

/** 開いたロックを破棄する。 */
void dispose(const AnyLock &lock)
{
    cplat_interprocess_lock_dispose(lock.lock);
    cplat_interprocess_rwlock_dispose(lock.rwlock);
}

} // namespace

struct LockApiParam
{
    const char *name;
    const LockApi *api;
};

void PrintTo(const LockApiParam &, std::ostream *);
void PrintTo(const LockApiParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", api: " << (p.api == &kLockApi ? "lock" : "rwlock");
}

struct UndefinedFlagsParam
{
    const char *name;
    const LockApi *api;
    unsigned int flags;
    int pad = 0; /**< 明示的アラインメントです。 */
};

void PrintTo(const UndefinedFlagsParam &, std::ostream *);
void PrintTo(const UndefinedFlagsParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", api: " << (p.api == &kLockApi ? "lock" : "rwlock") << ", flags: " << p.flags;
}

class syncOwnerOnlyLockUndefinedFlagsTest : public TestWithParam<UndefinedFlagsParam>
{
};

// 定義していないビットを無視せず、ファイルを開く前に拒否することの確認
TEST_P(syncOwnerOnlyLockUndefinedFlagsTest, open_rejects_undefined_flags_before_opening)
{
    // Arrange
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。
#if defined(PLATFORM_LINUX)
    InterprocessOsMocks os; // [状態] - OS の関数の mock を用意する。
#elif defined(PLATFORM_WINDOWS)
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
#endif

    // Pre-Assert
#if defined(PLATFORM_LINUX)
    EXPECT_CALL(os.fcntl, open(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - open() が呼び出されないこと。
#elif defined(PLATFORM_WINDOWS)
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - CreateFileU() が呼び出されないこと。
#endif

    // Act
    // [手順] - 定義していないビットを指定して、ロックを開く関数を呼び出す。
    const int actual_ret = GetParam().api->open(kIdentity, GetParam().flags, &lock);

    // Assert
    // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
    EXPECT_TRUE(has_no_lock(lock)); // [確認_異常系 回数=PARAM] - ロックの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockUndefinedFlagsTest,
                         Values(UndefinedFlagsParam{"lock_next_bit", &kLockApi, 0x00000002U},
                                UndefinedFlagsParam{"lock_with_owner_only", &kLockApi, 0x00000003U},
                                UndefinedFlagsParam{"lock_highest_bit", &kLockApi, 0x80000001U},
                                UndefinedFlagsParam{"rwlock_next_bit", &kRwlockApi, 0x00000002U},
                                UndefinedFlagsParam{"rwlock_with_owner_only", &kRwlockApi, 0x00000003U},
                                UndefinedFlagsParam{"rwlock_highest_bit", &kRwlockApi, 0x80000001U}),
                         [](const TestParamInfo<UndefinedFlagsParam> &param_info)
                         { return std::string(param_info.param.name); });

#if defined(PLATFORM_LINUX)

namespace
{

/** ロックを新しく作成するときの open() の指定。 */
constexpr int kCreateFlags = O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC;

/** 既存のロックを開くときの open() の指定。 */
constexpr int kExistingFlags = O_RDWR | O_CLOEXEC;

/** mock が返す実効ユーザー ID。 */
constexpr uid_t kUserId = 1234U;

/** fstat() が返す所有者とモードを作る。 */
struct stat make_stat(uid_t uid, mode_t mode)
{
    struct stat st = {};

    st.st_uid = uid;
    st.st_mode = mode;

    return st;
}

/**
 * 所有者限定の処理が使う関数の mock。実効ユーザーは kUserId とする。
 * 作成したファイルの保護は crt/ownerOnlyFileTest が確かめるため、ここでは内部関数の mock で結果を与える。
 */
struct OwnerOnlyOsMocks : InterprocessOsMocks
{
    NiceMock<Mock_sys_stat> sys_stat;
    NiceMock<Mock_cplat> cplat;

    OwnerOnlyOsMocks()
    {
        ON_CALL(unistd, geteuid(_, _, _)).WillByDefault(Return(kUserId));
        ON_CALL(cplat, cplat_internal_owner_only_file_protect(_)).WillByDefault(Return(0));
    }
};

} // namespace

class syncOwnerOnlyLockLinuxTest : public TestWithParam<LockApiParam>
{
};

// ファイルがない場合に、排他的に作成して所有者限定にし、開くことの確認
TEST_P(syncOwnerOnlyLockLinuxTest, open_creates_file_exclusively_with_owner_only_mode)
{
    // Arrange
    OwnerOnlyOsMocks os;               // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - open() が、kIdentity と等しい文字列、O_EXCL を含む作成の指定、0600 を指定して 1 回だけ呼び出されること。
    // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kCreateFlags, 0600)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_internal_owner_only_file_protect() が、センチネル記述子 7 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_owner_only_file_protect() から 0 を返す。
    EXPECT_CALL(os.cplat, cplat_internal_owner_only_file_protect(kFakeFd)).WillOnce(Return(0));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して、ロックを開く関数を呼び出す。
    const int actual_ret = GetParam().api->open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    EXPECT_FALSE(has_no_lock(lock)); // [確認_正常系 回数=PARAM] - ロックの格納先に値が入ること。

    // Cleanup
    dispose(lock);
}

// 所有者限定で開いたロックのディスクリプターからも、同じ確認を行い、満たさないファイルを開かないことの確認
TEST_P(syncOwnerOnlyLockLinuxTest, import_verifies_file_of_owner_only_descriptor)
{
    // Arrange
    OwnerOnlyOsMocks os;                   // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr};     // [状態] - 元のロックの格納先を用意する。
    AnyLock restored = {nullptr, nullptr}; // [状態] - 復元するロックの格納先を用意する。
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - open() が、O_EXCL を含む作成の指定で 2 回呼び出されること。(復元でも所有者限定で開くことの確認)
    // [Pre-Assert手順] - open() から 1 回目はセンチネル記述子 7 を返し、2 回目は errno に EEXIST を設定して -1 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kCreateFlags, 0600))
        .WillOnce(Return(kFakeFd))
        .WillOnce(DoAll(Assign(&errno, EEXIST), Return(-1)));
    // [Pre-Assert確認_異常系 回数=PARAM] - open() が、作成しない指定で 1 回呼び出されること。
    // [Pre-Assert手順] - open() からセンチネル記述子 8 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kExistingFlags, _)).WillOnce(Return(kFakeFd2));
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_owner_only_file_protect() が、作成したセンチネル記述子 7 だけを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_owner_only_file_protect() から 0 を返す。
    EXPECT_CALL(os.cplat, cplat_internal_owner_only_file_protect(kFakeFd)).WillOnce(Return(0));
    // [Pre-Assert確認_異常系 回数=PARAM] - fstat() が、センチネル記述子 8 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、実効ユーザーが所有する 0644 の通常のファイルを設定して 0 を返す。
    EXPECT_CALL(os.sys_stat, fstat(_, _, _, kFakeFd2, _))
        .WillOnce(DoAll(SetArgPointee<4>(make_stat(kUserId, S_IFREG | 0644)), Return(0)));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して、ロックを開く関数を呼び出す。
    const int open_ret = GetParam().api->open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock);
    // [手順] - ロックをディスクリプターに書き出す。
    const int export_ret = GetParam().api->export_descriptor(lock, descriptor, &descriptor_size);
    // [手順] - ディスクリプターからロックを開く。
    const int import_ret = GetParam().api->import_descriptor(descriptor, descriptor_size, &restored);

    // Assert
    EXPECT_EQ(CPLAT_OK, open_ret);   // [確認_正常系 回数=PARAM] - 開く関数の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, export_ret); // [確認_正常系 回数=PARAM] - 書き出しの戻り値が CPLAT_OK であること。
    // [確認_異常系 回数=PARAM] - 復元の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, import_ret);
    EXPECT_TRUE(has_no_lock(restored)); // [確認_異常系 回数=PARAM] - 復元するロックの格納先が書き換えられていないこと。

    // Cleanup
    dispose(lock);
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockLinuxTest,
                         Values(LockApiParam{"lock", &kLockApi}, LockApiParam{"rwlock", &kRwlockApi}),
                         [](const TestParamInfo<LockApiParam> &param_info)
                         { return std::string(param_info.param.name); });

struct ExistingFileParam
{
    const char *name;
    uid_t uid;
    mode_t mode;
    int expected;
    int pad = 0; /**< 明示的アラインメントです。 */
};

void PrintTo(const ExistingFileParam &, std::ostream *);
void PrintTo(const ExistingFileParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", uid: " << p.uid << ", mode: " << p.mode << ", expected: " << p.expected;
}

class syncOwnerOnlyLockExistingFileTest : public TestWithParam<ExistingFileParam>
{
};

// 既存のファイルを確かめ、所有者限定でない場合は、権限を直さず、削除もせずに拒否することの確認
TEST_P(syncOwnerOnlyLockExistingFileTest, open_verifies_existing_file_without_changing_it)
{
    // Arrange
    OwnerOnlyOsMocks os;               // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - open() が、O_EXCL を含む作成の指定で 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、errno に EEXIST を設定して -1 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kCreateFlags, 0600))
        .WillOnce(DoAll(Assign(&errno, EEXIST), Return(-1)));
    // [Pre-Assert確認_正常系 回数=PARAM] - open() が、作成しない指定で 1 回呼び出されること。
    // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kExistingFlags, _)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_正常系 回数=PARAM] - fstat() が、センチネル記述子 7 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、指定の所有者とモードを設定して 0 を返す。
    EXPECT_CALL(os.sys_stat, fstat(_, _, _, kFakeFd, _))
        .WillOnce(DoAll(SetArgPointee<4>(make_stat(GetParam().uid, GetParam().mode)), Return(0)));
    EXPECT_CALL(os.sys_stat, fchmod(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系 回数=PARAM] - fchmod() が呼び出されないこと。
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_internal_owner_only_file_protect() が呼び出されないこと。
    EXPECT_CALL(os.cplat, cplat_internal_owner_only_file_protect(_)).Times(0);
    EXPECT_CALL(os.unistd, unlink(_, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系 回数=PARAM] - unlink() が呼び出されないこと。
    // [Pre-Assert確認_正常系 回数=PARAM] - close() が、センチネル記述子 7 を指定して 1 回呼び出されること。(拒否した場合にも記述子を閉じることの確認)
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd)).WillOnce(Return(0));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    // [確認_正常系 回数=PARAM] - 成功した場合だけ、ロックの格納先に値が入ること。
    EXPECT_EQ(GetParam().expected != CPLAT_OK, has_no_lock(lock));

    // Cleanup
    dispose(lock);
}

INSTANTIATE_TEST_SUITE_P(
    , syncOwnerOnlyLockExistingFileTest,
    Values(ExistingFileParam{"owner_only", kUserId, S_IFREG | 0600, CPLAT_OK},
           ExistingFileParam{"owner_read_only", kUserId, S_IFREG | 0400, CPLAT_OK},
           ExistingFileParam{"group_read", kUserId, S_IFREG | 0640, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"group_write", kUserId, S_IFREG | 0620, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"group_execute", kUserId, S_IFREG | 0610, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"other_read", kUserId, S_IFREG | 0604, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"other_write", kUserId, S_IFREG | 0602, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"other_execute", kUserId, S_IFREG | 0601, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"umask_022", kUserId, S_IFREG | 0644, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"other_user", kUserId + 1U, S_IFREG | 0600, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"root", 0U, S_IFREG | 0600, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"fifo", kUserId, S_IFIFO | 0600, CPLAT_ERR_PERMISSION_DENIED},
           ExistingFileParam{"character_device", kUserId, S_IFCHR | 0600, CPLAT_ERR_PERMISSION_DENIED}),
    [](const TestParamInfo<ExistingFileParam> &param_info) { return std::string(param_info.param.name); });

// 既存のファイルの所有者と権限を読めない場合に、ファイルを残したまま、開かずに失敗を返すことの確認
TEST(syncOwnerOnlyLockExistingFileFailureTest, open_fails_when_existing_file_cannot_be_verified)
{
    // Arrange
    OwnerOnlyOsMocks os;               // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - open() が、O_EXCL を含む作成の指定で 1 回呼び出されること。
    // [Pre-Assert手順] - open() から、errno に EEXIST を設定して -1 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kCreateFlags, 0600))
        .WillOnce(DoAll(Assign(&errno, EEXIST), Return(-1)));
    // [Pre-Assert確認_異常系] - open() が、作成しない指定で 1 回呼び出されること。
    // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), kExistingFlags, _)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_異常系] - fstat() が、センチネル記述子 7 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - fstat() から、所有者限定の値を設定し、errno に EIO を設定して -1 を返す。
    EXPECT_CALL(os.sys_stat, fstat(_, _, _, kFakeFd, _))
        .WillOnce(DoAll(SetArgPointee<4>(make_stat(kUserId, S_IFREG | 0600)), Assign(&errno, EIO), Return(-1)));
    EXPECT_CALL(os.unistd, unlink(_, _, _, _)).Times(0); // [Pre-Assert確認_異常系] - unlink() が呼び出されないこと。
    // [Pre-Assert確認_異常系] - close() が、センチネル記述子 7 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd)).WillOnce(Return(0));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_TRUE(has_no_lock(lock));           // [確認_異常系] - ロックの格納先が書き換えられていないこと。
}

struct CreatedFileParam
{
    const char *name;
    int protect_errno; /**< 作成したファイルの保護の失敗を表す errno の値。 */
    int expected;
};

void PrintTo(const CreatedFileParam &, std::ostream *);
void PrintTo(const CreatedFileParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", protect_errno: " << p.protect_errno << ", expected: " << p.expected;
}

class syncOwnerOnlyLockCreatedFileTest : public TestWithParam<CreatedFileParam>
{
};

// 作成したファイルを保護できない場合に、ファイルを残したまま、開かずに失敗を返すことの確認
TEST_P(syncOwnerOnlyLockCreatedFileTest, open_fails_when_created_file_is_not_protected)
{
    // Arrange
    OwnerOnlyOsMocks os;               // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - open() が 1 回だけ呼び出されること。
    // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, _, _, _)).WillOnce(Return(kFakeFd));
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_owner_only_file_protect() が、センチネル記述子 7 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_owner_only_file_protect() から、指定の errno の値を返す。
    EXPECT_CALL(os.cplat, cplat_internal_owner_only_file_protect(kFakeFd)).WillOnce(Return(GetParam().protect_errno));
    EXPECT_CALL(os.unistd, unlink(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - unlink() が呼び出されないこと。
    // [Pre-Assert確認_異常系 回数=PARAM] - close() が、センチネル記述子 7 を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - close() から 0 を返す。
    EXPECT_CALL(os.unistd, close(_, _, _, kFakeFd)).WillOnce(Return(0));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    EXPECT_TRUE(has_no_lock(lock));             // [確認_異常系 回数=PARAM] - ロックの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockCreatedFileTest,
                         Values(CreatedFileParam{"owner_or_mode_not_kept", ENOTSUP, CPLAT_ERR_UNSUPPORTED},
                                CreatedFileParam{"access_denied", EACCES, CPLAT_ERR_PERMISSION_DENIED},
                                CreatedFileParam{"io_error", EIO, CPLAT_ERR_UNKNOWN}),
                         [](const TestParamInfo<CreatedFileParam> &param_info)
                         { return std::string(param_info.param.name); });

struct OpenErrorParam
{
    const char *name;
    int create_errno;
    int existing_errno;
    int expected_open_count;
    int expected;
};

void PrintTo(const OpenErrorParam &, std::ostream *);
void PrintTo(const OpenErrorParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", create_errno: " << p.create_errno << ", existing_errno: " << p.existing_errno
        << ", expected_open_count: " << p.expected_open_count << ", expected: " << p.expected;
}

class syncOwnerOnlyLockOpenErrorTest : public TestWithParam<OpenErrorParam>
{
};

// ファイルを開けない場合に、アクセスの拒否とそのほかの失敗を区別し、作成をやり直さないことの確認
TEST_P(syncOwnerOnlyLockOpenErrorTest, open_reports_os_failure)
{
    // Arrange
    OwnerOnlyOsMocks os;               // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。
    int open_count = 0;                // [状態] - open() の呼び出し回数を 0 にする。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - open() が 1 回以上呼び出されること。
    // [Pre-Assert手順] - open() から、1 回目は create_errno、2 回目以降は existing_errno を errno に設定して -1 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, _, _, _))
        .WillRepeatedly(
            [&open_count](const char *, const int, const char *, const char *, int, int)
            {
                open_count++;
                errno = (open_count == 1) ? GetParam().create_errno : GetParam().existing_errno;
                return -1;
            });
    EXPECT_CALL(os.unistd, close(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - close() が呼び出されないこと。

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    // [確認_異常系 回数=PARAM] - open() の呼び出し回数が、期待する回数であること。
    EXPECT_EQ(GetParam().expected_open_count, open_count);
    EXPECT_TRUE(has_no_lock(lock)); // [確認_異常系 回数=PARAM] - ロックの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockOpenErrorTest,
                         Values(OpenErrorParam{"create_EACCES", EACCES, 0, 1, CPLAT_ERR_PERMISSION_DENIED},
                                OpenErrorParam{"create_EPERM", EPERM, 0, 1, CPLAT_ERR_PERMISSION_DENIED},
                                OpenErrorParam{"create_ENOENT", ENOENT, 0, 1, CPLAT_ERR_UNKNOWN},
                                OpenErrorParam{"create_EMFILE", EMFILE, 0, 1, CPLAT_ERR_UNKNOWN},
                                OpenErrorParam{"existing_EACCES", EEXIST, EACCES, 2, CPLAT_ERR_PERMISSION_DENIED},
                                OpenErrorParam{"existing_ENOENT", EEXIST, ENOENT, 2, CPLAT_ERR_UNKNOWN}),
                         [](const TestParamInfo<OpenErrorParam> &param_info)
                         { return std::string(param_info.param.name); });

// 指定が 0 の場合に、権限の設定と確認を行わないことの確認
TEST(syncOwnerOnlyLockTest, open_without_flags_does_not_check_protection)
{
    // Arrange
    OwnerOnlyOsMocks os;               // [状態] - OS の関数の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - open() が、O_EXCL を含まない作成の指定と 0666 を指定して 1 回だけ呼び出されること。
    // [Pre-Assert手順] - open() からセンチネル記述子 7 を返す。
    EXPECT_CALL(os.fcntl, open(_, _, _, StrEq(kIdentity), O_RDWR | O_CREAT | O_CLOEXEC, 0666))
        .WillOnce(Return(kFakeFd));
    EXPECT_CALL(os.sys_stat, fchmod(_, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - fchmod() が呼び出されないこと。
    EXPECT_CALL(os.sys_stat, fstat(_, _, _, _, _)).Times(0); // [Pre-Assert確認_正常系] - fstat() が呼び出されないこと。

    // Act
    // [手順] - 指定を 0 として cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, 0U, &lock.lock);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。

    // Cleanup
    dispose(lock);
}

#elif defined(PLATFORM_WINDOWS)

namespace
{

/** mock が返すロック ファイルのハンドル (偽の値)。 */
HANDLE const kFile = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x5001U));

} // namespace

class syncOwnerOnlyLockWindowsTest : public TestWithParam<LockApiParam>
{
};

// 所有者を設定した所有者限定の属性で作成し、開いたハンドルで、所有者も含めて確かめることの確認
TEST_P(syncOwnerOnlyLockWindowsTest, open_creates_with_security_and_verifies_opened_handle)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    AnyLock lock = {nullptr, nullptr};   // [状態] - ロックの格納先を用意する。
    SECURITY_ATTRIBUTES *built = nullptr;

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_internal_security_init_owner_only_file() が、所有者を設定する指定で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_file() から、渡された属性の場所を記録して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, testing::Ne(0), _))
        .WillOnce(
            [&built](cplat_internal_security *security, int, cplat_error *)
            {
                built = &security->attributes;
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系 回数=PARAM] - CreateFileU() が、記録した属性と OPEN_ALWAYS を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() から、偽のハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(StrEq(kIdentity), GENERIC_READ | GENERIC_WRITE, _,
                                        testing::Eq(testing::ByRef(built)), OPEN_ALWAYS, _, _))
        .WillOnce(Return(kFile));
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_internal_security_verify_owner_only() が、開いたハンドルと、所有者も確かめる指定で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_verify_owner_only() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_verify_owner_only(kFile, testing::Ne(0), _))
        .WillOnce(Return(CPLAT_OK));
    // [Pre-Assert確認_正常系 回数=PARAM] - CloseHandle() が、開いたハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFile)).WillOnce(Return(TRUE));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して、ロックを開く関数を呼び出す。
    const int actual_ret = GetParam().api->open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    EXPECT_FALSE(has_no_lock(lock)); // [確認_正常系 回数=PARAM] - ロックの格納先に値が入ること。
    EXPECT_NE(nullptr, built);       // [確認_正常系 回数=PARAM] - 属性を NULL にせずに作成したこと。

    // Cleanup
    dispose(lock);
}

// 所有者限定で開いたロックのディスクリプターからも、同じ確認を行い、満たさないファイルを開かないことの確認
TEST_P(syncOwnerOnlyLockWindowsTest, import_verifies_file_of_owner_only_descriptor)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    AnyLock lock = {nullptr, nullptr};     // [状態] - 元のロックの格納先を用意する。
    AnyLock restored = {nullptr, nullptr}; // [状態] - 復元するロックの格納先を用意する。
    unsigned char descriptor[64] = {0};
    size_t descriptor_size = sizeof(descriptor);
    // [状態] - CloseHandle() から TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, CloseHandle(_, _, _, kFile)).WillByDefault(Return(TRUE));

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_security_init_owner_only_file() が 2 回呼び出されること。(復元でも所有者限定で開くことの確認)
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_file() から CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, testing::Ne(0), _))
        .Times(2)
        .WillRepeatedly(Return(CPLAT_OK));
    // [Pre-Assert確認_異常系 回数=PARAM] - CreateFileU() が、属性を指定して 2 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() から、偽のハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(StrEq(kIdentity), _, _, testing::NotNull(), OPEN_ALWAYS, _, _))
        .Times(2)
        .WillRepeatedly(Return(kFile));
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_security_verify_owner_only() が 2 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_verify_owner_only() から 1 回目は CPLAT_OK、2 回目は CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_verify_owner_only(kFile, testing::Ne(0), _))
        .WillOnce(Return(CPLAT_OK))
        .WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して、ロックを開く関数を呼び出す。
    const int open_ret = GetParam().api->open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock);
    // [手順] - ロックをディスクリプターに書き出す。
    const int export_ret = GetParam().api->export_descriptor(lock, descriptor, &descriptor_size);
    // [手順] - ディスクリプターからロックを開く。
    const int import_ret = GetParam().api->import_descriptor(descriptor, descriptor_size, &restored);

    // Assert
    EXPECT_EQ(CPLAT_OK, open_ret);   // [確認_正常系 回数=PARAM] - 開く関数の戻り値が CPLAT_OK であること。
    EXPECT_EQ(CPLAT_OK, export_ret); // [確認_正常系 回数=PARAM] - 書き出しの戻り値が CPLAT_OK であること。
    // [確認_異常系 回数=PARAM] - 復元の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, import_ret);
    EXPECT_TRUE(has_no_lock(restored)); // [確認_異常系 回数=PARAM] - 復元するロックの格納先が書き換えられていないこと。

    // Cleanup
    dispose(lock);
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockWindowsTest,
                         Values(LockApiParam{"lock", &kLockApi}, LockApiParam{"rwlock", &kRwlockApi}),
                         [](const TestParamInfo<LockApiParam> &param_info)
                         { return std::string(param_info.param.name); });

struct ResultMappingParam
{
    const char *name;
    int source;
    int expected;
};

void PrintTo(const ResultMappingParam &, std::ostream *);
void PrintTo(const ResultMappingParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", source: " << p.source << ", expected: " << p.expected;
}

class syncOwnerOnlyLockInitFailureTest : public TestWithParam<ResultMappingParam>
{
};

// 所有者限定の属性を組み立てられない場合に、保護なしでファイルを開かないことの確認
TEST_P(syncOwnerOnlyLockInitFailureTest, open_does_not_create_file_when_security_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;   // [状態] - cplat の mock を用意する。
    AnyLock lock = {nullptr, nullptr}; // [状態] - ロックの格納先を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_security_init_owner_only_file() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_file() から、指定の結果コードを返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, _, _)).WillOnce(Return(GetParam().source));
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - CreateFileU() が呼び出されないこと。

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    EXPECT_TRUE(has_no_lock(lock));             // [確認_異常系 回数=PARAM] - ロックの格納先が書き換えられていないこと。
}

class syncOwnerOnlyLockVerifyFailureTest : public TestWithParam<ResultMappingParam>
{
};

// 開いたファイルが所有者限定でない場合に、ファイルを残したまま、ハンドルを閉じて失敗を返すことの確認
TEST_P(syncOwnerOnlyLockVerifyFailureTest, open_closes_handle_and_keeps_file_when_verification_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    AnyLock lock = {nullptr, nullptr};   // [状態] - ロックの格納先を用意する。
    // [状態] - cplat_internal_security_init_owner_only_file() から CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, _, _)).WillByDefault(Return(CPLAT_OK));
    // [状態] - CreateFileU() から、偽のハンドルを返すように既定動作を設定する。
    ON_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).WillByDefault(Return(kFile));

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - cplat_internal_security_verify_owner_only() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_verify_owner_only() から、指定の結果コードを返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_verify_owner_only(kFile, _, _)).WillOnce(Return(GetParam().source));
    EXPECT_CALL(mock_windows, DeleteFileW(_, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系 回数=PARAM] - DeleteFileW() が呼び出されないこと。
    // [Pre-Assert確認_異常系 回数=PARAM] - CloseHandle() が、開いたハンドルを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, kFile)).WillOnce(Return(TRUE));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    EXPECT_TRUE(has_no_lock(lock));             // [確認_異常系 回数=PARAM] - ロックの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockInitFailureTest,
                         Values(ResultMappingParam{"permission_denied", CPLAT_ERR_PERMISSION_DENIED,
                                                   CPLAT_ERR_PERMISSION_DENIED},
                                ResultMappingParam{"unsupported", CPLAT_ERR_UNSUPPORTED, CPLAT_ERR_UNSUPPORTED},
                                ResultMappingParam{"out_of_memory", CPLAT_ERR_OUT_OF_MEMORY, CPLAT_ERR_OUT_OF_MEMORY},
                                ResultMappingParam{"other", CPLAT_ERR_INVALID_ARGUMENT, CPLAT_ERR_UNKNOWN}),
                         [](const TestParamInfo<ResultMappingParam> &param_info)
                         { return std::string(param_info.param.name); });

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockVerifyFailureTest,
                         Values(ResultMappingParam{"permission_denied", CPLAT_ERR_PERMISSION_DENIED,
                                                   CPLAT_ERR_PERMISSION_DENIED},
                                ResultMappingParam{"unsupported", CPLAT_ERR_UNSUPPORTED, CPLAT_ERR_UNSUPPORTED},
                                ResultMappingParam{"other", CPLAT_ERR_INVALID_ARGUMENT, CPLAT_ERR_UNKNOWN}),
                         [](const TestParamInfo<ResultMappingParam> &param_info)
                         { return std::string(param_info.param.name); });

struct CreateFileErrorParam
{
    const char *name;
    DWORD last_error;
    int expected;
};

void PrintTo(const CreateFileErrorParam &, std::ostream *);
void PrintTo(const CreateFileErrorParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", last_error: " << p.last_error << ", expected: " << p.expected;
}

class syncOwnerOnlyLockCreateFileErrorTest : public TestWithParam<CreateFileErrorParam>
{
};

// 所有者限定でファイルを開けない場合に、アクセスの拒否とそのほかの失敗を区別することの確認
TEST_P(syncOwnerOnlyLockCreateFileErrorTest, open_reports_os_failure)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    AnyLock lock = {nullptr, nullptr};   // [状態] - ロックの格納先を用意する。
    // [状態] - cplat_internal_security_init_owner_only_file() から CPLAT_OK を返すように既定動作を設定する。
    ON_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, _, _)).WillByDefault(Return(CPLAT_OK));

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - CreateFileU() が 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() から INVALID_HANDLE_VALUE を返す。
    EXPECT_CALL(mock_cplat, CreateFileU(_, _, _, _, _, _, _)).WillOnce(Return(INVALID_HANDLE_VALUE));
    // [Pre-Assert確認_異常系 回数=PARAM] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から、指定のエラー コードを返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(GetParam().last_error));

    // Act
    // [手順] - CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, CPLAT_INTERPROCESS_LOCK_OWNER_ONLY, &lock.lock);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    EXPECT_TRUE(has_no_lock(lock));             // [確認_異常系 回数=PARAM] - ロックの格納先が書き換えられていないこと。
}

INSTANTIATE_TEST_SUITE_P(, syncOwnerOnlyLockCreateFileErrorTest,
                         Values(CreateFileErrorParam{"ACCESS_DENIED", ERROR_ACCESS_DENIED, CPLAT_ERR_PERMISSION_DENIED},
                                CreateFileErrorParam{"PATH_NOT_FOUND", ERROR_PATH_NOT_FOUND, CPLAT_ERR_UNKNOWN},
                                CreateFileErrorParam{"INVALID_OWNER", ERROR_INVALID_OWNER, CPLAT_ERR_UNKNOWN},
                                CreateFileErrorParam{"NOT_ENOUGH_MEMORY", ERROR_NOT_ENOUGH_MEMORY,
                                                     CPLAT_ERR_OUT_OF_MEMORY}),
                         [](const TestParamInfo<CreateFileErrorParam> &param_info)
                         { return std::string(param_info.param.name); });

// 指定が 0 の場合に、既定の属性で開き、権限を確かめないことの確認
TEST(syncOwnerOnlyLockTest, open_without_flags_does_not_check_protection)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    AnyLock lock = {nullptr, nullptr};   // [状態] - ロックの格納先を用意する。
    // [状態] - CloseHandle() から TRUE を返すように既定動作を設定する。
    ON_CALL(mock_windows, CloseHandle(_, _, _, kFile)).WillByDefault(Return(TRUE));

    // Pre-Assert
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_internal_security_init_owner_only_file() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - CreateFileU() が、属性に NULL を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileU() から、偽のハンドルを返す。
    EXPECT_CALL(mock_cplat, CreateFileU(StrEq(kIdentity), _, _, nullptr, OPEN_ALWAYS, _, _)).WillOnce(Return(kFile));
    EXPECT_CALL(mock_cplat, cplat_internal_security_verify_owner_only(_, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - cplat_internal_security_verify_owner_only() が呼び出されないこと。

    // Act
    // [手順] - 指定を 0 として cplat_interprocess_lock_open() を呼び出す。
    const int actual_ret = cplat_interprocess_lock_open(kIdentity, 0U, &lock.lock);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。

    // Cleanup
    dispose(lock);
}

#endif /* PLATFORM_ */
