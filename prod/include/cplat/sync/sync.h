/**
 *******************************************************************************
 *  @file           sync.h
 *  @brief          スレッドと同期プリミティブを抽象化する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/04/20
 *  @version        2.0.0
 *
 *  OS ごとの差異を隠蔽し、プロセス内同期とプロセス横断可能な
 *  アプリケーション排他を共通の結果コードで提供します。
 *
 *  @details
 *  待機を伴う API (本ヘッダー、@ref process.h 、@ref socket.h ) は、次の設計原則に従います。
 *  - 待機関数は時間幅を受け取り、0 は即時確認、@ref cplat_timespan_infinity() は期限なし、
 *    0 以上の有限値は期限付き待機として扱います。有限の負値と不正表現は @ref CPLAT_ERR_INVALID_ARGUMENT です。
 *  - 戻り値の決め方: ローカル同期の無期限待機および状態通知・解放のうち、
 *    正常系で失敗を返す契約を持たない操作は @c void を返します。
 *    期限付き待機、およびプロセスやソケットなど外部資源を扱う待機は @c int の結果コードを返します。
 *  - 期限付き待機は、指定した時間より早く時間切れになりません。遅れの長さは、OS のスケジューリングによって変わります。
 *  - Windows では、次の待機に高分解能のタイマーを使い、OS の時計の刻み (既定で約 15.6 [ms]) に左右されずに戻ります。
 *    休止、期限付きのロック (プロセス内のミューテックスと、プロセス横断のロック)、スレッドとプロセスの終了待ち、
 *    登録したソケットの待機、有効なソケットがない場合の待機です。\n
 *    条件変数、プロセス内の読み書きロック、登録していないソケットの待機は、時間切れが OS の時計の刻みの分だけ
 *    遅れることがあります。
 *  - 期限付き待機の時間は、@ref cplat_monotonic_time_now と同じ単調時刻で数えます。
 *    OS が休止として時計を止めた時間を含めません。時計を止めない休止では、休止の時間も経過に含まれ、
 *    休止より短い待機は復帰の直後に終わります。どちらになるかは、機器、OS、休止の方式によります。
 *  - @c void の関数の異常時: @c NULL を渡した場合は何もせずに戻ります。
 *    OS がエラーを返した場合、または保持していない読み書きロックの解放など
 *    呼び出し側の不具合で排他状態を保てない場合は、続行せずプロセスを異常終了させます。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは多数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_SYNC_H
#define CPLAT_SYNC_H

#include <assert.h>
#include <stddef.h>
#include <stdint.h>

#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/cplat_export.h>
#include <cplat/sync/atomic.h>

/**
 *  @ingroup        CPLAT_SYNC
 *  @{
 */

/**
 *  @brief          ロック ファイルを所有者限定で作成し、開いたファイルが所有者限定であることを確かめる指定。
 *
 *  @ref cplat_interprocess_lock_open と @ref cplat_interprocess_rwlock_open の `flags` に指定します。\n
 *  新しく作成したファイルと、既存のファイルの両方を、開いた後に確かめます。\n
 *  確認を満たさないファイルは、権限を直さず、削除もしません。ほかのプロセスが使っている可能性があるためです。
 *
 *  @par            Linux
 *  モード 0600 で作成します。通常のファイルで、所有者が実効ユーザーであり、
 *  グループとその他のユーザーの権限がないことを確かめます。
 *
 *  @par            Windows
 *  所有者を実行ユーザーにし、実行ユーザー、Administrators、SYSTEM だけを許可する、継承しない DACL で作成します。
 *  所有者が実行ユーザーで、DACL が継承せず、許可の対象がこの 3 つだけであることを確かめます。\n
 *  スレッドが別のユーザーを偽装している間は、所有者を実行ユーザーに設定できないため、新しく作成できません。
 */
#define CPLAT_INTERPROCESS_LOCK_OWNER_ONLY 0x00000001U

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** @brief プロセス横断同期のバックエンド種別。 */
    typedef enum cplat_interprocess_sync_backend
    {
        CPLAT_INTERPROCESS_SYNC_BACKEND_LOCK_FILE = 1 /**< ロック ファイルを使用するバックエンド。 */
    } cplat_interprocess_sync_backend;
    static_assert(sizeof(cplat_interprocess_sync_backend) == sizeof(int),
                  "cplat_interprocess_sync_backend must be int-sized");

    typedef struct cplat_local_lock cplat_local_lock;                   /**< プロセス内ミューテックス。 */
    typedef struct cplat_condvar cplat_condvar;                         /**< プロセス内条件変数。 */
    typedef struct cplat_local_rwlock cplat_local_rwlock;               /**< プロセス内読み書きロック。 */
    typedef struct cplat_thread cplat_thread;                           /**< スレッド ハンドル。 */
    typedef struct cplat_interprocess_lock cplat_interprocess_lock;     /**< プロセス横断ミューテックス。 */
    typedef struct cplat_interprocess_rwlock cplat_interprocess_rwlock; /**< プロセス横断読み書きロック。 */

    /** @brief スレッド関数ポインター型。 */
    typedef void (*cplat_thread_fn)(void *);

    /** @brief call_once で 1 回だけ呼び出される関数ポインター型。 */
    typedef void (*cplat_once_fn)(void);

    /** @brief call_once 状態。静的領域では 0 初期化して用いる。 */
    typedef struct cplat_once_flag
    {
        cplat_atomic_i32 state; /**< 0=未実行、1=実行中、2=実行済み。cplat_call_once 以外から操作しないこと。 */
    } cplat_once_flag;

    /**
     *  @brief          プロセス内ミューテックスを生成します。
     *  @param[out]     mtx  生成したミューテックスの格納先。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_lock_create(cplat_local_lock **mtx);

    /**
     *  @brief          指定時間内にミューテックスをロックします。
     *  @param[in]      mtx      対象のミューテックス。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_BUSY 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  または OS の失敗に対応する結果コード (@ref CPLAT_ERR_UNKNOWN など) を返します。
     *                  @ref CPLAT_OK 以外では、ロックを取得していません。
     *
     *  @note           期限に達した時点でもロックを取得できれば、@ref CPLAT_OK を返します。
     *                  そのため、成功を返す時刻が期限より少し遅れる場合があります。
     *                  期限付きの待機では、1 [ms] と残り時間の短いほうの間隔で取得を試みます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_lock_lock(cplat_local_lock *mtx, cplat_timespan timeout);

    /**
     *  @brief          ミューテックスをロック解除します。
     *  @param[in]      mtx  対象のミューテックス。NULL を渡した場合は何もしません。
     *
     *  @attention      OS がロック解除に失敗した場合は、排他状態を保てないため
     *                  プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_local_lock_unlock(cplat_local_lock *mtx);

    /**
     *  @brief          ミューテックスを破棄します。
     *  @param[in]      mtx  破棄するミューテックス。NULL を渡した場合は何もしません。
     *
     *  @attention      Linux では、OS が破棄に失敗した場合 (ロックしたままの破棄など) は、使用中の領域を解放しないよう、
     *                  プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p mtx に対する操作は同時に実行できます。\n
     *  同一 @p mtx に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_local_lock_dispose(cplat_local_lock *mtx);

    /**
     *  @brief          条件変数を生成します。
     *  @param[out]     cv  生成した条件変数の格納先。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_condvar_create(cplat_condvar **cv);

    /**
     *  @brief          条件変数を指定時間待機します。待機中に @p mtx を解除し、通知後に再取得します。
     *  @param[in]      cv       対象の条件変数。NULL を渡してはなりません。
     *  @param[in]      mtx      待機中に解除するミューテックス。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、または @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @note           Windows では、時間切れが OS の時計の刻み (既定で約 15.6 [ms]) の分だけ遅れることがあります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_condvar_wait(cplat_condvar *cv, cplat_local_lock *mtx, cplat_timespan timeout);

    /**
     *  @brief          待機中のスレッドを 1 つ起床させます。
     *  @param[in]      cv  対象の条件変数。NULL を渡した場合は何もしません。
     *
     *  @attention      OS が通知に失敗した場合は、同期状態を保てないため
     *                  プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_condvar_signal(cplat_condvar *cv);

    /**
     *  @brief          待機中のすべてのスレッドを起床させます。
     *  @param[in]      cv  対象の条件変数。NULL を渡した場合は何もしません。
     *
     *  @attention      OS が通知に失敗した場合は、同期状態を保てないため
     *                  プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_condvar_broadcast(cplat_condvar *cv);

    /**
     *  @brief          条件変数を破棄します。
     *  @param[in]      cv  破棄する条件変数。NULL を渡した場合は何もしません。
     *
     *  @attention      Linux では、OS が破棄に失敗した場合 (ロックしたままの破棄など) は、使用中の領域を解放しないよう、
     *                  プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p cv に対する操作は同時に実行できます。\n
     *  同一 @p cv に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_condvar_dispose(cplat_condvar *cv);

    /**
     *  @brief          プロセス内読み書きロックを生成します。
     *  @param[out]     rwlock  生成した読み書きロックの格納先。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_rwlock_create(cplat_local_rwlock **rwlock);

    /**
     *  @brief          指定時間内に共有 (読み取り) ロックを取得します。
     *  @param[in]      rwlock   対象の読み書きロック。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_BUSY 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、または @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @note           Windows では、時間切れが OS の時計の刻み (既定で約 15.6 [ms]) の分だけ遅れることがあります。
     *
     *  @attention      読み書きロックの状態を守る内部の同期に失敗した場合は、排他を保てないため、プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_rwlock_lock_shared(cplat_local_rwlock *rwlock, cplat_timespan timeout);

    /**
     *  @brief          指定時間内に排他 (書き込み) ロックを取得します。
     *  @param[in]      rwlock   対象の読み書きロック。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_BUSY 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、または @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @note           Windows では、時間切れが OS の時計の刻み (既定で約 15.6 [ms]) の分だけ遅れることがあります。
     *
     *  @attention      読み書きロックの状態を守る内部の同期に失敗した場合は、排他を保てないため、プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_local_rwlock_lock_exclusive(cplat_local_rwlock *rwlock, cplat_timespan timeout);

    /**
     *  @brief          共有 (読み取り) ロックを解放します。
     *  @param[in]      rwlock  対象の読み書きロック。NULL を渡した場合は何もしません。
     *
     *  @attention      共有ロックを保持していない状態で呼び出した場合、または内部の同期に失敗した場合は、
     *                  排他を保てないため、プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_local_rwlock_unlock_shared(cplat_local_rwlock *rwlock);

    /**
     *  @brief          排他 (書き込み) ロックを解放します。
     *  @param[in]      rwlock  対象の読み書きロック。NULL を渡した場合は何もしません。
     *
     *  @attention      排他ロックを保持していない状態で呼び出した場合、または内部の同期に失敗した場合は、
     *                  排他を保てないため、プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_local_rwlock_unlock_exclusive(cplat_local_rwlock *rwlock);

    /**
     *  @brief          読み書きロックを破棄します。
     *  @param[in]      rwlock  破棄する読み書きロック。NULL を渡した場合は何もしません。
     *
     *  @attention      Linux では、OS が破棄に失敗した場合 (ロックしたままの破棄など) は、使用中の領域を解放しないよう、
     *                  プロセスを異常終了させます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p rwlock に対する操作は同時に実行できます。\n
     *  同一 @p rwlock に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_local_rwlock_dispose(cplat_local_rwlock *rwlock);

    /**
     *  @brief          スレッドを生成して起動します。
     *  @param[out]     thread  生成したスレッド ハンドルの格納先。NULL を渡してはなりません。
     *  @param[in]      func    スレッド関数。NULL を渡してはなりません。
     *  @param[in]      arg     @p func に渡す引数。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_thread_create(cplat_thread **thread, cplat_thread_fn func, void *arg);

    /**
     *  @brief          スレッドを生成して起動し、スレッドが自分のライブラリへの参照を保持します。
     *  @param[out]     thread  生成したスレッド ハンドルの格納先。NULL を渡してはなりません。
     *  @param[in]      func    スレッド関数。NULL を渡してはなりません。
     *  @param[in]      arg     @p func に渡す引数。NULL 可。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  @details        スレッドが実行するコードを含むライブラリへの参照を保持し、スレッドの終了時に解放します。\n
     *                  利用者がスレッドの終了前にライブラリをアンロードしても、スレッドの実行は継続します。
     *
     *  @par            プラットフォーム差
     *  Windows では `GetModuleHandleExW` でライブラリ参照を取得し、スレッドの終了時に
     *  `FreeLibraryAndExitThread` で参照を解放します。\n
     *  Linux では `dlopen` に `RTLD_NOLOAD` と `RTLD_NODELETE` を指定し、ライブラリをアンロードの対象から外します。
     *  利用者が `dlclose` を呼んでも、プロセスの終了までライブラリはメモリに残ります。
     *  @p func が実行ファイル本体にある場合は、本体がアンロードされないため、参照を保持せずに成功します。\n
     *  参照を保持するライブラリは、@p func を含むライブラリです。
     *  @p func が戻った後、スレッドの終了までの処理は cplat の中で行います。
     *  @ref cplat_thread_join と @ref cplat_thread_detach は、@ref cplat_thread_create と同じく使えます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     *
     *  @see            cplat_thread_create
     */
    CPLAT_EXPORT int CPLAT_API cplat_thread_create_holding_module(cplat_thread **thread, cplat_thread_fn func,
                                                                  void *arg);

    /**
     *  @brief          指定時間内にスレッドの終了を待機し、終了後にハンドルを解放します。
     *  @param[in]      thread   対象のスレッド ハンドル。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         終了した場合は @ref CPLAT_OK を返します。タイムアウト時はハンドルを維持して
     *                  @ref CPLAT_ERR_TIMEOUT を返します。ほかに @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_OUT_OF_RANGE 、または OS の失敗に対応する結果コード
     *                  (@ref CPLAT_ERR_UNKNOWN など) を返します。@ref CPLAT_OK 以外ではハンドルを維持するため、
     *                  もう一度待機できます。
     *
     *  @note           期限に達した時点でもスレッドが終了していれば、@ref CPLAT_OK を返します。
     *                  そのため、成功を返す時刻が期限より少し遅れる場合があります。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p thread に対する操作は同時に実行できます。\n
     *  同一 @p thread に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_thread_join(cplat_thread *thread, cplat_timespan timeout);

    /**
     *  @brief          スレッドを切り離します。切り離し後はリソースを自動解放します。
     *  @param[in]      thread  切り離すスレッド ハンドル。NULL を渡した場合は何もしません。
     *
     *  切り離しに失敗しても、失敗は通知しません。呼び出し側に、失敗を受けて取れる手段がないためです。
     *  失敗は、すでに切り離しまたは join をしたハンドルに限られます。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p thread に対する操作は同時に実行できます。\n
     *  同一 @p thread に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_thread_detach(cplat_thread *thread);

    /**
     *  @brief          現在のスレッドの実行権を手放し、実行可能な他のスレッドへ CPU を譲ります。
     *
     *  @details        Linux では sched_yield()、Windows では SwitchToThread() を呼び出します。\n
     *                  実行可能な他のスレッドがない場合は、待機せずに即時リターンします。\n
     *                  他のスレッドへ切り替わること、および切り替わった後に戻るまでの時間は保証しません。
     *
     *  @note           Windows では、切り替え先を現在のプロセッサで実行可能なスレッドに限ります。\n
     *                  Linux では、通常のスケジューリング ポリシー (SCHED_OTHER) における譲渡の強さを
     *                  カーネルのスケジューラーが決めます。\n
     *                  他のスレッドの処理完了を待つ場合は、本関数の繰り返しではなく、条件変数または
     *                  cplat_sleep() による待機を使用してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_thread_yield(void);

    /**
     *  @brief          識別子でプロセス横断ミューテックスを開きます (存在しない場合は生成)。
     *  @param[in]      identity  ロックを識別する名前文字列。ロック ファイルのパスとして使用します。
     *                            NULL および空文字列を渡してはなりません。
     *  @param[in]      flags     0 または @ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY 。
     *  @param[out]     lock      生成したロック ハンドルの格納先。NULL を渡してはなりません。
     *                            失敗した場合は書き換えません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  @ref CPLAT_ERR_UNSUPPORTED 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。\n
     *                  @p identity が NULL または空文字列の場合、@p lock が NULL の場合、
     *                  @p flags に定義していないビットがある場合は、
     *                  ファイルを開かずに @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *                  @ref CPLAT_ERR_PERMISSION_DENIED と @ref CPLAT_ERR_UNSUPPORTED は、
     *                  @ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定した場合だけ返します。
     *                  ファイルへのアクセスが拒否された場合と、ファイルが所有者限定でない場合は
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、ファイル システムが所有者または権限を保持できない場合は
     *                  @ref CPLAT_ERR_UNSUPPORTED です。
     *
     *  `identity` はファイル パスになります。ファイルが存在しない場合は、その位置に作成します。
     *  同じロックに参加するプロセスが開いている間は、このファイルを削除または名前変更しないでください。
     *
     *  @p flags が 0 の場合は、OS の既定の権限 (Linux では umask を適用した 0666、Windows では親ディレクトリから
     *  継承する ACL) で作成し、権限を確かめません。\n
     *  ロックで守る対象を所有者限定で作成している場合は、@ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定してください。
     *  指定しない場合、ほかのユーザーがロックを取得し続けて、処理を止められることがあります。
     *
     *  @note           Linux で umask が所有者の読み書きを禁止している場合、作成の直後のわずかな間に開いたプロセスは
     *                  @ref CPLAT_ERR_PERMISSION_DENIED になることがあります。作成したプロセスが、作成に続けて
     *                  権限を 0600 にそろえるため、開き直すと成功します。
     *
     *  @note           所有者または権限を保持できないファイル システムでは、最初に作成した呼び出しが
     *                  @ref CPLAT_ERR_UNSUPPORTED になり、ファイルが残ります。Linux では、2 回目以降の呼び出しは、
     *                  既存のファイルが所有者限定でないため @ref CPLAT_ERR_PERMISSION_DENIED になります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_open(const char *identity, unsigned int flags,
                                                            cplat_interprocess_lock **lock);

    /**
     *  @brief          エクスポートされたディスクリプタからプロセス横断ミューテックスをインポートします。
     *  @param[in]      descriptor       インポートするディスクリプタ データ。NULL を渡してはなりません。
     *  @param[in]      descriptor_size  @p descriptor のサイズ [byte]。
     *  @param[out]     lock             インポートしたロック ハンドルの格納先。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_CORRUPT_DESCRIPTOR 、
     *                  @ref CPLAT_ERR_VERSION_MISMATCH 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  @ref CPLAT_ERR_UNSUPPORTED 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  エクスポート元のロックを開いたときの `flags` で、ロック ファイルを開きます。\n
     *  @ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して開いたロックは、インポートでも同じ確認を行い、
     *  満たさない場合は開きません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_import_descriptor(const void *descriptor, size_t descriptor_size,
                                                                         cplat_interprocess_lock **lock);

    /**
     *  @brief          プロセス横断ミューテックスをディスクリプタにエクスポートします (プロセス間受け渡し用)。
     *  @param[in]      lock             エクスポートするロック。NULL を渡してはなりません。
     *  @param[out]     descriptor       エクスポート先バッファー。NULL の場合はサイズのみ取得します。
     *  @param[in,out]  descriptor_size  入力: @p descriptor のサイズ。出力: 必要サイズ。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_export_descriptor(const cplat_interprocess_lock *lock,
                                                                         void *descriptor, size_t *descriptor_size);

    /**
     *  @brief          指定時間内にプロセス横断ミューテックスをロックします。
     *  @param[in]      lock     対象のロック。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_BUSY 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  または OS の失敗に対応する結果コード (@ref CPLAT_ERR_UNKNOWN など) を返します。
     *                  @ref CPLAT_OK 以外では、ロックを取得していません。
     *
     *  @note           期限に達した時点でもロックを取得できれば、@ref CPLAT_OK を返します。
     *                  そのため、成功を返す時刻が期限より少し遅れる場合があります。
     *                  期限付きの待機では、1 [ms] と残り時間の短いほうの間隔で取得を試みます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_lock(cplat_interprocess_lock *lock, cplat_timespan timeout);

    /**
     *  @brief          プロセス横断ミューテックスをロック解除します。
     *  @param[in]      lock  対象のロック。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  または @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_unlock(cplat_interprocess_lock *lock);

    /**
     *  @brief          プロセス横断ミューテックスを破棄します。
     *  @param[in]      lock  破棄するロック。NULL を渡した場合は何もしません。
     *
     *  破棄の途中の失敗は通知しません。呼び出し側に、失敗を受けて取れる手段がないためです。
     *  ロックを保持したまま呼んだ場合は、破棄の中で解除します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p lock に対する操作は同時に実行できます。\n
     *  同一 @p lock に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_interprocess_lock_dispose(cplat_interprocess_lock *lock);

    /**
     *  @brief          識別子でプロセス横断読み書きロックを開きます (存在しない場合は生成)。
     *  @param[in]      identity  ロックを識別する名前文字列。ロック ファイルのパスとして使用します。
     *                            NULL および空文字列を渡してはなりません。
     *  @param[in]      flags     0 または @ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY 。
     *  @param[out]     lock      生成したロック ハンドルの格納先。NULL を渡してはなりません。
     *                            失敗した場合は書き換えません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  @ref CPLAT_ERR_UNSUPPORTED 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。\n
     *                  @p identity が NULL または空文字列の場合、@p lock が NULL の場合、
     *                  @p flags に定義していないビットがある場合は、
     *                  ファイルを開かずに @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *                  @ref CPLAT_ERR_PERMISSION_DENIED と @ref CPLAT_ERR_UNSUPPORTED は、
     *                  @ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定した場合だけ返します。
     *                  ファイルへのアクセスが拒否された場合と、ファイルが所有者限定でない場合は
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、ファイル システムが所有者または権限を保持できない場合は
     *                  @ref CPLAT_ERR_UNSUPPORTED です。
     *
     *  `identity` はファイル パスになります。ファイルが存在しない場合は、その位置に作成します。
     *  同じロックに参加するプロセスが開いている間は、このファイルを削除または名前変更しないでください。
     *
     *  @p flags が 0 の場合は、OS の既定の権限 (Linux では umask を適用した 0666、Windows では親ディレクトリから
     *  継承する ACL) で作成し、権限を確かめません。\n
     *  ロックで守る対象を所有者限定で作成している場合は、@ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定してください。
     *  指定しない場合、ほかのユーザーがロックを取得し続けて、処理を止められることがあります。
     *
     *  @note           Linux で umask が所有者の読み書きを禁止している場合、作成の直後のわずかな間に開いたプロセスは
     *                  @ref CPLAT_ERR_PERMISSION_DENIED になることがあります。作成したプロセスが、作成に続けて
     *                  権限を 0600 にそろえるため、開き直すと成功します。
     *
     *  @note           所有者または権限を保持できないファイル システムでは、最初に作成した呼び出しが
     *                  @ref CPLAT_ERR_UNSUPPORTED になり、ファイルが残ります。Linux では、2 回目以降の呼び出しは、
     *                  既存のファイルが所有者限定でないため @ref CPLAT_ERR_PERMISSION_DENIED になります。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_open(const char *identity, unsigned int flags,
                                                              cplat_interprocess_rwlock **lock);

    /**
     *  @brief          エクスポートされたディスクリプタからプロセス横断読み書きロックをインポートします。
     *  @param[in]      descriptor       インポートするディスクリプタ データ。NULL を渡してはなりません。
     *  @param[in]      descriptor_size  @p descriptor のサイズ [byte]。
     *  @param[out]     lock             インポートしたロック ハンドルの格納先。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_CORRUPT_DESCRIPTOR 、
     *                  @ref CPLAT_ERR_VERSION_MISMATCH 、@ref CPLAT_ERR_PERMISSION_DENIED 、
     *                  @ref CPLAT_ERR_UNSUPPORTED 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  エクスポート元のロックを開いたときの `flags` で、ロック ファイルを開きます。\n
     *  @ref CPLAT_INTERPROCESS_LOCK_OWNER_ONLY を指定して開いたロックは、インポートでも同じ確認を行い、
     *  満たさない場合は開きません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_import_descriptor(const void *descriptor,
                                                                           size_t descriptor_size,
                                                                           cplat_interprocess_rwlock **lock);

    /**
     *  @brief          プロセス横断読み書きロックをディスクリプタにエクスポートします (プロセス間受け渡し用)。
     *  @param[in]      lock             エクスポートするロック。NULL を渡してはなりません。
     *  @param[out]     descriptor       エクスポート先バッファー。NULL の場合はサイズのみ取得します。
     *  @param[in,out]  descriptor_size  入力: @p descriptor のサイズ。出力: 必要サイズ。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_BUFFER_TOO_SMALL のいずれかを返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_export_descriptor(const cplat_interprocess_rwlock *lock,
                                                                           void *descriptor, size_t *descriptor_size);

    /**
     *  @brief          指定時間内にプロセス横断共有 (読み取り) ロックを取得します。
     *  @param[in]      lock     対象のロック。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_BUSY 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  または OS の失敗に対応する結果コード (@ref CPLAT_ERR_UNKNOWN など) を返します。
     *                  @ref CPLAT_OK 以外では、ロックを取得していません。
     *
     *  @note           期限に達した時点でもロックを取得できれば、@ref CPLAT_OK を返します。
     *                  そのため、成功を返す時刻が期限より少し遅れる場合があります。
     *                  期限付きの待機では、1 [ms] と残り時間の短いほうの間隔で取得を試みます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_lock_shared(cplat_interprocess_rwlock *lock,
                                                                     cplat_timespan timeout);

    /**
     *  @brief          指定時間内にプロセス横断排他 (書き込み) ロックを取得します。
     *  @param[in]      lock     対象のロック。NULL を渡してはなりません。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_TIMEOUT 、@ref CPLAT_ERR_BUSY 、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  または OS の失敗に対応する結果コード (@ref CPLAT_ERR_UNKNOWN など) を返します。
     *                  @ref CPLAT_OK 以外では、ロックを取得していません。
     *
     *  @note           期限に達した時点でもロックを取得できれば、@ref CPLAT_OK を返します。
     *                  そのため、成功を返す時刻が期限より少し遅れる場合があります。
     *                  期限付きの待機では、1 [ms] と残り時間の短いほうの間隔で取得を試みます。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_lock_exclusive(cplat_interprocess_rwlock *lock,
                                                                        cplat_timespan timeout);

    /**
     *  @brief          プロセス横断読み書きロックを解放します。
     *  @param[in]      lock  対象のロック。NULL を渡してはなりません。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  または @ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_unlock(cplat_interprocess_rwlock *lock);

    /**
     *  @brief          プロセス横断読み書きロックを破棄します。
     *  @param[in]      lock  破棄するロック。NULL を渡した場合は何もしません。
     *
     *  破棄の途中の失敗は通知しません。呼び出し側に、失敗を受けて取れる手段がないためです。
     *  ロックを保持したまま呼んだ場合は、破棄の中で解除します。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  異なる @p lock に対する操作は同時に実行できます。\n
     *  同一 @p lock に対する操作は、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT void CPLAT_API cplat_interprocess_rwlock_dispose(cplat_interprocess_rwlock *lock);

    /**
     *  @brief          @p func をプロセス内で 1 回だけ呼び出します。
     *  @param[in]      flag  呼び出し状態を管理するフラグ。静的領域で 0 初期化して使用してください。
     *                        NULL を渡した場合は何もしません。
     *  @param[in]      func  1 回だけ実行する関数。NULL を渡した場合は何もしません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_call_once(cplat_once_flag *flag, cplat_once_fn func);

    /**
     *  @brief          指定時間だけ現在のスレッドをスリープします。
     *  @param[in]      duration  0 以上の有限待機時間、または無期限。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_RANGE 、
     *                  または OS 待機の結果コードを返します。
     *
     *  @note           0 は OS 待機を行わず成功します。Linux では、シグナルによって待機が中断された場合も
     *                  同じ単調期限まで待機を続けます。
     *
     *  @note           OS の待機に失敗した場合は、指定した時間が過ぎる前にエラーを返します。
     *                  Windows では、OS がタイマーを作れない場合に失敗します。\n
     *                  本関数で間隔を空けて繰り返すループでは、失敗した場合も CPU を占有し続けないよう、戻り値を確かめ、
     *                  @ref cplat_thread_yield を呼ぶか、ループを終えてください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_sleep(cplat_timespan duration);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_SYNC_H */
