/**
 *******************************************************************************
 *  @file           sync_linux.c
 *  @brief          Linux 向けのスレッドと同期プリミティブを実装します。
 *******************************************************************************
 */

#include <cplat/base/platform.h>
#include <cplat/crt/string.h>
#include <cplat/crt/stdlib.h>

#if defined(PLATFORM_LINUX)

    #include <errno.h>
    #include <fcntl.h>
    #include <pthread.h>
    #include <sched.h>
    #include <stdlib.h>
    #include <string.h>
    #include <sys/file.h>
    #include <sys/stat.h>
    #include <time.h>
    #include <unistd.h>
    #include <dlfcn.h>

    #include <cplat/runtime/abort.h>
    #include <cplat/clock/deadline.h>
    #include <cplat/sync/sync.h>
    #include <cplat/sync/sync_descriptor.h>
    #include <cplat/sync/sync_internal.h>

    /** umask 適用前のロック ファイル作成権限です。 */
    #define INTERPROCESS_LOCK_FILE_MODE 0666

    /** 所有者限定のロック ファイルの権限です。 */
    #define INTERPROCESS_LOCK_OWNER_ONLY_FILE_MODE 0600

    /** ファイルのモードのうち、権限を表す部分です。 */
    #define INTERPROCESS_LOCK_PERMISSION_BITS 07777

    /** 再試行の待機間隔 1 [ms] の [ns] 値です。 */
    #define RETRY_INTERVAL_NS 1000000L

struct cplat_local_lock
{
    pthread_mutex_t native;
};

struct cplat_condvar
{
    pthread_cond_t native;
};

/*
 * pthread_rwlock_timedrdlock() などは期限を CLOCK_REALTIME で判定するため、システム時刻の変更で待機時間が変動する。
 * 期限付き待機を CLOCK_MONOTONIC で行えるよう、pthread_rwlock_t は使わずに mutex と条件変数で読み書きロックを構成する。
 * see: https://man7.org/linux/man-pages/man3/pthread_rwlock_timedrdlock.3p.html
 */
struct cplat_local_rwlock
{
    pthread_mutex_t mutex; /* 読み書きの保持状態と待機者数を保護する */
    pthread_cond_t readers_cv;
    pthread_cond_t writers_cv;
    unsigned int active_readers;
    unsigned int waiting_writers;
    int writer_active; /* 排他ロックの保持中は 1 */
    int pad;           /* 明示的アラインメント */
};

struct cplat_thread
{
    pthread_t native;
};

struct cplat_interprocess_lock
{
    char *identity;
    int fd;
    int locked;
    unsigned int flags; /* 開いたときの指定。エクスポートで受け渡す */
    int pad;            /* 明示的アラインメント */
};

struct cplat_interprocess_rwlock
{
    char *identity;
    int fd;
    int locked;
    unsigned int flags; /* 開いたときの指定。エクスポートで受け渡す */
    int pad;            /* 明示的アラインメント */
};

struct cplat_thread_start_ctx
{
    cplat_thread_fn func;
    void *arg;
};

/** ライブラリ参照を保持するスレッド用のコンテキスト。 */
struct cplat_thread_holding_module_ctx
{
    cplat_thread_fn func;
    void *arg;
    void *module_handle; /**< dlopen で取得したライブラリ ハンドル。 */
};

static int cond_init_monotonic(pthread_cond_t *cond);
static void rwlock_state_lock(cplat_local_rwlock *rwlock);
static void rwlock_state_unlock(cplat_local_rwlock *rwlock);
static void rwlock_wake_one(pthread_cond_t *cond);
static void rwlock_wake_all(pthread_cond_t *cond);
static int map_wait_rc(int rc);
static void *thread_start_proc(void *opaque);
static void *thread_start_proc_holding_module(void *opaque);
static int open_owner_only_lock_file(const char *identity, int *fd_out);
static int verify_owner_only_lock_file(int fd, int created);
static int open_lock_file(const char *identity, unsigned int flags, int *fd_out, char **identity_out);
static int app_lock_open_identity(const char *identity, unsigned int flags, cplat_interprocess_rwlock **lock);
static int interprocess_lock_open_identity(const char *identity, unsigned int flags, cplat_interprocess_lock **lock);
static int take_lock_file(const int fd, const int operation, const cplat_deadline *deadline);
static int app_lock_take(cplat_interprocess_rwlock *lock, int operation, const cplat_deadline *deadline);
static int interprocess_lock_take(cplat_interprocess_lock *lock, const cplat_deadline *deadline);
static int local_rwlock_take_shared(cplat_local_rwlock *rwlock, const cplat_deadline *deadline);
static int local_rwlock_take_exclusive(cplat_local_rwlock *rwlock, const cplat_deadline *deadline);
static int wait_before_retry(const cplat_deadline *deadline);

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

    if (pthread_mutex_init(&new_mtx->native, NULL) != 0)
    {
        cplat_free(new_mtx);
        return CPLAT_ERR_UNKNOWN;
    }

    *mtx = new_mtx;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_local_lock_lock(cplat_local_lock *mtx, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result;
    int rc;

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
        rc = pthread_mutex_lock(&mtx->native);
        return map_wait_rc(rc);
    }

    /*
     * pthread_mutex_trylock() で試行し、取得できなければ 1 [ms] 待機して期限まで繰り返す。
     * 待機している間に解放されたロックを取得できるよう、期限の確認より先に取得を試みる。
     */
    while (1)
    {
        rc = pthread_mutex_trylock(&mtx->native);
        if (rc != EBUSY)
        {
            return map_wait_rc(rc);
        }

        if (deadline.no_wait != 0)
        {
            return CPLAT_ERR_BUSY;
        }

        result = wait_before_retry(&deadline);
        if (result != CPLAT_OK)
        {
            return result;
        }
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_lock_unlock(cplat_local_lock *mtx)
{
    if (mtx == NULL)
    {
        return;
    }

    /*
     * POSIX は、呼び出しスレッドが所有する mutex の解放にエラーを定義していない。
     * see: https://man7.org/linux/man-pages/man3/pthread_mutex_lock.3p.html
     */
    if (pthread_mutex_unlock(&mtx->native) != 0)
    {
        CPLAT_ABORT("local lock を解放できません");
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_lock_dispose(cplat_local_lock *mtx)
{
    if (mtx != NULL)
    {
        /* 使用中のオブジェクトの領域を解放しないよう、破棄の失敗 (ロックしたままの破棄など) は異常終了とする。 */
        if (pthread_mutex_destroy(&mtx->native) != 0)
        {
            CPLAT_ABORT("local lock を破棄できません");
        }

        cplat_free(mtx);
    }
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

    if (cond_init_monotonic(&new_cv->native) != 0)
    {
        cplat_free(new_cv);
        return CPLAT_ERR_UNKNOWN;
    }

    *cv = new_cv;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_condvar_wait(cplat_condvar *cv, cplat_local_lock *mtx, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    struct timespec abs_ts;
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

    if (deadline.infinite != 0)
    {
        return map_wait_rc(pthread_cond_wait(&cv->native, &mtx->native));
    }

    abs_ts.tv_sec = (time_t)deadline.monotonic.tv_sec;
    abs_ts.tv_nsec = (long)deadline.monotonic.tv_nsec;

    return map_wait_rc(pthread_cond_timedwait(&cv->native, &mtx->native, &abs_ts));
}

/* Doxygen コメントは、宣言に記載 */

void cplat_condvar_signal(cplat_condvar *cv)
{
    if (cv == NULL)
    {
        return;
    }

    if (pthread_cond_signal(&cv->native) != 0)
    {
        CPLAT_ABORT("条件変数を通知できません");
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_condvar_broadcast(cplat_condvar *cv)
{
    if (cv == NULL)
    {
        return;
    }

    if (pthread_cond_broadcast(&cv->native) != 0)
    {
        CPLAT_ABORT("条件変数を一斉通知できません");
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_condvar_dispose(cplat_condvar *cv)
{
    if (cv != NULL)
    {
        /* 使用中のオブジェクトの領域を解放しないよう、破棄の失敗は異常終了とする。 */
        if (pthread_cond_destroy(&cv->native) != 0)
        {
            CPLAT_ABORT("条件変数を破棄できません");
        }

        cplat_free(cv);
    }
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

    /*
     * 初期化していないオブジェクトの破棄は未定義の動作のため、初期化を 1 つずつ行い、初期化できたものだけを破棄する。
     * 以下の破棄は初期化の失敗の後始末であり、直後に CPLAT_ERR_UNKNOWN を返して結果が変わらないため、
     * この関数の pthread_mutex_destroy と pthread_cond_destroy の戻り値は明示的に破棄する。
     * see: https://pubs.opengroup.org/onlinepubs/9799919799/functions/pthread_mutex_destroy.html
     */
    if (pthread_mutex_init(&new_lock->mutex, NULL) != 0)
    {
        cplat_free(new_lock);
        return CPLAT_ERR_UNKNOWN;
    }

    if (cond_init_monotonic(&new_lock->readers_cv) != 0)
    {
        (void)pthread_mutex_destroy(&new_lock->mutex);
        cplat_free(new_lock);
        return CPLAT_ERR_UNKNOWN;
    }

    if (cond_init_monotonic(&new_lock->writers_cv) != 0)
    {
        (void)pthread_cond_destroy(&new_lock->readers_cv);
        (void)pthread_mutex_destroy(&new_lock->mutex);
        cplat_free(new_lock);
        return CPLAT_ERR_UNKNOWN;
    }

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

    rwlock_state_lock(rwlock);

    if (rwlock->active_readers == 0)
    {
        rwlock_state_unlock(rwlock);
        CPLAT_ABORT("保持していない共有ロックを解放できません");
    }

    rwlock->active_readers--;

    /* 最後の読み取りスレッドが抜けた時点で、待機中の書き込みスレッドがいれば 1 スレッドだけ起床させる。 */
    if (rwlock->active_readers == 0 && rwlock->waiting_writers > 0)
    {
        rwlock_wake_one(&rwlock->writers_cv);
    }

    rwlock_state_unlock(rwlock);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_rwlock_unlock_exclusive(cplat_local_rwlock *rwlock)
{
    if (rwlock == NULL)
    {
        return;
    }

    rwlock_state_lock(rwlock);

    if (!rwlock->writer_active)
    {
        rwlock_state_unlock(rwlock);
        CPLAT_ABORT("保持していない排他ロックを解放できません");
    }

    rwlock->writer_active = 0;

    /*
     * 書き込み待ちがいれば優先して 1 スレッドだけ起床させ、いない場合に限り、
     * 同時にロックを取得できる読み取り待ちをすべて起床させる。
     */
    if (rwlock->waiting_writers > 0)
    {
        rwlock_wake_one(&rwlock->writers_cv);
    }
    else
    {
        rwlock_wake_all(&rwlock->readers_cv);
    }

    rwlock_state_unlock(rwlock);
}

/* Doxygen コメントは、宣言に記載 */

void cplat_local_rwlock_dispose(cplat_local_rwlock *rwlock)
{
    if (rwlock != NULL)
    {
        int mutex_rc = pthread_mutex_destroy(&rwlock->mutex);
        int readers_rc = pthread_cond_destroy(&rwlock->readers_cv);
        int writers_rc = pthread_cond_destroy(&rwlock->writers_cv);

        /* 使用中のオブジェクトの領域を解放しないよう、破棄の失敗は異常終了とする。 */
        if (mutex_rc != 0 || readers_rc != 0 || writers_rc != 0)
        {
            CPLAT_ABORT("読み書きロックを破棄できません");
        }

        cplat_free(rwlock);
    }
}

/* Doxygen コメントは、宣言に記載 */

int cplat_thread_create(cplat_thread **thread, cplat_thread_fn func, void *arg)
{
    struct cplat_thread_start_ctx *ctx;
    cplat_thread *new_thread;
    int rc;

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
    rc = pthread_create(&new_thread->native, NULL, thread_start_proc, ctx);
    if (rc != 0)
    {
        cplat_free(ctx);
        cplat_free(new_thread);
        return CPLAT_ERR_UNKNOWN;
    }

    *thread = new_thread;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_thread_create_holding_module(cplat_thread **thread, cplat_thread_fn func, void *arg)
{
    struct cplat_thread_holding_module_ctx *ctx;
    cplat_thread *new_thread;
    void *module_handle;
    Dl_info info;
    int rc;

    if (thread == NULL || func == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    /*
     * func のアドレスを含むライブラリを特定し、RTLD_NODELETE で開いてアンロードの対象から外す。
     * dladdr で情報を取得し、そのパスで dlopen を呼ぶ。
     * see: https://man7.org/linux/man-pages/man3/dladdr.3.html
     */
    if (dladdr((void *)func, &info) == 0 || info.dli_fname == NULL)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    /*
     * 読み込み済みのライブラリを RTLD_NOLOAD | RTLD_NODELETE で開き直し、アンロードの対象から外す。
     * RTLD_NOLOAD により、新たに読み込むことはない。
     * 実行ファイル本体はこの名前で開けず NULL になるが、本体はアンロードされないため、保持せずに続ける。
     * see: https://man7.org/linux/man-pages/man3/dlopen.3.html
     */
    module_handle = dlopen(info.dli_fname, RTLD_NOW | RTLD_NOLOAD | RTLD_NODELETE);

    new_thread = (cplat_thread *)cplat_calloc(1, sizeof(*new_thread));
    ctx = (struct cplat_thread_holding_module_ctx *)cplat_malloc(sizeof(*ctx));
    if (new_thread == NULL || ctx == NULL)
    {
        if (module_handle != NULL)
        {
            (void)dlclose(module_handle); /* 確保失敗の経路の後始末のため、戻り値は明示的に破棄する */
        }
        cplat_free(new_thread);
        cplat_free(ctx);
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    ctx->func = func;
    ctx->arg = arg;
    ctx->module_handle = module_handle;
    rc = pthread_create(&new_thread->native, NULL, thread_start_proc_holding_module, ctx);
    if (rc != 0)
    {
        if (module_handle != NULL)
        {
            (void)dlclose(module_handle); /* 作成失敗の経路の後始末のため、戻り値は明示的に破棄する */
        }
        cplat_free(ctx);
        cplat_free(new_thread);
        return CPLAT_ERR_UNKNOWN;
    }

    *thread = new_thread;

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

int cplat_thread_join(cplat_thread *thread, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result;
    int rc;

    if (thread == NULL)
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
        rc = pthread_join(thread->native, NULL);
    }
    else
    {
        /*
         * pthread_tryjoin_np() で確認し、終了していなければ 1 [ms] 待機して期限まで繰り返す。
         * 待機している間に終了したスレッドを回収できるよう、期限の確認より先に終了を確認する。
         */
        while (1)
        {
            rc = pthread_tryjoin_np(thread->native, NULL);
            if (rc != EBUSY)
            {
                break;
            }

            if (deadline.no_wait != 0)
            {
                return CPLAT_ERR_TIMEOUT;
            }

            result = wait_before_retry(&deadline);
            if (result != CPLAT_OK)
            {
                return result;
            }
        }
    }

    if (rc != 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    cplat_free(thread);

    return CPLAT_OK;
}

/* Doxygen コメントは、宣言に記載 */

void cplat_thread_detach(cplat_thread *thread)
{
    if (thread != NULL)
    {
        /*
         * 失敗はすでに切り離しか join をしたハンドルに限られ、解放する以外に取れる行動がないため、
         * 戻り値は明示的に破棄する。
         */
        (void)pthread_detach(thread->native);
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
    int result;

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return interprocess_lock_take(lock, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_lock_unlock(cplat_interprocess_lock *lock)
{
    if (lock == NULL || !lock->locked)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (flock(lock->fd, LOCK_UN) != 0)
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
            /* 直後に記述子を閉じるとロックも解放され、解除の失敗で結果が変わらないため、戻り値は明示的に破棄する。 */
            (void)cplat_interprocess_lock_unlock(lock);
        }

        /*
         * ロック用ファイルへは書き込まず、Linux の close() は失敗しても記述子を解放し、
         * 破棄の呼び出し元が取れる行動もないため、戻り値は明示的に破棄する。
         * see: https://man7.org/linux/man-pages/man2/close.2.html
         */
        (void)close(lock->fd);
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
    int result;

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return app_lock_take(lock, LOCK_SH, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_lock_exclusive(cplat_interprocess_rwlock *lock, const cplat_timespan timeout)
{
    cplat_deadline deadline;
    int result;

    result = cplat_deadline_from_timespan(&timeout, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    return app_lock_take(lock, LOCK_EX, &deadline);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_interprocess_rwlock_unlock(cplat_interprocess_rwlock *lock)
{
    if (lock == NULL || !lock->locked)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (flock(lock->fd, LOCK_UN) != 0)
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
            /* 直後に記述子を閉じるとロックも解放され、解除の失敗で結果が変わらないため、戻り値は明示的に破棄する。 */
            (void)cplat_interprocess_rwlock_unlock(lock);
        }

        /*
         * ロック用ファイルへは書き込まず、Linux の close() は失敗しても記述子を解放し、
         * 破棄の呼び出し元が取れる行動もないため、戻り値は明示的に破棄する。
         * see: https://man7.org/linux/man-pages/man2/close.2.html
         */
        (void)close(lock->fd);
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

    /*
     * state を 0 (未実行) から 1 (実行中) へ遷移させた 1 スレッドだけが func() を実行し、完了後に 2 (実行済み) を書き込む。
     * 他のスレッドは func() の副作用が見えるよう、ACQUIRE 読み込みで 2 になるまで待機する。
     */
    if (cplat_atomic_compare_exchange_i32(&flag->state, &expected, CPLAT_ONCE_STATE_RUNNING,
                                          CPLAT_MEMORY_ORDER_ACQ_REL))
    {
        func();
        cplat_atomic_store_i32(&flag->state, CPLAT_ONCE_STATE_DONE, CPLAT_MEMORY_ORDER_RELEASE);
        return;
    }

    while (cplat_atomic_load_i32(&flag->state, CPLAT_MEMORY_ORDER_ACQUIRE) != CPLAT_ONCE_STATE_DONE)
    {
        /*
         * Linux の sched_yield() は常に成功し、待機は毎回 state を読み直すため、戻り値は明示的に破棄する。
         * see: https://man7.org/linux/man-pages/man2/sched_yield.2.html
         */
        (void)sched_yield();
    }
}

/* Doxygen コメントは、宣言に記載 */

void cplat_thread_yield(void)
{
    /*
     * Linux の sched_yield() は常に成功するため、戻り値は明示的に破棄する。
     * see: https://man7.org/linux/man-pages/man2/sched_yield.2.html
     */
    (void)sched_yield();
}

/* Doxygen コメントは、宣言に記載 */

int cplat_sleep(const cplat_timespan duration)
{
    cplat_deadline deadline;
    int result;

    result = cplat_deadline_from_timespan(&duration, &deadline);
    if (result != CPLAT_OK)
    {
        return result;
    }

    if (deadline.no_wait != 0)
    {
        return CPLAT_OK;
    }

    while (1)
    {
        cplat_timespan remaining;
        struct timespec request;

        result = cplat_deadline_remaining(&deadline, &remaining);
        if (result != CPLAT_OK)
        {
            return result;
        }

        if (cplat_timespan_is_zero(remaining))
        {
            return CPLAT_OK;
        }

        if (deadline.infinite != 0 || remaining.tv_sec > INT64_C(86400))
        {
            request.tv_sec = (time_t)INT64_C(86400);
            request.tv_nsec = 0;
        }
        else
        {
            request.tv_sec = (time_t)remaining.tv_sec;
            request.tv_nsec = (long)remaining.tv_nsec;
        }

        if (nanosleep(&request, NULL) != 0 && errno != EINTR)
        {
            return CPLAT_ERR_UNKNOWN;
        }
    }
}

/*
 * pthread_cond_timedwait() の期限は、既定ではシステム時刻 (CLOCK_REALTIME) を基準に判定される。
 * システム時刻の変更で待機時間が変動しないよう、CLOCK_MONOTONIC を指定して条件変数を初期化する。
 * see: https://man7.org/linux/man-pages/man3/pthread_condattr_getclock.3p.html
 */
static int cond_init_monotonic(pthread_cond_t *cond)
{
    pthread_condattr_t attr;
    int rc;

    rc = pthread_condattr_init(&attr);
    if (rc != 0)
    {
        return rc;
    }

    rc = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    if (rc == 0)
    {
        rc = pthread_cond_init(cond, &attr);
    }

    /* 初期化の結果は rc で確定しており、属性の破棄の失敗で変わらないため、戻り値は明示的に破棄する。 */
    (void)pthread_condattr_destroy(&attr);

    return rc;
}

/*
 * local rwlock の内部 mutex と条件変数は生成時に初期化済みであり、lock と unlock は同じ関数内で対になる。
 * 以降の内部同期ヘルパーでの失敗は内部状態の破壊を意味し、続行すると排他制御が崩れるため異常終了させる。
 */
static void rwlock_state_lock(cplat_local_rwlock *rwlock)
{
    if (pthread_mutex_lock(&rwlock->mutex) != 0)
    {
        CPLAT_ABORT("local rwlock の内部 mutex を取得できません");
    }
}

static void rwlock_state_unlock(cplat_local_rwlock *rwlock)
{
    if (pthread_mutex_unlock(&rwlock->mutex) != 0)
    {
        CPLAT_ABORT("local rwlock の内部 mutex を解放できません");
    }
}

static void rwlock_wake_one(pthread_cond_t *cond)
{
    if (pthread_cond_signal(cond) != 0)
    {
        CPLAT_ABORT("local rwlock の待機者を起床できません");
    }
}

static void rwlock_wake_all(pthread_cond_t *cond)
{
    if (pthread_cond_broadcast(cond) != 0)
    {
        CPLAT_ABORT("local rwlock の待機者を起床できません");
    }
}

static int map_wait_rc(int rc)
{
    if (rc == 0)
    {
        return CPLAT_OK;
    }

    if (rc == ETIMEDOUT)
    {
        return CPLAT_ERR_TIMEOUT;
    }

    if (rc == EBUSY || rc == EAGAIN)
    {
        return CPLAT_ERR_BUSY;
    }

    return CPLAT_ERR_UNKNOWN;
}

static void *thread_start_proc(void *opaque)
{
    struct cplat_thread_start_ctx *ctx = (struct cplat_thread_start_ctx *)opaque;
    cplat_thread_fn func = ctx->func;
    void *arg = ctx->arg;

    /*
     * 起動情報 ctx の所有権は新スレッドへ移っている。
     * func() が戻らずにスレッドが終了してもリークしないよう、引数を退避して呼び出し前に解放する。
     */
    cplat_free(ctx);
    func(arg);

    return NULL;
}

static void *thread_start_proc_holding_module(void *opaque)
{
    struct cplat_thread_holding_module_ctx *ctx = (struct cplat_thread_holding_module_ctx *)opaque;
    cplat_thread_fn func = ctx->func;
    void *arg = ctx->arg;
    void *module_handle = ctx->module_handle;

    /*
     * 起動情報 ctx の所有権は新スレッドへ移っている。
     * func() が戻らずにスレッドが終了してもリークしないよう、引数を退避して呼び出し前に解放する。
     */
    cplat_free(ctx);
    func(arg);

    /*
     * スレッド終了時に dlclose を呼ぶ。
     * RTLD_NODELETE で開いたためライブラリはアンロードされないが、参照カウントは減少する。
     * Linux では dlclose 後もライブラリはメモリに残るため、スレッドの実行コードは失われない。
     */
    if (module_handle != NULL)
    {
        (void)dlclose(module_handle); /* 増やした参照を戻す。RTLD_NODELETE のためアンロードはされない */
    }

    return NULL;
}

/*
 * ロック ファイルを所有者限定で開く。ない場合は作成する。
 * 既存のファイルと、確認に失敗したファイルは、ほかのプロセスが使っている可能性があるため、権限を直さず、削除もしない。
 */
static int open_owner_only_lock_file(const char *identity, int *fd_out)
{
    int created = 1;
    int fd;
    int ret;

    /*
     * 作成したファイルだけに fchmod() を行うため、O_EXCL で、作成したのか既存なのかを見分ける。
     * see: https://man7.org/linux/man-pages/man2/open.2.html
     */
    fd = open(identity, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, INTERPROCESS_LOCK_OWNER_ONLY_FILE_MODE);
    if (fd < 0 && errno == EEXIST)
    {
        created = 0;
        fd = open(identity, O_RDWR | O_CLOEXEC);
    }

    if (fd < 0)
    {
        if (errno == EACCES || errno == EPERM)
        {
            return CPLAT_ERR_PERMISSION_DENIED;
        }

        return CPLAT_ERR_UNKNOWN;
    }

    ret = verify_owner_only_lock_file(fd, created);
    if (ret != CPLAT_OK)
    {
        (void)close(fd); /* 確認の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return ret;
    }

    *fd_out = fd;

    return CPLAT_OK;
}

/*
 * 開いたロック ファイルが所有者限定であることを、記述子で確かめる。
 * パスで確かめると、確かめた後にファイルを差し替えられるおそれがある。
 * created には、この呼び出しで作成した場合に 0 以外を指定する。
 * see: https://man7.org/linux/man-pages/man2/stat.2.html
 */
static int verify_owner_only_lock_file(const int fd, const int created)
{
    struct stat st;

    if (created != 0)
    {
        /*
         * open() のモードは umask で狭まるため、作成後に 0600 へそろえる。
         * 失敗と、権限を保持できないファイル システムは、続く fstat() のモードで見分けるため、戻り値は明示的に破棄する。
         * see: https://man7.org/linux/man-pages/man2/open.2.html
         */
        (void)fchmod(fd, INTERPROCESS_LOCK_OWNER_ONLY_FILE_MODE);
    }

    if (fstat(fd, &st) != 0)
    {
        return CPLAT_ERR_UNKNOWN;
    }

    if (created != 0 && (st.st_mode & INTERPROCESS_LOCK_PERMISSION_BITS) != INTERPROCESS_LOCK_OWNER_ONLY_FILE_MODE)
    {
        return CPLAT_ERR_UNSUPPORTED;
    }

    if (!S_ISREG(st.st_mode) || st.st_uid != geteuid() || (st.st_mode & (S_IRWXG | S_IRWXO)) != 0)
    {
        return CPLAT_ERR_PERMISSION_DENIED;
    }

    return CPLAT_OK;
}

static int open_lock_file(const char *identity, const unsigned int flags, int *fd_out, char **identity_out)
{
    int fd;

    if ((flags & CPLAT_INTERPROCESS_LOCK_OWNER_ONLY) != 0U)
    {
        int ret = open_owner_only_lock_file(identity, &fd);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
    else
    {
        fd = open(identity, O_RDWR | O_CREAT | O_CLOEXEC, INTERPROCESS_LOCK_FILE_MODE);
        if (fd < 0)
        {
            return CPLAT_ERR_UNKNOWN;
        }
    }

    char *identity_copy = cplat_strdup(identity);
    if (identity_copy == NULL)
    {
        (void)close(fd); /* 複製の確保の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    *fd_out = fd;
    *identity_out = identity_copy;

    return CPLAT_OK;
}

static int app_lock_open_identity(const char *identity, const unsigned int flags, cplat_interprocess_rwlock **lock)
{
    int fd;
    char *identity_copy;

    if (identity == NULL || identity[0] == '\0' || lock == NULL ||
        (flags & ~CPLAT_INTERNAL_INTERPROCESS_LOCK_DEFINED_FLAGS) != 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    int ret = open_lock_file(identity, flags, &fd, &identity_copy);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    cplat_interprocess_rwlock *new_lock = (cplat_interprocess_rwlock *)cplat_calloc(1, sizeof(*new_lock));
    if (new_lock == NULL)
    {
        cplat_free(identity_copy);
        (void)close(fd); /* ロックの確保の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    new_lock->fd = fd;
    new_lock->identity = identity_copy;
    new_lock->flags = flags;
    *lock = new_lock;

    return CPLAT_OK;
}

static int interprocess_lock_open_identity(const char *identity, const unsigned int flags,
                                           cplat_interprocess_lock **lock)
{
    int fd;
    char *identity_copy;

    if (identity == NULL || identity[0] == '\0' || lock == NULL ||
        (flags & ~CPLAT_INTERNAL_INTERPROCESS_LOCK_DEFINED_FLAGS) != 0U)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    int ret = open_lock_file(identity, flags, &fd, &identity_copy);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    cplat_interprocess_lock *new_lock = (cplat_interprocess_lock *)cplat_calloc(1, sizeof(*new_lock));
    if (new_lock == NULL)
    {
        cplat_free(identity_copy);
        (void)close(fd); /* ロックの確保の失敗を返す経路の後始末のため、戻り値は明示的に破棄する */
        return CPLAT_ERR_OUT_OF_MEMORY;
    }

    new_lock->fd = fd;
    new_lock->identity = identity_copy;
    new_lock->flags = flags;
    *lock = new_lock;

    return CPLAT_OK;
}

static int take_lock_file(const int fd, const int operation, const cplat_deadline *deadline)
{
    /*
     * flock() は待機中にシグナルを受けると EINTR で失敗するため、取得できるまで呼び直す。
     * see: https://man7.org/linux/man-pages/man2/flock.2.html
     */
    if (deadline->infinite != 0)
    {
        while (flock(fd, operation) != 0)
        {
            if (errno != EINTR)
            {
                return CPLAT_ERR_UNKNOWN;
            }
        }

        return CPLAT_OK;
    }

    /*
     * flock() には期限付きの待機がないため、LOCK_NB で試行し、取得できなければ 1 [ms] 待機して期限まで繰り返す。
     * 待機している間に解放されたロックを取得できるよう、期限の確認より先に取得を試みる。
     * 呼び出し元で待機時間を検証済みで、無期限は前段で処理済みのため、この期限は 0 以上の有限時間である。
     * see: https://man7.org/linux/man-pages/man2/flock.2.html
     */
    while (1)
    {
        if (flock(fd, operation | LOCK_NB) == 0)
        {
            return CPLAT_OK;
        }

        if (errno != EWOULDBLOCK && errno != EINTR)
        {
            return CPLAT_ERR_UNKNOWN;
        }

        if (deadline->no_wait != 0)
        {
            return CPLAT_ERR_BUSY;
        }

        int ret = wait_before_retry(deadline);
        if (ret != CPLAT_OK)
        {
            return ret;
        }
    }
}

static int app_lock_take(cplat_interprocess_rwlock *lock, int operation, const cplat_deadline *deadline)
{
    if (lock == NULL || lock->locked)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    int ret = take_lock_file(lock->fd, operation, deadline);
    if (ret == CPLAT_OK)
    {
        lock->locked = 1;
    }

    return ret;
}

static int interprocess_lock_take(cplat_interprocess_lock *lock, const cplat_deadline *deadline)
{
    if (lock == NULL || lock->locked)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    int ret = take_lock_file(lock->fd, LOCK_EX, deadline);
    if (ret == CPLAT_OK)
    {
        lock->locked = 1;
    }

    return ret;
}

static int local_rwlock_take_shared(cplat_local_rwlock *rwlock, const cplat_deadline *deadline)
{
    struct timespec abs_ts;
    int rc = 0;

    if (rwlock == NULL || deadline == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite == 0 && deadline->no_wait == 0)
    {
        abs_ts.tv_sec = (time_t)deadline->monotonic.tv_sec;
        abs_ts.tv_nsec = (long)deadline->monotonic.tv_nsec;
    }

    rwlock_state_lock(rwlock);

    /*
     * 書き込み中に加え、書き込み待ちがいる間も新しい読み取りを待たせることで、
     * 読み取りが連続しても書き込みロックを取得できなくなる状態を防ぐ。
     */
    while (rwlock->writer_active || rwlock->waiting_writers > 0)
    {
        if (deadline->no_wait != 0)
        {
            rwlock_state_unlock(rwlock);
            return CPLAT_ERR_BUSY;
        }

        if (deadline->infinite != 0)
        {
            rc = pthread_cond_wait(&rwlock->readers_cv, &rwlock->mutex);
        }
        else
        {
            rc = pthread_cond_timedwait(&rwlock->readers_cv, &rwlock->mutex, &abs_ts);
        }

        if (rc == ETIMEDOUT)
        {
            rwlock_state_unlock(rwlock);
            return CPLAT_ERR_TIMEOUT;
        }

        if (rc != 0)
        {
            rwlock_state_unlock(rwlock);
            return CPLAT_ERR_UNKNOWN;
        }
    }

    rwlock->active_readers++;
    rwlock_state_unlock(rwlock);

    return CPLAT_OK;
}

static int local_rwlock_take_exclusive(cplat_local_rwlock *rwlock, const cplat_deadline *deadline)
{
    struct timespec abs_ts;
    int rc = 0;

    if (rwlock == NULL || deadline == NULL)
    {
        return CPLAT_ERR_INVALID_ARGUMENT;
    }

    if (deadline->infinite == 0 && deadline->no_wait == 0)
    {
        abs_ts.tv_sec = (time_t)deadline->monotonic.tv_sec;
        abs_ts.tv_nsec = (long)deadline->monotonic.tv_nsec;
    }

    rwlock_state_lock(rwlock);

    /*
     * 待機に入る前に waiting_writers を増やし、この時点から新しい読み取りを止める。
     * 待機を抜けるすべての経路で waiting_writers を減算する。
     */
    rwlock->waiting_writers++;

    while (rwlock->writer_active || rwlock->active_readers > 0)
    {
        if (deadline->no_wait != 0)
        {
            rwlock->waiting_writers--;
            rwlock_state_unlock(rwlock);
            return CPLAT_ERR_BUSY;
        }

        if (deadline->infinite != 0)
        {
            rc = pthread_cond_wait(&rwlock->writers_cv, &rwlock->mutex);
        }
        else
        {
            rc = pthread_cond_timedwait(&rwlock->writers_cv, &rwlock->mutex, &abs_ts);
        }

        if (rc == ETIMEDOUT)
        {
            rwlock->waiting_writers--;
            rwlock_state_unlock(rwlock);
            return CPLAT_ERR_TIMEOUT;
        }

        if (rc != 0)
        {
            rwlock->waiting_writers--;
            rwlock_state_unlock(rwlock);
            return CPLAT_ERR_UNKNOWN;
        }
    }

    rwlock->waiting_writers--;
    rwlock->writer_active = 1;
    rwlock_state_unlock(rwlock);

    return CPLAT_OK;
}

/*
 * 取得や終了の確認に失敗した後、次に試行するまで、残り時間と 1 [ms] の短いほうだけ待機する。
 * 待機した場合は CPLAT_OK、待機する前に期限に達していた場合は CPLAT_ERR_TIMEOUT、
 * 残り時間を求められない場合はその結果コードを返す。
 * 待機した後は期限を確認しない。呼び出し元は、CPLAT_OK を受けたら必ずもう一度試行する。
 */
static int wait_before_retry(const cplat_deadline *deadline)
{
    struct timespec sleep_ts = {0, RETRY_INTERVAL_NS};
    cplat_timespan remaining;
    int ret = cplat_deadline_remaining(deadline, &remaining);
    if (ret != CPLAT_OK)
    {
        return ret;
    }

    if (cplat_timespan_is_zero(remaining))
    {
        return CPLAT_ERR_TIMEOUT;
    }

    if (remaining.tv_sec == 0 && remaining.tv_nsec < RETRY_INTERVAL_NS)
    {
        sleep_ts.tv_nsec = (long)remaining.tv_nsec;
    }

    /* シグナルで中断しても、呼び出し元の再試行の後に同じ期限から残り時間を求めるため、戻り値は明示的に破棄する。 */
    (void)nanosleep(&sleep_ts, NULL);

    return CPLAT_OK;
}

#elif defined(PLATFORM_WINDOWS) && defined(COMPILER_MSVC)
    #pragma warning(disable : 4206)
#endif
