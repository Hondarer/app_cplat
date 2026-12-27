#include "namedPipeWindowsTestSupport.h"

#if defined(PLATFORM_WINDOWS)

using testing::_;
using testing::DoAll;
using testing::InSequence;
using testing::Invoke;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::TestParamInfo;
using testing::TestWithParam;
using testing::Values;

namespace
{

/** 名前付きパイプの相手の識別が使う mock。 */
struct PeerMocks
{
    NiceMock<Mock_cplat> cplat;
    NiceMock<Mock_windows> windows;
    DWORD last_error = ERROR_NO_TOKEN; // GetLastError() が返すエラー コード

    /** パイプの端の種類 (PIPE_SERVER_END または PIPE_CLIENT_END) を指定する。 */
    explicit PeerMocks(DWORD pipe_end)
    {
        ON_CALL(windows, GetNamedPipeInfo(_, _, _, _, _, _, _, _))
            .WillByDefault(DoAll(SetArgPointee<4>(pipe_end), Return(TRUE)));
        ON_CALL(windows, OpenThreadToken(_, _, _, _, _, _, _)).WillByDefault(Return(FALSE));
        ON_CALL(windows, GetLastError(_, _, _))
            .WillByDefault([this](const char *, const int, const char *) { return last_error; });
        ON_CALL(windows, ImpersonateNamedPipeClient(_, _, _, _)).WillByDefault(Return(TRUE));
        ON_CALL(windows, RevertToSelf(_, _, _)).WillByDefault(Return(TRUE));
        ON_CALL(windows, SetThreadToken(_, _, _, _, _)).WillByDefault(Return(TRUE));
        ON_CALL(windows, CloseHandle(_, _, _, _)).WillByDefault(Return(TRUE));
        ON_CALL(windows, OpenThreadToken(_, _, _, _, TOKEN_QUERY, TRUE, _))
            .WillByDefault(DoAll(SetArgPointee<6>(kPeerToken), Return(TRUE)));
        ON_CALL(cplat, cplat_internal_account_id_from_token(_, _, _, _))
            .WillByDefault(
                [](HANDLE, cplat_account_kind kind, cplat_account_id *id_out, cplat_error *)
                {
                    *id_out = make_peer_id(kind);
                    return CPLAT_OK;
                });
    }
};

} // namespace

struct PeerKindParam
{
    const char *name;
    cplat_account_kind kind;
};

void PrintTo(const PeerKindParam &, std::ostream *);
void PrintTo(const PeerKindParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", kind: " << static_cast<int>(p.kind);
}

class namedPipePeerWindowsTest : public TestWithParam<PeerKindParam>
{
};

// サーバー側では、相手を偽装してトークンだけを開き、偽装を解除した後に識別子を読むことの確認
TEST_P(namedPipePeerWindowsTest, server_side_reads_token_after_reverting)
{
    // Arrange
    PeerMocks mocks(PIPE_SERVER_END); // [状態] - サーバー側のパイプを返す mock を用意する。
    const cplat_account_id expected = make_peer_id(GetParam().kind); // [状態] - 期待する識別子を作る。
    cplat_account_id id = make_filled_id();                          // [状態] - 出力先を埋めて用意する。
    InSequence sequence;

    // Pre-Assert
    // [Pre-Assert確認_正常系 回数=PARAM] - OpenThreadToken() が、呼び出しの前からの偽装を控えるために 1 回呼び出されること。
    // [Pre-Assert手順] - OpenThreadToken() から FALSE を返す。(GetLastError() は ERROR_NO_TOKEN を返す)
    EXPECT_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_IMPERSONATE, TRUE, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_正常系 回数=PARAM] - ImpersonateNamedPipeClient() が、パイプを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - ImpersonateNamedPipeClient() から TRUE を返す。
    EXPECT_CALL(mocks.windows, ImpersonateNamedPipeClient(_, _, _, kPipe)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系 回数=PARAM] - OpenThreadToken() が、プロセスのユーザーで判定する指定で 1 回呼び出されること。
    // [Pre-Assert手順] - OpenThreadToken() から、相手のトークンを設定して TRUE を返す。
    EXPECT_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_QUERY, TRUE, _))
        .WillOnce(DoAll(SetArgPointee<6>(kPeerToken), Return(TRUE)));
    // [Pre-Assert確認_正常系 回数=PARAM] - RevertToSelf() が 1 回呼び出されること。
    // [Pre-Assert手順] - RevertToSelf() から TRUE を返す。
    EXPECT_CALL(mocks.windows, RevertToSelf(_, _, _)).WillOnce(Return(TRUE));
    // [Pre-Assert確認_正常系 回数=PARAM] - cplat_internal_account_id_from_token() が、相手のトークンと種別を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_internal_account_id_from_token() から、期待する識別子を設定して CPLAT_OK を返す。
    EXPECT_CALL(mocks.cplat, cplat_internal_account_id_from_token(kPeerToken, GetParam().kind, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(expected), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系 回数=PARAM] - CloseHandle() が、相手のトークンを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - CloseHandle() から TRUE を返す。
    EXPECT_CALL(mocks.windows, CloseHandle(_, _, _, kPeerToken)).WillOnce(Return(TRUE));

    // Act
    // [手順] - 種別を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(kPipe, GetParam().kind, &id, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系 回数=PARAM] - 戻り値が CPLAT_OK であること。
    // [確認_正常系 回数=PARAM] - 識別子が期待値であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id)));
}

INSTANTIATE_TEST_SUITE_P(, namedPipePeerWindowsTest,
                         Values(PeerKindParam{"user", CPLAT_ACCOUNT_KIND_USER},
                                PeerKindParam{"group", CPLAT_ACCOUNT_KIND_GROUP}),
                         [](const TestParamInfo<PeerKindParam> &param_info)
                         { return std::string(param_info.param.name); });

/** サーバー側の処理のうち、失敗させる段階。 */
enum class ServerStep
{
    None,
    GetInfo,
    SaveToken,
    Impersonate,
    OpenToken,
    ReadId,
};

struct ServerStepParam
{
    const char *name;
    ServerStep failing_step;
    DWORD last_error;
    int has_previous;
    int expected;
    int expected_impersonate_count;
    int expected_revert_count;
    int expected_restore_count;
    int expected_close_count;
};

void PrintTo(const ServerStepParam &, std::ostream *);
void PrintTo(const ServerStepParam &p, std::ostream *os)
{
    *os << "name: \"" << p.name << "\", failing_step: " << static_cast<int>(p.failing_step)
        << ", last_error: " << p.last_error << ", has_previous: " << p.has_previous << ", expected: " << p.expected
        << ", expected_impersonate_count: " << p.expected_impersonate_count
        << ", expected_revert_count: " << p.expected_revert_count
        << ", expected_restore_count: " << p.expected_restore_count
        << ", expected_close_count: " << p.expected_close_count;
}

class namedPipePeerServerStepWindowsTest : public TestWithParam<ServerStepParam>
{
};

// どの段階で失敗しても、相手の偽装を残さず、呼び出しの前からの偽装へ戻し、開いたハンドルを閉じることの確認
TEST_P(namedPipePeerServerStepWindowsTest, server_side_leaves_no_impersonation)
{
    // Arrange
    PeerMocks mocks(PIPE_SERVER_END);       // [状態] - サーバー側のパイプを返す mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。
    int user = GetParam().has_previous;     // [状態] - スレッドのユーザーを、0 はプロセス、1 は元の偽装として記録する。
    const int user_before = user;
    const ServerStep failing = GetParam().failing_step;
    // 指定の段階だけを失敗させ、GetLastError() が返す値を設定する。
    const auto fails = [failing, &mocks](ServerStep step) -> bool
    {
        if (failing != step)
        {
            return false;
        }

        mocks.last_error = GetParam().last_error;

        return true;
    };
    // [状態] - GetNamedPipeInfo() を、対象の段階では FALSE、ほかはサーバー側の端を設定して TRUE を返すように設定する。
    ON_CALL(mocks.windows, GetNamedPipeInfo(_, _, _, _, _, _, _, _))
        .WillByDefault(
            [&fails](const char *, const int, const char *, HANDLE, LPDWORD flags, LPDWORD, LPDWORD, LPDWORD) -> BOOL
            {
                *flags = PIPE_SERVER_END;
                return fails(ServerStep::GetInfo) ? FALSE : TRUE;
            });
    // [状態] - OpenThreadToken() を、相手のトークンを開く段階で、対象の場合は FALSE、ほかはトークンを設定して TRUE を返すように設定する。
    ON_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_QUERY, TRUE, _))
        .WillByDefault(
            [&fails](const char *, const int, const char *, HANDLE, DWORD, BOOL, PHANDLE token) -> BOOL
            {
                *token = kPeerToken;
                return fails(ServerStep::OpenToken) ? FALSE : TRUE;
            });
    // [状態] - cplat_internal_account_id_from_token() を、対象の段階では CPLAT_ERR_UNKNOWN、ほかは識別子を設定して CPLAT_OK を返すように設定する。
    ON_CALL(mocks.cplat, cplat_internal_account_id_from_token(_, _, _, _))
        .WillByDefault(
            [&fails](HANDLE, cplat_account_kind kind, cplat_account_id *id_out, cplat_error *) -> int
            {
                if (fails(ServerStep::ReadId))
                {
                    return CPLAT_ERR_UNKNOWN;
                }

                *id_out = make_peer_id(kind);

                return CPLAT_OK;
            });

    // [状態] - OpenThreadToken() を、元の偽装を控える段階で、元の偽装がある場合はトークンを設定して TRUE、ない場合と失敗させる場合は FALSE を返すように設定する。
    ON_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_IMPERSONATE, TRUE, _))
        .WillByDefault(
            [&fails, &mocks](const char *, const int, const char *, HANDLE, DWORD, BOOL, PHANDLE token) -> BOOL
            {
                if (fails(ServerStep::SaveToken))
                {
                    return FALSE;
                }

                if (GetParam().has_previous == 0)
                {
                    mocks.last_error = ERROR_NO_TOKEN;
                    return FALSE;
                }

                *token = kPreviousToken;

                return TRUE;
            });
    // [状態] - ImpersonateNamedPipeClient() を、失敗させる場合は FALSE、ほかは相手を偽装した状態にして TRUE を返すように設定する。
    ON_CALL(mocks.windows, ImpersonateNamedPipeClient(_, _, _, kPipe))
        .WillByDefault(
            [&fails, &user](const char *, const int, const char *, HANDLE) -> BOOL
            {
                if (fails(ServerStep::Impersonate))
                {
                    return FALSE;
                }

                user = 2;

                return TRUE;
            });
    // [状態] - RevertToSelf() を、プロセスのユーザーに戻した状態にして TRUE を返すように設定する。
    ON_CALL(mocks.windows, RevertToSelf(_, _, _))
        .WillByDefault(
            [&user](const char *, const int, const char *) -> BOOL
            {
                user = 0;
                return TRUE;
            });
    // [状態] - SetThreadToken() を、控えたトークンを指定した場合に、元の偽装に戻した状態にして TRUE を返すように設定する。
    ON_CALL(mocks.windows, SetThreadToken(_, _, _, nullptr, kPreviousToken))
        .WillByDefault(
            [&user](const char *, const int, const char *, PHANDLE, HANDLE) -> BOOL
            {
                user = 1;
                return TRUE;
            });
    ON_CALL(mocks.windows, CloseHandle(_, _, _, _))
        .WillByDefault(Return(TRUE)); // [状態] - CloseHandle() を、TRUE を返すように設定する。

    // Pre-Assert
    // [Pre-Assert確認_異常系 回数=PARAM] - OpenThreadToken() が、元の偽装を控えるために、期待する回数だけ呼び出されること。
    EXPECT_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_IMPERSONATE, TRUE, _))
        .Times(failing == ServerStep::GetInfo ? 0 : 1);
    // [Pre-Assert確認_異常系 回数=PARAM] - ImpersonateNamedPipeClient() が、期待する回数だけ呼び出されること。
    EXPECT_CALL(mocks.windows, ImpersonateNamedPipeClient(_, _, _, kPipe)).Times(GetParam().expected_impersonate_count);
    // [Pre-Assert確認_異常系 回数=PARAM] - OpenThreadToken() が、相手のトークンを開くために、偽装に成功した場合だけ 1 回呼び出されること。
    EXPECT_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_QUERY, TRUE, _))
        .Times(GetParam().expected_revert_count);
    // [Pre-Assert確認_異常系 回数=PARAM] - RevertToSelf() が、期待する回数だけ呼び出されること。
    EXPECT_CALL(mocks.windows, RevertToSelf(_, _, _)).Times(GetParam().expected_revert_count);
    // [Pre-Assert確認_異常系 回数=PARAM] - SetThreadToken() が、控えたトークンを指定して、期待する回数だけ呼び出されること。
    EXPECT_CALL(mocks.windows, SetThreadToken(_, _, _, nullptr, kPreviousToken))
        .Times(GetParam().expected_restore_count);
    // [Pre-Assert確認_異常系 回数=PARAM] - CloseHandle() が、開いたハンドルの数だけ呼び出されること。
    EXPECT_CALL(mocks.windows, CloseHandle(_, _, _, _)).Times(GetParam().expected_close_count);

    // Act
    // [手順] - USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);

    // Assert
    EXPECT_EQ(GetParam().expected, actual_ret); // [確認_異常系 回数=PARAM] - 戻り値が、期待する結果コードであること。
    // [確認_異常系 回数=PARAM] - スレッドのユーザーが、呼び出しの前と同じであること。
    EXPECT_EQ(user_before, user);
    // [確認_異常系 回数=PARAM] - 失敗した場合に、出力先が書き換えられていないこと。
    EXPECT_EQ(GetParam().expected != CPLAT_OK, is_filled_id(id));
}

INSTANTIATE_TEST_SUITE_P(
    , namedPipePeerServerStepWindowsTest,
    Values(
        // 名前、失敗させる段階、エラー コード、元の偽装、戻り値、偽装、解除、復元、CloseHandle の回数
        ServerStepParam{"success", ServerStep::None, 0U, 0, CPLAT_OK, 1, 1, 0, 1},
        ServerStepParam{"success_with_previous", ServerStep::None, 0U, 1, CPLAT_OK, 1, 1, 1, 2},
        ServerStepParam{"get_info", ServerStep::GetInfo, ERROR_INVALID_HANDLE, 1, CPLAT_ERR_UNKNOWN, 0, 0, 0, 0},
        ServerStepParam{"save_token", ServerStep::SaveToken, ERROR_ACCESS_DENIED, 1, CPLAT_ERR_PERMISSION_DENIED, 0, 0,
                        0, 0},
        ServerStepParam{"impersonate", ServerStep::Impersonate, ERROR_ACCESS_DENIED, 0, CPLAT_ERR_PERMISSION_DENIED, 1,
                        0, 0, 0},
        ServerStepParam{"impersonate_with_previous", ServerStep::Impersonate, ERROR_ACCESS_DENIED, 1,
                        CPLAT_ERR_PERMISSION_DENIED, 1, 0, 1, 1},
        ServerStepParam{"impersonate_before_read", ServerStep::Impersonate, ERROR_CANNOT_IMPERSONATE, 0,
                        CPLAT_ERR_WOULD_BLOCK, 1, 0, 0, 0},
        ServerStepParam{"open_token", ServerStep::OpenToken, ERROR_CANT_OPEN_ANONYMOUS, 0, CPLAT_ERR_UNKNOWN, 1, 1, 0,
                        0},
        ServerStepParam{"open_token_with_previous", ServerStep::OpenToken, ERROR_CANT_OPEN_ANONYMOUS, 1,
                        CPLAT_ERR_UNKNOWN, 1, 1, 1, 1},
        ServerStepParam{"read_id", ServerStep::ReadId, 0U, 0, CPLAT_ERR_UNKNOWN, 1, 1, 0, 1},
        ServerStepParam{"read_id_with_previous", ServerStep::ReadId, 0U, 1, CPLAT_ERR_UNKNOWN, 1, 1, 1, 2}),
    [](const TestParamInfo<ServerStepParam> &param_info) { return std::string(param_info.param.name); });

namespace
{

/** GetSecurityInfo() の mock が返す記述子を、所有者に LocalSystem を設定して作る。LocalFree() で解放する。 */
PSECURITY_DESCRIPTOR make_owner_descriptor(PSID *owner_out)
{
    const SID_IDENTIFIER_AUTHORITY authority = SECURITY_NT_AUTHORITY;
    SID *const owner = static_cast<SID *>(LocalAlloc(LPTR, SECURITY_MAX_SID_SIZE));

    if (owner == nullptr)
    {
        return nullptr;
    }

    owner->Revision = SID_REVISION;
    owner->SubAuthorityCount = 1U;
    owner->IdentifierAuthority = authority;
    owner->SubAuthority[0] = SECURITY_LOCAL_SYSTEM_RID;
    *owner_out = owner;

    return owner;
}

} // namespace

// クライアント側では、パイプの所有者をサーバーのユーザーとして読み、サーバーのプロセスを開かず、偽装しないことの確認
TEST(namedPipePeerClientWindowsTest, client_side_reads_pipe_owner)
{
    // Arrange
    PeerMocks mocks(PIPE_CLIENT_END);  // [状態] - クライアント側のパイプを返す mock を用意する。
    NiceMock<Mock_aclapi> mock_aclapi; // [状態] - aclapi の mock を用意する。
    PSID owner = nullptr;
    // [状態] - 所有者が LocalSystem の記述子を作る。
    PSECURITY_DESCRIPTOR descriptor = make_owner_descriptor(&owner);
    ASSERT_NE(nullptr, descriptor); // [状態確認] - 記述子を作れること。
    cplat_account_id expected = {};
    // [状態] - LocalSystem のユーザーの識別子を期待値とする。
    // [状態確認] - cplat_account_id_from_string() の戻り値が CPLAT_OK であること。
    ASSERT_EQ(CPLAT_OK, cplat_account_id_from_string(&expected, "S-1-5-18", CPLAT_ACCOUNT_KIND_USER));
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    EXPECT_CALL(mocks.windows, ImpersonateNamedPipeClient(_, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - ImpersonateNamedPipeClient() が呼び出されないこと。
    EXPECT_CALL(mocks.windows, OpenProcess(_, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - OpenProcess() が呼び出されないこと。
    // [Pre-Assert確認_正常系] - GetSecurityInfo() が、パイプ、カーネル オブジェクト、所有者だけを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - GetSecurityInfo() から、用意した所有者と記述子を設定して ERROR_SUCCESS を返す。
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, kPipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, _, nullptr,
                                             nullptr, nullptr, _))
        .WillOnce(
            DoAll(SetArgPointee<6>(owner), SetArgPointee<10>(descriptor), Return(static_cast<DWORD>(ERROR_SUCCESS))));
    // [Pre-Assert確認_正常系] - LocalFree() が、記述子を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LocalFree() から、実物へ委譲する。
    EXPECT_CALL(mocks.windows, LocalFree(_, _, _, descriptor)).WillOnce(Invoke(delegate_real_LocalFree));

    // Act
    // [手順] - USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, cplat_account_id_equals(&expected, &id)); // [確認_正常系] - 識別子が期待値であること。
}

// クライアント側のグループの取得は、OS へ所有者を問い合わせずに UNSUPPORTED を返すことの確認
TEST(namedPipePeerClientWindowsTest, client_side_rejects_group)
{
    // Arrange
    PeerMocks mocks(PIPE_CLIENT_END);       // [状態] - クライアント側のパイプを返す mock を用意する。
    NiceMock<Mock_aclapi> mock_aclapi;      // [状態] - aclapi の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, _, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetSecurityInfo() が呼び出されないこと。

    // Act
    // [手順] - GROUP を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_GROUP, &id, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNSUPPORTED, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNSUPPORTED であること。
    EXPECT_TRUE(is_filled_id(id));                // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 所有者を読めない場合に、OS の失敗を返すことの確認
TEST(namedPipePeerClientWindowsTest, client_side_reports_failure_of_reading_owner)
{
    // Arrange
    PeerMocks mocks(PIPE_CLIENT_END);       // [状態] - クライアント側のパイプを返す mock を用意する。
    NiceMock<Mock_aclapi> mock_aclapi;      // [状態] - aclapi の mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。
    cplat_error detail = {};

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetSecurityInfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetSecurityInfo() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    // [手順] - USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, &id, &detail);

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 記述子に所有者がない場合に、記述子を解放して UNKNOWN を返すことの確認
TEST(namedPipePeerClientWindowsTest, client_side_reports_missing_owner)
{
    // Arrange
    PeerMocks mocks(PIPE_CLIENT_END);  // [状態] - クライアント側のパイプを返す mock を用意する。
    NiceMock<Mock_aclapi> mock_aclapi; // [状態] - aclapi の mock を用意する。
    PSID owner = nullptr;
    // [状態] - 解放されたことを確かめる記述子を作る。
    PSECURITY_DESCRIPTOR descriptor = make_owner_descriptor(&owner);
    ASSERT_NE(nullptr, descriptor);         // [状態確認] - 記述子を作れること。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - GetSecurityInfo() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetSecurityInfo() から、所有者に nullptr を、記述子に用意したものを設定して ERROR_SUCCESS を返す。
    EXPECT_CALL(mock_aclapi, GetSecurityInfo(_, _, _, _, _, _, _, _, _, _, _))
        .WillOnce(DoAll(SetArgPointee<6>(static_cast<PSID>(nullptr)), SetArgPointee<10>(descriptor),
                        Return(static_cast<DWORD>(ERROR_SUCCESS))));
    // [Pre-Assert確認_異常系] - LocalFree() が、記述子を指定して 1 回呼び出されること。
    // [Pre-Assert手順] - LocalFree() から、実物へ委譲する。
    EXPECT_CALL(mocks.windows, LocalFree(_, _, _, descriptor)).WillOnce(Invoke(delegate_real_LocalFree));

    // Act
    // [手順] - USER を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int actual_ret = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_ERR_UNKNOWN, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_UNKNOWN であること。
    EXPECT_TRUE(is_filled_id(id));            // [確認_異常系] - 出力先が書き換えられていないこと。
}

// 不正な引数で、OS へ問い合わせずに INVALID_ARGUMENT を返すことの確認
TEST(namedPipePeerArgumentWindowsTest, get_peer_account_rejects_invalid_arguments)
{
    // Arrange
    PeerMocks mocks(PIPE_SERVER_END);       // [状態] - サーバー側のパイプを返す mock を用意する。
    cplat_account_id id = make_filled_id(); // [状態] - 出力先を埋めて用意する。

    // Pre-Assert
    EXPECT_CALL(mocks.windows, GetNamedPipeInfo(_, _, _, _, _, _, _, _))
        .Times(0); // [Pre-Assert確認_異常系] - GetNamedPipeInfo() が呼び出されないこと。

    // Act
    // [手順] - パイプに nullptr を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int null_pipe = cplat_named_pipe_get_peer_account(nullptr, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);
    // [手順] - パイプに INVALID_HANDLE_VALUE を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int invalid_pipe =
        cplat_named_pipe_get_peer_account(INVALID_HANDLE_VALUE, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);
    // [手順] - 種別に CPLAT_ACCOUNT_KIND_NONE を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int invalid_kind = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_NONE, &id, nullptr);
    // [手順] - 出力先に nullptr を指定して cplat_named_pipe_get_peer_account() を呼び出す。
    const int null_output = cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, nullptr, nullptr);

    // Assert
    // [確認_異常系] - パイプが nullptr の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_pipe);
    // [確認_異常系] - パイプが INVALID_HANDLE_VALUE の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_pipe);
    // [確認_異常系] - 不正な種別の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, invalid_kind);
    // [確認_異常系] - 出力先が nullptr の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_output);
    EXPECT_TRUE(is_filled_id(id)); // [確認_異常系] - 出力先が書き換えられていないこと。
}

namespace
{

/** 偽装の解除に失敗する状態で、相手を識別する。 */
void identify_with_revert_failure()
{
    PeerMocks mocks(PIPE_SERVER_END);
    cplat_account_id id;

    ON_CALL(mocks.windows, RevertToSelf(_, _, _)).WillByDefault(Return(FALSE));
    (void)cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);
}

/** 元の偽装へ戻せない状態で、相手を識別する。偽装そのものを失敗させるかを選べる。 */
void identify_with_restore_failure(BOOL impersonated)
{
    PeerMocks mocks(PIPE_SERVER_END);
    cplat_account_id id;

    ON_CALL(mocks.windows, OpenThreadToken(_, _, _, _, TOKEN_IMPERSONATE, TRUE, _))
        .WillByDefault(DoAll(SetArgPointee<6>(kPreviousToken), Return(TRUE)));
    ON_CALL(mocks.windows, ImpersonateNamedPipeClient(_, _, _, _)).WillByDefault(Return(impersonated));
    ON_CALL(mocks.windows, SetThreadToken(_, _, _, _, _)).WillByDefault(Return(FALSE));
    (void)cplat_named_pipe_get_peer_account(kPipe, CPLAT_ACCOUNT_KIND_USER, &id, nullptr);
}

} // namespace

// 相手の偽装を解除できない場合に、相手のユーザーのまま戻らず、異常終了することの確認
TEST(namedPipePeerDeathWindowsTest, revert_failure_aborts_process)
{
    // Arrange

    // Pre-Assert

    // Act & Assert
    // [手順] - RevertToSelf() が失敗する状態で cplat_named_pipe_get_peer_account() を呼び出す。
    // [確認_異常系] - 偽装を解除できない理由を出力して、異常終了すること。
    EXPECT_DEATH(identify_with_revert_failure(), "named_pipe_windows\\.c");
}

// 呼び出しの前からの偽装へ戻せない場合に、別のユーザーのまま戻らず、異常終了することの確認
TEST(namedPipePeerDeathWindowsTest, restore_failure_aborts_process)
{
    // Arrange

    // Pre-Assert

    // Act & Assert
    // [手順] - SetThreadToken() が失敗する状態で cplat_named_pipe_get_peer_account() を呼び出す。
    // [確認_異常系] - 相手を識別した後に、元の偽装へ戻せない場合は、異常終了すること。
    EXPECT_DEATH(identify_with_restore_failure(TRUE), "named_pipe_windows\\.c");
    // [手順] - ImpersonateNamedPipeClient() と SetThreadToken() が失敗する状態で cplat_named_pipe_get_peer_account() を呼び出す。
    // [確認_異常系] - 偽装に失敗した後に、元の偽装へ戻せない場合も、異常終了すること。
    EXPECT_DEATH(identify_with_restore_failure(FALSE), "named_pipe_windows\\.c");
}

#endif /* PLATFORM_WINDOWS */
