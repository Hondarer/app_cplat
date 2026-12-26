/**
 *******************************************************************************
 *  @file           service_windows_watchdog.c
 *  @brief          Windows のサービスのウォッチドッグを実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/26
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

    #include <stdint.h>
    #include <stdlib.h>
    #include <string.h>

    #include <cplat/base/result.h>
    #include <cplat/clock/monotonic_time.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/crt/stdio.h>
    #include <cplat/crt/wchar_conv.h>
    #include <cplat/service/service.h>
    #include <cplat/service/service_internal.h>
    #include <cplat/service/service_windows_watchdog.h>
    #include <cplat/sync/atomic.h>
    #include <cplat/sync/sync.h>

    /** 期限を保存するレジストリ キーのパス (UTF-8) を組み立てる配列のサイズ [byte] (終端 NUL を含む)。 */
    #define SVC_WATCHDOG_KEY_PATH_SIZE 1024U

    /** 期限切れの記録の完了を待つ上限 [ms]。 */
    #define SVC_WATCHDOG_RECORD_TIMEOUT_MS 1000U

    /** 監視と記録のスレッドの終了を待つ上限 [ms]。 */
    #define SVC_WATCHDOG_JOIN_TIMEOUT_MS 30000

typedef struct svc_windows_watchdog_ctx
{
    cplat_thread *monitor_thread;
    cplat_thread *recorder_thread;
    HANDLE stop_event;     /**< 監視のスレッドの終了の要求 (手動リセット)。 */
    HANDLE record_event;   /**< 記録のスレッドへの要求 (自動リセット)。 */
    HANDLE recorded_event; /**< 期限切れの記録の完了 (手動リセット)。 */
    DWORD timeout_ms;      /**< 期限 [ms]。 */
    DWORD interval_ms;     /**< 進行を確かめる間隔 [ms]。 */
    uint32_t seen_count;   /**< 前回の確認で記録した on_run の計数。監視のスレッドだけが変える。 */
    uint32_t stall_count;  /**< 続いている、進行のない確認の回数。監視のスレッドだけが変える。 */
    int warned;            /**< 進行がないことを記録した場合は 1。監視のスレッドだけが変える。 */
    int active;            /**< 監視のスレッドが動いている場合は 1。 */
} svc_windows_watchdog_ctx;

static svc_windows_watchdog_ctx s_ctx = {NULL, NULL, NULL, NULL, NULL, 0U, 0U, 0U, 0U, 0, 0};

/** 実行中 (SERVICE_RUNNING) の場合は 1。 */
static cplat_atomic_i32 s_running = CPLAT_ATOMIC_INIT(0);

/** 次の確認で、進行のない確認の回数を数え直す場合は 1。 */
static cplat_atomic_i32 s_restart_requested = CPLAT_ATOMIC_INIT(0);

/** 記録のスレッドへの要求。要求がある場合は 1。 */
static cplat_atomic_i32 s_stall_record_requested = CPLAT_ATOMIC_INIT(0);
static cplat_atomic_i32 s_expiration_record_requested = CPLAT_ATOMIC_INIT(0);
static cplat_atomic_i32 s_recorder_stop_requested = CPLAT_ATOMIC_INIT(0);

static int read_timeout(const char *service_name, DWORD *timeout_ms_out, int *enabled_out);
static void request_record(cplat_atomic_i32 *request);
static void recorder_thread_func(void *arg);
static int check_expiration(void);
static void terminate_process(void);
static void monitor_thread_func(void *arg);
static int create_events(void);
static int join_thread_within_limit(cplat_thread *thread, const cplat_monotonic_time *started);
static void stop_recorder(void);
static void release_resources(void);

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_windows_watchdog_make_key_path(const char *service_name, wchar_t *path_out,
                                                          const size_t path_count)
{
    char path[SVC_WATCHDOG_KEY_PATH_SIZE];
    int ret;

    /* see: https://learn.microsoft.com/en-us/windows/win32/services/database-of-installed-services */
    ret = cplat_snprintf(path, sizeof(path), "SYSTEM\\CurrentControlSet\\Services\\%s\\Parameters", service_name);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return cplat_utf8_to_wstr(path_out, path_count, NULL, path);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_windows_watchdog_start(const char *service_name)
{
    DWORD timeout_ms = 0U;
    int enabled = 0;

    if (read_timeout(service_name, &timeout_ms, &enabled) != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    if (enabled == 0)
    {
        return CPLAT_OK;
    }

    s_ctx.timeout_ms = timeout_ms;
    s_ctx.interval_ms = timeout_ms / CPLAT_SERVICE_WATCHDOG_STALL_LIMIT;
    if (s_ctx.interval_ms == 0U)
    {
        s_ctx.interval_ms = 1U;
    }

    s_ctx.stall_count = 0U;
    s_ctx.warned = 0;
    s_ctx.seen_count = 0U;
    (void)cplat_internal_service_on_run_made_progress(&s_ctx.seen_count);

    cplat_atomic_store_i32(&s_running, 0, CPLAT_MEMORY_ORDER_RELEASE);
    cplat_atomic_store_i32(&s_restart_requested, 0, CPLAT_MEMORY_ORDER_RELEASE);
    cplat_atomic_store_i32(&s_stall_record_requested, 0, CPLAT_MEMORY_ORDER_RELEASE);
    cplat_atomic_store_i32(&s_expiration_record_requested, 0, CPLAT_MEMORY_ORDER_RELEASE);
    cplat_atomic_store_i32(&s_recorder_stop_requested, 0, CPLAT_MEMORY_ORDER_RELEASE);

    if ((create_events() != CPLAT_OK) ||
        (cplat_thread_create(&s_ctx.recorder_thread, recorder_thread_func, NULL) != CPLAT_OK))
    {
        s_ctx.recorder_thread = NULL;
    }
    else if (cplat_thread_create(&s_ctx.monitor_thread, monitor_thread_func, NULL) != CPLAT_OK)
    {
        s_ctx.monitor_thread = NULL;
        stop_recorder();
    }
    else
    {
        s_ctx.active = 1;
        return CPLAT_OK;
    }

    release_resources();

    /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
    (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                             "ウォッチドッグの監視を開始できません。サービスを開始しません。");

    return CPLAT_ERR_UNKNOWN;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_windows_watchdog_stop(void)
{
    cplat_monotonic_time started = {0, 0};

    if (s_ctx.active == 0)
    {
        return;
    }

    cplat_atomic_store_i32(&s_running, 0, CPLAT_MEMORY_ORDER_RELEASE);
    (void)cplat_monotonic_time_now(&started);
    (void)SetEvent(s_ctx.stop_event);
    request_record(&s_recorder_stop_requested);

    if ((join_thread_within_limit(s_ctx.monitor_thread, &started) != CPLAT_OK) ||
        (join_thread_within_limit(s_ctx.recorder_thread, &started) != CPLAT_OK))
    {
        /*
         * スレッドが動いたまま終了を続けると、スレッドが解放済みのトレースとハンドルを参照する。
         * 記録のスレッドが止まっている可能性があるため、記録せずに終了させる。
         */
        terminate_process();
        return;
    }

    s_ctx.monitor_thread = NULL;
    s_ctx.recorder_thread = NULL;
    s_ctx.active = 0;
    release_resources();
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_windows_watchdog_is_active(void)
{
    return s_ctx.active;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_windows_watchdog_enter_running(void)
{
    /* 実行中になってから期限の全長を確保するため、次の確認では進行がなくても数えない。 */
    cplat_atomic_store_i32(&s_restart_requested, 1, CPLAT_MEMORY_ORDER_RELEASE);
    cplat_atomic_store_i32(&s_running, 1, CPLAT_MEMORY_ORDER_RELEASE);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_windows_watchdog_leave_running(void)
{
    cplat_atomic_store_i32(&s_running, 0, CPLAT_MEMORY_ORDER_RELEASE);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_windows_watchdog_notify_resume(void)
{
    /* 次の確認までの間隔は期限の 1/4 より短いことがあるため、次の確認で 0 に戻し、その後の 4 回を数える。 */
    cplat_atomic_store_i32(&s_restart_requested, 1, CPLAT_MEMORY_ORDER_RELEASE);
}

/*
 * ============================================================
 *  内部ヘルパー
 * ============================================================
 */

static int read_timeout(const char *service_name, DWORD *timeout_ms_out, int *enabled_out)
{
    wchar_t key_path[CPLAT_SERVICE_WINDOWS_WATCHDOG_KEY_PATH_WCHAR_COUNT];
    DWORD timeout_ms = 0U;
    DWORD size = (DWORD)sizeof(timeout_ms);
    LSTATUS status;

    *enabled_out = 0;

    if (cplat_internal_service_windows_watchdog_make_key_path(
            service_name, key_path, CPLAT_SERVICE_WINDOWS_WATCHDOG_KEY_PATH_WCHAR_COUNT) != CPLAT_OK)
    {
        status = ERROR_INVALID_NAME;
    }
    else
    {
        /* see: https://learn.microsoft.com/en-us/windows/win32/api/winreg/nf-winreg-reggetvaluew */
        status = RegGetValueW(HKEY_LOCAL_MACHINE, key_path, CPLAT_SERVICE_WINDOWS_WATCHDOG_VALUE_NAME, RRF_RT_REG_DWORD,
                              NULL, &timeout_ms, &size);
    }

    /* キーまたは値がない場合は、ウォッチドッグを無効にして登録したサービスとして扱う。 */
    if (status == ERROR_FILE_NOT_FOUND)
    {
        return CPLAT_OK;
    }

    /* RRF_RT_REG_DWORD を指定した読み取りは、値の型が REG_DWORD 以外の場合に ERROR_UNSUPPORTED_TYPE を返す。 */
    if ((status == ERROR_UNSUPPORTED_TYPE) || ((status == ERROR_SUCCESS) && (timeout_ms == 0U)))
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "ウォッチドッグの期限の値が正しくありません。サービスを開始しません。");
        return CPLAT_ERR_UNKNOWN;
    }

    if (status != ERROR_SUCCESS)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "ウォッチドッグの期限を読み取れません (エラー コード: %lu)。サービスを開始しません。",
                                  (unsigned long)status);
        return CPLAT_ERR_UNKNOWN;
    }

    *timeout_ms_out = timeout_ms;
    *enabled_out = 1;

    return CPLAT_OK;
}

static void request_record(cplat_atomic_i32 *request)
{
    cplat_atomic_store_i32(request, 1, CPLAT_MEMORY_ORDER_RELEASE);
    (void)SetEvent(s_ctx.record_event);
}

/*
 * on_run がトレースのロックを持ったまま止まると、トレースへの記録も戻らなくなる。
 * 監視のスレッドがプロセスを終了できるように、記録はこのスレッドだけで行う。
 */
static void recorder_thread_func(void *arg)
{
    (void)arg;

    while (WaitForSingleObject(s_ctx.record_event, INFINITE) == WAIT_OBJECT_0)
    {
        if (cplat_atomic_exchange_i32(&s_stall_record_requested, 0, CPLAT_MEMORY_ORDER_ACQ_REL) != 0)
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                      "on_run が cplat_service_wait_for_stop() を呼んでいません。この状態が続くと、"
                                      "ウォッチドッグの期限 (%lu [ms]) でプロセスを異常終了します。",
                                      (unsigned long)s_ctx.timeout_ms);
        }

        if (cplat_atomic_exchange_i32(&s_expiration_record_requested, 0, CPLAT_MEMORY_ORDER_ACQ_REL) != 0)
        {
            (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                      "on_run の進行がウォッチドッグの期限 (%lu [ms]) までなかったため、"
                                      "プロセスを異常終了します。",
                                      (unsigned long)s_ctx.timeout_ms);
            (void)SetEvent(s_ctx.recorded_event);
        }

        if (cplat_atomic_load_i32(&s_recorder_stop_requested, CPLAT_MEMORY_ORDER_ACQUIRE) != 0)
        {
            break;
        }
    }
}

static int check_expiration(void)
{
    int monitoring;
    int progressed;

    progressed = cplat_internal_service_on_run_made_progress(&s_ctx.seen_count);

    if (cplat_atomic_exchange_i32(&s_restart_requested, 0, CPLAT_MEMORY_ORDER_ACQ_REL) != 0)
    {
        progressed = 1;
    }

    monitoring = cplat_atomic_load_i32(&s_running, CPLAT_MEMORY_ORDER_ACQUIRE);
    s_ctx.stall_count = cplat_internal_service_watchdog_next_stall_count(s_ctx.stall_count, monitoring, progressed);

    if ((s_ctx.stall_count != 0U) && (s_ctx.warned == 0))
    {
        s_ctx.warned = 1;
        request_record(&s_stall_record_requested);
    }

    return (s_ctx.stall_count >= CPLAT_SERVICE_WATCHDOG_STALL_LIMIT) ? 1 : 0;
}

static void terminate_process(void)
{
    /*
     * 例外の処理を経由せずに終了させる。Windows エラー報告が有効な場合は、その記録も残る。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/errhandlingapi/nf-errhandlingapi-raisefailfastexception
     */
    RaiseFailFastException(NULL, NULL, 0U);

    /* RaiseFailFastException() から戻った場合に備える。 */
    (void)TerminateProcess(GetCurrentProcess(), EXIT_FAILURE);
}

static void monitor_thread_func(void *arg)
{
    (void)arg;

    /*
     * 時刻の差ではなく確認の回数で判定する。WaitForSingleObject() の時間切れは、休止していた時間を含まない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject
     */
    while (WaitForSingleObject(s_ctx.stop_event, s_ctx.interval_ms) == WAIT_TIMEOUT)
    {
        if (check_expiration() != 0)
        {
            request_record(&s_expiration_record_requested);
            (void)WaitForSingleObject(s_ctx.recorded_event, SVC_WATCHDOG_RECORD_TIMEOUT_MS);
            terminate_process();
            break;
        }
    }
}

static int create_events(void)
{
    s_ctx.stop_event = CreateEventW(NULL, TRUE, FALSE, NULL);
    s_ctx.record_event = CreateEventW(NULL, FALSE, FALSE, NULL);
    s_ctx.recorded_event = CreateEventW(NULL, TRUE, FALSE, NULL);

    if ((s_ctx.stop_event == NULL) || (s_ctx.record_event == NULL) || (s_ctx.recorded_event == NULL))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
}

static int join_thread_within_limit(cplat_thread *thread, const cplat_monotonic_time *started)
{
    cplat_monotonic_time now;
    cplat_timespan elapsed;
    int64_t elapsed_ms = 0;
    cplat_timespan timeout = {0, 0};
    int ret;

    /* 休止していた時間を待ち時間に含めないように、単調時刻で経過時間を求める。 */
    ret = cplat_monotonic_time_now(&now);
    if (ret == CPLAT_OK)
    {
        ret = cplat_monotonic_time_difference(&now, started, &elapsed);
    }

    if (ret == CPLAT_OK)
    {
        ret = cplat_timespan_to_milliseconds(&elapsed, &elapsed_ms);
    }

    if (ret == CPLAT_OK)
    {
        ret = cplat_timespan_from_milliseconds(
            (elapsed_ms < SVC_WATCHDOG_JOIN_TIMEOUT_MS) ? (SVC_WATCHDOG_JOIN_TIMEOUT_MS - elapsed_ms) : 0, &timeout);
    }

    if (ret != CPLAT_OK)
    {
        return ret;
    }

    return cplat_thread_join(thread, timeout);
}

static void stop_recorder(void)
{
    cplat_monotonic_time started = {0, 0};

    (void)cplat_monotonic_time_now(&started);
    request_record(&s_recorder_stop_requested);

    if (join_thread_within_limit(s_ctx.recorder_thread, &started) != CPLAT_OK)
    {
        terminate_process();
    }

    s_ctx.recorder_thread = NULL;
}

static void release_resources(void)
{
    if (s_ctx.stop_event != NULL)
    {
        (void)CloseHandle(s_ctx.stop_event);
        s_ctx.stop_event = NULL;
    }

    if (s_ctx.record_event != NULL)
    {
        (void)CloseHandle(s_ctx.record_event);
        s_ctx.record_event = NULL;
    }

    if (s_ctx.recorded_event != NULL)
    {
        (void)CloseHandle(s_ctx.recorded_event);
        s_ctx.recorded_event = NULL;
    }
}

#endif /* PLATFORM_WINDOWS */
