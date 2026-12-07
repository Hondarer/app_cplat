#ifndef ACCOUNT_LSA_TEST_SUPPORT_H
#define ACCOUNT_LSA_TEST_SUPPORT_H

#define _HAS_STD_BYTE 0
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <testfw.h>
    #include <mock_cplat.h>
    #include <mock_windows.h>
    #include <mock_ntsecapi.h>

    #include <cstddef>
    #include <cstdint>
    #include <cstring>
    #include <string>
    #include <vector>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error.h>
    #include <cplat/base/result.h>
    #include <cplat/base/result_internal.h>

using testing::_;
using testing::Eq;
using testing::Invoke;
using testing::IsNull;
using testing::NiceMock;
using testing::Return;

/** UNICODE_STRING の内容の記録。 */
struct CapturedString
{
    std::wstring text;     /**< 内容。 */
    USHORT length;         /**< Length (バイト数)。 */
    USHORT maximum_length; /**< MaximumLength (バイト数)。 */
};

/** LsaLogonUser() の mock が受け取った引数の記録。 */
struct LogonCapture
{
    int calls;                        /**< 呼び出し回数。 */
    std::string origin_name;          /**< 発信元の名前。 */
    SECURITY_LOGON_TYPE logon_type;   /**< ログオンの種別。 */
    ULONG package_id;                 /**< 認証パッケージの番号。 */
    ULONG information_size;           /**< 認証情報の大きさ [byte]。 */
    std::vector<uint8_t> information; /**< 認証情報の内容 (呼び出しの時点)。 */
    bool local_groups_is_null;        /**< LocalGroups が NULL なら true。 */
    DWORD group_count;                /**< LocalGroups の要素数。 */
    PSID group_sid;                   /**< LocalGroups の 1 個目の SID。 */
    DWORD group_attributes;           /**< LocalGroups の 1 個目の属性。 */
    std::string source_name;          /**< TOKEN_SOURCE の SourceName。 */
    DWORD source_luid_low;            /**< TOKEN_SOURCE の SourceIdentifier の下位。 */
    int message_type;                 /**< 認証情報の MessageType。 */
    ULONG flags;                      /**< 認証情報の Flags (S4U のみ)。 */
    CapturedString first;             /**< 認証情報の 1 個目の文字列。 */
    CapturedString second;            /**< 認証情報の 2 個目の文字列。 */
    CapturedString third;             /**< 認証情報の 3 個目の文字列 (パスワードのログオンのみ)。 */
    bool is_interactive;              /**< 認証情報が KERB_INTERACTIVE_LOGON なら true。 */
};

/** LSA の呼び出しの記録。 */
struct LsaCapture
{
    std::string process_name; /**< LsaRegisterLogonProcess() が受け取った名前。 */
    std::string package_name; /**< LsaLookupAuthenticationPackage() が受け取った名前。 */
    TOKEN_TYPE token_type;    /**< GetTokenInformation(TokenType) の mock が返す種類。 */
};

/** LsaLogonUser() が返すプロファイルの領域 (偽の値)。 */
extern BYTE g_profile_dummy[4];

/** LsaLogonUser() の mock が受け取った引数の記録。 */
extern LogonCapture g_logon;

/** LSA の呼び出しの記録。 */
extern LsaCapture g_lsa;

/** LookupAccountSidW() の mock が返す名前。 */
extern const wchar_t *g_lookup_name;

/** LookupAccountSidW() の mock が返すドメイン名。 */
extern const wchar_t *g_lookup_domain;

/** GetComputerNameExW() の mock が返すコンピューター名。 */
extern const wchar_t *g_computer_name;

/** cplat_secure_zero() の呼び出しの記録 (消去の時点の内容)。 */
extern std::vector<std::vector<uint8_t>> g_zero_snapshots;

/** cplat_calloc() の呼び出し回数と、失敗させる番号 (1 始まり。0 は失敗なし)。 */
extern int g_calloc_calls;
extern int g_calloc_fail_at;

namespace
{

/** S-1-5-21-1-2-3-1001 の SID。 */
const BYTE kDomainUserSid[] = {1U, 5U, 0U, 0U, 0U, 0U, 0U, 5U, 21U, 0U, 0U,   0U, 1U, 0U,
                               0U, 0U, 2U, 0U, 0U, 0U, 3U, 0U, 0U,  0U, 233U, 3U, 0U, 0U};

/** LsaRegisterLogonProcess() の mock が返す LSA のハンドル (偽の値)。 */
HANDLE const kLsaHandle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x3001U));

/** LsaLogonUser() の mock が返すトークンのハンドル (偽の値)。 */
HANDLE const kLsaToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x3002U));

/** DuplicateTokenEx() の mock が返す主トークンのハンドル (偽の値)。 */
HANDLE const kPrimaryToken = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x3003U));

/** 呼び出し側が用意した、書き換わったことが分かるハンドル。 */
HANDLE const kFilledHandle = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(0x3FFFU));

/** LsaLookupAuthenticationPackage() の mock が返す認証パッケージの番号。 */
constexpr ULONG kPackageId = 7U;

/** AllocateLocallyUniqueId() の mock が返す LUID の下位。 */
constexpr DWORD kLuidLow = 0x1234U;

/** SID のバイト列から、USER の識別子を作る。 */
cplat_account_id make_sid_id(const BYTE *sid, size_t size)
{
    cplat_account_id id = {};

    cplat_internal_account_id_from_sid_bytes(sid, size, CPLAT_ACCOUNT_KIND_USER, &id);

    return id;
}

/** 記録を初期化する。 */
void reset_captures()
{
    g_logon = LogonCapture{};
    g_lsa = LsaCapture{};
    g_lsa.token_type = TokenPrimary;
    g_lookup_name = L"alice";
    g_lookup_domain = L"HOST";
    g_computer_name = L"host";
    g_zero_snapshots.clear();
    g_calloc_calls = 0;
    g_calloc_fail_at = 0;
}

/** UNICODE_STRING の内容を記録する。 */
CapturedString capture_string(const UNICODE_STRING &value)
{
    CapturedString captured;

    captured.text.assign(value.Buffer, value.Length / sizeof(wchar_t));
    captured.length = value.Length;
    captured.maximum_length = value.MaximumLength;

    return captured;
}

/** LsaRegisterLogonProcess() の mock の動作。名前を記録し、LSA のハンドルを設定して成功を返す。 */
NTSTATUS lsa_register_ok(const char *, int, const char *, PLSA_STRING name, PHANDLE lsa, PLSA_OPERATIONAL_MODE mode)
{
    g_lsa.process_name.assign(name->Buffer, name->Length);
    *lsa = kLsaHandle;
    *mode = 0;

    return 0;
}

/** LsaLookupAuthenticationPackage() の mock の動作。名前を記録し、番号を設定して成功を返す。 */
NTSTATUS lsa_lookup_ok(const char *, int, const char *, HANDLE, PLSA_STRING name, PULONG package)
{
    g_lsa.package_name.assign(name->Buffer, name->Length);
    *package = kPackageId;

    return 0;
}

/** LsaLogonUser() の mock の動作。引数を記録し、トークンとプロファイルを設定して成功を返す。 */
NTSTATUS lsa_logon_ok(MockCallSite, HANDLE, PLSA_STRING origin, SECURITY_LOGON_TYPE logon_type, ULONG package_id,
                      PVOID information, ULONG information_size, PTOKEN_GROUPS groups, PTOKEN_SOURCE source,
                      PVOID *profile, PULONG profile_size, PLUID, PHANDLE token, PQUOTA_LIMITS, PNTSTATUS)
{
    const uint8_t *bytes = static_cast<const uint8_t *>(information);

    g_logon.calls++;
    g_logon.origin_name.assign(origin->Buffer, origin->Length);
    g_logon.logon_type = logon_type;
    g_logon.package_id = package_id;
    g_logon.information_size = information_size;
    g_logon.information.assign(bytes, bytes + information_size);
    g_logon.local_groups_is_null = (groups == nullptr);

    if (groups != nullptr)
    {
        g_logon.group_count = groups->GroupCount;
        g_logon.group_sid = groups->Groups[0].Sid;
        g_logon.group_attributes = groups->Groups[0].Attributes;
    }

    g_logon.source_name.assign(source->SourceName, strnlen(source->SourceName, sizeof(source->SourceName)));
    g_logon.source_luid_low = source->SourceIdentifier.LowPart;

    /* 認証情報は、MessageType で種別を見分ける。 KerbInteractiveLogon と KerbS4ULogon は番号が異なる。 */
    g_logon.message_type = *static_cast<const int *>(information);

    if (logon_type == Interactive)
    {
        const KERB_INTERACTIVE_LOGON *logon = static_cast<const KERB_INTERACTIVE_LOGON *>(information);

        g_logon.is_interactive = true;
        g_logon.first = capture_string(logon->LogonDomainName);
        g_logon.second = capture_string(logon->UserName);
        g_logon.third = capture_string(logon->Password);
    }
    else if (std::string(g_lsa.package_name) == MSV1_0_PACKAGE_NAME)
    {
        const MSV1_0_S4U_LOGON *logon = static_cast<const MSV1_0_S4U_LOGON *>(information);

        g_logon.flags = logon->Flags;
        g_logon.first = capture_string(logon->UserPrincipalName);
        g_logon.second = capture_string(logon->DomainName);
    }
    else
    {
        const KERB_S4U_LOGON *logon = static_cast<const KERB_S4U_LOGON *>(information);

        g_logon.flags = logon->Flags;
        g_logon.first = capture_string(logon->ClientUpn);
        g_logon.second = capture_string(logon->ClientRealm);
    }

    *profile = g_profile_dummy;
    *profile_size = sizeof(g_profile_dummy);
    *token = kLsaToken;

    return 0;
}

/** GetTokenInformation() の mock の動作。TokenType に g_lsa.token_type を設定して TRUE を返す。 */
BOOL get_token_type(const char *, int, const char *, HANDLE, TOKEN_INFORMATION_CLASS, LPVOID info, DWORD, PDWORD)
{
    *static_cast<TOKEN_TYPE *>(info) = g_lsa.token_type;

    return TRUE;
}

/** AllocateLocallyUniqueId() の mock の動作。LUID を設定して TRUE を返す。 */
BOOL allocate_luid_ok(const char *, int, const char *, PLUID luid)
{
    luid->LowPart = kLuidLow;
    luid->HighPart = 0;

    return TRUE;
}

/** DuplicateTokenEx() の mock の動作。主トークンを設定して TRUE を返す。 */
BOOL duplicate_token_ok(const char *, int, const char *, HANDLE, DWORD, LPSECURITY_ATTRIBUTES,
                        SECURITY_IMPERSONATION_LEVEL, TOKEN_TYPE, PHANDLE primary)
{
    *primary = kPrimaryToken;

    return TRUE;
}

/** LookupAccountSidW() の mock の動作。g_lookup_name と g_lookup_domain を設定して TRUE を返す。 */
BOOL lookup_sid_ok(const char *, int, const char *, LPCWSTR, PSID, LPWSTR name, LPDWORD name_size, LPWSTR domain,
                   LPDWORD domain_size, PSID_NAME_USE use)
{
    wcscpy_s(name, *name_size, g_lookup_name);
    *name_size = static_cast<DWORD>(wcslen(g_lookup_name));
    wcscpy_s(domain, *domain_size, g_lookup_domain);
    *domain_size = static_cast<DWORD>(wcslen(g_lookup_domain));
    *use = SidTypeUser;

    return TRUE;
}

/** GetComputerNameExW() の mock の動作。g_computer_name を設定して TRUE を返す。 */
BOOL computer_name_ok(const char *, int, const char *, COMPUTER_NAME_FORMAT, LPWSTR buffer, LPDWORD size)
{
    wcscpy_s(buffer, *size, g_computer_name);
    *size = static_cast<DWORD>(wcslen(g_computer_name));

    return TRUE;
}

/** cplat_secure_zero() の mock の動作。消去の時点の内容を記録して、実関数へ委譲する。 */
void secure_zero_record(void *buffer, size_t size)
{
    const uint8_t *bytes = static_cast<const uint8_t *>(buffer);

    g_zero_snapshots.emplace_back(bytes, bytes + size);
    delegate_real_cplat_secure_zero(buffer, size);
}

/** cplat_calloc() の mock の動作。呼び出し回数を数え、指定の番号の呼び出しを失敗させる。 */
void *counting_calloc(size_t count, size_t size)
{
    g_calloc_calls++;

    if (g_calloc_fail_at != 0 && g_calloc_calls == g_calloc_fail_at)
    {
        return nullptr;
    }

    return delegate_real_cplat_calloc(count, size);
}

/** LSA に成功する状態を、mock へ設定する。 */
void setup_lsa_success(NiceMock<Mock_windows> &mock_windows, NiceMock<Mock_ntsecapi> &mock_ntsecapi,
                       NiceMock<Mock_cplat> &mock_cplat)
{
    reset_captures();
    ON_CALL(mock_ntsecapi, LsaRegisterLogonProcess(_, _, _, _, _, _)).WillByDefault(Invoke(lsa_register_ok));
    ON_CALL(mock_ntsecapi, LsaLookupAuthenticationPackage(_, _, _, _, _, _)).WillByDefault(Invoke(lsa_lookup_ok));
    ON_CALL(mock_ntsecapi, LsaLogonUser(_, _, _, _, _, _, _, _, _, _, _, _, _, _, _))
        .WillByDefault(Invoke(lsa_logon_ok));
    ON_CALL(mock_ntsecapi, LsaFreeReturnBuffer(_, _, _, _)).WillByDefault(Return(0));
    ON_CALL(mock_ntsecapi, LsaDeregisterLogonProcess(_, _, _, _)).WillByDefault(Return(0));
    ON_CALL(mock_windows, GetTokenInformation(_, _, _, _, TokenType, _, _, _)).WillByDefault(Invoke(get_token_type));
    ON_CALL(mock_windows, AllocateLocallyUniqueId(_, _, _, _)).WillByDefault(Invoke(allocate_luid_ok));
    ON_CALL(mock_windows, DuplicateTokenEx(_, _, _, _, _, _, _, _, _)).WillByDefault(Invoke(duplicate_token_ok));
    ON_CALL(mock_windows, LookupAccountSidW(_, _, _, _, _, _, _, _, _, _)).WillByDefault(Invoke(lookup_sid_ok));
    ON_CALL(mock_windows, GetComputerNameExW(_, _, _, _, _, _)).WillByDefault(Invoke(computer_name_ok));
    ON_CALL(mock_windows, CloseHandle(_, _, _, _)).WillByDefault(Return(TRUE));
    ON_CALL(mock_cplat, cplat_secure_zero(_, _)).WillByDefault(Invoke(secure_zero_record));
    ON_CALL(mock_cplat, cplat_calloc(_, _)).WillByDefault(Invoke(counting_calloc));
}

} // namespace

#endif /* PLATFORM_WINDOWS */

#endif /* ACCOUNT_LSA_TEST_SUPPORT_H */
