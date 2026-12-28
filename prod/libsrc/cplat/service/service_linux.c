/**
 *******************************************************************************
 *  @file           service_linux.c
 *  @brief          クロスプラットフォーム サービス基盤の Linux 向け処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/28
 *  @version        1.0.0
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#if defined(PLATFORM_LINUX)

    #include <assert.h>
    #include <errno.h>
    #include <pthread.h>
    #include <signal.h>
    #include <stddef.h>
    #include <inttypes.h>
    #include <stdint.h>
    #include <stdio.h>
    #include <string.h>

    #include <systemd/sd-daemon.h>

    #include <cplat/base/error.h>
    #include <cplat/base/error_internal.h>
    #include <cplat/base/error_message.h>
    #include <cplat/clock/timespan.h>
    #include <cplat/crt/stdio.h>
    #include <cplat/runtime/elevated_process.h>
    #include <cplat/runtime/process.h>
    #include <cplat/service/service.h>
    #include <cplat/service/service_internal.h>
    #include <cplat/service/service_linux_events.h>

    /** systemd ユニット ファイルのインストール先ディレクトリ。 */
    #define SYSTEMD_UNIT_DIR "/etc/systemd/system"

    /** ManagedOOMPreference= が導入された systemd のバージョン。 */
    #define SYSTEMD_MANAGED_OOM_PREFERENCE_VERSION 248

    /** systemctl --version の 1 行目を読む配列の大きさ [byte] (終端 NUL を含む)。 */
    #define SYSTEMCTL_VERSION_LINE_SIZE 128U

    /** sd_notify の通知文を組み立てる配列の大きさ [byte] (終端 NUL を含む)。 */
    #define SD_NOTIFY_MESSAGE_SIZE 512U

    /** サービス名を複製する配列の容量 [byte] (終端 NUL を含む)。 */
    #define SVC_NAME_SIZE 256U

    /** サービス名の長さの上限 [byte] (終端 NUL を含まない)。 */
    #define SVC_NAME_MAX_LEN (SVC_NAME_SIZE - 1U)

    /** ユニット ファイルのパスを格納する配列の大きさ [byte] (終端 NUL を含む)。 */
    #define SYSTEMD_UNIT_PATH_SIZE 512U

    /** ユニット ファイルの内容のうち、実行ファイル パス以外の分の大きさ [byte]。 */
    #define UNIT_CONTENT_EXTRA_SIZE 2048U

    /** ユニット ファイルの内容の容量 [byte] (終端 NUL を含む)。 */
    #define UNIT_CONTENT_SIZE (CPLAT_SERVICE_EXEC_PATH_SIZE + UNIT_CONTENT_EXTRA_SIZE)

    /** ExecStart の行のうち、実行ファイル パス以外の分の大きさ [byte]。 */
    #define EXEC_START_EXTRA_SIZE 512U

    /** ExecStart の行の容量 [byte] (終端 NUL を含む)。 */
    #define EXEC_START_LINE_SIZE (CPLAT_SERVICE_EXEC_PATH_SIZE + EXEC_START_EXTRA_SIZE)

    /** systemd の時間指定 (符号なし 64 ビットの 10 進数と単位) を格納する配列の大きさ [byte] (終端 NUL を含む)。 */
    #define SYSTEMD_TIMESPAN_TEXT_SIZE 32U

    /** エラー メッセージ整形用バッファーの容量 [byte] (終端 NUL を含む)。 */
    #define ERR_MSG_SIZE 256U

    /*
     * systemctl stop の実行の期限 [s]。--no-block を付けないため、停止のジョブの完了まで待つ。
     * cplat が生成する unit は TimeoutStopSec= を書かないため、停止の上限は systemd の既定の
     * DefaultTimeoutStopSec= (90 秒。service_linux_events.c の SVC_SYSTEMD_DEFAULT_TIMEOUT_STOP_MS) に従い、
     * 上限を過ぎると systemd は SIGKILL を送ってさらに待つ。正常な停止を打ち切らないよう、既定の上限の 2 倍に
     * 余裕を加えた値にする。
     * see: https://www.freedesktop.org/software/systemd/man/latest/systemctl.html
     * see: https://www.freedesktop.org/software/systemd/man/latest/systemd.kill.html
     */
    #define SYSTEMCTL_STOP_TIMEOUT_SEC 200

    /*
     * systemctl stop 以外 (daemon-reload、enable、disable、--version) の実行の期限 [s]。
     * unit の起動と停止を待たないため、短い期限で D-Bus や systemd の不調を早く検出する。
     * see: https://www.freedesktop.org/software/systemd/man/latest/systemctl.html
     */
    #define SYSTEMCTL_DEFAULT_TIMEOUT_SEC 30

    /*
     * 期限切れの後、systemctl へ終了を依頼 (SIGTERM) してから強制終了するまでの猶予時間 [s]。
     * systemctl は SIGTERM で終了するため、短い値にする。
     * see: https://www.freedesktop.org/software/systemd/man/latest/systemd.kill.html
     */
    #define SYSTEMCTL_GRACE_PERIOD_SEC 5

/** systemctl --version の出力の 1 行目を受け取る領域です。 */
typedef struct systemctl_version_capture
{
    char line[SYSTEMCTL_VERSION_LINE_SIZE]; /**< 受け取った 1 行目 (NUL 終端)。 */
    size_t len;                             /**< 受け取った長さ [byte] (終端を除く)。 */
    int line_complete;                      /**< 0 以外: 改行または領域の上限に達した。 */
    int unused;                             /**< 8 [byte] アラインメント用の明示パディングです。値は参照しません。 */
} systemctl_version_capture;

    /* ユニット ファイルのパスに必要な大きさ [byte] (ディレクトリ、区切り、最長のサービス名、拡張子、終端 NUL)。 */
    #define SYSTEMD_UNIT_PATH_REQUIRED_SIZE \
        ((sizeof(SYSTEMD_UNIT_DIR) - 1U) + 1U + SVC_NAME_MAX_LEN + (sizeof(".service") - 1U) + 1U)

static_assert(SYSTEMD_UNIT_PATH_REQUIRED_SIZE <= SYSTEMD_UNIT_PATH_SIZE,
              "unit path buffer must hold SYSTEMD_UNIT_DIR and the longest service name");

static_assert(((CPLAT_SERVICE_DEFAULT_START_LIMIT_BURST - 1U) * CPLAT_SERVICE_DEFAULT_RESTART_DELAY_SEC) <
                  CPLAT_SERVICE_DEFAULT_START_LIMIT_INTERVAL_SEC,
              "default start limit must be reachable with default restart delay");

/**
 *  @brief          StartLimitBurst / RestartSec / StartLimitIntervalSec の到達可能性を検査します。
 *  @param[in]      burst     期間内最大起動回数 (1 以上)。
 *  @param[in]      delay     再起動遅延。0 以上の正規形の有限時間幅。
 *  @param[in]      interval  集計期間。正の正規形の有限時間幅。
 *  @return         到達可能な場合は @ref CPLAT_OK 、到達不能または `(burst - 1) * delay` を
 *                  符号付き 64 ビットの秒で表せない場合は @ref CPLAT_ERR_INVALID_ARGUMENT 。
 *
 *  OS の単位へ変換する前の時間幅のまま、`((burst - 1) * delay) < interval` を検査します。
 */
static int validate_start_limit(unsigned int burst, cplat_timespan delay, cplat_timespan interval);

/**
 *  @brief          時間幅を systemd の時間指定の文字列にします。
 *  @param[in]      span         0 以上の正規形の有限時間幅。
 *  @param[out]     buffer_out   出力先。NULL 不可。
 *  @param[in]      buffer_size  出力先の大きさ [byte]。
 *  @return         成功時は @ref CPLAT_OK 、マイクロ秒の符号なし 64 ビットで表せない場合は
 *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、出力先が足りない場合は @ref CPLAT_ERR_BUFFER_TOO_SMALL を返します。
 *
 *  マイクロ秒未満の正の端数は切り上げます。秒の整数は単位なし、ミリ秒の整数は `ms`、それ以外は `us` を付けます。
 */
static int format_systemd_timespan(cplat_timespan span, char *buffer_out, size_t buffer_size);

/**
 *  @brief          root 権限があるかを確認します (自動昇格は行いません)。
 *  @param[in]      operation_name  操作名 (トレース出力用)。
 *  @return         root の場合は @ref CPLAT_OK 、非 root は @ref CPLAT_ERR_PERMISSION_DENIED 。
 */
static int check_root_privilege(const char *operation_name);

/**
 *  @brief          外部コマンドを、期限と猶予時間を付けて同期実行します。
 *  @param[in]      argv          コマンドと引数の配列 (NULL 終端)。
 *  @param[in]      timeout_sec   実行の期限 [s]。
 *  @param[in]      output_fn     標準出力を受け取るコールバック。NULL は標準出力を取り込みません。
 *  @param[in]      output_context @p output_fn へ渡す任意のポインター。NULL 可。
 *  @return         コマンドの終了コード。実行失敗時、期限切れ時、コマンドの異常終了時は -1。
 *
 *  子孫まで終了させる指定で cplat_process_run_sync() を呼びます。期限切れの後は、猶予時間
 *  (`SYSTEMCTL_GRACE_PERIOD_SEC`) の後に強制終了します。\n
 *  期限切れ、実行の失敗、異常終了は、トレースの文面で区別します。
 */
static int run_command(char *const argv[], const int64_t timeout_sec, cplat_process_output_fn output_fn,
                       void *output_context);

/**
 *  @brief          systemctl --version の標準出力から、1 行目を受け取ります。
 *  @param[in]      stream   出力元。
 *  @param[in]      data     受け取ったバイト列。
 *  @param[in]      size     @p data の大きさ [byte]。
 *  @param[in]      context  受け取り先 (`systemctl_version_capture`)。
 */
static void capture_version_line(cplat_process_output_stream stream, const char *data, size_t size, void *context);

/**
 *  @brief          "systemd 248" 形式のバージョン行から major version を取得します。
 *  @param[in]      version_line  systemctl --version の 1 行目。
 *  @return         取得できた major version。失敗時は -1。
 */
static int parse_systemd_major_version(const char *version_line);

/**
 *  @brief          systemd の major version を取得します。
 *  @return         取得できた major version。失敗時は -1。
 */
static int get_systemd_major_version(void);

/**
 *  @brief          errno 値から人間可読メッセージを生成します。
 *  @param[in]      err_num   errno の値。
 *  @param[out]     buf       格納先バッファー。
 *  @param[in]      buf_size  バッファー サイズ [byte]。
 */
static void format_errno_message(const int err_num, char *buf, const size_t buf_size);

/**
 *  @brief          sd_notify(3) の失敗をトレースへ記録します。
 *  @param[in]      message  通知名。
 *  @param[in]      result   sd_notify(3) の戻り値。
 */
static void trace_notify_failure(const char *message, const int result);

/*
 * ============================================================
 *  sd_notify ヘルパー
 * ============================================================
 */

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_linux_sd_notify_send(const char *message)
{
    return sd_notify(0, message);
}

/*
 * ============================================================
 *  OS フック実装
 * ============================================================
 */

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_prepare_run(void)
{
    sigset_t set;
    int rc;

    /*
     * 有効なシグナル番号 SIGHUP を渡すため、sigemptyset と sigaddset は失敗しない。
     * see: https://man7.org/linux/man-pages/man3/sigemptyset.3p.html
     * see: https://man7.org/linux/man-pages/man3/sigaddset.3p.html
     */
    (void)sigemptyset(&set);
    (void)sigaddset(&set, SIGHUP);

    /*
     * 失敗時は errno ではなくエラー番号を返す。
     * ブロックしたマスクはプロセス終了まで戻さず、fork と execve を越えて子へ引き継がれる。
     * see: https://man7.org/linux/man-pages/man3/pthread_sigmask.3.html
     * see: https://man7.org/linux/man-pages/man7/signal.7.html
     */
    rc = pthread_sigmask(SIG_BLOCK, &set, NULL);
    if (rc != 0)
    {
        return cplat_internal_error_report_errno(NULL, rc);
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_ready(void)
{
    int result = 0;
    int suppressed = 0;

    cplat_internal_service_linux_events_notify_lock();

    if ((cplat_internal_service_linux_events_loop_failed() != 0) ||
        (cplat_internal_service_linux_events_is_stopping() != 0))
    {
        suppressed = 1;
    }
    else
    {
        /*
         * 休止中に READY=1 だけを送ると、systemd が元の期限で監視を始めるため、期限を延ばす通知も同じ通知文で送る。
         * systemd は、1 つの通知文の中で READY=1 を先に処理する。
         * see: https://github.com/systemd/systemd/blob/v239/src/core/service.c
         */
        result = cplat_internal_service_linux_sd_notify_send(
            (cplat_internal_service_linux_events_needs_watchdog_extension() != 0)
                ? "READY=1\n" CPLAT_SERVICE_LINUX_WATCHDOG_EXTENSION
                : "READY=1");
        cplat_internal_service_linux_events_enter_running();
    }

    cplat_internal_service_linux_events_notify_unlock();

    if (suppressed != 0)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                                 "イベント ループの異常終了または停止中のため、READY=1 を送りません。");
    }
    else
    {
        trace_notify_failure("READY=1", result);
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_stopping(void)
{
    int result;

    cplat_internal_service_linux_events_notify_lock();
    cplat_internal_service_linux_events_enter_stopping();
    result = cplat_internal_service_linux_sd_notify_send("STOPPING=1");
    cplat_internal_service_linux_events_notify_unlock();

    trace_notify_failure("STOPPING=1", result);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_reloading(void)
{
    int result = 0;
    int suppressed = 0;

    cplat_internal_service_linux_events_notify_lock();

    if (cplat_internal_service_linux_events_is_running() == 0)
    {
        suppressed = 1;
    }
    else
    {
        result = cplat_internal_service_linux_sd_notify_send("RELOADING=1");
    }

    cplat_internal_service_linux_events_notify_unlock();

    if (suppressed != 0)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                                 "動作中ではないため、RELOADING=1 を送りません。");
    }
    else
    {
        trace_notify_failure("RELOADING=1", result);
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_service_os_notify_status(const char *text)
{
    char message[SD_NOTIFY_MESSAGE_SIZE];

    if (text == NULL)
    {
        return;
    }

    /*
     * cplat_snprintf は切り詰めで空文字にするため使わない。
     * 状態の通知文は長すぎる場合の切り詰めを許容するため、戻り値は明示的に破棄する。
     */
    (void)snprintf(message, sizeof(message), "STATUS=%s", text); /* 置換対象外: 通知文の意図的な切り詰め */

    /* STATUS 通知は補助情報であり、失敗でサービス状態を変えないため、戻り値は明示的に破棄する。 */
    (void)cplat_internal_service_linux_sd_notify_send(message);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_run(const cplat_service_definition *def, int *exit_code_out)
{
    int ret;
    int stop_ret;

    ret = cplat_internal_service_linux_events_start(def);
    if (ret != CPLAT_OK)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "イベント監視スレッドを起動できないため、サービスを開始しません。");
        return CPLAT_ERR_UNKNOWN;
    }

    /*
     * Type=notify のため fork せず、フォアグラウンドのまま常駐する。
     * shutdown.h が SIGTERM / SIGINT を捕捉して cplat_service_request_stop() を呼び出す。
     */
    ret = cplat_internal_service_run_lifecycle(def, exit_code_out);

    stop_ret = cplat_internal_service_linux_events_stop();
    if (ret == CPLAT_OK && stop_ret != CPLAT_OK)
    {
        ret = CPLAT_ERR_UNKNOWN;
    }

    return ret;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_install(const cplat_service_definition *def, const cplat_service_install_options *options)
{
    char exec_path[CPLAT_SERVICE_EXEC_PATH_SIZE];
    char unit_path[SYSTEMD_UNIT_PATH_SIZE];
    char unit_content[UNIT_CONTENT_SIZE];
    char svc_name_buf[SVC_NAME_SIZE];
    char start_limit_section[128];
    char restart_section[128];
    char watchdog_section[64];
    char oom_section[128];
    char exec_start_line[EXEC_START_LINE_SIZE];
    char err_msg[ERR_MSG_SIZE];
    char restart_delay_text[SYSTEMD_TIMESPAN_TEXT_SIZE];
    char start_limit_interval_text[SYSTEMD_TIMESPAN_TEXT_SIZE];
    char watchdog_timeout_text[SYSTEMD_TIMESPAN_TEXT_SIZE];
    cplat_internal_service_install_settings settings;
    const char *description;
    const char *exec_reload_line;
    FILE *fp;
    cplat_error err;
    char *argv_daemon_reload[] = {"systemctl", "daemon-reload", NULL};
    char *argv_enable[] = {"systemctl", "enable", svc_name_buf, NULL};
    int ret;
    int cmd_rc;

    ret = cplat_internal_service_resolve_install_options(options, &settings);
    if (ret != CPLAT_OK)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "登録オプションの時間項目が不正です。");
        return ret;
    }

    description = (def->description != NULL) ? def->description : "";

    restart_delay_text[0] = '\0';
    start_limit_interval_text[0] = '\0';
    watchdog_timeout_text[0] = '\0';

    if (settings.disable_auto_restart == 0)
    {
        ret = validate_start_limit(settings.start_limit_burst, settings.restart_delay, settings.start_limit_interval);
        if (ret != CPLAT_OK)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "StartLimit 設定が再起動遅延に対して到達不能です。");
            return ret;
        }

        ret = format_systemd_timespan(settings.restart_delay, restart_delay_text, sizeof(restart_delay_text));
        if (ret == CPLAT_OK)
        {
            ret = format_systemd_timespan(settings.start_limit_interval, start_limit_interval_text,
                                          sizeof(start_limit_interval_text));
        }

        if (ret != CPLAT_OK)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "再起動の時間項目を systemd の時間指定で表せません。");
            return ret;
        }
    }

    if (settings.watchdog_enabled != 0)
    {
        ret = format_systemd_timespan(settings.watchdog_timeout, watchdog_timeout_text, sizeof(watchdog_timeout_text));
        if (ret != CPLAT_OK)
        {
            (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                     "生存通知の期限を systemd の時間指定で表せません。");
            return ret;
        }
    }

    if (cplat_snprintf(svc_name_buf, sizeof(svc_name_buf), "%s", def->name) != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "サービス名が長すぎます。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    ret = check_root_privilege("install");
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    ret = cplat_process_get_executable_path(exec_path, sizeof(exec_path));
    if (ret != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "実行ファイルのパスを取得できませんでした。");
        return ret;
    }

    if (settings.run_args[0] == '\0')
    {
        ret = cplat_snprintf(exec_start_line, sizeof(exec_start_line), "ExecStart=%s\n", exec_path);
    }
    else
    {
        ret =
            cplat_snprintf(exec_start_line, sizeof(exec_start_line), "ExecStart=%s %s\n", exec_path, settings.run_args);
    }

    if (ret != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "ExecStart 行が長すぎます。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    start_limit_section[0] = '\0';
    restart_section[0] = '\0';

    if (settings.disable_auto_restart == 0)
    {
        /*
         * 設定は systemd 229 以降の [Unit] に置く。
         * see: https://www.freedesktop.org/software/systemd/man/latest/systemd.unit.html
         */
        (void)cplat_snprintf(start_limit_section, sizeof(start_limit_section),
                             "StartLimitIntervalSec=%s\nStartLimitBurst=%u\n", start_limit_interval_text,
                             settings.start_limit_burst);
        (void)cplat_snprintf(restart_section, sizeof(restart_section), "Restart=on-failure\nRestartSec=%s\n",
                             restart_delay_text);
    }

    watchdog_section[0] = '\0';

    if (settings.watchdog_enabled != 0)
    {
        (void)cplat_snprintf(watchdog_section, sizeof(watchdog_section), "WatchdogSec=%s\n", watchdog_timeout_text);
    }

    oom_section[0] = '\0';

    if (settings.disable_oom_protection == 0)
    {
        int systemd_major_version = get_systemd_major_version();
        if (systemd_major_version >= SYSTEMD_MANAGED_OOM_PREFERENCE_VERSION)
        {
            (void)cplat_snprintf(oom_section, sizeof(oom_section), "OOMScoreAdjust=-1000\nManagedOOMPreference=omit\n");
        }
        else
        {
            if (systemd_major_version < 0)
            {
                (void)cplat_tracer_write(
                    cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                    "systemd のバージョンを取得できないため ManagedOOMPreference=omit は設定しません。");
            }
            else
            {
                (void)cplat_tracer_writef(
                    cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                    "systemd %d は ManagedOOMPreference= に未対応のため ManagedOOMPreference=omit は設定しません。",
                    systemd_major_version);
            }

            (void)cplat_snprintf(oom_section, sizeof(oom_section), "OOMScoreAdjust=-1000\n");
        }
    }

    exec_reload_line = (def->on_reload != NULL) ? "ExecReload=/bin/kill -HUP $MAINPID\n" : "";

    if (cplat_snprintf(unit_path, sizeof(unit_path), "%s/%s.service", SYSTEMD_UNIT_DIR, def->name) != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "ユニット ファイルのパスが長すぎます。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    if (cplat_snprintf(unit_content, sizeof(unit_content),
                       "[Unit]\n"
                       "Description=%s\n"
                       "After=network.target\n"
                       "%s"
                       "\n"
                       "[Service]\n"
                       "Type=notify\n"
                       "%s"
                       "%s"
                       "%s"
                       "%s"
                       "%s"
                       "\n"
                       "[Install]\n"
                       "WantedBy=multi-user.target\n",
                       description, start_limit_section, exec_start_line, exec_reload_line, restart_section,
                       watchdog_section, oom_section) != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "ユニット ファイルの内容が長すぎます。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    cplat_error_clear(&err);
    fp = cplat_fopen(unit_path, "w", &err);
    if (fp == NULL)
    {
        (void)cplat_error_message(err_msg, sizeof(err_msg), &err);
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "%s を開けませんでした: %s", unit_path, err_msg);
        return cplat_error_to_result(&err);
    }

    if (fputs(unit_content, fp) == EOF)
    {
        int saved_errno = errno;
        ret = cplat_internal_error_report_errno(&err, saved_errno);
        (void)cplat_error_message(err_msg, sizeof(err_msg), &err);
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "%s への書き込みに失敗しました: %s", unit_path, err_msg);
        (void)cplat_fclose(fp, NULL);
        cplat_error_set_last(&err);
        return ret;
    }

    if (cplat_fclose(fp, &err) == EOF)
    {
        (void)cplat_error_message(err_msg, sizeof(err_msg), &err);
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "%s への書き込みに失敗しました: %s", unit_path, err_msg);
        return cplat_error_to_result(&err);
    }

    (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                              "ユニット ファイルを書き込みました: %s", unit_path);

    cmd_rc = run_command(argv_daemon_reload, SYSTEMCTL_DEFAULT_TIMEOUT_SEC, NULL, NULL);
    if (cmd_rc != 0)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "systemctl daemon-reload が失敗しました (終了コード %d)。", cmd_rc);
        return CPLAT_ERR_UNKNOWN;
    }

    cmd_rc = run_command(argv_enable, SYSTEMCTL_DEFAULT_TIMEOUT_SEC, NULL, NULL);
    if (cmd_rc != 0)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "systemctl enable %s が失敗しました (終了コード %d)。", def->name, cmd_rc);
        return CPLAT_ERR_UNKNOWN;
    }

    (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                              "サービス '%s' を登録しました。", def->name);
    (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                              "開始するには: sudo systemctl start %s", def->name);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_service_os_uninstall(const cplat_service_definition *def)
{
    char unit_path[SYSTEMD_UNIT_PATH_SIZE];
    char svc_name_buf[SVC_NAME_SIZE];
    char err_msg[ERR_MSG_SIZE];
    char *argv_stop[] = {"systemctl", "stop", svc_name_buf, NULL};
    char *argv_disable[] = {"systemctl", "disable", svc_name_buf, NULL};
    char *argv_daemon_reload[] = {"systemctl", "daemon-reload", NULL};
    cplat_error err;
    int ret;
    int cmd_rc;

    if (cplat_snprintf(svc_name_buf, sizeof(svc_name_buf), "%s", def->name) != CPLAT_OK)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "サービス名が長すぎます。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    ret = check_root_privilege("uninstall");
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (cplat_snprintf(unit_path, sizeof(unit_path), "%s/%s.service", SYSTEMD_UNIT_DIR, def->name) != CPLAT_OK)
    {
        (void)cplat_tracer_write(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                 "ユニット ファイルのパスが長すぎます。");
        return CPLAT_ERR_BUFFER_TOO_SMALL;
    }

    /* サービスが動作中でない場合もあり、停止の失敗をエラーとせず継続するため、戻り値は明示的に破棄する。 */
    (void)run_command(argv_stop, SYSTEMCTL_STOP_TIMEOUT_SEC, NULL, NULL);

    cmd_rc = run_command(argv_disable, SYSTEMCTL_DEFAULT_TIMEOUT_SEC, NULL, NULL);
    if (cmd_rc != 0)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                  "systemctl disable %s が失敗しました (終了コード %d)。", def->name, cmd_rc);
    }

    cplat_error_clear(&err);

    if (cplat_remove(unit_path, &err) != 0 && cplat_error_get_errno(&err) != ENOENT)
    {
        (void)cplat_error_message(err_msg, sizeof(err_msg), &err);
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "%s の削除に失敗しました: %s", unit_path, err_msg);
        return cplat_error_to_result(&err);
    }

    (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                              "ユニット ファイルを削除しました: %s", unit_path);

    cmd_rc = run_command(argv_daemon_reload, SYSTEMCTL_DEFAULT_TIMEOUT_SEC, NULL, NULL);
    if (cmd_rc != 0)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                  "systemctl daemon-reload が失敗しました (終了コード %d)。", cmd_rc);
    }

    (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_INFO, NULL,
                              "サービス '%s' を解除しました。", def->name);

    return CPLAT_OK;
}

/*
 * ============================================================
 *  内部ヘルパー
 * ============================================================
 */

/* Doxygen コメントは、宣言に記載 */

static int validate_start_limit(unsigned int burst, cplat_timespan delay, cplat_timespan interval)
{
    uint64_t restarts = (uint64_t)(burst - 1U);
    uint64_t delay_sec = (uint64_t)delay.tv_sec;
    uint64_t product_sec;
    uint64_t product_nsec;
    uint64_t carry_sec;
    uint64_t remainder_nsec;

    /* 秒部: restarts * delay.tv_sec が INT64_MAX を超える場合は表せない。 */
    if (delay_sec > 0U && restarts > ((uint64_t)INT64_MAX / delay_sec))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    product_sec = restarts * delay_sec;

    /* ナノ秒部: restarts (32 ビット以下) * tv_nsec (1e9 未満) は符号なし 64 ビットに収まる。 */
    product_nsec = restarts * (uint64_t)delay.tv_nsec;
    carry_sec = product_nsec / 1000000000U;
    remainder_nsec = product_nsec % 1000000000U;

    if (carry_sec > ((uint64_t)INT64_MAX - product_sec))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    product_sec += carry_sec;

    if (product_sec > (uint64_t)interval.tv_sec ||
        (product_sec == (uint64_t)interval.tv_sec && remainder_nsec >= (uint64_t)interval.tv_nsec))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int format_systemd_timespan(cplat_timespan span, char *buffer_out, size_t buffer_size)
{
    uint64_t seconds = (uint64_t)span.tv_sec;
    uint64_t fraction_usec = ((uint64_t)span.tv_nsec + 999U) / 1000U;
    uint64_t total_usec;
    int ret;

    if (seconds > (UINT64_MAX / 1000000U))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    total_usec = seconds * 1000000U;
    if (fraction_usec > (UINT64_MAX - total_usec))
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    total_usec += fraction_usec;

    /*
     * 単位なしの値は秒、"ms" と "us" の接尾辞はミリ秒とマイクロ秒として解釈される。
     * see: https://www.freedesktop.org/software/systemd/man/latest/systemd.time.html
     */
    if ((total_usec % 1000000U) == 0U)
    {
        ret = cplat_snprintf(buffer_out, buffer_size, "%" PRIu64, total_usec / 1000000U);
    }
    else if ((total_usec % 1000U) == 0U)
    {
        ret = cplat_snprintf(buffer_out, buffer_size, "%" PRIu64 "ms", total_usec / 1000U);
    }
    else
    {
        ret = cplat_snprintf(buffer_out, buffer_size, "%" PRIu64 "us", total_usec);
    }

    return (ret == CPLAT_OK) ? CPLAT_OK : CPLAT_ERR_BUFFER_TOO_SMALL;
}

/* Doxygen コメントは、宣言に記載 */

static int check_root_privilege(const char *operation_name)
{
    int elevated = 0;
    int ret = cplat_elevated_process_is_elevated(&elevated);

    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (elevated == 0)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "%s には root 権限 (sudo) が必要です。", operation_name);
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int run_command(char *const argv[], const int64_t timeout_sec, cplat_process_output_fn output_fn,
                       void *output_context)
{
    cplat_process_exit_status status = {0};
    cplat_process_options options = {0};
    cplat_process_start_stage stage = CPLAT_PROCESS_START_STAGE_NONE;
    cplat_error detail = {0};
    cplat_timespan timeout;
    int result;

    options.argv = argv;
    options.termination_scope = CPLAT_PROCESS_TERMINATION_SCOPE_DESCENDANTS;

    if (output_fn != NULL)
    {
        options.stdout_spec.mode = CPLAT_PROCESS_STDIO_CALLBACK;
        options.output_fn = output_fn;
        options.output_context = output_context;
    }

    result = cplat_timespan_from_seconds(timeout_sec, &timeout);
    if (result == CPLAT_OK)
    {
        result = cplat_timespan_from_seconds(SYSTEMCTL_GRACE_PERIOD_SEC, &options.termination_grace_period);
    }

    if (result == CPLAT_OK)
    {
        result = cplat_process_run_sync(&options, timeout, &status, &stage, &detail);
    }

    if (result == CPLAT_ERR_TIMEOUT)
    {
        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "外部コマンドが期限 (%" PRId64 " 秒) までに終了しませんでした: %s %s", timeout_sec,
                                  argv[0], (argv[1] != NULL) ? argv[1] : "");
        return -1;
    }

    if (result != CPLAT_OK && stage != CPLAT_PROCESS_START_STAGE_NONE)
    {
        char message[ERR_MSG_SIZE];

        /* OS の関数の失敗でない場合 (メモリ不足など) は、OS の説明がないため、結果コードの説明を出力する。 */
        if (cplat_error_is_set(&detail) == 0 || cplat_error_message(message, sizeof(message), &detail) != CPLAT_OK)
        {
            (void)cplat_snprintf(message, sizeof(message), "%s", cplat_result_to_string(result));
        }

        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "外部コマンドを起動できませんでした: %s: %s", argv[0], message);
        return -1;
    }

    if (result != CPLAT_OK)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "外部コマンドの実行に失敗しました: %s", argv[0]);
        return -1;
    }

    if (status.kind == CPLAT_PROCESS_EXIT_KIND_ABNORMAL)
    {
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_ERROR, NULL,
                                  "外部コマンドが異常終了しました (シグナル %" PRIu32 "): %s", status.abnormal_code,
                                  argv[0]);
        return -1;
    }

    return status.exit_code;
}

/* Doxygen コメントは、宣言に記載 */

static void capture_version_line(const cplat_process_output_stream stream, const char *data, const size_t size,
                                 void *context)
{
    systemctl_version_capture *capture = (systemctl_version_capture *)context;
    size_t i;

    if (stream != CPLAT_PROCESS_OUTPUT_STREAM_STDOUT)
    {
        return;
    }

    /* fgets() と同じく、改行までか、領域の上限 (終端を除く) までを 1 行目として受け取る。 */
    for (i = 0U; i < size && capture->line_complete == 0; i++)
    {
        capture->line[capture->len] = data[i];
        capture->len++;

        if (data[i] == '\n' || capture->len + 1U >= sizeof(capture->line))
        {
            capture->line_complete = 1;
        }
    }

    capture->line[capture->len] = '\0';
}

/* Doxygen コメントは、宣言に記載 */

static int parse_systemd_major_version(const char *version_line)
{
    const char prefix[] = "systemd ";
    size_t index = 0U;
    int version = 0;
    int has_digit = 0;

    while (prefix[index] != '\0')
    {
        if (version_line[index] != prefix[index])
        {
            return -1;
        }

        index++;
    }

    while (version_line[index] >= '0' && version_line[index] <= '9')
    {
        has_digit = 1;
        version = (version * 10) + (version_line[index] - '0');
        index++;
    }

    if (has_digit == 0)
    {
        return -1;
    }

    return version;
}

/* Doxygen コメントは、宣言に記載 */

static int get_systemd_major_version(void)
{
    char arg_command[] = "systemctl";
    char arg_version[] = "--version";
    char *argv_version[] = {arg_command, arg_version, NULL};
    systemctl_version_capture capture;
    int version;

    memset(&capture, 0, sizeof(capture));

    /* 終了コードは、popen() による従来の取得と同じく判定に使わず、1 行目を受け取れたかで判定する。 */
    if (run_command(argv_version, SYSTEMCTL_DEFAULT_TIMEOUT_SEC, capture_version_line, &capture) < 0)
    {
        return -1;
    }

    if (capture.len == 0U)
    {
        return -1;
    }

    version = parse_systemd_major_version(capture.line);
    if (version < 0)
    {
        return -1;
    }

    return version;
}

/* Doxygen コメントは、宣言に記載 */

static void format_errno_message(const int err_num, char *buf, const size_t buf_size)
{
    cplat_error err;
    cplat_error_capture_errno(&err, err_num);

    if (cplat_error_message(buf, buf_size, &err) != CPLAT_OK)
    {
        (void)cplat_snprintf(buf, buf_size, "errno=%d", err_num);
    }
}

/* Doxygen コメントは、宣言に記載 */

static void trace_notify_failure(const char *message, const int result)
{
    if (result < 0)
    {
        char err_msg[ERR_MSG_SIZE];
        format_errno_message(-result, err_msg, sizeof(err_msg));

        /* トレースは補助の記録であり、出力の失敗で処理を変えないため、戻り値は明示的に破棄する。 */
        (void)cplat_tracer_writef(cplat_internal_service_get_tracer(), CPLAT_TRACE_LEVEL_WARNING, NULL,
                                  "sd_notify: %s の送信に失敗しました: %s", message, err_msg);
    }
}

#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
