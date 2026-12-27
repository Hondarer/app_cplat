/**
 *******************************************************************************
 *  @file           process_priority_internal.h
 *  @brief          共通の優先度の値を OS の値へ変換する内部 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/27
 *
 *  自プロセスの優先度の設定 (process_priority.c)、子プロセスの起動 (process.c)、Linux 専用の優先度の API
 *  (process_priority_linux.c) が共有します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_RUNTIME_PROCESS_PRIORITY_INTERNAL_H
#define CPLAT_RUNTIME_PROCESS_PRIORITY_INTERNAL_H

#include <cplat/base/platform.h>

#if defined(PLATFORM_LINUX)
    #include <assert.h>
    #include <sched.h>
    #include <stddef.h>
    #include <stdint.h>
    #include <sys/types.h>

    /*
     * 古いヘッダーに定義がない場合に補う、スケジューリングの方式。
     * see: https://man7.org/linux/man-pages/man7/sched.7.html
     */
    #ifndef SCHED_BATCH
        #define SCHED_BATCH 3
    #endif
    #ifndef SCHED_IDLE
        #define SCHED_IDLE 5
    #endif
    #ifndef SCHED_DEADLINE
        #define SCHED_DEADLINE 6
    #endif

    /** `fork()` した子を既定の優先度に戻す、`sched_attr` の `sched_flags` の値です。 */
    #define CPLAT_INTERNAL_SCHED_FLAG_RESET_ON_FORK 0x01ULL

    /*
     * sched_attr の版ごとの大きさ [byte] である。最初の版はデッド ラインまで、
     * 2 番目の版 (Linux 5.3 以降) は CPU 使用率クランプまでを持つ。
     */
    /** `sched_attr` の最初の版の大きさ [byte] です。 */
    #define CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION0 48U
    /** `sched_attr` の 2 番目の版の大きさ [byte] です。 */
    #define CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION1 56U
#endif /* PLATFORM_LINUX */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          共通の優先度の値が、設定できる範囲にあるかを判定します。
     *  @param[in]      priority 判定する値。
     *  @return         1 から 40、または 101 から 199 の場合は 1、そうでなければ 0 を返します。
     */
    int cplat_internal_process_priority_is_valid(int priority);

#if defined(PLATFORM_LINUX)
    /**
     *  @brief  カーネルの `struct sched_attr` (2 番目の版) と同じ配置の構造体です。
     *
     *  glibc とカーネル ヘッダーの版に依存しないよう、cplat で定義します。
     *  see: https://man7.org/linux/man-pages/man2/sched_setattr.2.html
     */
    typedef struct cplat_internal_sched_attr
    {
        uint32_t size;           /**< この構造体の大きさ [byte]。 */
        uint32_t sched_policy;   /**< スケジューリングの方式 (`SCHED_*`)。 */
        uint64_t sched_flags;    /**< フラグ。 */
        int32_t sched_nice;      /**< nice 値。`SCHED_OTHER` と `SCHED_BATCH` で使う。 */
        uint32_t sched_priority; /**< 静的優先度。`SCHED_FIFO` と `SCHED_RR` で使う。 */
        uint64_t sched_runtime;  /**< デッド ラインの実行時間 [ns]。 */
        uint64_t sched_deadline; /**< デッド ラインの期限 [ns]。 */
        uint64_t sched_period;   /**< デッド ラインの周期 [ns]。 */
        uint32_t sched_util_min; /**< CPU 使用率クランプの下限。2 番目の版だけが持つ。 */
        uint32_t sched_util_max; /**< CPU 使用率クランプの上限。2 番目の版だけが持つ。 */
    } cplat_internal_sched_attr;
    static_assert(offsetof(cplat_internal_sched_attr, sched_util_min) == CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION0,
                  "sched_attr の最初の版の配置が一致すること");
    static_assert(sizeof(cplat_internal_sched_attr) == CPLAT_INTERNAL_SCHED_ATTR_SIZE_VERSION1,
                  "sched_attr の 2 番目の版の大きさが一致すること");

    /**
     *  @brief          `sched_setattr()` を、システム コールとして呼び出します。
     *  @param[in]      os_thread_id 対象のスレッド ID。0 は呼び出しスレッドを表します。
     *  @param[in,out]  attr         設定する値。`size` を設定済みであること。
     *  @return         成功した場合は 0 を返します。失敗した場合は -1 を返し、`errno` を設定します。
     *
     *  glibc 2.28 にラッパー関数がないため、`syscall()` で呼び出します。`fork()` の後の子でも呼び出せます。
     */
    long cplat_internal_sched_setattr(pid_t os_thread_id, cplat_internal_sched_attr *attr);

    /**
     *  @brief          `sched_getattr()` を、システム コールとして呼び出します。
     *  @param[in]      os_thread_id 対象のスレッド ID。0 は呼び出しスレッドを表します。
     *  @param[out]     attr         取得した値の格納先。
     *  @param[in]      size         `attr` のうち、カーネルに書き込ませる大きさ [byte]。
     *  @return         成功した場合は 0 を返します。失敗した場合は -1 を返し、`errno` を設定します。
     */
    long cplat_internal_sched_getattr(pid_t os_thread_id, cplat_internal_sched_attr *attr, unsigned int size);

    /**
     *  @brief          共通の優先度の値を、`sched_setattr()` に渡す値へ変換します。
     *  @param[in]      priority 変換する値。設定できる範囲にあること。
     *  @param[out]     attr_out 変換した値の格納先。`sched_flags` は 0 にします。
     *
     *  1 から 40 は `SCHED_OTHER` の nice 値 (20 - 値)、101 から 199 は `SCHED_RR` の静的優先度 (値 - 100) です。\n
     *  `fork()` の後の子でも呼び出せます。
     */
    void cplat_internal_process_priority_to_sched_attr(int priority, cplat_internal_sched_attr *attr_out);
#elif defined(PLATFORM_WINDOWS)
/**
     *  @brief          共通の優先度の値を、Windows の優先度クラスへ変換します。
     *  @param[in]      priority 変換する値。設定できる範囲にあること。
     *  @return         `NORMAL_PRIORITY_CLASS` などの優先度クラスを返します。
     */
unsigned long cplat_internal_process_priority_to_windows_class(int priority);

/**
     *  @brief          優先度クラスが指定どおりにならなかった場合に、記録するエラー値を返します。
     *  @param[in]      priority_class 指定した優先度クラス。
     *  @return         リアルタイムでは `ERROR_PRIVILEGE_NOT_HELD`、ほかでは `ERROR_ACCESS_DENIED` を返します。
     *
     *  特権がない場合、OS はリアルタイムの指定を失敗にせず「高」に下げます。優先度を制限したジョブの中でも、
     *  指定どおりにならないことがあります。どちらも OS がエラー値を返さないため、cplat が決めます。
     *  see: https://learn.microsoft.com/en-us/windows/win32/procthread/scheduling-priorities
     *  see: https://learn.microsoft.com/en-us/windows/win32/api/winnt/ns-winnt-jobobject_basic_limit_information
     */
unsigned long cplat_internal_process_priority_mismatch_error(unsigned long priority_class);
#endif /* PLATFORM_ */

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_RUNTIME_PROCESS_PRIORITY_INTERNAL_H */
