# サービス イベントのタイミング

この文書では、Windows サービスと systemd サービスで扱えるイベントのタイミングと、`cplat/service/service.h` (`cplat_service_*`) で抽象化している範囲および内部契約を整理します。

## Windows サービスの一般的なイベント

Windows サービスは Service Control Manager (SCM) から起動され、サービス コントロール ハンドラーで制御要求を受け取ります。

Table: Windows サービスの一般的なイベント

| タイミング | SCM の制御または状態 | 説明 |
|---|---|---|
| 起動開始 | `ServiceMain` | SCM からサービス プロセスが起動され、`StartServiceCtrlDispatcher` 経由で呼ばれます。 |
| 起動中 | `SERVICE_START_PENDING` | 初期化中であることを SCM に通知します。 |
| 起動完了 | `SERVICE_RUNNING` | サービスが要求を受け付けられる状態になったことを SCM に通知します。 |
| 停止要求 | `SERVICE_CONTROL_STOP` | `sc stop`、サービス管理画面、削除前の停止などで送られます。 |
| 停止中 | `SERVICE_STOP_PENDING` | 停止処理中であることを SCM に通知します。 |
| 停止完了 | `SERVICE_STOPPED` | サービスが終了したことを SCM に通知します。 |
| OS シャットダウン | `SERVICE_CONTROL_SHUTDOWN` | OS のシャットダウン時に、受け付けを宣言したサービスへ送られます。 |
| OS シャットダウン前 | `SERVICE_CONTROL_PRESHUTDOWN` | 通常のシャットダウン通知より前に送られます。受け付けの宣言が必要です。 |
| 状態照会 | `SERVICE_CONTROL_INTERROGATE` | SCM が現在状態の再通知を求めます。 |
| 電源状態変更 | `SERVICE_CONTROL_POWEREVENT` | サスペンド、レジュームなどの電源イベントで送られます。 |
| セッション変更 | `SERVICE_CONTROL_SESSIONCHANGE` | ログオン、ログオフなどで送られます。 |
| 設定再読込 | `SERVICE_CONTROL_PARAMCHANGE` | 設定再読込要求で送られます。 |

## systemd サービスの一般的なイベント

systemd では、unit ファイル、プロセス終了、シグナル、`sd_notify()` でライフサイクルを表現します。  
`cplat` の Linux 実装 (`libcplat.so`) は `libsystemd` (`LIBS += systemd`) を直接リンクし、`sd_notify(3)`、`sd_event_*`、`sd_bus_*` を使用します。

## cplat service モジュールにおける抽象化範囲

`cplat_service_*` はライフサイクルの遷移点と再読込の前後で OS へ自動通知します。  
すべての操作 API と停止待機 API の戻り値は共通結果コード (`CPLAT_OK` / `CPLAT_ERR_*`) です。

Table: `cplat` サービス機能の通知抽象

| 概念 | タイミング | Windows (SCM) | Linux (systemd) |
|---|---|---|---|
| 起動完了 | `on_start` 成功直後 | `SERVICE_RUNNING` を SCM に通知します。 | `READY=1` を送信します。 |
| 停止開始 | `on_run` 復帰直後 | `SERVICE_STOP_PENDING` を SCM に通知します。 | `STOPPING=1` を送信します。 |
| 再読込開始 | `on_reload` 呼び出し直前 | 何もしない (SCM に等価通知なし) | `RELOADING=1` を送信します。 |
| 再読込完了 | `on_reload` 復帰直後 | `SERVICE_RUNNING` を再報告します (停止中は報告しません)。 | `READY=1` を再送信します (停止中は送信しません)。 |
| 状態テキスト | `cplat_service_set_status_text()` 呼び出し時 | トレース出力のみ | `STATUS=` を送信します。 |

ライフサイクル コールバック (`on_start` / `on_run` / `on_stop`) は、戻り値で成功 (`0`) と失敗 (`0` 以外) を返します。  
`cplat_service_run()` および `cplat_service_run_console()` は API 自体の成否を共通結果コードで返し、コールバックの終了コードを出力引数 `exit_code_out` へ格納します。  
失敗の値は [プロセスの終了コード](../../general/docs/coding-guideline.md#プロセスの終了コード) に従い、1 から 125 の範囲 (3 を除く) を推奨します。

Table: `cplat` サービス機能の OS イベント抽象

| 共通イベント (`cplat_service_event_type`) | Windows (SCM) | Linux (systemd-logind) |
|---|---|---|
| `CPLAT_SERVICE_EVENT_POWER_SUSPEND` | `SERVICE_CONTROL_POWEREVENT` + `PBT_APMSUSPEND` | `PrepareForSleep(true)` |
| `CPLAT_SERVICE_EVENT_POWER_RESUME` | `SERVICE_CONTROL_POWEREVENT` + `PBT_APMRESUMEAUTOMATIC` / `PBT_APMRESUMESUSPEND` | `PrepareForSleep(false)` |
| `CPLAT_SERVICE_EVENT_SESSION_LOGON` | `SERVICE_CONTROL_SESSIONCHANGE` + `WTS_SESSION_LOGON` | `SessionNew` |
| `CPLAT_SERVICE_EVENT_SESSION_LOGOFF` | `SERVICE_CONTROL_SESSIONCHANGE` + `WTS_SESSION_LOGOFF` | `SessionRemoved` |
| `CPLAT_SERVICE_EVENT_PRESHUTDOWN` | `SERVICE_CONTROL_PRESHUTDOWN` | `PrepareForShutdown(true)` |
| `CPLAT_SERVICE_EVENT_SESSION_CONNECT` | `SERVICE_CONTROL_SESSIONCHANGE` + `WTS_CONSOLE_CONNECT` / `WTS_REMOTE_CONNECT` | セッションの `PropertiesChanged` で `Active` が真になる変化 |
| `CPLAT_SERVICE_EVENT_SESSION_DISCONNECT` | `SERVICE_CONTROL_SESSIONCHANGE` + `WTS_CONSOLE_DISCONNECT` / `WTS_REMOTE_DISCONNECT` | セッションの `PropertiesChanged` で `Active` が偽になる変化 |
| `CPLAT_SERVICE_EVENT_SESSION_LOCK` | `SERVICE_CONTROL_SESSIONCHANGE` + `WTS_SESSION_LOCK` | セッションの `PropertiesChanged` で `LockedHint` が真になる変化 |
| `CPLAT_SERVICE_EVENT_SESSION_UNLOCK` | `SERVICE_CONTROL_SESSIONCHANGE` + `WTS_SESSION_UNLOCK` | セッションの `PropertiesChanged` で `LockedHint` が偽になる変化 |

### セッションのイベントの付加情報

セッションのイベント (ログオン、ログオフ、接続、切断、ロック、ロック解除) では、`cplat_service_event_info` の `session_id`、`user`、`flags` が有効です。  
ほかのイベントでは、`flags` が 0、`session_id` が空文字列、`user` の `kind` が `CPLAT_ACCOUNT_KIND_NONE` です。  
付加情報は値型であり、コールバックから戻った後もコピーして保持できます。

Table: セッションのイベントの付加情報

| 項目 | 内容 |
|---|---|
| `session_id` | セッション識別子です。Windows は 10 進のセッション番号、Linux は logind のセッション ID です。Linux で 64 [byte] に収まらないセッション ID の通知は配送せず、警告のトレースを出します。 |
| `user` | セッションのユーザーです。不明な場合は `kind` が `CPLAT_ACCOUNT_KIND_NONE` です。 |
| `flags` | リモートからのセッションの場合に `CPLAT_SERVICE_EVENT_FLAG_REMOTE` を設定します。Windows ではリモートの接続と切断に設定します。 |

### ログオフのユーザーの扱い

ログオフのイベントの `user` は、ログオンの時点 (またはサービスの開始の時点) に記録した値です。  
ログオフの通知の時点では、Windows では OS から得るユーザー名が空で、Linux でもセッションのユーザーを取得できません。そのため、OS へ問い合わせた値ではなく、記録した値を使います。  
記録がない場合と、ユーザーが不明な場合は、`kind` が `CPLAT_ACCOUNT_KIND_NONE` です。  
記録は、サービスの開始の時点にユーザーのいるセッションから作り、ログオンのたびに更新し、ログオフの配送の後に除きます。

### Linux のロックの制約

Linux のセッションのイベントは、systemd-logind のシグナル (`SessionNew`、`SessionRemoved`) と、セッションの `PropertiesChanged` (`Active`、`LockedHint`) から作ります。  
`Active` の変化の通知 (`PropertiesChanged`) も届きます。`SessionRemoved` の時点では、セッションのユーザーを取得できません。

ロックとロック解除は、デスクトップ環境が logind へロックの状態 (`LockedHint`) を伝えた場合だけ届きます。  
伝えない環境では、画面をロックしても `CPLAT_SERVICE_EVENT_SESSION_LOCK` と `CPLAT_SERVICE_EVENT_SESSION_UNLOCK` は届きません。

### 通知の対象

サービス以外のプロセスへのセッション変化の通知は提供しません。

`on_event` と `on_reload` の契約:

- 両 OS とも `on_run` とは別スレッド (Windows: SCM ハンドラー スレッド、Linux: イベント監視スレッド) から呼ばれるため、共有データへのアクセスには同期が必要です。
- OS 側の応答期限があるため短時間で戻る必要があります (Linux の delay inhibitor lock は logind の `InhibitDelayMaxSec`、既定 5 秒。Windows の pre-shutdown 猶予は既定 30 秒、`cplat_service_install_options.preshutdown_timeout` で変更可能)。
- `on_start` の成功後から `on_run` が戻るまでの間に呼び出しを開始します。開始済みの呼び出しは `on_stop` と並行実行中の場合があります。
- 動作段階の確認・更新と OS 通知は同一の通知ロック内で直列化し、停止中遷移後の `READY=1`・`RELOADING=1`・`WATCHDOG=1`・`SERVICE_RUNNING` を抑止します。`on_event`、`on_reload`、トレース出力は通知ロック外で実行します。

## ウォッチドッグ

ウォッチドッグが有効なサービスでは、`on_run` の進行を期限まで確認できない場合に、サービスを異常終了させます。  
既定の期限は 30 秒です。`cplat_service_install_options.watchdog_timeout` で変更または無効にできます。  
期限は、登録するときに決まります。変える場合は、サービスを登録し直してください。

### 進行の条件

`on_run` は、`cplat_service_wait_for_stop()` から戻った後、期限の半分より短い時間で、次の `cplat_service_wait_for_stop()` を呼びます。既定の期限では 15 秒未満です。`on_run` の開始から最初の呼び出しまでも同じです。  
時間のかかる処理では、途中で時間幅 0 の `cplat_service_wait_for_stop()` を呼びます。`cplat_service_stop_requested()` は、進行として数えません。

Table: ウォッチドッグの動作

| 項目 | Linux | Windows |
|---|---|---|
| 進行を確かめる間隔 | 期限の 1/4 | 期限の 1/4 |
| 終了させるもの | systemd (`SIGABRT`) | cplat (`RaiseFailFastException()` によるプロセスの異常終了) |
| 止まってから終了までの時間 | 期限の約 1.0 倍から 1.25 倍 | 期限の約 1.0 倍から 1.25 倍 |
| 終了の後の再起動 | 登録のときの設定に従う (既定は 5 秒後) | 同左 |
| 監視する期間 | 起動の完了から、停止の開始まで | 同左 |
| 休止していた時間 | 期限に数えない | 期限に数えない |
| `cplat_service_run_console()` | 監視しない | 監視しない |
| 戻らない `on_event` と `on_reload` | 期限切れになる | 検出しない |

- `disable_auto_restart` を指定したサービスは、異常終了した後、止まったままになります。
- サービスが自分で `cplat_service_request_stop()` を呼んだ後、`on_run` が期限まで戻らない場合も、異常終了させます。

### 休止の扱い (Linux)

ウォッチドッグが有効なサービスは、`on_event` を登録していなくても、logind の休止の通知 (`PrepareForSleep`) を受け取り、休止の遅延のロックを取得します。  
休止の開始の通知を受けると、`WATCHDOG_USEC=` を送信して期限を約 100 年に延ばしてから、`on_event` を呼びます。休止の終了の通知を受けると、期限を元の値に戻します。  
`on_event` を登録していないサービスも、開始のときに logind の応答を待ちます。logind が応答しない場合は、開始が最大で約 10 秒遅れます。

次の場合は、休止からの復帰の直後に終了される可能性が残ります。

- コンテナーなど、logind に接続できない環境で動かす場合
- logind から遅延のロックを取得できず、期限を延ばす前に休止が始まった場合
- `on_event` または `on_reload` が長く戻らず、休止の開始の通知を処理できない場合
- サービスの開始中または停止中に休止した場合。この間の期限 (`TimeoutStartSec=`、`TimeoutStopSec=`) は、ウォッチドッグとは別の期限です

休止の間に logind が異常終了し、終了の通知が届かない場合は、次の休止の終了またはサービスの再起動まで、期限が延びたままになります。

### 期限の保存と監視 (Windows)

`cplat_service_install()` は、期限をサービスのレジストリ キーに保存します。SCM には、期限を登録する項目がないためです。

```text
HKLM\SYSTEM\CurrentControlSet\Services\<サービス名>\Parameters
    CplatWatchdogTimeoutMilliseconds  REG_DWORD  30000
```

Table: サービスの開始のときに保存されている値と動作

| 保存された値 | 動作 |
|---|---|
| 1 以上 | その期限で監視します。 |
| なし | 監視しません。ウォッチドッグを無効にして登録したサービスと、期限を保存せずに登録したサービスが該当します。 |
| 0、`REG_DWORD` 以外、読み取りの失敗 | ERROR を記録し、`on_start` を呼ばずに終了します。 |

- `DWORD` のミリ秒に収まらない期限 (約 49.7 日を超える値) は、登録のときに `CPLAT_ERR_INVALID_ARGUMENT` で拒否します。
- 期限の保存に失敗した場合は、WARNING を記録し、登録を続けます。このサービスは監視しません。
- 監視のスレッドは、進行のない確認が続けて 4 回になると期限切れとします。時刻の差ではなく回数で数えるため、休止の長さだけでは期限切れになりません。
- 休止からの復帰の通知 (`PBT_APMRESUMEAUTOMATIC`、`PBT_APMRESUMESUSPEND`) を受けると、回数を数え直します。このため、監視するサービスは、`on_event` を登録していなくても電源の通知を受け付けます。
- 初めて進行のない確認が起きたときに WARNING を、期限切れのときに ERROR を記録します。`on_run` がトレースのロックを持ったまま止まった場合に備え、記録は別のスレッドで行い、1 秒以内に終わらなくてもプロセスを終了させます。
- 監視と記録のスレッドは、`on_stop` が終わった後、SCM へ停止を報告する前に終了させます。30 秒以内に終わらない場合は、プロセスを異常終了させます。

### モダン スタンバイの制限 (Windows)

モダン スタンバイは、画面を消した低電力の状態で、プロセスを少しだけ動かし続ける Windows の休止の方式です。  
この間、OS がサービスの実行を抑えるため、長い処理をしているサービスを、誤って終了させる可能性があります。避ける場合は、期限を長くするか、ウォッチドッグを無効にしてください。  
モダン スタンバイでの動作と、復帰の通知がサービスに届くかどうかは、実機で未確認です。

## Linux 固有の動作と動的 join 上限

- `cplat_service_prepare_run()` はスレッド生成前・トレーサー開始前に呼び出し、`SIGHUP` をブロックします。
- `cplat_service_install()` の既定オプション (`options == NULL` または `{0}`) は、`ExecStart=<exe> run`、`StartLimitIntervalSec=60`、`StartLimitBurst=5`、`Restart=on-failure`、`RestartSec=5`、`WatchdogSec=30`、`OOMScoreAdjust=-1000` (および systemd 248 以降で `ManagedOOMPreference=omit`) を生成します。
- 自動再起動有効時 (`disable_auto_restart == 0`) は、実効の `start_limit_burst`、`restart_delay`、`start_limit_interval` に対して、OS の単位へ変換する前の時間幅のまま `((burst - 1) * restart_delay) < start_limit_interval` (オーバーフロー検査込み) を検査し、不適合時は `CPLAT_ERR_INVALID_ARGUMENT` を返して登録を拒否します。
- 時間の項目は、マイクロ秒未満の正の端数を切り上げて出力します。秒の整数は単位なし (`RestartSec=5`)、ミリ秒の整数は `ms` 付き (`RestartSec=1500ms`)、それ以外は `us` 付きです。`watchdog_timeout` の制御種別が `CPLAT_TIMESPAN_CONTROL_DISABLED` の場合は `WatchdogSec=` を出力しません。
- `WATCHDOG_USEC` が設定されている場合、期限の 1/4 周期で `on_run` が `cplat_service_wait_for_stop()` を呼び続けているかを確認し、進行している間だけ `WATCHDOG=1` を送信します。
- 停止時のイベント監視スレッド終了待ち上限は既定 30000 [ms] です。`WATCHDOG_USEC` が 30 [s] 未満の場合は、`min(30000 [ms], watchdog_usec / 1000 [ms])` (下限 1000 [ms]) へ自動調整します。上限時間内に終了しない場合は `cplat_abort_at()` でプロセスを異常終了させます。

## 自動再起動の対応状況

Table: `cplat` サービス機能の自動再起動の対応状況

| 観点 | Linux | Windows |
|---|---|---|
| 異常終了時 (ウォッチドッグの期限切れを含む) の自動再起動 | `disable_auto_restart == 0` のとき `Restart=on-failure` / `RestartSec=<遅延>`、`StartLimitIntervalSec=<期間>` / `StartLimitBurst=<回数>` を出力します。 | `disable_auto_restart == 0` のとき `SERVICE_CONFIG_FAILURE_ACTIONS` (`SC_ACTION_RESTART`、遅延をミリ秒へ切り上げ) と `SERVICE_CONFIG_FAILURE_ACTIONS_FLAG` (`fFailureActionsOnNonCrashFailures = TRUE`) を設定します。 |
| 無効化 | `cplat_service_install_options.disable_auto_restart != 0` | `cplat_service_install_options.disable_auto_restart != 0` |
