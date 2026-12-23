/**
 *******************************************************************************
 *  @file           wait_timer_windows.h
 *  @brief          Windows の高分解能タイマーで、時間幅とハンドルを同時に待つ内部 API を提供します。
 *
 *  Sleep() や、待機の関数に渡すミリ秒による時間切れは、OS の時計の刻み (既定で約 15.6 [ms]) の単位で遅れます。
 *  指定した時間で戻る待機は、本ヘッダーの関数で高分解能のタイマーを待ち、この遅れを避けます。
 *
 *  タイマーは、公開関数の 1 回の呼び出しにつき 1 つとし、待ち直しと再試行の間は使い回します。\n
 *  次の順に使います。
 *
 *  1. cplat_internal_wait_timer_init() で、タイマーを作らずに準備します。
 *  2. cplat_internal_wait_timer_wait() で待ちます。タイマーは、有限の時間を最初に待つ直前に作ります。
 *  3. 呼び出し側が期限を確かめ、期限より前なら、残り時間を指定して 2 に戻ります。
 *  4. cplat_internal_wait_timer_dispose() で、公開関数から戻る前に閉じます。
 *
 *  Windows でのみ必要なため、本ヘッダーは PLATFORM_WINDOWS でのみ内容を持ちます。\n
 *  libcplat と libcplat_ipc の両方から使うため、static inline 関数として提供します。
 *  libcplat の内部関数はエクスポートされず、libcplat_ipc からリンクできないためです。
 *
 *  @hideincludedbygraph
 *
 *******************************************************************************
 */

/*
 * このヘッダーは複数のソース ファイルから参照されるため、
 * @hideincludedbygraph によって "Included by" グラフを無効にする。
 */

#ifndef CPLAT_SYNC_WAIT_TIMER_WINDOWS_INTERNAL_H
#define CPLAT_SYNC_WAIT_TIMER_WINDOWS_INTERNAL_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_WINDOWS)

    #include <cplat/base/windows_sdk.h>
    #include <cplat/clock/timespan.h>
    #include <stdint.h>

    #define CPLAT_INTERNAL_WAIT_TIMER_UNITS_PER_SEC INT64_C(10000000) /**< タイマーの単位 (100 [ns]) / 秒。 */
    #define CPLAT_INTERNAL_WAIT_TIMER_NSEC_PER_UNIT INT64_C(100)      /**< ナノ秒 / タイマーの単位。 */

    /** 1 回に設定する時間の上限 [s]。単位の換算が int64_t に収まる値で、長い待機は待ち直しで続けます。 */
    #define CPLAT_INTERNAL_WAIT_TIMER_MAX_SEC ((int64_t)INT32_MAX)

    /** タイマーと同時に待てるハンドルの数の上限です。 */
    #define CPLAT_INTERNAL_WAIT_TIMER_MAX_HANDLES ((DWORD)(MAXIMUM_WAIT_OBJECTS - 1))

/** @brief 待機に使うタイマーです。 */
typedef struct cplat_internal_wait_timer
{
    HANDLE handle; /**< 高分解能のタイマー。作る前は NULL。 */
} cplat_internal_wait_timer;

/**
 *  @brief          タイマーを作らずに、待機の準備をします。
 *  @param[out]     timer 準備するタイマー。NULL を渡してはなりません。
 */
static inline void cplat_internal_wait_timer_init(cplat_internal_wait_timer *timer)
{
    timer->handle = NULL;
}

/**
 *  @brief          タイマーを閉じます。作っていない場合は何もしません。
 *  @param[in,out]  timer 対象のタイマー。NULL を渡してはなりません。
 *
 *  GetLastError() の値を変えることがあります。待機の失敗の値は、本関数より先に取得してください。
 */
static inline void cplat_internal_wait_timer_dispose(cplat_internal_wait_timer *timer)
{
    if (timer->handle != NULL)
    {
        (void)CloseHandle(timer->handle); /* 待機を終えた後の解放で、失敗を受けて取れる行動がない */
        timer->handle = NULL;
    }
}

/**
 *  @brief          時間幅を、タイマーに設定する相対時間へ変換します。
 *  @param[in]      remaining 0 より大きい有限の時間幅。NULL を渡してはなりません。
 *  @return         100 [ns] 単位に切り上げた、負の値の相対時間を返します。
 *
 *  指定した時間より早く戻らないよう、端数を切り上げます。
 */
static inline LARGE_INTEGER cplat_internal_wait_timer_due_time(const cplat_timespan *remaining)
{
    LARGE_INTEGER due_time;
    int64_t units;

    if (remaining->tv_sec >= CPLAT_INTERNAL_WAIT_TIMER_MAX_SEC)
    {
        units = CPLAT_INTERNAL_WAIT_TIMER_MAX_SEC * CPLAT_INTERNAL_WAIT_TIMER_UNITS_PER_SEC;
    }
    else
    {
        units = remaining->tv_sec * CPLAT_INTERNAL_WAIT_TIMER_UNITS_PER_SEC;
        units += (remaining->tv_nsec + CPLAT_INTERNAL_WAIT_TIMER_NSEC_PER_UNIT - 1) /
                 CPLAT_INTERNAL_WAIT_TIMER_NSEC_PER_UNIT;
    }

    due_time.QuadPart = -units;

    return due_time;
}

/**
 *  @brief          タイマーに残り時間を設定します。タイマーがなければ作ります。
 *  @param[in,out]  timer     対象のタイマー。NULL を渡してはなりません。
 *  @param[in]      remaining 0 より大きい有限の時間幅。NULL を渡してはなりません。
 *  @return         成功した場合は 1、失敗した場合は 0 を返します。失敗の値は GetLastError() で取得できます。
 *
 *  相対時間は低電力状態の時間を含まず、休止の時間を除いて数える cplat の期限と一致します。
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimer
 */
static inline int cplat_internal_wait_timer_arm(cplat_internal_wait_timer *timer, const cplat_timespan *remaining)
{
    const LARGE_INTEGER due_time = cplat_internal_wait_timer_due_time(remaining);

    if (timer->handle == NULL)
    {
        /* 名前のないタイマーで文字列が関与せず、cplat に CreateWaitableTimerExU もないため、*W を直接使う。 */
        timer->handle =
            CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_MODIFY_STATE | SYNCHRONIZE);
        if (timer->handle == NULL)
        {
            return 0;
        }
    }

    return (SetWaitableTimer(timer->handle, &due_time, 0, NULL, NULL, FALSE) != 0) ? 1 : 0;
}

/**
 *  @brief          ハンドルの通知と時間の経過を、同時に 1 回待ちます。
 *  @param[in,out]  timer       対象のタイマー。NULL を渡してはなりません。
 *  @param[in]      handles     待つハンドルの配列。重複は許可しません。@p count が 0 の場合は NULL 可。
 *  @param[in]      count       @p handles の要素数。@ref CPLAT_INTERNAL_WAIT_TIMER_MAX_HANDLES 以下です。
 *  @param[in]      remaining   待つ時間。無期限、または 0 以上の有限の時間幅。NULL を渡してはなりません。
 *  @param[in]      interval_ms 見回りの間隔 [ms]。見回らない場合は `INFINITE` です。
 *  @retval         WAIT_OBJECT_0+添字 @p handles のうち、通知された最小の添字です。
 *  @retval         WAIT_TIMEOUT       時間または見回りの間隔が過ぎました。
 *  @retval         WAIT_FAILED        タイマーの作成、設定、または待機に失敗しました。値は GetLastError() で取得できます。
 *
 *  タイマーは、有限で 0 より大きい時間を待つ場合だけ使います。
 *  無期限ではハンドルだけを待ち、0 では待たずにハンドルの状態を確かめます。\n
 *  タイマーをハンドルの後ろに置くため、通知と時間の経過が同時の場合は、通知を返します。\n
 *  `WAIT_TIMEOUT` を返しても、期限に達したとは限りません。呼び出し側が期限を確かめ、期限より前なら待ち直してください。
 *
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitformultipleobjects
 */
static inline DWORD cplat_internal_wait_timer_wait(cplat_internal_wait_timer *timer, const HANDLE *handles,
                                                   const DWORD count, const cplat_timespan *remaining,
                                                   const DWORD interval_ms)
{
    HANDLE wait_handles[MAXIMUM_WAIT_OBJECTS];
    DWORD wait_count;
    DWORD wait_ms = interval_ms;
    DWORD status;

    if (count > CPLAT_INTERNAL_WAIT_TIMER_MAX_HANDLES)
    {
        SetLastError(ERROR_INVALID_PARAMETER);
        return WAIT_FAILED;
    }

    for (wait_count = 0U; wait_count < count; wait_count++)
    {
        wait_handles[wait_count] = handles[wait_count];
    }

    if (cplat_timespan_is_zero(*remaining))
    {
        if (wait_count == 0U)
        {
            return WAIT_TIMEOUT;
        }

        wait_ms = 0U;
    }
    else if (!cplat_timespan_is_infinity(*remaining))
    {
        if (cplat_internal_wait_timer_arm(timer, remaining) == 0)
        {
            return WAIT_FAILED;
        }

        wait_handles[wait_count] = timer->handle;
        wait_count++;
    }

    status = WaitForMultipleObjects(wait_count, wait_handles, FALSE, wait_ms);

    /* 末尾に置いたタイマーの通知は、時間の経過として返す。 */
    if (status == WAIT_OBJECT_0 + count)
    {
        status = WAIT_TIMEOUT;
    }

    return status;
}

#endif /* PLATFORM_WINDOWS */

#endif /* CPLAT_SYNC_WAIT_TIMER_WINDOWS_INTERNAL_H */
