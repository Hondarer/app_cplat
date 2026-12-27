/**
 *******************************************************************************
 *  @file           session_windows.c
 *  @brief          ログイン セッションの Windows 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/01
 *  @version        1.0.0
 *
 *  Remote Desktop Services のセッションを、WTS の関数で列挙します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
    #include <wtsapi32.h>

    #include <assert.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <string.h>
    #include <wchar.h>

    #include <cplat/account/account.h>
    #include <cplat/account/account_internal.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/result.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/runtime/process_internal.h>
    #include <cplat/session/session.h>
    #include <cplat/session/session_id.h>
    #include <cplat/session/session_windows.h>

    /* WTS の関数は Wtsapi32.lib に含まれる。 */
    #if defined(COMPILER_MSVC)
        #pragma comment(lib, "Wtsapi32.lib")
    #endif /* COMPILER_MSVC */

    /** WTSGetActiveConsoleSessionId() が、アクティブなコンソールのセッションがない場合に返す値。 */
    #define SESSION_WINDOWS_NO_ACTIVE_SESSION 0xFFFFFFFFUL

/** TokenLogonSid の問い合わせ結果を受ける領域。SID の実体を同じ領域の後ろに収める。 */
typedef union session_windows_logon_sid_buffer
{
    TOKEN_GROUPS groups;                                                       /**< TokenLogonSid の結果。 */
    BYTE bytes[sizeof(TOKEN_GROUPS) + sizeof(void *) + SECURITY_MAX_SID_SIZE]; /**< 領域の大きさを定める。 */
} session_windows_logon_sid_buffer;

    /** desktop が NULL の場合に、STARTUPINFO の lpDesktop へ指定するデスクトップ名 (UTF-8)。 */
    #define SESSION_WINDOWS_DEFAULT_DESKTOP "winsta0\\default"

    /** セッション番号の 10 進表記の長さの上限 [byte] (終端 NUL を含まない。UINT32_MAX は 10 桁)。 */
    #define SESSION_WINDOWS_ID_MAX_LEN 10U

    /** セッション番号の 10 進表記を入れる配列の容量 [byte] (終端 NUL を含む)。 */
    #define SESSION_WINDOWS_ID_TEXT_SIZE (SESSION_WINDOWS_ID_MAX_LEN + 1U)

static_assert(SESSION_WINDOWS_ID_MAX_LEN == 10U && SESSION_WINDOWS_ID_TEXT_SIZE == 11U,
              "UINT32_MAX は 10 桁で、終端 NUL を加えて 11 [byte] であること");

    /** 「ドメイン\名前」を組み立てる UTF-16 の配列の要素数 [wchar_t] (終端 NUL を含む。ドメイン名と名前が各 256 文字、区切りと終端を含む)。 */
    #define SESSION_WINDOWS_ACCOUNT_NAME_WCHAR_COUNT 515U

/**
 *  @brief          1 件のセッションの情報を組み立てます。
 *  @param[in]      wts_info WTSEnumerateSessionsW() が返したセッションの情報。
 *  @param[out]     info_out 情報の格納先。
 *
 *  ユーザーやリモートの情報を得られない場合は、ユーザーを未設定、リモートでないものとして情報を作ります。
 */
static void session_windows_build_info(const WTS_SESSION_INFOW *wts_info, cplat_session_info *info_out);

/**
 *  @brief          セッション番号を、セッション識別子の文字列 (10 進) にします。
 *  @param[in]      number    セッション番号。
 *  @param[out]     id_out    識別子の格納先。
 */
static void session_windows_format_id(DWORD number, cplat_session_id *id_out);

/**
 *  @brief          WTS の状態を、cplat の状態へ変換します。
 *  @param[in]      state WTS のセッションの状態。
 *  @return         @ref cplat_session_state の値を返します。
 */
static cplat_session_state session_windows_convert_state(WTS_CONNECTSTATE_CLASS state);

/**
 *  @brief          セッションのユーザーの識別子を求めます。
 *  @param[in]      session_number セッション番号。
 *  @param[out]     user_out       識別子の格納先。得られない場合は書き換えません。
 *  @param[out]     has_user_out   ユーザー名が空でなければ 1、空なら 0 の格納先。
 *
 *  ユーザー名が空の場合は、ドメイン名を問い合わせません。\n
 *  `WTSUserName` と `WTSDomainName` から `ドメイン\名前` を作り、`cplat_account_lookup_name()` で識別子にします。
 */
static void session_windows_resolve_user(DWORD session_number, cplat_account_id *user_out, int *has_user_out);

/**
 *  @brief          WTSQuerySessionInformationW() で、文字列の情報を得ます。
 *  @param[in]      session_number セッション番号。
 *  @param[in]      info_class     問い合わせる情報の種類。
 *  @param[out]     text_out       OS が確保した文字列の格納先。成功時は WTSFreeMemory() で解放してください。
 *  @return         成功なら 1、失敗なら 0 を返します。
 */
static int session_windows_query_text(DWORD session_number, WTS_INFO_CLASS info_class, LPWSTR *text_out);

/**
 *  @brief          セッションがリモートかを返します。
 *  @param[in]      session_number セッション番号。
 *  @return         `WTSClientProtocolType` が 0 以外なら 1、それ以外 (問い合わせの失敗を含む) は 0 を返します。
 */
static int session_windows_is_remote(DWORD session_number);

/**
 *  @brief          セッション識別子の形式を検査します。
 *  @param[in]      session_id 識別子。NULL 可。
 *  @return         10 進の数字だけで 10 桁以下、かつ `UINT32_MAX` 以下なら 1、それ以外は 0 を返します。
 */
static int session_windows_is_valid_session_id(const cplat_session_id *session_id);

/**
 *  @brief          セッション識別子を、セッション番号へ変換します。
 *  @param[in]      session_id    識別子。NULL 可。
 *  @param[out]     number_out    セッション番号の格納先。成功した場合だけ書き換えます。
 *  @return         形式が正しければ 1、それ以外は 0 を返します。
 *
 *  10 進の数字だけで 10 桁以下、かつ `UINT32_MAX` 以下の識別子を受け付けます。
 */
static int session_windows_parse_session_number(const cplat_session_id *session_id, DWORD *number_out);

/**
 *  @brief          主トークンのハンドルを所有する、セッション向けのトークンを作ります。
 *  @param[in]      handle     主トークンのハンドル。成功時は、トークンが所有します。
 *  @param[in]      session_id 対象のセッション。
 *  @param[out]     token_out  トークンの格納先。成功した場合だけ書き換えます。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 *
 *  失敗した場合は、ハンドルを閉じます。
 */
static int session_windows_adopt_bound_token(HANDLE handle, const cplat_session_id *session_id,
                                             cplat_account_token **token_out, cplat_error *detail_out);

/**
 *  @brief          WTSQueryUserToken() でユーザーのトークンを得ます。
 *  @param[in]      session_number セッション番号。
 *  @param[out]     handle_out     トークンのハンドルの格納先。成功した場合だけ書き換えます。
 *  @param[out]     detail_out     エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 *
 *  `ERROR_NO_TOKEN` (ユーザーがいない) と `ERROR_CTX_WINSTATION_NOT_FOUND` (セッションがない) は
 *  @ref CPLAT_ERR_NOT_FOUND にします。
 */
static int session_windows_query_user_token(DWORD session_number, HANDLE *handle_out, cplat_error *detail_out);

/**
 *  @brief          WTSQueryUserToken() が返したトークンを昇格版へ置き換えます。
 *  @param[in,out]  handle     対象のトークンのハンドル。置き換えた場合は閉じます。
 *  @param[out]     handle_out 返すハンドルの格納先。成功した場合だけ書き換えます。
 *  @param[out]     detail_out エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 *
 *  失敗した場合は、@p handle を閉じます。
 */
static int session_windows_select_elevation(HANDLE handle, HANDLE *handle_out, cplat_error *detail_out);

/**
 *  @brief          対象のセッションのログオン SID を得ます。
 *  @param[in]      session_number セッション番号。
 *  @param[out]     buffer_out     ログオン SID を収める領域。成功時は、`groups.Groups[0].Sid` が領域内を指します。
 *  @param[out]     detail_out     エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 *
 *  `WTSQueryUserToken()` で得たトークンの `TokenLogonSid` を取り出し、トークンを閉じます。
 */
static int session_windows_get_logon_sid(DWORD session_number, session_windows_logon_sid_buffer *buffer_out,
                                         cplat_error *detail_out);

/**
 *  @brief          ログオンで得たトークンへ、対象のセッション番号を設定してセッション向けのトークンにします。
 *  @param[in]      handle         主トークンのハンドル。成功時は、トークンが所有します。
 *  @param[in]      session_number セッション番号。
 *  @param[in]      session_id     対象のセッション。
 *  @param[out]     token_out      トークンの格納先。成功した場合だけ書き換えます。
 *  @param[out]     detail_out     エラー詳細の格納先。NULL 可。
 *  @return         @ref CPLAT_OK または失敗に対応する結果コードを返します。
 *
 *  失敗した場合は、ハンドルを閉じます。
 */
static int session_windows_bind_logon_token(HANDLE handle, DWORD session_number, const cplat_session_id *session_id,
                                            cplat_account_token **token_out, cplat_error *detail_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_session_enumerate(cplat_session_info *sessions_out, const size_t capacity, size_t *count_out,
                            cplat_error *detail_out)
{
    WTS_SESSION_INFOW *wts_infos = NULL;
    DWORD wts_count = 0;
    size_t total = 0U;
    DWORD index;

    if (count_out == NULL || (sessions_out == NULL && capacity != 0U))
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &wts_infos, &wts_count) == FALSE)
    {
        return cplat_internal_error_report_windows_error(detail_out, GetLastError());
    }

    for (index = 0; index < wts_count; index++)
    {
        /* リスナーのセッションは含めない。 */
        if (wts_infos[index].State == WTSListen)
        {
            continue;
        }

        if (total < capacity)
        {
            session_windows_build_info(&wts_infos[index], &sessions_out[total]);
        }

        total++;
    }

    WTSFreeMemory(wts_infos);

    *count_out = total;

    if (total > capacity)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_get_active_console(cplat_session_id *session_id_out, cplat_error *detail_out)
{
    DWORD session_number;

    if (session_id_out == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    session_number = WTSGetActiveConsoleSessionId();
    if (session_number == SESSION_WINDOWS_NO_ACTIVE_SESSION)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_NOT_FOUND;
    }

    session_windows_format_id(session_number, session_id_out);

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_token_open_user(const cplat_session_id *session_id, cplat_account_token **token_out,
                                  cplat_error *detail_out)
{
    DWORD session_number = 0;
    HANDLE queried = NULL;
    int ret;

    if (token_out == NULL || session_windows_parse_session_number(session_id, &session_number) == 0)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    ret = session_windows_query_user_token(session_number, &queried, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return session_windows_adopt_bound_token(queried, session_id, token_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_windows_token_open_elevated(const cplat_session_id *session_id, cplat_account_token **token_out,
                                              cplat_error *detail_out)
{
    DWORD session_number = 0;
    HANDLE queried = NULL;
    HANDLE selected = NULL;
    int ret;

    if (token_out == NULL || session_windows_parse_session_number(session_id, &session_number) == 0)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    ret = session_windows_query_user_token(session_number, &queried, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = session_windows_select_elevation(queried, &selected, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return session_windows_adopt_bound_token(selected, session_id, token_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_windows_token_logon(const cplat_session_id *session_id, const char *name, const char *password,
                                      cplat_account_token **token_out, cplat_error *detail_out)
{
    session_windows_logon_sid_buffer logon_sid;
    DWORD session_number = 0;
    HANDLE handle = NULL;
    int ret;

    if (token_out == NULL || session_windows_parse_session_number(session_id, &session_number) == 0 || name == NULL ||
        name[0] == '\0' || password == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    /*
     * サービスは対象のセッションのウィンドウ ステーションとデスクトップの ACL を変更できないため、
     * そのセッションのログオン SID をログオンの時点でトークンへ加え、既存の ACL のままで描画できるようにする。
     * see: https://learn.microsoft.com/en-us/windows/win32/winstation/window-station-security-and-access-rights
     * see: https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsalogonuser
     */
    ret = session_windows_get_logon_sid(session_number, &logon_sid, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret =
        cplat_internal_account_lsa_logon_password(name, password, logon_sid.groups.Groups[0].Sid, &handle, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return session_windows_bind_logon_token(handle, session_number, session_id, token_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_windows_token_from_id(const cplat_session_id *session_id, const cplat_account_id *id,
                                        cplat_account_token **token_out, cplat_error *detail_out)
{
    session_windows_logon_sid_buffer logon_sid;
    DWORD session_number = 0;
    HANDLE handle = NULL;
    int ret;

    if (token_out == NULL || session_windows_parse_session_number(session_id, &session_number) == 0 || id == NULL ||
        id->kind != CPLAT_ACCOUNT_KIND_USER)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *token_out = NULL;

    ret = session_windows_get_logon_sid(session_number, &logon_sid, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = cplat_internal_account_lsa_logon_s4u(id, logon_sid.groups.Groups[0].Sid, &handle, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return session_windows_bind_logon_token(handle, session_number, session_id, token_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_session_process_start(const cplat_session_process_options *options, cplat_process **process_out,
                                cplat_process_start_stage *stage_out, cplat_error *detail_out)
{
    static const cplat_process_identity zero_identity = {0};
    cplat_internal_process_launch launch = {NULL, 0, 0, NULL, NULL};
    DWORD session_number = 0UL;
    DWORD token_session_number = 0UL;

    if (options == NULL || process_out == NULL || session_windows_is_valid_session_id(&options->session_id) == 0 ||
        options->token == NULL || options->pad != 0U ||
        (options->flags & ~CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT) != 0U ||
        memcmp(&options->process.identity, &zero_identity, sizeof(zero_identity)) != 0)
    {
        if (stage_out != NULL)
        {
            *stage_out = CPLAT_PROCESS_START_STAGE_PREPARE;
        }

        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *process_out = NULL;

    /* セッション向けでないトークンと、別のセッション向けのトークンは受け付けない。
       セッション番号の表記の違い (例: "02" と "2") を同じものとして比べるため、番号で比べる。 */
    if (options->token->session_bound == 0 ||
        session_windows_parse_session_number(&options->token->bound_session, &token_session_number) == 0 ||
        session_windows_parse_session_number(&options->session_id, &session_number) == 0 ||
        token_session_number != session_number)
    {
        if (stage_out != NULL)
        {
            *stage_out = CPLAT_PROCESS_START_STAGE_PREPARE;
        }

        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_PERMISSION_DENIED;
    }

    launch.token = options->token;
    launch.load_user_environment = ((options->flags & CPLAT_SESSION_PROCESS_FLAG_NO_USER_ENVIRONMENT) == 0U) ? 1 : 0;
    launch.desktop = (options->desktop != NULL) ? options->desktop : SESSION_WINDOWS_DEFAULT_DESKTOP;
    launch.session_env = NULL;

    return cplat_internal_process_start_launch(&options->process, &launch, process_out, stage_out, detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static void session_windows_build_info(const WTS_SESSION_INFOW *wts_info, cplat_session_info *info_out)
{
    int has_user = 0;

    memset(info_out, 0, sizeof(*info_out));
    session_windows_format_id(wts_info->SessionId, &info_out->session_id);
    info_out->state = session_windows_convert_state(wts_info->State);

    session_windows_resolve_user(wts_info->SessionId, &info_out->user, &has_user);

    if (has_user == 0)
    {
        info_out->state = CPLAT_SESSION_STATE_NO_USER;
    }

    if (session_windows_is_remote(wts_info->SessionId) != 0)
    {
        info_out->flags |= CPLAT_SESSION_FLAG_REMOTE;
    }
}

/* Doxygen コメントは、宣言に記載 */

static void session_windows_format_id(const DWORD number, cplat_session_id *id_out)
{
    char digits[SESSION_WINDOWS_ID_TEXT_SIZE];
    size_t digit_count = 0U;
    size_t index;
    DWORD rest = number;

    memset(id_out, 0, sizeof(*id_out));

    do
    {
        digits[digit_count] = (char)('0' + (int)(rest % 10UL));
        digit_count++;
        rest /= 10UL;
    } while (rest != 0UL);

    digits[digit_count] = '\0';

    for (index = 0U; index < digit_count; index++)
    {
        id_out->text[index] = digits[digit_count - 1U - index];
    }
}

/* Doxygen コメントは、宣言に記載 */

static cplat_session_state session_windows_convert_state(const WTS_CONNECTSTATE_CLASS state)
{
    if (state == WTSActive)
    {
        return CPLAT_SESSION_STATE_ACTIVE;
    }

    if (state == WTSDisconnected)
    {
        return CPLAT_SESSION_STATE_DISCONNECTED;
    }

    return CPLAT_SESSION_STATE_OTHER;
}

/* Doxygen コメントは、宣言に記載 */

static void session_windows_resolve_user(const DWORD session_number, cplat_account_id *user_out, int *has_user_out)
{
    LPWSTR user_name = NULL;
    LPWSTR domain_name = NULL;
    wchar_t full_name[SESSION_WINDOWS_ACCOUNT_NAME_WCHAR_COUNT];
    char utf8_name[CPLAT_ACCOUNT_NAME_SIZE];
    size_t user_wchar_len;
    size_t domain_wchar_len = 0U;
    int has_domain = 0;

    *has_user_out = 0;

    if (session_windows_query_text(session_number, WTSUserName, &user_name) == 0)
    {
        return;
    }

    user_wchar_len = wcslen(user_name);
    if (user_wchar_len == 0U)
    {
        WTSFreeMemory(user_name);

        return;
    }

    *has_user_out = 1;

    if (session_windows_query_text(session_number, WTSDomainName, &domain_name) != 0)
    {
        has_domain = 1;
        domain_wchar_len = wcslen(domain_name);
    }

    /* 名前が配列に収まらない場合は、識別子を求めずに未設定のままにする。 */
    if (user_wchar_len + domain_wchar_len + 2U > SESSION_WINDOWS_ACCOUNT_NAME_WCHAR_COUNT)
    {
        if (has_domain != 0)
        {
            WTSFreeMemory(domain_name);
        }

        WTSFreeMemory(user_name);

        return;
    }

    if (domain_wchar_len != 0U)
    {
        wmemcpy(full_name, domain_name, domain_wchar_len);
        full_name[domain_wchar_len] = L'\\';
        wmemcpy(&full_name[domain_wchar_len + 1U], user_name, user_wchar_len + 1U);
    }
    else
    {
        wmemcpy(full_name, user_name, user_wchar_len + 1U);
    }

    if (has_domain != 0)
    {
        WTSFreeMemory(domain_name);
    }

    WTSFreeMemory(user_name);

    if (cplat_wstr_to_utf8(utf8_name, sizeof(utf8_name), NULL, full_name) == CPLAT_OK)
    {
        cplat_account_id user;

        memset(&user, 0, sizeof(user));

        /* 名前の検索に失敗した場合は、識別子を未設定のままにする。 */
        if (cplat_account_lookup_name(utf8_name, CPLAT_ACCOUNT_KIND_USER, &user, NULL) == CPLAT_OK)
        {
            *user_out = user;
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_query_text(const DWORD session_number, const WTS_INFO_CLASS info_class, LPWSTR *text_out)
{
    LPWSTR buffer = NULL;
    DWORD bytes = 0;

    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, session_number, info_class, &buffer, &bytes) == FALSE)
    {
        return 0;
    }

    if (buffer == NULL)
    {
        return 0;
    }

    *text_out = buffer;

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_is_remote(const DWORD session_number)
{
    LPWSTR buffer = NULL;
    DWORD bytes = 0;
    int remote = 0;

    if (WTSQuerySessionInformationW(WTS_CURRENT_SERVER_HANDLE, session_number, WTSClientProtocolType, &buffer,
                                    &bytes) == FALSE)
    {
        return 0;
    }

    if (buffer != NULL)
    {
        /* WTSClientProtocolType は USHORT の値で返る。0 はコンソール。 */
        if (bytes >= sizeof(USHORT))
        {
            USHORT protocol;

            memcpy(&protocol, buffer, sizeof(protocol));

            if (protocol != 0U)
            {
                remote = 1;
            }
        }

        WTSFreeMemory(buffer);
    }

    return remote;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_is_valid_session_id(const cplat_session_id *session_id)
{
    uint64_t value = 0U;
    size_t length = 0U;

    if (session_id == NULL)
    {
        return 0;
    }

    while (length < CPLAT_SESSION_ID_TEXT_SIZE && session_id->text[length] != '\0')
    {
        if (session_id->text[length] < '0' || session_id->text[length] > '9')
        {
            return 0;
        }

        length++;

        if (length > SESSION_WINDOWS_ID_MAX_LEN)
        {
            return 0;
        }

        value = value * 10U + (uint64_t)(session_id->text[length - 1U] - '0');
    }

    if (length == 0U || length >= CPLAT_SESSION_ID_TEXT_SIZE || value > (uint64_t)UINT32_MAX)
    {
        return 0;
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_parse_session_number(const cplat_session_id *session_id, DWORD *number_out)
{
    uint64_t value = 0U;
    size_t index;

    if (session_windows_is_valid_session_id(session_id) == 0)
    {
        return 0;
    }

    for (index = 0U; session_id->text[index] != '\0'; index++)
    {
        value = value * 10U + (uint64_t)(session_id->text[index] - '0');
    }

    *number_out = (DWORD)value;

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_adopt_bound_token(HANDLE handle, const cplat_session_id *session_id,
                                             cplat_account_token **token_out, cplat_error *detail_out)
{
    cplat_account_token *token = NULL;
    int ret;

    ret = cplat_internal_account_token_adopt(handle, &token);
    if (ret != CPLAT_OK)
    {
        (void)CloseHandle(handle);
        cplat_internal_error_record_success(detail_out);

        return ret;
    }

    token->session_bound = 1;
    token->bound_session = *session_id;
    *token_out = token;

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_query_user_token(const DWORD session_number, HANDLE *handle_out, cplat_error *detail_out)
{
    HANDLE handle = NULL;

    /*
     * WTSQueryUserToken() は LocalSystem で動くサービスだけが呼べる (SE_TCB_NAME が必要)。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/wtsapi32/nf-wtsapi32-wtsqueryusertoken
     */
    if (WTSQueryUserToken(session_number, &handle) == FALSE)
    {
        const DWORD error_code = GetLastError();

        if (error_code == ERROR_NO_TOKEN || error_code == ERROR_CTX_WINSTATION_NOT_FOUND)
        {
            return cplat_internal_error_report_windows_error_as(detail_out, error_code, CPLAT_ERR_NOT_FOUND);
        }

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    *handle_out = handle;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_select_elevation(HANDLE handle, HANDLE *handle_out, cplat_error *detail_out)
{
    TOKEN_ELEVATION_TYPE elevation_type = TokenElevationTypeDefault;
    TOKEN_LINKED_TOKEN linked;
    HANDLE primary = NULL;
    DWORD returned_size = 0U;

    if (GetTokenInformation(handle, TokenElevationType, &elevation_type, (DWORD)sizeof(elevation_type),
                            &returned_size) == FALSE)
    {
        const DWORD error_code = GetLastError();

        (void)CloseHandle(handle);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    /* すでに昇格しているトークンは、そのまま返す。 */
    if (elevation_type == TokenElevationTypeFull)
    {
        *handle_out = handle;

        return CPLAT_OK;
    }

    /* 昇格版を持たないトークンは、制限付きのトークンを黙って返さずに失敗させる。 */
    if (elevation_type != TokenElevationTypeLimited)
    {
        (void)CloseHandle(handle);
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_NOT_FOUND;
    }

    memset(&linked, 0, sizeof(linked));

    if (GetTokenInformation(handle, TokenLinkedToken, &linked, (DWORD)sizeof(linked), &returned_size) == FALSE)
    {
        const DWORD error_code = GetLastError();

        (void)CloseHandle(handle);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    /* 昇格版は偽装トークンのため、主トークンへ複製する。 */
    if (DuplicateTokenEx(linked.LinkedToken, MAXIMUM_ALLOWED, NULL, SecurityImpersonation, TokenPrimary, &primary) ==
        FALSE)
    {
        const DWORD error_code = GetLastError();

        (void)CloseHandle(linked.LinkedToken);
        (void)CloseHandle(handle);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    (void)CloseHandle(linked.LinkedToken);
    (void)CloseHandle(handle);

    *handle_out = primary;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_get_logon_sid(const DWORD session_number, session_windows_logon_sid_buffer *buffer_out,
                                         cplat_error *detail_out)
{
    HANDLE user_token = NULL;
    DWORD returned_size = 0U;
    int ret;

    ret = session_windows_query_user_token(session_number, &user_token, detail_out);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    memset(buffer_out, 0, sizeof(*buffer_out));

    /* see: https://learn.microsoft.com/en-us/windows/win32/api/winnt/ne-winnt-token_information_class */
    if (GetTokenInformation(user_token, TokenLogonSid, buffer_out, (DWORD)sizeof(*buffer_out), &returned_size) == FALSE)
    {
        const DWORD error_code = GetLastError();

        (void)CloseHandle(user_token);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    (void)CloseHandle(user_token);

    /* ログオン SID を持たないトークン (セッション 0 のサービスなど) は、対象にできない。 */
    if (buffer_out->groups.GroupCount < 1U || buffer_out->groups.Groups[0].Sid == NULL)
    {
        cplat_internal_error_record_success(detail_out);

        return CPLAT_ERR_NOT_FOUND;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int session_windows_bind_logon_token(HANDLE handle, const DWORD session_number,
                                            const cplat_session_id *session_id, cplat_account_token **token_out,
                                            cplat_error *detail_out)
{
    DWORD number = session_number;

    if (SetTokenInformation(handle, TokenSessionId, &number, (DWORD)sizeof(number)) == FALSE)
    {
        const DWORD error_code = GetLastError();

        (void)CloseHandle(handle);

        return cplat_internal_error_report_windows_error(detail_out, error_code);
    }

    return session_windows_adopt_bound_token(handle, session_id, token_out, detail_out);
}
#endif /* PLATFORM_WINDOWS */
