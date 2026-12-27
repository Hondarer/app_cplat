/**
 *******************************************************************************
 *  @file           named_pipe_windows.c
 *  @brief          Windows の名前付きパイプの作成と、接続相手の識別を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/24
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
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>

    #include <cplat/account/account_internal.h>
    #include <cplat/account/security_windows.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/net/named_pipe_windows.h>
    #include <cplat/runtime/abort.h>
    #include <cplat/win32/win32.h>

    /** OS が送信と受信のそれぞれに割り当てるバッファーの大きさ [byte]。 */
    #define NAMED_PIPE_QUOTA_SIZE 65536U

    /** cplat_named_pipe_create() の flags に指定できるすべてのビット。 */
    #define NAMED_PIPE_DEFINED_FLAGS (CPLAT_NAMED_PIPE_OWNER_ONLY | CPLAT_NAMED_PIPE_FIRST_INSTANCE)

/**
 *  @brief          サーバー側のハンドルから、クライアントの識別子を取得します。
 *  @param[in]      pipe       サーバー側のハンドル。
 *  @param[in]      kind       識別子の種別。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_WOULD_BLOCK 、または OS の失敗に対応する結果コードを返します。
 */
static int named_pipe_read_client(HANDLE pipe, cplat_account_kind kind, cplat_account_id *id_out,
                                  cplat_error *detail_out);

/**
 *  @brief          クライアント側のハンドルから、パイプの所有者をサーバーのユーザーの識別子として取得します。
 *  @param[in]      pipe       クライアント側のハンドル。
 *  @param[out]     id_out     識別子の格納先。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK 、所有者を識別子として扱えない場合は @ref CPLAT_ERR_UNKNOWN 、
 *                  または OS の失敗に対応する結果コードを返します。
 */
static int named_pipe_read_server(HANDLE pipe, cplat_account_id *id_out, cplat_error *detail_out);

/**
 *  @brief          呼び出しの前からの偽装へスレッドを戻し、控えたトークンを閉じます。戻せない場合は異常終了します。
 *  @param[in]      previous 控えたトークン。偽装していなかった場合は NULL を渡し、何もしません。
 */
static void named_pipe_restore_thread_token(HANDLE previous);

/* Doxygen コメントは、宣言に記載 */

int cplat_named_pipe_create(const char *name, const uint32_t flags, const cplat_account_id *allowed_client,
                            HANDLE *pipe_out, cplat_error *detail_out)
{
    cplat_internal_security security;
    SECURITY_ATTRIBUTES *attributes = NULL;
    DWORD open_mode = PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED;
    HANDLE pipe;

    if (name == NULL || name[0] == '\0' || pipe_out == NULL || (flags & ~NAMED_PIPE_DEFINED_FLAGS) != 0U)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    if (allowed_client != NULL &&
        ((flags & CPLAT_NAMED_PIPE_OWNER_ONLY) == 0U ||
         (allowed_client->kind != CPLAT_ACCOUNT_KIND_USER && allowed_client->kind != CPLAT_ACCOUNT_KIND_GROUP)))
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    if ((flags & CPLAT_NAMED_PIPE_FIRST_INSTANCE) != 0U)
    {
        open_mode |= FILE_FLAG_FIRST_PIPE_INSTANCE;
    }

    if ((flags & CPLAT_NAMED_PIPE_OWNER_ONLY) != 0U)
    {
        const int ret = cplat_internal_security_init_owner_only_pipe(&security, allowed_client, detail_out);

        if (ret != CPLAT_OK)
        {
            return ret;
        }

        attributes = &security.attributes;
    }

    /*
     * 属性が NULL の場合も、ハンドルは継承されない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createnamedpipew
     */
    pipe =
        CreateNamedPipeU(name, open_mode, PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS,
                         PIPE_UNLIMITED_INSTANCES, NAMED_PIPE_QUOTA_SIZE, NAMED_PIPE_QUOTA_SIZE, 0U, attributes);
    if (pipe == INVALID_HANDLE_VALUE)
    {
        const DWORD error_code = GetLastError();

        /*
         * 最初のインスタンスの指定では、同じ名前のパイプがある場合に ERROR_ACCESS_DENIED で失敗する。
         * see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-createnamedpipew
         */
        if ((flags & CPLAT_NAMED_PIPE_FIRST_INSTANCE) != 0U && error_code == ERROR_ACCESS_DENIED)
        {
            return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_BUSY);
        }

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    *pipe_out = pipe;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_named_pipe_get_peer_account(HANDLE pipe, const cplat_account_kind kind, cplat_account_id *id_out,
                                      cplat_error *detail_out)
{
    DWORD pipe_flags = 0U;

    if (pipe == NULL || pipe == INVALID_HANDLE_VALUE || id_out == NULL ||
        (kind != CPLAT_ACCOUNT_KIND_USER && kind != CPLAT_ACCOUNT_KIND_GROUP))
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

    /* see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-getnamedpipeinfo */
    if (GetNamedPipeInfo(pipe, &pipe_flags, NULL, NULL, NULL) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    if ((pipe_flags & PIPE_SERVER_END) != 0U)
    {
        return named_pipe_read_client(pipe, kind, id_out, detail_out);
    }

    /* クライアント側から読めるのは、パイプの所有者だけである。グループは、信頼できる値を得られない。 */
    if (kind == CPLAT_ACCOUNT_KIND_GROUP)
    {
        return cplat_internal_error_report_errno(detail_out, ENOTSUP);
    }

    return named_pipe_read_server(pipe, id_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int named_pipe_read_client(HANDLE pipe, const cplat_account_kind kind, cplat_account_id *id_out,
                                  cplat_error *detail_out)
{
    HANDLE previous = NULL;
    HANDLE token = NULL;
    DWORD error_code = ERROR_SUCCESS;
    int ret;

    /*
     * RevertToSelf() は、呼び出しの前からの偽装も外し、プロセスのユーザーに戻す。
     * 呼び出し元の権限を広げないよう、偽装中の場合はトークンを控え、終わりに戻す。
     * トークンを開けるかは、偽装中のユーザーではなくプロセスのユーザーで判定させる (OpenAsSelf を TRUE)。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-openthreadtoken
     */
    if (OpenThreadToken(GetCurrentThread(), TOKEN_IMPERSONATE, TRUE, &previous) == FALSE)
    {
        error_code = GetLastError();
        if (error_code != ERROR_NO_TOKEN)
        {
            return cplat_internal_error_report_windows_error(detail_out, error_code);
        }

        previous = NULL;
    }

    /* see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient */
    if (ImpersonateNamedPipeClient(pipe) == FALSE)
    {
        error_code = GetLastError();
        named_pipe_restore_thread_token(previous);

        /*
         * データを読む前は、相手を偽装できない場合がある。
         * see: https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--1300-1699-
         */
        if (error_code == ERROR_CANNOT_IMPERSONATE)
        {
            return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_WOULD_BLOCK);
        }

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    /*
     * 偽装している間は、トークンを開くだけにし、内容は偽装を解除した後に読む。
     * 識別のレベルで接続した相手のトークンは、プロセスのユーザーで判定させないと開けない。
     */
    if (OpenThreadToken(GetCurrentThread(), TOKEN_QUERY, TRUE, &token) == FALSE)
    {
        error_code = GetLastError();
        token = NULL;
    }

    /*
     * 解除に失敗すると、スレッドが相手のユーザーのまま動き続けるため、続行せずにプロセスを終了する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-reverttoself
     */
    if (RevertToSelf() == FALSE)
    {
        CPLAT_ABORT("名前付きパイプの相手の偽装を解除できません");
    }

    named_pipe_restore_thread_token(previous);

    if (token == NULL)
    {
        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    ret = cplat_internal_account_id_from_token(token, kind, id_out, detail_out);
    (void)CloseHandle(token); /* 識別子の取得を終えた後の解放で結果が変わらないため、戻り値は明示的に破棄する */

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

static int named_pipe_read_server(HANDLE pipe, cplat_account_id *id_out, cplat_error *detail_out)
{
    PSECURITY_DESCRIPTOR descriptor = NULL;
    PSID owner = NULL;
    cplat_account_id id;
    DWORD result;
    int ret;

    memset(&id, 0, sizeof(id));

    /*
     * サーバーのプロセスは、別のログオンで昇格した同じユーザーや LocalSystem の場合に開けない。
     * パイプの所有者は、接続したクライアントが常に読め、特権がなければ自分以外のユーザーに偽れない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-getsecurityinfo
     * see: https://learn.microsoft.com/en-us/windows/win32/api/aclapi/nf-aclapi-setnamedsecurityinfow
     */
    result = GetSecurityInfo(pipe, SE_KERNEL_OBJECT, OWNER_SECURITY_INFORMATION, &owner, NULL, NULL, NULL, &descriptor);
    if (result != ERROR_SUCCESS)
    {
        return cplat_internal_error_report_windows_error(detail_out, result);
    }

    if (owner == NULL || IsValidSid(owner) == FALSE)
    {
        ret = CPLAT_ERR_UNKNOWN;
    }
    else
    {
        ret =
            cplat_internal_account_id_from_sid_bytes(owner, (size_t)GetLengthSid(owner), CPLAT_ACCOUNT_KIND_USER, &id);
    }

    (void)LocalFree(descriptor); /* 識別子の取得を終えた後の解放で結果が変わらないため、戻り値は明示的に破棄する */

    if (ret != CPLAT_OK)
    {
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    *id_out = id;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static void named_pipe_restore_thread_token(HANDLE previous)
{
    if (previous == NULL)
    {
        return;
    }

    /*
     * 戻せない場合は、呼び出し元が想定と異なるユーザーで動き続けるため、続行せずにプロセスを終了する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadtoken
     */
    if (SetThreadToken(NULL, previous) == FALSE)
    {
        CPLAT_ABORT("スレッドの元の偽装へ戻せません");
    }

    (void)CloseHandle(previous); /* 元の偽装へ戻した後の解放で結果が変わらないため、戻り値は明示的に破棄する */
}

#endif /* PLATFORM_WINDOWS */
