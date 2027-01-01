#include "accountSecurityWindowsTestSupport.h"

#if defined(PLATFORM_WINDOWS)

using testing::_;
using testing::NiceMock;
using testing::Return;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

int init_file_without_owner(cplat_internal_security *security, cplat_error *detail_out)
{
    return cplat_internal_security_init_owner_only_file(security, 0, detail_out);
}

int init_file_with_owner(cplat_internal_security *security, cplat_error *detail_out)
{
    return cplat_internal_security_init_owner_only_file(security, 1, detail_out);
}

int init_pipe_without_allowed_client(cplat_internal_security *security, cplat_error *detail_out)
{
    return cplat_internal_security_init_owner_only_pipe(security, nullptr, detail_out);
}

} // namespace

struct SecurityInitParam
{
    const char *name;
    int (*init)(cplat_internal_security *security, cplat_error *detail_out);
    DWORD user_mask;
    DWORD admins_mask;
    int has_owner;
};

void PrintTo(const SecurityInitParam &, std::ostream *);
void PrintTo(const SecurityInitParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", init: " << (p.init == nullptr ? "NULL" : "not NULL")
        << ", user_mask: " << p.user_mask << ", admins_mask: " << p.admins_mask << ", has_owner: " << p.has_owner;
}

class accountSecurityWindowsInitTest : public TestWithParam<SecurityInitParam>
{
};

// 許可する主体と権利が定めたとおりで、ほかの許可がなく、親から継承せず、ハンドルを継承しないことの確認
TEST_P(accountSecurityWindowsInitTest, init_allows_only_defined_principals)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;               // [状態] - cplat の mock を用意する。
    const std::wstring user = current_user_text(); // [状態] - 実行ユーザーの SID の文字列を取得する。
    ASSERT_NE(std::wstring(L"?"), user);           // [状態確認] - 実行ユーザーの SID を取得できること。
    const std::vector<std::wstring> expected_aces = {
        allow(GetParam().user_mask, L"S-1-5-18"), allow(GetParam().admins_mask, L"S-1-5-32-544"),
        allow(GetParam().user_mask, user)}; // [状態] - LocalSystem、Administrators、実行ユーザーの許可を期待値とする。
    cplat_internal_security security;
    std::memset(&security, kFillByte, sizeof(security)); // [状態] - 組み立て先を埋めて用意する。

    // Act
    const int actual_ret = GetParam().init(&security, nullptr); // [手順] - 組み立ての関数を呼び出す。
    SECURITY_DESCRIPTOR_CONTROL control = 0U;
    DWORD revision = 0U;
    BOOL present = FALSE;
    BOOL defaulted = TRUE;
    PACL dacl = nullptr;
    PSID owner = nullptr;
    PSECURITY_DESCRIPTOR descriptor = security.attributes.lpSecurityDescriptor;
    const BOOL descriptor_valid = IsValidSecurityDescriptor(descriptor);
    (void)GetSecurityDescriptorControl(descriptor, &control, &revision);      // [手順] - 記述子の制御ビットを読む。
    (void)GetSecurityDescriptorDacl(descriptor, &present, &dacl, &defaulted); // [手順] - 記述子の DACL を読む。
    (void)GetSecurityDescriptorOwner(descriptor, &owner, &defaulted);         // [手順] - 記述子の所有者を読む。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);    // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    EXPECT_NE(FALSE, descriptor_valid); // [確認_正常系 回数=PARAM] - 記述子が正しい形であること。

    // [確認_正常系 回数=PARAM] - DACL の許可が、3 つの主体と定めた権利に完全に一致すること。
    EXPECT_EQ(expected_aces, aces_of(dacl));

    // [確認_正常系 回数=PARAM] - DACL が、親からの継承を止める指定であること。
    EXPECT_NE(0, control & SE_DACL_PROTECTED);

    // [確認_正常系 回数=PARAM] - 所有者が、設定する指定の場合だけ実行ユーザーであること。
    EXPECT_EQ((GetParam().has_owner != 0) ? user : std::wstring(L"?"), sid_text(owner));
    EXPECT_EQ(FALSE, security.attributes.bInheritHandle); // [確認_正常系 回数=PARAM] - ハンドルを継承しないこと。

    // [確認_正常系 回数=PARAM] - 属性の長さが、構造体の大きさであること。
    EXPECT_EQ(static_cast<DWORD>(sizeof(SECURITY_ATTRIBUTES)), security.attributes.nLength);
}

INSTANTIATE_TEST_SUITE_P(
    , accountSecurityWindowsInitTest,
    Values(SecurityInitParam{"file_without_owner", init_file_without_owner, FILE_ALL_ACCESS, FILE_ALL_ACCESS, 0},
           SecurityInitParam{"file_with_owner", init_file_with_owner, FILE_ALL_ACCESS, FILE_ALL_ACCESS, 1},
           SecurityInitParam{"owner_only_pipe", init_pipe_without_allowed_client, GENERIC_ALL, GENERIC_ALL, 1},
           SecurityInitParam{"elevated_output_pipe", cplat_internal_security_init_elevated_output_pipe, GENERIC_ALL,
                             FILE_GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0}),
    [](const TestParamInfo<SecurityInitParam> &param_info) { return std::string(param_info.param.name); });

/** 失敗させる OS の関数。 */
enum class FailingApi
{
    OpenProcessToken,
    CreateWellKnownSid,
    InitializeAcl,
    AddAccessAllowedAce,
    SetSecurityDescriptorDacl,
    SetSecurityDescriptorControl,
    SetSecurityDescriptorOwner,
};

struct SecurityInitFailureParam
{
    const char *name;
    FailingApi api;
    int nth;
};

void PrintTo(const SecurityInitFailureParam &, std::ostream *);
void PrintTo(const SecurityInitFailureParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", api: " << static_cast<int>(p.api) << ", nth: " << p.nth;
}

class accountSecurityWindowsInitFailureTest : public TestWithParam<SecurityInitFailureParam>
{
};

// 組み立ての途中で OS の関数が失敗した場合に、失敗を返し、使える属性を残さないことの確認
TEST_P(accountSecurityWindowsInitFailureTest, init_reports_failure_without_usable_attributes)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    int calls = 0;                       // [状態] - 失敗させる関数の呼び出し回数を 0 にする。
    const auto fails = [&calls](FailingApi api) -> bool
    {
        if (api != GetParam().api)
        {
            return false;
        }

        calls++;

        return calls == GetParam().nth;
    };

    // [状態] - OpenProcessToken() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, OpenProcessToken(_, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, HANDLE process, DWORD access, PHANDLE token)
            {
                return fails(FailingApi::OpenProcessToken)
                           ? FALSE
                           : delegate_real_OpenProcessToken(file, line, func, process, access, token);
            });

    // [状態] - CreateWellKnownSid() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, CreateWellKnownSid(_, _, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, WELL_KNOWN_SID_TYPE type, PSID domain,
                     PSID sid, LPDWORD size)
            {
                return fails(FailingApi::CreateWellKnownSid)
                           ? FALSE
                           : delegate_real_CreateWellKnownSid(file, line, func, type, domain, sid, size);
            });

    // [状態] - InitializeAcl() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, InitializeAcl(_, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, PACL acl, DWORD size, DWORD revision)
            {
                return fails(FailingApi::InitializeAcl)
                           ? FALSE
                           : delegate_real_InitializeAcl(file, line, func, acl, size, revision);
            });

    // [状態] - AddAccessAllowedAce() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, AddAccessAllowedAce(_, _, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, PACL acl, DWORD revision, DWORD mask, PSID sid)
            {
                return fails(FailingApi::AddAccessAllowedAce)
                           ? FALSE
                           : delegate_real_AddAccessAllowedAce(file, line, func, acl, revision, mask, sid);
            });

    // [状態] - SetSecurityDescriptorDacl() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, SetSecurityDescriptorDacl(_, _, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, PSECURITY_DESCRIPTOR descriptor, BOOL present,
                     PACL dacl, BOOL defaulted)
            {
                return fails(FailingApi::SetSecurityDescriptorDacl)
                           ? FALSE
                           : delegate_real_SetSecurityDescriptorDacl(file, line, func, descriptor, present, dacl,
                                                                     defaulted);
            });

    // [状態] - SetSecurityDescriptorControl() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, SetSecurityDescriptorControl(_, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, PSECURITY_DESCRIPTOR descriptor,
                     SECURITY_DESCRIPTOR_CONTROL interest, SECURITY_DESCRIPTOR_CONTROL value)
            {
                return fails(FailingApi::SetSecurityDescriptorControl)
                           ? FALSE
                           : delegate_real_SetSecurityDescriptorControl(file, line, func, descriptor, interest, value);
            });

    // [状態] - SetSecurityDescriptorOwner() を、対象の場合は指定の回だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, SetSecurityDescriptorOwner(_, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *file, const int line, const char *func, PSECURITY_DESCRIPTOR descriptor, PSID owner,
                     BOOL defaulted)
            {
                return fails(FailingApi::SetSecurityDescriptorOwner)
                           ? FALSE
                           : delegate_real_SetSecurityDescriptorOwner(file, line, func, descriptor, owner, defaulted);
            });
    cplat_internal_security security;
    std::memset(&security, kFillByte, sizeof(security));                      // [状態] - 組み立て先を埋めて用意する。
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL}; // [状態] - 詳細へ値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    // [手順] - 所有者を設定する指定で cplat_internal_security_init_owner_only_file() を呼び出す。
    const int actual_ret = cplat_internal_security_init_owner_only_file(&security, 1, &detail);

    // Assert
    EXPECT_EQ(GetParam().nth, calls); // [確認_異常系 回数=PARAM] - 失敗させた後に、同じ関数を呼び出さないこと。

    // [確認_異常系 回数=PARAM] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);

    // [確認_異常系 回数=PARAM] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);

    // [確認_異常系 回数=PARAM] - 属性の長さが 0 のままで、作成に使える形になっていないこと。
    EXPECT_EQ(0U, security.attributes.nLength);
}

INSTANTIATE_TEST_SUITE_P(
    , accountSecurityWindowsInitFailureTest,
    Values(SecurityInitFailureParam{"OpenProcessToken", FailingApi::OpenProcessToken, 1},
           SecurityInitFailureParam{"CreateWellKnownSid_system", FailingApi::CreateWellKnownSid, 1},
           SecurityInitFailureParam{"CreateWellKnownSid_admins", FailingApi::CreateWellKnownSid, 2},
           SecurityInitFailureParam{"InitializeAcl", FailingApi::InitializeAcl, 1},
           SecurityInitFailureParam{"AddAccessAllowedAce_system", FailingApi::AddAccessAllowedAce, 1},
           SecurityInitFailureParam{"AddAccessAllowedAce_admins", FailingApi::AddAccessAllowedAce, 2},
           SecurityInitFailureParam{"AddAccessAllowedAce_user", FailingApi::AddAccessAllowedAce, 3},
           SecurityInitFailureParam{"SetSecurityDescriptorDacl", FailingApi::SetSecurityDescriptorDacl, 1},
           SecurityInitFailureParam{"SetSecurityDescriptorControl", FailingApi::SetSecurityDescriptorControl, 1},
           SecurityInitFailureParam{"SetSecurityDescriptorOwner", FailingApi::SetSecurityDescriptorOwner, 1}),
    [](const TestParamInfo<SecurityInitFailureParam> &param_info) { return std::string(param_info.param.name); });

// 追加で許可するアカウントに読み書きの権利だけを与え、インスタンスを追加で作る権利を与えないことの確認
TEST(accountSecurityWindowsAllowedClientTest, owner_only_pipe_allows_client_to_read_and_write_only)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;                               // [状態] - cplat の mock を用意する。
    const std::wstring user = current_user_text();                 // [状態] - 実行ユーザーの SID の文字列を取得する。
    const DWORD client_mask = FILE_GENERIC_READ | FILE_WRITE_DATA; // [状態] - 読み書きに要る権利を期待値とする。
    const std::vector<std::wstring> expected_aces = {allow(GENERIC_ALL, L"S-1-5-18"),
                                                     allow(GENERIC_ALL, L"S-1-5-32-544"), allow(GENERIC_ALL, user),
                                                     allow(client_mask, L"S-1-5-11")};
    cplat_account_id allowed_client = {};

    // [状態] - Authenticated Users を、追加で許可するアカウントとして用意する。
    // [状態確認] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&allowed_client, "S-1-5-11", CPLAT_ACCOUNT_KIND_GROUP));
    cplat_internal_security security;
    std::memset(&security, kFillByte, sizeof(security)); // [状態] - 組み立て先を埋めて用意する。

    // Act
    // [手順] - 追加で許可するアカウントを指定して cplat_internal_security_init_owner_only_pipe() を呼び出す。
    const int actual_ret = cplat_internal_security_init_owner_only_pipe(&security, &allowed_client, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。

    // [確認_正常系] - DACL の許可が、3 つの主体と、追加で許可したアカウントの読み書きの権利に完全に一致すること。
    EXPECT_EQ(expected_aces, aces_of(&security.dacl.acl));

    // [確認_正常系] - 追加で許可したアカウントの権利に、インスタンスを追加で作る権利を含まないこと。
    EXPECT_EQ(0U, client_mask & FILE_CREATE_PIPE_INSTANCE);
}

// 最も長い SID を追加で許可する場合も、DACL の領域に収まることの確認
TEST(accountSecurityWindowsAllowedClientTest, owner_only_pipe_accepts_longest_sid)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat; // [状態] - cplat の mock を用意する。
    cplat_account_id allowed_client = {};

    // [状態] - 副権限が 15 個の SID を、追加で許可するアカウントとして用意する。
    // [状態確認] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&allowed_client, "S-1-5-1-2-3-4-5-6-7-8-9-10-11-12-13-14-15",
                                                     CPLAT_ACCOUNT_KIND_GROUP));
    cplat_internal_security security;
    std::memset(&security, kFillByte, sizeof(security)); // [状態] - 組み立て先を埋めて用意する。

    // Act
    // [手順] - 追加で許可するアカウントを指定して cplat_internal_security_init_owner_only_pipe() を呼び出す。
    const int actual_ret = cplat_internal_security_init_owner_only_pipe(&security, &allowed_client, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。

    // [確認_正常系] - DACL の許可が 4 つであること。
    EXPECT_EQ(static_cast<size_t>(4U), aces_of(&security.dacl.acl).size());
}

// 追加の許可を設定できない場合に、失敗を返し、使える属性を残さないことの確認
TEST(accountSecurityWindowsAllowedClientTest, owner_only_pipe_reports_failure_of_adding_client)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;     // [状態] - cplat の mock を用意する。
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。
    int calls = 0;                       // [状態] - AddAccessAllowedAce() の呼び出し回数を 0 にする。

    // [状態] - AddAccessAllowedAce() を、4 回目だけ FALSE を返し、ほかは実物へ委譲するように設定する。
    ON_CALL(mock_windows, AddAccessAllowedAce(_, _, _, _, _, _, _))
        .WillByDefault(
            [&calls](const char *file, const int line, const char *func, PACL acl, DWORD revision, DWORD mask, PSID sid)
            {
                calls++;

                return (calls == 4) ? FALSE
                                    : delegate_real_AddAccessAllowedAce(file, line, func, acl, revision, mask, sid);
            });
    cplat_account_id allowed_client = {};

    // [状態] - Authenticated Users を、追加で許可するアカウントとして用意する。
    // [状態確認] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&allowed_client, "S-1-5-11", CPLAT_ACCOUNT_KIND_GROUP));
    cplat_internal_security security;
    std::memset(&security, kFillByte, sizeof(security)); // [状態] - 組み立て先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    // [手順] - 追加で許可するアカウントを指定して cplat_internal_security_init_owner_only_pipe() を呼び出す。
    const int actual_ret = cplat_internal_security_init_owner_only_pipe(&security, &allowed_client, nullptr);

    // Assert
    EXPECT_EQ(4, calls); // [確認_異常系] - AddAccessAllowedAce() が 4 回呼び出されること。

    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);

    // [確認_異常系] - 属性の長さが 0 で、作成に使える形になっていないこと。
    EXPECT_EQ(0U, security.attributes.nLength);
}

// 昇格した子プロセス向けのパイプで、Administrators にパイプの内容を読む権利がないことを、作成したパイプの DACL で確認する
TEST(accountSecurityWindowsPipeTest, elevated_output_pipe_does_not_let_administrators_read)
{
    // Arrange
    NiceMock<Mock_cplat> mock_cplat;               // [状態] - cplat の mock を用意する。
    const std::wstring user = current_user_text(); // [状態] - 実行ユーザーの SID の文字列を取得する。
    const std::wstring name = L"\\\\.\\pipe\\accountSecurityWindowsTest-" + std::to_wstring(cplat_process_get_pid());

    // [状態] - パイプでは GENERIC_ALL が FILE_ALL_ACCESS に置き換わるため、置き換えた後の権利を期待値とする。
    const std::vector<std::wstring> expected_aces = {allow(FILE_ALL_ACCESS, L"S-1-5-18"),
                                                     allow(FILE_GENERIC_WRITE | FILE_READ_ATTRIBUTES, L"S-1-5-32-544"),
                                                     allow(FILE_ALL_ACCESS, user)};
    cplat_internal_security security;
    PSECURITY_DESCRIPTOR descriptor = nullptr;
    PACL dacl = nullptr;

    // Act
    // [手順] - cplat_internal_security_init_elevated_output_pipe() を呼び出す。
    const int actual_ret = cplat_internal_security_init_elevated_output_pipe(&security, nullptr);

    // [手順] - 組み立てた属性で名前付きパイプを作る。
    const HANDLE pipe =
        CreateNamedPipeW(name.c_str(), PIPE_ACCESS_INBOUND | FILE_FLAG_FIRST_PIPE_INSTANCE,
                         PIPE_TYPE_BYTE | PIPE_REJECT_REMOTE_CLIENTS, 1U, 0U, 4096U, 0U, &security.attributes);
    const DWORD info_ret = GetSecurityInfo(pipe, SE_KERNEL_OBJECT, DACL_SECURITY_INFORMATION, nullptr, nullptr, &dacl,
                                           nullptr, &descriptor); // [手順] - 作成したパイプの DACL を読む。
    const std::vector<std::wstring> actual_aces = aces_of(dacl);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);       // [確認_正常系] - 組み立ての戻り値が CPLAT_OK であること。
    EXPECT_NE(INVALID_HANDLE_VALUE, pipe); // [確認_正常系] - パイプを作れること。

    // [確認_正常系] - GetSecurityInfo() の戻り値が ERROR_SUCCESS であること。
    EXPECT_EQ(static_cast<DWORD>(ERROR_SUCCESS), info_ret);

    // [確認_正常系] - パイプの許可が期待値と完全に一致すること。(Administrators の権利に FILE_READ_DATA を含まないことの確認)
    EXPECT_EQ(expected_aces, actual_aces);

    // Cleanup
    (void)LocalFree(descriptor);
    (void)CloseHandle(pipe);
}

#endif /* PLATFORM_WINDOWS */
