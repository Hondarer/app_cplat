#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>
    #include <mock_wtsapi32.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstdlib>
    #include <cstdio>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/base/result_internal.h>
    #include <cplat/runtime/process_internal.h>
    #include <cplat/session/session.h>
    #include <cplat/session/session_id.h>
    #include <cplat/session/session_windows.h>

using testing::_;
using testing::AnyNumber;
using testing::DoAll;
using testing::Eq;
using testing::NiceMock;
using testing::Return;
using testing::SetArgPointee;
using testing::StrEq;

namespace
{

/** fill_infos() が埋める値。 */
constexpr uint8_t kFillByte = 0xA5U;

/** WTSGetActiveConsoleSessionId() が、アクティブなコンソールのセッションがない場合に返す値。 */
constexpr DWORD kNoActiveSession = 0xFFFFFFFFUL;

/** S-1-5-21-1-2-3-1001 の SID。 */
const BYTE kDomainUserSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                               0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 233U, 3U, 0U, 0U};

/** S-1-5-21-1-2-3-1002 の SID。 */
const BYTE kDomainUserSid2[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                                0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 234U, 3U, 0U, 0U};

/** 偽の WTS のセッションの情報。WTS の mock が参照する。 */
struct FakeWtsSession
{
    DWORD id;                     // セッション番号。
    WTS_CONNECTSTATE_CLASS state; // セッションの状態。
    std::wstring user;            // WTSUserName の値。
    std::wstring domain;          // WTSDomainName の値。
    USHORT protocol;              // WTSClientProtocolType の値。
};

/** WTS の mock が参照する偽のセッションの一覧。各テストが設定する。 */
std::vector<FakeWtsSession> g_wts_sessions;

/** WTSFreeMemory() の mock が受けた呼び出しの回数。 */
int g_free_count = 0;

/** 偽の WTS のセッションの情報を作る。 */
FakeWtsSession make_wts_session(DWORD id, WTS_CONNECTSTATE_CLASS state, const wchar_t *user, const wchar_t *domain,
                                USHORT protocol)
{
    FakeWtsSession session;

    session.id = id;
    session.state = state;
    session.user = user;
    session.domain = domain;
    session.protocol = protocol;

    return session;
}

/** 偽のセッションの情報を探す。なければ NULL。 */
const FakeWtsSession *find_wts_session(DWORD id)
{
    for (const FakeWtsSession &session : g_wts_sessions)
    {
        if (session.id == id)
        {
            return &session;
        }
    }

    return nullptr;
}

/** 文字列を malloc した領域へ複製する。解放は fake_wts_free_memory() が行う。 */
LPWSTR duplicate_wide(const std::wstring &text)
{
    const size_t bytes = (text.size() + 1U) * sizeof(wchar_t);
    wchar_t *copy = static_cast<wchar_t *>(std::malloc(bytes));

    std::memcpy(copy, text.c_str(), bytes);

    return copy;
}

/** WTSEnumerateSessionsW() の mock の動作。偽のセッションの配列を、malloc した領域で返す。 */
BOOL fake_wts_enumerate(const char *, int, const char *, HANDLE, DWORD, DWORD, PWTS_SESSION_INFOW *infos, DWORD *count)
{
    WTS_SESSION_INFOW *array =
        static_cast<WTS_SESSION_INFOW *>(std::calloc(g_wts_sessions.size() + 1U, sizeof(WTS_SESSION_INFOW)));
    size_t index = 0U;

    for (const FakeWtsSession &session : g_wts_sessions)
    {
        array[index].SessionId = session.id;
        array[index].State = session.state;
        index++;
    }

    *infos = array;
    *count = static_cast<DWORD>(g_wts_sessions.size());

    return TRUE;
}

/** WTSQuerySessionInformationW() の mock の動作。WTSUserName、WTSDomainName、WTSClientProtocolType を返す。 */
BOOL fake_wts_query(const char *, int, const char *, HANDLE, DWORD session_id, WTS_INFO_CLASS info_class,
                    LPWSTR *buffer, DWORD *bytes)
{
    const FakeWtsSession *found = find_wts_session(session_id);

    if (found == nullptr)
    {
        return FALSE;
    }

    if (info_class == WTSUserName)
    {
        *buffer = duplicate_wide(found->user);
        *bytes = static_cast<DWORD>((found->user.size() + 1U) * sizeof(wchar_t));

        return TRUE;
    }

    if (info_class == WTSDomainName)
    {
        *buffer = duplicate_wide(found->domain);
        *bytes = static_cast<DWORD>((found->domain.size() + 1U) * sizeof(wchar_t));

        return TRUE;
    }

    if (info_class == WTSClientProtocolType)
    {
        USHORT *protocol = static_cast<USHORT *>(std::malloc(sizeof(USHORT)));

        *protocol = found->protocol;
        *buffer = reinterpret_cast<LPWSTR>(protocol);
        *bytes = static_cast<DWORD>(sizeof(USHORT));

        return TRUE;
    }

    return FALSE;
}

/** WTSFreeMemory() の mock の動作。呼び出しを数え、malloc した領域を解放する。 */
void fake_wts_free_memory(const char *, int, const char *, PVOID memory)
{
    g_free_count++;
    std::free(memory);
}

/** WTSEnumerateSessionsW() の mock の動作。失敗する。 */
BOOL fake_wts_enumerate_fails(const char *, int, const char *, HANDLE, DWORD, DWORD, PWTS_SESSION_INFOW *, DWORD *)
{
    return FALSE;
}

/** WTS の mock の既定の動作を、偽のセッションの参照へ差し替える。 */
void install_fake_wts(NiceMock<Mock_wtsapi32> &mock_wtsapi32)
{
    g_free_count = 0;
    ON_CALL(mock_wtsapi32, WTSEnumerateSessionsW(_, _, _, _, _, _, _, _)).WillByDefault(fake_wts_enumerate);
    ON_CALL(mock_wtsapi32, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _)).WillByDefault(fake_wts_query);
    ON_CALL(mock_wtsapi32, WTSFreeMemory(_, _, _, _)).WillByDefault(fake_wts_free_memory);
}

/** 情報の配列をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
void fill_infos(cplat_session_info *infos, size_t count)
{
    std::memset(infos, kFillByte, sizeof(*infos) * count);
}

/** 情報が fill_infos() の値から変わっていないかを返す。 */
bool is_filled_info(const cplat_session_info &info)
{
    cplat_session_info filled;

    std::memset(&filled, kFillByte, sizeof(filled));

    return std::memcmp(&info, &filled, sizeof(info)) == 0;
}

/** 識別子をすべて同じ値で埋める。書き換えられたかの判定に使う。 */
cplat_session_id make_filled_id()
{
    cplat_session_id id;

    std::memset(&id, kFillByte, sizeof(id));

    return id;
}

/** make_filled_id() の値から変わっていないかを返す。 */
bool is_filled_id(const cplat_session_id &id)
{
    cplat_session_id filled = make_filled_id();

    return std::memcmp(&id, &filled, sizeof(id)) == 0;
}

/** 文字列からセッション識別子を作る。 */
cplat_session_id make_id(const char *text)
{
    cplat_session_id id = {};

    (void)std::snprintf(id.text, sizeof(id.text), "%s", text);

    return id;
}

/** SID のバイト列から、USER の識別子を作る。 */
cplat_account_id make_sid_id(const BYTE *sid, size_t size)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_sid_bytes(sid, size, CPLAT_ACCOUNT_KIND_USER, &id);

    return id;
}

/** 詳細へ、書き換わったことが分かる値を入れた構造体を作る。 */
cplat_error make_dirty_detail()
{
    cplat_error detail = {CPLAT_ERROR_DOMAIN_ERRNO, CPLAT_ERR_UNKNOWN, 99UL};

    return detail;
}

/** 代役のプロセスのハンドル。代役の cplat_internal_process_start_launch() が成功時に返す。 */
cplat_process *const kFakeProcess = reinterpret_cast<cplat_process *>(static_cast<uintptr_t>(0x30U));

/** 出力先へ入れる、書き換わったことが分かる値。 */
cplat_process *const kDirtyProcess = reinterpret_cast<cplat_process *>(static_cast<uintptr_t>(0x20U));

/** 代役の cplat_internal_process_start_launch() が記録する内容と、返す結果。 */
struct LaunchRecord
{
    int calls;                            // 呼び出し回数。
    const cplat_process_options *options; // 受け取った options のポインター。
    cplat_internal_process_launch launch; // 受け取った launch の内容の複製。
    int launch_is_null;                   // launch が NULL だった場合は 0 以外。
    cplat_process *process_out_on_entry;  // 呼び出し時点の出力先の値。
    int result;                           // 返す結果コード。
};

/** 代役の記録。各テストが初期化する。 */
LaunchRecord g_launch = {};

/** 代役の記録を、成功を返す既定の状態へ戻す。 */
void reset_launch_record()
{
    std::memset(&g_launch, 0, sizeof(g_launch));
    g_launch.result = CPLAT_OK;
}

/** 起動オプションの検証を通る値を作る。 */
cplat_session_process_options make_valid_options(const cplat_account_token *token)
{
    cplat_session_process_options options = {};

    options.session_id = make_id("2");
    options.token = token;

    return options;
}

/** セッション向けのトークンを作る。 */
cplat_account_token make_bound_token(const char *session_text)
{
    cplat_account_token token = {};

    token.session_bound = 1;
    token.bound_session = make_id(session_text);

    return token;
}

/** WTSQueryUserToken() の mock が返す、ユーザーのトークンのハンドル。 */
HANDLE const kQueriedToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1001U));

/** 昇格版 (TokenLinkedToken) のトークンのハンドル。 */
HANDLE const kLinkedToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1002U));

/** DuplicateTokenEx() の mock が返す、主トークンのハンドル。 */
HANDLE const kPrimaryToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x1003U));

/** 代役のログオンが返す、ログオンで得たトークンのハンドル。 */
HANDLE const kLogonToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x2001U));

/** TokenLogonSid の mock が返すログオン SID (S-1-5-5-0-12345)。 */
const BYTE kLogonSid[] = {1U, 3U, 0U, 0U, 0U, 0U, 0U, 5U, 5U, 0U, 0U, 0U, 0U, 0U, 0U, 0U, 0x39U, 0x30U, 0U, 0U};

/** GetTokenInformation(TokenElevationType) の mock が返す値。 */
TOKEN_ELEVATION_TYPE g_elevation_type = TokenElevationTypeDefault;

/** SetTokenInformation(TokenSessionId) の mock が受け取ったセッション番号。 */
DWORD g_set_session_number = 0xFFFFFFFFUL;

/** SetTokenInformation(TokenSessionId) の mock が呼び出された回数。 */
int g_set_session_calls = 0;

/** 代役の cplat_internal_account_token_adopt() の記録と設定。 */
struct FakeAdopt
{
    int calls;                 // 呼び出された回数。
    HANDLE handle;             // 受け取ったハンドル。
    int result;                // 返す結果コード。
    cplat_account_token token; // 成功時に返すトークンの実体。
};

/** 代役の cplat_internal_account_lsa_logon_password() の記録と設定。 */
struct FakeLogonPassword
{
    int calls;                   // 呼び出された回数。
    std::string name;            // 受け取った名前。
    std::string password;        // 受け取ったパスワード。
    std::vector<BYTE> logon_sid; // 受け取ったログオン SID の内容。
    int result;                  // 返す結果コード。
};

/** 代役の cplat_internal_account_lsa_logon_s4u() の記録と設定。 */
struct FakeLogonS4u
{
    int calls;                   // 呼び出された回数。
    cplat_account_id id;         // 受け取った識別子。
    std::vector<BYTE> logon_sid; // 受け取ったログオン SID の内容。
    int result;                  // 返す結果コード。
};

FakeAdopt g_adopt;
FakeLogonPassword g_logon_password;
FakeLogonS4u g_logon_s4u;

/** 代役の記録と設定を、既定の値へ戻す。 */
void reset_token_fakes()
{
    g_elevation_type = TokenElevationTypeDefault;
    g_set_session_number = 0xFFFFFFFFUL;
    g_set_session_calls = 0;
    std::memset(&g_adopt, 0, sizeof(g_adopt));
    g_adopt.result = CPLAT_OK;
    g_logon_password = FakeLogonPassword();
    g_logon_password.result = CPLAT_OK;
    g_logon_s4u = FakeLogonS4u();
    std::memset(&g_logon_s4u.id, 0, sizeof(g_logon_s4u.id));
    g_logon_s4u.result = CPLAT_OK;
}

/** GetTokenInformation() の mock の動作。TokenElevationType、TokenLinkedToken、TokenLogonSid を返す。 */
BOOL fake_get_token_information(const char *, int, const char *, HANDLE, TOKEN_INFORMATION_CLASS info_class,
                                LPVOID info, DWORD, PDWORD)
{
    if (info_class == TokenElevationType)
    {
        *static_cast<TOKEN_ELEVATION_TYPE *>(info) = g_elevation_type;

        return TRUE;
    }

    if (info_class == TokenLinkedToken)
    {
        static_cast<TOKEN_LINKED_TOKEN *>(info)->LinkedToken = kLinkedToken;

        return TRUE;
    }

    if (info_class == TokenLogonSid)
    {
        TOKEN_GROUPS *groups = static_cast<TOKEN_GROUPS *>(info);

        groups->GroupCount = 1U;
        groups->Groups[0].Sid = const_cast<BYTE *>(kLogonSid);
        groups->Groups[0].Attributes = SE_GROUP_LOGON_ID;

        return TRUE;
    }

    return FALSE;
}

/** DuplicateTokenEx() の mock の動作。主トークンのハンドルを返す。 */
BOOL fake_duplicate_token_ex(const char *, int, const char *, HANDLE, DWORD, LPSECURITY_ATTRIBUTES,
                             SECURITY_IMPERSONATION_LEVEL, TOKEN_TYPE, PHANDLE handle)
{
    *handle = kPrimaryToken;

    return TRUE;
}

/** SetTokenInformation() の mock の動作。TokenSessionId のセッション番号を記録する。 */
BOOL fake_set_token_information(const char *, int, const char *, HANDLE, TOKEN_INFORMATION_CLASS info_class,
                                LPVOID info, DWORD)
{
    if (info_class == TokenSessionId)
    {
        g_set_session_number = *static_cast<DWORD *>(info);
        g_set_session_calls++;
    }

    return TRUE;
}

/** WTSQueryUserToken() の mock の動作。ユーザーのトークンのハンドルを返す。 */
BOOL fake_wts_query_user_token(const char *, int, const char *, ULONG, PHANDLE handle)
{
    *handle = kQueriedToken;

    return TRUE;
}

/** セッションのトークンの関数が呼ぶ OS の関数の mock の既定の動作を、成功する動作へ差し替える。 */
void install_fake_token_api(NiceMock<Mock_windows> &mock_windows, NiceMock<Mock_wtsapi32> &mock_wtsapi32)
{
    reset_token_fakes();
    ON_CALL(mock_windows, GetTokenInformation(_, _, _, _, _, _, _, _)).WillByDefault(fake_get_token_information);
    ON_CALL(mock_windows, DuplicateTokenEx(_, _, _, _, _, _, _, _, _)).WillByDefault(fake_duplicate_token_ex);
    ON_CALL(mock_windows, SetTokenInformation(_, _, _, _, _, _, _)).WillByDefault(fake_set_token_information);
    ON_CALL(mock_windows, CloseHandle(_, _, _, _)).WillByDefault(Return(TRUE));
    ON_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).WillByDefault(fake_wts_query_user_token);
}

/** ログオン SID の内容を、バイト列として取り出す。 */
std::vector<BYTE> copy_sid(PSID sid)
{
    const DWORD sid_size = GetLengthSid(sid);
    const BYTE *bytes = static_cast<const BYTE *>(sid);

    return std::vector<BYTE>(bytes, bytes + sid_size);
}

/** kLogonSid の内容を、バイト列として返す。 */
std::vector<BYTE> expected_logon_sid()
{
    return std::vector<BYTE>(kLogonSid, kLogonSid + sizeof(kLogonSid));
}

} // namespace

/** 代役: 主トークンのハンドルからトークンを作る内部関数。受け取ったハンドルを記録し、設定した結果を返す。 */
extern "C" int cplat_internal_account_token_adopt(HANDLE handle, cplat_account_token **token_out)
{
    g_adopt.calls++;
    g_adopt.handle = handle;

    if (g_adopt.result != CPLAT_OK)
    {
        return g_adopt.result;
    }

    std::memset(&g_adopt.token, 0, sizeof(g_adopt.token));
    g_adopt.token.handle = handle;
    *token_out = &g_adopt.token;

    return CPLAT_OK;
}

/** 代役: 子プロセスを起動する内部関数。受け取った引数を記録し、g_launch.result を返す。 */
extern "C" int cplat_internal_process_start_launch(const cplat_process_options *options,
                                                   const cplat_internal_process_launch *launch,
                                                   cplat_process **process_out, cplat_process_start_stage *stage_out,
                                                   cplat_error *detail_out)
{
    g_launch.calls++;
    g_launch.options = options;
    g_launch.launch_is_null = (launch == nullptr) ? 1 : 0;
    if (launch != nullptr)
    {
        g_launch.launch = *launch;
    }
    g_launch.process_out_on_entry = *process_out;

    if (stage_out != nullptr)
    {
        *stage_out = (g_launch.result == CPLAT_OK) ? CPLAT_PROCESS_START_STAGE_NONE : CPLAT_PROCESS_START_STAGE_EXECUTE;
    }

    if (detail_out != nullptr)
    {
        detail_out->domain = CPLAT_ERROR_DOMAIN_WINDOWS;
        detail_out->result = g_launch.result;
        detail_out->code = 7UL;
    }

    if (g_launch.result == CPLAT_OK)
    {
        *process_out = kFakeProcess;
    }

    return g_launch.result;
}

/** 代役: LSA のパスワードによるログオン。引数を記録し、設定した結果を返す。 */
extern "C" int cplat_internal_account_lsa_logon_password(const char *name, const char *password, PSID logon_sid,
                                                         HANDLE *handle_out, cplat_error *detail_out)
{
    g_logon_password.calls++;
    g_logon_password.name = name;
    g_logon_password.password = password;
    g_logon_password.logon_sid = copy_sid(logon_sid);

    if (g_logon_password.result != CPLAT_OK)
    {
        if (detail_out != nullptr)
        {
            detail_out->domain = CPLAT_ERROR_DOMAIN_WINDOWS;
            detail_out->result = g_logon_password.result;
            detail_out->code = ERROR_LOGON_FAILURE;
        }

        return g_logon_password.result;
    }

    *handle_out = kLogonToken;

    return CPLAT_OK;
}

/** 代役: LSA の S4U ログオン。引数を記録し、設定した結果を返す。 */
extern "C" int cplat_internal_account_lsa_logon_s4u(const cplat_account_id *id, PSID logon_sid, HANDLE *handle_out,
                                                    cplat_error *detail_out)
{
    g_logon_s4u.calls++;
    g_logon_s4u.id = *id;
    g_logon_s4u.logon_sid = copy_sid(logon_sid);

    if (g_logon_s4u.result != CPLAT_OK)
    {
        if (detail_out != nullptr)
        {
            detail_out->domain = CPLAT_ERROR_DOMAIN_WINDOWS;
            detail_out->result = g_logon_s4u.result;
            detail_out->code = ERROR_PRIVILEGE_NOT_HELD;
        }

        return g_logon_s4u.result;
    }

    *handle_out = kLogonToken;

    return CPLAT_OK;
}

// WTSActive でユーザーあり、WTSDisconnected でリモート、ユーザー名が空の 3 件を、状態、フラグ、ユーザーつきで列挙できることの確認
TEST(sessionWindowsTest, enumerate_returns_sessions)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(make_wts_session(1, WTSActive, L"alice", L"HOST",
                                              0)); // [状態] - WTSActive でユーザーありのセッション 1 を用意する。
    g_wts_sessions.push_back(make_wts_session(2, WTSDisconnected, L"bob", L"CORP",
                                              2)); // [状態] - WTSDisconnected でリモートのセッション 2 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(3, WTSDisconnected, L"", L"", 0)); // [状態] - ユーザー名が空のセッション 3 を用意する。
    cplat_session_info infos[8];
    fill_infos(infos, 8U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id alice_id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - alice の識別子を作る。
    cplat_account_id bob_id = make_sid_id(kDomainUserSid2, sizeof(kDomainUserSid2)); // [状態] - bob の識別子を作る。
    cplat_account_id none_user = {}; // [状態] - 未設定のユーザーを、ゼロ初期化で用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_account_lookup_name() が "HOST\alice" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から alice の識別子と CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_account_lookup_name(StrEq("HOST\\alice"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(alice_id), Return(CPLAT_OK)));
    // [Pre-Assert確認_正常系] - cplat_account_lookup_name() が "CORP\bob" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から bob の識別子と CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_account_lookup_name(StrEq("CORP\\bob"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(bob_id), Return(CPLAT_OK)));

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 8U, &count,
                                &detail); // [手順] - capacity に 8 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(3U, count);                        // [確認_正常系] - 件数が 3 であること。
    EXPECT_STREQ("1", infos[0].session_id.text); // [確認_正常系] - 1 件目の識別子が "1" であること。
    // [確認_正常系] - 1 件目の状態が CPLAT_SESSION_STATE_ACTIVE であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_ACTIVE, infos[0].state);
    EXPECT_EQ(0U, infos[0].flags); // [確認_正常系] - 1 件目のフラグが 0 であること。
    // [確認_正常系] - 1 件目のユーザーが alice の識別子であること。
    EXPECT_EQ(0, std::memcmp(&alice_id, &infos[0].user, sizeof(infos[0].user)));
    EXPECT_STREQ("2", infos[1].session_id.text); // [確認_正常系] - 2 件目の識別子が "2" であること。
    // [確認_正常系] - 2 件目の状態が CPLAT_SESSION_STATE_DISCONNECTED であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_DISCONNECTED, infos[1].state);
    // [確認_正常系] - 2 件目のフラグが CPLAT_SESSION_FLAG_REMOTE であること。
    EXPECT_EQ(CPLAT_SESSION_FLAG_REMOTE, infos[1].flags);
    // [確認_正常系] - 2 件目のユーザーが bob の識別子であること。
    EXPECT_EQ(0, std::memcmp(&bob_id, &infos[1].user, sizeof(infos[1].user)));
    EXPECT_STREQ("3", infos[2].session_id.text); // [確認_正常系] - 3 件目の識別子が "3" であること。
    // [確認_正常系] - 3 件目の状態が CPLAT_SESSION_STATE_NO_USER であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_NO_USER, infos[2].state);
    EXPECT_EQ(0U, infos[2].flags); // [確認_正常系] - 3 件目のフラグが 0 であること。
    // [確認_正常系] - 3 件目のユーザーが未設定 (kind が NONE) であること。
    EXPECT_EQ(0, std::memcmp(&none_user, &infos[2].user, sizeof(infos[2].user)));
    EXPECT_TRUE(is_filled_info(infos[3])); // [確認_正常系] - 4 件目以降が書き換えられていないこと。
    // [確認_正常系] - WTSFreeMemory() の呼び出しが 9 回であること (セッション 1 と 2 が各 3 回、セッション 3 が 2 回、配列が 1 回)。
    EXPECT_EQ(9, g_free_count);
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// ドメイン名が空の場合に、名前だけで検索することの確認
TEST(sessionWindowsTest, enumerate_looks_up_user_name_only_when_domain_is_empty)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(
        make_wts_session(1, WTSActive, L"alice", L"", 0)); // [状態] - ドメイン名が空のセッション 1 を用意する。
    cplat_session_info infos[2];
    fill_infos(infos, 2U); // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;    // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_account_id alice_id = make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - alice の識別子を作る。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - cplat_account_lookup_name() が "alice" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から alice の識別子と CPLAT_OK を返す。
    EXPECT_CALL(mock_cplat, cplat_account_lookup_name(StrEq("alice"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(DoAll(SetArgPointee<2>(alice_id), Return(CPLAT_OK)));

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 2U, &count, nullptr); // [手順] - cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);            // [確認_正常系] - 件数が 1 であること。
    // [確認_正常系] - ユーザーが alice の識別子であること。
    EXPECT_EQ(0, std::memcmp(&alice_id, &infos[0].user, sizeof(infos[0].user)));
}

// cplat_account_lookup_name() が失敗した場合に、ユーザーを NONE にしてセッションを含めることの確認
TEST(sessionWindowsTest, enumerate_sets_user_none_when_lookup_name_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(
        make_wts_session(1, WTSActive, L"alice", L"HOST", 0)); // [状態] - セッション 1 を用意する。
    cplat_session_info infos[2];
    fill_infos(infos, 2U);           // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;              // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_account_id none_user = {}; // [状態] - 未設定のユーザーを、ゼロ初期化で用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - cplat_account_lookup_name() が "HOST\alice" で 1 回呼び出されること。
    // [Pre-Assert手順] - cplat_account_lookup_name() から CPLAT_ERR_NOT_FOUND を返す。
    EXPECT_CALL(mock_cplat, cplat_account_lookup_name(StrEq("HOST\\alice"), CPLAT_ACCOUNT_KIND_USER, _, _))
        .WillOnce(Return(CPLAT_ERR_NOT_FOUND));

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 2U, &count, nullptr); // [手順] - cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);            // [確認_正常系] - 件数が 1 であること (セッションは含める)。
    // [確認_正常系] - 状態が CPLAT_SESSION_STATE_ACTIVE であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_ACTIVE, infos[0].state);
    // [確認_正常系] - ユーザーが未設定 (kind が NONE) であること。
    EXPECT_EQ(0, std::memcmp(&none_user, &infos[0].user, sizeof(infos[0].user)));
}

// WTSListen のセッションを結果に含めないことの確認
TEST(sessionWindowsTest, enumerate_excludes_listen_session)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(
        make_wts_session(65536, WTSListen, L"", L"", 0)); // [状態] - WTSListen のセッション 65536 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(1, WTSConnected, L"", L"", 0)); // [状態] - WTSConnected のセッション 1 を用意する。
    cplat_session_info infos[4];
    fill_infos(infos, 4U); // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;    // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSListen 以外のセッションの情報は問い合わせてよいこと。
    EXPECT_CALL(mock_wtsapi32, WTSQuerySessionInformationW(_, _, _, _, _, _, _, _)).Times(AnyNumber());
    EXPECT_CALL(mock_wtsapi32, WTSQuerySessionInformationW(_, _, _, _, Eq(static_cast<DWORD>(65536)), _, _, _))
        .Times(0); // [Pre-Assert確認_正常系] - WTSListen のセッションの情報は問い合わせないこと。

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 4U, &count, nullptr); // [手順] - capacity に 4 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);                        // [確認_正常系] - 件数が 1 であること (WTSListen を含まない)。
    EXPECT_STREQ("1", infos[0].session_id.text); // [確認_正常系] - 1 件目の識別子が "1" であること。
    // [確認_正常系] - 1 件目の状態が CPLAT_SESSION_STATE_NO_USER であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_NO_USER, infos[0].state);
    EXPECT_TRUE(is_filled_info(infos[1])); // [確認_正常系] - 2 件目が書き換えられていないこと。
}

// WTSConnected などの状態が OTHER になることの確認
TEST(sessionWindowsTest, enumerate_maps_other_state_to_other)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(
        make_wts_session(1, WTSShadow, L"alice", L"HOST", 0)); // [状態] - WTSShadow のセッション 1 を用意する。
    cplat_session_info infos[2];
    fill_infos(infos, 2U); // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;    // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 2U, &count, nullptr); // [手順] - cplat_session_enumerate() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1U, count);            // [確認_正常系] - 件数が 1 であること。
    // [確認_正常系] - 状態が CPLAT_SESSION_STATE_OTHER であること。
    EXPECT_EQ(CPLAT_SESSION_STATE_OTHER, infos[0].state);
}

// WTSEnumerateSessionsW() が失敗した場合に、結果コードと詳細を報告することの確認
TEST(sessionWindowsTest, enumerate_reports_error_when_wts_enumerate_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    cplat_session_info infos[2];
    fill_infos(infos, 2U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret = cplat_internal_result_from_windows_error(
        ERROR_ACCESS_DENIED); // [状態] - ERROR_ACCESS_DENIED の既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSEnumerateSessionsW() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSEnumerateSessionsW() から FALSE を返す。
    EXPECT_CALL(mock_wtsapi32, WTSEnumerateSessionsW(_, _, _, _, _, _, _, _)).WillOnce(fake_wts_enumerate_fails);
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));

    // Act
    int actual_ret =
        cplat_session_enumerate(infos, 2U, &count, &detail); // [手順] - cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が ERROR_ACCESS_DENIED の既定の対応の結果コードであること。
    EXPECT_EQ(expected_ret, actual_ret);
    EXPECT_EQ(99U, count);                 // [確認_異常系] - 件数が書き換えられていないこと。
    EXPECT_TRUE(is_filled_info(infos[0])); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(0, g_free_count);            // [確認_異常系] - WTSFreeMemory() が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが expected_ret であること。
    // [確認_異常系] - 詳細の値が ERROR_ACCESS_DENIED であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_ACCESS_DENIED), detail.code);
}

// capacity が足りない場合に capacity 件を格納して BUFFER_TOO_SMALL を返し、総数を返し、OS の領域を解放することの確認
TEST(sessionWindowsTest, enumerate_returns_buffer_too_small_and_total_count)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(
        make_wts_session(1, WTSActive, L"", L"", 0)); // [状態] - ユーザー名が空のセッション 1 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(2, WTSDisconnected, L"", L"", 0)); // [状態] - ユーザー名が空のセッション 2 を用意する。
    g_wts_sessions.push_back(
        make_wts_session(3, WTSDisconnected, L"", L"", 0)); // [状態] - ユーザー名が空のセッション 3 を用意する。
    cplat_session_info infos[4];
    fill_infos(infos, 4U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        infos, 2U, &count, &detail); // [手順] - capacity に 2 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ(3U, count);                        // [確認_異常系] - 件数が総数の 3 であること。
    EXPECT_STREQ("1", infos[0].session_id.text); // [確認_異常系] - 1 件目の識別子が "1" であること。
    EXPECT_STREQ("2", infos[1].session_id.text); // [確認_異常系] - 2 件目の識別子が "2" であること。
    EXPECT_TRUE(is_filled_info(infos[2]));       // [確認_異常系] - 3 件目が書き換えられていないこと。
    // [確認_異常系] - WTSFreeMemory() の呼び出しが 5 回であること (情報を組み立てた 2 件が各 2 回、配列が 1 回)。
    EXPECT_EQ(5, g_free_count);
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// capacity が 0 で sessions_out が NULL の場合に、総数だけを返すことの確認
TEST(sessionWindowsTest, enumerate_returns_total_count_when_capacity_is_zero_and_sessions_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    g_wts_sessions.clear();
    g_wts_sessions.push_back(make_wts_session(1, WTSActive, L"", L"", 0));       // [状態] - セッション 1 を用意する。
    g_wts_sessions.push_back(make_wts_session(2, WTSDisconnected, L"", L"", 0)); // [状態] - セッション 2 を用意する。
    size_t count = 99U; // [状態] - 件数へ、書き換わったことが分かる値を入れる。

    // Act
    int actual_ret = cplat_session_enumerate(
        nullptr, 0U, &count,
        nullptr); // [手順] - sessions_out に NULL、capacity に 0 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_BUFFER_TOO_SMALL であること。
    EXPECT_EQ(CPLAT_ERR_BUFFER_TOO_SMALL, actual_ret);
    EXPECT_EQ(2U, count);       // [確認_異常系] - 件数が総数の 2 であること。
    EXPECT_EQ(1, g_free_count); // [確認_異常系] - WTSFreeMemory() の呼び出しが 1 回 (配列だけ) であること。
}

// 引数が不正な場合に INVALID_ARGUMENT を返し、WTS の関数を呼ばないことの確認
TEST(sessionWindowsTest, enumerate_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;   // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32; // [状態] - wtsapi32 の mock を用意する。
    NiceMock<Mock_cplat> mock_cplat;       // [状態] - cplat の mock を用意する。
    install_fake_wts(mock_wtsapi32);       // [状態] - WTS の mock を、偽のセッションを返す動作にする。
    cplat_session_info infos[2];
    fill_infos(infos, 2U);                    // [状態] - 出力先を、識別できる値で埋めて用意する。
    size_t count = 99U;                       // [状態] - 件数へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSEnumerateSessionsW() が呼び出されないこと。
    EXPECT_CALL(mock_wtsapi32, WTSEnumerateSessionsW(_, _, _, _, _, _, _, _)).Times(0);

    // Act
    int null_count_ret = cplat_session_enumerate(
        infos, 2U, nullptr, &detail); // [手順] - count_out に NULL を指定して cplat_session_enumerate() を呼び出す。
    int null_sessions_ret = cplat_session_enumerate(
        nullptr, 1U, &count,
        nullptr); // [手順] - sessions_out に NULL、capacity に 1 を指定して cplat_session_enumerate() を呼び出す。

    // Assert
    // [確認_異常系] - count_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_count_ret);
    // [確認_異常系] - sessions_out が NULL で capacity が 1 の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_sessions_ret);
    EXPECT_TRUE(is_filled_info(infos[0])); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(99U, count);                 // [確認_異常系] - 件数が書き換えられていないこと。
}

// アクティブなコンソールのセッションを 10 進の文字列で取得できることの確認
TEST(sessionWindowsTest, get_active_console_returns_decimal_session_number)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;      // [状態] - windows の mock を用意する。
    cplat_session_id id = make_filled_id();   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_session_id expected = make_id("2"); // [状態] - 期待する識別子を作る。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSGetActiveConsoleSessionId() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSGetActiveConsoleSessionId() から 2 を返す。
    EXPECT_CALL(mock_windows, WTSGetActiveConsoleSessionId(_, _, _)).WillOnce(Return(static_cast<DWORD>(2)));

    // Act
    int actual_ret =
        cplat_session_get_active_console(&id, &detail); // [手順] - cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(0, std::memcmp(&expected, &id, sizeof(id))); // [確認_正常系] - id が "2" で、残りが 0 であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_正常系] - 詳細の値が 0 であること。
}

// 10 桁のセッション番号と 0 を取得できることの確認
TEST(sessionWindowsTest, get_active_console_returns_zero_and_ten_digit_numbers)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;          // [状態] - windows の mock を用意する。
    cplat_session_id zero_id = make_filled_id();  // [状態] - 0 の出力先を、識別できる値で埋めて用意する。
    cplat_session_id large_id = make_filled_id(); // [状態] - 大きい番号の出力先を、識別できる値で埋めて用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSGetActiveConsoleSessionId() が 2 回呼び出されること。
    // [Pre-Assert手順] - WTSGetActiveConsoleSessionId() から 0、4294967294 の順に返す。
    EXPECT_CALL(mock_windows, WTSGetActiveConsoleSessionId(_, _, _))
        .WillOnce(Return(static_cast<DWORD>(0)))
        .WillOnce(Return(static_cast<DWORD>(4294967294UL)));

    // Act
    int zero_ret = cplat_session_get_active_console(
        &zero_id, nullptr); // [手順] - 1 回目の cplat_session_get_active_console() を呼び出す。
    int large_ret = cplat_session_get_active_console(
        &large_id, nullptr); // [手順] - 2 回目の cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_OK, zero_ret);             // [確認_正常系] - 1 回目の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("0", zero_id.text);           // [確認_正常系] - 1 回目の識別子が "0" であること。
    EXPECT_EQ(CPLAT_OK, large_ret);            // [確認_正常系] - 2 回目の戻り値が CPLAT_OK であること。
    EXPECT_STREQ("4294967294", large_id.text); // [確認_正常系] - 2 回目の識別子が "4294967294" であること。
}

// アクティブなコンソールのセッションがない (0xFFFFFFFF) 場合に NOT_FOUND を返すことの確認
TEST(sessionWindowsTest, get_active_console_returns_not_found_when_no_active_session)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;      // [状態] - windows の mock を用意する。
    cplat_session_id id = make_filled_id();   // [状態] - 出力先を、識別できる値で埋めて用意する。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSGetActiveConsoleSessionId() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSGetActiveConsoleSessionId() から 0xFFFFFFFF を返す。
    EXPECT_CALL(mock_windows, WTSGetActiveConsoleSessionId(_, _, _)).WillOnce(Return(kNoActiveSession));

    // Act
    int actual_ret =
        cplat_session_get_active_console(&id, &detail); // [手順] - cplat_session_get_active_console() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_TRUE(is_filled_id(id));              // [確認_異常系] - 出力先が書き換えられていないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
    EXPECT_EQ(0UL, detail.code);        // [確認_異常系] - 詳細の値が 0 であること。
}

// 出力先が NULL の場合に INVALID_ARGUMENT を返すことの確認
TEST(sessionWindowsTest, get_active_console_returns_invalid_argument_when_output_is_null)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows; // [状態] - windows の mock を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSGetActiveConsoleSessionId() が呼び出されないこと。
    EXPECT_CALL(mock_windows, WTSGetActiveConsoleSessionId(_, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_get_active_console(
        nullptr, nullptr); // [手順] - session_id_out に NULL を指定して cplat_session_get_active_console() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, actual_ret);
}

// Limited の種類のトークンを、LIMITED の指定でそのまま返すことの確認
TEST(sessionWindowsTest, token_open_user_limited_type_returns_original_when_limited)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type =
        TokenElevationTypeLimited; // [状態] - ユーザーのトークンの種類を TokenElevationTypeLimited にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kQueriedToken, g_adopt.handle);     // [確認_正常系] - 代役へ渡るハンドルが kQueriedToken であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// Limited の種類のトークンを、ELEVATED の指定で昇格版の主トークンにして返すことの確認
TEST(sessionWindowsTest, token_open_user_limited_type_returns_primary_of_linked_when_elevated)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type =
        TokenElevationTypeLimited; // [状態] - ユーザーのトークンの種類を TokenElevationTypeLimited にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - 昇格版のトークンを指定して、DuplicateTokenEx() が主トークンで 1 回呼び出されること。
    EXPECT_CALL(mock_windows, DuplicateTokenEx(_, _, _, Eq(kLinkedToken), _, _, SecurityImpersonation, TokenPrimary, _))
        .Times(1);
    // [Pre-Assert確認_正常系] - 昇格版のトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLinkedToken))).Times(1);
    // [Pre-Assert確認_正常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret = cplat_session_windows_token_open_elevated(
        &session_id, &token, &detail); // [手順] - cplat_session_windows_token_open_elevated() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kPrimaryToken, g_adopt.handle);     // [確認_正常系] - 代役へ渡るハンドルが kPrimaryToken であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// Full の種類のトークンを、LIMITED の指定でそのまま返すことの確認
TEST(sessionWindowsTest, token_open_user_full_type_returns_original_when_limited)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail();  // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type = TokenElevationTypeFull; // [状態] - ユーザーのトークンの種類を TokenElevationTypeFull にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kQueriedToken, g_adopt.handle);     // [確認_正常系] - 代役へ渡るハンドルが kQueriedToken であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// Full の種類のトークンを、ELEVATED の指定でそのまま返すことの確認
TEST(sessionWindowsTest, token_open_user_full_type_returns_original_when_elevated)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail();  // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type = TokenElevationTypeFull; // [状態] - ユーザーのトークンの種類を TokenElevationTypeFull にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_windows_token_open_elevated(
        &session_id, &token, &detail); // [手順] - cplat_session_windows_token_open_elevated() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kQueriedToken, g_adopt.handle);     // [確認_正常系] - 代役へ渡るハンドルが kQueriedToken であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// Default の種類のトークンを、LIMITED の指定でそのまま返すことの確認
TEST(sessionWindowsTest, token_open_user_default_type_returns_original_when_limited)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type =
        TokenElevationTypeDefault; // [状態] - ユーザーのトークンの種類を TokenElevationTypeDefault にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kQueriedToken, g_adopt.handle);     // [確認_正常系] - 代役へ渡るハンドルが kQueriedToken であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// Default の種類のトークンを、ELEVATED の指定で NOT_FOUND とし、ハンドルを閉じることの確認
TEST(sessionWindowsTest, token_open_user_default_type_returns_not_found_when_elevated)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type =
        TokenElevationTypeDefault; // [状態] - ユーザーのトークンの種類を TokenElevationTypeDefault にする。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);
    // [Pre-Assert確認_正常系] - TokenLinkedToken 以外の情報は問い合わせてよいこと。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, _, _, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_異常系] - TokenLinkedToken の問い合わせが行われないこと。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, _, TokenLinkedToken, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_windows_token_open_elevated(
        &session_id, &token, &detail); // [手順] - cplat_session_windows_token_open_elevated() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);                // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// WTSQueryUserToken() が ERROR_NO_TOKEN で失敗した場合に NOT_FOUND を返すことの確認
TEST(sessionWindowsTest, token_open_user_returns_not_found_when_no_token)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSQueryUserToken() から FALSE を返す。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NO_TOKEN を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NO_TOKEN)));
    // [Pre-Assert確認_異常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);                // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NO_TOKEN であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NO_TOKEN), detail.code);
}

// WTSQueryUserToken() が ERROR_CTX_WINSTATION_NOT_FOUND で失敗した場合に NOT_FOUND を返すことの確認
TEST(sessionWindowsTest, token_open_user_returns_not_found_when_winstation_not_found)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSQueryUserToken() から FALSE を返す。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_CTX_WINSTATION_NOT_FOUND を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _))
        .WillOnce(Return(static_cast<DWORD>(ERROR_CTX_WINSTATION_NOT_FOUND)));
    // [Pre-Assert確認_異常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);                // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_CTX_WINSTATION_NOT_FOUND であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_CTX_WINSTATION_NOT_FOUND), detail.code);
}

// WTSQueryUserToken() が ERROR_PRIVILEGE_NOT_HELD で失敗した場合に既定の対応の結果コードを返すことの確認
TEST(sessionWindowsTest, token_open_user_returns_default_mapping_when_privilege_not_held)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_PRIVILEGE_NOT_HELD); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSQueryUserToken() から FALSE を返す。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_PRIVILEGE_NOT_HELD を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_PRIVILEGE_NOT_HELD)));
    // [Pre-Assert確認_異常系] - どのハンドルも閉じないこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(0);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が 既定の対応の結果コード であること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);         // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(expected_ret, detail.result); // [確認_異常系] - 詳細の結果コードが 既定の対応の結果コード であること。
    // [確認_異常系] - 詳細の値が ERROR_PRIVILEGE_NOT_HELD であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_PRIVILEGE_NOT_HELD), detail.code);
}

// TokenElevationType の取得に失敗した場合に、ハンドルを閉じて既定の対応の結果コードを返すことの確認
TEST(sessionWindowsTest, token_open_user_closes_handle_when_get_elevation_type_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - TokenElevationType の GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, Eq(kQueriedToken), TokenElevationType, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret = cplat_session_windows_token_open_elevated(
        &session_id, &token, &detail); // [手順] - cplat_session_windows_token_open_elevated() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);         // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
}

// DuplicateTokenEx() に失敗した場合に、昇格版とユーザーのトークンのハンドルを閉じることの確認
TEST(sessionWindowsTest, token_open_user_closes_both_handles_when_duplicate_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_elevation_type =
        TokenElevationTypeLimited; // [状態] - ユーザーのトークンの種類を TokenElevationTypeLimited にする。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - DuplicateTokenEx() が昇格版のトークンを指定して 1 回呼び出されること。
    // [Pre-Assert手順] - DuplicateTokenEx() から FALSE を返す。
    EXPECT_CALL(mock_windows, DuplicateTokenEx(_, _, _, Eq(kLinkedToken), _, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - 昇格版のトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLinkedToken))).Times(1);
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret = cplat_session_windows_token_open_elevated(
        &session_id, &token, &detail); // [手順] - cplat_session_windows_token_open_elevated() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);         // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
}

// トークンを作る内部関数が失敗した場合に、ハンドルを閉じることの確認
TEST(sessionWindowsTest, token_open_user_closes_handle_when_adopt_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_adopt.result = CPLAT_ERR_OUT_OF_MEMORY; // [状態] - トークンを作る代役を CPLAT_ERR_OUT_OF_MEMORY で失敗させる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret = cplat_session_token_open_user(&session_id, &token,
                                                   &detail); // [手順] - cplat_session_token_open_user() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, token);                      // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(1, g_adopt.calls);                    // [確認_異常系] - トークンを作る代役が 1 回呼び出されること。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_異常系] - 詳細の結果コードが CPLAT_OK であること。
}

// token_logon が、ユーザーのトークンのログオン SID を指定してログオンし、セッション番号を設定したトークンを返すことの確認
TEST(sessionWindowsTest, token_logon_returns_session_bound_token)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - TokenLogonSid の GetTokenInformation() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, Eq(kQueriedToken), TokenLogonSid, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_logon(&session_id, "HOST\\alice", "secret", &token,
                                          &detail); // [手順] - cplat_session_windows_token_logon() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kLogonToken, g_adopt.handle);       // [確認_正常系] - 代役へ渡るハンドルがログオンで得たものであること。
    EXPECT_EQ(1, g_set_session_calls);            // [確認_正常系] - TokenSessionId が 1 回設定されること。
    EXPECT_EQ(2UL, g_set_session_number);         // [確認_正常系] - 設定されたセッション番号が 2 であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    EXPECT_EQ(1, g_logon_password.calls); // [確認_正常系] - パスワードによるログオンの代役が 1 回呼び出されること。
    EXPECT_EQ("HOST\\alice", g_logon_password.name); // [確認_正常系] - 代役へ渡る名前が "HOST\\alice" であること。
    EXPECT_EQ("secret", g_logon_password.password);  // [確認_正常系] - 代役へ渡るパスワードが "secret" であること。
    // [確認_正常系] - 代役へ渡るログオン SID が TokenLogonSid の SID であること。
    EXPECT_EQ(expected_logon_sid(), g_logon_password.logon_sid);
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// token_from_id が、ユーザーのトークンのログオン SID を指定して S4U ログオンし、セッション番号を設定したトークンを返すことの確認
TEST(sessionWindowsTest, token_from_id_returns_session_bound_token)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 2 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(2U)), _)).Times(1);
    // [Pre-Assert確認_正常系] - TokenLogonSid の GetTokenInformation() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, Eq(kQueriedToken), TokenLogonSid, _, _, _)).Times(1);
    // [Pre-Assert確認_正常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            &detail); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);              // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_EQ(&g_adopt.token, token);             // [確認_正常系] - 代役が返したトークンが出力されること。
    EXPECT_EQ(1, g_adopt.calls);                  // [確認_正常系] - トークンを作る代役が 1 回呼び出されること。
    EXPECT_EQ(kLogonToken, g_adopt.handle);       // [確認_正常系] - 代役へ渡るハンドルがログオンで得たものであること。
    EXPECT_EQ(1, g_set_session_calls);            // [確認_正常系] - TokenSessionId が 1 回設定されること。
    EXPECT_EQ(2UL, g_set_session_number);         // [確認_正常系] - 設定されたセッション番号が 2 であること。
    EXPECT_NE(0, token->session_bound);           // [確認_正常系] - session_bound が 0 以外であること。
    EXPECT_STREQ("2", token->bound_session.text); // [確認_正常系] - bound_session が "2" であること。
    EXPECT_EQ(1, g_logon_s4u.calls);              // [確認_正常系] - S4U ログオンの代役が 1 回呼び出されること。
    // [確認_正常系] - 代役へ渡る識別子が引数の識別子であること。
    EXPECT_EQ(0, std::memcmp(&user_id, &g_logon_s4u.id, sizeof(user_id)));
    // [確認_正常系] - 代役へ渡るログオン SID が TokenLogonSid の SID であること。
    EXPECT_EQ(expected_logon_sid(), g_logon_s4u.logon_sid);
    // [確認_正常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(CPLAT_OK, detail.result); // [確認_正常系] - 詳細の結果コードが CPLAT_OK であること。
}

// token_from_id が、長さの上限 (10 桁) の識別子 "4294967295" を受け付けることの確認
TEST(sessionWindowsTest, token_from_id_accepts_session_id_of_max_length)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("4294967295"); // [状態] - 10 桁の識別子を用意する。
    cplat_account_token *token = nullptr;                // [状態] - 出力先を用意する。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_正常系] - WTSQueryUserToken() がセッション番号 4294967295 で 1 回呼び出されること。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, Eq(static_cast<ULONG>(4294967295UL)), _)).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            nullptr); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    ASSERT_EQ(CPLAT_OK, actual_ret);                       // [確認_正常系] - 戻り値が CPLAT_OK であること。
    ASSERT_NE(nullptr, token);                             // [確認_正常系] - トークンが出力されること。
    EXPECT_STREQ("4294967295", token->bound_session.text); // [確認_正常系] - bound_session が "4294967295" であること。
}

// token_logon が、TokenLogonSid の取得に失敗した場合に、トークンを閉じてログオンしないことの確認
TEST(sessionWindowsTest, token_logon_closes_handle_when_get_logon_sid_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - TokenLogonSid の GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, Eq(kQueriedToken), TokenLogonSid, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_logon(&session_id, "HOST\\alice", "secret", &token,
                                          &detail); // [手順] - cplat_session_windows_token_logon() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret);  // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);            // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_logon_password.calls); // [確認_異常系] - ログオンの代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
}

// token_logon が、ユーザーのいないセッションで NOT_FOUND を返し、ログオンしないことの確認
TEST(sessionWindowsTest, token_logon_returns_not_found_when_session_has_no_user)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSQueryUserToken() から FALSE を返す。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NO_TOKEN を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NO_TOKEN)));

    // Act
    int actual_ret =
        cplat_session_windows_token_logon(&session_id, "HOST\\alice", "secret", &token,
                                          &detail); // [手順] - cplat_session_windows_token_logon() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_logon_password.calls);       // [確認_異常系] - ログオンの代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NO_TOKEN であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NO_TOKEN), detail.code);
}

// token_logon が、ログオンの失敗の結果と詳細をそのまま返すことの確認
TEST(sessionWindowsTest, token_logon_propagates_failure_of_logon)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_logon_password.result =
        CPLAT_ERR_PERMISSION_DENIED; // [状態] - ログオンの代役を CPLAT_ERR_PERMISSION_DENIED で失敗させる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SetTokenInformation() が呼び出されないこと。
    EXPECT_CALL(mock_windows, SetTokenInformation(_, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_logon(&session_id, "HOST\\alice", "secret", &token,
                                          &detail); // [手順] - cplat_session_windows_token_logon() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(nullptr, token);   // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls); // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 代役が記録した詳細のドメインが保たれること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 代役が記録した詳細の結果コードが保たれること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, detail.result);
}

// token_logon が、SetTokenInformation() に失敗した場合に、ログオンで得たトークンを閉じることの確認
TEST(sessionWindowsTest, token_logon_closes_handle_when_set_session_id_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ログオンで得たトークンへの SetTokenInformation(TokenSessionId) が 1 回呼び出されること。
    // [Pre-Assert手順] - SetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetTokenInformation(_, _, _, Eq(kLogonToken), TokenSessionId, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_正常系] - ログオン SID の取得で使ったトークンなど、ほかのハンドルは閉じてよいこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_異常系] - ログオンで得たトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLogonToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_logon(&session_id, "HOST\\alice", "secret", &token,
                                          &detail); // [手順] - cplat_session_windows_token_logon() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);         // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
}

// token_logon が、トークンを作る内部関数に失敗した場合に、ログオンで得たトークンを閉じることの確認
TEST(sessionWindowsTest, token_logon_closes_handle_when_adopt_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    g_adopt.result = CPLAT_ERR_OUT_OF_MEMORY; // [状態] - トークンを作る代役を CPLAT_ERR_OUT_OF_MEMORY で失敗させる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ログオンで得たトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLogonToken))).Times(1);
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_logon(&session_id, "HOST\\alice", "secret", &token,
                                          &detail); // [手順] - cplat_session_windows_token_logon() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, token);                      // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(1, g_adopt.calls);                    // [確認_異常系] - トークンを作る代役が 1 回呼び出されること。
}

// token_from_id が、TokenLogonSid の取得に失敗した場合に、トークンを閉じてログオンしないことの確認
TEST(sessionWindowsTest, token_from_id_closes_handle_when_get_logon_sid_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - TokenLogonSid の GetTokenInformation() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, GetTokenInformation(_, _, _, Eq(kQueriedToken), TokenLogonSid, _, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            &detail); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_logon_s4u.calls);     // [確認_異常系] - ログオンの代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
}

// token_from_id が、ユーザーのいないセッションで NOT_FOUND を返し、ログオンしないことの確認
TEST(sessionWindowsTest, token_from_id_returns_not_found_when_session_has_no_user)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が 1 回呼び出されること。
    // [Pre-Assert手順] - WTSQueryUserToken() から FALSE を返す。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_NO_TOKEN を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_NO_TOKEN)));

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            &detail); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(nullptr, token);                  // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_logon_s4u.calls);            // [確認_異常系] - ログオンの代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 詳細の結果コードが CPLAT_ERR_NOT_FOUND であること。
    EXPECT_EQ(CPLAT_ERR_NOT_FOUND, detail.result);
    // [確認_異常系] - 詳細の値が ERROR_NO_TOKEN であること。
    EXPECT_EQ(static_cast<unsigned long>(ERROR_NO_TOKEN), detail.code);
}

// token_from_id が、ログオンの失敗の結果と詳細をそのまま返すことの確認
TEST(sessionWindowsTest, token_from_id_propagates_failure_of_logon)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。
    g_logon_s4u.result =
        CPLAT_ERR_PERMISSION_DENIED; // [状態] - ログオンの代役を CPLAT_ERR_PERMISSION_DENIED で失敗させる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - SetTokenInformation() が呼び出されないこと。
    EXPECT_CALL(mock_windows, SetTokenInformation(_, _, _, _, _, _, _)).Times(0);
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            &detail); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    // [確認_異常系] - 戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret);
    EXPECT_EQ(nullptr, token);   // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls); // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 代役が記録した詳細のドメインが保たれること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    // [確認_異常系] - 代役が記録した詳細の結果コードが保たれること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, detail.result);
}

// token_from_id が、SetTokenInformation() に失敗した場合に、ログオンで得たトークンを閉じることの確認
TEST(sessionWindowsTest, token_from_id_closes_handle_when_set_session_id_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。
    const int expected_ret =
        cplat_internal_result_from_windows_error(ERROR_ACCESS_DENIED); // [状態] - 既定の対応の結果コードを求める。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ログオンで得たトークンへの SetTokenInformation(TokenSessionId) が 1 回呼び出されること。
    // [Pre-Assert手順] - SetTokenInformation() から FALSE を返す。
    EXPECT_CALL(mock_windows, SetTokenInformation(_, _, _, Eq(kLogonToken), TokenSessionId, _, _))
        .WillOnce(Return(FALSE));
    // [Pre-Assert確認_異常系] - GetLastError() が 1 回呼び出されること。
    // [Pre-Assert手順] - GetLastError() から ERROR_ACCESS_DENIED を返す。
    EXPECT_CALL(mock_windows, GetLastError(_, _, _)).WillOnce(Return(static_cast<DWORD>(ERROR_ACCESS_DENIED)));
    // [Pre-Assert確認_正常系] - ログオン SID の取得で使ったトークンなど、ほかのハンドルは閉じてよいこと。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, _)).Times(AnyNumber());
    // [Pre-Assert確認_異常系] - ログオンで得たトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLogonToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            &detail); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(expected_ret, actual_ret); // [確認_異常系] - 戻り値が既定の対応の結果コードであること。
    EXPECT_EQ(nullptr, token);           // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(0, g_adopt.calls);         // [確認_異常系] - トークンを作る代役が呼び出されないこと。
    // [確認_異常系] - 詳細のドメインが CPLAT_ERROR_DOMAIN_WINDOWS であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
}

// token_from_id が、トークンを作る内部関数に失敗した場合に、ログオンで得たトークンを閉じることの確認
TEST(sessionWindowsTest, token_from_id_closes_handle_when_adopt_fails)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。
    g_adopt.result = CPLAT_ERR_OUT_OF_MEMORY; // [状態] - トークンを作る代役を CPLAT_ERR_OUT_OF_MEMORY で失敗させる。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - ログオンで得たトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kLogonToken))).Times(1);
    // [Pre-Assert確認_異常系] - ユーザーのトークンのハンドルを閉じる CloseHandle() が 1 回呼び出されること。
    EXPECT_CALL(mock_windows, CloseHandle(_, _, _, Eq(kQueriedToken))).Times(1);

    // Act
    int actual_ret =
        cplat_session_windows_token_from_id(&session_id, &user_id, &token,
                                            &detail); // [手順] - cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    EXPECT_EQ(CPLAT_ERR_OUT_OF_MEMORY, actual_ret); // [確認_異常系] - 戻り値が CPLAT_ERR_OUT_OF_MEMORY であること。
    EXPECT_EQ(nullptr, token);                      // [確認_異常系] - 出力先が NULL になること。
    EXPECT_EQ(1, g_adopt.calls);                    // [確認_異常系] - トークンを作る代役が 1 回呼び出されること。
}

// token_logon の引数が不正な場合に INVALID_ARGUMENT を返し、OS の関数を呼ばず、出力先を書き換えないことの確認
TEST(sessionWindowsTest, token_logon_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_session_id bad_session_id = make_id("c1");     // [状態] - 10 進の数字でない識別子を用意する。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_account_token *const original = token; // [状態] - 出力先の元の値を控える。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が呼び出されないこと。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).Times(0);

    // Act
    int null_session_ret = cplat_session_windows_token_logon(
        nullptr, "HOST\\alice", "secret", &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_windows_token_logon() を呼び出す。
    int bad_session_ret = cplat_session_windows_token_logon(
        &bad_session_id, "HOST\\alice", "secret", &token,
        nullptr); // [手順] - 10 進の数字でない識別子を指定して cplat_session_windows_token_logon() を呼び出す。
    int null_name_ret = cplat_session_windows_token_logon(
        &session_id, nullptr, "secret", &token,
        nullptr); // [手順] - name に NULL を指定して cplat_session_windows_token_logon() を呼び出す。
    int empty_name_ret = cplat_session_windows_token_logon(
        &session_id, "", "secret", &token,
        nullptr); // [手順] - name に空文字を指定して cplat_session_windows_token_logon() を呼び出す。
    int null_password_ret = cplat_session_windows_token_logon(
        &session_id, "HOST\\alice", nullptr, &token,
        nullptr); // [手順] - password に NULL を指定して cplat_session_windows_token_logon() を呼び出す。
    int null_token_ret = cplat_session_windows_token_logon(
        &session_id, "HOST\\alice", "secret", nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_windows_token_logon() を呼び出す。

    // Assert
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_session_ret);
    // [確認_異常系] - 識別子が数字でない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_session_ret);
    // [確認_異常系] - name が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_name_ret);
    // [確認_異常系] - name が空の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_name_ret);
    // [確認_異常系] - password が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_password_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
    EXPECT_EQ(original, token); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// token_from_id の引数が不正な場合に INVALID_ARGUMENT を返し、OS の関数を呼ばず、出力先を書き換えないことの確認
TEST(sessionWindowsTest, token_from_id_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    NiceMock<Mock_windows> mock_windows;                 // [状態] - windows の mock を用意する。
    NiceMock<Mock_wtsapi32> mock_wtsapi32;               // [状態] - wtsapi32 の mock を用意する。
    install_fake_token_api(mock_windows, mock_wtsapi32); // [状態] - OS の関数の mock を、成功する動作にする。
    cplat_session_id session_id = make_id("2");          // [状態] - セッション 2 の識別子を用意する。
    cplat_session_id bad_session_id = make_id("c1");     // [状態] - 10 進の数字でない識別子を用意する。
    cplat_account_id user_id =
        make_sid_id(kDomainUserSid, sizeof(kDomainUserSid)); // [状態] - ユーザーの識別子を用意する。
    cplat_account_id group_id = user_id;                     // [状態] - ユーザーの識別子を複製する。
    group_id.kind = CPLAT_ACCOUNT_KIND_GROUP;                // [状態] - 種別を GROUP にする。
    cplat_account_token *token = reinterpret_cast<cplat_account_token *>(static_cast<uintptr_t>(0x10U));
    // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_account_token *const original = token; // [状態] - 出力先の元の値を控える。

    // Pre-Assert
    // [Pre-Assert確認_異常系] - WTSQueryUserToken() が呼び出されないこと。
    EXPECT_CALL(mock_wtsapi32, WTSQueryUserToken(_, _, _, _, _)).Times(0);

    // Act
    int null_session_ret = cplat_session_windows_token_from_id(
        nullptr, &user_id, &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_windows_token_from_id() を呼び出す。
    int bad_session_ret = cplat_session_windows_token_from_id(
        &bad_session_id, &user_id, &token,
        nullptr); // [手順] - 10 進の数字でない識別子を指定して cplat_session_windows_token_from_id() を呼び出す。
    int null_id_ret = cplat_session_windows_token_from_id(
        &session_id, nullptr, &token,
        nullptr); // [手順] - id に NULL を指定して cplat_session_windows_token_from_id() を呼び出す。
    int group_ret = cplat_session_windows_token_from_id(
        &session_id, &group_id, &token,
        nullptr); // [手順] - 種別が GROUP の識別子を指定して cplat_session_windows_token_from_id() を呼び出す。
    int null_token_ret = cplat_session_windows_token_from_id(
        &session_id, &user_id, nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_windows_token_from_id() を呼び出す。

    // Assert
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_session_ret);
    // [確認_異常系] - 識別子が数字でない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_session_ret);
    // [確認_異常系] - id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_id_ret);
    // [確認_異常系] - 種別が GROUP の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, group_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
    EXPECT_EQ(original, token); // [確認_異常系] - 出力先が書き換えられていないこと。
}

// token_open_user が、OS の形式でないセッション識別子で INVALID_ARGUMENT を返すことの確認
TEST(sessionWindowsTest, token_open_user_returns_invalid_argument_when_session_id_is_not_os_format)
{
    // Arrange
    cplat_session_id alpha_id = make_id("c1");         // [状態] - 10 進の数字でない識別子を用意する。
    cplat_session_id long_id = make_id("12345678901"); // [状態] - 11 桁の識別子を用意する。
    cplat_session_id over_id = make_id("4294967296");  // [状態] - UINT32_MAX を超える識別子を用意する。
    cplat_session_id empty_id = {};                    // [状態] - 空の識別子を用意する。
    cplat_account_token *token = nullptr;              // [状態] - 出力先を用意する。

    // Act
    int alpha_ret = cplat_session_token_open_user(
        &alpha_id, &token, nullptr); // [手順] - "c1" を指定して cplat_session_token_open_user() を呼び出す。
    int long_ret = cplat_session_token_open_user(
        &long_id, &token, nullptr); // [手順] - 11 桁の識別子を指定して cplat_session_token_open_user() を呼び出す。
    int over_ret = cplat_session_token_open_user(
        &over_id, &token, nullptr); // [手順] - "4294967296" を指定して cplat_session_token_open_user() を呼び出す。
    int empty_ret = cplat_session_token_open_user(
        &empty_id, &token, nullptr); // [手順] - 空の識別子を指定して cplat_session_token_open_user() を呼び出す。
    int null_ret = cplat_session_token_open_user(
        nullptr, &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_token_open_user() を呼び出す。
    int null_token_ret = cplat_session_token_open_user(
        &alpha_id, nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_token_open_user() を呼び出す。

    // Assert
    // [確認_異常系] - 数字以外の識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, alpha_ret);
    // [確認_異常系] - 11 桁の識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, long_ret);
    // [確認_異常系] - UINT32_MAX を超える識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_ret);
    // [確認_異常系] - 空の識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_ret);
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
}

// token_open_elevated が、無効なセッション識別子や NULL の出力先で INVALID_ARGUMENT を返すことの確認
TEST(sessionWindowsTest, token_open_elevated_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    cplat_session_id valid_id = make_id("2");          // [状態] - 有効なセッション識別子を用意する。
    cplat_session_id alpha_id = make_id("c1");         // [状態] - 10 進の数字でない識別子を用意する。
    cplat_session_id long_id = make_id("12345678901"); // [状態] - 11 桁の識別子を用意する。
    cplat_session_id over_id = make_id("4294967296");  // [状態] - UINT32_MAX を超える識別子を用意する。
    cplat_session_id empty_id = {};                    // [状態] - 空の識別子を用意する。
    cplat_account_token *token = nullptr;              // [状態] - 出力先を用意する。

    // Act
    int alpha_ret = cplat_session_windows_token_open_elevated(
        &alpha_id, &token,
        nullptr); // [手順] - "c1" を指定して cplat_session_windows_token_open_elevated() を呼び出す。
    int long_ret = cplat_session_windows_token_open_elevated(
        &long_id, &token,
        nullptr); // [手順] - 11 桁の識別子を指定して cplat_session_windows_token_open_elevated() を呼び出す。
    int over_ret = cplat_session_windows_token_open_elevated(
        &over_id, &token,
        nullptr); // [手順] - "4294967296" を指定して cplat_session_windows_token_open_elevated() を呼び出す。
    int empty_ret = cplat_session_windows_token_open_elevated(
        &empty_id, &token,
        nullptr); // [手順] - 空の識別子を指定して cplat_session_windows_token_open_elevated() を呼び出す。
    int null_ret = cplat_session_windows_token_open_elevated(
        nullptr, &token,
        nullptr); // [手順] - session_id に NULL を指定して cplat_session_windows_token_open_elevated() を呼び出す。
    int null_token_ret = cplat_session_windows_token_open_elevated(
        &valid_id, nullptr,
        nullptr); // [手順] - token_out に NULL を指定して cplat_session_windows_token_open_elevated() を呼び出す。

    // Assert
    // [確認_異常系] - 数字以外の識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, alpha_ret);
    // [確認_異常系] - 11 桁の識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, long_ret);
    // [確認_異常系] - UINT32_MAX を超える識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, over_ret);
    // [確認_異常系] - 空の識別子の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, empty_ret);
    // [確認_異常系] - session_id が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_ret);
    // [確認_異常系] - token_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
}

// process_start が、launch の各項目と options->process を内部関数へ渡し、プロセスと結果コードを伝えることの確認
TEST(sessionWindowsTest, process_start_passes_launch_and_returns_process_when_succeeds)
{
    // Arrange
    reset_launch_record();                             // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token = make_bound_token("2"); // [状態] - セッション 2 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    options.process.working_directory = "C:\\Temp"; // [状態] - options->process が渡ることを見分ける値を設定する。
    cplat_process *process = kDirtyProcess;         // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail();       // [状態] - 詳細へ、書き換わったことが分かる値を入れる。

    // Act
    // [手順] - cplat_session_process_start() を呼び出す。
    int actual_ret = cplat_session_process_start(&options, &process, nullptr, &detail);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);               // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);                  // [確認_正常系] - 代役が 1 回呼び出されること。
    EXPECT_EQ(0, g_launch.launch_is_null);         // [確認_正常系] - 代役へ launch が渡ること。
    EXPECT_EQ(&options.process, g_launch.options); // [確認_正常系] - 代役へ options->process が渡ること。
    // [確認_正常系] - launch.token がオプションのトークンであること。
    EXPECT_EQ(static_cast<const cplat_account_token *>(&token), g_launch.launch.token);
    // [確認_正常系] - launch.load_user_environment が 1 であること。
    EXPECT_EQ(1, g_launch.launch.load_user_environment);
    EXPECT_EQ(nullptr, g_launch.launch.session_env);   // [確認_正常系] - launch.session_env が NULL であること。
    EXPECT_EQ(nullptr, g_launch.process_out_on_entry); // [確認_正常系] - 代役の呼び出し時点で出力先が NULL であること。
    EXPECT_EQ(kFakeProcess, process);                  // [確認_正常系] - 出力先が代役の返したプロセスであること。
    // [確認_正常系] - 詳細のドメインが代役の設定した値であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_WINDOWS, detail.domain);
    EXPECT_EQ(7UL, detail.code); // [確認_正常系] - 詳細のコードが代役の設定した値であること。
}

// desktop が NULL の場合に launch.desktop が "winsta0\default" になることの確認
TEST(sessionWindowsTest, process_start_uses_default_desktop_when_desktop_is_null)
{
    // Arrange
    reset_launch_record();                             // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token = make_bound_token("2"); // [状態] - セッション 2 向けのトークンを用意する。
    cplat_session_process_options options =
        make_valid_options(&token);   // [状態] - desktop が NULL の起動オプションを用意する。
    cplat_process *process = nullptr; // [状態] - 出力先を用意する。

    // Act
    // [手順] - cplat_session_process_start() を呼び出す。
    int actual_ret = cplat_session_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);                // [確認_正常系] - 代役が 1 回呼び出されること。
    ASSERT_NE(nullptr, g_launch.launch.desktop); // [確認_正常系] - launch.desktop が NULL でないこと。
    // [確認_正常系] - launch.desktop が winsta0\default であること。
    EXPECT_STREQ("winsta0\\default", g_launch.launch.desktop);
}

// desktop を指定した場合に、その値が launch.desktop として渡ることの確認
TEST(sessionWindowsTest, process_start_passes_desktop_when_desktop_is_specified)
{
    // Arrange
    reset_launch_record();                             // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token = make_bound_token("2"); // [状態] - セッション 2 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    options.desktop = "winsta0\\winlogon";                              // [状態] - desktop を指定する。
    cplat_process *process = nullptr;                                   // [状態] - 出力先を用意する。

    // Act
    // [手順] - cplat_session_process_start() を呼び出す。
    int actual_ret = cplat_session_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret);             // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);                // [確認_正常系] - 代役が 1 回呼び出されること。
    ASSERT_NE(nullptr, g_launch.launch.desktop); // [確認_正常系] - launch.desktop が NULL でないこと。
    // [確認_正常系] - launch.desktop が指定した値であること。
    EXPECT_STREQ("winsta0\\winlogon", g_launch.launch.desktop);
}

// NO_USER_ENVIRONMENT の指定で、launch.load_user_environment が 0 になることの確認
TEST(sessionWindowsTest, process_start_disables_user_environment_when_flag_is_set)
{
    // Arrange
    reset_launch_record();                             // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token = make_bound_token("2"); // [状態] - セッション 2 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    options.flags = CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT;     // [状態] - NO_USER_ENVIRONMENT を指定する。
    cplat_process *process = nullptr;                                   // [状態] - 出力先を用意する。

    // Act
    // [手順] - cplat_session_process_start() を呼び出す。
    int actual_ret = cplat_session_process_start(&options, &process, nullptr, nullptr);

    // Assert
    EXPECT_EQ(CPLAT_OK, actual_ret); // [確認_正常系] - 戻り値が CPLAT_OK であること。
    EXPECT_EQ(1, g_launch.calls);    // [確認_正常系] - 代役が 1 回呼び出されること。
    // [確認_正常系] - launch.load_user_environment が 0 であること。
    EXPECT_EQ(0, g_launch.launch.load_user_environment);
    // [確認_正常系] - launch.token がオプションのトークンであること。
    EXPECT_EQ(static_cast<const cplat_account_token *>(&token), g_launch.launch.token);
}

// 内部関数の失敗の結果コードと詳細が、そのまま伝わり、出力先が NULL のままであることの確認
TEST(sessionWindowsTest, process_start_propagates_failure_of_launch)
{
    // Arrange
    reset_launch_record();                             // [状態] - 内部関数の代役の記録を初期化する。
    g_launch.result = CPLAT_ERR_PERMISSION_DENIED;     // [状態] - 代役が CPLAT_ERR_PERMISSION_DENIED を返すようにする。
    cplat_account_token token = make_bound_token("2"); // [状態] - セッション 2 向けのトークンを用意する。
    cplat_session_process_options options = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    cplat_process *process = kDirtyProcess;   // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    // [状態] - 段階へ、書き換わったことが分かる値を入れる。
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;

    // Act
    // [手順] - cplat_session_process_start() を呼び出す。
    int actual_ret = cplat_session_process_start(&options, &process, &stage, &detail);

    // Assert
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, actual_ret); // [確認_異常系] - 戻り値が代役の結果コードであること。
    EXPECT_EQ(1, g_launch.calls);                       // [確認_異常系] - 代役が 1 回呼び出されること。
    // [確認_異常系] - 段階が代役の設定した値であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_EXECUTE, stage);
    EXPECT_EQ(nullptr, process); // [確認_異常系] - 出力先が NULL であること。
    // [確認_異常系] - 詳細の結果コードが代役の設定した値であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, detail.result);
}

// process_start の引数が不正な場合に INVALID_ARGUMENT を返し、出力先を書き換えず、代役を呼ばないことの確認
TEST(sessionWindowsTest, process_start_returns_invalid_argument_when_arguments_are_invalid)
{
    // Arrange
    reset_launch_record();                             // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token token = make_bound_token("2"); // [状態] - セッション 2 向けのトークンを用意する。
    cplat_session_process_options valid = make_valid_options(&token); // [状態] - 検証を通る起動オプションを用意する。
    cplat_session_process_options null_token = valid; // [状態] - token を NULL にした起動オプションを用意する。
    null_token.token = nullptr;
    cplat_session_process_options bad_pad = valid; // [状態] - pad を 1 にした起動オプションを用意する。
    bad_pad.pad = 1U;
    cplat_session_process_options bad_flags = valid; // [状態] - 未定義のビットを立てた起動オプションを用意する。
    bad_flags.flags = 0x00000002U;
    cplat_session_process_options bad_session =
        valid; // [状態] - セッション識別子が OS の形式でない起動オプションを用意する。
    bad_session.session_id = make_id("c1");
    cplat_session_process_options has_identity_token =
        valid; // [状態] - process.identity.token を非 NULL にした起動オプションを用意する。
    has_identity_token.process.identity.token = &token;
    cplat_session_process_options has_identity_flags =
        valid; // [状態] - process.identity.flags を非ゼロにした起動オプションを用意する。
    has_identity_flags.process.identity.flags = CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT;
    cplat_session_process_options has_identity_pad =
        valid; // [状態] - process.identity.pad を非ゼロにした起動オプションを用意する。
    has_identity_pad.process.identity.pad = 1U;
    cplat_process *process = kDirtyProcess; // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    // [状態] - 段階へ、書き換わったことが分かる値を入れる。
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;

    // Act
    // [手順] - options に NULL を指定して cplat_session_process_start() を呼び出す。
    int null_options_ret = cplat_session_process_start(nullptr, &process, &stage, nullptr);
    // [手順] - process_out に NULL を指定して cplat_session_process_start() を呼び出す。
    int null_process_ret = cplat_session_process_start(&valid, nullptr, nullptr, nullptr);
    // [手順] - token が NULL の起動オプションで cplat_session_process_start() を呼び出す。
    int null_token_ret = cplat_session_process_start(&null_token, &process, nullptr, nullptr);
    // [手順] - pad が 0 でない起動オプションで cplat_session_process_start() を呼び出す。
    int bad_pad_ret = cplat_session_process_start(&bad_pad, &process, nullptr, nullptr);
    // [手順] - 未定義のビットがある起動オプションで cplat_session_process_start() を呼び出す。
    int bad_flags_ret = cplat_session_process_start(&bad_flags, &process, nullptr, nullptr);
    // [手順] - セッション識別子が OS の形式でない起動オプションで cplat_session_process_start() を呼び出す。
    int bad_session_ret = cplat_session_process_start(&bad_session, &process, nullptr, nullptr);
    // [手順] - process.identity.token が非 NULL の起動オプションで呼び出す。
    int has_identity_token_ret = cplat_session_process_start(&has_identity_token, &process, nullptr, nullptr);
    // [手順] - process.identity.flags が非ゼロの起動オプションで呼び出す。
    int has_identity_flags_ret = cplat_session_process_start(&has_identity_flags, &process, nullptr, nullptr);
    // [手順] - process.identity.pad が非ゼロの起動オプションで呼び出す。
    int has_identity_pad_ret = cplat_session_process_start(&has_identity_pad, &process, nullptr, nullptr);

    // Assert
    // [確認_異常系] - options が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_options_ret);
    // [確認_異常系] - options が NULL の場合の段階が PREPARE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage);
    // [確認_異常系] - process_out が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_process_ret);
    // [確認_異常系] - token が NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, null_token_ret);
    // [確認_異常系] - pad が 0 でない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_pad_ret);
    // [確認_異常系] - flags に未定義のビットがある場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_flags_ret);
    // [確認_異常系] - セッション識別子が OS の形式でない場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, bad_session_ret);
    // [確認_異常系] - process.identity.token が非 NULL の場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, has_identity_token_ret);
    // [確認_異常系] - process.identity.flags が非ゼロの場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, has_identity_flags_ret);
    // [確認_異常系] - process.identity.pad が非ゼロの場合の戻り値が CPLAT_ERR_INVALID_ARGUMENT であること。
    EXPECT_EQ(CPLAT_ERR_INVALID_ARGUMENT, has_identity_pad_ret);
    EXPECT_EQ(kDirtyProcess, process); // [確認_異常系] - 出力先が書き換えられていないこと。
    EXPECT_EQ(0, g_launch.calls);      // [確認_異常系] - 代役が呼び出されないこと。
}

// セッション向けでないトークンと別のセッション向けのトークンで PERMISSION_DENIED を返し、代役を呼ばないことの確認
TEST(sessionWindowsTest, process_start_returns_permission_denied_when_token_is_not_bound_to_session)
{
    // Arrange
    reset_launch_record(); // [状態] - 内部関数の代役の記録を初期化する。
    cplat_account_token unbound_token =
        {}; // [状態] - セッション向けの印を持たないトークン (cplat_account_token_* で得たもの) を用意する。
    cplat_account_token other_token = make_bound_token("3"); // [状態] - セッション 3 向けのトークンを用意する。
    cplat_session_process_options unbound =
        make_valid_options(&unbound_token); // [状態] - 印のないトークンの起動オプションを用意する。
    cplat_session_process_options other = make_valid_options(
        &other_token); // [状態] - セッション 2 へ、セッション 3 向けのトークンを指定した起動オプションを用意する。
    cplat_process *process = kDirtyProcess;   // [状態] - 出力先へ、書き換わったことが分かる値を入れる。
    cplat_error detail = make_dirty_detail(); // [状態] - 詳細へ、書き換わったことが分かる値を入れる。
    // [状態] - 段階へ、書き換わったことが分かる値を入れる。
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;

    // Act
    // [手順] - 印のないトークンで cplat_session_process_start() を呼び出す。
    int unbound_ret = cplat_session_process_start(&unbound, &process, &stage, &detail);
    cplat_error unbound_detail = detail;
    detail = make_dirty_detail();
    // [手順] - 別のセッション向けのトークンで cplat_session_process_start() を呼び出す。
    int other_ret = cplat_session_process_start(&other, &process, nullptr, &detail);

    // Assert
    // [確認_異常系] - 印のないトークンの場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, unbound_ret);
    // [確認_異常系] - 印のないトークンの場合の段階が PREPARE であること。
    EXPECT_EQ(CPLAT_PROCESS_START_STAGE_PREPARE, stage);
    // [確認_異常系] - 印のないトークンの場合の詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, unbound_detail.domain);
    // [確認_異常系] - 別のセッション向けのトークンの場合の戻り値が CPLAT_ERR_PERMISSION_DENIED であること。
    EXPECT_EQ(CPLAT_ERR_PERMISSION_DENIED, other_ret);
    // [確認_異常系] - 別のセッション向けのトークンの場合の詳細のドメインが CPLAT_ERROR_DOMAIN_NONE であること。
    EXPECT_EQ(CPLAT_ERROR_DOMAIN_NONE, detail.domain);
    EXPECT_EQ(nullptr, process);  // [確認_異常系] - 出力先が NULL であること。
    EXPECT_EQ(0, g_launch.calls); // [確認_異常系] - 代役が呼び出されないこと。
}

#endif /* PLATFORM_WINDOWS */
