/**
 *******************************************************************************
 *  @file           account_security_windows.c
 *  @brief          Windows のトークンの識別子の取得と、資源のアクセス制御の構築と確認を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/24
 *  @version        1.0.0
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    /* Advapi32.lib は windows_sdk.h の #pragma comment(lib, "Advapi32.lib") で指定済みである。 */
    #include <cplat/base/windows_sdk.h>

    #include <aclapi.h>
    #include <errno.h>
    #include <stdint.h>
    #include <string.h>

    #include <cplat/account/account_internal.h>
    #include <cplat/account/security_windows.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>

/** TokenUser と TokenPrimaryGroup の問い合わせ結果を受ける領域。SID の実体を同じ領域の後ろに収める。 */
typedef union security_token_buffer
{
    TOKEN_USER user;                                                         /**< TokenUser の結果。 */
    TOKEN_PRIMARY_GROUP group;                                               /**< TokenPrimaryGroup の結果。 */
    BYTE bytes[sizeof(TOKEN_USER) + sizeof(void *) + SECURITY_MAX_SID_SIZE]; /**< 領域の大きさを定める。 */
} security_token_buffer;

/**
 *  @brief          3 つの主体への許可を持つ、継承しないセキュリティ属性を組み立てます。
 *  @param[out]     security    組み立て先。
 *  @param[in]      user_mask   実行ユーザーと LocalSystem に許可する権利。
 *  @param[in]      admins_mask Administrators に許可する権利。
 *  @param[in]      set_owner   0 以外の場合は、所有者に実行ユーザーを設定します。
 *  @param[out]     detail_out  エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または OS の失敗に対応する結果コードを返します。
 */
static int security_init(cplat_internal_security *security, DWORD user_mask, DWORD admins_mask, int set_owner,
                         cplat_error *detail_out);

/**
 *  @brief          SID が、所有者限定で許可する主体かを判定します。
 *  @param[in]      sid  判定する SID。
 *  @param[in]      user 実行ユーザーの SID。
 *  @return         実行ユーザー、LocalSystem、Administrators のいずれかの場合は 1、それ以外は 0 を返します。
 */
static int security_is_allowed_sid(PSID sid, PSID user);

/**
 *  @brief          DACL の許可の対象が、所有者限定で許可する主体だけであることを確かめます。
 *  @param[in]      dacl       確かめる DACL。
 *  @param[in]      user       実行ユーザーの SID。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_PERMISSION_DENIED 、または OS の失敗に対応する結果コードを返します。
 */
static int security_verify_dacl(PACL dacl, PSID user, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_id_from_token(HANDLE token, const cplat_account_kind kind, cplat_account_id *id_out,
                                         cplat_error *detail_out)
{
    security_token_buffer buffer;
    TOKEN_INFORMATION_CLASS information_class = TokenUser;
    PSID sid;
    DWORD returned_size = 0U;
    cplat_account_id id;
    int ret;

    memset(&buffer, 0, sizeof(buffer));

    if (kind == CPLAT_ACCOUNT_KIND_GROUP)
    {
        information_class = TokenPrimaryGroup;
    }

    if (GetTokenInformation(token, information_class, &buffer, (DWORD)sizeof(buffer), &returned_size) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    if (kind == CPLAT_ACCOUNT_KIND_GROUP)
    {
        sid = buffer.group.PrimaryGroup;
    }
    else
    {
        sid = buffer.user.User.Sid;
    }

    if (sid == NULL || IsValidSid(sid) == FALSE)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_UNKNOWN;
    }

    ret = cplat_internal_account_id_from_sid_bytes(sid, (size_t)GetLengthSid(sid), kind, &id);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    *id_out = id;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_id_from_process(cplat_account_id *id_out, cplat_error *detail_out)
{
    HANDLE token = NULL;
    int ret;

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    ret = cplat_internal_account_id_from_token(token, CPLAT_ACCOUNT_KIND_USER, id_out, detail_out);
    (void)CloseHandle(token); /* 識別子の取得を終えた後の解放で結果が変わらないため、戻り値は明示的に破棄する */

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_security_init_owner_only_file(cplat_internal_security *security, const int set_owner,
                                                 cplat_error *detail_out)
{
    return security_init(security, FILE_ALL_ACCESS, FILE_ALL_ACCESS, set_owner, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_security_init_owner_only_pipe(cplat_internal_security *security,
                                                 const cplat_account_id *allowed_client, cplat_error *detail_out)
{
    const int ret = security_init(security, GENERIC_ALL, GENERIC_ALL, 1, detail_out);

    if (ret != CPLAT_OK || allowed_client == NULL)
    {
        return ret;
    }

    /*
     * FILE_GENERIC_WRITE は、パイプのインスタンスを追加で作る権利 (FILE_CREATE_PIPE_INSTANCE) を含む。
     * 許可した相手が偽のサーバーを作れないよう、読み書きに要る権利だけを許可する。
     * see: https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights
     */
    if (AddAccessAllowedAce(&security->dacl.acl, ACL_REVISION, FILE_GENERIC_READ | FILE_WRITE_DATA,
                            (PSID)(uintptr_t)allowed_client->value) == FALSE)
    {
        const DWORD error_code = GetLastError();

        memset(&security->attributes, 0, sizeof(security->attributes));

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_security_init_elevated_output_pipe(cplat_internal_security *security, cplat_error *detail_out)
{
    /*
     * 昇格プロセスは、パイプを GENERIC_WRITE で開く。CreateFileW() は、指定に加えて FILE_READ_ATTRIBUTES も要求する。
     * FILE_GENERIC_WRITE は FILE_READ_ATTRIBUTES を含まないため、両方を許可する。
     * パイプの内容を読む権利 (FILE_READ_DATA) は与えない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew
     * see: https://learn.microsoft.com/en-us/windows/win32/fileio/file-security-and-access-rights
     */
    return security_init(security, GENERIC_ALL, FILE_GENERIC_WRITE | FILE_READ_ATTRIBUTES, 0, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_security_verify_owner_only(HANDLE file, const int check_owner, cplat_error *detail_out)
{
    PSECURITY_DESCRIPTOR descriptor = NULL;
    SECURITY_DESCRIPTOR_CONTROL control = 0U;
    SECURITY_INFORMATION information = DACL_SECURITY_INFORMATION;
    PSID owner = NULL;
    PACL dacl = NULL;
    DWORD revision = 0U;
    DWORD result;
    cplat_account_id user;
    int ret;

    if (check_owner != 0)
    {
        information |= OWNER_SECURITY_INFORMATION;
    }

    /* see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo */
    result = GetSecurityInfo(file, SE_FILE_OBJECT, information, (check_owner != 0) ? &owner : NULL, NULL, &dacl, NULL,
                             &descriptor);
    if (result != ERROR_SUCCESS)
    {
        return cplat_internal_error_report_windows_error(detail_out, result);
    }

    if (dacl == NULL)
    {
        (void)LocalFree(descriptor);

        return cplat_internal_error_report_errno(detail_out, ENOTSUP);
    }

    if (GetSecurityDescriptorControl(descriptor, &control, &revision) == FALSE || (control & SE_DACL_PROTECTED) == 0U)
    {
        (void)LocalFree(descriptor);

        return cplat_internal_error_report_errno(detail_out, EACCES);
    }

    ret = cplat_internal_account_id_from_process(&user, detail_out);
    if (ret == CPLAT_OK && check_owner != 0 && (owner == NULL || EqualSid(owner, (PSID)user.value) == FALSE))
    {
        ret = cplat_internal_error_report_errno(detail_out, EACCES);
    }

    if (ret == CPLAT_OK)
    {
        ret = security_verify_dacl(dacl, (PSID)user.value, detail_out);
    }

    (void)LocalFree(descriptor);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int security_init(cplat_internal_security *security, const DWORD user_mask, const DWORD admins_mask,
                         const int set_owner, cplat_error *detail_out)
{
    BYTE system_sid[SECURITY_MAX_SID_SIZE];
    BYTE admins_sid[SECURITY_MAX_SID_SIZE];
    DWORD system_sid_size = (DWORD)sizeof(system_sid);
    DWORD admins_sid_size = (DWORD)sizeof(admins_sid);
    PSID user_sid = (PSID)security->user.value;
    PACL dacl = &security->dacl.acl;
    int ret;

    memset(security, 0, sizeof(*security));

    ret = cplat_internal_account_id_from_process(&security->user, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    /*
     * SID を文字列にせず、バイナリの DACL を組み立てる。
     * SE_DACL_PROTECTED は、親ディレクトリの許可が作成した資源へ継承されるのを止める。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-addaccessallowedace
     * see: https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-setsecuritydescriptorcontrol
     */
    if (CreateWellKnownSid(WinLocalSystemSid, NULL, system_sid, &system_sid_size) == FALSE ||
        CreateWellKnownSid(WinBuiltinAdministratorsSid, NULL, admins_sid, &admins_sid_size) == FALSE ||
        InitializeAcl(dacl, (DWORD)sizeof(security->dacl), ACL_REVISION) == FALSE ||
        AddAccessAllowedAce(dacl, ACL_REVISION, user_mask, system_sid) == FALSE ||
        AddAccessAllowedAce(dacl, ACL_REVISION, admins_mask, admins_sid) == FALSE ||
        AddAccessAllowedAce(dacl, ACL_REVISION, user_mask, user_sid) == FALSE ||
        InitializeSecurityDescriptor(&security->descriptor, SECURITY_DESCRIPTOR_REVISION) == FALSE ||
        SetSecurityDescriptorDacl(&security->descriptor, TRUE, dacl, FALSE) == FALSE ||
        SetSecurityDescriptorControl(&security->descriptor, SE_DACL_PROTECTED, SE_DACL_PROTECTED) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    if (set_owner != 0 && SetSecurityDescriptorOwner(&security->descriptor, user_sid, FALSE) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    security->attributes.nLength = (DWORD)sizeof(security->attributes);
    security->attributes.lpSecurityDescriptor = &security->descriptor;
    security->attributes.bInheritHandle = FALSE;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int security_is_allowed_sid(PSID sid, PSID user)
{
    if (EqualSid(sid, user) != FALSE || IsWellKnownSid(sid, WinLocalSystemSid) != FALSE ||
        IsWellKnownSid(sid, WinBuiltinAdministratorsSid) != FALSE)
    {
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int security_verify_dacl(PACL dacl, PSID user, cplat_error *detail_out)
{
    for (DWORD index = 0U; index < (DWORD)dacl->AceCount; index++)
    {
        void *ace = NULL;
        const ACE_HEADER *header;
        PSID sid;

        if (GetAce(dacl, index, &ace) == FALSE)
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        header = (const ACE_HEADER *)ace;
        if (header->AceType == ACCESS_DENIED_ACE_TYPE)
        {
            continue; /* 拒否の ACE は、アクセスできる範囲を広げない */
        }

        /* SID の位置が異なるオブジェクト型の ACE なども、許可の対象を確かめられないため、所有者限定としない。 */
        sid = (PSID)(&((ACCESS_ALLOWED_ACE *)ace)->SidStart);
        if (header->AceType != ACCESS_ALLOWED_ACE_TYPE || security_is_allowed_sid(sid, user) == 0)
        {
            return cplat_internal_error_report_errno(detail_out, EACCES);
        }
    }

    return cplat_internal_error_report_success(detail_out);
}

#endif /* PLATFORM_WINDOWS */
