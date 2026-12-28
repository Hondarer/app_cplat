/**
 *******************************************************************************
 *  @file           bench-tracer.c
 *  @brief          tracer の破棄経路と複数プロセス ファイル出力を測定します。
 *  @author         Tetsuo Honda
 *  @date           2026/08/30
 *  @version        1.0.0
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include <cplat/crt/stdio.h>
#include <cplat/console/console.h>
#include <cplat/clock/monotonic_time.h>
#include <cplat/runtime/process.h>
#include <cplat/trace/trace_file.h>
#include <cplat/trace/tracer.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

/** @brief 既定のプロセス数です。 */
#define DEFAULT_PROCESSES 16
/** @brief 各プロセスが出力する既定の行数です。 */
#define DEFAULT_MESSAGES 1000
/** @brief 数値引数を文字列へ変換する配列の大きさ [byte] (終端 NUL を含む) です。 */
#define NUMBER_TEXT_SIZE 32U

/** ファイル出力先の 1 世代あたりの大きさの上限 [byte] です。 */
#define BENCH_TRACER_SINK_MAX_SIZE 4096U

/** ファイル出力先の保持世代数です。 */
#define BENCH_TRACER_SINK_GENERATIONS 3

/** --worker モード起動時の argc 期待値 (args[] の並びに対応) です。 */
#define BENCH_TRACER_WORKER_ARGC 5

/**
 *  @brief          単調増加時計をナノ秒で取得します。
 *  @param[out]     nanoseconds_out ナノ秒時刻の格納先。
 *  @return         成功時は CPLAT_OK、失敗時は共通結果コードを返します。
 */
static int monotonic_ns(uint64_t *nanoseconds_out);

/**
 *  @brief          worker として共有ファイルへ出力します。
 *  @param[in]      path       出力先。
 *  @param[in]      messages   出力行数。
 *  @param[in]      buffered   OS バッファーを使う場合は 1。
 *  @return         成功時は 0、失敗時は 1 を返します。
 */
static int run_worker(const char *path, int messages, int buffered);

/**
 *  @brief          出力先がない tracer の破棄経路を測定します。
 *  @param[in]      messages  呼び出し回数。
 *  @return         成功時は 0、失敗時は 1 を返します。
 */
static int measure_filtered(int messages);

/**
 *  @brief          worker 群を起動し、終了までの時間を測定します。
 *  @param[in]      executable  この実行ファイルのパス。
 *  @param[in]      path        共有ログのパス。
 *  @param[in]      processes   worker 数。
 *  @param[in]      messages    worker ごとの出力行数。
 *  @param[in]      buffered    OS バッファーを使う場合は 1。
 *  @return         成功時は 0、失敗時は 1 を返します。
 */
static int measure_files(char *executable, char *path, int processes, int messages, int buffered);

/**
 *  @brief          コマンド エントリ ポイントです。
 *  @param[in]      argc  引数の個数。
 *  @param[in]      argv  引数配列。
 *  @return         成功時は 0、失敗時は 1 を返します。
 */
int main(int argc, char **argv)
{
    char *path = "bench-tracer.log";
    int processes = DEFAULT_PROCESSES;
    int messages = DEFAULT_MESSAGES;

    cplat_console_init();

    /* worker モードで起動された場合は worker 処理を実行して終了する。 */
    if (argc == BENCH_TRACER_WORKER_ARGC && strcmp(argv[1], "--worker") == 0)
    {
        int buffered;

        if (cplat_parse_int(&messages, argv[3], 10) != CPLAT_OK || cplat_parse_int(&buffered, argv[4], 10) != CPLAT_OK)
        {
            return 1;
        }

        return run_worker(argv[2], messages, buffered);
    }

    if (argc > 1)
    {
        path = argv[1];
    }

    if (argc > 2)
    {
        /* 数値として解釈できない値と、1 以上 INT_MAX 以下の範囲の外の値は、どちらも使い方を表示する。 */
        if (cplat_parse_int_range(&processes, argv[2], 10, 1, INT_MAX) != CPLAT_OK)
        {
            /* 失敗の経路の使い方の表示であり、診断の出力先がほかにないため、戻り値は明示的に破棄する。 */
            (void)fprintf(stderr, "usage: bench-tracer [path [processes [messages]]]\n");
            return 1;
        }
    }

    if (argc > 3)
    {
        if (cplat_parse_int_range(&messages, argv[3], 10, 1, INT_MAX) != CPLAT_OK)
        {
            /* 失敗の経路の使い方の表示であり、診断の出力先がほかにないため、戻り値は明示的に破棄する。 */
            (void)fprintf(stderr, "usage: bench-tracer [path [processes [messages]]]\n");
            return 1;
        }
    }

    if (messages > INT_MAX / processes)
    {
        /* 失敗の経路の診断と使い方の表示であり、診断の出力先がほかにないため、戻り値は明示的に破棄する。 */
        (void)fprintf(stderr, "bench-tracer: product of processes and messages does not fit in int\n"
                              "usage: bench-tracer [path [processes [messages]]]\n");
        return 1;
    }

    /* 破棄経路、非バッファー、OS バッファーありの順に測定を実行する。 */
    if (measure_filtered(messages * processes) != 0 || measure_files(argv[0], path, processes, messages, 0) != 0 ||
        measure_files(argv[0], path, processes, messages, 1) != 0)
    {
        return 1;
    }

    if (fflush(stdout) != 0 || ferror(stdout) != 0)
    {
        (void)fprintf(
            stderr,
            "bench-tracer: failed to write stdout\n"); /* 診断の出力先がほかにないため、戻り値は明示的に破棄する */
        return 1;
    }

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int monotonic_ns(uint64_t *nanoseconds_out)
{
    cplat_monotonic_time value;

    int ret = cplat_monotonic_time_now(&value);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    *nanoseconds_out = ((uint64_t)value.tv_sec * 1000000000U) + (uint64_t)value.tv_nsec;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

static int run_worker(const char *path, int messages, int buffered)
{
    int flags = CPLAT_TRACE_FILE_SINK_SHARED;
    cplat_trace_file_sink *sink;
    int index;

    if (buffered != 0)
    {
        flags |= CPLAT_TRACE_FILE_SINK_OS_BUFFERED;
    }

    sink = cplat_trace_file_sink_create(path, BENCH_TRACER_SINK_MAX_SIZE, BENCH_TRACER_SINK_GENERATIONS, flags);
    if (sink == NULL)
    {
        return 1;
    }

    /* 指定された行数のメッセージを共有シンクへ順次出力する。 */
    for (index = 0; index < messages; index++)
    {
        if (cplat_trace_file_sink_write(sink, CPLAT_TRACE_LEVEL_INFO, NULL, "benchmark message") != CPLAT_OK)
        {
            cplat_trace_file_sink_dispose(sink);
            return 1;
        }
    }

    cplat_trace_file_sink_dispose(sink);

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int measure_filtered(int messages)
{
    cplat_tracer *tracer = cplat_tracer_create(CPLAT_TRACER_CONCURRENCY_TRACER_MANAGED);
    uint64_t begin;
    uint64_t elapsed;
    int index;
    int failed = 0;

    if (tracer == NULL || cplat_tracer_set_stderr_level(tracer, CPLAT_TRACE_LEVEL_NONE) != CPLAT_OK ||
        cplat_tracer_set_file_level(tracer, NULL, CPLAT_TRACE_LEVEL_NONE, 0, 0, 0) != CPLAT_OK ||
        cplat_tracer_set_os_level(tracer, CPLAT_TRACE_LEVEL_NONE) != CPLAT_OK ||
        cplat_tracer_set_etw_level(tracer, CPLAT_TRACE_LEVEL_NONE) != CPLAT_OK ||
        cplat_tracer_start(tracer) != CPLAT_OK)
    {
        cplat_tracer_dispose(&tracer);
        return 1;
    }

    if (monotonic_ns(&begin) != CPLAT_OK)
    {
        cplat_tracer_dispose(&tracer);
        return 1;
    }

    /* 出力先が無効な tracer に対してメッセージを発行し、破棄処理の負荷を測定する。 */
    for (index = 0; index < messages; index++)
    {
        if (cplat_tracer_writef(tracer, CPLAT_TRACE_LEVEL_INFO, NULL, "filtered=%d", index) != CPLAT_OK)
        {
            failed = 1;
        }
    }

    if (monotonic_ns(&elapsed) != CPLAT_OK)
    {
        cplat_tracer_dispose(&tracer);
        return 1;
    }

    /* 書き込みに失敗した測定値は、破棄の経路の負荷を表さないため出力しない。 */
    if (failed != 0)
    {
        cplat_tracer_dispose(&tracer);
        return 1;
    }

    elapsed -= begin;

    /*
     * 測定結果の出力の失敗は標準出力のストリームに残り、main が終了の直前にまとめて検査するため、
     * 戻り値は明示的に破棄する。
     */
    (void)printf("filtered,processes=1,messages=%d,total_ns=%llu,ns_per_message=%llu\n", messages,
                 (unsigned long long)elapsed, (unsigned long long)(elapsed / (uint64_t)messages));
    cplat_tracer_dispose(&tracer);

    return 0;
}

/* Doxygen コメントは、宣言に記載 */

static int measure_files(char *executable, char *path, int processes, int messages, int buffered)
{
    cplat_process **children;
    char messages_text[NUMBER_TEXT_SIZE];
    char buffered_text[NUMBER_TEXT_SIZE];
    uint64_t begin;
    uint64_t elapsed;
    int index;
    int failed = 0;

    children = (cplat_process **)cplat_calloc((size_t)processes, sizeof(*children));
    if (children == NULL)
    {
        return 1;
    }

    if (cplat_snprintf(messages_text, sizeof(messages_text), "%d", messages) != CPLAT_OK ||
        cplat_snprintf(buffered_text, sizeof(buffered_text), "%d", buffered) != CPLAT_OK)
    {
        cplat_free(children);
        return 1;
    }

    if (monotonic_ns(&begin) != CPLAT_OK)
    {
        cplat_free(children);
        return 1;
    }

    /* worker プロセスを並行して起動する。 */
    for (index = 0; index < processes; index++)
    {
        char *args[] = {executable, "--worker", path, messages_text, buffered_text, NULL};
        cplat_process_options options = {0};

        options.argv = args;
        options.stdin_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
        options.stdout_spec.mode = CPLAT_PROCESS_STDIO_NULL_DEVICE;
        options.stderr_spec.mode = CPLAT_PROCESS_STDIO_INHERIT;

        if (cplat_process_start(&options, &children[index], NULL, NULL) != CPLAT_OK)
        {
            failed = 1;
            break;
        }
    }

    /* 全 worker プロセスの終了を待機し、終了の値を回収する。 */
    for (index = 0; index < processes; index++)
    {
        cplat_process_exit_status status = {0};

        if (children[index] != NULL &&
            (cplat_process_wait(children[index], cplat_timespan_infinity()) != CPLAT_OK ||
             cplat_process_get_exit_status(children[index], &status) != CPLAT_OK || status.exit_code != 0))
        {
            failed = 1;
        }

        cplat_process_dispose(children[index]);
    }

    if (monotonic_ns(&elapsed) != CPLAT_OK)
    {
        cplat_free(children);
        return 1;
    }

    elapsed -= begin;
    const char *mode;

    if (buffered != 0)
    {
        mode = "buffered";
    }
    else
    {
        mode = "durable";
    }

    /*
     * 測定結果の出力の失敗は標準出力のストリームに残り、main が終了の直前にまとめて検査するため、
     * 戻り値は明示的に破棄する。
     */
    (void)printf("file_%s,processes=%d,messages=%d,total_ns=%llu,ns_per_message=%llu\n", mode, processes,
                 processes * messages, (unsigned long long)elapsed,
                 (unsigned long long)(elapsed / ((uint64_t)processes * (uint64_t)messages)));
    cplat_free(children);

    return failed;
}
