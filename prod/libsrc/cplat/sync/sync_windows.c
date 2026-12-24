/**
 *******************************************************************************
 *  @file           sync_windows.c
 *  @brief          Windows 向けのスレッドと同期プリミティブを実装します。
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_WINDOWS)

    #include <process.h>
    #include <stdlib.h>
    #include <string.h>

    #include <cplat/account/security_windows.h>
    #include <cplat/base/result_internal.h>
    #include <cplat/base/windows_sdk.h>
    #include <cplat/clock/deadline.h>
    #include <cplat/runtime/abort.h>
    #include <cplat/sync/sync.h>
    #include <cplat/sync/sync_descriptor.h>
    #include <cplat/sync/sync_internal.h>
    #include <cplat/sync/wait_timer_windows.h>
    #include <cplat/win32/win32.h>

    /*
     * ロックするバイト範囲の長さ (下位 32 bit と上位 32 bit)。全参加者が、先頭から 1 [byte] の同じ範囲を指定する。
     * ロック ファイルは空のままで、終端を超える範囲のロックは許される。
     * 長さ 0 の扱いは資料に記載がないため、1 [byte] とする。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex
     */
    #define INTERPROCESS_SYNC_RANGE_LOW  1U
    #define INTERPROCESS_SYNC_RANGE_HIGH 0U

    /** 再試行の待機間隔 [ns] です (1 [ms])。残り時間のほうが短ければ、残り時間だけ待機します。 */
    #define RETRY_INTERVAL_NS INT64_C(1000000)

    /** 無期限の休止で、1 回に待機する時間 [ms] です (1 日)。 */
    #define INFINITE_SLEEP_SLICE_MS 86400000U

struct cplat_local_lock
{
    SRWLOCK native;
};

struct cplat_condvar
{
    CONDITION_VARIABLE native;
};

struct cplat_local_rwlock
{
    CRITICAL_SECTION mutex;        /* 読み書きの保持状態と待機者数を保護する */
    CONDITION_VARIABLE readers_cv; /* 読み取り待機用の条件変数 */
    CONDITION_VARIABLE writers_cv; /* 書き込み待機用の条件変数 */
    unsigned int active_readers;   /* 共有ロックを保持しているリーダー数 */
    unsigned int waiting_writers;  /* 排他ロックを待機しているライター数 */
    int writer_active;             /* 排他ロックの保持中は 1 */
};

struct cplat_thread
{
    HANDLE native;
};

struct cplat_interprocess_lock
{
    HANDLE handle;
    char *identity;
    int locked;
    unsigned int flags; /* 開いたときの指定。エクスポートで受け渡す */
};

struct cplat_interprocess_rwlock
{
    HANDLE handle;
    char *identity;
    int locked;
    unsigned int flags; /* 開いたときの指定。エクスポートで受け渡す */
};

struct cplat_thread_start_ctx
{
    cplat_thread_fn func;
    void *arg;
};

static unsigned __stdcall thread_start_proc(void *opaque);
static char *dup_string(const char *s);
static int owner_only_result(int result);
static int open_lock_file(const char *identity, unsigned int flags, HANDLE *handle_out, char **identity_out);
static int app_lock_open_identity(const char *identity, unsigned int flags, cplat_interprocess_rwlock **lock);
static int interprocess_lock_open_identity(const char *identity, unsigned int flags, cplat_interprocess_lock **lock);
static int app_lock_take(cplat_interprocess_rwlock *lock, DWORD flags, const cplat_deadline *deadline);
static int interprocess_lock_take(cplat_interprocess_lock *lock, const cplat_deadline *deadline);
static int local_rwlock_take_shared(cplat_local_rwlock *rwlock, const cplat_deadline *deadline);
static int local_rwlock_take_exclusive(cplat_local_rwlock *rwlock, const cplat_deadline *deadline);
static int wait_before_retry(const cplat_deadline *deadline, cplat_internal_wait_timer *timer);
static int wait_deadline_timeout(const cplat_deadline *deadline, DWORD *timeout_ms_out, int *expired_out);

/* Doxygen コメントは、宣言に記載 */

int cplat_local_lock_create(cplat_local_lock **mtx)
{
    cplat_local_lock *new_mtx;

    if (mtx == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    new_mtx = (cplat_local_lock *)cplat_calloc(1, sizeof(*new_mtx));
    if (new_mtx == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    InitializeSRWLock(&new_mtx->native);
    *mtx = new_mtx;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_local_lock_lock(cplat_local_lock *mtx, const cplat_timespan timeout)
{
    cplat_internal_wait_timer timer;
    cplat_deadline deadline;
    int result;

    if (mtx == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    if (deadline.infinite != 0)
    {
        AcquireSRWLockExclusive(&mtx->native);
        return CPLAT_OK;
    }

    /*
     * SRWLOCK には期限付き待機がないため、TryAcquireSRWLockExclusive() で試行し、
     * 取得できなければ、1 [ms] と残り時間の短いほうだけ待機して期限まで繰り返す。
     * 待機している間に解放されたロックを取得できるよう、期限の確認より先に取得を試みる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-tryacquiresrwlockexclusive
     */
    cplat_internal_wait_timer_init(&timer);

    while (1)
    {
        if (TryAcquireSRWLockExclusive(&mtx->native))
        {
            result = CPLAT_OK;
            break;
        }

        if (deadline.no_wait != 0)
        {
            result = CPLAT_ERR_BUSY;
            break;
        }

        result = wait_before_retry(&deadline, &timer);
        if (result != CPLAT_OK)
        {
            break;
        }
    }

    cplat_internal_wait_timer_dispose(&timer);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_lock_unlock(cplat_local_lock *mtx)
{
    if (mtx == NULL)
    {
        return;
    }

    ReleaseSRWLockExclusive(&mtx->native);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_lock_dispose(cplat_local_lock *mtx)
{
    cplat_free(mtx);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_condvar_create(cplat_condvar **cv)
{
    cplat_condvar *new_cv;

    if (cv == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    new_cv = (cplat_condvar *)cplat_calloc(1, sizeof(*new_cv));
    if (new_cv == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    InitializeConditionVariable(&new_cv->native);
    *cv = new_cv;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_condvar_wait(cplat_condvar *cv, cplat_local_lock *mtx, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    DWORD wait_ms;
    int expired;
    int result;

    if (cv == NULL || mtx == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    if (deadline.no_wait != 0)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    while (1)
    {
        result = wait_deadline_timeout(&deadline, &wait_ms, &expired);
        if (result != CPLAT_OK)
        {
            return result;
        }

        if (expired != 0)
        {
            return CPLAT_ERR_TIMEOUT;
        }

        if (SleepConditionVariableSRW(&cv->native, &mtx->native, wait_ms, 0))
        {
            return CPLAT_OK;
        }

        if (GetLastError() != ERROR_TIMEOUT)
        {
            return CPLAT_ERR_UNKNOWN;
        }

        result = wait_deadline_timeout(&deadline, &wait_ms, &expired);
        if (result != CPLAT_OK)
        {
            return result;
        }

        if (expired != 0)
        {
            return CPLAT_ERR_TIMEOUT;
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_condvar_signal(cplat_condvar *cv)
{
    if (cv == NULL)
    {
        return;
    }

    WakeConditionVariable(&cv->native);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_condvar_broadcast(cplat_condvar *cv)
{
    if (cv == NULL)
    {
        return;
    }

    WakeAllConditionVariable(&cv->native);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_condvar_dispose(cplat_condvar *cv)
{
    cplat_free(cv);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_local_rwlock_create(cplat_local_rwlock **rwlock)
{
    cplat_local_rwlock *new_lock;

    if (rwlock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    new_lock = (cplat_local_rwlock *)cplat_calloc(1, sizeof(*new_lock));
    if (new_lock == NULL)
    {
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    InitializeCriticalSection(&new_lock->mutex);
    InitializeConditionVariable(&new_lock->readers_cv);
    InitializeConditionVariable(&new_lock->writers_cv);
    *rwlock = new_lock;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_local_rwlock_lock_shared(cplat_local_rwlock *rwlock, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result;

    if (rwlock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return local_rwlock_take_shared(rwlock, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_local_rwlock_lock_exclusive(cplat_local_rwlock *rwlock, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result;

    if (rwlock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return local_rwlock_take_exclusive(rwlock, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_rwlock_unlock_shared(cplat_local_rwlock *rwlock)
{
    if (rwlock == NULL)
    {
        return;
    }

    EnterCriticalSection(&rwlock->mutex);

    if (rwlock->active_readers == 0)
    {
        LeaveCriticalSection(&rwlock->mutex);
        CPLAT_ABORT("保持していない共有ロックを解放できません");
    }

    rwlock->active_readers--;

    /* 最後の読み取りが解除され、待機中の書き込みが存在する場合は書き込みスレッドを起床させる。 */
    if (rwlock->active_readers == 0 && rwlock->waiting_writers > 0)
    {
        WakeConditionVariable(&rwlock->writers_cv);
    }

    LeaveCriticalSection(&rwlock->mutex);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_rwlock_unlock_exclusive(cplat_local_rwlock *rwlock)
{
    if (rwlock == NULL)
    {
        return;
    }

    EnterCriticalSection(&rwlock->mutex);

    if (!rwlock->writer_active)
    {
        LeaveCriticalSection(&rwlock->mutex);
        CPLAT_ABORT("保持していない排他ロックを解放できません");
    }

    rwlock->writer_active = 0;

    /* 待機中の書き込みが存在すれば 1 スレッドを起こし、存在しなければ待機中の全読み取りを起こす。 */
    if (rwlock->waiting_writers > 0)
    {
        WakeConditionVariable(&rwlock->writers_cv);
    }
    else
    {
        WakeAllConditionVariable(&rwlock->readers_cv);
    }

    LeaveCriticalSection(&rwlock->mutex);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_rwlock_dispose(cplat_local_rwlock *rwlock)
{
    if (rwlock != NULL)
    {
        DeleteCriticalSection(&rwlock->mutex);
        cplat_free(rwlock);
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_thread_create(cplat_thread **thread, cplat_thread_fn func, void *arg)
{
    struct cplat_thread_start_ctx *ctx;
    cplat_thread *new_thread;
    uintptr_t handle;

    if (thread == NULL || func == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    new_thread = (cplat_thread *)cplat_calloc(1, sizeof(*new_thread));
    ctx = (struct cplat_thread_start_ctx *)cplat_malloc(sizeof(*ctx));
    if (new_thread == NULL || ctx == NULL)
    {
        cplat_free(new_thread);
        cplat_free(ctx);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    ctx->func = func;
    ctx->arg = arg;
    handle = _beginthreadex(NULL, 0U, thread_start_proc, ctx, 0U, NULL);
    if (handle == 0U)
    {
        cplat_free(ctx);
        cplat_free(new_thread);
        return CPLAT_ERR_UNKNOWN;
    }

    new_thread->native = (HANDLE)handle;
    *thread = new_thread;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_thread_join(cplat_thread *thread, const cplat_timespan timeout)
{
    cplat_internal_wait_timer timer;
    cplat_deadline deadline;
    int result;

    if (thread == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    cplat_internal_wait_timer_init(&timer);

    while (1)
    {
        cplat_timespan remaining;
        DWORD status;

        result = cplat_deadline_remaining(&deadline, &remaining);
        if (result != CPLAT_OK)
        {
            break;
        }

        /* 残り時間が 0 の場合も、待たない問い合わせを 1 回行い、終了済みなら成功させる。 */
        status = cplat_internal_wait_timer_wait(&timer, &thread->native, 1U, &remaining, INFINITE);
        if (status == WAIT_OBJECT_0)
        {
            /* 終了後の解放であり、戻り値に応じて呼び出し側が取る行動はない。 */
            (void)CloseHandle(thread->native);
            cplat_free(thread);
            result = CPLAT_OK;
            break;
        }

        if (status != WAIT_TIMEOUT)
        {
            result = cplat_internal_result_from_windows_error(GetLastError());
            break;
        }

        if (cplat_timespan_is_zero(remaining))
        {
            result = CPLAT_ERR_TIMEOUT;
            break;
        }
    }

    cplat_internal_wait_timer_dispose(&timer);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_thread_detach(cplat_thread *thread)
{
    if (thread != NULL)
    {
        /* ハンドルを閉じることが切り離しであり、失敗を受けて取れる行動がないため、戻り値は明示的に破棄する。 */
        (void)CloseHandle(thread->native);
        cplat_free(thread);
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_lock_open(const char *identity, const unsigned int flags, cplat_interprocess_lock **lock)
{
    return interprocess_lock_open_identity(identity, flags, lock);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_lock_export_descriptor(const cplat_interprocess_lock *lock, void *descriptor,
                                              size_t *descriptor_size)
{
    if (lock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return cplat_internal_interprocess_sync_descriptor_export(
        lock->identity, lock->flags, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        descriptor, descriptor_size);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_lock_import_descriptor(const void *descriptor, size_t descriptor_size,
                                              cplat_interprocess_lock **lock)
{
    char *identity;
    unsigned int flags;
    int result;

    if (lock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_LOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    if (result != CPLAT_OK)
    {
        return result;
    }

    result = interprocess_lock_open_identity(identity, flags, lock);
    cplat_free(identity);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_lock_lock(cplat_interprocess_lock *lock, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return interprocess_lock_take(lock, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_lock_unlock(cplat_interprocess_lock *lock)
{
    OVERLAPPED ov = {0};

    if (lock == NULL || !lock->locked)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (!UnlockFileEx(lock->handle, 0, INTERPROCESS_SYNC_RANGE_LOW, INTERPROCESS_SYNC_RANGE_HIGH, &ov))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    lock->locked = 0;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_interprocess_lock_dispose(cplat_interprocess_lock *lock)
{
    if (lock != NULL)
    {
        if (lock->locked)
        {
            /* 直後にハンドルを閉じるとロックも解放され、解除の失敗で結果が変わらないため、戻り値は明示的に破棄する。 */
            (void)cplat_interprocess_lock_unlock(lock);
        }

        /* 破棄の後に失敗を受けても、呼び出し元が取れる行動がないため、戻り値は明示的に破棄する。 */
        (void)CloseHandle(lock->handle);
        cplat_free(lock->identity);
        cplat_free(lock);
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_open(const char *identity, const unsigned int flags, cplat_interprocess_rwlock **lock)
{
    return app_lock_open_identity(identity, flags, lock);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_export_descriptor(const cplat_interprocess_rwlock *lock, void *descriptor,
                                                size_t *descriptor_size)
{
    if (lock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    return cplat_internal_interprocess_sync_descriptor_export(
        lock->identity, lock->flags, CPLAT_INTERPROCESS_SYNC_KIND_RWLOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        descriptor, descriptor_size);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_import_descriptor(const void *descriptor, size_t descriptor_size,
                                                cplat_interprocess_rwlock **lock)
{
    char *identity;
    unsigned int flags;
    int result;

    if (lock == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    result = cplat_internal_interprocess_sync_descriptor_import(
        descriptor, descriptor_size, CPLAT_INTERPROCESS_SYNC_KIND_RWLOCK, CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE,
        &identity, &flags);
    if (result != CPLAT_OK)
    {
        return result;
    }

    result = app_lock_open_identity(identity, flags, lock);
    cplat_free(identity);

    return result;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_lock_shared(cplat_interprocess_rwlock *lock, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return app_lock_take(lock, 0U, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_lock_exclusive(cplat_interprocess_rwlock *lock, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return app_lock_take(lock, LOCKFILE_EXCLUSIVE_LOCK, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_unlock(cplat_interprocess_rwlock *lock)
{
    OVERLAPPED ov = {0};

    if (lock == NULL || !lock->locked)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (!UnlockFileEx(lock->handle, 0, INTERPROCESS_SYNC_RANGE_LOW, INTERPROCESS_SYNC_RANGE_HIGH, &ov))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    lock->locked = 0;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_interprocess_rwlock_dispose(cplat_interprocess_rwlock *lock)
{
    if (lock != NULL)
    {
        if (lock->locked)
        {
            /* 直後にハンドルを閉じるとロックも解放され、解除の失敗で結果が変わらないため、戻り値は明示的に破棄する。 */
            (void)cplat_interprocess_rwlock_unlock(lock);
        }

        /* 破棄の後に失敗を受けても、呼び出し元が取れる行動がないため、戻り値は明示的に破棄する。 */
        (void)CloseHandle(lock->handle);
        cplat_free(lock->identity);
        cplat_free(lock);
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_call_once(cplat_once_flag *flag, void (*func)(void))
{
    int32_t expected = CPLAT_ONCE_STATE_UNINITIALIZED;

    if (flag == NULL || func == NULL)
    {
        return;
    }

    /* 未実行状態 (0) から実行中 (1) への遷移に成功したスレッドのみが初期化関数を実行する。 */
    if (cplat_atomic_compare_exchange_i32(&flag->state, &expected, CPLAT_ONCE_STATE_RUNNING,
                                          CPLAT_MEMORY_ORDER_ACQ_REL))
    {
        func();
        cplat_atomic_store_i32(&flag->state, CPLAT_ONCE_STATE_DONE, CPLAT_MEMORY_ORDER_RELEASE);
        return;
    }

    /* 他スレッドが初期化を完了 (2) するまでスレッド スイッチで待機する。 */
    while (cplat_atomic_load_i32(&flag->state, CPLAT_MEMORY_ORDER_ACQUIRE) != CPLAT_ONCE_STATE_DONE)
    {
        SwitchToThread();
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_thread_yield(void)
{
    SwitchToThread();
}

/* Doxygen コメントは、宣言に記載 */

int cplat_sleep(const cplat_timespan duration)
{
    cplat_internal_wait_timer timer;
    cplat_deadline deadline;
    int result = cplat_deadline_from_timespan(&duration, &deadline);

    if (result != CPLAT_OK)
    {
        return result;
    }

    if (deadline.no_wait != 0)
    {
        return CPLAT_OK;
    }

    while (deadline.infinite != 0)
    {
        Sleep(INFINITE_SLEEP_SLICE_MS);
    }

    cplat_internal_wait_timer_init(&timer);

    /* タイマーが期限より前に起きた場合は、残り時間で待ち直す。 */
    while (1)
    {
        cplat_timespan remaining;

        result = cplat_deadline_remaining(&deadline, &remaining);
        if (result != CPLAT_OK || cplat_timespan_is_zero(remaining))
        {
            break;
        }

        if (cplat_internal_wait_timer_wait(&timer, NULL, 0U, &remaining, INFINITE) == WAIT_FAILED)
        {
            result = cplat_internal_result_from_windows_error(GetLastError());
            break;
        }
    }

    cplat_internal_wait_timer_dispose(&timer);

    return result;
}

/*
 * _beginthreadex() のスレッド起動用関数。起動コンテキストを解放した後に利用者の関数を実行する。
 * 戻り値はスレッドの終了コード (常に 0) である。
 */
static unsigned __stdcall thread_start_proc(void *opaque)
{
    struct cplat_thread_start_ctx *ctx = (struct cplat_thread_start_ctx *)opaque;
    cplat_thread_fn func = ctx->func;
    void *arg = ctx->arg;

    cplat_free(ctx);
    func(arg);

    return 0U;
}

static char *dup_string(const char *s)
{
    size_t len;
    char *copy;

    len = strlen(s);
    copy = (char *)cplat_malloc(len + 1U);
    if (copy != NULL)
    {
        memcpy(copy, s, len + 1U);
    }

    return copy;
}

/*
 * 所有者限定で開く処理の失敗を、プロセス間ロックを開く関数が返す結果コードにそろえる。
 */
static int owner_only_result(const int result)
{
    switch (result)
    {
    case CPLAT_ERR_PERMISSION_DENIED:
    case CPLAT_ERR_UNSUPPORTED:
    case CPLAT_ERR_OUT_OF_MEMORY:
        return result;
    default:
        return CPLAT_ERR_UNKNOWN;
    }
}

/*
 * ロック ファイルを開き、識別文字列を複製する。ファイルがない場合は作成する。
 * 所有者限定の指定では、作成したファイルと既存のファイルの両方を、開いたハンドルで確かめる。
 * パスで確かめると、確かめた後にファイルを差し替えられるおそれがある。
 * 確認に失敗したファイルは、ほかのプロセスが使っている可能性があるため、権限を直さず、削除もしない。
 */
static int open_lock_file(const char *identity, const unsigned int flags, HANDLE *handle_out, char **identity_out)
{
    const int owner_only = (flags & CPLAT_INTERPROCESS_LOCK_OWNER_ONLY) != 0U;
    cplat_internal_security security;
    HANDLE handle;
    char *identity_copy;
    int ret;

    if (owner_only)
    {
        ret = cplat_internal_security_init_owner_only_file(&security, 1, NULL);
        if (ret != CPLAT_OK)
        {
            return owner_only_result(ret);
        }
    }

    /* 既存のファイルを開いた場合、属性の記述子は使われない。 */
    handle = CreateFileU(identity, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         owner_only ? &security.attributes : NULL, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (handle == INVALID_HANDLE_VALUE)
    {
        return owner_only ? owner_only_result(cplat_internal_result_from_windows_error(GetLastError()))
                          : CPLAT_ERR_UNKNOWN;
    }

    if (owner_only)
    {
        ret = cplat_internal_security_verify_owner_only(handle, 1, NULL);
        if (ret != CPLAT_OK)
        {
            (void)CloseHandle(handle); /* 確認の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
            return owner_only_result(ret);
        }
    }

    identity_copy = dup_string(identity);
    if (identity_copy == NULL)
    {
        (void)CloseHandle(handle); /* 複製の確保の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    *handle_out = handle;
    *identity_out = identity_copy;

    return CPLAT_OK;
}

/*
 * 指定された識別文字列でプロセス間リーダー ライター ロック用のファイルを開き、管理構造体を生成する。
 * 成功時は CPLAT_OK、引数不正時は CPLAT_ERR_INVALID_ARGUMENT、
 * ファイルを開けない場合は CPLAT_ERR_UNKNOWN、メモリを確保できない場合は CPLAT_ERR_OUT_OF_MEMORY を返す。
 * 所有者限定の指定では、CPLAT_ERR_PERMISSION_DENIED と CPLAT_ERR_UNSUPPORTED も返す。
 */
static int app_lock_open_identity(const char *identity, const unsigned int flags, cplat_interprocess_rwlock **lock)
{
    cplat_interprocess_rwlock *new_lock;
    HANDLE handle;
    char *identity_copy;
    int ret;

    if (identity == NULL || identity[0] == '\0' || lock == NULL ||
        (flags & ~CPLAT_INTERNAL_INTERPROCESS_LOCK_DEFINED_FLAGS) != 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = open_lock_file(identity, flags, &handle, &identity_copy);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    new_lock = (cplat_interprocess_rwlock *)cplat_calloc(1, sizeof(*new_lock));
    if (new_lock == NULL)
    {
        cplat_free(identity_copy);
        (void)CloseHandle(handle); /* ロックの確保の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    new_lock->handle = handle;
    new_lock->identity = identity_copy;
    new_lock->flags = flags;
    *lock = new_lock;

    return CPLAT_OK;
}

/*
 * 指定された識別文字列でプロセス間ロック用のファイルを開き、管理構造体を生成する。
 * 成功時は CPLAT_OK、引数不正時は CPLAT_ERR_INVALID_ARGUMENT、
 * ファイルを開けない場合は CPLAT_ERR_UNKNOWN、メモリを確保できない場合は CPLAT_ERR_OUT_OF_MEMORY を返す。
 * 所有者限定の指定では、CPLAT_ERR_PERMISSION_DENIED と CPLAT_ERR_UNSUPPORTED も返す。
 */
static int interprocess_lock_open_identity(const char *identity, const unsigned int flags,
                                           cplat_interprocess_lock **lock)
{
    cplat_interprocess_lock *new_lock;
    HANDLE handle;
    char *identity_copy;
    int ret;

    if (identity == NULL || identity[0] == '\0' || lock == NULL ||
        (flags & ~CPLAT_INTERNAL_INTERPROCESS_LOCK_DEFINED_FLAGS) != 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    ret = open_lock_file(identity, flags, &handle, &identity_copy);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    new_lock = (cplat_interprocess_lock *)cplat_calloc(1, sizeof(*new_lock));
    if (new_lock == NULL)
    {
        cplat_free(identity_copy);
        (void)CloseHandle(handle); /* ロックの確保の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    new_lock->handle = handle;
    new_lock->identity = identity_copy;
    new_lock->flags = flags;
    *lock = new_lock;

    return CPLAT_OK;
}

/*
 * プロセス間リーダー ライター ロックのファイル ロックを指定された待機期限で取得する。
 * 成功時は CPLAT_OK、引数不正時は CPLAT_ERR_INVALID_ARGUMENT、待機なしで取得できない場合は CPLAT_ERR_BUSY、
 * 期限切れ時は CPLAT_ERR_TIMEOUT、再試行の待機に失敗した場合は OS の失敗に対応する結果コード、
 * その他の失敗時は CPLAT_ERR_UNKNOWN を返す。
 */
static int app_lock_take(cplat_interprocess_rwlock *lock, DWORD flags, const cplat_deadline *deadline)
{
    cplat_internal_wait_timer timer;
    OVERLAPPED ov = {0};
    int result;

    if (lock == NULL || lock->locked || deadline == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite != 0)
    {
        if (!LockFileEx(lock->handle, flags, 0, INTERPROCESS_SYNC_RANGE_LOW, INTERPROCESS_SYNC_RANGE_HIGH, &ov))
        {
            return CPLAT_ERR_UNKNOWN;
        }

        lock->locked = 1;
        return CPLAT_OK;
    }

    /*
     * LockFileEx() には期限付き同期待機がないため、LOCKFILE_FAIL_IMMEDIATELY で試行し、
     * 取得できなければ、1 [ms] と残り時間の短いほうだけ待機して期限まで繰り返す。
     * 待機している間に解放されたロックを取得できるよう、期限の確認より先に取得を試みる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex
     */
    cplat_internal_wait_timer_init(&timer);

    while (1)
    {
        if (LockFileEx(lock->handle, flags | LOCKFILE_FAIL_IMMEDIATELY, 0, INTERPROCESS_SYNC_RANGE_LOW,
                       INTERPROCESS_SYNC_RANGE_HIGH, &ov))
        {
            lock->locked = 1;
            result = CPLAT_OK;
            break;
        }

        if (deadline->no_wait != 0)
        {
            result = CPLAT_ERR_BUSY;
            break;
        }

        if (GetLastError() != ERROR_LOCK_VIOLATION)
        {
            result = CPLAT_ERR_UNKNOWN;
            break;
        }

        result = wait_before_retry(deadline, &timer);
        if (result != CPLAT_OK)
        {
            break;
        }
    }

    cplat_internal_wait_timer_dispose(&timer);

    return result;
}

/*
 * プロセス間ロックのファイル ロックを排他モードかつ指定された待機期限で取得する。
 * 成功時は CPLAT_OK、引数不正時は CPLAT_ERR_INVALID_ARGUMENT、待機なしで取得できない場合は CPLAT_ERR_BUSY、
 * 期限切れ時は CPLAT_ERR_TIMEOUT、再試行の待機に失敗した場合は OS の失敗に対応する結果コード、
 * その他の失敗時は CPLAT_ERR_UNKNOWN を返す。
 */
static int interprocess_lock_take(cplat_interprocess_lock *lock, const cplat_deadline *deadline)
{
    cplat_internal_wait_timer timer;
    OVERLAPPED ov = {0};
    int result;

    if (lock == NULL || lock->locked || deadline == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite != 0)
    {
        if (!LockFileEx(lock->handle, LOCKFILE_EXCLUSIVE_LOCK, 0, INTERPROCESS_SYNC_RANGE_LOW,
                        INTERPROCESS_SYNC_RANGE_HIGH, &ov))
        {
            return CPLAT_ERR_UNKNOWN;
        }

        lock->locked = 1;
        return CPLAT_OK;
    }

    /*
     * LockFileEx() には期限付き同期待機がないため、LOCKFILE_FAIL_IMMEDIATELY で試行し、
     * 取得できなければ、1 [ms] と残り時間の短いほうだけ待機して期限まで繰り返す。
     * 待機している間に解放されたロックを取得できるよう、期限の確認より先に取得を試みる。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-lockfileex
     */
    cplat_internal_wait_timer_init(&timer);

    while (1)
    {
        if (LockFileEx(lock->handle, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0,
                       INTERPROCESS_SYNC_RANGE_LOW, INTERPROCESS_SYNC_RANGE_HIGH, &ov))
        {
            lock->locked = 1;
            result = CPLAT_OK;
            break;
        }

        if (deadline->no_wait != 0)
        {
            result = CPLAT_ERR_BUSY;
            break;
        }

        if (GetLastError() != ERROR_LOCK_VIOLATION)
        {
            result = CPLAT_ERR_UNKNOWN;
            break;
        }

        result = wait_before_retry(deadline, &timer);
        if (result != CPLAT_OK)
        {
            break;
        }
    }

    cplat_internal_wait_timer_dispose(&timer);

    return result;
}

static int local_rwlock_take_shared(cplat_local_rwlock *rwlock, const cplat_deadline *deadline)
{
    DWORD wait_ms;
    int expired;
    int result;

    if (rwlock == NULL || deadline == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    EnterCriticalSection(&rwlock->mutex);

    /* 排他ロックが保持中、または待機中の書き込みが存在する間、条件変数で待機する。 */
    while (rwlock->writer_active || rwlock->waiting_writers > 0)
    {
        if (deadline->no_wait != 0)
        {
            LeaveCriticalSection(&rwlock->mutex);
            return CPLAT_ERR_BUSY;
        }

        result = wait_deadline_timeout(deadline, &wait_ms, &expired);
        if (result != CPLAT_OK)
        {
            LeaveCriticalSection(&rwlock->mutex);
            return result;
        }

        if (expired != 0)
        {
            LeaveCriticalSection(&rwlock->mutex);
            return CPLAT_ERR_TIMEOUT;
        }

        if (!SleepConditionVariableCS(&rwlock->readers_cv, &rwlock->mutex, wait_ms))
        {
            if (GetLastError() != ERROR_TIMEOUT)
            {
                LeaveCriticalSection(&rwlock->mutex);
                return CPLAT_ERR_UNKNOWN;
            }

            result = wait_deadline_timeout(deadline, &wait_ms, &expired);
            if (result != CPLAT_OK || expired != 0)
            {
                LeaveCriticalSection(&rwlock->mutex);
                return (result == CPLAT_OK) ? CPLAT_ERR_TIMEOUT : result;
            }
        }
    }

    rwlock->active_readers++;
    LeaveCriticalSection(&rwlock->mutex);

    return CPLAT_OK;
}

static int local_rwlock_take_exclusive(cplat_local_rwlock *rwlock, const cplat_deadline *deadline)
{
    DWORD wait_ms;
    int expired;
    int result;

    if (rwlock == NULL || deadline == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    EnterCriticalSection(&rwlock->mutex);
    rwlock->waiting_writers++;

    /* 排他ロックまたは共有ロックが保持されている間、条件変数で待機する。 */
    while (rwlock->writer_active || rwlock->active_readers > 0)
    {
        if (deadline->no_wait != 0)
        {
            rwlock->waiting_writers--;
            LeaveCriticalSection(&rwlock->mutex);
            return CPLAT_ERR_BUSY;
        }

        result = wait_deadline_timeout(deadline, &wait_ms, &expired);
        if (result != CPLAT_OK)
        {
            rwlock->waiting_writers--;
            LeaveCriticalSection(&rwlock->mutex);
            return result;
        }

        if (expired != 0)
        {
            rwlock->waiting_writers--;
            LeaveCriticalSection(&rwlock->mutex);
            return CPLAT_ERR_TIMEOUT;
        }

        if (!SleepConditionVariableCS(&rwlock->writers_cv, &rwlock->mutex, wait_ms))
        {
            if (GetLastError() != ERROR_TIMEOUT)
            {
                rwlock->waiting_writers--;
                LeaveCriticalSection(&rwlock->mutex);
                return CPLAT_ERR_UNKNOWN;
            }

            result = wait_deadline_timeout(deadline, &wait_ms, &expired);
            if (result != CPLAT_OK || expired != 0)
            {
                rwlock->waiting_writers--;
                LeaveCriticalSection(&rwlock->mutex);
                return (result == CPLAT_OK) ? CPLAT_ERR_TIMEOUT : result;
            }
        }
    }

    rwlock->waiting_writers--;
    rwlock->writer_active = 1;
    LeaveCriticalSection(&rwlock->mutex);

    return CPLAT_OK;
}

/*
 * ロックを取得できなかった後、次に試行するまで RETRY_INTERVAL_NS だけ待機する。残り時間のほうが短ければ残り時間だけ待機する。
 * 待機した場合は CPLAT_OK、待機する前に期限に達していた場合は CPLAT_ERR_TIMEOUT、
 * 残り時間を求められない場合と、タイマーの作成、設定、待機に失敗した場合はその結果コードを返す。
 * 待機した後は期限を確認しない。呼び出し元は、CPLAT_OK を受けたら必ずもう一度取得を試みる。
 */
static int wait_before_retry(const cplat_deadline *deadline, cplat_internal_wait_timer *timer)
{
    cplat_timespan wait_time;
    int ret = cplat_deadline_remaining(deadline, &wait_time);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (cplat_timespan_is_zero(wait_time))
    {
        return CPLAT_ERR_TIMEOUT;
    }

    /* タイマーは待機中のロックの解放では起きないため、残り時間の全部を 1 回で待機しない。 */
    if (wait_time.tv_sec > 0 || wait_time.tv_nsec > RETRY_INTERVAL_NS)
    {
        wait_time.tv_sec = 0;
        wait_time.tv_nsec = RETRY_INTERVAL_NS;
    }

    if (cplat_internal_wait_timer_wait(timer, NULL, 0U, &wait_time, INFINITE) == WAIT_FAILED)
    {
        return cplat_internal_result_from_windows_error(GetLastError());
    }

    return CPLAT_OK;
}

static int wait_deadline_timeout(const cplat_deadline *deadline, DWORD *timeout_ms_out, int *expired_out)
{
    int32_t wait_ms;
    int result;

    if (deadline == NULL || timeout_ms_out == NULL || expired_out == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite != 0)
    {
        *timeout_ms_out = INFINITE;
        *expired_out = 0;
        return CPLAT_OK;
    }

    result = cplat_deadline_remaining_wait_milliseconds(deadline, &wait_ms);
    if (result == CPLAT_OK)
    {
        /* 有限の期限のため、wait_ms は 0 以上です。0 は期限切れを表します。 */
        *timeout_ms_out = (DWORD)wait_ms;
        *expired_out = (wait_ms == 0) ? 1 : 0;
    }

    return result;
}

/** ライブラリ参照を保持するスレッド用のコンテキスト。 */
struct cplat_thread_holding_module_ctx
{
    cplat_thread_fn func;
    void *arg;
    HMODULE module_handle; /**< GetModuleHandleExW で取得したモジュール ハンドル。 */
};

static unsigned __stdcall thread_start_proc_holding_module(void *opaque);

/* Doxygen コメントは、宣言に記載 */

int cplat_thread_create_holding_module(cplat_thread **thread, cplat_thread_fn func, void *arg)
{
    struct cplat_thread_holding_module_ctx *ctx;
    cplat_thread *new_thread;
    HMODULE module_handle;
    uintptr_t handle;

    if (thread == NULL || func == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /*
     * func のアドレスを含むモジュールのハンドルを取得し、参照カウントを増やす。
     * GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS でアドレスからモジュールを特定する。
     * see: https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-getmodulehandleexw
     */
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS, (LPCWSTR)func, &module_handle))
    {
        return CPLAT_ERR_UNKNOWN;
    }

    new_thread = (cplat_thread *)cplat_calloc(1, sizeof(*new_thread));
    ctx = (struct cplat_thread_holding_module_ctx *)cplat_malloc(sizeof(*ctx));
    if (new_thread == NULL || ctx == NULL)
    {
        (void)FreeLibrary(module_handle); /* 確保失敗の経路の後始末のため、戻り値は明示的に破棄する */
        cplat_free(new_thread);
        cplat_free(ctx);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    ctx->func = func;
    ctx->arg = arg;
    ctx->module_handle = module_handle;
    handle = _beginthreadex(NULL, 0U, thread_start_proc_holding_module, ctx, 0U, NULL);
    if (handle == 0U)
    {
        (void)FreeLibrary(module_handle);
        cplat_free(ctx);
        cplat_free(new_thread);
        return CPLAT_ERR_UNKNOWN;
    }

    new_thread->native = (HANDLE)handle;
    *thread = new_thread;

    return CPLAT_OK;
}

/*
 * ライブラリ参照を保持するスレッドの起動用関数。
 * FreeLibraryAndExitThread でモジュール参照を解放してからスレッドを終了する。
 * これにより、スレッド終了後にモジュールがアンロードされても安全になる。
 * see: https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-freelibraryandexitthread
 */
static unsigned __stdcall thread_start_proc_holding_module(void *opaque)
{
    struct cplat_thread_holding_module_ctx *ctx = (struct cplat_thread_holding_module_ctx *)opaque;
    cplat_thread_fn func = ctx->func;
    void *arg = ctx->arg;
    HMODULE module_handle = ctx->module_handle;

    cplat_free(ctx);
    func(arg);

    /*
     * FreeLibraryAndExitThread は参照カウントを減らし、スレッドを終了する。
     * 戻らない関数 (DECLSPEC_NORETURN) のため、後に return を置かない。
     */
    FreeLibraryAndExitThread(module_handle, 0U);
}

#endif /* PLATFORM_WINDOWS */
