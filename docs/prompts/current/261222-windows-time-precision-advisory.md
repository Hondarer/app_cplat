<!--
生成元: agree-before-implement スキルを参考に作成
文書種別: アドバイザリ (advisory)
最終更新日時: 2026-12-22 08:00:41 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53R38dVa59T2k2Xqy51
稼働 OS: Linux
上流文書: なし
下流文書: `261222-cplat-windows-timed-lock-overview.md` (期限付きのロック取得の修正だけを扱う案件)、`261223-cplat-windows-time-precision-overview.md` (残りの 3 項目を扱う案件)
再開手順: agree-before-implement の SKILL.md を環境内で探索して読み込み、この文書の「案件開始時に決定する事項」を起点に新規案件として検討してください。
-->

# 261222 Windows の時刻の詳細化 アドバイザリ

## 本文書の位置付けと合意状態

**最終仕様はユーザーと未合意です**。

本文書には、Windows での cplat の時刻取得と待機について、AI の調査結果、対応案の比較、推奨案を記録しています。対応の要否、対象範囲、方式、受け入れ条件は、案件開始時にユーザーと合意してください。

2026-12-22 に cplat のコミット `486a650` のソースと文書を調査しました。Windows 実機でのビルドと測定は行っていません。Microsoft Learn と devblogs のページは調査環境から直接取得できず、検索結果に含まれる記載で確認しました。実装前に原文を確認してください。

## 単調時刻は高精度で、待機と UTC 時刻が OS の刻みに依存する

Windows の時計の刻みは既定で約 15.6 ms です ([Idle Energy Efficiency Assessment](https://learn.microsoft.com/en-us/windows-hardware/test/assessments/results-for-the-idle-energy-efficiency-assessment))。cplat の各機能がこの刻みに依存するかどうかは、使用する API によって異なります。

Table: Windows での時刻取得と待機の現状

| 対象 | 使用する API | 時間の細かさ |
| --- | --- | --- |
| 単調時刻 (`cplat_monotonic_time_now`) | `QueryUnbiasedInterruptTimePrecise` | 値の単位は 100 ns。時計の刻みに依存しない |
| UTC 時刻 (`cplat_utc_time_now`) | `GetSystemTimeAsFileTime` | 値の単位は 100 ns だが、更新は時計の刻みごと |
| 指定時間の待機 (`cplat_sleep`) | `Sleep` | 時計の刻みごと |
| 期限付きのロック取得 | `Sleep` と取得の再試行 | 時計の刻みごと |
| 条件変数、プロセス内の読み書きロック、スレッドの待ち合わせ | `SleepConditionVariableSRW`、`SleepConditionVariableCS`、`WaitForSingleObject` | 時間切れは時計の刻みごと (推定)。通知による起床は刻みを待たない |

単調時刻の課題は、精度よりも取得 1 回あたりの処理量にあります。待機の課題は精度にあり、期限付きのロック取得には再試行が行われない問題もあります。

推奨する着手順は、期限付きのロック取得の修正、単調時刻の取得処理の軽量化、待機の高分解能化です。UTC 時刻の詳細化は、必要性を確認してから判断する独立した項目とします。

## 単調時刻は関数アドレスの再取得を省く

[monotonic_time.c](../../../prod/libsrc/cplat/clock/monotonic_time.c) の `cplat_monotonic_time_now` は、呼び出しのたびに `LoadLibraryW`、`GetProcAddress`、`FreeLibrary` を実行します。有限の期限を扱う待機は、期限の作成と残り時間の計算でこの関数を呼び出します。porter も送受信の処理から呼び出しています。時刻の読み取り自体に対して、モジュールの参照と関数の検索が余分な処理になっています。

Table: 関数アドレスの取得方式

| 方式 | 利点 | 注意点 |
| --- | --- | --- |
| アトミックなポインターに保持する (推奨) | `CPLAT_ERR_UNSUPPORTED` を返す契約を維持できる。取得後はポインターの読み取りだけで済む | 初回に複数のスレッドが重複して検索する場合がある。結果は同じ値になるため排他は不要 |
| `cplat_call_once` で 1 回だけ取得する | 検索が 1 回に限られる | 完了を待つスレッドが `DllMain` の中にいると、検索側の `LoadLibraryW` がローダー ロックを待ち、デッドロックするおそれがある |
| インポート ライブラリで静的にリンクする | 検索の処理が不要になる | 関数がない OS では cplat の読み込み自体が失敗し、`CPLAT_ERR_UNSUPPORTED` を返せない |

保持したアドレスを有効に保つため、取得に成功したモジュールは解放しません。

### 別の時計へは変更しない

`QueryPerformanceCounter` は、[スリープや休止状態の時間も含めて数えます](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps)。[時計・時刻の機能仕様](../../functional-spec/clock.md) の `CPLAT-CLOCK-FUNC-007` は、OS の休止時間を含めない単調時刻を求めているため、この要件を満たせません。

`QueryUnbiasedInterruptTime` は休止時間を除きますが、[精度は時計の刻みの範囲](https://learn.microsoft.com/en-us/windows/win32/api/realtimeapiset/nf-realtimeapiset-queryunbiasedinterrupttime) です。期限の計算に使用すると、残り時間の誤差が大きくなります。

## 待機には高分解能の待機可能タイマーを使用する

`cplat_sleep` は、残り時間をミリ秒に切り上げて `Sleep` に渡し、復帰後に期限を再確認します。[Sleep の説明](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleep) によると、時計の刻みより短い時間を指定した場合は、指定より早く復帰することがあります。cplat は残り時間があれば待ち直すため、要求より早く戻ることは防げますが、待ち直しで次の刻みまで遅れる可能性があります。

Table: 待機の精度を上げる方式

| 方式 | 精度 | 影響範囲 | 評価 |
| --- | --- | --- | --- |
| 高分解能の待機可能タイマー | 約 0.5 ms (Go での実測) | 待機を呼び出したスレッドだけ | 推奨 |
| `timeBeginPeriod(1)` | 約 1 ms (要求値) | プロセス全体 | cplat の内部では使用しない |
| 残り時間を CPU で繰り返し確認する | 0.5 ms 未満も可能 | 待機中の CPU 使用率が上がる | 対象外 |

待機可能タイマーは、`CreateWaitableTimerExW` に `CREATE_WAITABLE_TIMER_HIGH_RESOLUTION` を指定して作成します。この指定は [Windows 10 1803 以降](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createwaitabletimerexw) で使用できます。Go 1.23 は同じタイマーを採用し、[分解能が約 15.6 ms から約 0.5 ms に向上した](https://devblogs.microsoft.com/go/high-resolution-timers-windows/) と報告されています。

`timeBeginPeriod` は条件変数などの時間切れの精度も改善しますが、設定がプロセス全体に及び、消費電力が増える場合があります。Windows 11 では、[ウィンドウを持つプロセスが利用者から見えない状態になると、高い分解能が保証されません](https://learn.microsoft.com/en-us/windows/win32/api/timeapi/nf-timeapi-timebeginperiod)。必要とするアプリケーションが自身の責任で呼び出す設定とし、ライブラリからは変更しない案を推奨します。

### 待機処理の構成案

```c
/* 仮の構成。エラー処理と範囲の確認は省略しています。 */
HANDLE timer = CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                      TIMER_MODIFY_STATE | SYNCHRONIZE);

while (1)
{
    /* 期限までの残り時間を取得し、0 なら終了する。 */
    /* 100 ns 単位に切り上げた残り時間を、相対時間を表す負の値で渡す。 */
    due.QuadPart = -remaining_100ns;
    SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE);
    WaitForSingleObject(timer, INFINITE);
}

CloseHandle(timer);
```

- **期限の扱い**: 相対時間は [Windows 8 以降では低電力状態の時間を含みません](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setwaitabletimerex)。休止時間を除いて数える現在の期限と一致します。復帰後に期限を再確認する処理は維持します。
- **ミリ秒への切り上げ**: タイマーには 100 ns 単位で渡せるため、残り時間をミリ秒へ切り上げる必要がありません。`cplat_deadline_remaining` の結果から直接変換します。
- **未対応の OS**: タイマーを作成できない場合は `Sleep` へフォールバックします。Windows Server 2016 (1607) は 1803 より前の版のため、フォールバックの対象になる見込みです。[前提とする環境](../../prerequisites.md) への追記要否も検討します。

### タイマーは待機 1 回ごとに作成する案から始める

`cplat_sleep` の 1 回の呼び出し、またはロック待ち 1 回につきタイマーを 1 個作成し、待ち直しと再試行の間は再利用する案を推奨します。待機時間が 0.5 ms 以上であれば、作成と破棄の負荷は相対的に小さいと推測しますが、測定値はありません。

スレッドごとにタイマーを保持すると作成回数を減らせます。一方で、スレッド終了時と DLL の解放時にハンドルを閉じる処理が必要になります。CPython では、タイマーのハンドルを呼び出し間で保持する最適化が提案され、作成は待機時間に比べて十分に速いため不要とする意見が出ています ([bpo-21302](https://bugs.python.org/issue21302))。ハンドルの保持は、測定で作成の負荷が問題になった場合の候補とします。

高分解能のタイマーは、起床時刻を他のタイマーとまとめる OS の省電力の処理を妨げる可能性があります。長い待機にも一律に適用するか、一定時間以上の待機では `Sleep` を継続するかを、消費電力と動作の一貫性から決定します。

### 置き換えの対象にできる箇所

Table: Windows の待機箇所と高分解能化の可否

| 箇所 | 可否 | 理由 |
| --- | --- | --- |
| [sync_windows.c](../../../prod/libsrc/cplat/sync/sync_windows.c) の `cplat_sleep` | 可 | 時間の経過だけを待つ |
| 同ファイルの `cplat_local_lock_lock`、`app_lock_take`、`interprocess_lock_take` | 可 | 再試行の間隔として時間の経過を待つ |
| [socket_windows.c](../../../prod/libsrc/cplat/net/socket_windows.c) の `sleep_until_deadline` | 可 | 時間の経過だけを待つ。`cplat_sleep` と処理を共通化できる |
| [process.c](../../../prod/libsrc/cplat/runtime/process.c) のハンドルを待つ処理 | 条件付きで可 | `WaitForMultipleObjects` の対象にタイマーを追加する変更が必要 |
| 条件変数、プロセス内の読み書きロック | 不可 | 条件変数の待機にはタイマーのハンドルを渡せない。同期の方式の変更が必要 |
| `WSAPoll`、`GetQueuedCompletionStatus` を使用するネットワークと IPC の待機 | 対象外 | 入出力の完了では刻みを待たずに復帰する。時間切れの精度が必要になった時点で別途検討する |

## 期限付きのロック取得は再試行せずに時間切れになる

> [!NOTE]
> この節の問題は、案件 `261222-cplat-windows-timed-lock-overview.md` で修正しました (cplat 0b6921ab、2026-12-23)。再試行の間隔は `Sleep(1)` で、高分解能のタイマーとの組み合わせは行っていません。以下は、修正の前の調査の記録です。

`sync_windows.c` の `cplat_local_lock_lock`、`app_lock_take`、`interprocess_lock_take` は、コメントでは「1 [ms] 待機して期限まで繰り返す」と説明しています。実装では、`wait_deadline_timeout` が返す残り時間の全体を `Sleep` に渡しています。復帰した時点で期限が過ぎているため、ロックの取得を再試行せずに `CPLAT_ERR_TIMEOUT` を返します。

例えば、別のスレッドが保持しているロックを 1000 ms の期限で待つと、10 ms 後にロックが解放されても取得できません。`Sleep` が期限より早く復帰した場合に限り、再試行の機会があります。この動作はコードから判断したもので、実機では再現していません。

[sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) の対応する処理は、待機時間を 1 ms 以下に制限して再試行します。[同期の機能仕様](../../functional-spec/sync.md) も、期限までに取得できなかった場合に時間切れを通知すると定めています。Windows の動作は、この仕様と Linux の実装のどちらとも一致しません。

修正では、待機時間を残り時間と 1 ms の短いほうに制限します。`Sleep(1)` のままでは再試行の間隔が約 15.6 ms まで延びるため、高分解能のタイマーと組み合わせます。その場合、待機中のスレッド 1 つにつき毎秒最大約 1000 回の再試行が発生します。プロセス横断ロックでは `LockFileEx` の呼び出し回数も増えるため、CPU 使用率を測定して間隔を決定します。

時間切れの問題は精度の改善とは独立しているため、先に修正できます。待機の高分解能化だけを行うと、期限より早く復帰する場合が減り、再試行の機会がさらに少なくなります。

## UTC 時刻の詳細化は取得頻度への影響を確認する

[utc_time.c](../../../prod/libsrc/cplat/clock/utc_time.c) の `GetSystemTimeAsFileTime` を [GetSystemTimePreciseAsFileTime](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getsystemtimepreciseasfiletime) に置き換えると、1 us 未満の精度で UTC 時刻を取得できます。トレースの時刻など、短い間隔の出来事を UTC で比較する用途が候補になります。

取得の負荷は増加します。.NET の [2016 年の測定例](https://github.com/dotnet/coreclr/issues/5061) では、1 秒あたりの呼び出し回数が約 7000 万回から約 2800 万回に減っています。1 回あたりに換算すると、約 14 ns から約 36 ns への増加です。測定環境に依存するため、傾向を示す値として扱ってください。

`cplat_utc_time_now` はトレースのほか、[hashtable_modify.c](../../../prod/libsrc/cplat/hashtable/hashtable_modify.c) などのハッシュ テーブルの更新処理からも呼び出されます。変更する場合は `bench-hashtable` で前後の性能を比較します。全体を置き換える案のほか、精度が必要な用途に限って別の取得関数を提供する案も比較対象になります。

## 文書とテストへの影響

公開関数のシグネチャは変更しない想定です。待機の細かさを利用者に示す場合は、[api-cheatsheet.md](../../api-cheatsheet.md) と公開ヘッダーの説明を同じ変更で見直します。`clock.md` は「高分解能タイマーによる周期実行」を適用範囲外としています。待機の内部で高分解能のタイマーを使用することは周期実行の提供に当たらないと考えますが、案件開始時に解釈を確認します。

- **単調時刻のテスト**: [monotonicTimeTest.cc](../../../test/src/libcplatTest/clock/monotonicTimeTest/monotonicTimeTest.cc) は、`GetProcAddress` の mock から `nullptr` を返して未対応の場合を確認します。アドレスを保持すると、同じプロセスで先に取得が成功したテストの影響を受けます。保持した値をテストで初期化する手段か、テストの分離が必要です。
- **待機のテスト**: [syncSleepMsTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc) は Windows の経過時間を `GetTickCount64` で判定し、約 15 ms の誤差を許容しています。高分解能化の効果は、この判定では確認できません。
- **mock の追加**: testfw には `CreateWaitableTimerExW`、`SetWaitableTimer`、`LoadLibraryW`、`GetSystemTimePreciseAsFileTime` の mock がありません。タイマーの作成失敗とフォールバックを単体テストで確認するには、追加が必要です。
- **ロックのテスト**: 期限付きのロック取得で、期限前にロックが解放された場合に成功することを確認するテストを Windows にも追加します。

[時間判定テストの安定化](261220-cplat-timing-test-flakes-overview.md) の案件は、経過時間の上限で合否を決めるテストを新設しない方針です。待機の精度は単体テストの合否とせず、次の測定で確認します。

Table: Windows 実機での測定案

| 対象 | 条件 | 記録する値 |
| --- | --- | --- |
| 単調時刻の取得 | 変更の前後で連続して呼び出す。単一スレッドと複数スレッド | 1 回あたりの所要時間 |
| `cplat_sleep` | 1、5、16、100 ms を変更の前後で繰り返す | 要求時間に対する超過の中央値、99 パーセンタイル、最大値、CPU 使用率 |
| タイマーの作成方式 | 待機ごとの作成と、ハンドルの再利用 | 待機以外の処理に要した時間 |
| 期限付きのロック取得 | 期限 1000 ms に対して 10 ms 後に解放する。待機スレッド数を変える | 取得までの時間、再試行の回数、CPU 使用率 |
| UTC 時刻の取得 | `bench-hashtable` を変更の前後で実行する | 更新 1 回あたりの所要時間 |

待機が要求時間より早く終わらないことは、すべての条件で確認します。

## 案件開始時に決定する事項

1. **対象範囲**: 期限付きのロック取得の修正、単調時刻の軽量化、待機の高分解能化、UTC 時刻の詳細化のどこまでを対象とし、1 つの案件で扱うか分割するか。
2. **待機の適用範囲**: `cplat_sleep` とロックの再試行に限るか、`socket_windows.c` と `process.c` の待機も含めるか。長い待機にも一律に適用するか。
3. **再試行の間隔**: ロック取得の再試行を Linux と同じ 1 ms 以下とするか、CPU 使用率を考慮して別の間隔とするか。
4. **未対応の OS**: 高分解能のタイマーを作成できない場合に `Sleep` へフォールバックし、精度の差を文書で示すことでよいか。
5. **UTC 時刻の扱い**: 詳細化が必要な用途があるか。ある場合、全体を置き換えるか、別の取得関数を提供するか。
