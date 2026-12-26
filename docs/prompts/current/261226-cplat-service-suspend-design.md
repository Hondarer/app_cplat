<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-26 19:11:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53UCcynRuFpvpHwADCx
稼働 OS: Linux (WSL)
上流文書: `261226-cplat-service-suspend-overview.md`、`261226-cplat-service-suspend-discussion.md`、`261226-cplat-service-suspend-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261226 休止からの復帰とサービスの実機検証 最終仕様

## 目的

cplat のサービスが、Linux でも Windows でも次のように動くようにします。

- メインの処理が止まったサービスは、期限の後に自動で再起動されます。
- PC の休止から復帰したことを理由に、正常なサービスが終了されることはありません。

あわせて、単調時刻の契約、トークンでの起動に必要な特権、実機で分かった制約を、実際の動作に合わせます。実機検証の手順書も、そのまま実施できる内容に直します。

> [!NOTE]
> この文書の「設計の案」は、実装する側が選んだ細部です。

用語は次のとおりです。

- **ウォッチドッグ**: サービスのメインの処理が進んでいることを一定の時間ごとに確かめ、進んでいなければサービスを終了させる仕組みです。Linux では systemd、Windows では cplat が終了させます。
- **期限**: `watchdog_timeout` で指定する時間です。既定は 30 秒です。
- **進行**: `on_run` が `cplat_service_wait_for_stop()` を呼ぶこと、またはその中で待っていることです。
- **SCM**: Windows のサービスを管理する機能 (Service Control Manager) です。
- **logind**: Linux のログインと電源を管理するサービス (`systemd-logind`) です。

## 変更の一覧

Table: 変更の前後の動作

| 場面 | 変更前 | 変更後 |
| --- | --- | --- |
| Linux で、30 秒より長い休止から復帰する | 復帰の直後に強制終了される環境がある | 動き続ける |
| Windows で、`on_run` が途中で戻らなくなる | 「実行中」のまま処理だけが止まる | 期限の後に異常終了し、5 秒後に再起動される |
| 休止の間も OS の時計が進む環境での単調時刻 | 契約は「休止の時間を含めない」で、実際と異なる | 契約が実際の動作と一致する。動作は変わらない |
| Windows の管理者のプロセスが、トークンを指定して起動する | 別の起動方法に切り替わり、子が止まる可能性がある | `CPLAT_ERR_PERMISSION_DENIED` を返す |

公開の関数の宣言は、追加も変更もしません。変わるのは、上の表の動作と、ヘッダーの説明です。

## サービスのウォッチドッグの契約

### 両方の OS に共通の決まり

`on_run` は、`cplat_service_wait_for_stop()` から戻った後、期限の半分より短い時間で、次の `cplat_service_wait_for_stop()` を呼びます。既定の期限では 15 秒未満です。`on_run` の開始から最初の呼び出しまでも同じです。

```c
static int on_run(void *user_data)
{
    while (cplat_service_wait_for_stop(interval) == CPLAT_ERR_TIMEOUT)
    {
        update_records(); /* 期限の半分より短い時間で戻る。 */
    }
    return 0;
}
```

時間のかかる処理では、途中で時間幅 0 の `cplat_service_wait_for_stop()` を呼びます。`cplat_service_stop_requested()` は、進行として数えません。

`service.h` の `watchdog_timeout` の説明は、次のように変えます。

```c
cplat_timespan_setting
    watchdog_timeout; /**< on_run の進行がない場合に、サービスを異常終了させるまでの期限 (既定 30 [s])。無効も指定可。時間幅 0 は指定不可。 */
```

Table: ウォッチドッグの動作

| 項目 | Linux | Windows |
| --- | --- | --- |
| 進行を確かめる間隔 | 期限の 1/4 | 期限の 1/4 |
| 終了させるもの | systemd (`SIGABRT`) | cplat (プロセスの異常終了) |
| 止まってから終了までの時間 | 期限の約 1.0 倍から 1.25 倍 | 期限の約 1.0 倍から 1.25 倍 |
| 終了の後の再起動 | `install` の設定に従う (既定は 5 秒後) | 同左 |
| 監視する期間 | 起動の完了から、停止の開始まで | 同左 |
| 休止していた時間 | 期限に数えない | 期限に数えない |
| `cplat_service_run_console()` | 監視しない | 監視しない |

- `disable_auto_restart` を指定したサービスは、異常終了した後、止まったままになります。
- サービスが自分で `cplat_service_request_stop()` を呼んだ後、`on_run` が期限まで戻らない場合も、異常終了させます。
- 休止の後は、復帰してから期限の全長を数え直します。

### OS による違い

- **戻らない `on_event` と `on_reload`**: Linux では、生存の通知を送るスレッドで動くため、戻らなければ期限切れになります。Windows では検出しません。
- **期限の変更**: どちらの OS でも、期限は登録するときに決まります。変えるには、サービスを登録し直します。

## 休止からの復帰 (Linux)

### 動作

cplat は、休止の開始の通知を受けたら期限を実用上切れない長さへ延ばし、終了の通知を受けたら元に戻します。

```mermaid
sequenceDiagram
    participant L as logind
    participant C as cplat
    participant S as systemd
    L->>C: 休止の開始の通知
    C->>S: 期限を約 100 年に延ばす
    C->>C: on_event (POWER_SUSPEND)
    C->>L: 休止の遅延のロックを解放する
    Note over L,S: 休止
    L->>C: 休止の終了の通知
    C->>S: 期限を元の値に戻す (数え直し)
    C->>C: on_event (POWER_RESUME)
    C->>L: 休止の遅延のロックを取得し直す
```

Figure: 休止の開始から復帰までの順序

- 延ばす通知は `WATCHDOG_USEC=3153600000000000` です。0 と無限は使いません。systemd 239 は 0 を受け取っても、動いているタイマーを止めないためです。
- 戻す値は、起動のときに `sd_watchdog_enabled()` から得た値です。
- 休止に失敗した場合も、logind は終了の通知を送るため、期限は元に戻ります。

### 通知を受け取るサービス

いまは、`on_event` を登録したサービスだけが休止の通知を受け取ります。ウォッチドッグが有効なサービスは、すべて受け取るように変えます。

Table: 購読する通知と、取得する遅延のロック

| `on_event` | ウォッチドッグ | 購読する通知 | 遅延のロック |
| --- | --- | --- | --- |
| あり | 有効、無効のどちらも | 休止、シャットダウン、セッション (いまと同じ) | 休止、シャットダウン (いまと同じ) |
| なし | 有効 | 休止だけ | 休止だけ |
| なし | 無効 | なし。D-Bus に接続しない | なし |

`on_event` のないサービスも、開始のときに logind の応答を待つようになります。logind が応答しない場合、開始が最大で約 10 秒遅れます。

### 実装の方式

変更するファイルは `prod/libsrc/cplat/service/service_linux_events.c` と `service_linux.c`、内部ヘッダー `service_linux_events.h` です。次の方式は設計の案です。

- 休止の開始では、動作の段階と通知を守る既存のロックの中で「休止中」の印を立て、動作中の段階なら期限を延ばす通知を送ります。
- 休止の終了では、同じロックの中で印を下ろし、動作中の段階なら期限を戻す通知を送ります。
- 開始中と停止中の段階では、どちらの通知も送りません。systemd は、起動の途中でもこの通知を受け取ると監視を始めるためです。
- 印が立っている間に `READY=1` を送る場合は、`READY=1` と期限を延ばす通知を 1 つの通知文にまとめます。systemd は、`READY=1` を先に処理します。
- 次に進行を確かめる時刻は、予定していた時刻ではなく、現在の時刻から数えます。いまの方法では、時計が進む休止の後に、溜まった確認がまとめて実行されるためです。

期限の通知の送信に失敗した場合は、WARNING を記録してサービスを続けます。

Table: Linux で加える記録

| 場面 | レベル | 文言 (設計の案) |
| --- | --- | --- |
| `on_event` のないサービスが D-Bus に接続できない | WARNING | `D-Bus (system bus) に接続できないため、休止の間のウォッチドッグの期限の延長は無効です: %s` |
| 期限を延ばす通知を送れない | WARNING | `休止の前にウォッチドッグの期限を延ばせません: %s` |
| 期限を戻す通知を送れない | WARNING | `休止の後にウォッチドッグの期限を戻せません: %s` |

### 残る制限

次の場合は、休止からの復帰の直後に終了される可能性が残ります。

- コンテナーなど、logind に接続できない環境で動かす場合
- logind から遅延のロックを取得できず、期限を延ばす前に休止が始まった場合
- `on_event` や `on_reload` が長く戻らず、休止の開始の通知を処理できない場合
- サービスの開始中または停止中に休止した場合。この間の期限 (`TimeoutStartSec=`、`TimeoutStopSec=`) は、ウォッチドッグとは別の期限です。

休止の間に logind が異常終了し、終了の通知が届かない場合は、次の休止の終了またはサービスの再起動まで、期限が延びたままになります。

## 止まったサービスの検出 (Windows)

### 期限の保存

`cplat_service_install()` は、期限をサービスのレジストリ キーに保存します。SCM には、期限を登録する項目がないためです。保存の場所と名前は設計の案です。

```text
HKLM\SYSTEM\CurrentControlSet\Services\<サービス名>\Parameters
    CplatWatchdogTimeoutMilliseconds  REG_DWORD  30000
```

Table: 登録のときの動作

| `watchdog_timeout` の指定 | 動作 |
| --- | --- |
| 既定 | 30000 を保存する |
| 時間幅の指定 | ミリ秒へ切り上げて保存する |
| `DWORD` のミリ秒に収まらない時間幅 | `CPLAT_ERR_INVALID_ARGUMENT` を返し、登録しない |
| 無効 (`CPLAT_TIMESPAN_CONTROL_DISABLED`) | 値を保存しない |

- 保存に失敗した場合は、WARNING を記録し、`CPLAT_OK` を返します。説明文や自動再起動の設定に失敗した場合の、いまの扱いと同じです (設計の案)。
- `cplat_service_uninstall()` は変えません。Windows は、サービスを削除するとき、サービスのキーをサブキーごと削除します。

Table: 起動のときの動作

| 保存された値 | 動作 |
| --- | --- |
| 1 以上 | その期限で監視する |
| なし | 監視しない。以前の版の cplat で登録したサービスも、これに当たる |
| 0、`REG_DWORD` 以外、読み取りの失敗 | ERROR を記録し、`on_start` を呼ばずに終了する |

監視のスレッドを作れない場合も、`on_start` を呼ばずに終了します。監視の設定が正しくなければサービスを開始しない点は、Linux のいまの動作と同じです (設計の案)。

### 判定の方法

監視のスレッドは、期限の 1/4 ごとに進行を確かめます。進行のない確認が続けて 4 回になったら、期限切れとします。  
時刻の差ではなく回数で数えるため、休止の長さだけでは期限切れになりません。休止の間は、監視のスレッドも止まります。

次の細部は設計の案です。

- 休止からの復帰の通知 (`PBT_APMRESUMEAUTOMATIC`、`PBT_APMRESUMESUSPEND`) を受けたら、回数を 0 に戻します。復帰の後に、期限の全長を確保するためです。
- このため、監視するサービスは、`on_event` がなくても電源の通知 (`SERVICE_ACCEPT_POWEREVENT`) を受け付けます。`on_event` のないサービスへ、シャットダウンとセッションの通知は加えません。
- 監視するのは、SCM へ実行中 (`SERVICE_RUNNING`) を報告してから、停止の開始を報告するか、SCM から停止を要求されるまでです。

### 異常終了

期限切れになったら、ERROR を記録し、`RaiseFailFastException()` でプロセスを終了させます (設計の案)。

- この関数は、例外の処理を経由せずにプロセスを終了させ、Windows エラー報告が有効なら、その記録も残します。止まった箇所を後から調べる手がかりになります。戻った場合に備え、直後に `TerminateProcess()` も呼びます。
- 既存の `cplat_abort_at()` は使いません。標準エラー出力への書き込みや、利用側が登録したコールバックが止まると、終了できないためです。
- 記録は、監視のスレッドとは別の、あらかじめ作ったスレッドで書きます。`on_run` がトレースのロックを持ったまま止まると、記録も止まるためです。監視のスレッドは、記録を最長で 1 秒待ち、終わらなくてもプロセスを終了させます。

Table: Windows で加える記録

| 場面 | レベル | 文言 (設計の案) |
| --- | --- | --- |
| 進行のない確認が初めて起きた (1 回だけ) | WARNING | `on_run が cplat_service_wait_for_stop() を呼んでいません。この状態が続くと、ウォッチドッグの期限 (%lu [ms]) でプロセスを異常終了します。` |
| 期限切れ | ERROR | `on_run の進行がウォッチドッグの期限 (%lu [ms]) までなかったため、プロセスを異常終了します。` |
| 期限の読み取りの失敗 | ERROR | `ウォッチドッグの期限を読み取れません (エラー コード: %lu)。サービスを開始しません。` |
| 期限の値の誤り | ERROR | `ウォッチドッグの期限の値が正しくありません。サービスを開始しません。` |
| 監視のスレッドの作成の失敗 | ERROR | `ウォッチドッグの監視を開始できません。サービスを開始しません。` |
| 登録での保存の失敗 | WARNING | `ウォッチドッグの期限を保存できません (エラー コード: %lu)。止まったサービスの検出は無効です。` |

監視と記録のスレッドは、`on_stop` が終わった後、SCM へ停止を報告する前に終了させます。終了を最長で 30 秒待ち、終わらない場合は、同じ方法でプロセスを異常終了させます。

### モダン スタンバイ

モダン スタンバイは、画面を消した低電力の状態で、プロセスを少しだけ動かし続ける Windows の休止の方式です。

- Windows は、この間、サービスの実行を 30 秒ごとに 1 秒以下へ抑えます。Windows 11 24H2 以降は、サービスを止めることもあります。
- 監視のスレッドも同じように抑えられるため、休止の長さだけでは期限切れになりません。
- 実行を抑えられた状態で長い処理をしているサービスを、誤って終了させる可能性は残ります。
- 検証機ではモダン スタンバイを使えないため、この動作は確かめられません。復帰の通知がサービスに届くかどうかも未確認です。`service.h` と `service-events.md` に、未確認であることを書きます。

避けたい場合は、期限を長くするか、`watchdog_timeout` を無効にします。

### 実装の方式

変更するファイルは次のとおりです。ファイルの分け方は設計の案です。

- `prod/libsrc/cplat/service/service_windows.c`: 期限の保存、受け付ける通知、監視の開始と終了
- `prod/libsrc/cplat/service/service_windows_watchdog.c` (新規): 期限の読み取り、監視のスレッド、記録のスレッド、異常終了
- `prod/include_internal/cplat/service/service_windows_watchdog.h` (新規): 上の内部の関数の宣言

進行の判定には、Linux と共通の `cplat_internal_service_on_run_made_progress()` を使います。

## 単調時刻の契約

`cplat_monotonic_time_now()` と、時間を指定した待機の実装は変えません。契約を次のように改めます。

> 通常のスレッド待機中は進み、OS が休止として時計を止めた時間を含めない単調時刻を提供します。

時計を止めない休止では、休止の時間も経過に含まれます。この場合、休止より短い待機は、復帰の直後に終わります。どちらになるかは、機器、OS、休止の方式によります。cplat は見分けられません。

Table: 30 秒の待機の途中で約 1 分休止させた結果

| 環境 | 待機の終わり |
| --- | --- |
| Windows 11 の仮想マシン (休止状態) | 休止を除いて約 30.0 秒待った後 |
| Oracle Linux 9.9 の仮想マシン (`systemctl suspend`) | 復帰の直後 |

## トークンでの起動 (Windows)

### 動作

`cplat_process_options` の `identity.token` を指定した `cplat_process_start()` は、`CreateProcessAsUserW` だけを使います。呼び出し元に必要な特権がない場合は、`CPLAT_ERR_PERMISSION_DENIED` を返します。プログラムは起動しません。

Table: 呼び出し元と使う関数

| 呼び出し元 | トークンを指定した `cplat_process_start()` | `cplat_process_windows_start_with_logon()` |
| --- | --- | --- |
| LocalSystem のサービス | 使える | 使えない (OS の制約) |
| 管理者として実行したプロセス | `CPLAT_ERR_PERMISSION_DENIED` | 使える |
| 一般ユーザーのプロセス | `CPLAT_ERR_PERMISSION_DENIED` | 使える |

表の管理者と一般ユーザーは、「プロセス レベル トークンの置き換え」(`SeAssignPrimaryTokenPrivilege`) の特権を与えていない、通常の設定の場合です。

トークンを指定した起動では、コマンド ラインの 1,024 文字の制限がなくなります。`cplat_process_windows_start_with_logon()` の制限は残ります。

### 実装の方式

- `prod/libsrc/cplat/runtime/process.c`: `create_process_with_token()` と、`create_launch_process()` の切り替え、切り替えだけに使う引数を削除します。
- `prod/include_internal/cplat/runtime/process_internal.h`: `allow_token_fallback` を削除します。設定している `session_windows.c` と `session_linux.c` からも除きます。

## 互換性への影響

Table: 動作が変わる使い方と直し方

| 使い方 | 変更後に起きること | 直し方 |
| --- | --- | --- |
| Windows のサービスの `on_run` が、`cplat_service_wait_for_stop()` を期限の半分より短い間隔で呼ばない | 新しい版でサービスを登録し直すと、期限ごとに再起動される | 処理の途中で時間幅 0 の `cplat_service_wait_for_stop()` を呼ぶ。または、期限を長くするか無効にする |
| Windows の `install` で、`DWORD` のミリ秒に収まらない `watchdog_timeout` を指定する | `CPLAT_ERR_INVALID_ARGUMENT` を返す | 収まる値 (約 49.7 日以下) にするか、無効にする |
| Windows の管理者のプロセスが、トークンを指定して起動する | `CPLAT_ERR_PERMISSION_DENIED` を返す | `cplat_process_windows_start_with_logon()` を使う |
| 通常のユーザー アカウントで動く Windows のサービスが、トークンを指定して起動する | 上と同じ | 上と同じ。または、サービスのアカウントに「プロセス レベル トークンの置き換え」の特権を与える |

- `cplat_process_windows_start_with_logon()` は、子孫のプロセスをまとめて終了させる指定に対応していません。
- Windows で登録済みのサービスは、登録し直すまで、いまの動作のままです。
- `app/service-sample` は、1 秒ごとに `cplat_service_wait_for_stop()` を呼ぶため、変更は不要です。

## 文書とコメントへの反映

Table: 変更する文書とコメント

| 対象 | 内容 |
| --- | --- |
| `prod/include/cplat/service/service.h` | ウォッチドッグの説明を両方の OS に共通の契約に改める。Windows の期限切れの動作、休止の扱い、モダン スタンバイの制限、`install` の範囲外のエラーを加える |
| `docs/functional-spec/service.md` | 下の「サービスの機能仕様」のとおり |
| `docs/service-events.md` | ウォッチドッグと自動再起動の節に Windows の動作と休止の扱いを加える。ログオフとロックの節の「未確認」を、下の「実機で分かった制約」の内容に直す |
| `prod/include/cplat/clock/monotonic_time.h`、`prod/include/cplat/sync/sync.h` | 単調時刻と待機の契約を改める |
| `docs/functional-spec/clock.md`、`docs/functional-spec/sync.md` | `CPLAT-CLOCK-FUNC-007` を上の契約に改める (UUID は維持)。前提と制約に、時計を止めない休止の扱いを加える |
| `prod/include/cplat/runtime/process.h`、`prod/include/cplat/account/account_token_windows.h`、`prod/include/cplat/session/session.h` | 切り替えと 1,024 文字の制限の説明を除き、必要な特権と、代わりに使う関数を書く |
| `docs/functional-spec/runtime.md` | 「別の経路で起動し直します」を、権限不足を返す説明に改める |
| `docs/api-cheatsheet.md` | 上のすべての変更を反映する |

### サービスの機能仕様

- `CPLAT-SERVICE-FUNC-010` を次の内容に改めます。対象の OS を広げる具体化のため、UUID は維持します (設計の案)。
    - 「cplat のサービス機能は、OS のサービス マネージャー管理下でメイン ループの進行を期限まで確認できない場合、サービスを異常終了させ、自動再起動の設定に従って再起動させます。」
- `CPLAT-SERVICE-FUNC-011` を新しい UUID で加えます (設計の案)。
    - 「cplat のサービス機能は、休止していた時間を生存監視の期限に数えず、休止からの復帰を理由にサービスを終了させません。」
- 前提と制約に、logind に接続できない環境とモダン スタンバイの制限を加えます。

### 実機で分かった制約

次の内容を、対応するヘッダーと文書に書きます。

- **Windows のパスワードなしのトークン** (`cplat_account_token_from_id()` など): 別の機器のネットワーク共有は使えません。DPAPI と EFS は、同じユーザーが先にパスワードでログオンしていれば使える場合がありますが、再起動の直後は失敗します。
    - 反映先: `account_token.h`、`session_windows.h`、`account.md`、`session.md`、`api-cheatsheet.md`
- **Windows のログオフ**: ログオフの通知の時点では、OS から得るユーザー名が空です。cplat がログオンの時点に記録したユーザーを渡す、いまの動作は変えません。
    - 反映先: `service-events.md`
- **Linux のセッションの通知**: `Active` の変化の通知は届きます。`SessionRemoved` の時点では、ユーザーを取得できません。
    - 反映先: `service-events.md`
- **Linux の GUI の起動**: GNOME の Xorg のセッションでは、利用側が `DISPLAY` を指定する必要があります。`XAUTHORITY` は不要でした。GNOME の Wayland のセッションでは、追加の指定なしで表示できました。確認した環境 (Oracle Linux 9.9、systemd 252) を添えます。
    - 反映先: `session.h`、`session.md`、`api-cheatsheet.md`

## 実機検証の手順書

### 2 つの手順書に共通の変更

対象は `docs/service-systemd-manual-verification.md` と `docs/account-session-manual-verification.md` です。

- 一時ディレクトリを `/tmp` から `/var/tmp` に変えます。
- 準備の節に `getenforce` での確認を加えます。`Enforcing` の場合は、systemd から起動する実行ファイルに `chcon -t bin_t` を実行します。

### systemd の手順書

- **S2 (起動回数の制限)**: `Result=start-limit-hit` を条件から除きます。systemd は、直前の起動の失敗の結果を上書きしないためです。次のすべてを満たせば合格とします。
    - `ActiveState=failed` と `Result=exit-code`
    - journal の `Start request repeated too quickly.`
    - その後の起動の拒否と、`reset-failed` の後の起動の受け付け
    - 止まるまでの時間の目安は、約 20 秒から約 26 秒に直します。
- **S7 (停止が終わらないサービス)**: `gdb` のスクリプトを削除し、確認用プログラム `svcverify` に 2 つの条件を加えます。条件の名前は設計の案です。`gdb` は S6 で使うため、必要な環境には残します。
    - `hangreload`: `on_reload` が 100 秒戻りません。`systemctl kill --signal=HUP` の直後に停止し、約 30 秒で `SIGABRT` により終了することと、journal の「イベント監視スレッドが 30000 [ms] 以内に終了しないため」を確かめます。
    - `hangstop`: `on_stop` が戻りません。停止し、約 90 秒で `SIGKILL` により終了することを確かめます。
- **S8 (休止の間の期限の延長、新規)**: 手順書の偽の logind を使い、`WatchdogSec=30s` のサービスで、次の順に確かめます。
    1. 休止の開始を通知し、プロセスを `SIGSTOP` で 40 秒止めます。
    2. `SIGCONT` を送り、休止の終了を通知します。
    3. `NRestarts=0` で、メイン PID が変わらないことを確かめます。
    4. 通知をせずに再び `SIGSTOP` で止め、期限切れで再起動されることを確かめます。
- **S9 (実際の休止、新規)**: `systemctl suspend` で 40 秒より長く休止させ、復帰の後に `NRestarts=0` で、メイン PID が変わらないことを確かめます。

S8 と S9 は、`on_event` のあるサービスと、ないサービスの両方で行います。`svcverify` に、`on_event` のない条件 `noevent` を加えます。

> [!NOTE]
> S8 の手順は、期限を延ばす通知を送る小さなプログラムと systemd 239 で試しました。期限を 3 秒にして 7 秒止めると、延ばした場合は動き続け、延ばさない場合は再起動されました。cplat を使った確認は、実装の後に行います。

### アカウントとセッションの手順書

- 付録の `main` で、`service` と `service-events` の分岐の先頭に `cplat_service_prepare_run()` を加えます。失敗した場合は、終了コード 1 で終わります。
- 付録の `result_name` に `CPLAT_ERR_TIMEOUT` を加えます。
- M6 の手順 4 の表示の例を、`detail.domain=0 detail.code=0` に直します。
- M3 に、管理者として実行したプロセスからの確認を加えます。トークンでの起動は `CPLAT_ERR_PERMISSION_DENIED` になり、名前とパスワードでの起動は子の出力を読めることを確かめます。

### Windows のサービスの手順書

`docs/service-windows-manual-verification.md` を新しく作り、`docs/README.md` からリンクします (設計の案)。

Table: Windows のサービスの確認項目

| 項目 | 確かめること |
| --- | --- |
| W1 | `on_run` が止まるサービスが、30 秒から 38 秒ほどで異常終了し、終了の 5 秒後に再起動される。cplat の ERROR と、システムのイベント ログの記録 (イベント ID 7031) が残る |
| W2 | 期限を無効にして登録すると、レジストリに値がなく、`on_run` が止まっても終了されない |
| W3 | 登録を解除すると、`Parameters` を含むサービスのキーが消える |
| W4 | 正常なサービスが、期限より長い休止状態 (S4) から復帰しても終了されず、プロセス ID が変わらない。`on_event` のあるサービスと、ないサービスで行う |
| W5 | W4 の後に `on_run` を止めると、期限切れで再起動される |

Windows エラー報告の処理により、W1 の再起動までの時間は延びる可能性があります。測った値を記録します。

## テスト

### 単体テスト

`test/src/libcplatTest` のテストを変更します。

Table: 単体テストで確かめること

| 対象 | OS | 内容 |
| --- | --- | --- |
| `service/serviceLinuxEventsTest` | Linux | 休止の開始で、`on_event` より先に延長を送る。終了で元の値を送る。開始中と停止中は送らない。休止中の `READY=1` に延長を付ける。`on_event` とウォッチドッグの組み合わせごとに、購読とロックが表のとおりになる。次の確認の時刻を現在の時刻から決める。送信と接続の失敗でもサービスを続ける |
| `service/serviceWindowsTest` | Windows | 期限の保存 (既定、指定、無効、範囲外、書き込みの失敗)。読み取り (値なし、0、型の誤り、失敗)。`on_event` の有無と監視の有無による、受け付ける通知 |
| `service/serviceWindowsWatchdogTest` (新規) | Windows | 進行があれば続ける。続けて 4 回なければ終了させる。3 回の後に進行か復帰の通知があれば数え直す。実行中でなければ数えない。記録が 1 秒で終わらなくても終了させる |
| `runtime/processTest` | Windows | 特権がない場合に権限不足を返し、`CreateProcessWithTokenW` を呼ばない。1,024 文字を超えるコマンド ラインをトークンで起動できる。切り替えのテストは削除する |
| `session/sessionLinuxTest`、`session/sessionWindowsTest` | 両方 | 削除した `allow_token_fallback` の確認を除く |

testfw の `mock_windows` に、`RegCreateKeyExW`、`RegSetValueExW`、`RegGetValueW`、`RegCloseKey`、`RaiseFailFastException` を加えます。

### 実機での確認

検証機は別の案件の評価に使われているため、検証機での確認は、その評価が終わってから始めます。それまでは、WSL での確認だけを行います。

Table: 実機での確認の順序

| 順 | 環境 | 確かめる項目 | 備考 |
| --- | --- | --- | --- |
| 1 | WSL (systemd 239) | S2、S7、S8、M9 のサービスの起動と停止 | 検証機の空きを待たずに行う |
| 2 | cmk-lab1 (Oracle Linux 9.9) | SELinux の準備の手順と、S1、S2、M9 | M9 はログオンのイベントまで確かめる |
| 3 | cmk-lab1 | S9 | 復帰には、画面のキー入力が必要。タイマーでの復帰は働かない |
| 4 | cmk-lab3 (Windows 11) | W1、W2、W3、M3 の管理者からの起動 | |
| 5 | cmk-lab3 | W4、W5 | 最後に行う。休止状態を有効にし、動的メモリを無効にする |
| 6 | 使った検証機 | 確認用のサービスとファイルの削除、設定の復元 | |

- 始める前に、検証機を使う案件の評価の終了を確かめ、復元に使うチェックポイントを用意します。
- 前の項目が不合格の場合は、原因を直してから次へ進みます。順の 4 以降は、順の 2 と 3 の結果を待たずに行えます。
- cmk-lab3 は、前回の休止状態からの復帰で、7 回のうち 3 回 Windows が異常終了しました (停止コード 0x7E)。同じ失敗は cplat の不具合と区別して記録し、復帰できた回で判定します。
- モダン スタンバイは、どの検証機でも確かめられません。

## 受入条件

1. Linux で、期限より長い休止から復帰したサービスが終了されない。`on_event` のあるサービスと、ないサービスの両方で、S8 と S9 に合格する。
2. Linux で、復帰した後に `on_run` が止まると、元の期限で再起動される (S8)。
3. Windows で、`on_run` が止まったサービスが期限の後に異常終了し、既定の設定では再起動される (W1)。
4. Windows で、期限より長い休止状態から復帰したサービスが終了されず、その後の監視も働く (W4、W5)。
5. Windows で、期限を無効にしたサービスと、期限の値がないサービスは監視されない (W2 と単体テスト)。
6. 単調時刻と待機の契約が、ヘッダー、機能仕様、API の一覧で同じ内容になっている。実装は変わっていない。
7. Windows で、特権のない呼び出し元がトークンで起動すると `CPLAT_ERR_PERMISSION_DENIED` になり、`CreateProcessWithTokenW` を呼ぶコードが cplat に残っていない。
8. 管理者のプロセスから `cplat_process_windows_start_with_logon()` で起動した子の出力を読める (M3)。
9. S2 と S7 が改めた手順で合格し、S7 の手順に `gdb` が残っていない。
10. SELinux が `Enforcing` の検証機で、改めた準備の手順により S1、S2、M9 を実施できる。
11. 付録の確認用プログラムが、修正を加えずに M9 のサービスを開始できる。
12. 実機で分かった制約と、モダン スタンバイが未確認であることが、対応する文書に書かれている。
13. Linux と Windows の対象の単体テストがすべて成功し、内容のある `.warn` ファイルが増えていない。
14. `check_functional_spec.py` が成功する。

## 作業の順序

1. トークンでの起動の変更と、`processTest`、`sessionLinuxTest`、`sessionWindowsTest` の修正
2. Linux の休止の扱いと、`serviceLinuxEventsTest` の追加
3. testfw の mock の追加
4. Windows の監視と、そのテストの追加
5. ヘッダー、機能仕様、`service-events.md`、`api-cheatsheet.md` の更新 (単調時刻の契約と、実機で分かった制約を含む)
6. 3 つの手順書の変更と作成
7. 変更した範囲の `make` と `make test`。Windows のテストは、Windows の環境か CI で行う
8. WSL での確認 (順の 1)
9. 検証機の空きを確かめた後、検証機での確認 (順の 2 から 6)
10. 手順書への結果の記録と、受入条件の確認
