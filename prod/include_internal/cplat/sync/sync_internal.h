/**
 *******************************************************************************
 *  @file           sync_internal.h
 *  @brief          同期モジュールの OS 別の実装が共有する定義 (内部共有) を宣言します。
 *
 *  sync_linux.c と sync_windows.c が、同じ値を使うために取り込みます。
 *******************************************************************************
 */
#ifndef CPLAT_SYNC_INTERNAL_H
#define CPLAT_SYNC_INTERNAL_H

#include <cplat/runtime/abort.h>
#include <cplat/sync/sync.h>

/** cplat_once_flag::state が取る状態です。ゼロ初期化した状態が未実行です。 */
typedef enum cplat_internal_once_state
{
    CPLAT_ONCE_STATE_UNINITIALIZED = 0, /**< 未実行。 */
    CPLAT_ONCE_STATE_RUNNING = 1,       /**< 1 つのスレッドが初期化関数を実行中。 */
    CPLAT_ONCE_STATE_DONE = 2           /**< 初期化関数の実行を完了した。 */
} cplat_internal_once_state;

/** 無期限待機の local lock を取得し、内部同期の失敗時は異常終了します。 */
static inline void cplat_internal_local_lock_lock_or_abort(cplat_local_lock *lock)
{
    if (cplat_local_lock_lock(lock, cplat_timespan_infinity()) != CPLAT_OK)
    {
        CPLAT_ABORT("local lock を取得できません");
    }
}

/** 無期限待機の local rwlock を取得し、内部同期の失敗時は異常終了します。 */
static inline void cplat_internal_local_rwlock_lock_shared_or_abort(cplat_local_rwlock *lock)
{
    if (cplat_local_rwlock_lock_shared(lock, cplat_timespan_infinity()) != CPLAT_OK)
    {
        CPLAT_ABORT("local rwlock の共有ロックを取得できません");
    }
}

/** 無期限待機の local rwlock を取得し、内部同期の失敗時は異常終了します。 */
static inline void cplat_internal_local_rwlock_lock_exclusive_or_abort(cplat_local_rwlock *lock)
{
    if (cplat_local_rwlock_lock_exclusive(lock, cplat_timespan_infinity()) != CPLAT_OK)
    {
        CPLAT_ABORT("local rwlock の排他ロックを取得できません");
    }
}

/** 無期限待機でスレッドを回収し、回収失敗時は異常終了します。 */
static inline void cplat_internal_thread_join_or_abort(cplat_thread *thread)
{
    if (cplat_thread_join(thread, cplat_timespan_infinity()) != CPLAT_OK)
    {
        CPLAT_ABORT("スレッドを回収できません");
    }
}

#endif /* CPLAT_SYNC_INTERNAL_H */
