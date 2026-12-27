/**
 *******************************************************************************
 *  @file           process_priority.c
 *  @brief          自プロセスの優先度の設定と取得を、両 OS に共通の値で実装します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/27
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#include <cplat/runtime/process_priority.h>
#include <cplat/base/error_internal.h>
#include <cplat/runtime/process_priority_internal.h>

#include <errno.h>

#if defined(PLATFORM_LINUX)
    #include <cplat/crt/stdlib.h>
    #include <dirent.h>
    #include <stdlib.h>
    #include <string.h>
    #include <unistd.h>
#elif defined(PLATFORM_WINDOWS)
    #include <cplat/base/windows_sdk.h>
#endif /* PLATFORM_ */

/* リアルタイムの値から静的優先度を引いた差。101 が静的優先度 1 に当たる。 */
#define PROCESS_PRIORITY_REALTIME_BASE 100

#if defined(PLATFORM_LINUX)
    /* 自プロセスのスレッドの一覧。ディレクトリの名前がスレッド ID である。 */
    #define PROCESS_PRIORITY_TASK_DIRECTORY "/proc/self/task"

    /* スレッドの一覧を調べ直す最大の回数。 */
    #define PROCESS_PRIORITY_MAX_SCAN_COUNT 10

    /* 記録の領域を初めて確保するときの要素数。 */
    #define PROCESS_PRIORITY_INITIAL_CAPACITY 16U

/* 優先度を変えたスレッドと、変える前の値。 */
struct changed_thread
{
    pid_t thread_id;
    int pad; /* 明示的アラインメント */
    cplat_internal_sched_attr original;
};

/* 優先度を変えたスレッドの記録。 */
struct changed_thread_list
{
    struct changed_thread *items;
    size_t count;
    size_t capacity;
};

/* 1 回の一覧の走査で変えるスレッドの種類。 */
enum change_phase
{
    CHANGE_PHASE_RAISE = 0,  /* 優先度を上げるスレッド */
    CHANGE_PHASE_SWITCH = 1, /* 優先度を上げずに、方式を切り替えるスレッド */
    CHANGE_PHASE_LOWER = 2   /* 残りの、同じ方式のまま優先度を下げるスレッド */
};

    /* 1 回の一覧で行う段階の数。 */
    #define PROCESS_PRIORITY_CHANGE_PHASE_COUNT 3

static int set_all_threads(int priority, struct changed_thread_list *changed, cplat_error *detail_out);
static int scan_threads(int priority, enum change_phase phase, struct changed_thread_list *changed,
                        size_t *changed_count_out, cplat_error *detail_out);
static int change_thread(pid_t thread_id, int priority, enum change_phase phase, struct changed_thread_list *changed,
                         size_t *changed_count_out, cplat_error *detail_out);
static int append_changed_thread(struct changed_thread_list *changed, pid_t thread_id,
                                 const cplat_internal_sched_attr *original);
static void restore_changed_threads(struct changed_thread_list *changed);
static enum change_phase select_change_phase(const cplat_internal_sched_attr *current,
                                             const cplat_internal_sched_attr *desired, int priority);
static int is_same_priority(const cplat_internal_sched_attr *current, const cplat_internal_sched_attr *desired);
static int priority_from_sched_attr(const cplat_internal_sched_attr *attr);
#elif defined(PLATFORM_WINDOWS)
static int priority_from_windows_class(DWORD priority_class);
#endif /* PLATFORM_ */

/* Doxygen コメントは、宣言に記載 */

int cplat_process_set_priority(const int priority, cplat_error *detail_out)
{
    if (cplat_internal_process_priority_is_valid(priority) == 0)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    {
        struct changed_thread_list changed = {NULL, 0U, 0U};
        const int ret = set_all_threads(priority, &changed, detail_out);

        cplat_free(changed.items);

        return ret;
    }
#elif defined(PLATFORM_WINDOWS)
    {
        const HANDLE process = GetCurrentProcess();
        const DWORD desired_class = (DWORD)cplat_internal_process_priority_to_windows_class(priority);
        const DWORD previous_class = GetPriorityClass(process);
        DWORD current_class;

        if (previous_class == 0U || !SetPriorityClass(process, desired_class))
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        current_class = GetPriorityClass(process);
        if (current_class == 0U)
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        if (current_class != desired_class)
        {
            /* 失敗を返す経路の復元であり、復元できなくても返す結果は変わらないため、戻り値は明示的に破棄する。 */
            (void)SetPriorityClass(process, previous_class);

            return cplat_internal_error_report_windows_error(
                detail_out, cplat_internal_process_priority_mismatch_error(desired_class));
        }

        return cplat_internal_error_report_success(detail_out);
    }
#endif /* PLATFORM_ */
}

/* Doxygen コメントは、宣言に記載 */

int cplat_process_get_priority(int *priority_out, cplat_error *detail_out)
{
    if (priority_out == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, EINVAL);
    }

#if defined(PLATFORM_LINUX)
    {
        cplat_internal_sched_attr attr = {0};

        /* メイン スレッドの ID は、プロセス ID と同じである。 */
        if (cplat_internal_sched_getattr(getpid(), &attr, CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION0) != 0)
        {
            return cplat_internal_error_report_errno(detail_out, errno);
        }

        *priority_out = priority_from_sched_attr(&attr);
    }
#elif defined(PLATFORM_WINDOWS)
    {
        const DWORD priority_class = GetPriorityClass(GetCurrentProcess());
        int priority;

        if (priority_class == 0U)
        {
            return cplat_internal_error_report_windows_error(detail_out, GetLastError());
        }

        priority = priority_from_windows_class(priority_class);
        if (priority == CPLAT_PROCESS_PRIORITY_DEFAULT)
        {
            return cplat_internal_error_report_windows_error(detail_out, ERROR_INVALID_DATA);
        }

        *priority_out = priority;
    }
#endif /* PLATFORM_ */

    return cplat_internal_error_report_success(detail_out);
}

/* Doxygen コメントは、宣言に記載 */

int cplat_internal_process_priority_is_valid(const int priority)
{
    return (priority >= CPLAT_PROCESS_PRIORITY_IDLE && priority <= CPLAT_PROCESS_PRIORITY_MAX) ||
           (priority >= CPLAT_PROCESS_PRIORITY_REALTIME && priority <= CPLAT_PROCESS_PRIORITY_REALTIME_MAX);
}

#if defined(PLATFORM_LINUX)
/* Doxygen コメントは、宣言に記載 */

void cplat_internal_process_priority_to_sched_attr(const int priority, cplat_internal_sched_attr *attr_out)
{
    const cplat_internal_sched_attr zero_attr = {0};

    *attr_out = zero_attr;
    attr_out->size = CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION0;

    if (priority >= CPLAT_PROCESS_PRIORITY_REALTIME)
    {
        attr_out->sched_policy = (uint32_t)SCHED_RR;
        attr_out->sched_priority = (uint32_t)(priority - PROCESS_PRIORITY_REALTIME_BASE);
        return;
    }

    attr_out->sched_policy = (uint32_t)SCHED_OTHER;
    attr_out->sched_nice = CPLAT_PROCESS_PRIORITY_NORMAL - priority;
}
#elif defined(PLATFORM_WINDOWS)
/* Doxygen コメントは、宣言に記載 */

unsigned long cplat_internal_process_priority_to_windows_class(const int priority)
{
    if (priority >= CPLAT_PROCESS_PRIORITY_REALTIME)
    {
        return REALTIME_PRIORITY_CLASS;
    }

    if (priority > CPLAT_PROCESS_PRIORITY_ABOVE_NORMAL)
    {
        return HIGH_PRIORITY_CLASS;
    }

    if (priority > CPLAT_PROCESS_PRIORITY_NORMAL)
    {
        return ABOVE_NORMAL_PRIORITY_CLASS;
    }

    if (priority > CPLAT_PROCESS_PRIORITY_BELOW_NORMAL)
    {
        return NORMAL_PRIORITY_CLASS;
    }

    if (priority > CPLAT_PROCESS_PRIORITY_IDLE)
    {
        return BELOW_NORMAL_PRIORITY_CLASS;
    }

    return IDLE_PRIORITY_CLASS;
}

/* Doxygen コメントは、宣言に記載 */

unsigned long cplat_internal_process_priority_mismatch_error(const unsigned long priority_class)
{
    return (priority_class == REALTIME_PRIORITY_CLASS) ? ERROR_PRIVILEGE_NOT_HELD : ERROR_ACCESS_DENIED;
}
#endif /* PLATFORM_ */

#if defined(PLATFORM_LINUX)
/*
 * 自プロセスの全スレッドの優先度を設定する。変えたスレッドは changed に記録する。
 *
 * Linux の優先度は、スレッドごとの値である。権限の不足で失敗しやすい変更から順に、上げる、方式を切り替える、
 * 下げる、の順で行い、失敗したら元に戻す。一般ユーザーは、下げた優先度と、リアルタイムから変えた方式を、
 * 元に戻せないことがあるためである。
 * 途中で作られたスレッドは、作成元の値を引き継ぐ。変えるスレッドがなくなるまで、一覧を調べ直す。
 * see: https://man7.org/linux/man-pages/man7/sched.7.html
 * see: https://man7.org/linux/man-pages/man5/proc_pid_task.5.html
 */
static int set_all_threads(const int priority, struct changed_thread_list *changed, cplat_error *detail_out)
{
    int scan;

    for (scan = 0; scan < PROCESS_PRIORITY_MAX_SCAN_COUNT; scan++)
    {
        size_t changed_count = 0U;
        int ret = CPLAT_OK;
        int phase;

        for (phase = 0; phase < PROCESS_PRIORITY_CHANGE_PHASE_COUNT && ret == CPLAT_OK; phase++)
        {
            ret = scan_threads(priority, (enum change_phase)phase, changed, &changed_count, detail_out);
        }

        if (ret != CPLAT_OK)
        {
            restore_changed_threads(changed);
            return ret;
        }

        if (changed_count == 0U)
        {
            return cplat_internal_error_report_success(detail_out);
        }
    }

    return cplat_internal_error_report_errno(detail_out, EBUSY);
}

/*
 * スレッドの一覧を 1 回走査し、phase に当たるスレッドの優先度を変える。変えた数を *changed_count_out に加える。
 * 失敗した場合は、そこで走査をやめて結果コードを返し、詳細を記録する。
 */
static int scan_threads(const int priority, const enum change_phase phase, struct changed_thread_list *changed,
                        size_t *changed_count_out, cplat_error *detail_out)
{
    DIR *directory;
    int ret = CPLAT_OK;

    directory = opendir(PROCESS_PRIORITY_TASK_DIRECTORY);
    if (directory == NULL)
    {
        return cplat_internal_error_report_errno(detail_out, errno);
    }

    while (ret == CPLAT_OK)
    {
        const struct dirent *entry;
        char *end = NULL;
        long thread_id;

        /*
         * readdir() は、終わりと失敗のどちらでも NULL を返し、失敗の場合だけ errno を変える。
         * see: https://man7.org/linux/man-pages/man3/readdir.3.html
         */
        errno = 0;
        entry = readdir(directory);
        if (entry == NULL)
        {
            if (errno != 0)
            {
                ret = cplat_internal_error_report_errno(detail_out, errno);
            }

            break;
        }

        /* `.` と `..` は、スレッド ID ではない。 */
        thread_id = strtol(entry->d_name, &end, 10);
        if (thread_id <= 0L || *end != '\0')
        {
            continue;
        }

        ret = change_thread((pid_t)thread_id, priority, phase, changed, changed_count_out, detail_out);
    }

    (void)closedir(directory); /* 読み取り用の解放であり、失敗しても結果が変わらないため、戻り値は明示的に破棄する */

    return ret;
}

/*
 * phase に当たる場合に、1 つのスレッドの優先度を変える。途中で終了したスレッドは無視する。
 */
static int change_thread(const pid_t thread_id, const int priority, const enum change_phase phase,
                         struct changed_thread_list *changed, size_t *changed_count_out, cplat_error *detail_out)
{
    cplat_internal_sched_attr current = {0};
    cplat_internal_sched_attr desired;

    if (cplat_internal_sched_getattr(thread_id, &current, CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION0) != 0)
    {
        return (errno == ESRCH) ? CPLAT_OK : cplat_internal_error_report_errno(detail_out, errno);
    }

    cplat_internal_process_priority_to_sched_attr(priority, &desired);

    if (is_same_priority(&current, &desired) != 0 || select_change_phase(&current, &desired, priority) != phase)
    {
        return CPLAT_OK;
    }

    /* 一般ユーザーは SCHED_RESET_ON_FORK を外せないため、元の設定を残す。 */
    desired.sched_flags = current.sched_flags & CPLAT_INTERNAL_SCHED_FLAG_RESET_ON_FORK;

    /* 元に戻せなくなることを防ぐため、変える前に記録する。 */
    current.size = CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION0;

    if (append_changed_thread(changed, thread_id, &current) != 0)
    {
        return cplat_internal_error_report_errno(detail_out, ENOMEM);
    }

    if (cplat_internal_sched_setattr(thread_id, &desired) != 0)
    {
        const int errno_value = errno;

        changed->count--;

        return (errno_value == ESRCH) ? CPLAT_OK : cplat_internal_error_report_errno(detail_out, errno_value);
    }

    (*changed_count_out)++;

    return CPLAT_OK;
}

/*
 * 優先度を変えるスレッドを記録に加える。成功した場合は 0、領域を確保できない場合は -1 を返す。
 */
static int append_changed_thread(struct changed_thread_list *changed, const pid_t thread_id,
                                 const cplat_internal_sched_attr *original)
{
    if (changed->count == changed->capacity)
    {
        const size_t capacity =
            (changed->capacity == 0U) ? PROCESS_PRIORITY_INITIAL_CAPACITY : (changed->capacity * 2U);
        struct changed_thread *items = (struct changed_thread *)cplat_calloc(capacity, sizeof(*items));

        if (items == NULL)
        {
            return -1;
        }

        if (changed->count > 0U)
        {
            memcpy(items, changed->items, changed->count * sizeof(*items));
        }

        cplat_free(changed->items);
        changed->items = items;
        changed->capacity = capacity;
    }

    changed->items[changed->count].thread_id = thread_id;
    changed->items[changed->count].original = *original;
    changed->count++;

    return 0;
}

/*
 * 記録したスレッドの優先度を、新しい記録から順に、変える前の値へ戻す。
 */
static void restore_changed_threads(struct changed_thread_list *changed)
{
    while (changed->count > 0U)
    {
        struct changed_thread *item;

        changed->count--;
        item = &changed->items[changed->count];

        /* 失敗を返す経路の復元であり、復元できなくても返す結果は変わらないため、戻り値は明示的に破棄する。 */
        (void)cplat_internal_sched_setattr(item->thread_id, &item->original);
    }
}

/*
 * 優先度を変えるスレッドについて、変更を行う段階を決める。
 */
static enum change_phase select_change_phase(const cplat_internal_sched_attr *current,
                                             const cplat_internal_sched_attr *desired, const int priority)
{
    if (priority_from_sched_attr(current) < priority)
    {
        return CHANGE_PHASE_RAISE;
    }

    return (current->sched_policy != desired->sched_policy) ? CHANGE_PHASE_SWITCH : CHANGE_PHASE_LOWER;
}

/*
 * 方式と優先度が、設定する値と同じかを判定する。同じなら 1、違えば 0 を返す。
 */
static int is_same_priority(const cplat_internal_sched_attr *current, const cplat_internal_sched_attr *desired)
{
    if (current->sched_policy != desired->sched_policy)
    {
        return 0;
    }

    if (desired->sched_policy == (uint32_t)SCHED_RR)
    {
        return (current->sched_priority == desired->sched_priority) ? 1 : 0;
    }

    return (current->sched_nice == desired->sched_nice) ? 1 : 0;
}

/*
 * 取得した方式と優先度を、共通の優先度の値へ変換する。
 */
static int priority_from_sched_attr(const cplat_internal_sched_attr *attr)
{
    switch ((int)attr->sched_policy)
    {
    case SCHED_FIFO:
    case SCHED_RR:
        return PROCESS_PRIORITY_REALTIME_BASE + (int)attr->sched_priority;
    case SCHED_DEADLINE:
        return CPLAT_PROCESS_PRIORITY_REALTIME_MAX;
    case SCHED_IDLE:
        return CPLAT_PROCESS_PRIORITY_IDLE;
    default:
        /* SCHED_OTHER、SCHED_BATCH と、nice 値を使うほかの方式。 */
        return CPLAT_PROCESS_PRIORITY_NORMAL - (int)attr->sched_nice;
    }
}
#elif defined(PLATFORM_WINDOWS)
/*
 * 優先度クラスを、対応する名前付きの優先度の値へ変換する。対応する値がない場合は DEFAULT (0) を返す。
 */
static int priority_from_windows_class(const DWORD priority_class)
{
    switch (priority_class)
    {
    case IDLE_PRIORITY_CLASS:
        return CPLAT_PROCESS_PRIORITY_IDLE;
    case BELOW_NORMAL_PRIORITY_CLASS:
        return CPLAT_PROCESS_PRIORITY_BELOW_NORMAL;
    case NORMAL_PRIORITY_CLASS:
        return CPLAT_PROCESS_PRIORITY_NORMAL;
    case ABOVE_NORMAL_PRIORITY_CLASS:
        return CPLAT_PROCESS_PRIORITY_ABOVE_NORMAL;
    case HIGH_PRIORITY_CLASS:
        return CPLAT_PROCESS_PRIORITY_HIGH;
    case REALTIME_PRIORITY_CLASS:
        return CPLAT_PROCESS_PRIORITY_REALTIME;
    default:
        return CPLAT_PROCESS_PRIORITY_DEFAULT;
    }
}
#endif /* PLATFORM_ */
