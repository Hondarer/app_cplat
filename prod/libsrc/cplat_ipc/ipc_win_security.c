/**
 *******************************************************************************
 *  @file           ipc_win_security.c
 *  @brief          Windows のユーザーの識別とアクセス制御の補助関数を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/29
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat_ipc/ipc_win_security.h>

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/crt/stdlib.h>
    #include <sddl.h>
    #include <stdint.h>
    #include <string.h>
    #include <wchar.h>

    #pragma comment(lib, "advapi32.lib")

/**
 *  @brief          トークンのユーザー情報を、呼び出し側が cplat_free で解放するバッファーへ取得します。
 *  @param[in]      token      対象のトークン。
 *  @param[out]     user_out   ユーザー情報の格納先 (呼び出し側が cplat_free で解放する)。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int read_token_user(HANDLE token, PTOKEN_USER *user_out, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_win_get_current_user_sid_string(wchar_t *sid_out, size_t sid_chars, cplat_error *detail_out)
{
    HANDLE token = NULL;
    PTOKEN_USER user = NULL;
    LPWSTR sid_text = NULL;
    size_t length;
    int rc;

    if ((sid_out == NULL) || (sid_chars == 0U))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
    {
        cplat_error_capture_current_windows_error(detail_out);
        return CPLAT_ERR_UNKNOWN;
    }

    rc = read_token_user(token, &user, detail_out);
    CloseHandle(token);

    if (rc != CPLAT_OK)
    {
        return rc;
    }

    if (!ConvertSidToStringSidW(user->User.Sid, &sid_text))
    {
        cplat_error_capture_current_windows_error(detail_out);
        cplat_free(user);
        return CPLAT_ERR_UNKNOWN;
    }

    length = wcslen(sid_text);
    if (length >= sid_chars)
    {
        LocalFree(sid_text);
        cplat_free(user);
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    memcpy(sid_out, sid_text, (length + 1U) * sizeof(wchar_t));

    LocalFree(sid_text);
    cplat_free(user);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_win_make_owner_security(int include_system, SECURITY_ATTRIBUTES *attributes_out,
                                               PSECURITY_DESCRIPTOR *descriptor_out, cplat_error *detail_out)
{
    wchar_t sid_text[CPLAT_IPC_INTERNAL_WIN_SID_STRING_MAX];
    wchar_t sddl[CPLAT_IPC_INTERNAL_WIN_SID_STRING_MAX + 64U];
    PSECURITY_DESCRIPTOR descriptor = NULL;
    int rc;

    if ((attributes_out == NULL) || (descriptor_out == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *descriptor_out = NULL;

    rc =
        cplat_ipc_internal_win_get_current_user_sid_string(sid_text, CPLAT_IPC_INTERNAL_WIN_SID_STRING_MAX, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /*
     * 継承を無効にした DACL で、作成ユーザー (と LocalSystem) だけに全権限を許可する。
     * see: https://learn.microsoft.com/en-us/windows/win32/secauthz/security-descriptor-string-format
     * see: https://learn.microsoft.com/en-us/windows/win32/ipc/named-pipe-security-and-access-rights
     */
    if (include_system != 0)
    {
        (void)_snwprintf_s(sddl, sizeof(sddl) / sizeof(sddl[0]), _TRUNCATE, L"D:P(A;;GA;;;%ls)(A;;GA;;;SY)", sid_text);
    }
    else
    {
        (void)_snwprintf_s(sddl, sizeof(sddl) / sizeof(sddl[0]), _TRUNCATE, L"D:P(A;;GA;;;%ls)", sid_text);
    }

    sddl[(sizeof(sddl) / sizeof(sddl[0])) - 1U] = L'\0';

    if (!ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, &descriptor, NULL))
    {
        cplat_error_capture_current_windows_error(detail_out);
        return CPLAT_ERR_UNKNOWN;
    }

    attributes_out->nLength = (DWORD)sizeof(*attributes_out);
    attributes_out->lpSecurityDescriptor = descriptor;
    attributes_out->bInheritHandle = FALSE;
    *descriptor_out = descriptor;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_win_verify_process_user(DWORD process_id, cplat_error *detail_out)
{
    HANDLE self_token = NULL;
    HANDLE peer_process = NULL;
    HANDLE peer_token = NULL;
    PTOKEN_USER self_user = NULL;
    PTOKEN_USER peer_user = NULL;
    int rc = CPLAT_ERR_PERMISSION_DENIED;

    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &self_token))
    {
        cplat_error_capture_current_windows_error(detail_out);
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    /* 別のユーザーのプロセスは開けない場合がある。その場合は、同じユーザーと確認できないものとして扱う。 */
    peer_process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, process_id);
    if (peer_process == NULL)
    {
        cplat_error_capture_current_windows_error(detail_out);
        CloseHandle(self_token);
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    if (OpenProcessToken(peer_process, TOKEN_QUERY, &peer_token))
    {
        /* メモリ確保の失敗は CPLAT_ERR_OUT_OF_MEMORY で返し、それ以外の失敗は確認できないものとして扱う。 */
        int read_rc = read_token_user(self_token, &self_user, detail_out);

        if (read_rc == CPLAT_OK)
        {
            read_rc = read_token_user(peer_token, &peer_user, detail_out);
        }

        if (read_rc == CPLAT_ERR_OUT_OF_MEMORY)
        {
            rc = CPLAT_ERR_OUT_OF_MEMORY;
        }
        else if ((read_rc == CPLAT_OK) && EqualSid(self_user->User.Sid, peer_user->User.Sid))
        {
            rc = CPLAT_OK;
        }
    }

    cplat_free(peer_user);
    cplat_free(self_user);

    if (peer_token != NULL)
    {
        CloseHandle(peer_token);
    }

    CloseHandle(peer_process);
    CloseHandle(self_token);

    return rc;
}

/* Doxygen コメントは、宣言に記載 */

static int read_token_user(HANDLE token, PTOKEN_USER *user_out, cplat_error *detail_out)
{
    DWORD needed = 0U;
    PTOKEN_USER user;

    *user_out = NULL;
    (void)GetTokenInformation(token, TokenUser, NULL, 0U, &needed);

    if ((needed == 0U) || (GetLastError() != ERROR_INSUFFICIENT_BUFFER))
    {
        cplat_error_capture_current_windows_error(detail_out);
        return CPLAT_ERR_UNKNOWN;
    }

    user = (PTOKEN_USER)cplat_malloc((size_t)needed);
    if (user == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    if (!GetTokenInformation(token, TokenUser, user, needed, &needed))
    {
        cplat_error_capture_current_windows_error(detail_out);
        cplat_free(user);
        return CPLAT_ERR_UNKNOWN;
    }

    *user_out = user;

    return CPLAT_OK;
}

#else

typedef int cplat_ipc_internal_win_security_unused_t;

#endif /* PLATFORM_WINDOWS */
