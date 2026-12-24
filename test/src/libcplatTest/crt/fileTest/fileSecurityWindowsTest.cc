#include <cplat/base/platform.h>
#if defined(PLATFORM_WINDOWS)
    // testfw.h が using namespace std; を行う前に Windows SDK を取り込み、byte のあいまいさを避ける。
    #include <cplat/base/windows_sdk.h>
    #include <sddl.h>
#endif /* PLATFORM_WINDOWS */

#include <testfw.h>
#include <mock_cplat.h>

#include <cplat/base/result.h>
#include <cplat/crt/file.h>

#if defined(PLATFORM_WINDOWS)
    #include <mock_windows.h>

    #include <cstring>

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

// 継承しない DACL で、SYSTEM、Administrators、所有者だけを許可するファイルを作る。作れた場合は true を返す。
bool create_protected_file(const wchar_t *path)
{
    SECURITY_ATTRIBUTES attributes = {};
    PSECURITY_DESCRIPTOR sd = NULL;

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FA;;;OW)",
                                                              SDDL_REVISION_1, &sd, NULL))
    {
        return false;
    }

    attributes.nLength = (DWORD)sizeof(attributes);
    attributes.lpSecurityDescriptor = sd;
    const HANDLE handle = CreateFileW(path, GENERIC_WRITE, 0, &attributes, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    (void)LocalFree(sd);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    return CloseHandle(handle) != FALSE;
}

// 所有者限定で新しく作成する指定。
constexpr int kOwnerOnlyFlags =
    CPLAT_FILE_OPEN_CREATE | CPLAT_FILE_OPEN_CREATE_NEW | CPLAT_FILE_OPEN_WRITE | CPLAT_FILE_OPEN_OWNER_ONLY;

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

// OWNER_ONLY の場合に、所有者限定のセキュリティ属性で作成し、開いたハンドルで確かめることの確認
// (属性が許可する主体と確認の条件は account/accountSecurityWindowsTest、作成したファイルの DACL は
//  integration/account/ownerOnlyIntegrationTest で確認する)
// [サブ手順参照 名前=fileSecurityWindowsTest.TearDown]
TEST_F(fileSecurityWindowsTest, owner_only_creates_with_built_security_and_verifies_handle)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    cplat_file file;
    LPSECURITY_ATTRIBUTES built_attributes = nullptr;
    LPSECURITY_ATTRIBUTES passed_attributes = nullptr;
    DWORD passed_access = 0U;
    HANDLE created_handle = INVALID_HANDLE_VALUE;
    HANDLE verified_handle = INVALID_HANDLE_VALUE;
    (void)DeleteFileW(kOwnerOnlyPathW); // [状態] - 前回の実行のファイルを削除する。
    cplat_file_init(&file);

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_internal_security_init_owner_only_file() が、所有者を設定しない指定 (0) で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_file() から、属性の位置を記録し、OS の既定の保護を指す属性を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, 0, _))
        .WillOnce(
            [&built_attributes](cplat_internal_security *security, int, cplat_error *) -> int
            {
                std::memset(security, 0, sizeof(*security));
                security->attributes.nLength = (DWORD)sizeof(security->attributes);
                built_attributes = &security->attributes;
                return CPLAT_OK;
            });
    // [Pre-Assert確認_正常系] - CreateFileW() が、CREATE_NEW を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CreateFileW() から、受け取った属性の位置とアクセスの要求を記録し、実物へ委譲する。
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, CREATE_NEW, _, _))
        .WillOnce(
            [&](const char *src, const int line, const char *func, LPCWSTR name, DWORD access, DWORD share,
                LPSECURITY_ATTRIBUTES attributes, DWORD disposition, DWORD flags, HANDLE template_file) -> HANDLE
            {
                passed_attributes = attributes;
                passed_access = access;
                created_handle = delegate_real_CreateFileW(src, line, func, name, access, share, attributes,
                                                           disposition, flags, template_file);
                return created_handle;
            });
    // [Pre-Assert確認_正常系] - cplat_internal_security_verify_owner_only() が、所有者を確かめない指定 (0) で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_verify_owner_only() から、受け取ったハンドルを記録して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_verify_owner_only(_, 0, _))
        .WillOnce(DoAll(SaveArg<0>(&verified_handle), Return(CPLAT_OK)));

    // Act
    int actual_ret =
        cplat_file_open(&file, kOwnerOnlyPath, kOwnerOnlyFlags,
                        nullptr); // [手順] - 所有者限定で新しく作成する指定で cplat_file_open() を呼び出す。
    (void)cplat_file_close(&file, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);      // [確認_正常系] - cplat_file_open() の戻り値が CPLAT_OK であること。
    EXPECT_NE(nullptr, built_attributes); // [確認_正常系] - 属性が組み立てられたこと。
    EXPECT_EQ(built_attributes, passed_attributes); // [確認_正常系] - 作成に、組み立てた属性が渡されること。
    // [確認_正常系] - DACL を読み直せるよう、READ_CONTROL を要求すること。
    EXPECT_NE(0U, passed_access & READ_CONTROL);
    EXPECT_NE(INVALID_HANDLE_VALUE, created_handle); // [確認_正常系] - ファイルが作成されること。
    EXPECT_EQ(created_handle, verified_handle);      // [確認_正常系] - 作成したハンドルで確かめること。
}

// OWNER_ONLY のセキュリティ属性を組み立てられない場合に、保護のないファイルを作成せずに失敗を返すことの確認
// [サブ手順参照 名前=fileSecurityWindowsTest.TearDown]
TEST_F(fileSecurityWindowsTest, owner_only_does_not_create_file_when_security_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    NiceMock<Mock_windows> mock_windows;
    cplat_file file;
    (void)DeleteFileW(kOwnerOnlyPathW); // [状態] - 前回の実行のファイルを削除する。
    cplat_file_init(&file);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_security_init_owner_only_file() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_file() から CPLAT_ERR_PERMISSION_DENIED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, _, _))
        .WillOnce(Return(CPLAT_ERR_PERMISSION_DENIED));
    EXPECT_CALL(mock_windows, CreateFileW(_, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - CreateFileW() が呼び出されないこと。

    // Act
    int actual_ret = cplat_file_open(&file, kOwnerOnlyPath, kOwnerOnlyFlags,
                                     nullptr); // [手順] - 属性を組み立てられない状態で cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(INVALID_HANDLE_VALUE, file.handle); // [確認_異常系] - ファイルが開かれていないこと。
}

// OWNER_ONLY で作成したファイルを確かめられない場合に、ファイルを閉じて削除し、失敗を返すことの確認
// [サブ手順参照 名前=fileSecurityWindowsTest.TearDown]
TEST_F(fileSecurityWindowsTest, owner_only_deletes_created_file_when_verification_fails)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;
    cplat_file file;
    (void)DeleteFileW(kOwnerOnlyPathW); // [状態] - 前回の実行のファイルを削除する。
    cplat_file_init(&file);

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_internal_security_init_owner_only_file() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_init_owner_only_file() から、OS の既定の保護を指す属性を設定して CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_init_owner_only_file(_, _, _))
        .WillOnce(
            [](cplat_internal_security *security, int, cplat_error *) -> int
            {
                std::memset(security, 0, sizeof(*security));
                security->attributes.nLength = (DWORD)sizeof(security->attributes);
                return CPLAT_OK;
            });
    // [Pre-Assert確認_異常系] - cplat_internal_security_verify_owner_only() が 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_security_verify_owner_only() から CPLAT_ERR_UNSUPPORTED を返す。
    EXPECT_CALL(mock_cplat, cplat_internal_security_verify_owner_only(_, _, _)).WillOnce(Return(CPLAT_ERR_UNSUPPORTED));

    // Act
    int actual_ret =
        cplat_file_open(&file, kOwnerOnlyPath, kOwnerOnlyFlags,
                        nullptr); // [手順] - 作成したファイルを確かめられない状態で cplat_file_open() を呼び出す。

    // Assert
    // [確認_異常系] - cplat_file_open() の戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret);
    EXPECT_EQ(INVALID_HANDLE_VALUE, file.handle); // [確認_異常系] - ファイルが閉じられていること。
    // [確認_異常系] - 作成したファイルが残らないこと。
    EXPECT_EQ(INVALID_FILE_ATTRIBUTES, GetFileAttributesW(kOwnerOnlyPathW));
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
    // [状態] - 継承しない DACL で引き継ぎ元のファイルを作る。
    ASSERT_TRUE(create_protected_file(kOwnerOnlyPathW)); // [状態確認] - 引き継ぎ元のファイルを作れること。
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
