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

#include <cplat/base/macro.h>
#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <sddl.h>

    #include <cplat/account/account.h>
    #include <cplat/crt/stdio.h>
    #include <cplat/crt/stdlib.h>
    #include <cplat/crt/wchar_conv.h>
    #include <stdint.h>

/** SDDL の文字列のうち、SID の文字列以外の分の大きさ [byte]。 */
    #define IPC_SDDL_EXTRA_SIZE 64U

/** SDDL の文字列 (UTF-8) の容量 [byte] (終端 NUL を含む)。 */
    #define IPC_SDDL_TEXT_SIZE (CPLAT_ACCOUNT_ID_TEXT_SIZE + IPC_SDDL_EXTRA_SIZE)

/** SDDL の文字列 (UTF-16) の要素数 [wchar_t] (終端 NUL を含む)。UTF-8 の文字列と同じ値を使う。 */
    #define IPC_SDDL_WCHAR_COUNT IPC_SDDL_TEXT_SIZE

/**
 *  @brief          トークンのユーザー情報を、呼び出し側が cplat_free で解放するバッファーへ取得します。
 *  @param[in]      token      対象のトークン。
 *  @param[out]     user_out   ユーザー情報の格納先 (呼び出し側が cplat_free で解放する)。
 *  @param[out]     detail_out 詳細エラーの格納先。NULL 可。
 *  @return         `CPLAT_OK` または `CPLAT_ERR_*` を返します。
 */
static int read_token_user(HANDLE token, PTOKEN_USER *user_out, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_win_get_current_user_sid_string(char *sid_out, size_t sid_size, cplat_error *detail_out)
{
    cplat_account_id user_id;
    int rc;

    if ((sid_out == NULL) || (sid_size == 0U))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    sid_out[0] = '\0';

    rc = cplat_account_get_current(CPLAT_ACCOUNT_KIND_USER, CPLAT_ACCOUNT_CURRENT_REAL, &user_id, detail_out);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    return cplat_account_id_to_string(sid_out, sid_size, &user_id);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_ipc_internal_win_make_owner_security(int include_system, SECURITY_ATTRIBUTES *attributes_out,
                                               PSECURITY_DESCRIPTOR *descriptor_out, cplat_error *detail_out)
{
    char sid_text[CPLAT_ACCOUNT_ID_TEXT_SIZE];
    char sddl_text[IPC_SDDL_TEXT_SIZE];
    wchar_t sddl[IPC_SDDL_WCHAR_COUNT];
    PSECURITY_DESCRIPTOR descriptor = NULL;
    int rc;

    if ((attributes_out == NULL) || (descriptor_out == NULL))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *descriptor_out = NULL;

    rc = cplat_ipc_internal_win_get_current_user_sid_string(sid_text, sizeof(sid_text), detail_out);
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
        rc = cplat_snprintf(sddl_text, sizeof(sddl_text), "D:P(A;;GA;;;%s)(A;;GA;;;SY)", sid_text);
    }
    else
    {
        rc = cplat_snprintf(sddl_text, sizeof(sddl_text), "D:P(A;;GA;;;%s)", sid_text);
    }

    /* 切り詰めた SDDL は別の DACL になるため、書式化と変換の切り詰めを失敗として扱う。 */
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    rc = cplat_utf8_to_wstr(sddl, CPLAT_COUNTOF(sddl), NULL, sddl_text);
    if (rc != CPLAT_OK)
    {
        return rc;
    }

    /* SDDL は直前でワイド文字列へ変換済みで、cplat に *U 版もないため、*W を直接使う。 */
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
