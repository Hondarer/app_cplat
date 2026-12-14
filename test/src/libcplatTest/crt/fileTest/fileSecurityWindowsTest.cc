#include <testfw.h>

#include <cplat/base/platform.h>
#include <cplat/base/result.h>
#include <cplat/crt/file.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>

namespace
{

const char kOwnerOnlyPath[] = "owner_only_windows.dat";
const wchar_t kOwnerOnlyPathW[] = L"owner_only_windows.dat";
const char kCopyDstPath[] = "copy_dst_windows.dat";
const wchar_t kCopyDstPathW[] = L"copy_dst_windows.dat";

// ファイルの DACL が保護されているか (継承しないか) を返す。読めない場合は -1 を返す。
int dacl_is_protected(const wchar_t *path, DWORD *ace_count_out)
{
    // aclapi.h は rpcndr.h を引き込み、testfw.h の using namespace std; と byte がぶつかるため、
    // windows_sdk.h の範囲の GetFileSecurityW で読む。
    BYTE buffer[4096];
    PSECURITY_DESCRIPTOR sd = reinterpret_cast<PSECURITY_DESCRIPTOR>(buffer);
    DWORD needed = 0U;
    PACL dacl = NULL;
    BOOL present = FALSE;
    BOOL defaulted = FALSE;
    SECURITY_DESCRIPTOR_CONTROL control = 0U;
    DWORD revision = 0U;

    if (!GetFileSecurityW(path, DACL_SECURITY_INFORMATION, sd, (DWORD)sizeof(buffer), &needed) ||
        !GetSecurityDescriptorDacl(sd, &present, &dacl, &defaulted) ||
        !GetSecurityDescriptorControl(sd, &control, &revision))
    {
        return -1;
    }

    *ace_count_out = (present && dacl != NULL) ? (DWORD)dacl->AceCount : 0U;
    return ((control & SE_DACL_PROTECTED) != 0U) ? 1 : 0;
}

} // namespace

class fileSecurityWindowsTest : public Test
{
  protected:
    // [サブ手順 名前=fileSecurityWindowsTest.TearDown]
    void TearDown() override
    {
        (void)DeleteFileW(kOwnerOnlyPathW); // [手順] - 作成したファイルを削除する。
        (void)DeleteFileW(kCopyDstPathW);   // [手順] - 作成したファイルを削除する。
    }
    // [サブ手順終了]
};

// OWNER_ONLY で作成したファイルの DACL が保護され、許可の ACE が 3 つ (実行ユーザー、Administrators、SYSTEM) であることの確認
// [サブ手順参照 名前=fileSecurityWindowsTest.TearDown]
TEST_F(fileSecurityWindowsTest, owner_only_creates_protected_dacl)
{
    // Arrange
    cplat_file file;
    DWORD ace_count = 0U;
    (void)DeleteFileW(kOwnerOnlyPathW); // [状態] - 前回の実行のファイルを削除する。
    cplat_file_init(&file);

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_open(&file, kOwnerOnlyPath,
                                     CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_WRITE |
                                         CPLAT_FILE_OPEN_OWNER_ONLY,
                                     nullptr); // [手順] - OWNER_ONLY で cplat_file_open() を呼び出す。
    (void)cplat_file_close(&file, nullptr);
    int actual_protected = dacl_is_protected(kOwnerOnlyPathW, &ace_count); // [手順] - 作成したファイルの DACL を読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_open() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, actual_protected);  // [確認_正常系] - DACL が保護されていること。
    EXPECT_EQ(3U, ace_count);        // [確認_正常系] - ACE の数が 3 であること。
}

// cplat_file_copy_security() が、保護された DACL を継承の DACL のファイルへ引き継ぐことの確認
// [サブ手順参照 名前=fileSecurityWindowsTest.TearDown]
TEST_F(fileSecurityWindowsTest, copy_security_copies_protected_dacl)
{
    // Arrange
    cplat_file file;
    DWORD ace_count = 0U;
    DWORD dst_ace_count_before = 0U;
    (void)DeleteFileW(kOwnerOnlyPathW);
    (void)DeleteFileW(kCopyDstPathW);
    cplat_file_init(&file);
    // [状態] - OWNER_ONLY で引き継ぎ元のファイルを作る。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_open(&file, kOwnerOnlyPath,
                                        CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_WRITE |
                                            CPLAT_FILE_OPEN_OWNER_ONLY,
                                        nullptr));
    (void)cplat_file_close(&file, nullptr);
    // [状態] - 継承の DACL で引き継ぎ先のファイルを作る。
    // [状態確認] - cplat_file_open() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_file_open(&file, kCopyDstPath, CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_WRITE, nullptr));
    (void)cplat_file_close(&file, nullptr);
    // [状態確認] - 引き継ぎ先の DACL が保護されていないこと。
    ASSERT_EQ(0, dacl_is_protected(kCopyDstPathW, &dst_ace_count_before));

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_copy_security(kOwnerOnlyPath, kCopyDstPath,
                                              nullptr); // [手順] - cplat_file_copy_security() を呼び出す。
    int actual_protected = dacl_is_protected(kCopyDstPathW, &ace_count); // [手順] - 引き継ぎ先の DACL を読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - cplat_file_copy_security() の戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, actual_protected);  // [確認_正常系] - 引き継ぎ先の DACL が保護されていること。
    EXPECT_EQ(3U, ace_count);        // [確認_正常系] - 引き継ぎ先の ACE の数が 3 であること。
}

// 引き継ぎ元がない場合に CPLAT_ERR_NOT_FOUND を返すことの確認
// [サブ手順参照 名前=fileSecurityWindowsTest.TearDown]
TEST_F(fileSecurityWindowsTest, copy_security_reports_missing_source)
{
    // Arrange
    (void)DeleteFileW(kOwnerOnlyPathW); // [状態] - 引き継ぎ元を削除する。

    // Pre-Assert

    // Act
    int actual_ret = cplat_file_copy_security(kOwnerOnlyPath, kCopyDstPath,
                                              nullptr); // [手順] - cplat_file_copy_security() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_copy_security() の戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret);
}

#endif /* PLATFORM_WINDOWS */
