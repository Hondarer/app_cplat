<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-23 07:54:18 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261223-cplat-windows-time-precision-overview.md`、`261223-cplat-windows-time-precision-discussion.md`、`261223-cplat-windows-time-precision-lightadr.md` (削除あり)
下流文書: `261223-cplat-windows-time-precision-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はその `← **CURRENT**` から再開します。
-->

# 261223 cplat Windows の時刻の精度 最終仕様

## 目的と範囲

Windows の cplat で、次の 3 つを改善します。

1. **単調時刻の軽量化**: `cplat_monotonic_time_now()` の、呼び出しごとの DLL の読み込みと関数の検索をなくします。
2. **待機の高分解能化**: 時間切れで戻る時刻が、約 15.6 ms の時計の刻みに左右されないようにします。
3. **UTC 時刻の詳細化**: `cplat_utc_time_now()` が、1 µs より細かい時刻を返すようにします。

公開関数の名前、引数、戻り値の型は変えません。Linux の動作も変えません。

### 対応する Windows

cplat は、Windows 10 1803 以降を前提にします。サーバー版では、Windows Server 2019 (1809) 以降です。  
それより古い Windows のための処理は持ちません。より新しい版が必要な機能 (コンソールの UTF-8 の扱いの 1903 以降など) は、機能ごとの記載を残します。

## 単調時刻

`cplat_monotonic_time_now()` は、`QueryUnbiasedInterruptTimePrecise` を直接呼び出します。

- `prod/libsrc/cplat/clock/monotonic_time.c` に `#pragma comment(lib, "mincore.lib")` を書き、リンクを指定します。
- `LoadLibraryW`、`GetProcAddress`、`FreeLibrary` の呼び出しと、関数が見つからない場合に `CPLAT_ERR_UNSUPPORTED` を返す処理を削除します。
- 休止の時間を含めないことと、値の単位 (100 ns) は変わりません。

> [!IMPORTANT]
> `mincore.lib` には、ほかの OS の関数も多く入っています。ビルドした `libcplat.dll` が新しく参照する DLL は、`api-ms-win-core-realtime-l1-1-1.dll` だけでなければなりません。ほかの関数の参照先が変わった場合は、リンクの指定を直します。

## UTC 時刻

`cplat_utc_time_now()` は、`GetSystemTimeAsFileTime` の代わりに `GetSystemTimePreciseAsFileTime` を呼び出します。Unix/POSIX epoch への変換は変えません。

## 待機

### 高分解能タイマーを使う待機

指定した時間で戻る待機のうち、次のものに高分解能タイマーを使います。長さによる使い分けはしません。

Table: 高分解能タイマーを使う待機

| 種類 | 対象 | ソース (`prod/libsrc/`) |
| --- | --- | --- |
| 時間が過ぎるのだけを待つ | `cplat_sleep()` | `cplat/sync/sync_windows.c` |
| 同上 | 期限付きのロックの再試行の間隔 (プロセス内のロック、アプリケーションのロック、プロセス間のロックと読み書きロック) | `cplat/sync/sync_windows.c` |
| 同上 | 待つソケットがない場合の待ち | `cplat/net/socket_windows.c`、`cplat/net/socket_watch_windows.c` |
| OS のハンドルを待つ | ソケットの監視の待ち (`cplat_socket_watch_wait_*`) | `cplat/net/socket_watch_windows.c` |
| 同上 | スレッドの終了待ち | `cplat/sync/sync_windows.c` |
| 同上 | プロセスの終了待ちと、子孫の管理を伴う実行の待ち | `cplat/runtime/process.c` |
| 同上 | 名前付きパイプの IPC の入出力の完了待ち | `cplat_ipc/ipc_transport_pipe_windows.c` |

次の待機は変えません。

- **無期限の待機**: タイマーを作りません。
- **即時の確認** (時間幅 0): タイマーを作りません。
- **OS のハンドルで待てない待機**: 条件変数、プロセス内の読み書きロック、`WSAPoll` を使うソケットと IPC の待ち、入出力完了ポートを使う IPC の待ちです。時間切れは、約 15.6 ms の刻みで遅れることがあります。
- **cplat が内部で見回る間隔**: 取り消しや匿名パイプの出力を確かめる間隔などです。

### 共通の処理

高分解能タイマーの扱いは、内部ヘッダー `prod/include_internal/cplat/sync/wait_timer_windows.h` の `static inline` 関数にまとめます。`libcplat` と `libcplat_ipc` の両方から使うためで、`cplat/clock/filetime_conv.h` と同じ形です。

- **作成**: `CreateWaitableTimerExW` に `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` を指定し、名前なしで作ります。アクセス権は `TIMER_MODIFY_STATE | SYNCHRONIZE` です。
- **作る時機**: 実際に待つ直前に作ります。すぐに取得できるロックや、すでにデータが届いているソケットでは作りません。
- **数と寿命**: 公開関数の 1 回の呼び出しにつき 1 つです。待ち直しと再試行の間は使い回し、戻る前に必ず閉じます。
- **待つ時間**: 残り時間を 100 ns 単位に切り上げ、相対時間として設定します。
- **待ち直し**: 起きたら単調時刻で期限を確かめ、期限より前なら残り時間で待ち直します。指定した時間より早く戻ることはありません。
- **ハンドルとの同時の待ち**: `WaitForMultipleObjects` に、待つハンドルを先、タイマーを最後に並べて渡します。終了や到着と時間切れが同時の場合は、終了や到着を優先します。ソケットの監視のイベントは最大 33 個で、タイマーを加えても上限の 64 個に収まります。
- **見回りの間隔との組み合わせ**: 見回りが必要な待機では、タイマーに期限までの時間を設定し、`WaitForMultipleObjects` の時間に見回りの間隔を渡します。

> [!NOTE]
> 高分解能タイマーの相対時間は、Windows 8 以降では低電力状態の時間を含みません。休止の時間を除いて数える cplat の期限と一致します。

### 期限付きのロックの再試行

再試行の間隔は、1 ms と残り時間の短いほうです。Linux と同じになります。待った後に必ずもう一度取得を試す動作は変えません。

### 失敗した場合

タイマーの作成、設定、待機に失敗した場合は、従来の待ちには切り替えず、OS のエラーを共通の結果コードに変換して返します。失敗の詳細を受け取る関数では、OS のエラー番号も渡します。

- ロックの取得では、取得していない状態で返します。
- プロセスとスレッドの待ちでは、対象を変えずに返します。呼び出し側は、もう一度待てます。
- パイプの入出力の完了待ちでは、いまの失敗の処理と同じく、入出力を取り消し、その完了を待ってから返します。

### 待機の失敗を確かめていない呼び出し元

`cplat_sleep()` の戻り値を見ていない製品とサンプルのコードは 5 か所です。このうち、待たずに繰り返し続けるおそれがある 1 か所だけを直します。

Table: 戻り値を見ていない呼び出し元の扱い

| 箇所 | 失敗した場合 | 扱い |
| --- | --- | --- |
| `app/porter` の `tcpServer_windows.c` (パイプを確認する周期) | 待たずに繰り返し続ける | 失敗したら `cplat_thread_yield()` を呼ぶ |
| `app/porter` の `porter-trace-config.c` (改名の再試行) | 決まった回数で終わる | 変えない |
| `app/porter` の `porter-test.c` (送信の再試行) | 決まった時間で終わる | 変えない |
| `app/porter` の `porter-test.c` (受信の遅れの再現) | 遅れが入らないだけ | 変えない |
| `app/process-orchestration-sample` の `main.c` (停止の再試行) | 決まった回数で終わる | 変えない |

## testfw の mock

次の 4 つを、`framework/testfw` に加えます。それぞれ、実際の関数の呼び出しを既定の動作にします。

- `QueryUnbiasedInterruptTimePrecise`
- `CreateWaitableTimerExW`
- `SetWaitableTimer`
- `GetSystemTimePreciseAsFileTime`

## 単体テスト

経過時間の上限で合否を決めるテストは作りません。時間の精度は、後の「Windows での測定」で確かめます。

- **単調時刻**: OS の関数が返した値の、秒とナノ秒への変換を確かめます。OS の関数を探せない場合のテストは削除します。
- **UTC 時刻**: 呼び出す関数の変更に合わせて、既存のテストを直します。
- **待機の設定**: 高分解能の指定でタイマーが作られ、残り時間が 100 ns 単位の負の値で設定されることを確かめます。
- **タイマーを作らない場合**: 無期限、時間幅 0、すぐに取得できるロック、データが届いているソケットを確かめます。
- **失敗**: 作成、設定、待機のそれぞれの失敗で、対応する結果コードが返ること、`Sleep` に切り替わらないこと、タイマーが閉じられることを確かめます。
- **優先順位**: 終了や到着と時間切れが同時の場合に、成功が返ることを確かめます。
- **待ち直し**: 期限より前に起きた場合に、残り時間で待ち直すことを確かめます。

## Windows での測定

変更の前と後に、同じマシンで、cplat の関数を通して測ります。

Table: 測定する項目

| 対象 | 条件 | 記録する値 |
| --- | --- | --- |
| `cplat_monotonic_time_now()`、`cplat_utc_time_now()` | 連続した呼び出し | 1 回あたりの時間 |
| `cplat_sleep()` | 1、5、16、100 ms | 指定との差の中央値、99 パーセンタイル、最大値 |
| ソケットの監視、スレッドの終了、プロセスの終了の時間切れ | 10 ms | 同上 |
| 期限付きのロック | 期限 1,000 ms に対し、10 ms 後に解放。待つスレッドは 1 と 8 | 解放から取得までの時間、CPU の使用量 |
| ハッシュ テーブルの更新 | `bench-hashtable` | 更新 1 回あたりの時間 |
| porter の送受信 | `porter-bench` | 処理件数 |

## 受入条件

| ID | 条件 | 確認方法 |
| --- | --- | --- |
| AC-01 | `cplat_monotonic_time_now()` が、DLL の読み込みと関数の検索を行わない | コードの確認と単体テスト |
| AC-02 | `libcplat.dll` が新しく参照する DLL が、`api-ms-win-core-realtime-l1-1-1.dll` だけである | 変更の前後の `dumpbin /imports` の比較 |
| AC-03 | `cplat_sleep()` の指定との差の中央値が、1、5、16、100 ms のすべてで 1 ms 未満である | Windows での測定 |
| AC-04 | ソケットの監視、スレッドの終了、プロセスの終了の時間切れ 10 ms で、指定との差の中央値が 1 ms 未満である | Windows での測定 |
| AC-05 | どの待機も、指定した時間より早く時間切れにならない | 単体テストと Windows での測定 |
| AC-06 | 期限付きのロックが、解放から取得まで中央値で 2 ms 以内である | Windows での測定 |
| AC-07 | タイマーの作成、設定、待機に失敗した場合に、エラーを返し、`Sleep` に切り替わらず、ハンドルが残らない | 単体テスト |
| AC-08 | `cplat_utc_time_now()` が `GetSystemTimePreciseAsFileTime` の値を返す | 単体テスト |
| AC-09 | `porter-bench` の処理件数が、測定ごとの変動の範囲を超えて下がらない。`bench-hashtable` の前後の値を報告する | Windows での測定 |
| AC-10 | cplat の全テストが Linux と Windows で成功し、新しい警告がない | 局所のテストと CI |

## 知見の反映

| 反映先 | 内容 |
| --- | --- |
| `app/cplat/docs/prerequisites.md` | cplat 全体の最小の版 (Windows 10 1803、Windows Server 2019) を加える。子孫の管理の行は、全体の版に含まれるため整理する |
| `app/cplat/docs/functional-spec/sync.md` | 有限の待機の遅れの説明を、高分解能タイマーを使う待機と、使わない待機に分ける |
| `app/cplat/docs/functional-spec/clock.md` | UTC 時刻の取得の細かさを加える。「高分解能タイマーによる周期実行」は、引き続き適用範囲外とする |
| `app/cplat/docs/api-cheatsheet.md` | 使う OS の関数と、待機の細かさ |
| `app/cplat/docs/link-policy.md` | `mincore.lib` を使う理由と、参照する DLL の確認方法 |
| 公開ヘッダー (`clock/monotonic_time.h`、`clock/utc_time.h`、`sync/sync.h`、`net/socket.h`、`runtime/process.h`) | 戻り値の説明と、待機の時間切れの細かさ |
| `app/porter/docs/architecture.md`、`app/porter/docs/protocol.md` | UTC 時刻を取得する Windows の関数の名前 |
| ソースのコメント | 高分解能タイマーと直接リンクの根拠の URL |

## 実施の順序

1. testfw の mock
2. 単調時刻と UTC 時刻
3. 待機の共通の処理と、`libcplat` の待機
4. `libcplat_ipc` の待機と、`tcpServer_windows.c` の修正
5. Windows での測定、文書、CI

コミットは、単調時刻、UTC 時刻、待機に分けます。porter の再編の実装が `libcplat` を使ってテストしている間は、`libcplat` を作り直しません。porter の実装の区切りに合わせて行います。
