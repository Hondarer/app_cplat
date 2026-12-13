/**
 *******************************************************************************
 *  @file           shutdown.c
 *  @brief          プロセスを終了する共通処理を実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/05/06
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/base/result.h>
#include <cplat/crt/stdlib.h>
#include <cplat/runtime/process.h>
#include <cplat/runtime/shutdown.h>
#include <cplat/runtime/shutdown_internal.h>
#include <cplat/runtime/shutdown_relay.h>
#include <cplat/sync/sync.h>
#include <cplat/sync/sync_internal.h>

#include <stdint.h>
#include <stdlib.h>

#if defined(PLATFORM_LINUX)
    #include <errno.h>
    #include <poll.h>
    #include <pthread.h>
    #include <signal.h>
    #include <sys/eventfd.h>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>

    /*
     * 時間の上限があるコンソール制御イベントの上限を取得する SystemParametersInfoW の取り込みライブラリ。
     * cplat は Shell32.dll (User32.dll に依存する) をすでに読み込むため、受け取るコンソール制御イベントは変わらない。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow
     * see: https://learn.microsoft.com/en-us/windows/console/setconsolectrlhandler
     */
    #pragma comment(lib, "User32.lib")

    /*
     * 古い SDK に定義がない場合に補う、SystemParametersInfoW の uiAction の値。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow
     */
    #ifndef SPI_GETHUNGAPPTIMEOUT
        #define SPI_GETHUNGAPPTIMEOUT 0x0078
    #endif
    #ifndef SPI_GETWAITTOKILLTIMEOUT
        #define SPI_GETWAITTOKILLTIMEOUT 0x007A
    #endif
    #ifndef SPI_GETWAITTOKILLSERVICETIMEOUT
        #define SPI_GETWAITTOKILLSERVICETIMEOUT 0x007C
    #endif
#endif

/*
 * 時間の上限があるコンソール制御イベントで、取得した上限から差し引く余裕 [ms]。
 * ハンドラーの中の処理と、親の終了の手順に要する時間を見込む。
 */
#define SHUTDOWN_RELAY_LIMIT_MARGIN_MS 1000U

/*
 * 内部の後始末の登録簿の上限。現在の用途 (昇格プロセスの報告先、既定の引数パーサー) に対して余裕を持つ。
 * 上限を超える登録は CPLAT_ERR_LIMIT_EXCEEDED を返し、開発時に検出できるようにする。
 */
#define INTERNAL_CLEANUP_MAX 16

#if defined(PLATFORM_LINUX)
/* s_relay_active のうち、終了要求コールバックを登録していない親が終了要求を受け、親の終了が決まったことを表すビット。 */
    #define SHUTDOWN_RELAY_DECIDED_BIT ((int32_t)0x40000000)

/* s_relay_active のうち、登録中の同期の実行の数を表すビット。 */
    #define SHUTDOWN_RELAY_COUNT_MASK ((int32_t)0x3FFFFFFF)

/* 専用スレッドへ渡すシグナル番号の上限 (この値を含まない)。s_signal_pending のビットの数と同じ。 */
    #define SHUTDOWN_SIGNAL_NUMBER_LIMIT 32
#endif

typedef struct shutdown_callback_entry
{
    cplat_shutdown_fn callback;
    void *context;
    struct shutdown_callback_entry *next;
} shutdown_callback_entry;

static void init_shutdown_lock(void);
static void shutdown_lock(void);
static void shutdown_unlock(void);
static cplat_shutdown_event make_normal_exit_event(void);
static void free_callback_list(shutdown_callback_entry *entry);
static int invoke_shutdown_callbacks_once(const cplat_shutdown_event *event);
static int invoke_shutdown_request_callbacks_once(const cplat_shutdown_event *event, int *handled_out);
static void shutdown_atexit_callback(void);
#if defined(PLATFORM_LINUX)
static void shutdown_signal_handler(int signal_number);
static void *signal_worker_main(void *arg);
static void signal_worker_dispatch(int signal_number);
#elif defined(PLATFORM_WINDOWS)
static BOOL WINAPI shutdown_console_ctrl_handler(DWORD ctrl_type);
#endif
static void install_shutdown_hooks(void);
static int prepare_shutdown(void);
#if defined(PLATFORM_LINUX)
static void init_signal_worker(void);
static int ensure_signal_worker(void);
static int start_signal_worker(void);
static void shutdown_atfork_child(void);
#endif
static void init_relay(void);
#if defined(PLATFORM_LINUX)
static int relay_open_doorbell(void);
#endif
static void relay_remove_locked(const cplat_internal_shutdown_relay_waiter *waiter);
static void relay_drain_doorbell_locked(void);
static void relay_notify(void);
#if defined(PLATFORM_LINUX)
static int relay_try_enter_locked(void);
static int32_t relay_mark_decided(void);
static int relay_defer_signal(int signal_number);
static void run_signal_shutdown(int signal_number);
#elif defined(PLATFORM_WINDOWS)
static int relay_is_decided(void);
static void relay_hold_for_waiters(DWORD ctrl_type);
static int relay_query_limit(DWORD ctrl_type, uint64_t *limit_ms_out);
static int relay_fits_limit(uint64_t grace_ms, uint64_t limit_ms);
#endif
static void invoke_internal_cleanup(void);

static shutdown_callback_entry *s_shutdown_callbacks = NULL;
static shutdown_callback_entry *s_shutdown_request_callbacks = NULL;
static cplat_local_lock *s_shutdown_lock;
static cplat_once_flag s_shutdown_lock_once = {0};
static cplat_once_flag s_shutdown_hook_once = {0};

/* 排他ロックの生成の結果。登録関数は、生成に失敗した場合に登録を拒否する。 */
static int s_shutdown_lock_result = CPLAT_OK;

/* 終了フック (atexit、シグナル、コンソール ハンドラー) の登録の結果。1 つでも失敗した場合は CPLAT_ERR_UNKNOWN。 */
static int s_shutdown_hook_result = CPLAT_OK;
static int s_shutdown_started = 0;
static int s_shutdown_request_started = 0;

#if defined(PLATFORM_LINUX)
/*
 * シグナルを受けた後の処理 (終了要求コールバック、終了コールバック、シグナルの再送出) を行う専用スレッドの状態。
 * シグナル ハンドラーは、受けたシグナルの番号を s_signal_pending に記録し、s_signal_fd (eventfd) へ書き込むだけにする。
 * 専用スレッドと eventfd は、プロセスで最初の終了処理の準備で作り、プロセスが終了するまで残す。
 * fork() の子には専用スレッドが引き継がれないため、子では s_signal_ready を 0 にして eventfd を閉じ、
 * 子でコールバックを登録し直した時点、または中継の対象の実行を登録した時点で作り直す。
 */
static cplat_once_flag s_signal_worker_once = {0};

/* 専用スレッドの準備 (pthread_atfork の登録と、専用スレッドと eventfd の生成) の結果。 */
static int s_signal_worker_result = CPLAT_OK;

/* 0 以外: このプロセスに専用スレッドがある。シグナル ハンドラーと fork() の子のハンドラーが読み書きする。 */
static cplat_atomic_i32 s_signal_ready = CPLAT_ATOMIC_INIT(0);

/* 専用スレッドへの通知の eventfd。未作成は -1。 */
static cplat_atomic_i32 s_signal_fd = CPLAT_ATOMIC_INIT(-1);

/* 専用スレッドが処理していないシグナルの番号のビット (1U << シグナル番号) の集合。 */
static cplat_atomic_u32 s_signal_pending = CPLAT_ATOMIC_INIT(0U);
#endif

/*
 * cplat_exit はロックなしで書き、atexit 経路が読む。
 * 終了コードを書いてから有効フラグを release で書き、有効フラグを acquire で読んでから終了コードを読む。
 */
static cplat_atomic_i32 s_exit_code = CPLAT_ATOMIC_INIT(0);
static cplat_atomic_i32 s_exit_code_valid = CPLAT_ATOMIC_INIT(0);

/*
 * 終了要求の中継の状態。
 * 待機中の同期の実行の一覧は s_relay_lock で保護する。Linux のシグナル ハンドラーは s_relay_lock を取らず、
 * 通知の世代と、通知の資源 (eventfd) への書き込みと、不可分の変数だけを使う。
 * 通知の資源は、一覧のすべての要素が最新の世代を確かめるか、通知を待つのをやめるまで、通知を示し続ける。
 */
static cplat_once_flag s_relay_once = {0};
static int s_relay_init_result = CPLAT_OK;
static cplat_local_lock *s_relay_lock = NULL;
static cplat_internal_shutdown_relay_waiter *s_relay_waiters = NULL;
static cplat_atomic_u32 s_relay_generation = CPLAT_ATOMIC_INIT(0U);

/*
 * 登録中の同期の実行の数。
 * Linux では、SHUTDOWN_RELAY_DECIDED_BIT に親の終了が決まったことを合わせて持つ。親の終了を判定する専用スレッドは
 * s_relay_lock を取らないため、登録 (数の増加) と親の終了の判定を、s_relay_lock の中の 1 語の比較交換で行う。
 * 専用スレッドが判定のビットを立てる操作と、登録の比較交換は、必ずどちらかが先に定まる。
 */
static cplat_atomic_i32 s_relay_active = CPLAT_ATOMIC_INIT(0);
#if defined(PLATFORM_LINUX)
/* 通知の資源 (eventfd)。未作成と、fork() の子で閉じた後は -1。シグナル ハンドラーが読むため、不可分の変数にする。 */
static cplat_atomic_i32 s_relay_doorbell = CPLAT_ATOMIC_INIT(-1);

/* 保留した終了要求のシグナル番号。0 は保留なし。 */
static cplat_atomic_i32 s_relay_pending_signal = CPLAT_ATOMIC_INIT(0);
#elif defined(PLATFORM_WINDOWS)
/* 通知の資源 (手動リセットのイベント)。 */
static HANDLE s_relay_doorbell = NULL;

/* ハンドラーが待つ実行がすべて子の終了を見届けたことを知らせるイベント。 */
static HANDLE s_relay_done = NULL;

/*
 * 0 以外: 終了要求コールバックを登録していない親が終了要求を受け、親の終了が決まった。
 * 登録との順序を定めるため、s_relay_lock の中で書く (中継の状態を作れなかった場合を除く)。
 */
static cplat_atomic_i32 s_relay_decided = CPLAT_ATOMIC_INIT(0);

/* ハンドラーが子の終了を待つ実行の数 (直ちに強制終了した実行を除く)。s_relay_lock で保護する。 */
static int s_relay_waited_count = 0;

/* 0 以外: cplat_service_run() が SCM のディスパッチャーへの接続に成功している。 */
static cplat_atomic_i32 s_relay_service_connected = CPLAT_ATOMIC_INIT(0);
#endif

/*
 * 内部の後始末の登録簿。正常な終了 (atexit) のとき、利用者の終了コールバックの後に逆順で実行する。
 * シグナルやコンソールを閉じる操作の経路では実行しない。
 *
 * shutdown.c 自身の資源 (s_shutdown_lock, s_relay_lock) は、この段そのものが使う資源であり、
 * invoke_internal_cleanup が s_shutdown_lock の中から呼ばれないため、解放しない。
 * 他のモジュールの資源は、各モジュールのソースにコメントを残す。
 */
static cplat_internal_cleanup_fn s_internal_cleanup[INTERNAL_CLEANUP_MAX];
static int s_internal_cleanup_count = 0;

/* Doxygen コメントは、宣言に記載 */

int cplat_shutdown_register(cplat_shutdown_fn callback, void *context)
{
    shutdown_callback_entry *entry;
    int result = CPLAT_OK;

    if (callback == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (prepare_shutdown() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

#if defined(PLATFORM_LINUX)
    /* fork() の子で専用スレッドがなければ、ここで作り直す。 */
    if (ensure_signal_worker() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }
#endif

    entry = (shutdown_callback_entry *)cplat_malloc(sizeof(*entry));
    if (entry == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    entry->callback = callback;
    entry->context = context;

    shutdown_lock();

    if (s_shutdown_started)
    {
        result = CPLAT_ERR_UNKNOWN;
    }
    else
    {
        entry->next = s_shutdown_callbacks;
        s_shutdown_callbacks = entry;
    }

    shutdown_unlock();

    if (result != CPLAT_OK)
    {
        cplat_free(entry);
    }

    return result;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_exit(const int code)
{
    int effective_code = code;

    if (code < 0 || code > (CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE - 1))
    {
        effective_code = CPLAT_EXIT_CODE_RESERVED_OUT_OF_RANGE;
    }

    cplat_atomic_store_i32(&s_exit_code, (int32_t)effective_code, CPLAT_MEMORY_ORDER_RELAXED);
    cplat_atomic_store_i32(&s_exit_code_valid, 1, CPLAT_MEMORY_ORDER_RELEASE);
    exit(effective_code);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_shutdown_request_register(cplat_shutdown_fn callback, void *context)
{
    shutdown_callback_entry *entry;
    int result = CPLAT_OK;

    if (callback == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (prepare_shutdown() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

#if defined(PLATFORM_LINUX)
    /* fork() の子で専用スレッドがなければ、ここで作り直す。 */
    if (ensure_signal_worker() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }
#endif

    entry = (shutdown_callback_entry *)cplat_malloc(sizeof(*entry));
    if (entry == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    entry->callback = callback;
    entry->context = context;

    shutdown_lock();

    if (s_shutdown_started || s_shutdown_request_started)
    {
        result = CPLAT_ERR_UNKNOWN;
    }
    else
    {
        entry->next = s_shutdown_request_callbacks;
        s_shutdown_request_callbacks = entry;
    }

    shutdown_unlock();

    if (result != CPLAT_OK)
    {
        cplat_free(entry);
    }

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_shutdown_invoke_for_test(const cplat_shutdown_event *event, int *invoked_out)
{
    int rc = invoke_shutdown_callbacks_once(event);

    if (rc < 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (invoked_out != NULL)
    {
        if (rc == 0)
        {
            *invoked_out = 1;
        }
        else
        {
            *invoked_out = 0;
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_shutdown_request_invoke_for_test(const cplat_shutdown_event *event, int *invoked_out)
{
    int rc = invoke_shutdown_request_callbacks_once(event, NULL);

    if (rc < 0)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (invoked_out != NULL)
    {
        if (rc == 0)
        {
            *invoked_out = 1;
        }
        else
        {
            *invoked_out = 0;
        }
    }

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_shutdown_reset_for_test(void)
{
    shutdown_callback_entry *shutdown_entry;
    shutdown_callback_entry *request_entry;
    int locked;

    /* 排他を生成できなかった状態でも、排他を取らずに状態を戻す。 */
    cplat_call_once(&s_shutdown_lock_once, init_shutdown_lock);
    locked = (s_shutdown_lock_result == CPLAT_OK);
    if (locked)
    {
        shutdown_lock();
    }

    shutdown_entry = s_shutdown_callbacks;
    s_shutdown_callbacks = NULL;
    request_entry = s_shutdown_request_callbacks;
    s_shutdown_request_callbacks = NULL;
    s_shutdown_started = 0;
    s_shutdown_request_started = 0;
    cplat_atomic_store_i32(&s_exit_code, 0, CPLAT_MEMORY_ORDER_RELAXED);
    cplat_atomic_store_i32(&s_exit_code_valid, 0, CPLAT_MEMORY_ORDER_RELAXED);
#if defined(PLATFORM_LINUX)
    cplat_atomic_store_i32(&s_relay_pending_signal, 0, CPLAT_MEMORY_ORDER_SEQ_CST);

    {
        int32_t state = cplat_atomic_load_i32(&s_relay_active, CPLAT_MEMORY_ORDER_SEQ_CST);

        /* 登録中の数は保ち、親の終了が決まったことを表すビットだけを戻す。失敗した場合は state が最新の値になる。 */
        while (cplat_atomic_compare_exchange_i32(&s_relay_active, &state, state & SHUTDOWN_RELAY_COUNT_MASK,
                                                 CPLAT_MEMORY_ORDER_SEQ_CST) == 0)
        {
        }
    }
#elif defined(PLATFORM_WINDOWS)
    cplat_atomic_store_i32(&s_relay_decided, 0, CPLAT_MEMORY_ORDER_SEQ_CST);
#endif

    if (locked)
    {
        shutdown_unlock();
    }

    free_callback_list(shutdown_entry);
    free_callback_list(request_entry);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_shutdown_relay_begin(cplat_internal_shutdown_relay_waiter *waiter, intptr_t *doorbell_out)
{
    uint32_t generation;
    int canceled = 0;

    if (waiter == NULL || doorbell_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /* 終了処理のハンドラーが未設置であれば、cplat_shutdown_register() と同じ方法で設置する。 */
    if (prepare_shutdown() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

#if defined(PLATFORM_LINUX)
    /*
     * fork() の子でも、中継の対象の実行で専用スレッドを作り直す。終了処理を登録していない子でも、親の終了を
     * 保留できるようにするためである。通知の資源は、この後に作り直す。
     */
    if (ensure_signal_worker() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }
#endif

    cplat_call_once(&s_relay_once, init_relay);

    if (s_relay_init_result != CPLAT_OK)
    {
        return s_relay_init_result;
    }

    cplat_internal_local_lock_lock_or_abort(s_relay_lock);

#if defined(PLATFORM_LINUX)
    /* fork() の子では、子のハンドラーが通知の資源を閉じているため、ここで作り直す。 */
    if (relay_open_doorbell() != CPLAT_OK)
    {
        cplat_local_lock_unlock(s_relay_lock);
        return CPLAT_ERR_UNKNOWN;
    }
#endif

    /*
     * 登録の時点の世代は、登録と判定より前に読む。登録が判定より先に定まった場合、親の終了を判定する側は判定の後に
     * もう一度世代を進めるため、この要素は必ずその通知を受ける。
     */
    generation = cplat_atomic_load_u32(&s_relay_generation, CPLAT_MEMORY_ORDER_SEQ_CST);

    /*
     * 親の終了の判定と登録を、このロックの中で行う。親の終了が決まった後に登録を始めた実行は、待機中に数えず、
     * 子を起動させずに CPLAT_ERR_CANCELED を返す。
     * Linux の専用スレッドはロックを取らないため、判定と登録 (数の増加) を 1 語の比較交換で行う。
     * Windows のハンドラーは、このロックの中で親の終了が決まったことを記録する。
     */
#if defined(PLATFORM_LINUX)
    canceled = (relay_try_enter_locked() == 0) ? 1 : 0;
#elif defined(PLATFORM_WINDOWS)
    canceled = relay_is_decided();
#endif

    if (canceled != 0)
    {
        cplat_local_lock_unlock(s_relay_lock);
        return CPLAT_ERR_CANCELED;
    }

    waiter->start_generation = generation;
    waiter->observed_generation = generation;
    waiter->watching = 1;
    waiter->forced = 0;
    waiter->next = s_relay_waiters;
    s_relay_waiters = waiter;
#if defined(PLATFORM_WINDOWS)
    (void)cplat_atomic_fetch_add_i32(&s_relay_active, 1, CPLAT_MEMORY_ORDER_SEQ_CST); /* 戻り値の以前の値は使わない */
    s_relay_waited_count++;
#endif

    cplat_local_lock_unlock(s_relay_lock);

#if defined(PLATFORM_LINUX)
    *doorbell_out = (intptr_t)cplat_atomic_load_i32(&s_relay_doorbell, CPLAT_MEMORY_ORDER_ACQUIRE);
#elif defined(PLATFORM_WINDOWS)
    *doorbell_out = (intptr_t)s_relay_doorbell;
#endif

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_shutdown_relay_set_job(cplat_internal_shutdown_relay_waiter *waiter, void *job)
{
    if (waiter == NULL)
    {
        return;
    }

    cplat_internal_local_lock_lock_or_abort(s_relay_lock);
    waiter->job = job;
    cplat_local_lock_unlock(s_relay_lock);
}

/* Doxygen コメントは、宣言に記載 */

cplat_internal_shutdown_relay_notice cplat_internal_shutdown_relay_check(cplat_internal_shutdown_relay_waiter *waiter)
{
    cplat_internal_shutdown_relay_notice result = CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE;
    uint32_t generation;

    if (waiter == NULL)
    {
        return CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE;
    }

    cplat_internal_local_lock_lock_or_abort(s_relay_lock);
    generation = cplat_atomic_load_u32(&s_relay_generation, CPLAT_MEMORY_ORDER_SEQ_CST);

    if (waiter->watching != 0)
    {
        if (waiter->forced != 0)
        {
            result = CPLAT_INTERNAL_SHUTDOWN_RELAY_FORCED;
        }
        else if (generation != waiter->start_generation)
        {
            result = CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST;
        }

        if (result != CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE)
        {
            waiter->observed_generation = generation;
            waiter->watching = 0;
        }
    }

    relay_drain_doorbell_locked();
    cplat_local_lock_unlock(s_relay_lock);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_shutdown_relay_stop_watching(cplat_internal_shutdown_relay_waiter *waiter)
{
    if (waiter == NULL)
    {
        return;
    }

    cplat_internal_local_lock_lock_or_abort(s_relay_lock);
    waiter->watching = 0;
    relay_drain_doorbell_locked();
    cplat_local_lock_unlock(s_relay_lock);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_shutdown_relay_end(cplat_internal_shutdown_relay_waiter *waiter)
{
#if defined(PLATFORM_LINUX)
    int32_t previous;
#elif defined(PLATFORM_WINDOWS)
    int last_waited = 0;
#endif

    if (waiter == NULL)
    {
        return;
    }

    cplat_internal_local_lock_lock_or_abort(s_relay_lock);
    relay_remove_locked(waiter);
    waiter->watching = 0;
    relay_drain_doorbell_locked();
#if defined(PLATFORM_WINDOWS)
    if (waiter->forced == 0)
    {
        s_relay_waited_count--;

        if (s_relay_waited_count == 0 && relay_is_decided() != 0)
        {
            last_waited = 1;
        }
    }
#endif
    cplat_local_lock_unlock(s_relay_lock);

#if defined(PLATFORM_LINUX)
    /*
     * 数の減少と、親の終了が決まったかの読み取りを 1 語の操作で行う。最後の要素で親の終了が決まっていれば、
     * 専用スレッドは待機中の要素を見て保留したため、ここで処理する。
     */
    previous = cplat_atomic_fetch_sub_i32(&s_relay_active, 1, CPLAT_MEMORY_ORDER_SEQ_CST);
    if ((previous & SHUTDOWN_RELAY_COUNT_MASK) == 1 && (previous & SHUTDOWN_RELAY_DECIDED_BIT) != 0)
    {
        const int32_t signal_number = cplat_atomic_load_i32(&s_relay_pending_signal, CPLAT_MEMORY_ORDER_SEQ_CST);

        /* 保留した終了要求を、専用スレッドと同じ手順で処理する。親が終了するため、通常は戻らない。 */
        if (signal_number != 0)
        {
            run_signal_shutdown((int)signal_number);
        }
    }
#elif defined(PLATFORM_WINDOWS)
    /* Windows のハンドラーは待つ実行の数で判定するため、以前の値は使わない。 */
    (void)cplat_atomic_fetch_sub_i32(&s_relay_active, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

    if (last_waited != 0)
    {
        /*
         * ハンドラーへ完了を知らせ、OS の既定の処理が親を終了させるまで待つ。
         * イベントのセットに失敗すると、ハンドラーは待ち続け、OS の既定の処理で親が終了しなくなるが、
         * 知らせる手段がほかにないため、戻り値は明示的に破棄する。
         */
        (void)SetEvent(s_relay_done);

        for (;;)
        {
            Sleep(INFINITE);
        }
    }
#endif
}

/* Doxygen コメントは、宣言に記載 */

void cplat_internal_shutdown_set_service_connected(const int connected)
{
#if defined(PLATFORM_WINDOWS)
    cplat_atomic_store_i32(&s_relay_service_connected, (connected != 0) ? 1 : 0, CPLAT_MEMORY_ORDER_RELEASE);
#else
    (void)connected;
#endif
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_cleanup_register(cplat_internal_cleanup_fn cleanup)
{
    int result = CPLAT_OK;

    if (cleanup == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (prepare_shutdown() != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    shutdown_lock();

    if (s_internal_cleanup_count >= INTERNAL_CLEANUP_MAX)
    {
        result = CPLAT_ERR_LIMIT_EXCEEDED;
    }
    else
    {
        s_internal_cleanup[s_internal_cleanup_count] = cleanup;
        s_internal_cleanup_count++;
    }

    shutdown_unlock();

    return result;
}

static void init_shutdown_lock(void)
{
    s_shutdown_lock_result = cplat_local_lock_create(&s_shutdown_lock);
}

static void shutdown_lock(void)
{
    cplat_call_once(&s_shutdown_lock_once, init_shutdown_lock);
    cplat_internal_local_lock_lock_or_abort(s_shutdown_lock);
}

static void shutdown_unlock(void)
{
    cplat_local_lock_unlock(s_shutdown_lock);
}

static cplat_shutdown_event make_normal_exit_event(void)
{
    cplat_shutdown_event event;

    event.reason = CPLAT_SHUTDOWN_REASON_NORMAL_EXIT;

    if (cplat_atomic_load_i32(&s_exit_code_valid, CPLAT_MEMORY_ORDER_ACQUIRE) != 0)
    {
        event.code_kind = CPLAT_SHUTDOWN_CODE_KIND_EXIT_CODE;
        event.code = (int)cplat_atomic_load_i32(&s_exit_code, CPLAT_MEMORY_ORDER_RELAXED);
    }
    else
    {
        event.code_kind = CPLAT_SHUTDOWN_CODE_KIND_NONE;
        event.code = 0;
    }

    return event;
}

static void free_callback_list(shutdown_callback_entry *entry)
{
    while (entry != NULL)
    {
        shutdown_callback_entry *next = entry->next;
        cplat_free(entry);
        entry = next;
    }
}

/*
 * 登録済みのシャットダウン コールバックを一度だけ順に呼び出し、エントリを解放する。
 * コールバック実行中にロックを保持し続けないよう、リストを取り出してロック外で実行する。
 * event が NULL の場合は -1、すでに実行開始済みの場合は 1、実行した場合は 0 を返す。
 * 排他ロックを生成できなかった場合は、登録済みのコールバックがないため、何もせずに 0 を返す。
 */
static int invoke_shutdown_callbacks_once(const cplat_shutdown_event *event)
{
    shutdown_callback_entry *callbacks;
    shutdown_callback_entry *entry;

    if (event == NULL)
    {
        return -1;
    }

    /* 排他を生成できなかった場合は登録も失敗しているため、実行対象なしとして返す。 */
    cplat_call_once(&s_shutdown_lock_once, init_shutdown_lock);

    if (s_shutdown_lock_result != CPLAT_OK)
    {
        return 0;
    }

    shutdown_lock();

    if (s_shutdown_started)
    {
        shutdown_unlock();
        return 1;
    }

    s_shutdown_started = 1;
    callbacks = s_shutdown_callbacks;
    s_shutdown_callbacks = NULL;
    shutdown_unlock();

    entry = callbacks;
    while (entry != NULL)
    {
        shutdown_callback_entry *next = entry->next;
        entry->callback(event, entry->context);
        cplat_free(entry);
        entry = next;
    }

    return 0;
}

/*
 * 登録済みのシャットダウン要求コールバックを一度だけ順に呼び出し、エントリを解放する。
 * 登録エントリがあり処理された場合は handled_out に 1、それ以外は 0 を設定する。
 * event が NULL の場合は -1、すでに通常シャットダウンまたは要求処理が開始済みの場合は 1、
 * 実行した場合は 0 を返す。排他ロックを生成できなかった場合は、登録済みのコールバックがないため、
 * handled_out に 0 を設定して 0 を返す。
 */
static int invoke_shutdown_request_callbacks_once(const cplat_shutdown_event *event, int *handled_out)
{
    shutdown_callback_entry *callbacks;
    shutdown_callback_entry *entry;

    if (event == NULL)
    {
        return -1;
    }

    if (handled_out != NULL)
    {
        *handled_out = 0;
    }

    /* 排他を生成できなかった場合は登録も失敗しているため、実行対象なしとして返す。 */
    cplat_call_once(&s_shutdown_lock_once, init_shutdown_lock);

    if (s_shutdown_lock_result != CPLAT_OK)
    {
        return 0;
    }

    shutdown_lock();

    if (s_shutdown_started || s_shutdown_request_started)
    {
        shutdown_unlock();
        return 1;
    }

    s_shutdown_request_started = 1;
    callbacks = s_shutdown_request_callbacks;
    s_shutdown_request_callbacks = NULL;
    shutdown_unlock();

    if (handled_out != NULL && callbacks != NULL)
    {
        *handled_out = 1;
    }

    entry = callbacks;
    while (entry != NULL)
    {
        shutdown_callback_entry *next = entry->next;
        entry->callback(event, entry->context);
        cplat_free(entry);
        entry = next;
    }

    return 0;
}

/*
 * 通常の終了で、登録済みの終了コールバックを実行する。シグナルを受けた専用スレッドがすでに終了コールバックの
 * 実行を始めている場合 (exit() とシグナルが重なった場合) は、その完了を待たずに戻る。
 * 利用者の終了コールバックの後に、内部の後始末を実行する。
 */
static void shutdown_atexit_callback(void)
{
    cplat_shutdown_event event = make_normal_exit_event();

    /* 局所変数を渡すため -1 は返らず、1 は別の経路が先に実行したことを表すだけのため、戻り値は明示的に破棄する。 */
    (void)invoke_shutdown_callbacks_once(&event);

    /* 利用者の終了コールバックの後に、内部の後始末を実行する。 */
    invoke_internal_cleanup();
}

#if defined(PLATFORM_LINUX)
/*
 * 終了のシグナルを受ける。シグナル ハンドラーでは async-signal-safe な操作 (errno の保存と復元、不可分の変数の操作、
 * write()、signal()、raise()) だけを行う。排他ロック、メモリの解放、コールバックの呼び出しは、専用スレッドで行う。
 * 専用スレッドがない場合 (fork() の子で登録し直す前) は、コールバックを呼ばず、既定の動作に戻して再送出する。
 * see: https://man7.org/linux/man-pages/man7/signal-safety.7.html
 */
static void shutdown_signal_handler(const int signal_number)
{
    const int saved_errno = errno;

    /* 待機中の同期の実行を、既存の処理より前に起こす。 */
    relay_notify();

    if (cplat_atomic_load_i32(&s_signal_ready, CPLAT_MEMORY_ORDER_ACQUIRE) == 0 || signal_number <= 0 ||
        signal_number >= SHUTDOWN_SIGNAL_NUMBER_LIMIT)
    {
        /*
         * signal_number はこのハンドラーを設置したシグナルであり、シグナル ハンドラーには失敗を伝える先がないため、
         * signal と raise の戻り値は明示的に破棄する。ハンドラーの実行中は同じシグナルがブロックされているため、
         * 再送出したシグナルは、ハンドラーから戻った時点で既定の動作により処理される。
         */
        (void)signal(signal_number, SIG_DFL);
        (void)raise(signal_number);
    }
    else
    {
        const uint32_t bit = 1U << (uint32_t)signal_number;
        const int fd = (int)cplat_atomic_load_i32(&s_signal_fd, CPLAT_MEMORY_ORDER_ACQUIRE);
        const uint64_t one = 1U;
        uint32_t pending = cplat_atomic_load_u32(&s_signal_pending, CPLAT_MEMORY_ORDER_SEQ_CST);
        ssize_t written;

        /* 失敗した場合は pending が最新の値になるため、その値にビットを加え直す。 */
        while (cplat_atomic_compare_exchange_u32(&s_signal_pending, &pending, pending | bit,
                                                 CPLAT_MEMORY_ORDER_SEQ_CST) == 0)
        {
        }

        /*
         * eventfd は非ブロックで、値の上限に達しても通知の状態は保たれる。シグナル ハンドラーには失敗を伝える先が
         * ないため、戻り値は明示的に破棄する。
         */
        written = write(fd, &one, sizeof(one));
        (void)written;
    }

    errno = saved_errno;
}

/*
 * 専用スレッドの本体。eventfd の通知を待ち、記録されたシグナルを番号の小さい順に処理する。
 * 通知の資源は、取り出したシグナルの処理を終えるまで通知の状態に保ち、処理を終えた後に通知のない状態へ戻す。
 * 戻した後にまだ処理していないシグナルがあれば、その通知を失わないよう、もう一度通知の状態にする。
 * 番号の小さい順に処理するのは、Linux が同時に保留した標準のシグナルを番号の小さい順に配送するのと合わせるためである。
 * see: https://man7.org/linux/man-pages/man7/signal.7.html
 */
static void *signal_worker_main(void *arg)
{
    const int fd = (int)(intptr_t)arg;

    for (;;)
    {
        struct pollfd pfd;
        uint32_t pending;
        uint64_t value = 0U;
        ssize_t transferred;
        int signal_number;

        pfd.fd = fd;
        pfd.events = POLLIN;
        pfd.revents = 0;

        /*
         * 専用スレッドはすべてのシグナルをブロックしており、有効な 1 つの記述子を待つため、失敗は一時的なもの
         * (ENOMEM など) に限られる。失敗した場合も、通知のビットを確かめてから待ち直す。
         * see: https://man7.org/linux/man-pages/man2/poll.2.html
         */
        if (ppoll(&pfd, 1U, NULL, NULL) < 0)
        {
            continue;
        }

        pending = cplat_atomic_exchange_u32(&s_signal_pending, 0U, CPLAT_MEMORY_ORDER_SEQ_CST);

        for (signal_number = 1; signal_number < SHUTDOWN_SIGNAL_NUMBER_LIMIT; signal_number++)
        {
            if ((pending & (1U << (uint32_t)signal_number)) != 0U)
            {
                signal_worker_dispatch(signal_number);
            }
        }

        /* 非ブロックの eventfd の読み取りは、値を 0 へ戻す。値が 0 の場合の EAGAIN は戻す必要がないことを表す。 */
        transferred = read(fd, &value, sizeof(value));
        (void)transferred;

        if (cplat_atomic_load_u32(&s_signal_pending, CPLAT_MEMORY_ORDER_SEQ_CST) != 0U)
        {
            const uint64_t one = 1U;

            /* 書き込みは非ブロックで、値の上限に達しても通知の状態は保たれるため、戻り値は明示的に破棄する。 */
            transferred = write(fd, &one, sizeof(one));
            (void)transferred;
        }
    }

    return NULL;
}

/*
 * 受けた 1 つのシグナルを、専用スレッドの通常の文脈で処理する。
 * 終了要求コールバックを登録していればそれを呼び出して戻る。登録していなければ、中継の対象の同期の実行が
 * 待機中の場合は終了を保留し、それ以外は終了コールバックを実行して同じシグナルを再送出する。
 */
static void signal_worker_dispatch(const int signal_number)
{
    cplat_shutdown_event event;
    int handled = 0;
    int request_result;

    event.reason = CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT;
    event.code_kind = CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER;
    event.code = signal_number;

    request_result = invoke_shutdown_request_callbacks_once(&event, &handled);
    if (request_result == 0 && handled != 0)
    {
        return;
    }

    if (request_result == 1)
    {
        return;
    }

    /* 中継の対象の同期の実行が待機中であれば、終了を保留し、最後の実行が子の終了を見届けた後に処理させる。 */
    if (relay_defer_signal(signal_number) != 0)
    {
        return;
    }

    run_signal_shutdown(signal_number);
}
#elif defined(PLATFORM_WINDOWS)
/*
 * コンソール制御イベント (Ctrl+C、終了通知など) を処理する。
 * 要求コールバックによって処理された場合はイベント消費を示す TRUE を返し、
 * それ以外はシャットダウン コールバックを実行した後に FALSE を返して OS の既定処理に委ねる。
 * see: https://learn.microsoft.com/en-us/windows/console/handlerroutine
 */
static BOOL WINAPI shutdown_console_ctrl_handler(DWORD ctrl_type)
{
    cplat_shutdown_event event;
    int handled = 0;
    int request_result;

    if (ctrl_type == CTRL_C_EVENT || ctrl_type == CTRL_BREAK_EVENT)
    {
        event.reason = CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT;
    }
    else
    {
        event.reason = CPLAT_SHUTDOWN_REASON_PROCESS_TERMINATING;
    }

    event.code_kind = CPLAT_SHUTDOWN_CODE_KIND_CONSOLE_CTRL_TYPE;
    event.code = (int)ctrl_type;

    /* 待機中の同期の実行を、既存の処理より前に起こす。 */
    relay_notify();

    request_result = invoke_shutdown_request_callbacks_once(&event, &handled);
    if (request_result == 0 && handled)
    {
        return TRUE;
    }

    if (request_result == 1)
    {
        return TRUE;
    }

    /*
     * 中継の対象の同期の実行が待機中であれば、子の終了を見届けるまでここで待つ。ハンドラーは OS が作るスレッドで
     * 実行され、CTRL_C_EVENT と CTRL_BREAK_EVENT には戻るまでの時間の上限がない。
     * see: https://learn.microsoft.com/en-us/windows/console/handlerroutine
     */
    relay_hold_for_waiters(ctrl_type);

    /* 局所変数を渡すため -1 は返らず、1 は別の経路が先に実行したことを表すだけのため、戻り値は明示的に破棄する。 */
    (void)invoke_shutdown_callbacks_once(&event);

    return FALSE;
}
#endif

/*
 * 終了フックを設置する。1 つの設置が失敗しても残りの設置を続け、1 つでも失敗した場合は
 * s_shutdown_hook_result を CPLAT_ERR_UNKNOWN にする。設置済みのフックは外せないため、そのまま残す。
 */
static void install_shutdown_hooks(void)
{
    if (atexit(shutdown_atexit_callback) != 0)
    {
        s_shutdown_hook_result = CPLAT_ERR_UNKNOWN;
    }

#if defined(PLATFORM_LINUX)
    if (signal(SIGINT, shutdown_signal_handler) == SIG_ERR)
    {
        s_shutdown_hook_result = CPLAT_ERR_UNKNOWN;
    }

    if (signal(SIGTERM, shutdown_signal_handler) == SIG_ERR)
    {
        s_shutdown_hook_result = CPLAT_ERR_UNKNOWN;
    }
#elif defined(PLATFORM_WINDOWS)
    if (!SetConsoleCtrlHandler(shutdown_console_ctrl_handler, TRUE))
    {
        s_shutdown_hook_result = CPLAT_ERR_UNKNOWN;
    }
#endif
}

/*
 * 終了処理の準備 (排他ロックの生成、専用スレッドの準備、終了フックの設置) を一度だけ行い、結果を返す。
 * 排他ロックと専用スレッドを先に用意し、用意できた場合だけ終了フックを設置する。排他ロックや専用スレッドがないまま
 * 終了フックが動く経路を作らないためである。いずれかが失敗した場合は CPLAT_ERR_UNKNOWN を返す。
 * once のため、以後の呼び出しも同じ結果を返す。
 */
static int prepare_shutdown(void)
{
    cplat_call_once(&s_shutdown_lock_once, init_shutdown_lock);

    if (s_shutdown_lock_result != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

#if defined(PLATFORM_LINUX)
    cplat_call_once(&s_signal_worker_once, init_signal_worker);

    if (s_signal_worker_result != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }
#endif

    cplat_call_once(&s_shutdown_hook_once, install_shutdown_hooks);

    if (s_shutdown_hook_result != CPLAT_OK)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    return CPLAT_OK;
}

#if defined(PLATFORM_LINUX)
/*
 * fork() の子のハンドラーを登録し、専用スレッドと eventfd を作り、結果を s_signal_worker_result に記録する。
 * prepare_shutdown() の once から一度だけ呼ぶ。fork() の子は once の状態を引き継ぐため、子では呼ばれない。
 * see: https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_atfork.html
 */
static void init_signal_worker(void)
{
    if (pthread_atfork(NULL, NULL, shutdown_atfork_child) != 0)
    {
        s_signal_worker_result = CPLAT_ERR_UNKNOWN;
        return;
    }

    s_signal_worker_result = start_signal_worker();
}

/*
 * このプロセスに専用スレッドがなければ (fork() の子で登録し直す場合と、中継の対象の実行を登録する場合)、専用スレッドと eventfd を作り直す。
 * 作れた場合とすでにある場合は CPLAT_OK、作れない場合は CPLAT_ERR_UNKNOWN を返す。
 */
static int ensure_signal_worker(void)
{
    int result = CPLAT_OK;

    if (cplat_atomic_load_i32(&s_signal_ready, CPLAT_MEMORY_ORDER_ACQUIRE) != 0)
    {
        return CPLAT_OK;
    }

    shutdown_lock();

    if (cplat_atomic_load_i32(&s_signal_ready, CPLAT_MEMORY_ORDER_ACQUIRE) == 0)
    {
        result = start_signal_worker();
    }

    shutdown_unlock();

    return result;
}

/*
 * 専用スレッドと、専用スレッドへの通知の eventfd を作る。作れた場合は CPLAT_OK、作れない場合は CPLAT_ERR_UNKNOWN を返す。
 * 専用スレッドは、すべてのシグナルをブロックして作る。プロセスへ送られたシグナルを、アプリケーションのスレッドと
 * 同じ条件で受けるようにし、専用スレッドを受け手に加えないためである。
 * once の中、または排他ロックを保持して呼ぶ。
 * see: https://man7.org/linux/man-pages/man3/pthread_sigmask.3.html
 */
static int start_signal_worker(void)
{
    sigset_t all_signals;
    sigset_t previous_signals;
    pthread_t thread;
    int fd;
    int ret;

    /*
     * シグナル ハンドラーから書き込むため、書き込みが待たないように非ブロックにする。
     * see: https://man7.org/linux/man-pages/man2/eventfd.2.html
     */
    fd = eventfd(0U, EFD_CLOEXEC | EFD_NONBLOCK);
    if (fd < 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    /* 作り直す場合に、親から引き継いだ未処理のシグナルの記録を捨てる。 */
    cplat_atomic_store_u32(&s_signal_pending, 0U, CPLAT_MEMORY_ORDER_SEQ_CST);

    /*
     * sigfillset の失敗の条件は、シグナル番号を受け取る関数の EINVAL だけであり、集合の領域を渡すだけの
     * この呼び出しには当たらないため、戻り値は明示的に破棄する。
     * see: https://man7.org/linux/man-pages/man3/sigsetops.3.html
     */
    (void)sigfillset(&all_signals);

    ret = pthread_sigmask(SIG_SETMASK, &all_signals, &previous_signals);
    if (ret != 0)
    {
        /* 失敗の経路の後始末であり、すでに CPLAT_ERR_UNKNOWN を返す経路のため、戻り値は明示的に破棄する。 */
        (void)close(fd);
        return CPLAT_ERR_UNKNOWN;
    }

    ret = pthread_create(&thread, NULL, signal_worker_main, (void *)(intptr_t)fd);

    /* 直前に取得した呼び出し元のマスクへ戻すだけであり、失敗の条件 (how の不正) に当たらないため、戻り値は明示的に破棄する。 */
    (void)pthread_sigmask(SIG_SETMASK, &previous_signals, NULL);

    if (ret != 0)
    {
        /* 失敗の経路の後始末であり、すでに CPLAT_ERR_UNKNOWN を返す経路のため、戻り値は明示的に破棄する。 */
        (void)close(fd);
        return CPLAT_ERR_UNKNOWN;
    }

    /* 作ったばかりの合流できるスレッドを指定し、失敗してもスレッドの資源が残るだけのため、戻り値は明示的に破棄する。 */
    (void)pthread_detach(thread);

    cplat_atomic_store_i32(&s_signal_fd, (int32_t)fd, CPLAT_MEMORY_ORDER_RELEASE);
    cplat_atomic_store_i32(&s_signal_ready, 1, CPLAT_MEMORY_ORDER_RELEASE);

    return CPLAT_OK;
}

/*
 * fork() の子で、fork() の直後に呼ばれる。子には専用スレッドが引き継がれないため、専用スレッドがない印を立て、
 * 子の eventfd (専用スレッドへの通知と、中継の通知の資源) を閉じる。親と共有する eventfd へ子が通知し、親が子の通知を
 * 読むことを防ぐためである。複数のスレッドを持つプロセスの fork() の子は exec までに async-signal-safe な操作だけを
 * 行えるため、不可分の変数の操作と close() だけを使い、メモリの確保やスレッドの生成を行わない。
 * see: https://pubs.opengroup.org/onlinepubs/9799919799/functions/fork.html
 * see: https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_atfork.html
 * see: https://man7.org/linux/man-pages/man7/signal-safety.7.html
 */
static void shutdown_atfork_child(void)
{
    int fd;

    /* 印を先に立て、eventfd を閉じる間に届いたシグナルを、ハンドラーが既定の動作で処理するようにする。 */
    cplat_atomic_store_i32(&s_signal_ready, 0, CPLAT_MEMORY_ORDER_SEQ_CST);

    /* 閉じる記述子は、子のハンドラーが引き継いだ有効な記述子であり、失敗を伝える先がないため、戻り値は明示的に破棄する。 */
    fd = (int)cplat_atomic_exchange_i32(&s_signal_fd, -1, CPLAT_MEMORY_ORDER_SEQ_CST);
    if (fd >= 0)
    {
        (void)close(fd);
    }

    fd = (int)cplat_atomic_exchange_i32(&s_relay_doorbell, -1, CPLAT_MEMORY_ORDER_SEQ_CST);
    if (fd >= 0)
    {
        (void)close(fd);
    }
}
#endif

/*
 * 中継の状態 (一覧の排他ロックと通知の資源) を一度だけ作り、結果を s_relay_init_result に記録する。
 * 作った資源は、プロセスが終了するまで残す。
 */
static void init_relay(void)
{
    int result;

    result = cplat_local_lock_create(&s_relay_lock);
    if (result != CPLAT_OK)
    {
        s_relay_init_result = result;
        return;
    }

#if defined(PLATFORM_LINUX)
    result = relay_open_doorbell();
    if (result != CPLAT_OK)
    {
        s_relay_init_result = result;
        return;
    }
#elif defined(PLATFORM_WINDOWS)
    s_relay_doorbell = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (s_relay_doorbell == NULL)
    {
        s_relay_init_result = CPLAT_ERR_UNKNOWN;
        return;
    }

    s_relay_done = CreateEventW(NULL, TRUE, FALSE, NULL);
    if (s_relay_done == NULL)
    {
        s_relay_init_result = CPLAT_ERR_UNKNOWN;
        return;
    }
#endif

    s_relay_init_result = CPLAT_OK;
}

#if defined(PLATFORM_LINUX)
/*
 * 通知の資源 (eventfd) がなければ作る。中継の状態を作るときと、fork() の子のハンドラーが閉じた後に
 * 中継の対象を登録するときに呼ぶ。作れた場合とすでにある場合は CPLAT_OK、作れない場合は CPLAT_ERR_UNKNOWN を返す。
 * once の中、または s_relay_lock を保持して呼ぶ。
 */
static int relay_open_doorbell(void)
{
    int fd;

    if (cplat_atomic_load_i32(&s_relay_doorbell, CPLAT_MEMORY_ORDER_ACQUIRE) >= 0)
    {
        return CPLAT_OK;
    }

    /*
     * シグナル ハンドラーから書き込むため、書き込みが待たないように非ブロックにする。
     * see: https://man7.org/linux/man-pages/man2/eventfd.2.html
     */
    fd = eventfd(0U, EFD_CLOEXEC | EFD_NONBLOCK);
    if (fd < 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    cplat_atomic_store_i32(&s_relay_doorbell, (int32_t)fd, CPLAT_MEMORY_ORDER_RELEASE);

    return CPLAT_OK;
}
#endif

/* 一覧から要素を取り除く。s_relay_lock を保持して呼ぶ。 */
static void relay_remove_locked(const cplat_internal_shutdown_relay_waiter *waiter)
{
    cplat_internal_shutdown_relay_waiter **link = &s_relay_waiters;

    while (*link != NULL)
    {
        if (*link == waiter)
        {
            *link = waiter->next;
            return;
        }

        link = &(*link)->next;
    }
}

/*
 * 一覧のすべての要素が最新の世代を確かめたか、通知を待つのをやめていれば、通知の資源を通知のない状態へ戻す。
 * 戻した後に世代が進んでいれば、その通知を失わないよう、もう一度通知の状態にする。s_relay_lock を保持して呼ぶ。
 */
static void relay_drain_doorbell_locked(void)
{
    const cplat_internal_shutdown_relay_waiter *entry;
    uint32_t generation;

    generation = cplat_atomic_load_u32(&s_relay_generation, CPLAT_MEMORY_ORDER_SEQ_CST);

    for (entry = s_relay_waiters; entry != NULL; entry = entry->next)
    {
        if (entry->watching != 0 && entry->start_generation != generation)
        {
            return;
        }
    }

#if defined(PLATFORM_LINUX)
    {
        const int fd = (int)cplat_atomic_load_i32(&s_relay_doorbell, CPLAT_MEMORY_ORDER_ACQUIRE);
        uint64_t value = 0U;
        ssize_t rc;

        /* 非ブロックの eventfd の読み取りは、値を 0 へ戻す。値が 0 の場合の EAGAIN は戻す必要がないことを表す。 */
        rc = read(fd, &value, sizeof(value));
        (void)rc;

        if (cplat_atomic_load_u32(&s_relay_generation, CPLAT_MEMORY_ORDER_SEQ_CST) != generation)
        {
            const uint64_t one = 1U;

            /* 書き込みは非ブロックで、値の上限に達しても通知の状態は保たれるため、戻り値は明示的に破棄する。 */
            rc = write(fd, &one, sizeof(one));
            (void)rc;
        }
    }
#elif defined(PLATFORM_WINDOWS)
    /* 作成済みのイベントの操作であり、失敗しても待機中の実行が通知を確かめ直すだけのため、戻り値は破棄する。 */
    (void)ResetEvent(s_relay_doorbell);

    if (cplat_atomic_load_u32(&s_relay_generation, CPLAT_MEMORY_ORDER_SEQ_CST) != generation)
    {
        (void)SetEvent(s_relay_doorbell);
    }
#endif
}

/*
 * 待機中の同期の実行を起こす。通知の世代を進め、通知の資源を通知の状態にする。
 * Linux ではシグナル ハンドラーから呼ぶため、不可分の変数の操作と write() だけを使い、errno を保つ。
 * see: https://man7.org/linux/man-pages/man7/signal-safety.7.html
 */
static void relay_notify(void)
{
#if defined(PLATFORM_LINUX)
    const int saved_errno = errno;
    const int fd = (int)cplat_atomic_load_i32(&s_relay_doorbell, CPLAT_MEMORY_ORDER_ACQUIRE);

    if (fd >= 0)
    {
        const uint64_t one = 1U;
        ssize_t rc;

        (void)cplat_atomic_fetch_add_u32(&s_relay_generation, 1U, CPLAT_MEMORY_ORDER_SEQ_CST); /* 以前の値は使わない */

        /* シグナル ハンドラーには失敗を伝える先がないため、戻り値は明示的に破棄する。 */
        rc = write(fd, &one, sizeof(one));
        (void)rc;
    }

    errno = saved_errno;
#elif defined(PLATFORM_WINDOWS)
    if (s_relay_doorbell != NULL)
    {
        (void)cplat_atomic_fetch_add_u32(&s_relay_generation, 1U, CPLAT_MEMORY_ORDER_SEQ_CST); /* 以前の値は使わない */

        /* ハンドラーには失敗を伝える先がないため、戻り値は明示的に破棄する。 */
        (void)SetEvent(s_relay_doorbell);
    }
#endif
}

#if defined(PLATFORM_LINUX)
/*
 * 親の終了が決まっていなければ、登録中の数を 1 増やして 1 を返す。決まっていれば、数を変えずに 0 を返す。
 * 判定と数の増加を 1 語の比較交換で行うため、専用スレッドの relay_mark_decided() と必ず順序が定まる。
 * s_relay_lock を保持して呼ぶ。
 */
static int relay_try_enter_locked(void)
{
    int32_t state = cplat_atomic_load_i32(&s_relay_active, CPLAT_MEMORY_ORDER_SEQ_CST);

    for (;;)
    {
        if ((state & SHUTDOWN_RELAY_DECIDED_BIT) != 0)
        {
            return 0;
        }

        /* 失敗した場合は state が最新の値になるため、判定からやり直す。 */
        if (cplat_atomic_compare_exchange_i32(&s_relay_active, &state, state + 1, CPLAT_MEMORY_ORDER_SEQ_CST) != 0)
        {
            return 1;
        }
    }
}

/*
 * 親の終了が決まったことを表すビットを立て、立てる前の値を返す。専用スレッドから呼ぶ。
 * 登録と 1 語の比較交換で順序を定めるため、ロックを取らず、ロックなしの不可分の比較交換だけを使う。
 */
static int32_t relay_mark_decided(void)
{
    int32_t state = cplat_atomic_load_i32(&s_relay_active, CPLAT_MEMORY_ORDER_SEQ_CST);

    /* 失敗した場合は state が最新の値になるため、その値で立て直す。 */
    while (cplat_atomic_compare_exchange_i32(&s_relay_active, &state, state | SHUTDOWN_RELAY_DECIDED_BIT,
                                             CPLAT_MEMORY_ORDER_SEQ_CST) == 0)
    {
    }

    return state;
}

/*
 * 終了要求コールバックを登録していない親の終了要求を記録し、中継の対象の同期の実行が待機中であれば 1 を返す。
 * 1 を返した場合、専用スレッドは終了の処理を行わずに戻り、最後の実行が run_signal_shutdown() を呼ぶ。
 * 待機中の数を読む前に記録するため、登録の解除と競合しても、どちらかが必ず終了の処理を行う。
 */
static int relay_defer_signal(const int signal_number)
{
    int32_t previous;

    /* 登録の解除が保留の判定のビットを見てシグナル番号を読むため、ビットより先に記録する。 */
    cplat_atomic_store_i32(&s_relay_pending_signal, (int32_t)signal_number, CPLAT_MEMORY_ORDER_SEQ_CST);
    previous = relay_mark_decided();

    /*
     * 最初の通知の後、判定のビットより先に登録した実行は、最初の通知の世代を登録の時点の世代とするため、
     * ビットを立てた後にもう一度世代を進めて起こす。ビットの後に登録を始めた実行は、登録せずに取り消す。
     */
    relay_notify();

    if ((previous & SHUTDOWN_RELAY_COUNT_MASK) > 0)
    {
        return 1;
    }

    return 0;
}

/*
 * 終了要求コールバックを登録していない親の終了要求を、既存の手順 (終了コールバックの実行、既定の扱いへの復帰、
 * 同じシグナルの再送出) で処理する。専用スレッドと、保留した終了要求を処理する最後の登録の解除から呼ぶ。
 * 呼び出したスレッドがシグナルをブロックしていても終了するよう (専用スレッドはすべてのシグナルをブロックしている)、
 * 再送出の前にそのシグナルのブロックを解く。
 */
static void run_signal_shutdown(const int signal_number)
{
    cplat_shutdown_event event;
    sigset_t unblock_set;

    event.reason = CPLAT_SHUTDOWN_REASON_SIGNAL_OR_CONSOLE_EVENT;
    event.code_kind = CPLAT_SHUTDOWN_CODE_KIND_SIGNAL_NUMBER;
    event.code = signal_number;

    /* 局所変数を渡すため -1 は返らず、1 は別の経路が先に実行したことを表すだけのため、戻り値は明示的に破棄する。 */
    (void)invoke_shutdown_callbacks_once(&event);

    /*
     * signal_number は終了処理のハンドラーを設置した有効なシグナルであり、終了の手順には失敗を伝える先がないため、
     * signal、sigemptyset、sigaddset、pthread_sigmask、raise の戻り値は明示的に破棄する。
     */
    (void)signal(signal_number, SIG_DFL);
    (void)sigemptyset(&unblock_set);
    (void)sigaddset(&unblock_set, signal_number);
    (void)pthread_sigmask(SIG_UNBLOCK, &unblock_set, NULL);
    (void)raise(signal_number);
}
#elif defined(PLATFORM_WINDOWS)
/* 終了要求コールバックを登録していない親が終了要求を受け、親の終了が決まっていれば 1、それ以外は 0 を返す。 */
static int relay_is_decided(void)
{
    return (cplat_atomic_load_i32(&s_relay_decided, CPLAT_MEMORY_ORDER_SEQ_CST) != 0) ? 1 : 0;
}

/*
 * 終了要求コールバックを登録していない親の終了を決め、中継の対象の同期の実行が子の終了を見届けるまで待つ。
 * 時間の上限があるイベントでは、上限に収まらない実行と、上限を取得できない場合のすべての実行を、
 * 待たずに直ちに強制終了する。
 * see: https://learn.microsoft.com/en-us/windows/console/handlerroutine
 */
static void relay_hold_for_waiters(const DWORD ctrl_type)
{
    cplat_internal_shutdown_relay_waiter *entry;
    uint64_t limit_ms = 0U;
    int limited = 0;
    int limit_known = 0;
    int need_wait;

    /*
     * 親の終了が決まったことは、登録と同じ s_relay_lock の中で記録する。ハンドラーは OS が作るスレッドで実行される
     * ため、ロックを取れる。中継の状態を作れなかった場合は、登録も成功しないため、ロックなしで記録する。
     */
    cplat_call_once(&s_relay_once, init_relay);

    if (s_relay_init_result != CPLAT_OK)
    {
        cplat_atomic_store_i32(&s_relay_decided, 1, CPLAT_MEMORY_ORDER_SEQ_CST);
        return;
    }

    if (ctrl_type == CTRL_CLOSE_EVENT || ctrl_type == CTRL_LOGOFF_EVENT || ctrl_type == CTRL_SHUTDOWN_EVENT)
    {
        limited = 1;
        limit_known = relay_query_limit(ctrl_type, &limit_ms);
    }

    cplat_internal_local_lock_lock_or_abort(s_relay_lock);
    cplat_atomic_store_i32(&s_relay_decided, 1, CPLAT_MEMORY_ORDER_SEQ_CST);

    /*
     * 最初の通知の後、決定の記録の前に登録した実行も起こすため、ロックの中でもう一度世代を進める。
     * 記録の後に登録を始めた実行は、ロックの中で決定を見て、登録せずに取り消す。
     */
    relay_notify();

    for (entry = s_relay_waiters; entry != NULL; entry = entry->next)
    {
        if (limited != 0 && entry->forced == 0 &&
            (limit_known == 0 || relay_fits_limit(entry->grace_ms, limit_ms) == 0))
        {
            entry->forced = 1;
            s_relay_waited_count--;

            /*
             * 終了の依頼と猶予なしで、ジョブを直ちに強制終了する。回収は待たない。失敗した場合も、待機中の実行が
             * 通知を受けて同じ強制終了を行うため、戻り値は明示的に破棄する。
             */
            if (entry->job != NULL)
            {
                (void)TerminateJobObject((HANDLE)entry->job, 1U);
            }
        }
    }

    need_wait = (s_relay_waited_count > 0) ? 1 : 0;
    cplat_local_lock_unlock(s_relay_lock);

    if (need_wait != 0)
    {
        /* 待つ相手が SetEvent で知らせるまで待つ。ハンドラーには失敗を伝える先がないため、戻り値は破棄する。 */
        (void)WaitForSingleObject(s_relay_done, INFINITE);
    }
}

/*
 * イベントに対応するシステムのパラメーター (ハンドラーから戻るまでの OS の上限 [ms]) を取得する。
 * CTRL_SHUTDOWN_EVENT は、SCM へ接続したプロセスではサービスの上限を取得する。取得できた場合は 1、失敗は 0 を返す。
 * see: https://learn.microsoft.com/en-us/windows/console/handlerroutine
 * see: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-systemparametersinfow
 */
static int relay_query_limit(const DWORD ctrl_type, uint64_t *limit_ms_out)
{
    UINT action;
    int value = 0;

    if (ctrl_type == CTRL_CLOSE_EVENT)
    {
        action = SPI_GETHUNGAPPTIMEOUT;
    }
    else if (ctrl_type == CTRL_SHUTDOWN_EVENT &&
             cplat_atomic_load_i32(&s_relay_service_connected, CPLAT_MEMORY_ORDER_ACQUIRE) != 0)
    {
        action = SPI_GETWAITTOKILLSERVICETIMEOUT;
    }
    else
    {
        action = SPI_GETWAITTOKILLTIMEOUT;
    }

    if (!SystemParametersInfoW(action, 0U, &value, 0U))
    {
        return 0;
    }

    if (value < 0)
    {
        return 0;
    }

    *limit_ms_out = (uint64_t)value;

    return 1;
}

/* 「猶予時間 + 回収の上限 <= 取得した上限 - 余裕」を満たせば 1、満たさなければ 0 を返す。 */
static int relay_fits_limit(const uint64_t grace_ms, const uint64_t limit_ms)
{
    const uint64_t reap_ms = (uint64_t)CPLAT_PROCESS_TERMINATE_WAIT_MS;

    if (limit_ms < (uint64_t)SHUTDOWN_RELAY_LIMIT_MARGIN_MS + reap_ms)
    {
        return 0;
    }

    if (grace_ms > limit_ms - (uint64_t)SHUTDOWN_RELAY_LIMIT_MARGIN_MS - reap_ms)
    {
        return 0;
    }

    return 1;
}
#endif

/*
 * 内部の後始末を登録の逆順で実行する。正常な終了 (atexit) のときだけ呼ぶ。
 * Windows でプロセスが終了するときは、ローダー ロックの中で、ほかのスレッドが終了した後に動くため、
 * 排他ロックの取得、スレッドの待ち合わせ、DLL のロードとアンロードを伴う処理を行わない。
 */
static void invoke_internal_cleanup(void)
{
    int i;

    /*
     * ロックを取らずに、登録の逆順で実行する。atexit の経路ではほかのスレッドの実行順が定まらないため、
     * 登録の数が変わる可能性があるが、登録は増えることしかなく、すでに登録済みの要素は変わらない。
     * 配列の末尾から先頭へ向かうため、実行中に増えた要素は実行しないが、それは登録のタイミングの問題であり、
     * 登録したモジュールの責任である。
     */
    for (i = s_internal_cleanup_count - 1; i >= 0; i--)
    {
        if (s_internal_cleanup[i] != NULL)
        {
            s_internal_cleanup[i]();
        }
    }
}
