/**
 *******************************************************************************
 *  @file           process_priority.h
 *  @brief          プロセスの優先度を、Linux と Windows で同じ値で設定・取得する API を提供します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/27
 *
 *  自プロセスの優先度を設定・取得する関数と、優先度の値を提供します。\n
 *  子プロセスの優先度は、`<cplat/runtime/process.h>` の @ref cplat_process_options の `priority` に、
 *  同じ値で指定します。\n
 *  ほかのプロセスやスレッドの指定、I/O の優先度、電力の制御などの細かい調整には、OS 別の
 *  `<cplat/runtime/process_priority_linux.h>` と `<cplat/runtime/process_priority_windows.h>` を使用してください。
 *
 *  @par            優先度の値
 *  @parblock
 *  値は `int` で、数が大きいほど優先します。`CPLAT_PROCESS_PRIORITY_BELOW_NORMAL + 5` のように計算した値も
 *  指定できます。
 *
 *  Table: 優先度の値と各 OS での動作
 *
 *  | 値 | 名前 | Linux | Windows の優先度クラス |
 *  | --- | --- | --- | --- |
 *  | 0 | @ref CPLAT_PROCESS_PRIORITY_DEFAULT | 指定しない (起動時だけ) | 指定しない (起動時だけ) |
 *  | 1 | @ref CPLAT_PROCESS_PRIORITY_IDLE | nice 値 19 | アイドル |
 *  | 2〜10 | @ref CPLAT_PROCESS_PRIORITY_BELOW_NORMAL (10) | nice 値 18〜10 | 通常以下 |
 *  | 11〜20 | @ref CPLAT_PROCESS_PRIORITY_NORMAL (20) | nice 値 9〜0 | 通常 |
 *  | 21〜27 | @ref CPLAT_PROCESS_PRIORITY_ABOVE_NORMAL (27) | nice 値 -1〜-7 | 通常以上 |
 *  | 28〜40 | @ref CPLAT_PROCESS_PRIORITY_HIGH (34) | nice 値 -8〜-20 | 高 |
 *  | 101〜199 | @ref CPLAT_PROCESS_PRIORITY_REALTIME (101) | `SCHED_RR` の静的優先度 1〜99 | リアルタイム |
 *
 *  上記以外の値は @ref CPLAT_ERR_INVALID_ARGUMENT になります。41 から 100 を誤りとするのは、
 *  計算の誤りでリアルタイムになることを防ぐためです。
 *  @endparblock
 *
 *  @par            必要な権限
 *  @parblock
 *  Table: 優先度の設定に必要な権限
 *
 *  | 操作 | Linux | Windows |
 *  | --- | --- | --- |
 *  | 下げる | 不要 | 不要 |
 *  | 上げる (40 まで) | `CAP_SYS_NICE`、または `RLIMIT_NICE` の範囲内 | 不要 |
 *  | リアルタイムにする | `CAP_SYS_NICE`、または `RLIMIT_RTPRIO` の範囲内 | `SeIncreaseBasePriorityPrivilege` |
 *
 *  Linux の一般ユーザーは、既定の設定では、下げた優先度を元に戻せません。
 *  @ref CPLAT_PROCESS_PRIORITY_NORMAL に戻す指定も、権限不足で失敗します。Windows では戻せます。
 *  @endparblock
 *
 *  @par            リアルタイムの危険
 *  @parblock
 *  - リアルタイムのプロセスは、通常のプロセスより先に CPU を使います。待たずに動き続ける処理に使うと、
 *    ほかの処理が進まなくなります。短い処理と待機を繰り返すプログラムだけに使用してください。
 *  - Linux の既定では、リアルタイムの処理が使える CPU 時間は、1 秒のうち 0.95 秒までです。この上限は
 *    `/proc/sys/kernel/sched_rt_runtime_us` で決まります。-1 を設定した環境では、歯止めがありません。
 *    cplat は、この設定を読まず、変えません。
 *  - Windows の資料には、同じ歯止めの記載がありません。マウスやキーボードの入力と、ディスクへの書き出しを
 *    妨げることがあります。
 *  - リアルタイムの子プロセスが CPU を占有すると、親プロセスの処理も遅れます。cplat_process_run_sync() の
 *    期限を過ぎても、子プロセスを止められないことがあります。
 *  - Linux の nice 値は、cgroup などで分けられた同じグループの中での優先度です。別のグループのプロセスとの間では、
 *    効かないことがあります。
 *  @endparblock
 *
 *  see: https://man7.org/linux/man-pages/man7/sched.7.html
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setpriorityclass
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

#ifndef CPLAT_PROCESS_PRIORITY_H
#define CPLAT_PROCESS_PRIORITY_H

#include <cplat/base/platform.h>
#include <cplat/base/error.h>
#include <cplat/base/result.h>
#include <cplat/cplat_export.h>

/**
 *  @ingroup        CPLAT_RUNTIME
 *  @{
 */

/** @brief 優先度を指定しない。子プロセスの起動時だけ指定できる。 */
#define CPLAT_PROCESS_PRIORITY_DEFAULT 0
/** @brief ほかの処理がないときに動かす。指定できる最小の優先度。 */
#define CPLAT_PROCESS_PRIORITY_IDLE 1
/** @brief 通常より低い優先度。 */
#define CPLAT_PROCESS_PRIORITY_BELOW_NORMAL 10
/** @brief 通常の優先度。 */
#define CPLAT_PROCESS_PRIORITY_NORMAL 20
/** @brief 通常より高い優先度。 */
#define CPLAT_PROCESS_PRIORITY_ABOVE_NORMAL 27
/** @brief 高い優先度。 */
#define CPLAT_PROCESS_PRIORITY_HIGH 34
/** @brief リアルタイムにしない優先度の最大値。 */
#define CPLAT_PROCESS_PRIORITY_MAX 40
/** @brief リアルタイムの最小の優先度。使用する前に、このヘッダーの「リアルタイムの危険」を確認すること。 */
#define CPLAT_PROCESS_PRIORITY_REALTIME 101
/** @brief リアルタイムの最大の優先度。 */
#define CPLAT_PROCESS_PRIORITY_REALTIME_MAX 199

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /**
     *  @brief          自プロセスの優先度を設定します。
     *  @param[in]      priority    優先度。1 から 40、または 101 から 199 を指定します。
     *  @param[out]     detail_out  エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @retval         CPLAT_OK                    指定どおりに設定しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p priority が範囲外です。0 も含みます。
     *  @retval         CPLAT_ERR_PERMISSION_DENIED 指定した優先度にする権限がありません。変えた優先度は元に戻します。
     *                                              Linux では、戻せないスレッドが残ることがあります。「OS の差」を参照してください。
     *  @retval         CPLAT_ERR_BUSY              Linux で、スレッドが作られ続け、全スレッドに設定し終えられません。
     *                                              一部のスレッドの優先度が変わっていることがあります。
     *  @return         上記以外の失敗時は、OS の失敗に対応する結果コードを返します。
     *
     *  @par            OS の差
     *  - Linux: 優先度はスレッドごとの値のため、呼び出した時点と処理の途中で存在する全スレッドに設定します。
     *    1 から 40 を指定すると、`SCHED_BATCH` などの方式のスレッドも、標準の `SCHED_OTHER` に変えます。
     *    `SCHED_RESET_ON_FORK` の設定は変えずに残します。
     *  - Linux の失敗時の復元: 変えたスレッドを元に戻します。権限の不足で失敗しやすい変更から順に行うため、
     *    ほとんどの場合は、全スレッドが元の優先度になります。ただし、一般ユーザーは、下げた優先度と、
     *    リアルタイムから変えた方式を元に戻せないことがあります。これらの変更の後に失敗すると、
     *    一部のスレッドの優先度が変わったままになります。
     *  - Windows: 優先度クラスを設定した後に読み直し、指定と違うクラスになった場合は、元のクラスに戻して
     *    @ref CPLAT_ERR_PERMISSION_DENIED を返します。特権がない場合、OS はリアルタイムの指定を失敗にせず、
     *    「高」に下げるためです。
     *
     *  @par            スレッド セーフ
     *  本関数は条件付きスレッド セーフです。\n
     *  自プロセスの優先度を変えるほかの操作とは、呼び出し側で直列化してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_set_priority(int priority, cplat_error *detail_out);

    /**
     *  @brief          自プロセスの優先度を取得します。
     *  @param[out]     priority_out 優先度の格納先。NULL を渡してはなりません。失敗した場合は書き換えません。
     *  @param[out]     detail_out   エラー詳細の格納先。NULL を指定した場合、本引数へは
     *                  エラー詳細を設定せず、返却しません。
     *                  NULL 以外を指定した場合、成功時は空の値を格納します。
     *  @retval         CPLAT_OK                    取得しました。
     *  @retval         CPLAT_ERR_INVALID_ARGUMENT  @p priority_out が NULL です。
     *  @return         上記以外の失敗時は、OS の失敗に対応する結果コードを返します。
     *
     *  @par            OS の差
     *  @parblock
     *  - Linux: メイン スレッドの値を返します。cplat_process_set_priority() で設定した値が、そのまま返ります。
     *  - Windows: 優先度クラスに対応する名前付きの値を返します。15 を設定した後は 20、150 を設定した後は 101 が
     *    返ります。
     *
     *  Table: Linux で、ほかの方法で設定された方式の値
     *
     *  | 方式 | 値 |
     *  | --- | --- |
     *  | `SCHED_BATCH` | `SCHED_OTHER` と同じ計算の値 |
     *  | `SCHED_IDLE` | 1 |
     *  | `SCHED_FIFO` | 100 + 静的優先度 |
     *  | `SCHED_DEADLINE` | 199 |
     *  @endparblock
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_process_get_priority(int *priority_out, cplat_error *detail_out);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_PROCESS_PRIORITY_H */
