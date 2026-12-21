/**
 *******************************************************************************
 *  @file           account_windows.c
 *  @brief          アカウントの識別の Windows 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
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

    /** LookupAccountNameW() と LookupAccountSidW() で受けるドメイン名と名前の配列の要素数 [wchar_t] (終端 NUL を含む)。 */
    #define ACCOUNT_WINDOWS_NAME_WCHAR_COUNT 257U

    /** 「ドメイン\名前」を組み立てる配列の要素数 [wchar_t] (終端 NUL を含む。区切りの 1 文字と終端を含む)。 */
    #define ACCOUNT_WINDOWS_FULL_NAME_WCHAR_COUNT ((ACCOUNT_WINDOWS_NAME_WCHAR_COUNT * 2U) + 1U)

/** TokenUser と TokenPrimaryGroup の問い合わせ結果を受ける領域。SID の実体を同じ領域の後ろに収める。 */
typedef union account_windows_token_buffer
{
    TOKEN_USER user;                                                         /**< TokenUser の結果。 */
    TOKEN_PRIMARY_GROUP group;                                               /**< TokenPrimaryGroup の結果。 */
    BYTE bytes[sizeof(TOKEN_USER) + sizeof(void *) + SECURITY_MAX_SID_SIZE]; /**< 領域の大きさを定める。 */
} account_windows_token_buffer;

/**
 *  @brief          現在のプロセスまたはスレッドのトークンを開きます。
 *  @param[in]      which      取得する区分。
 *  @param[out]     token_out  トークンのハンドルの格納先。成功時は CloseHandle() で閉じてください。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または OS の失敗に対応する結果コードを返します。
 *
 *  EFFECTIVE は、スレッドのトークンを優先します。スレッドにトークンがない
 *  (`ERROR_NO_TOKEN`) 場合は、プロセスのトークンへ切り替えます。それ以外のエラーは失敗です。
 */
static int account_windows_open_token(cplat_account_current which, HANDLE *token_out, cplat_error *detail_out);

/**
 *  @brief          トークンからユーザーまたはプライマリ グループの識別子を作ります。
 *  @param[in]      token      トークンのハンドル。
 *  @param[in]      kind       USER または GROUP。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 */
static int account_windows_read_token(HANDLE token, cplat_account_kind kind, cplat_account_id *id_out,
                                      cplat_error *detail_out);

/**
 *  @brief          LookupAccountNameW() と LookupAccountSidW() が返す種別を、識別子の種別へ変換します。
 *  @param[in]      use OS の種別。
 *  @param[in]      sid 種別に対応する SID。IsValidSid() で確かめた値を渡します。
 *  @return         USER、GROUP、または対応しない場合は NONE を返します。
 *
 *  LocalSystem (S-1-5-18)、LocalService (S-1-5-19)、NetworkService (S-1-5-20) は、
 *  OS が種別 `SidTypeWellKnownGroup` を返しますが、サービスのプロセスのトークンのユーザーになるため、USER として扱います。
 */
static cplat_account_kind account_windows_kind_from_use(SID_NAME_USE use, PSID sid);

/* Doxygen コメントは、宣言に記載 */

int cplat_account_get_current(const cplat_account_kind kind, const cplat_account_current which,
                              cplat_account_id *id_out, cplat_error *detail_out)
{
    HANDLE token = NULL;
    int ret;

    if (id_out == NULL || (kind != CPLAT_ACCOUNT_KIND_USER && kind != CPLAT_ACCOUNT_KIND_GROUP) ||
        (which != CPLAT_ACCOUNT_CURRENT_REAL && which != CPLAT_ACCOUNT_CURRENT_EFFECTIVE))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = account_windows_open_token(which, &token, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = account_windows_read_token(token, kind, id_out, detail_out);
    (void)CloseHandle(token);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_lookup_name(const char *name, const cplat_account_kind kind, cplat_account_id *id_out,
                              cplat_error *detail_out)
{
    wchar_t *wide_name = NULL;
    BYTE sid[SECURITY_MAX_SID_SIZE];
    DWORD sid_size = (DWORD)sizeof(sid);
    WCHAR domain[ACCOUNT_WINDOWS_NAME_WCHAR_COUNT] = {0};
    DWORD domain_size = ACCOUNT_WINDOWS_NAME_WCHAR_COUNT;
    SID_NAME_USE use = SidTypeUnknown;
    BOOL succeeded;
    DWORD error_code;
    int ret;

    if (name == NULL || name[0] == '\0' || id_out == NULL ||
        (kind != CPLAT_ACCOUNT_KIND_USER && kind != CPLAT_ACCOUNT_KIND_GROUP))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = cplat_utf8_to_wstr_alloc(&wide_name, name);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    succeeded = LookupAccountNameW(NULL, wide_name, sid, &sid_size, domain, &domain_size, &use);
    if (succeeded == FALSE)
    {
        error_code = GetLastError();
        cplat_free(wide_name);

        /* 該当なしは ERROR_NONE_MAPPED で返る。cplat では NOT_FOUND として扱う。 */
        if (error_code == ERROR_NONE_MAPPED)
        {
            return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_NOT_FOUND);
        }

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    cplat_free(wide_name);

    /*
     * LookupAccountNameW() は、成功したときに cbSid を SID の長さへ更新しない (入力の容量のまま返る)。
     * このため、SID の長さは IsValidSid() で確かめた後に GetLengthSid() で求める。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-lookupaccountnamew
     */
    if (IsValidSid((PSID)sid) == FALSE)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_UNKNOWN;
    }

    if (account_windows_kind_from_use(use, (PSID)sid) != kind)
    {
        return cplat_internal_error_report_windows_error_as(detail_out, ERROR_NONE_MAPPED, CPLAT_ERR_NOT_FOUND);
    }

    ret = cplat_internal_account_id_from_sid_bytes(sid, (size_t)GetLengthSid((PSID)sid), kind, id_out);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_get_name(char *name_out, const size_t name_size, cplat_error *detail_out, const cplat_account_id *id)
{
    cplat_account_id checked;
    BYTE sid[SECURITY_MAX_SID_SIZE];
    WCHAR name[ACCOUNT_WINDOWS_NAME_WCHAR_COUNT] = {0};
    DWORD name_chars = ACCOUNT_WINDOWS_NAME_WCHAR_COUNT;
    WCHAR domain[ACCOUNT_WINDOWS_NAME_WCHAR_COUNT] = {0};
    DWORD domain_chars = ACCOUNT_WINDOWS_NAME_WCHAR_COUNT;
    WCHAR full_name[ACCOUNT_WINDOWS_FULL_NAME_WCHAR_COUNT] = {0};
    SID_NAME_USE use = SidTypeUnknown;
    size_t domain_wchar_len;
    size_t name_wchar_len;
    DWORD error_code;
    int ret;

    if (name_out == NULL || name_size == 0U)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 失敗した場合も出力先を空文字列にする契約のため、ほかの引数の検証より先に空にする。 */
    name_out[0] = '\0';

    if (id == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 形の検査は OS の関数を使わない共通の変換で行い、続けて IsValidSid() と GetLengthSid() で確かめる。 */
    ret = cplat_internal_account_id_from_sid_bytes(id->value, id->size, id->kind, &checked);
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

    domain_wchar_len = wcslen(domain);
    name_wchar_len = wcslen(name);

    if (domain_wchar_len > 0U)
    {
        wmemcpy(full_name, domain, domain_wchar_len);
        full_name[domain_wchar_len] = L'\\';
        wmemcpy(&full_name[domain_wchar_len + 1U], name, name_wchar_len);
    }
    else
    {
        wmemcpy(full_name, name, name_wchar_len);
    }

    ret = cplat_wstr_to_utf8(name_out, name_size, NULL, full_name);
    if (ret != CPLAT_OK)
    {
        name_out[0] = '\0';
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int account_windows_open_token(const cplat_account_current which, HANDLE *token_out, cplat_error *detail_out)
{
    HANDLE token = NULL;

    *token_out = NULL;

    if (which == CPLAT_ACCOUNT_CURRENT_EFFECTIVE)
    {
        /*
         * スレッドが偽装中でない場合、OpenThreadToken() は ERROR_NO_TOKEN で失敗する。
         * その場合はプロセスのトークンを使う。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-openthreadtoken
         */
        if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) != FALSE)
        {
            *token_out = token;

            return cplat_internal_error_report_success(detail_out);
        }

        {
            const DWORD error_code = GetLastError();

            if (error_code != ERROR_NO_TOKEN)
            {
                return cplat_internal_error_report_windows_error(detail_out, error_code);
            }
        }
    }

    if (OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    *token_out = token;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int account_windows_read_token(HANDLE token, const cplat_account_kind kind, cplat_account_id *id_out,
                                      cplat_error *detail_out)
{
    account_windows_token_buffer buffer;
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

static cplat_account_kind account_windows_kind_from_use(const SID_NAME_USE use, PSID sid)
{
    if (use == SidTypeUser)
    {
        return CPLAT_ACCOUNT_KIND_USER;
    }

    /*
     * サービスの実行ユーザーになる 3 つの SID は、種別が SidTypeWellKnownGroup でも USER として扱う。
     * see: https://learn.microsoft.com/en-us/windows/win32/services/localsystem-account
     * see: https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-iswellknownsid
     */
    if (use == SidTypeWellKnownGroup &&
        (IsWellKnownSid(sid, WinLocalSystemSid) != FALSE || IsWellKnownSid(sid, WinLocalServiceSid) != FALSE ||
         IsWellKnownSid(sid, WinNetworkServiceSid) != FALSE))
    {
        return CPLAT_ACCOUNT_KIND_USER;
    }

    if (use == SidTypeGroup || use == SidTypeAlias || use == SidTypeWellKnownGroup)
    {
        return CPLAT_ACCOUNT_KIND_GROUP;
    }

    return CPLAT_ACCOUNT_KIND_NONE;
}

#endif /* PLATFORM_WINDOWS */
