/**
 *******************************************************************************
 *  @file           service.h
 *  @brief          クロスプラットフォーム サービス基盤の公開 API を宣言します。
 *  @author         Tetsuo Honda
 *  @date           2026/11/28
 *  @version        1.0.0
 *
 *  Windows サービス (SCM) と Linux systemd の両方に対応した
 *  サービス (デーモン) 基盤 API です。\n
 *  \n
 *  利用者は @ref cplat_service_definition 構造体にサービス名・表示名・説明・
 *  ライフサイクル コールバック (on_start / on_run / on_stop)・任意のイベントおよび
 *  再読込コールバック・診断トレース出力先を設定し、個別のサービス操作 API
 *  (cplat_service_install / cplat_service_uninstall / cplat_service_run /
 *  cplat_service_run_console) を呼び出します。\n
 *  \n
 *  本 API はプロセス グローバル API です。1 プロセス内での複数インスタンスの
 *  同時実行はサポートしません。\n
 *  コマンド ライン引数の解析、サブコマンドの振り分け、および UAC 等による
 *  権限昇格再起動は利用側の CLI 層の責務です。\n
 *  \n
 *  サービスの停止要求は、コンソール割り込み (SIGINT/SIGTERM、SetConsoleCtrlHandler)、
 *  Windows SCM の SERVICE_CONTROL_STOP 等、および明示的な呼び出しを
 *  cplat_service_request_stop() に集約します。
 *  on_run コールバックは cplat_service_wait_for_stop() を呼び出すことで停止を検知できます。
 *
 *  @par            Windows の SCM へ通知する所要時間の見積もり
 *  Windows のサービスでは、起動中と停止中の状態を SCM へ通知するときに、
 *  次の通知までの所要時間の見積もり (`SERVICE_STATUS` の `dwWaitHint`) を固定値で渡します。\n
 *  `dwWaitHint` は見積もりであり、`on_start`、停止要求後の `on_run`、`on_stop` が
 *  これより長くかかる場合の進捗通知 (`dwCheckPoint` の動的更新) には対応していません。\n
 *  see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_status
 *
 *  @copyright      Copyright (C) Tetsuo Honda. 2026. All rights reserved.
 *
 *******************************************************************************
 */

#ifndef CPLAT_SERVICE_SERVICE_H
#define CPLAT_SERVICE_SERVICE_H

#include <cplat/base/platform.h>
#include <cplat/account/account.h>
#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/cplat_export.h>
#include <cplat/session/session_id.h>
#include <cplat/trace/tracer.h>
#include <assert.h>

/**
 *  @ingroup        CPLAT_SERVICE
 *  @{
 */

#ifdef __cplusplus
extern "C"
{
#endif /* __cplusplus */

    /*
     * ============================================================
     *  ライフサイクル コールバック型定義
     * ============================================================
     */

    /**
     *  @brief          サービス初期化コールバックの型。
     *
     *  サービス起動時に 1 回だけ呼ばれます。\n
     *  0 を返すと `on_run` が呼ばれます。0 以外を返すと起動を中断します
     *  (`on_run` と `on_stop` は呼ばれません)。\n
     *  失敗値はプロセスの終了コードまたは Windows SCM の `dwServiceSpecificExitCode`
     *  として OS へ伝わるため、1 から 125 の範囲 (3 は `abort()` と重複するため除く) を推奨します。\n
     *  Linux では、systemd の起動タイムアウト (`TimeoutStartSec=`、既定 90 [s]) より
     *  短い時間で戻る必要があります。
     *
     *  @param[in]      user_data   @ref cplat_service_definition に登録した任意ポインター。
     *  @return         成功時は 0、失敗時は 0 以外を返します。
     */
    typedef int (*cplat_service_on_start_fn)(void *user_data);

    /**
     *  @brief          サービス メイン ループ コールバックの型。
     *
     *  `on_start` が成功した後に 1 回呼ばれます。\n
     *  停止要求が届くまで戻らないように実装してください。\n
     *  停止要求の検知には cplat_service_wait_for_stop() を使用してください。\n
     *  0 以外を返しても、後始末のため `on_stop` が呼ばれます。\n
     *  失敗値は 1 から 125 の範囲 (3 を除く) を推奨します。
     *
     *  @par            ウォッチドッグとの関係
     *  ウォッチドッグが有効な場合 (既定) は、本関数の進行を期限
     *  (@ref cplat_service_install_options の `watchdog_timeout`、既定 30 [s]) まで確認できないと、
     *  サービスを異常終了させます。\n
     *  本関数が cplat_service_wait_for_stop() で待機している間、および
     *  cplat_service_wait_for_stop() の呼び出しを続けている間を、進行しているとみなします。\n
     *  cplat_service_wait_for_stop() から戻った後は、期限の半分より短い時間で
     *  次の cplat_service_wait_for_stop() を呼び出してください (既定の期限では 15 [s] 未満)。
     *  本関数の開始から最初の呼び出しまでも同様です。\n
     *  時間のかかる処理では、途中で時間幅 0 の cplat_service_wait_for_stop() を呼び出してください。
     *  cplat_service_stop_requested() は、進行として数えません。\n
     *  cplat_service_wait_for_stop() は本関数を実行しているスレッドから呼び出してください。\n
     *  監視するのは、OS へ起動の完了を通知してから、停止が始まるまでです。
     *  cplat_service_request_stop() を呼び出した後も、本関数が戻るまでは監視を続けます。
     *  cplat_service_run_console() で実行した場合は監視しません。
     *
     *  Table: 期限まで進行がない場合の動作
     *
     *  | 項目 | Linux | Windows |
     *  | --- | --- | --- |
     *  | 終了の方法 | systemd が `SIGABRT` で終了させます。 | cplat が ERROR を記録し、`RaiseFailFastException()` でプロセスを異常終了させます。 |
     *  | 終了までの時間 | 期限の約 1.0 倍から 1.25 倍 | 期限の約 1.0 倍から 1.25 倍 |
     *  | 終了の後の再起動 | 自動再起動の設定に従います。 | 自動再起動の設定に従います。 |
     *  | 戻らない @ref cplat_service_on_event_fn と @ref cplat_service_on_reload_fn | 期限切れになります。 | 検出しません。 |
     *
     *  @par            休止とウォッチドッグ
     *  OS が休止していた時間は期限に数えず、復帰した後に期限の全長を数え直します。\n
     *  Linux では、次の場合に、休止からの復帰の直後に終了される可能性が残ります。
     *  - コンテナーなど、systemd-logind に接続できない環境で動かす場合
     *  - 休止の遅延のロックを logind から取得できず、期限を延ばす前に休止が始まった場合
     *  - @ref cplat_service_on_event_fn または @ref cplat_service_on_reload_fn が長く戻らず、
     *    休止の開始の通知を処理できない場合
     *  - サービスの開始中または停止中に休止した場合
     *
     *  Windows のモダン スタンバイ (画面を消した低電力の状態で、プロセスを少しだけ動かし続ける休止の方式) では、
     *  OS がサービスの実行を抑えるため、長い処理をしているサービスを誤って終了させる可能性があります。
     *  避ける場合は、期限を長くするか、ウォッチドッグを無効にしてください。
     *  モダン スタンバイでの動作と、復帰の通知がサービスに届くかどうかは、実機で未確認です。\n
     *  see: https://learn.microsoft.com/en-us/windows-hardware/design/device-experiences/modern-standby
     *
     *  @param[in]      user_data   @ref cplat_service_definition に登録した任意ポインター。
     *  @return         成功時は 0、失敗時は 0 以外を返します。
     */
    typedef int (*cplat_service_on_run_fn)(void *user_data);

    /**
     *  @brief          サービス停止処理コールバックの型。
     *
     *  `on_run` が戻った後に必ず 1 回呼ばれます (`on_run` が失敗を返した場合も
     *  後始末のために呼ばれます)。`on_start` が失敗した場合は呼ばれません。\n
     *  `on_run` と `on_stop` の双方が失敗した場合は、`on_run` の戻り値を採用します。\n
     *  失敗値は 1 から 125 の範囲 (3 を除く) を推奨します。\n
     *  Linux では、停止要求から `on_run` の復帰と `on_stop` の完了までの合計を
     *  60 [s] 未満 (既定の停止タイムアウト 90 [s] からイベント監視スレッドの終了待ち上限
     *  30 [s] を除いた時間) にしてください。
     *
     *  @param[in]      user_data   @ref cplat_service_definition に登録した任意ポインター。
     *  @return         成功時は 0、失敗時は 0 以外を返します。
     */
    typedef int (*cplat_service_on_stop_fn)(void *user_data);

    /*
     * ============================================================
     *  OS イベント定義
     * ============================================================
     */

    /**
     *  @brief          OS イベントの種別。
     *
     *  Windows SCM のコントロール通知と Linux systemd-logind のシグナルを
     *  共通のイベント種別に対応付けます。
     */
    typedef enum cplat_service_event_type
    {
        CPLAT_SERVICE_EVENT_POWER_SUSPEND =
            1, /**< サスペンド開始。Windows: PBT_APMSUSPEND / Linux: PrepareForSleep(true)。 */
        CPLAT_SERVICE_EVENT_POWER_RESUME = 2, /**< サスペンド復帰。Windows: PBT_APMRESUMEAUTOMATIC,
                                                     PBT_APMRESUMESUSPEND / Linux: PrepareForSleep(false)。 */
        CPLAT_SERVICE_EVENT_SESSION_LOGON =
            3, /**< セッションのログオン。Windows: WTS_SESSION_LOGON / Linux: SessionNew。 */
        CPLAT_SERVICE_EVENT_SESSION_LOGOFF =
            4, /**< セッションのログオフ。Windows: WTS_SESSION_LOGOFF / Linux: SessionRemoved。 */
        CPLAT_SERVICE_EVENT_PRESHUTDOWN = 5, /**< シャットダウン前の猶予通知。Windows: SERVICE_CONTROL_PRESHUTDOWN /
                                                     Linux: PrepareForShutdown(true)。 */
        CPLAT_SERVICE_EVENT_SESSION_CONNECT =
            6, /**< セッションの接続。Windows: WTS_CONSOLE_CONNECT, WTS_REMOTE_CONNECT / Linux: Active が真になる変化。 */
        CPLAT_SERVICE_EVENT_SESSION_DISCONNECT =
            7, /**< セッションの切断。Windows: WTS_CONSOLE_DISCONNECT, WTS_REMOTE_DISCONNECT / Linux: Active が偽になる変化。 */
        CPLAT_SERVICE_EVENT_SESSION_LOCK =
            8, /**< 画面のロック。Windows: WTS_SESSION_LOCK / Linux: LockedHint が真になる変化。 */
        CPLAT_SERVICE_EVENT_SESSION_UNLOCK =
            9 /**< ロックの解除。Windows: WTS_SESSION_UNLOCK / Linux: LockedHint が偽になる変化。 */
    } cplat_service_event_type;
    static_assert(sizeof(cplat_service_event_type) == sizeof(int), "cplat_service_event_type must be int-sized");

/** @brief @ref cplat_service_event_info の `flags` に設定する、リモートからのセッションを表すフラグ。 */
#define CPLAT_SERVICE_EVENT_FLAG_REMOTE 0x00000001U

    /**
     *  @brief          OS イベントの付加情報。
     *
     *  値型です。コールバックから戻った後も、コピーして保持できます。\n
     *  セッションのイベント (ログオン、ログオフ、接続、切断、ロック、ロック解除) では
     *  `flags`、`session_id`、`user` が有効です。ほかのイベントでは、`flags` が 0、
     *  `session_id` が空文字列、`user` の `kind` が @ref CPLAT_ACCOUNT_KIND_NONE です。
     *
     *  @par            ユーザーの記録
     *  ログオフのイベントの `user` は、ログオンの時点 (またはサービスの開始の時点) に記録した値です。
     *  記録がない場合と、ユーザーが不明な場合は、`kind` が @ref CPLAT_ACCOUNT_KIND_NONE です。
     *
     *  @par            OS の差
     *  Linux のロックとロック解除は、デスクトップ環境が logind へロックの状態 (`LockedHint`) を
     *  伝えた場合だけ届きます。環境によっては届きません。\n
     *  サービス以外のプロセスへのセッション変化の通知は提供しません。
     */
    typedef struct cplat_service_event_info
    {
        cplat_service_event_type type; /**< イベント種別。 */
        unsigned int flags;            /**< セッションのイベントの場合の CPLAT_SERVICE_EVENT_FLAG_*。ほかは 0。 */
        cplat_session_id session_id;   /**< セッションのイベントの場合のセッション識別子。ほかは空文字列。 */
        cplat_account_id user; /**< セッションのイベントの場合のユーザー。不明な場合とほかのイベントは kind が NONE。 */
    } cplat_service_event_info;

    /**
     *  @brief          OS イベント コールバックの型。
     *
     *  電源・セッション・シャットダウン前のイベント発生時に呼ばれます。\n
     *  セッションのイベントでは、@p info の `session_id`、`user`、`flags` にセッションの
     *  識別子、ユーザー、リモートの別 (@ref CPLAT_SERVICE_EVENT_FLAG_REMOTE) が設定されます。
     *  @p info は値型であり、コールバックから戻った後もコピーして保持できます。\n
     *  `on_run` とは別スレッド (Linux: イベント監視スレッド、Windows: SCM コントロール
     *  ハンドラー スレッド) から呼ばれるため、共有データへのアクセスには同期が必要です。\n
     *  OS 側の応答期限 (Linux のサスペンド猶予は logind の `InhibitDelayMaxSec`、既定 5 [s])
     *  があるため、短時間で戻るように実装してください。\n
     *  配送は `on_start` 成功後 (動作中段階) から `on_run` 復帰前までに開始し、
     *  すでに開始した呼び出しは `on_stop` と並行実行中の場合があります。
     *
     *  @param[in]      info        イベントの付加情報。NULL は渡されません。
     *  @param[in]      user_data   @ref cplat_service_definition に登録した任意ポインター。
     */
    typedef void (*cplat_service_on_event_fn)(const cplat_service_event_info *info, void *user_data);

    /**
     *  @brief          設定再読込コールバックの型。
     *
     *  Windows: `SERVICE_CONTROL_PARAMCHANGE`、Linux: `SIGHUP` (`systemctl reload`)
     *  を受けると呼ばれます。\n
     *  Linux では呼び出しの前後で `RELOADING=1` / `READY=1` の通知を自動で行います。\n
     *  `on_run` とは別スレッドから呼ばれるため、共有データへのアクセスには同期が必要です。
     *  短時間で戻るように実装してください。\n
     *  配送は `on_start` 成功後 (動作中段階) から `on_run` 復帰前までに開始し、
     *  すでに開始した呼び出しは `on_stop` と並行実行中の場合があります。
     *
     *  @param[in]      user_data   @ref cplat_service_definition に登録した任意ポインター。
     */
    typedef void (*cplat_service_on_reload_fn)(void *user_data);

    /*
     * ============================================================
     *  サービス定義・登録オプション構造体
     * ============================================================
     */

    /**
     *  @brief          サービスの定義。
     */
    typedef struct cplat_service_definition
    {
        const char *name;                     /**< 登録名 (必須・空文字不可。パス区切り・制御文字不可)。 */
        const char *display_name;             /**< 表示名 (Windows SCM 表示名。install 時は必須)。 */
        const char *description;              /**< 説明文 (NULL 可、NULL 時は空文字扱い)。 */
        cplat_service_on_start_fn on_start;   /**< 初期化コールバック (NULL 可)。 */
        cplat_service_on_run_fn on_run;       /**< メイン ループ コールバック (run / run_console 時は必須)。 */
        cplat_service_on_stop_fn on_stop;     /**< 停止処理コールバック (NULL 可)。 */
        void *user_data;                      /**< 各コールバックへ渡す任意ポインター (NULL 可)。 */
        cplat_service_on_event_fn on_event;   /**< OS イベント コールバック (NULL 可)。 */
        cplat_service_on_reload_fn on_reload; /**< 設定再読込コールバック (NULL 可)。 */
        cplat_tracer *tracer;                 /**< 診断トレース出力先 (NULL 可、所有権は利用側)。 */
    } cplat_service_definition;

    /**
     *  @brief          サービス登録オプション。
     *
     *  cplat_service_install() へ NULL またはゼロ初期化 (`{0}`) を渡した場合、
     *  すべての項目に安全な既定値を適用します。\n
     *  時間の項目は、制御種別が @ref CPLAT_TIMESPAN_CONTROL_VALUE の場合に、
     *  正規形の有限の時間幅を指定します。負値と無期限は指定できません。
     *  OS が表せない正の端数は、OS の単位 (Linux はマイクロ秒、Windows はミリ秒) へ切り上げます。
     */
    typedef struct cplat_service_install_options
    {
        const char *run_args; /**< 起動引数 (NULL 時は "run"、"" 時は引数なし)。改行不可。 */
        cplat_timespan_setting
            restart_delay; /**< 自動再起動遅延 (既定 5 [s])。時間幅 0 は待機なしの再起動。無効は指定不可。 */
        cplat_timespan_setting
            start_limit_interval;       /**< Linux: 起動回数集計期間 (既定 60 [s])。時間幅 0 と無効は指定不可。 */
        unsigned int start_limit_burst; /**< Linux: 期間内最大起動回数 (0 時は既定 5 回)。 */
        uint32_t
            _pad_watchdog_align8; /**< watchdog_timeout を 8 [byte] 境界に揃える明示パディングです。値は参照しません。 */
        cplat_timespan_setting
            watchdog_timeout; /**< on_run の進行がない場合に、サービスを異常終了させるまでの期限 (既定 30 [s])。無効も指定可。時間幅 0 は指定不可。 */
        cplat_timespan_setting
            preshutdown_timeout;    /**< Windows: PRESHUTDOWN 猶予 (既定 30 [s])。時間幅 0 と無効は指定不可。 */
        int disable_auto_restart;   /**< 0: 自動再起動あり (既定) / 非 0: 自動再起動なし。 */
        int disable_oom_protection; /**< Linux: 0: OOM 保護あり (既定) / 非 0: OOM 保護なし。 */
    } cplat_service_install_options;

    /*
     * ============================================================
     *  サービス操作 API
     * ============================================================
     */

    /**
     *  @brief          サービス常駐実行 (run) の事前準備を行います。
     *  @return         成功時は @ref CPLAT_OK 、Linux で `pthread_sigmask` が失敗した場合は
     *                  対応する負の共通結果コードを返します。
     *
     *  Linux では、スレッド生成およびトレーサー開始より前の単一スレッド段階で本関数を呼び出し、
     *  `SIGHUP` をブロックします。以後に生成するスレッドはこのシグナル マスクを引き継ぎます。\n
     *  Windows では何もせず @ref CPLAT_OK を返します。
     *
     *  @attention      Linux では、ブロックした `SIGHUP` マスクが `fork` と `execve` を越えて
     *                  子プロセスへ引き継がれます。サービス内から起動した子プロセスで `SIGHUP`
     *                  を使用する場合は、子プロセス側でマスクを解除してください。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。起動直後の単一スレッド段階で呼び出してください。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_prepare_run(void);

    /**
     *  @brief          OS のサービス マネージャーへサービスを登録します。
     *  @param[in]      def      サービス定義。NULL 不可。`def->name` は必須 (空文字・`/`・バックスラッシュ・制御文字不可)。
     *                           Windows では `def->display_name` も必須です。
     *  @param[in]      options  登録オプション。NULL 可 (NULL 時はすべて既定値を使用)。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_BUFFER_TOO_SMALL 、
     *                  @ref CPLAT_ERR_DUPLICATE_DEFINITION (Windows 既存サービス時)、
     *                  @ref CPLAT_ERR_BUSY (Windows 削除待ち時)、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  自動権限昇格は行いません。権限不足時は @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  時間項目の制御種別または時間幅が受理できない場合 (未定義の制御種別、無効の意味を持たない項目への
     *  @ref CPLAT_TIMESPAN_CONTROL_DISABLED 、負値、無期限、非正規形、受理しない時間幅 0) は
     *  @ref CPLAT_ERR_INVALID_ARGUMENT を返します。この検査は OS によらず行います。\n
     *  Linux で `disable_auto_restart == 0` の場合、実効の `start_limit_burst`・`restart_delay`・
     *  `start_limit_interval` に対して `((burst - 1) * restart_delay) >= start_limit_interval`
     *  が成り立つとき、または乗算の結果を表せないときは @ref CPLAT_ERR_INVALID_ARGUMENT を返します。\n
     *  反映する時間幅が OS の単位 (Linux はマイクロ秒の符号なし 64 ビット、Windows はミリ秒の `DWORD`) で
     *  表せない場合も @ref CPLAT_ERR_INVALID_ARGUMENT を返します。Windows では、`watchdog_timeout` に
     *  約 49.7 日を超える時間幅を指定した場合も該当します。\n
     *  ウォッチドッグの期限は、登録するときに決まります。変える場合は、サービスを登録し直してください。\n
     *  Windows では、期限をサービスのレジストリ キーの `Parameters` に保存します。保存に失敗した場合は、
     *  WARNING を記録し、ウォッチドッグが無効のサービスとして登録して @ref CPLAT_OK を返します。
     *  期限が保存されていないサービスは監視しません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_install(const cplat_service_definition *def,
                                                     const cplat_service_install_options *options);

    /**
     *  @brief          OS のサービス マネージャーからサービスを停止・解除します。
     *  @param[in]      def  サービス定義。NULL 不可。`def->name` は必須です。
     *  @return         @ref CPLAT_OK 、@ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  @ref CPLAT_ERR_PERMISSION_DENIED 、@ref CPLAT_ERR_NOT_FOUND (Windows 未登録時)、
     *                  @ref CPLAT_ERR_TIMEOUT (Windows 停止待機時間切れ時)、
     *                  @ref CPLAT_ERR_BUSY (Windows 削除待ち時)、@ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  自動権限昇格は行いません。権限不足時は @ref CPLAT_ERR_PERMISSION_DENIED を返します。\n
     *  Windows は最大 30 [s] の停止確認後に削除を要求します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_uninstall(const cplat_service_definition *def);

    /**
     *  @brief          OS サービス マネージャー管理下でサービスを常駐実行します。
     *  @param[in]      def            サービス定義。NULL 不可。`def->name` と `def->on_run` は必須です。
     *  @param[out]     exit_code_out  利用側コールバックが返した終了コードの格納先。NULL 可。
     *  @return         @ref CPLAT_OK (コールバック終了コードは @p exit_code_out へ格納)、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  入口で停止抽象を初期化し、出口で確実に解放します。\n
     *  Linux では `Type=notify` として常駐し、イベント監視スレッドを起動します。
     *  イベント監視スレッドの必須初期化に失敗した場合は `on_start` を呼ばず @ref CPLAT_ERR_UNKNOWN を返します。\n
     *  Windows では `StartServiceCtrlDispatcherU` で SCM ディスパッチャーへ接続します。
     *  登録のときに保存したウォッチドッグの期限が正しくない場合、期限を読み取れない場合、または監視のスレッドを
     *  作れない場合は、`on_start` を呼ばずにサービスを終了し、@ref CPLAT_ERR_UNKNOWN を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_run(const cplat_service_definition *def, int *exit_code_out);

    /**
     *  @brief          フォアグラウンドのコンソール モードでサービス ライフサイクルを実行します。
     *  @param[in]      def            サービス定義。NULL 不可。`def->name` と `def->on_run` は必須です。
     *  @param[out]     exit_code_out  利用側コールバックが返した終了コードの格納先。NULL 可。
     *  @return         @ref CPLAT_OK (コールバック終了コードは @p exit_code_out へ格納)、
     *                  @ref CPLAT_ERR_INVALID_ARGUMENT 、@ref CPLAT_ERR_OUT_OF_MEMORY 、
     *                  @ref CPLAT_ERR_UNKNOWN のいずれかを返します。
     *
     *  入口で停止抽象を初期化し、cplat_console_init() と cplat_shutdown_request_register() により
     *  `SIGINT` / `SIGTERM` / `SetConsoleCtrlHandler` を停止要求へ接続します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_run_console(const cplat_service_definition *def, int *exit_code_out);

    /*
     * ============================================================
     *  停止抽象・状態通知 API
     * ============================================================
     */

    /**
     *  @brief          停止要求が届くか指定時間が経過するまで待機します。
     *  @param[in]      timeout  0 以上の有限待機時間、または無期限。
     *  @return         停止要求が到達した場合は @ref CPLAT_OK 、時間経過した場合は @ref CPLAT_ERR_TIMEOUT 、
     *                  不正な時間幅または未初期化状態での呼び出しは @ref CPLAT_ERR_INVALID_ARGUMENT 、
     *                  期限計算の範囲超過は @ref CPLAT_ERR_OUT_OF_RANGE 、条件変数待機の失敗は対応する結果コードを返します。
     *
     *  入口と出口で `on_run` の進行カウンターを更新します (ウォッチドッグの判定に使用)。
     *  時間幅 0 の呼び出しも、進行として数えます。\n
     *  @p timeout には、OS が休止として時計を止めた時間を含めません。時計を止めない休止では、
     *  復帰の直後に @ref CPLAT_ERR_TIMEOUT を返すことがあります。
     *
     *  @par            使用例
     *  @code{.c}
     *  static int on_run(void *user_data)
     *  {
     *      cplat_timespan interval;
     *
     *      (void)user_data;
     *      if (cplat_timespan_from_seconds(1, &interval) != CPLAT_OK)
     *      {
     *          return 1;
     *      }
     *
     *      while (cplat_service_wait_for_stop(interval) == CPLAT_ERR_TIMEOUT)
     *      {
     *          // 周期処理 (ウォッチドッグの期限の半分より短い時間で戻る)
     *      }
     *      return 0;
     *  }
     *  @endcode
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_wait_for_stop(cplat_timespan timeout);

    /**
     *  @brief          停止要求が届いているかを即時判定します。
     *  @return         停止要求済みの場合は 1、未要求または未初期化時は 0 を返します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT int CPLAT_API cplat_service_stop_requested(void);

    /**
     *  @brief          停止を要求し、待機中のスレッドへ通知します。
     *
     *  複数回呼び出しても安全 (べき等) です。未初期化状態では何もしません。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフです。
     */
    CPLAT_EXPORT void CPLAT_API cplat_service_request_stop(void);

    /**
     *  @brief          サービスの状態テキストを通知します。
     *  @param[in]      text  状態テキスト。NULL を指定した場合は何もしません。
     *
     *  診断トレース (`VERBOSE`) へ出力し、Linux では `sd_notify("STATUS=...")` を送信します。
     *
     *  @par            スレッド セーフ
     *  本関数はスレッド セーフではありません。
     */
    CPLAT_EXPORT void CPLAT_API cplat_service_set_status_text(const char *text);

#ifdef __cplusplus
}
#endif /* __cplusplus */

/** @} */

#endif /* CPLAT_SERVICE_SERVICE_H */
