/**
 *******************************************************************************
 *  @file           service_windows.c
 *  @brief          クロスプラットフォーム サービス基盤の Windows 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/28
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
    #include <wtsapi32.h>

    #include <assert.h>
    #include <stdint.h>
    #include <stdio.h>
    #include <stdlib.h>
    #include <string.h>
    #include <wchar.h>

    #include <cplat/account/account.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/crt/stdio.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/runtime/elevated_process.h>
    #include <cplat/runtime/abort.h>
    #include <cplat/runtime/process.h>
    #include <cplat/runtime/shutdown_relay.h>
    #include <cplat/service/service.h>
    #include <cplat/service/service_internal.h>
    #include <cplat/service/service_session_users.h>
    #include <cplat/service/service_windows_watchdog.h>
    #include <cplat/session/session_id.h>
    #include <cplat/sync/sync.h>
    #include <cplat/win32/win32.h>

    /* WTS の関数は Wtsapi32.lib に含まれる。 */
    #if defined(COMPILER_MSVC)
        #pragma comment(lib, "Wtsapi32.lib")
    #endif /* COMPILER_MSVC */

    /** 失敗カウンターをリセットする無失敗期間 [s]。1 日 (24 時間)。 */
    #define SVC_FAILURE_RESET_PERIOD_SEC (24U * 60U * 60U)

    /** 起動開始の SERVICE_START_PENDING に付ける dwWaitHint [ms]。 */
    #define SVC_ON_START_WAIT_HINT_MS 3000U

    /** 制御ハンドラーの SERVICE_STOP_PENDING に付ける dwWaitHint [ms]。 */
    #define SVC_ON_RUN_RETURN_WAIT_HINT_MS 5000U

    /** on_run() 復帰後の SERVICE_STOP_PENDING に付ける dwWaitHint [ms]。 */
    #define SVC_ON_STOP_WAIT_HINT_MS 3000U

    /** セッション ID (DWORD の 10 進表記) を格納する作業用の配列の大きさ [byte]。 */
    #define SVC_SESSION_ID_TEXT_SIZE 16U

    /** 「ドメイン\名前」を組み立てる UTF-16 の配列の要素数 [wchar_t] (終端 NUL を含む。ドメイン名と名前が各 256 文字、区切りと終端を含む)。 */
    #define SVC_ACCOUNT_NAME_WCHAR_COUNT 515U

    /** binPath の実行ファイル パス以外の分 (引用符、空白、run_args) [byte]。 */
    #define SVC_BIN_PATH_EXTRA_SIZE 512U

    /** binPath の容量 [byte] (終端 NUL を含む)。 */
    #define SVC_BIN_PATH_SIZE (CPLAT_SERVICE_EXEC_PATH_SIZE + SVC_BIN_PATH_EXTRA_SIZE)

    /** 停止完了を待つ上限 [ms]。 */
    #define SVC_STOP_TIMEOUT_MS 30000ULL

    /** 停止状態を問い合わせる間隔 [ms]。 */
    #define SVC_STOP_POLL_INTERVAL_MS 50U

static_assert(SVC_ON_START_WAIT_HINT_MS > 0U, "start wait hint must be positive");
static_assert(SVC_ON_RUN_RETURN_WAIT_HINT_MS > 0U, "stop request wait hint must be positive");
static_assert(SVC_ON_STOP_WAIT_HINT_MS > 0U, "stop wait hint must be positive");
static_assert(SVC_SESSION_ID_TEXT_SIZE >= (10U + 1U), "session id buffer must hold 10 digits and NUL");

static const cplat_service_definition *s_def = NULL;
static SERVICE_STATUS_HANDLE s_status_handle = NULL;
static SERVICE_STATUS s_status = {0};
static cplat_local_lock *s_status_lock = NULL;
static int s_callback_exit_code = 0;
static int s_watchdog_start_failed = 0;

static int check_admin_privilege(const char *operation_name);
static void save_watchdog_timeout(const char *service_name, const DWORD timeout_ms);
static int map_win32_install_error(const DWORD err);
static int map_win32_uninstall_error(const DWORD err);
static void lock_service_status(void);
static void unlock_service_status(void);
static DWORD notify_service_status_locked(int *failed);
static DWORD set_service_status_locked(const DWORD state, const DWORD controls, const DWORD checkpoint,
                                       const DWORD wait_hint, int *failed);
static DWORD set_service_stopped_locked(const DWORD specific_exit_code, int *failed);
static void trace_service_status_failure(const DWORD state, const DWORD error, const int failed);
static void set_service_status(const DWORD state, const DWORD controls, const DWORD checkpoint, const DWORD wait_hint);
static void set_service_stopped(const DWORD specific_exit_code);
static void begin_service_stop(void);
static DWORD accepted_controls(void);
static void write_dispatcher_error(const DWORD err);
static void handle_power_event(const DWORD ev_type);
static int session_event_from_change(DWORD ev_type, cplat_service_event_type *type_out, unsigned int *flags_out);
static int make_session_id(DWORD session_number, cplat_session_id *id_out);
static int query_wts_text(DWORD session_number, WTS_INFO_CLASS info_class, LPWSTR *text_out);
static int query_session_user(DWORD session_number, cplat_account_id *user_out);
static void dispatch_session_event(DWORD session_number, cplat_service_event_type type, unsigned int event_flags);
static void handle_session_change(const DWORD ev_type, const LPVOID ev_data);
static void record_initial_session_users(void);
static DWORD WINAPI service_ctrl_handler(DWORD ctrl, DWORD ev_type, LPVOID ev_data, LPVOID context);
static VOID WINAPI service_main(DWORD argc, LPWSTR *argv);
static int wait_for_service_stop(SC_HANDLE service, int *timed_out);

/**
 *  @brief          時間幅を、ミリ秒の DWORD へ切り上げて変換します。
 *  @param[in]      span              0 以上の正規形の有限時間幅。
 *  @param[out]     milliseconds_out  変換結果。NULL 不可。失敗時は変更しません。
 *  @return         成功時は @ref CPLAT_OK 、DWORD で表せない場合は @ref CPLAT_ERR_INVALID_ARGUMENT を返します。
 */
static int timespan_to_dword_milliseconds(cplat_timespan span, DWORD *milliseconds_out);

/*
 * ============================================================
 *  OS フック実装
 * ============================================================
 */

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_ready(void)
{
    DWORD error = ERROR_SUCCESS;
    DWORD controls;
    int failed = 0;
    int starting;
    int suppressed = 0;

    if (s_status_handle == NULL)
    {
        return;
    }

    controls = accepted_controls();
    lock_service_status();

    if ((s_status.dwCurrentState == SERVICE_STOP_PENDING) || (s_status.dwCurrentState == SERVICE_STOPPED))
    {
        suppressed = 1;
    }
    else
    {
        starting = (s_status.dwCurrentState != SERVICE_RUNNING) ? 1 : 0;
        error = set_service_status_locked(SERVICE_RUNNING, controls, 0, 0, &failed);

        /* 再読込の完了でも呼ばれるため、実行中になったときだけ監視を始める。 */
        if (starting != 0)
        {
            cplat_internal_service_windows_watchdog_enter_running();
        }
    }

    unlock_service_status();

    if (suppressed != 0)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                                 "停止中のため SERVICE_RUNNING を通知しません。");
    }
    else
    {
        trace_service_status_failure(SERVICE_RUNNING, error, failed);
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_stopping(void)
{
    DWORD error;
    int failed;

    if (s_status_handle == NULL)
    {
        return;
    }

    /*
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status
     */
    lock_service_status();
    cplat_internal_service_windows_watchdog_leave_running();
    error = set_service_status_locked(SERVICE_STOP_PENDING, 0, 2, SVC_ON_STOP_WAIT_HINT_MS, &failed);
    unlock_service_status();

    trace_service_status_failure(SERVICE_STOP_PENDING, error, failed);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_reloading(void)
{
    /* SCM には reload 開始を通知する仕組みがないため、何もしない。 */
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_status(const char *text)
{
    (void)text;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_prepare_run(void)
{
    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_run(const cplat_service_definition *def, int *exit_code_out)
{
    cplat_local_lock *status_lock = NULL;
    int ret;

    /*
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatcherw
     */
    SERVICE_TABLE_ENTRYU dispatch_table[] = {{def->name, service_main}, {NULL, NULL}};

    ret = cplat_local_lock_create(&status_lock);
    if (ret != CPLAT_OK || status_lock == NULL)
    {
        if (status_lock != NULL)
        {
            cplat_local_lock_dispose(status_lock);
        }

        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "サービス ステータス ロックを生成できません。");
        return (ret != CPLAT_OK) ? ret : CPLAT_ERR_OUT_OF_MEMORY;
    }

    s_status_lock = status_lock;
    s_def = def;
    s_callback_exit_code = 0;
    s_watchdog_start_failed = 0;

    (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                             "SCM ディスパッチャーに接続します...");

    ret = CPLAT_OK;

    if (!StartServiceCtrlDispatcherU(dispatch_table))
    {
        DWORD err = GetLastError();
        (void)cplat_internal_error_report_windows_error(NULL, err);
        write_dispatcher_error(err);
        ret = CPLAT_ERR_UNKNOWN;
    }
    else if (s_watchdog_start_failed != 0)
    {
        ret = CPLAT_ERR_UNKNOWN;
    }
    else if (exit_code_out != NULL)
    {
        *exit_code_out = s_callback_exit_code;
    }

    cplat_local_lock_dispose(s_status_lock);
    s_status_lock = NULL;
    s_def = NULL;
    s_status_handle = NULL;

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_install(const cplat_service_definition *def, const cplat_service_install_options *options)
{
    SC_HANDLE scm = NULL;
    SC_HANDLE svc = NULL;
    char bin_path[SVC_BIN_PATH_SIZE];
    char exe_path[CPLAT_SERVICE_EXEC_PATH_SIZE];
    const char *description_text;
    cplat_internal_service_install_settings settings;
    DWORD restart_delay_ms = 0;
    DWORD preshutdown_timeout_ms = 0;
    DWORD watchdog_timeout_ms = 0;
    int ret;

    if (def->display_name == NULL || def->display_name[0] == '\0')
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = cplat_internal_service_resolve_install_options(options, &settings);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    description_text = (def->description != NULL) ? def->description : "";

    ret = timespan_to_dword_milliseconds(settings.preshutdown_timeout, &preshutdown_timeout_ms);
    if (ret == CPLAT_OK && settings.disable_auto_restart == 0)
    {
        ret = timespan_to_dword_milliseconds(settings.restart_delay, &restart_delay_ms);
    }

    if (ret == CPLAT_OK && settings.watchdog_enabled != 0)
    {
        ret = timespan_to_dword_milliseconds(settings.watchdog_timeout, &watchdog_timeout_ms);
    }

    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = check_admin_privilege("install");
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = cplat_process_get_executable_path(exe_path, sizeof(exe_path));
    if (ret != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "実行ファイルのパスを取得できませんでした。");
        return ret;
    }

    /*
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-createservicew
     */
    if (settings.run_args[0] == '\0')
    {
        ret = cplat_snprintf(bin_path, sizeof(bin_path), "\"%s\"", exe_path);
    }
    else
    {
        ret = cplat_snprintf(bin_path, sizeof(bin_path), "\"%s\" %s", exe_path, settings.run_args);
    }

    if (ret != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "パスの生成に失敗しました。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    scm = OpenSCManagerU(NULL, NULL, SC_MANAGER_CREATE_SERVICE);
    if (scm == NULL)
    {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "SCM へのアクセスが拒否されました。管理者として実行してください。");
        }
        else
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "OpenSCManagerU が失敗しました (エラー コード: %lu)。", err);
        }

        return map_win32_install_error(err);
    }

    svc = CreateServiceU(scm, def->name, def->display_name, SERVICE_ALL_ACCESS, SERVICE_WIN32_OWN_PROCESS,
                         SERVICE_AUTO_START, SERVICE_ERROR_NORMAL, bin_path, NULL, NULL, NULL, NULL, NULL);

    if (svc == NULL)
    {
        DWORD err = GetLastError();
        if (err == ERROR_SERVICE_EXISTS)
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "サービス '%s' は既に登録されています。", def->name);
        }
        else if (err == ERROR_ACCESS_DENIED)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "サービスの登録が拒否されました。管理者として実行してください。");
        }
        else if (err == ERROR_SERVICE_MARKED_FOR_DELETE)
        {
            (void)cplat_tracer_writef(
                cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                "サービス '%s' は削除待ち状態です。Windows を再起動してから再度実行してください。", def->name);
        }
        else
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "CreateServiceU が失敗しました (エラー コード: %lu)。", err);
        }

        ret = map_win32_install_error(err);
    }
    else
    {
        SERVICE_DESCRIPTIONA description;
        SERVICE_PRESHUTDOWN_INFO preshutdown_info;

        description.lpDescription = (char *)description_text;

        if (!ChangeServiceConfig2U(svc, SERVICE_CONFIG_DESCRIPTION, &description))
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                      "サービスの説明の設定に失敗しました (エラー コード: %lu)。", GetLastError());
        }

        preshutdown_info.dwPreshutdownTimeout = preshutdown_timeout_ms;

        if (!ChangeServiceConfig2W(svc, SERVICE_CONFIG_PRESHUTDOWN_INFO, &preshutdown_info))
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                      "PRESHUTDOWN 猶予の設定に失敗しました (エラー コード: %lu)。", GetLastError());
        }

        if (settings.disable_auto_restart == 0)
        {
            SC_ACTION restart_action;
            SERVICE_FAILURE_ACTIONSW failure_actions;
            SERVICE_FAILURE_ACTIONS_FLAG failure_flag;

            restart_action.Type = SC_ACTION_RESTART;

            /*
             * Delay は実行までの待機時間 [ms] で、0 に特別な意味はない。
             * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-sc_action
             */
            restart_action.Delay = restart_delay_ms;
            failure_actions.dwResetPeriod = SVC_FAILURE_RESET_PERIOD_SEC;
            failure_actions.lpRebootMsg = NULL;
            failure_actions.lpCommand = NULL;

            /*
             * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_failure_actionsw
             */
            failure_actions.cActions = 1;
            failure_actions.lpsaActions = &restart_action;

            if (!ChangeServiceConfig2W(svc, SERVICE_CONFIG_FAILURE_ACTIONS, &failure_actions))
            {
                (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                          "自動再起動の設定に失敗しました (エラー コード: %lu)。", GetLastError());
            }

            /*
             * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_failure_actions_flag
             */
            failure_flag.fFailureActionsOnNonCrashFailures = TRUE;

            if (!ChangeServiceConfig2W(svc, SERVICE_CONFIG_FAILURE_ACTIONS_FLAG, &failure_flag))
            {
                (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                          "自動再起動フラグの設定に失敗しました (エラー コード: %lu)。",
                                          GetLastError());
            }
        }

        if (settings.watchdog_enabled != 0)
        {
            save_watchdog_timeout(def->name, watchdog_timeout_ms);
        }

        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                                  "サービス '%s' を登録しました。", def->name);
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL, "実行ファイル: %s",
                                  bin_path);
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                                  "開始するには: sc start %s", def->name);

        (void)CloseServiceHandle(svc);
        ret = CPLAT_OK;
    }

    (void)CloseServiceHandle(scm);

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_uninstall(const cplat_service_definition *def)
{
    SC_HANDLE scm = NULL;
    SC_HANDLE svc = NULL;
    int ret;

    ret = check_admin_privilege("uninstall");
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    scm = OpenSCManagerU(NULL, NULL, SC_MANAGER_CONNECT);
    if (scm == NULL)
    {
        DWORD err = GetLastError();
        if (err == ERROR_ACCESS_DENIED)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "SCM へのアクセスが拒否されました。管理者として実行してください。");
        }
        else
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "OpenSCManagerU が失敗しました (エラー コード: %lu)。", err);
        }

        return map_win32_uninstall_error(err);
    }

    svc = OpenServiceU(scm, def->name, SERVICE_STOP | DELETE | SERVICE_QUERY_STATUS);
    if (svc == NULL)
    {
        DWORD err = GetLastError();
        if (err == ERROR_SERVICE_DOES_NOT_EXIST)
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "サービス '%s' は登録されていません。", def->name);
        }
        else if (err == ERROR_ACCESS_DENIED)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "サービスへのアクセスが拒否されました。管理者として実行してください。");
        }
        else
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "OpenServiceU が失敗しました (エラー コード: %lu)。", err);
        }

        ret = map_win32_uninstall_error(err);
    }
    else
    {
        int timed_out = 0;

        /*
         * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-deleteservice
         */
        if (!wait_for_service_stop(svc, &timed_out))
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "サービスの停止を確認できないため、削除しません。");
            (void)CloseServiceHandle(svc);
            (void)CloseServiceHandle(scm);
            return (timed_out != 0) ? CPLAT_ERR_TIMEOUT : CPLAT_ERR_UNKNOWN;
        }

        if (!DeleteService(svc))
        {
            DWORD err = GetLastError();
            if (err == ERROR_SERVICE_MARKED_FOR_DELETE)
            {
                (void)cplat_tracer_writef(
                    cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                    "サービス '%s' は削除待ち状態です。Windows を再起動してから再度実行してください。", def->name);
            }
            else
            {
                (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                          "DeleteService が失敗しました (エラー コード: %lu)。", err);
            }

            ret = map_win32_uninstall_error(err);
        }
        else
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                                      "サービス '%s' の削除を要求しました。", def->name);
            ret = CPLAT_OK;
        }

        (void)CloseServiceHandle(svc);
    }

    (void)CloseServiceHandle(scm);

    return ret;
}

/*
 * ============================================================
 *  内部ヘルパー
 * ============================================================
 */

static int check_admin_privilege(const char *operation_name)
{
    int elevated = 0;
    int ret = cplat_elevated_process_is_elevated(&elevated);

    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (elevated == 0)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "%s には管理者権限が必要です。", operation_name);
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    return CPLAT_OK;
}

static void save_watchdog_timeout(const char *service_name, const DWORD timeout_ms)
{
    wchar_t key_path[CPLAT_SERVICE_WINDOWS_WATCHDOG_KEY_PATH_WCHAR_COUNT];
    HKEY key = NULL;
    LSTATUS status;

    /*
     * SCM には生存監視の期限を登録する項目がないため、サービスのキーの Parameters に保存する。
     * see: https://learn.microsoft.com/en-us/windows/win32/services/database-of-installed-services
     */
    if (cplat_internal_service_windows_watchdog_make_key_path(
            service_name, key_path, CPLAT_SERVICE_WINDOWS_WATCHDOG_KEY_PATH_WCHAR_COUNT) != CPLAT_OK)
    {
        status = ERROR_INVALID_NAME;
    }
    else
    {
        status = RegCreateKeyExW(HKEY_LOCAL_MACHINE, key_path, 0, NULL, REG_OPTION_NON_VOLATILE, KEY_SET_VALUE, NULL,
                                 &key, NULL);
    }

    if (status == ERROR_SUCCESS)
    {
        status = RegSetValueExW(key, CPLAT_SERVICE_WINDOWS_WATCHDOG_VALUE_NAME, 0, REG_DWORD, (const BYTE *)&timeout_ms,
                                (DWORD)sizeof(timeout_ms));
        (void)RegCloseKey(key);
    }

    if (status != ERROR_SUCCESS)
    {
        (void)cplat_tracer_writef(
            cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
            "ウォッチドッグの期限を保存できません (エラー コード: %lu)。止まったサービスの検出は無効です。",
            (unsigned long)status);
    }
}

static int map_win32_install_error(const DWORD err)
{
    if (err == ERROR_ACCESS_DENIED)
    {
        return cplat_internal_error_report_windows_error_as(NULL, err, CPLAT_ERR_PERMISSION_DENIED);
    }

    if (err == ERROR_SERVICE_EXISTS)
    {
        return cplat_internal_error_report_windows_error_as(NULL, err, CPLAT_ERR_DUPLICATE_DEFINITION);
    }

    if (err == ERROR_SERVICE_MARKED_FOR_DELETE)
    {
        return cplat_internal_error_report_windows_error_as(NULL, err, CPLAT_ERR_BUSY);
    }

    return cplat_internal_error_report_windows_error(NULL, err);
}

static int map_win32_uninstall_error(const DWORD err)
{
    if (err == ERROR_ACCESS_DENIED)
    {
        return cplat_internal_error_report_windows_error_as(NULL, err, CPLAT_ERR_PERMISSION_DENIED);
    }

    if (err == ERROR_SERVICE_DOES_NOT_EXIST)
    {
        return cplat_internal_error_report_windows_error_as(NULL, err, CPLAT_ERR_NOT_FOUND);
    }

    if (err == ERROR_SERVICE_MARKED_FOR_DELETE)
    {
        return cplat_internal_error_report_windows_error_as(NULL, err, CPLAT_ERR_BUSY);
    }

    return cplat_internal_error_report_windows_error(NULL, err);
}

static void lock_service_status(void)
{
    if (s_status_lock != NULL)
    {
        if (cplat_local_lock_lock(s_status_lock, cplat_timespan_infinity()) != CPLAT_OK)
        {
            CPLAT_ABORT("サービス状態ロックを取得できません");
        }
    }
}

static void unlock_service_status(void)
{
    if (s_status_lock != NULL)
    {
        cplat_local_lock_unlock(s_status_lock);
    }
}

static DWORD notify_service_status_locked(int *failed)
{
    *failed = 0;

    if (!SetServiceStatus(s_status_handle, &s_status))
    {
        *failed = 1;
        return GetLastError();
    }

    return ERROR_SUCCESS;
}

static DWORD set_service_status_locked(const DWORD state, const DWORD controls, const DWORD checkpoint,
                                       const DWORD wait_hint, int *failed)
{
    s_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    s_status.dwCurrentState = state;
    s_status.dwControlsAccepted = controls;
    s_status.dwWin32ExitCode = NO_ERROR;
    s_status.dwServiceSpecificExitCode = 0;
    s_status.dwCheckPoint = checkpoint;
    s_status.dwWaitHint = wait_hint;

    return notify_service_status_locked(failed);
}

static DWORD set_service_stopped_locked(const DWORD specific_exit_code, int *failed)
{
    s_status.dwServiceType = SERVICE_WIN32_OWN_PROCESS;
    s_status.dwCurrentState = SERVICE_STOPPED;
    s_status.dwControlsAccepted = 0;
    s_status.dwWin32ExitCode = NO_ERROR;
    s_status.dwServiceSpecificExitCode = 0;

    if (specific_exit_code != 0)
    {
        s_status.dwWin32ExitCode = ERROR_SERVICE_SPECIFIC_ERROR;
        s_status.dwServiceSpecificExitCode = specific_exit_code;
    }

    s_status.dwCheckPoint = 0;
    s_status.dwWaitHint = 0;

    return notify_service_status_locked(failed);
}

static void trace_service_status_failure(const DWORD state, const DWORD error, const int failed)
{
    if (failed != 0)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "SetServiceStatus が失敗しました (状態: %lu、エラー コード: %lu)。", state, error);
    }
}

static void set_service_status(const DWORD state, const DWORD controls, const DWORD checkpoint, const DWORD wait_hint)
{
    DWORD error;
    int failed;

    lock_service_status();
    error = set_service_status_locked(state, controls, checkpoint, wait_hint, &failed);
    unlock_service_status();

    trace_service_status_failure(state, error, failed);
}

static void set_service_stopped(const DWORD specific_exit_code)
{
    DWORD error;
    int failed;

    lock_service_status();
    error = set_service_stopped_locked(specific_exit_code, &failed);
    unlock_service_status();

    trace_service_status_failure(SERVICE_STOPPED, error, failed);
}

static void begin_service_stop(void)
{
    DWORD error;
    int failed;

    lock_service_status();
    cplat_internal_service_windows_watchdog_leave_running();
    error = set_service_status_locked(SERVICE_STOP_PENDING, 0, 1, SVC_ON_RUN_RETURN_WAIT_HINT_MS, &failed);
    unlock_service_status();

    trace_service_status_failure(SERVICE_STOP_PENDING, error, failed);
}

static DWORD accepted_controls(void)
{
    DWORD controls = SERVICE_ACCEPT_STOP | SERVICE_ACCEPT_SHUTDOWN;

    if (s_def != NULL && s_def->on_event != NULL)
    {
        controls |= SERVICE_ACCEPT_POWEREVENT | SERVICE_ACCEPT_SESSIONCHANGE | SERVICE_ACCEPT_PRESHUTDOWN;
    }

    /* 休止からの復帰でウォッチドッグの回数を数え直すため、on_event がなくても電源の通知を受け付ける。 */
    if (cplat_internal_service_windows_watchdog_is_active() != 0)
    {
        controls |= SERVICE_ACCEPT_POWEREVENT;
    }

    if (s_def != NULL && s_def->on_reload != NULL)
    {
        controls |= SERVICE_ACCEPT_PARAMCHANGE;
    }

    return controls;
}

static void write_dispatcher_error(const DWORD err)
{
    cplat_tracer *tracer = cplat_internal_service_get_tracer();

    if (err == ERROR_FAILED_SERVICE_CONTROLLER_CONNECT)
    {
        (void)cplat_tracer_write(tracer, CPLAT_TRACE_LEVEL_ERROR, NULL, "SCM への接続に失敗しました。");
        (void)cplat_tracer_write(tracer, CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "サービスとして登録された後、SCM から起動してください。");
        return;
    }

    (void)cplat_tracer_writef(tracer, CPLAT_TRACE_LEVEL_ERROR, NULL,
                              "StartServiceCtrlDispatcherU が失敗しました (エラー コード: %lu)。", err);
}

static void handle_power_event(const DWORD ev_type)
{
    cplat_service_event_info info;

    memset(&info, 0, sizeof(info));

    if (ev_type == PBT_APMSUSPEND)
    {
        info.type = CPLAT_SERVICE_EVENT_POWER_SUSPEND;
        cplat_internal_service_dispatch_event(s_def, &info);
    }
    else if (ev_type == PBT_APMRESUMEAUTOMATIC || ev_type == PBT_APMRESUMESUSPEND)
    {
        cplat_internal_service_windows_watchdog_notify_resume();
        info.type = CPLAT_SERVICE_EVENT_POWER_RESUME;
        cplat_internal_service_dispatch_event(s_def, &info);
    }
}

static int session_event_from_change(const DWORD ev_type, cplat_service_event_type *type_out, unsigned int *flags_out)
{
    *flags_out = 0U;

    switch (ev_type)
    {
    case WTS_SESSION_LOGON:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_LOGON;
        return 1;
    case WTS_SESSION_LOGOFF:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_LOGOFF;
        return 1;
    case WTS_CONSOLE_CONNECT:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_CONNECT;
        return 1;
    case WTS_REMOTE_CONNECT:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_CONNECT;
        *flags_out = CPLAT_SERVICE_EVENT_FLAG_REMOTE;
        return 1;
    case WTS_CONSOLE_DISCONNECT:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_DISCONNECT;
        return 1;
    case WTS_REMOTE_DISCONNECT:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_DISCONNECT;
        *flags_out = CPLAT_SERVICE_EVENT_FLAG_REMOTE;
        return 1;
    case WTS_SESSION_LOCK:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_LOCK;
        return 1;
    case WTS_SESSION_UNLOCK:
        *type_out = CPLAT_SERVICE_EVENT_SESSION_UNLOCK;
        return 1;
    default:
        return 0;
    }
}

static int make_session_id(const DWORD session_number, cplat_session_id *id_out)
{
    char session_id_buf[SVC_SESSION_ID_TEXT_SIZE];

    (void)cplat_snprintf(session_id_buf, sizeof(session_id_buf), "%lu", (unsigned long)session_number);

    return (cplat_session_id_from_string(id_out, session_id_buf) == CPLAT_OK) ? 1 : 0;
}

static int query_wts_text(const DWORD session_number, const WTS_INFO_CLASS info_class, LPWSTR *text_out)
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

static int query_session_user(const DWORD session_number, cplat_account_id *user_out)
{
    LPWSTR user_name = NULL;
    LPWSTR domain_name = NULL;
    wchar_t full_name[SVC_ACCOUNT_NAME_WCHAR_COUNT];
    char utf8_name[CPLAT_ACCOUNT_NAME_SIZE];
    cplat_account_id user;
    size_t user_wchar_len;
    size_t domain_wchar_len = 0U;
    int has_domain = 0;
    int found = 0;

    if (query_wts_text(session_number, WTSUserName, &user_name) == 0)
    {
        return 0;
    }

    user_wchar_len = wcslen(user_name);

    /* ユーザー名が空 (ユーザーがいない) の場合は、ドメイン名を問い合わせない。 */
    if (user_wchar_len == 0U)
    {
        WTSFreeMemory(user_name);
        return 0;
    }

    if (query_wts_text(session_number, WTSDomainName, &domain_name) != 0)
    {
        has_domain = 1;
        domain_wchar_len = wcslen(domain_name);
    }

    /* 名前が配列に収まらない場合は、問い合わせない。 */
    if (user_wchar_len + domain_wchar_len + 2U <= SVC_ACCOUNT_NAME_WCHAR_COUNT)
    {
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

        memset(&user, 0, sizeof(user));

        if ((cplat_wstr_to_utf8(utf8_name, sizeof(utf8_name), NULL, full_name) == CPLAT_OK) &&
            (cplat_account_lookup_name(utf8_name, CPLAT_ACCOUNT_KIND_USER, &user, NULL) == CPLAT_OK))
        {
            *user_out = user;
            found = 1;
        }
    }

    if (has_domain != 0)
    {
        WTSFreeMemory(domain_name);
    }

    WTSFreeMemory(user_name);

    return found;
}

static void dispatch_session_event(const DWORD session_number, const cplat_service_event_type type,
                                   const unsigned int event_flags)
{
    cplat_service_event_info info;
    cplat_session_id session_id;
    cplat_account_id queried_user;
    cplat_account_id recorded_user;
    unsigned int recorded_flags = 0U;
    int has_record;

    if (make_session_id(session_number, &session_id) == 0)
    {
        return;
    }

    memset(&info, 0, sizeof(info));
    info.type = type;
    info.session_id = session_id;

    has_record =
        (cplat_internal_service_session_users_get(&session_id, &recorded_user, &recorded_flags) == CPLAT_OK) ? 1 : 0;

    if (type == CPLAT_SERVICE_EVENT_SESSION_LOGOFF)
    {
        /*
         * ログオフの時点では OS へユーザーを問い合わせられない場合があるため、記録の値を先に使う。
         * 記録がない場合だけ OS へ問い合わせる。
         */
        if (has_record != 0)
        {
            info.user = recorded_user;
            info.flags = recorded_flags;
        }
        else if (query_session_user(session_number, &queried_user) != 0)
        {
            info.user = queried_user;
        }
    }
    else
    {
        /* 接続と切断は通知がリモートの別を示す。ほかの通知は、記録のフラグを引き継ぐ。 */
        if ((type == CPLAT_SERVICE_EVENT_SESSION_CONNECT) || (type == CPLAT_SERVICE_EVENT_SESSION_DISCONNECT))
        {
            info.flags = event_flags;
        }
        else
        {
            info.flags = recorded_flags;
        }

        if (query_session_user(session_number, &queried_user) != 0)
        {
            info.user = queried_user;

            if (cplat_internal_service_session_users_put(&session_id, &queried_user, info.flags) != CPLAT_OK)
            {
                (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                         "セッションのユーザーを記録できません。");
            }
        }
        else if (has_record != 0)
        {
            info.user = recorded_user;
        }
    }

    cplat_internal_service_dispatch_event(s_def, &info);

    if (type == CPLAT_SERVICE_EVENT_SESSION_LOGOFF)
    {
        cplat_internal_service_session_users_remove(&session_id);
    }
}

static void handle_session_change(const DWORD ev_type, const LPVOID ev_data)
{
    const WTSSESSION_NOTIFICATION *notification;
    cplat_service_event_type type;
    unsigned int flags;

    if (ev_data == NULL)
    {
        return;
    }

    if (session_event_from_change(ev_type, &type, &flags) == 0)
    {
        return;
    }

    notification = (const WTSSESSION_NOTIFICATION *)ev_data;
    dispatch_session_event(notification->dwSessionId, type, flags);
}

static void record_initial_session_users(void)
{
    WTS_SESSION_INFOW *wts_infos = NULL;
    DWORD wts_count = 0;
    DWORD index;

    if (s_def == NULL || s_def->on_event == NULL)
    {
        return;
    }

    if (WTSEnumerateSessionsW(WTS_CURRENT_SERVER_HANDLE, 0, 1, &wts_infos, &wts_count) == FALSE)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                  "既存のセッションを列挙できないため、ユーザーを記録しません (エラー コード: %lu)。",
                                  (unsigned long)GetLastError());
        return;
    }

    for (index = 0; index < wts_count; index++)
    {
        cplat_session_id session_id;
        cplat_account_id user;

        /* リスナーのセッションは対象にしない。 */
        if (wts_infos[index].State == WTSListen)
        {
            continue;
        }

        if ((make_session_id(wts_infos[index].SessionId, &session_id) != 0) &&
            (query_session_user(wts_infos[index].SessionId, &user) != 0))
        {
            if (cplat_internal_service_session_users_put(&session_id, &user, 0U) != CPLAT_OK)
            {
                (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                         "セッションのユーザーを記録できません。");
            }
        }
    }

    WTSFreeMemory(wts_infos);
}

static DWORD WINAPI service_ctrl_handler(DWORD ctrl, DWORD ev_type, LPVOID ev_data, LPVOID context)
{
    cplat_service_event_info info;
    DWORD error;
    DWORD state;
    int failed;

    (void)context;

    if (ctrl == SERVICE_CONTROL_STOP || ctrl == SERVICE_CONTROL_SHUTDOWN)
    {
        begin_service_stop();
        cplat_service_request_stop();
    }
    else if (ctrl == SERVICE_CONTROL_PRESHUTDOWN)
    {
        /* SCM から停止を要求されたため、on_event の実行中も監視しない。 */
        lock_service_status();
        cplat_internal_service_windows_watchdog_leave_running();
        unlock_service_status();

        memset(&info, 0, sizeof(info));
        info.type = CPLAT_SERVICE_EVENT_PRESHUTDOWN;
        cplat_internal_service_dispatch_event(s_def, &info);
        begin_service_stop();
        cplat_service_request_stop();
    }
    else if (ctrl == SERVICE_CONTROL_POWEREVENT)
    {
        handle_power_event(ev_type);
    }
    else if (ctrl == SERVICE_CONTROL_SESSIONCHANGE)
    {
        handle_session_change(ev_type, ev_data);
    }
    else if (ctrl == SERVICE_CONTROL_PARAMCHANGE)
    {
        cplat_internal_service_dispatch_reload(s_def);
    }
    else if (ctrl == SERVICE_CONTROL_INTERROGATE)
    {
        lock_service_status();
        state = s_status.dwCurrentState;
        error = notify_service_status_locked(&failed);
        unlock_service_status();
        trace_service_status_failure(state, error, failed);
    }
    else
    {
        /* see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lphandler_function_ex */
        return ERROR_CALL_NOT_IMPLEMENTED;
    }

    return NO_ERROR;
}

static VOID WINAPI service_main(DWORD argc, LPWSTR *argv)
{
    int rc;

    (void)argc;
    (void)argv;

    /*
     * SCM のディスパッチャーが ServiceMain を呼んだ時点で、接続に成功している。
     * CTRL_SHUTDOWN_EVENT で取得する上限を、サービスのプロセスの上限にするために記録する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-startservicectrldispatcherw
     * see: https://learn.microsoft.com/en-us/windows/console/handlerroutine
     */
    cplat_internal_shutdown_set_service_connected(1);

    if (s_def == NULL)
    {
        return;
    }

    s_status_handle = RegisterServiceCtrlHandlerExU(s_def->name, service_ctrl_handler, NULL);
    if (s_status_handle == NULL)
    {
        return;
    }

    set_service_status(SERVICE_START_PENDING, 0, 1, SVC_ON_START_WAIT_HINT_MS);

    /* 監視の設定が正しくない場合は、Linux の必須の初期化の失敗と同じく、on_start を呼ばずに終了する。 */
    if (cplat_internal_service_windows_watchdog_start(s_def->name) != CPLAT_OK)
    {
        s_watchdog_start_failed = 1;
        set_service_stopped((DWORD)EXIT_FAILURE);
        return;
    }

    /* 制御ハンドラーが通知を受ける前 (開始中) に、既存のセッションのユーザーを記録する。 */
    record_initial_session_users();

    rc = cplat_internal_service_run_callbacks(s_def);

    /* SERVICE_STOPPED を報告するとプロセスが終了し得るため、報告の前に監視のスレッドを終了させる。 */
    cplat_internal_service_windows_watchdog_stop();
    cplat_internal_service_session_users_clear();
    s_callback_exit_code = rc;
    set_service_stopped((DWORD)rc);
}

static int wait_for_service_stop(SC_HANDLE service, int *timed_out)
{
    SERVICE_STATUS_PROCESS status;
    DWORD bytes_needed;
    SERVICE_STATUS requested_status;
    ULONGLONG started = GetTickCount64();

    *timed_out = 0;

    /*
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nf-winsvc-queryservicestatusex
     */
    if (!QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, (LPBYTE)&status, (DWORD)sizeof(status), &bytes_needed))
    {
        return 0;
    }

    if ((status.dwCurrentState != SERVICE_STOPPED) && (status.dwCurrentState != SERVICE_STOP_PENDING))
    {
        if (!ControlService(service, SERVICE_CONTROL_STOP, &requested_status))
        {
            return 0;
        }
    }

    while (status.dwCurrentState != SERVICE_STOPPED)
    {
        if (GetTickCount64() - started >= SVC_STOP_TIMEOUT_MS)
        {
            *timed_out = 1;
            return 0;
        }

        Sleep(SVC_STOP_POLL_INTERVAL_MS);

        if (!QueryServiceStatusEx(service, SC_STATUS_PROCESS_INFO, (LPBYTE)&status, (DWORD)sizeof(status),
                                  &bytes_needed))
        {
            return 0;
        }
    }

    return 1;
}

/* Doxygen コメントは、宣言に記載 */

static int timespan_to_dword_milliseconds(cplat_timespan span, DWORD *milliseconds_out)
{
    uint64_t seconds = (uint64_t)span.tv_sec;
    uint64_t total_ms;

    if (seconds > ((uint64_t)UINT32_MAX / 1000U))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    total_ms = (seconds * 1000U) + (((uint64_t)span.tv_nsec + 999999U) / 1000000U);
    if (total_ms > (uint64_t)UINT32_MAX)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    *milliseconds_out = (DWORD)total_ms;

    return CPLAT_OK;
}

#endif /* PLATFORM_WINDOWS */
