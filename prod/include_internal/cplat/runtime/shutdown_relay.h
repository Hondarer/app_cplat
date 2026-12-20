/**
 *******************************************************************************
 *  @file           shutdown_relay.h
 *  @brief          終了要求の中継の内部インターフェイスを共有します。
 *  @author         Tetsuo Honda
 *  @date           2026/12/06
 *
 *  shutdown.c が提供し、process.c の同期の実行が使う、終了要求の中継の内部関数を宣言します。\n
 *  終了処理のハンドラーは、終了要求を受けると待機中の同期の実行を起こします。
 *  子への送信と待機は、同期の実行を呼び出したスレッドが行います。\n
 *  このヘッダーはライブラリ内部でのみ使用します。
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_RUNTIME_SHUTDOWN_RELAY_H
#define CPLAT_RUNTIME_SHUTDOWN_RELAY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /** @brief cplat_internal_shutdown_relay_check() が返す、中継の通知の内容です。 */
    typedef enum cplat_internal_shutdown_relay_notice
    {
        CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE = 0,    /**< 中継の通知を受けていない。 */
        CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST = 1, /**< 終了要求を受け、終了の依頼と猶予の後に強制終了する。 */
        CPLAT_INTERNAL_SHUTDOWN_RELAY_FORCED = 2   /**< 終了要求を受け、ハンドラーがすでに強制終了した (Windows)。 */
    } cplat_internal_shutdown_relay_notice;

    /**
     *  @brief          中継の対象の同期の実行 1 件分の登録です。
     *
     *  呼び出し側が確保し、cplat_internal_shutdown_relay_begin() から
     *  cplat_internal_shutdown_relay_end() までの間、同じ領域を保ちます。
     *  `grace_ms` と `job` は登録の前に呼び出し側が設定し、ほかの項目は shutdown.c が管理します。
     */
    typedef struct cplat_internal_shutdown_relay_waiter
    {
        struct cplat_internal_shutdown_relay_waiter *next; /**< 登録の一覧の次の要素。 */
        void *job;                    /**< Windows: 直ちに強制終了するときのジョブのハンドル。Linux は NULL。 */
        uint64_t grace_ms;            /**< Windows: 時間の上限があるイベントの判定に使う猶予時間 [ms]。 */
        uint32_t start_generation;    /**< 登録した時点の通知の世代。 */
        uint32_t observed_generation; /**< 確認済みの通知の世代。 */
        int watching;                 /**< 0 以外: 通知を待っている。 */
        int forced;                   /**< 0 以外: ハンドラーがジョブを直ちに強制終了した (Windows)。 */
    } cplat_internal_shutdown_relay_waiter;

    /**
     *  @brief          同期の実行を、中継の対象として登録します。
     *  @param[in,out]  waiter        登録する要素。`grace_ms` と `job` を設定済みであること。
     *  @param[out]     doorbell_out  通知を待つ OS の資源の格納先。Linux は eventfd のファイル記述子、
     *                                Windows は手動リセットのイベントのハンドルです。閉じてはなりません。
     *  @retval         CPLAT_OK            登録しました。
     *  @retval         CPLAT_ERR_CANCELED      終了要求コールバックを登録していない親が終了要求を受けた後です。
     *                                          登録していません。
     *  @retval         CPLAT_ERR_UNSUPPORTED   Linux で `exec` せずに `fork()` した子から呼び出しました。
     *                                          登録せず、終了処理のロックと初期化処理にも触れません。
     *  @return         上記以外の失敗時は、終了処理の準備または通知の資源の作成の失敗に対応する結果コードを返します。
     *
     *  初めて呼ばれた時点で、終了処理のハンドラーが未設置であれば設置します。設置の方法は
     *  cplat_shutdown_register() と同じです。
     */
    int cplat_internal_shutdown_relay_begin(cplat_internal_shutdown_relay_waiter *waiter, intptr_t *doorbell_out);

    /**
     *  @brief          登録済みの要素に、直ちに強制終了するときのジョブのハンドルを設定します (Windows)。
     *  @param[in,out]  waiter  登録済みの要素。
     *  @param[in]      job     ジョブのハンドル。NULL 可。cplat_internal_shutdown_relay_end() まで有効であること。
     *
     *  子を起動した後に呼びます。ハンドラーと同じ排他の下で設定します。
     */
    void cplat_internal_shutdown_relay_set_job(cplat_internal_shutdown_relay_waiter *waiter, void *job);

    /**
     *  @brief          通知の資源が通知を示したときに、この要素への終了要求かを確かめます。
     *  @param[in,out]  waiter  登録済みの要素。
     *  @return         @ref CPLAT_INTERNAL_SHUTDOWN_RELAY_NONE 、@ref CPLAT_INTERNAL_SHUTDOWN_RELAY_REQUEST 、
     *                  @ref CPLAT_INTERNAL_SHUTDOWN_RELAY_FORCED のいずれかを返します。
     *
     *  NONE 以外を返した後は、通知を待つのをやめます (cplat_internal_shutdown_relay_stop_watching() と同じ)。
     *  NONE を返した場合も、ほかの要素がまだ確かめていない通知が残っている間は、通知の資源が通知を示し続ける
     *  ことがあります。
     */
    cplat_internal_shutdown_relay_notice
    cplat_internal_shutdown_relay_check(cplat_internal_shutdown_relay_waiter *waiter);

    /**
     *  @brief          通知を待つのをやめます。
     *  @param[in,out]  waiter  登録済みの要素。
     *
     *  期限切れなどで子の終了を始めた同期の実行が呼びます。
     */
    void cplat_internal_shutdown_relay_stop_watching(cplat_internal_shutdown_relay_waiter *waiter);

    /**
     *  @brief          中継の対象の登録を解除します。
     *  @param[in,out]  waiter  登録済みの要素。
     *
     *  終了要求コールバックを登録していない親が終了要求を受けていて、子の終了を見届けた最後の要素の場合は、
     *  保留した終了要求を既存の手順で処理し、親が終了するまで戻りません。
     */
    void cplat_internal_shutdown_relay_end(cplat_internal_shutdown_relay_waiter *waiter);

    /**
     *  @brief          サービス制御マネージャーのディスパッチャーへの接続の状態を記録します (Windows)。
     *  @param[in]      connected  0 以外: 接続に成功している。0: 接続していない。
     *
     *  `CTRL_SHUTDOWN_EVENT` で取得する上限の選択に使います。Linux では何もしません。
     */
    void cplat_internal_shutdown_set_service_connected(int connected);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* CPLAT_RUNTIME_SHUTDOWN_RELAY_H */
