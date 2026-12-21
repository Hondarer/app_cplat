/**
 *******************************************************************************
 *  @file           account_token_windows.c
 *  @brief          起動用のトークンの Windows 向け処理を実装します。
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
    #include <cplat/account/account_token.h>
    #include <cplat/account/account_token_windows.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/runtime/memory_lock.h>

/** TokenUser の問い合わせ結果を受ける領域。SID の実体を同じ領域の後ろに収める。 */
typedef union account_token_windows_user_buffer
{
    TOKEN_USER user;                                                         /**< TokenUser の結果。 */
    BYTE bytes[sizeof(TOKEN_USER) + sizeof(void *) + SECURITY_MAX_SID_SIZE]; /**< 領域の大きさを定める。 */
} account_token_windows_user_buffer;

/** 資格情報の名前を分解した結果。文字列は UTF-16 で、cplat_free() で解放する。 */
typedef struct account_token_windows_name
{
    wchar_t *user;   /**< ユーザー名。 */
    wchar_t *domain; /**< ドメイン名。NULL の場合は指定なし。 */
} account_token_windows_name;

/**
 *  @brief          資格情報の名前をユーザー名とドメイン名に分け、UTF-16 へ変換します。
 *  @param[in]      name     名前 (UTF-8)。
 *  @param[out]     parts_out 結果の格納先。成功時は account_token_windows_name_free() で解放してください。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_INVALID_ENCODING 、
 *                  @ref CPLAT_ERR_OUT_OF_MEMORY のいずれかを返します。
 *
 *  `\` を含む場合は、最初の `\` より前をドメイン名、後ろをユーザー名にします。どちらかが空なら
 *  @ref CPLAT_ERR_INVALID_ARGUMENT です。`@` を含む場合は、全体をユーザー名 (UPN) とし、ドメイン名は
 *  NULL にします。どちらも含まない場合は、ユーザー名とし、ドメイン名を `.` にします。
 */
static int account_token_windows_split_name(const char *name, account_token_windows_name *parts_out);

/**
 *  @brief          account_token_windows_split_name() の結果を解放します。
 *  @param[in,out]  parts 解放する結果。解放後は両方を NULL にします。
 */
static void account_token_windows_name_free(account_token_windows_name *parts);

/**
 *  @brief          UTF-8 の文字列の一部を UTF-16 へ変換します。
 *  @param[in]      text   先頭の文字。
 *  @param[in]      len    変換する長さ [byte]。
 *  @param[out]     wide_out 結果の格納先。成功時は cplat_free() で解放してください。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ENCODING 、@ref CPLAT_ERR_OUT_OF_MEMORY の
 *                  いずれかを返します。
 */
static int account_token_windows_convert_part(const char *text, size_t len, wchar_t **wide_out);

/**
 *  @brief          ユーザーの識別子が SID として正しいかを確かめます。
 *  @param[in]      id 確かめる識別子。NULL を渡してはなりません。
 *  @return         @ref CPLAT_OK または @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
 *
 *  OS の関数を使わない共通の変換で形を検査し、続けて `IsValidSid()` と `GetLengthSid()` で確かめます。
 */
static int account_token_windows_check_user_sid(const cplat_account_id *id);

/* Doxygen コメントは、宣言に記載 */

int cplat_account_token_windows_logon(const char *name, const char *password, cplat_account_token **token_out,
                                      cplat_error *detail_out)
{
    account_token_windows_name parts = {NULL, NULL};
    wchar_t *wide_password = NULL;
    HANDLE handle = NULL;
    BOOL succeeded;
    DWORD error_code = 0U;
    int ret;

    if (name == NULL || name[0] == '\0' || password == NULL || token_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 名前の書式の検証を終えてから、処理を始める前に出力先を NULL にする。 */
    ret = account_token_windows_split_name(name, &parts);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    *token_out = NULL;

    ret = cplat_utf8_to_wstr_alloc(&wide_password, password);
    if (ret != CPLAT_OK)
    {
        account_token_windows_name_free(&parts);
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    succeeded = LogonUserW(parts.user, parts.domain, wide_password, LOGON32_LOGON_INTERACTIVE, LOGON32_PROVIDER_DEFAULT,
                           &handle);
    if (succeeded == FALSE)
    {
        error_code = GetLastError();
    }

    /* パスワードを含む領域は、解放の前に消去する。 */
    cplat_secure_zero(wide_password, (wcslen(wide_password) + 1U) * sizeof(wchar_t));
    cplat_free(wide_password);
    account_token_windows_name_free(&parts);

    if (succeeded == FALSE)
    {
        /* 資格情報の誤りは ERROR_LOGON_FAILURE で返る。cplat では PERMISSION_DENIED として扱う。 */
        if (error_code == ERROR_LOGON_FAILURE)
        {
            return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_PERMISSION_DENIED);
        }

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    ret = cplat_internal_account_token_adopt(handle, token_out);
    if (ret != CPLAT_OK)
    {
        (void)CloseHandle(handle);
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_token_from_id(const cplat_account_id *id, cplat_account_token **token_out, cplat_error *detail_out)
{
    HANDLE handle = NULL;
    int ret;

    if (id == NULL || token_out == NULL || id->kind != CPLAT_ACCOUNT_KIND_USER)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* SID の検証を終えてから、処理を始める前に出力先を NULL にする。 */
    ret = account_token_windows_check_user_sid(id);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    *token_out = NULL;

    ret = cplat_internal_account_lsa_logon_s4u(id, NULL, &handle, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = cplat_internal_account_token_adopt(handle, token_out);
    if (ret != CPLAT_OK)
    {
        (void)CloseHandle(handle);
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_account_token_get_id(const cplat_account_token *token, cplat_account_id *id_out, cplat_error *detail_out)
{
    account_token_windows_user_buffer buffer;
    DWORD returned_size = 0U;
    cplat_account_id id;
    PSID sid;
    int ret;

    if (token == NULL || id_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    memset(&buffer, 0, sizeof(buffer));

    if (GetTokenInformation(token->handle, TokenUser, &buffer, (DWORD)sizeof(buffer), &returned_size) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    sid = buffer.user.User.Sid;
    if (sid == NULL || IsValidSid(sid) == FALSE)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_UNKNOWN;
    }

    ret = cplat_internal_account_id_from_sid_bytes(sid, (size_t)GetLengthSid(sid), CPLAT_ACCOUNT_KIND_USER, &id);
    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    *id_out = id;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_account_token_dispose(cplat_account_token *token)
{
    if (token == NULL)
    {
        return;
    }

    if (token->handle != NULL)
    {
        (void)CloseHandle(token->handle);
    }

    cplat_free(token);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_account_token_adopt(HANDLE handle, cplat_account_token **token_out)
{
    cplat_account_token *token;

    if (handle == NULL || handle == INVALID_HANDLE_VALUE || token_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    token = (cplat_account_token *)cplat_calloc(1U, sizeof(*token));
    if (token == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    token->handle = handle;
    *token_out = token;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int account_token_windows_split_name(const char *name, account_token_windows_name *parts_out)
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

        ret = account_token_windows_convert_part(name, domain_length, &parts_out->domain);
        if (ret != CPLAT_OK)
        {
            return ret;
        }

        ret = account_token_windows_convert_part(user_start, strlen(user_start), &parts_out->user);
        if (ret != CPLAT_OK)
        {
            account_token_windows_name_free(parts_out);
        }

        return ret;
    }

    ret = account_token_windows_convert_part(name, strlen(name), &parts_out->user);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (strchr(name, '@') == NULL)
    {
        /* ドメイン名の `.` は、ローカルのアカウント データベースを表す。 */
        ret = account_token_windows_convert_part(".", 1U, &parts_out->domain);
        if (ret != CPLAT_OK)
        {
            account_token_windows_name_free(parts_out);
        }
    }

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static void account_token_windows_name_free(account_token_windows_name *parts)
{
    cplat_free(parts->user);
    cplat_free(parts->domain);
    parts->user = NULL;
    parts->domain = NULL;
}

/* Doxygen コメントは、宣言に記載 */

static int account_token_windows_convert_part(const char *text, const size_t len, wchar_t **wide_out)
{
    char *copy;
    int ret;

    copy = (char *)cplat_calloc(len + 1U, sizeof(*copy));
    if (copy == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    memcpy(copy, text, len);
    ret = cplat_utf8_to_wstr_alloc(wide_out, copy);
    cplat_free(copy);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int account_token_windows_check_user_sid(const cplat_account_id *id)
{
    cplat_account_id checked;
    BYTE sid[SECURITY_MAX_SID_SIZE];
    int ret;

    ret = cplat_internal_account_id_from_sid_bytes(id->value, id->size, CPLAT_ACCOUNT_KIND_USER, &checked);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    memcpy(sid, id->value, id->size);

    if (IsValidSid(sid) == FALSE || (size_t)GetLengthSid(sid) != (size_t)id->size)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return CPLAT_OK;
}

#endif /* PLATFORM_WINDOWS */
