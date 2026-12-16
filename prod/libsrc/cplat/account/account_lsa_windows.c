/**
 *******************************************************************************
 *  @file           account_lsa_windows.c
 *  @brief          LSA によるログオンの Windows 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  パスワードによるログオンと S4U ログオンで、主トークンを得ます。\n
 *  ログオンの指定 (認証パッケージ、認証情報、ログオンの種別) は、方式ごとに組み立て、
 *  LSA への接続から切断までの共通の手順で実行します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    /* Advapi32.lib は windows_sdk.h の #pragma comment(lib, "Advapi32.lib") で指定済みである。 */
    #include <cplat/base/windows_sdk.h>

    #include <ntsecapi.h>
    #pragma comment(lib, "Secur32.lib")

    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>
    #include <wchar.h>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/runtime/memory_lock.h>

    /** LSA への接続名と、ログオンの発信元の名前、トークンの発行元の名前。 */
    #define ACCOUNT_LSA_SOURCE_NAME "cplat"

    /** パスワードによるログオンで使う認証パッケージの名前。 */
    #define ACCOUNT_LSA_PACKAGE_NEGOTIATE "Negotiate"

    /** NTSTATUS が成功かどうかを返す (ntstatus.h を取り込まずに判定する)。 */
    #define ACCOUNT_LSA_NT_SUCCESS(status) ((NTSTATUS)(status) >= 0)

    /** LookupAccountSidW() で受けるドメイン名と名前の配列の要素数 [wchar_t] (終端 NUL を含む)。 */
    #define ACCOUNT_LSA_NAME_WCHAR_COUNT 257U

    /** コンピューター名を受ける配列の要素数 [wchar_t] (終端 NUL を含む)。 */
    #define ACCOUNT_LSA_COMPUTER_NAME_WCHAR_COUNT (MAX_COMPUTERNAME_LENGTH + 1U)

    /** UNICODE_STRING の Length (USHORT、バイト数) に収まる長さの上限 [wchar_t] (終端 NUL を含まない)。 */
    #define ACCOUNT_LSA_STRING_MAX_WCHAR_LEN 32767U

    /** ログオン SID に指定するグループの属性。 */
    #define ACCOUNT_LSA_LOGON_SID_ATTRIBUTES \
        (SE_GROUP_MANDATORY | SE_GROUP_ENABLED | SE_GROUP_ENABLED_BY_DEFAULT | SE_GROUP_LOGON_ID)

/** ログオンの指定。 */
typedef struct account_lsa_request
{
    const char *package_name;       /**< 認証パッケージの名前。 */
    SECURITY_LOGON_TYPE logon_type; /**< ログオンの種別。 */
    void *information;              /**< 認証情報。構造体と文字列が連続する 1 つの領域。 */
    ULONG information_size;         /**< information の大きさ [byte]。 */
} account_lsa_request;

/** 資格情報の名前を分解した結果。文字列は UTF-16 で、cplat_free() で解放する。 */
typedef struct account_lsa_name
{
    wchar_t *user;   /**< ユーザー名。 */
    wchar_t *domain; /**< ドメイン名。NULL の場合は指定なし。 */
} account_lsa_name;

/**
 *  @brief          LSA への接続から切断までの共通の手順で、ログオンを実行します。
 *  @param[in]      request    ログオンの指定。
 *  @param[in]      logon_sid  NULL でなければ、トークンのグループへ加えるログオン SID。
 *  @param[out]     handle_out 主トークンのハンドルの格納先。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 */
static int account_lsa_logon(const account_lsa_request *request, PSID logon_sid, HANDLE *handle_out,
                             cplat_error *detail_out);

/**
 *  @brief          ログオンで得たトークンを、主トークンにして返します。
 *  @param[in]      token      ログオンで得たトークン。成功と失敗のどちらでも、本関数が所有します。
 *  @param[out]     handle_out 主トークンのハンドルの格納先。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 *
 *  偽装トークンの場合は `DuplicateTokenEx()` で主トークンに変え、元のハンドルを閉じます。
 */
static int account_lsa_make_primary(HANDLE token, HANDLE *handle_out, cplat_error *detail_out);

/**
 *  @brief          NTSTATUS の失敗を、結果コードへ変換して詳細に記録します。
 *  @param[in]      status     失敗した NTSTATUS。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         ERROR_LOGON_FAILURE は @ref CPLAT_ERR_PERMISSION_DENIED 、ERROR_NO_SUCH_USER は
 *                  @ref CPLAT_ERR_NOT_FOUND 、それ以外は既定の対応の結果コードを返します。
 */
static int account_lsa_report_logon_status(NTSTATUS status, cplat_error *detail_out);

/**
 *  @brief          ANSI の LSA_STRING を設定します。
 *  @param[out]     target 設定先。
 *  @param[in]      text   文字列。終端を含めた領域が、LSA_STRING の使用の間、有効であること。
 */
static void account_lsa_set_ansi(LSA_STRING *target, const char *text);

/**
 *  @brief          複数の文字列の合計の文字数を求めます。
 *  @param[in]      texts      文字列の配列。NULL の要素は長さ 0 として扱います。
 *  @param[in]      count      texts の要素数。
 *  @param[out]     total_out  合計の文字数の格納先。
 *  @return         @ref CPLAT_OK または、UNICODE_STRING に収まらない長さの場合 @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
 */
static int account_lsa_total_chars(const wchar_t *const *texts, size_t count, size_t *total_out);

/**
 *  @brief          文字列を連続した領域へ写し、UNICODE_STRING を設定します。
 *  @param[out]     target 設定先。
 *  @param[in,out]  cursor 書き込み位置。書き込んだ文字数だけ進めます。
 *  @param[in]      text   文字列。NULL の場合は長さ 0。
 *
 *  `Length` と `MaximumLength` は、終端を含まないバイト数にします。
 */
static void account_lsa_assign_string(LSA_UNICODE_STRING *target, wchar_t **cursor, const wchar_t *text);

/**
 *  @brief          パスワードによるログオンの認証情報 (KERB_INTERACTIVE_LOGON) を組み立てます。
 *  @param[in]      domain       ドメイン名。NULL の場合は長さ 0。
 *  @param[in]      user         ユーザー名。
 *  @param[in]      password     パスワード。
 *  @param[out]     info_out     認証情報の格納先。成功時は消去してから cplat_free() で解放してください。
 *  @param[out]     size_out     認証情報の大きさ [byte] の格納先。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY の
 *                  いずれかを返します。
 */
static int account_lsa_build_interactive(const wchar_t *domain, const wchar_t *user, const wchar_t *password,
                                         void **info_out, ULONG *size_out);

/**
 *  @brief          S4U ログオンの認証情報を組み立てます。
 *  @param[in]      kerberos  0 以外: KERB_S4U_LOGON。0: MSV1_0_S4U_LOGON。
 *  @param[in]      user      ユーザー名。
 *  @param[in]      domain    ドメイン名。
 *  @param[out]     info_out  認証情報の格納先。成功時は cplat_free() で解放してください。
 *  @param[out]     size_out  認証情報の大きさ [byte] の格納先。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY の
 *                  いずれかを返します。
 */
static int account_lsa_build_s4u(int kerberos, const wchar_t *user, const wchar_t *domain, void **info_out,
                                 ULONG *size_out);

/**
 *  @brief          資格情報の名前をユーザー名とドメイン名に分け、UTF-16 へ変換します。
 *  @param[in]      name      名前 (UTF-8)。
 *  @param[out]     parts_out 結果の格納先。成功時は account_lsa_name_free() で解放してください。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_INVALID_ENCODING 、
 *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
 *
 *  分解の規則は `cplat_account_token_logon` と同じです。
 */
static int account_lsa_split_name(const char *name, account_lsa_name *parts_out);

/**
 *  @brief          account_lsa_split_name() の結果を解放します。
 *  @param[in,out]  parts 解放する結果。解放後は両方を NULL にします。
 */
static void account_lsa_name_free(account_lsa_name *parts);

/**
 *  @brief          UTF-8 の文字列の一部を UTF-16 へ変換します。
 *  @param[in]      text     先頭の文字。
 *  @param[in]      length   変換する長さ [byte]。
 *  @param[out]     wide_out 結果の格納先。成功時は cplat_free() で解放してください。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_OUT_OF_MEMORY の
 *                  いずれかを返します。
 */
static int account_lsa_convert_part(const char *text, size_t length, wchar_t **wide_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_lsa_logon_password(const char *name, const char *password, PSID logon_sid,
                                              HANDLE *handle_out, cplat_error *detail_out)
{
    account_lsa_name parts = {NULL, NULL};
    account_lsa_request request;
    wchar_t *wide_password = NULL;
    void *information = NULL;
    ULONG information_size = 0U;
    int ret;

    if (name == NULL || name[0] == '\0' || password == NULL || handle_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *handle_out = NULL;

    ret = account_lsa_split_name(name, &parts);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    ret = cplat_utf8_to_wstr_alloc(&wide_password, password);
    if (ret != CPLAT_OK)
    {
        account_lsa_name_free(&parts);
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    ret = account_lsa_build_interactive(parts.domain, parts.user, wide_password, &information, &information_size);

    /* UTF-16 のパスワードは、認証情報へ写した後に、解放の前に消去する。 */
    cplat_secure_zero(wide_password, (wcslen(wide_password) + 1U) * sizeof(wchar_t));
    cplat_free(wide_password);
    account_lsa_name_free(&parts);

    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    request.package_name = ACCOUNT_LSA_PACKAGE_NEGOTIATE;
    request.logon_type = Interactive;
    request.information = information;
    request.information_size = information_size;

    ret = account_lsa_logon(&request, logon_sid, handle_out, detail_out);

    /* パスワードを含む認証情報は、解放の前に消去する。 */
    cplat_secure_zero(information, (size_t)information_size);
    cplat_free(information);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_lsa_logon_s4u(const cplat_account_id *id, PSID logon_sid, HANDLE *handle_out,
                                         cplat_error *detail_out)
{
    cplat_account_id checked;
    BYTE sid[SECURITY_MAX_SID_SIZE];
    WCHAR name[ACCOUNT_LSA_NAME_WCHAR_COUNT] = {0};
    DWORD name_chars = ACCOUNT_LSA_NAME_WCHAR_COUNT;
    WCHAR domain[ACCOUNT_LSA_NAME_WCHAR_COUNT] = {0};
    DWORD domain_chars = ACCOUNT_LSA_NAME_WCHAR_COUNT;
    WCHAR computer[ACCOUNT_LSA_COMPUTER_NAME_WCHAR_COUNT] = {0};
    DWORD computer_chars = ACCOUNT_LSA_COMPUTER_NAME_WCHAR_COUNT;
    SID_NAME_USE use = SidTypeUnknown;
    account_lsa_request request;
    void *information = NULL;
    ULONG information_size = 0U;
    int compared;
    int is_local;
    DWORD error_code;
    int ret;

    if (id == NULL || handle_out == NULL || id->kind != CPLAT_ACCOUNT_KIND_USER)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *handle_out = NULL;

    /* 形の検査は OS の関数を使わない共通の変換で行い、続けて IsValidSid() と GetLengthSid() で確かめる。 */
    ret = cplat_internal_account_id_from_sid_bytes(id->value, id->size, CPLAT_ACCOUNT_KIND_USER, &checked);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    memcpy(sid, id->value, id->size);

    if (IsValidSid(sid) == FALSE || (size_t)GetLengthSid(sid) != (size_t)id->size)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (LookupAccountSidW(NULL, sid, name, &name_chars, domain, &domain_chars, &use) == FALSE)
    {
        error_code = GetLastError();

        /* 該当なしは ERROR_NONE_MAPPED で返る。cplat では NOT_FOUND として扱う。 */
        if (error_code == ERROR_NONE_MAPPED)
        {
            return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_NOT_FOUND);
        }

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    if (GetComputerNameExW(ComputerNameNetBIOS, computer, &computer_chars) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    /* ドメイン名がコンピューター名と大文字小文字を区別せずに等しい場合は、ローカルのアカウントとする。 */
    compared = CompareStringOrdinal(domain, -1, computer, -1, TRUE);
    if (compared == 0)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    is_local = (compared == CSTR_EQUAL);

    ret = account_lsa_build_s4u(is_local == 0, name, domain, &information, &information_size);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    /* S4U は、ローカルのアカウントは MSV1_0、ドメインのアカウントは Kerberos で行う。 */
    if (is_local != 0)
    {
        request.package_name = MSV1_0_PACKAGE_NAME;
    }
    else
    {
        request.package_name = MICROSOFT_KERBEROS_NAME_A;
    }

    request.logon_type = Network;
    request.information = information;
    request.information_size = information_size;

    ret = account_lsa_logon(&request, logon_sid, handle_out, detail_out);
    cplat_free(information);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_logon(const account_lsa_request *request, PSID logon_sid, HANDLE *handle_out,
                             cplat_error *detail_out)
{
    LSA_STRING process_name;
    LSA_STRING origin_name;
    LSA_STRING package_name;
    LSA_OPERATIONAL_MODE security_mode = 0;
    HANDLE lsa_handle = NULL;
    ULONG package_id = 0U;
    TOKEN_GROUPS *groups = NULL;
    TOKEN_SOURCE source;
    PVOID profile = NULL;
    ULONG profile_size = 0U;
    LUID logon_id;
    HANDLE token = NULL;
    QUOTA_LIMITS quotas;
    NTSTATUS sub_status = 0;
    NTSTATUS status;
    DWORD error_code;

    memset(&source, 0, sizeof(source));
    memset(&logon_id, 0, sizeof(logon_id));
    memset(&quotas, 0, sizeof(quotas));

    account_lsa_set_ansi(&process_name, ACCOUNT_LSA_SOURCE_NAME);
    account_lsa_set_ansi(&origin_name, ACCOUNT_LSA_SOURCE_NAME);
    account_lsa_set_ansi(&package_name, request->package_name);

    /*
     * LsaRegisterLogonProcess() には SeTcbPrivilege が要る。失敗は PERMISSION_DENIED として扱う。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaregisterlogonprocess
     */
    status = LsaRegisterLogonProcess(&process_name, &lsa_handle, &security_mode);
    if (ACCOUNT_LSA_NT_SUCCESS(status) == 0)
    {
        error_code = LsaNtStatusToWinError(status);

        return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_PERMISSION_DENIED);
    }

    status = LsaLookupAuthenticationPackage(lsa_handle, &package_name, &package_id);
    if (ACCOUNT_LSA_NT_SUCCESS(status) == 0)
    {
        error_code = LsaNtStatusToWinError(status);
        (void)LsaDeregisterLogonProcess(lsa_handle);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    if (logon_sid != NULL)
    {
        groups = (TOKEN_GROUPS *)cplat_calloc(1U, sizeof(*groups));
        if (groups == NULL)
        {
            (void)LsaDeregisterLogonProcess(lsa_handle);
            cplat_internal_error_record_success(detail_out);

            return CPLAT_ERR_OUT_OF_MEMORY;
        }

        groups->GroupCount = 1U;
        groups->Groups[0].Sid = logon_sid;
        groups->Groups[0].Attributes = ACCOUNT_LSA_LOGON_SID_ATTRIBUTES;
    }

    memcpy(source.SourceName, ACCOUNT_LSA_SOURCE_NAME, sizeof(ACCOUNT_LSA_SOURCE_NAME) - 1U);

    if (AllocateLocallyUniqueId(&source.SourceIdentifier) == FALSE)
    {
        error_code = GetLastError();
        cplat_free(groups);
        (void)LsaDeregisterLogonProcess(lsa_handle);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    /*
     * LocalGroups に指定したグループは、得たトークンのグループへ加わる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsalogonuser
     */
    status = LsaLogonUser(lsa_handle, &origin_name, request->logon_type, package_id, request->information,
                          request->information_size, groups, &source, &profile, &profile_size, &logon_id, &token,
                          &quotas, &sub_status);

    if (profile != NULL)
    {
        (void)LsaFreeReturnBuffer(profile);
    }

    cplat_free(groups);
    (void)LsaDeregisterLogonProcess(lsa_handle);

    if (ACCOUNT_LSA_NT_SUCCESS(status) == 0)
    {
        return account_lsa_report_logon_status(status, detail_out);
    }

    return account_lsa_make_primary(token, handle_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_make_primary(HANDLE token, HANDLE *handle_out, cplat_error *detail_out)
{
    TOKEN_TYPE token_type = TokenPrimary;
    DWORD returned_size = 0U;
    DWORD error_code;

    if (GetTokenInformation(token, TokenType, &token_type, (DWORD)sizeof(token_type), &returned_size) == FALSE)
    {
        error_code = GetLastError();
        (void)CloseHandle(token);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    if (token_type == TokenImpersonation)
    {
        HANDLE primary = NULL;
        BOOL duplicated;

        duplicated = DuplicateTokenEx(token, MAXIMUM_ALLOWED, NULL, SecurityImpersonation, TokenPrimary, &primary);
        error_code = 0U;

        if (duplicated == FALSE)
        {
            error_code = GetLastError();
        }

        (void)CloseHandle(token);

        if (duplicated == FALSE)
        {
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        token = primary;
    }

    *handle_out = token;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_report_logon_status(const NTSTATUS status, cplat_error *detail_out)
{
    const DWORD error_code = LsaNtStatusToWinError(status);

    if (error_code == ERROR_LOGON_FAILURE)
    {
        return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_PERMISSION_DENIED);
    }

    if (error_code == ERROR_NO_SUCH_USER)
    {
        return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_NOT_FOUND);
    }

    return cplat_internal_error_report_windows_error(detail_out, error_code);
}

/* Doxygen コメントは、宣言に記載 */

static void account_lsa_set_ansi(LSA_STRING *target, const char *text)
{
    const size_t length = strlen(text);

    target->Buffer = (PCHAR)text; /* LSA は文字列を読むだけである。 */
    target->Length = (USHORT)length;
    target->MaximumLength = (USHORT)(length + 1U);
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_total_chars(const wchar_t *const *texts, const size_t count, size_t *total_out)
{
    size_t total = 0U;
    size_t index;

    for (index = 0U; index < count; index++)
    {
        size_t chars = 0U;

        if (texts[index] != NULL)
        {
            chars = wcslen(texts[index]);
        }

        if (chars > ACCOUNT_LSA_STRING_MAX_WCHAR_LEN)
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        total += chars;
    }

    *total_out = total;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static void account_lsa_assign_string(LSA_UNICODE_STRING *target, wchar_t **cursor, const wchar_t *text)
{
    size_t chars = 0U;

    if (text != NULL)
    {
        chars = wcslen(text);
    }

    if (chars > 0U)
    {
        wmemcpy(*cursor, text, chars);
    }

    target->Buffer = *cursor;
    target->Length = (USHORT)(chars * sizeof(wchar_t));
    target->MaximumLength = target->Length;
    *cursor += chars;
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_build_interactive(const wchar_t *domain, const wchar_t *user, const wchar_t *password,
                                         void **info_out, ULONG *size_out)
{
    const wchar_t *texts[3];
    KERB_INTERACTIVE_LOGON *logon;
    wchar_t *cursor;
    size_t total_chars = 0U;
    size_t total_size;
    int ret;

    texts[0] = domain;
    texts[1] = user;
    texts[2] = password;

    ret = account_lsa_total_chars(texts, 3U, &total_chars);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    total_size = sizeof(*logon) + (total_chars * sizeof(wchar_t));

    logon = (KERB_INTERACTIVE_LOGON *)cplat_calloc(1U, total_size);
    if (logon == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    cursor = (wchar_t *)(logon + 1);
    logon->MessageType = KerbInteractiveLogon;
    account_lsa_assign_string(&logon->LogonDomainName, &cursor, domain);
    account_lsa_assign_string(&logon->UserName, &cursor, user);
    account_lsa_assign_string(&logon->Password, &cursor, password);

    *info_out = logon;
    *size_out = (ULONG)total_size;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_build_s4u(const int kerberos, const wchar_t *user, const wchar_t *domain, void **info_out,
                                 ULONG *size_out)
{
    const wchar_t *texts[2];
    void *block;
    wchar_t *cursor;
    size_t header_size;
    size_t total_chars = 0U;
    size_t total_size;
    int ret;

    texts[0] = user;
    texts[1] = domain;

    ret = account_lsa_total_chars(texts, 2U, &total_chars);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (kerberos != 0)
    {
        header_size = sizeof(KERB_S4U_LOGON);
    }
    else
    {
        header_size = sizeof(MSV1_0_S4U_LOGON);
    }

    total_size = header_size + (total_chars * sizeof(wchar_t));

    block = cplat_calloc(1U, total_size);
    if (block == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    cursor = (wchar_t *)((BYTE *)block + header_size);

    if (kerberos != 0)
    {
        KERB_S4U_LOGON *logon = (KERB_S4U_LOGON *)block;

        logon->MessageType = KerbS4ULogon;
        logon->Flags = 0U;
        account_lsa_assign_string(&logon->ClientUpn, &cursor, user);
        account_lsa_assign_string(&logon->ClientRealm, &cursor, domain);
    }
    else
    {
        MSV1_0_S4U_LOGON *logon = (MSV1_0_S4U_LOGON *)block;

        logon->MessageType = MsV1_0S4ULogon;
        logon->Flags = 0U;
        account_lsa_assign_string(&logon->UserPrincipalName, &cursor, user);
        account_lsa_assign_string(&logon->DomainName, &cursor, domain);
    }

    *info_out = block;
    *size_out = (ULONG)total_size;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_split_name(const char *name, account_lsa_name *parts_out)
{
    const char *backslash = strchr(name, '\\');
    int ret;

    parts_out->user = NULL;
    parts_out->domain = NULL;

    if (backslash != NULL)
    {
        const char *user_start = backslash + 1;
        const size_t domain_length = (size_t)(backslash - name);

        if (domain_length == 0U || user_start[0] == '\0')
        {
            return CPLAT_ERR_INVALID_ARGUMENT;
        }

        ret = account_lsa_convert_part(name, domain_length, &parts_out->domain);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = account_lsa_convert_part(user_start, strlen(user_start), &parts_out->user);
        if (ret != CPLAT_OK)
        {
            account_lsa_name_free(parts_out);
        }

        return ret;
    }

    ret = account_lsa_convert_part(name, strlen(name), &parts_out->user);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (strchr(name, '@') == NULL)
    {
        /* ドメイン名の `.` は、ローカルのアカウント データベースを表す。 */
        ret = account_lsa_convert_part(".", 1U, &parts_out->domain);
        if (ret != CPLAT_OK)
        {
            account_lsa_name_free(parts_out);
        }
    }

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static void account_lsa_name_free(account_lsa_name *parts)
{
    cplat_free(parts->user);
    cplat_free(parts->domain);
    parts->user = NULL;
    parts->domain = NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int account_lsa_convert_part(const char *text, const size_t length, wchar_t **wide_out)
{
    char *copy;
    int ret;

    copy = (char *)cplat_calloc(length + 1U, sizeof(*copy));
    if (copy == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    memcpy(copy, text, length);
    ret = cplat_utf8_to_wstr_alloc(wide_out, copy);
    cplat_free(copy);

    return ret;
}

#endif /* PLATFORM_WINDOWS */
