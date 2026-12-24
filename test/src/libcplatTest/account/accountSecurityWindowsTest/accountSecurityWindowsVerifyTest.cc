#include "accountSecurityWindowsTestSupport.h"

#if defined(PLATFORM_WINDOWS)

using testing::_;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

/** 確認に使うファイルのハンドル (偽の値)。GetSecurityInfo() の mock だけが受け取る。 */
HANDLE const kFile = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x3002U));

/** GetSecurityInfo() の mock の動作。指定の記述子と、要求された部分を設定して ERROR_SUCCESS を返す。 */
DWORD fill_security_info(PSECURITY_DESCRIPTOR descriptor, SECURITY_INFORMATION information, PSID *owner, PACL *dacl,
                         PSECURITY_DESCRIPTOR *descriptor_out)
{
    BOOL defaulted = FALSE;
    BOOL present = FALSE;

    if (owner != nullptr && (information & OWNER_SECURITY_INFORMATION) != 0U)
    {
        (void)GetSecurityDescriptorOwner(descriptor, owner, &defaulted);
    }

    *dacl = nullptr;
    (void)GetSecurityDescriptorDacl(descriptor, &present, dacl, &defaulted);
    *descriptor_out = descriptor;

    return ERROR_SUCCESS;
}

} // namespace

struct VerifyParam
{
    const char *name;
    const wchar_t *sddl;
    int check_owner;
    int expected;
};

void PrintTo(const VerifyParam &, std::ostream *);
void PrintTo(const VerifyParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", sddl: \"";
    for (const wchar_t *c = p.sddl; *c != L'\0'; ++c)
    {
        *os << static_cast<char>(*c);
    }
    *os << "\", check_owner: " << p.check_owner << ", expected: " << p.expected;
}

class accountSecurityWindowsVerifyTest : public TestWithParam<VerifyParam>
{
};

// 記述子の内容ごとに、所有者限定かを正しく判定し、記述子を解放することの確認
TEST_P(accountSecurityWindowsVerifyTest, verify_classifies_descriptor)
{
    // Arrange
    PSECURITY_DESCRIPTOR descriptor = make_descriptor(GetParam().sddl); // [状態] - SDDL から記述子を作る。
    ASSERT_NE(nullptr, descriptor);                                     // [状態確認] - 記述子を作れること。
    NiceMock<Mock_aclapi> mock_aclapi;                                  // [状態] - aclapi の mock を用意する。
    NiceMock<Mock_windows> mock_windows;                                // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                    // [状態] - cplat の mock を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - GetSecurityInfo() が、ファイルのハンドルと SE_FILE_OBJECT を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetSecurityInfo() から、用意した記述子を設定して ERROR_SUCCESS を返す。
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, kFile, SE_FILE_OBJECT, _, _, _, _, _, _))
        .WillOnce([descriptor](const char *, const int, const char *, HANDLE, SE_OBJECT_TYPE,
                               SECURITY_INFORMATION information, PSID *owner, PSID *, PACL *dacl, PACL *,
                               PSECURITY_DESCRIPTOR *descriptor_out)
                  { return fill_security_info(descriptor, information, owner, dacl, descriptor_out); });
    // [Pre-Assert確認_正常系 回数=PARAM] - LocalFree() が、記述子を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LocalFree() から、実物へ委譲する。
    EXPECT_CALL(mock_windows, LocalFree(_, _, _, descriptor)).WillOnce(Invoke(delegate_real_LocalFree));

    // Act
    // [手順] - cplat_internal_security_verify_owner_only() を呼び出す。
    const int actual_ret = cplat_internal_security_verify_owner_only(kFile, GetParam().check_owner, nullptr);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
}

INSTANTIATE_TEST_SUITE_P(
    , accountSecurityWindowsVerifyTest,
    Values(
        // 所有者限定
        VerifyParam{"three_principals", L"O:{U}D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FA;;;{U})", 1, CPLAT_OK},
        VerifyParam{"user_only", L"O:{U}D:P(A;;FA;;;{U})", 1, CPLAT_OK},
        VerifyParam{"no_ace", L"O:{U}D:P", 1, CPLAT_OK},
        VerifyParam{"deny_everyone", L"O:{U}D:P(D;;FR;;;WD)(A;;FA;;;{U})", 1, CPLAT_OK},
        VerifyParam{"other_owner_unchecked", L"O:BAD:P(A;;FA;;;{U})", 0, CPLAT_OK},
        // ほかの主体への許可
        VerifyParam{"allow_everyone", L"O:{U}D:P(A;;FA;;;{U})(A;;FR;;;WD)", 1, CPLAT_ERR_PERMISSION_DENIED},
        VerifyParam{"allow_users_first", L"O:{U}D:P(A;;FR;;;BU)(A;;FA;;;{U})", 1, CPLAT_ERR_PERMISSION_DENIED},
        VerifyParam{"allow_owner_rights", L"O:{U}D:P(A;;FA;;;OW)", 1, CPLAT_ERR_PERMISSION_DENIED},
        // 対象を確かめられない種類の許可
        VerifyParam{"conditional_allow", L"O:{U}D:P(XA;;FA;;;{U};(@User.Title==\"PM\"))", 1,
                    CPLAT_ERR_PERMISSION_DENIED},
        VerifyParam{"object_allow", L"O:{U}D:P(OA;;FR;00000000-0000-0000-0000-000000000001;;{U})", 1,
                    CPLAT_ERR_PERMISSION_DENIED},
        // 継承を止めていない
        VerifyParam{"not_protected", L"O:{U}D:(A;;FA;;;{U})", 1, CPLAT_ERR_PERMISSION_DENIED},
        VerifyParam{"inherited", L"O:{U}D:AI(A;ID;FA;;;{U})", 1, CPLAT_ERR_PERMISSION_DENIED},
        // 所有者
        VerifyParam{"other_owner", L"O:BAD:P(A;;FA;;;{U})", 1, CPLAT_ERR_PERMISSION_DENIED},
        VerifyParam{"no_owner", L"D:P(A;;FA;;;{U})", 1, CPLAT_ERR_PERMISSION_DENIED},
        // DACL なし
        VerifyParam{"null_dacl", L"O:{U}D:NO_ACCESS_CONTROL", 1, CPLAT_ERR_UNSUPPORTED}),
    [](const TestParamInfo<VerifyParam> &param_info) { return std::string(param_info.param.name); });

// 記述子を取得できない場合に、OS の失敗に対応する結果コードを返すことの確認
TEST(accountSecurityWindowsVerifyFailureTest, verify_reports_get_security_info_failure)
{
    // Arrange
    NiceMock<Mock_aclapi> mock_aclapi;                                        // [状態] - aclapi の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;                                          // [状態] - cplat の mock を用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetSecurityInfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetSecurityInfo() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    // [手順] - cplat_internal_security_verify_owner_only() を呼び出す。
    const int actual_ret = cplat_internal_security_verify_owner_only(kFile, 1, &detail);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

/** 確認の途中で失敗させる OS の関数。 */
enum class FailingVerifyApi
{
    GetSecurityDescriptorControl,
    OpenProcessToken,
    GetAce,
};

struct VerifyFailureParam
{
    const char *name;
    FailingVerifyApi api;
    int expected;
};

void PrintTo(const VerifyFailureParam &, std::ostream *);
void PrintTo(const VerifyFailureParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", api: " << static_cast<int>(p.api) << ", expected: " << p.expected;
}

class accountSecurityWindowsVerifyApiFailureTest : public TestWithParam<VerifyFailureParam>
{
};

// 確認の途中で OS の関数が失敗した場合に、所有者限定と判定せず、記述子を解放することの確認
TEST_P(accountSecurityWindowsVerifyApiFailureTest, verify_reports_failure_and_releases_descriptor)
{
    // Arrange
    // [状態] - 所有者限定の記述子を作る。
    PSECURITY_DESCRIPTOR descriptor = make_descriptor(L"O:{U}D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FA;;;{U})");
    ASSERT_NE(nullptr, descriptor);      // [状態確認] - 記述子を作れること。
    NiceMock<Mock_aclapi> mock_aclapi;   // [状態] - aclapi の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    // [状態] - GetLastError() から ERROR_INVALID_PARAMETER を返すように既定動作を設定する。
    ON_CALL(mock_windows, GetLastError(_, _, _)).WillByDefault(Return(static_cast<DWORD>(ERROR_INVALID_PARAMETER)));
    if (GetParam().api == FailingVerifyApi::GetSecurityDescriptorControl)
    {
        // [状態] - GetSecurityDescriptorControl() から FALSE を返すように既定動作を設定する。
        ON_CALL(mock_windows, GetSecurityDescriptorControl(_, _, _, _, _, _)).WillByDefault(Return(FALSE));
    }
    else if (GetParam().api == FailingVerifyApi::OpenProcessToken)
    {
        // [状態] - OpenProcessToken() から FALSE を返すように既定動作を設定する。
        ON_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _)).WillByDefault(Return(FALSE));
    }
    else
    {
        // [状態] - GetAce() から FALSE を返すように既定動作を設定する。
        ON_CALL(mock_windows, GetAce(_, _, _, _, _, _)).WillByDefault(Return(FALSE));
    }

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - GetSecurityInfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetSecurityInfo() から、用意した記述子を設定して ERROR_SUCCESS を返す。
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, _, _, _, _, _, _, _, _))
        .WillOnce([descriptor](const char *, const int, const char *, HANDLE, SE_OBJECT_TYPE,
                               SECURITY_INFORMATION information, PSID *owner, PSID *, PACL *dacl, PACL *,
                               PSECURITY_DESCRIPTOR *descriptor_out)
                  { return fill_security_info(descriptor, information, owner, dacl, descriptor_out); });
    // [Pre-Assert確認_異常系 回数=PARAM] - LocalFree() が、記述子を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LocalFree() から、実物へ委譲する。
    EXPECT_CALL(mock_windows, LocalFree(_, _, _, descriptor)).WillOnce(Invoke(delegate_real_LocalFree));

    // Act
    // [手順] - cplat_internal_security_verify_owner_only() を呼び出す。
    const int actual_ret = cplat_internal_security_verify_owner_only(kFile, 1, nullptr);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
}

INSTANTIATE_TEST_SUITE_P(
    , accountSecurityWindowsVerifyApiFailureTest,
    Values(VerifyFailureParam{"GetSecurityDescriptorControl", FailingVerifyApi::GetSecurityDescriptorControl,
                              CPLAT_ERR_PERMISSION_DENIED},
           VerifyFailureParam{"OpenProcessToken", FailingVerifyApi::OpenProcessToken, CPLAT_ERR_INVALID_ARGUMENT},
           VerifyFailureParam{"GetAce", FailingVerifyApi::GetAce, CPLAT_ERR_INVALID_ARGUMENT}),
    [](const TestParamInfo<VerifyFailureParam> &param_info) { return std::string(param_info.param.name); });

/** Everyone への許可を子へ継承するディレクトリの下で、作成したファイルを確かめる。 */
class accountSecurityWindowsRealFileTest : public ::testing::Test
{
  protected:
    // [サブ手順 名前=accountSecurityWindowsRealFileTest.SetUp]
    void SetUp() override
    {
        SECURITY_ATTRIBUTES attributes = {};
        // [状態] - Everyone への許可を子へ継承するディレクトリを作る。
        PSECURITY_DESCRIPTOR descriptor = make_descriptor(L"D:P(A;OICI;FA;;;WD)");
        attributes.nLength = (DWORD)sizeof(attributes);
        attributes.lpSecurityDescriptor = descriptor;
        directory_ = L"accountSecurityWindowsTest-" + std::to_wstring(cplat_process_get_pid());
        file_path_ = directory_ + L"\\file.dat";
        const BOOL created = CreateDirectoryW(directory_.c_str(), &attributes);
        (void)LocalFree(descriptor);
        ASSERT_NE(FALSE, created); // [状態確認] - ディレクトリを作れること。
    }
    // [サブ手順終了]

    // [サブ手順 名前=accountSecurityWindowsRealFileTest.TearDown]
    void TearDown() override
    {
        if (file_ != INVALID_HANDLE_VALUE)
        {
            (void)CloseHandle(file_); // [手順] - ファイルを閉じる。
        }

        (void)DeleteFileW(file_path_.c_str());      // [手順] - ファイルを削除する。
        (void)RemoveDirectoryW(directory_.c_str()); // [手順] - ディレクトリを削除する。
    }
    // [サブ手順終了]

    std::wstring directory_;
    std::wstring file_path_;
    HANDLE file_ = INVALID_HANDLE_VALUE;
};

// 組み立てた属性で作成したファイルが、親の許可を継承せず、所有者を含めて所有者限定と判定されることの確認
// [サブ手順参照 名前=accountSecurityWindowsRealFileTest.SetUp]
TEST_F(accountSecurityWindowsRealFileTest, file_created_with_built_security_is_owner_only)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
    cplat_internal_security security;
    // [状態] - 所有者を設定する指定で、所有者限定の属性を組み立てる。
    // [状態確認] - cplat_internal_security_init_owner_only_file() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_internal_security_init_owner_only_file(&security, 1, nullptr));

    // Act
    file_ = CreateFileW(file_path_.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, &security.attributes,
                        CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr); // [手順] - 組み立てた属性でファイルを作る。
    // [手順] - 所有者も確かめる指定で cplat_internal_security_verify_owner_only() を呼び出す。
    const int actual_ret = cplat_internal_security_verify_owner_only(file_, 1, nullptr);

    // Assert
    EXPECT_NE(INVALID_HANDLE_VALUE, file_); // [確認_正常系] - ファイルを作れること。
    EXPECT_EQ(CPLAT_OK, actual_ret);        // [確認_正常系] - 所有者限定と判定されること。
}
// [サブ手順参照 名前=accountSecurityWindowsRealFileTest.TearDown]

// 属性を指定せずに作成したファイルが、親の許可を継承し、所有者限定と判定されないことの確認
// [サブ手順参照 名前=accountSecurityWindowsRealFileTest.SetUp]
TEST_F(accountSecurityWindowsRealFileTest, file_created_without_security_is_not_owner_only)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。

    // Act
    file_ = CreateFileW(file_path_.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_NEW,
                        FILE_ATTRIBUTE_NORMAL, nullptr); // [手順] - 属性を指定せずにファイルを作る。
    // [手順] - 所有者を確かめない指定で cplat_internal_security_verify_owner_only() を呼び出す。
    const int actual_ret = cplat_internal_security_verify_owner_only(file_, 0, nullptr);

    // Assert
    EXPECT_NE(INVALID_HANDLE_VALUE, file_); // [確認_異常系] - ファイルを作れること。
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
}
// [サブ手順参照 名前=accountSecurityWindowsRealFileTest.TearDown]

#endif /* PLATFORM_WINDOWS */
