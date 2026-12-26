<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261222-windows-time-precision-advisory.md`
下流文書: `261223-cplat-windows-time-precision-discussion.md`、`261223-cplat-windows-time-precision-lightadr.md`、`261223-cplat-windows-time-precision-design.md`、`261223-cplat-windows-time-precision-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261223 cplat Windows の時刻の精度 全体管理

## 案件の識別

検討 ID: 261223-cplat-windows-time-precision

検討用 Markdown の版: 3

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (アドバイザリの確認、Microsoft Learn の原文の確認、Windows の実測)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261223-cplat-windows-time-precision-discussion.md#q-001-この案件で扱う範囲) から [Q-008](261223-cplat-windows-time-precision-discussion.md#q-008-utc-時刻の取得方法)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録 (Q-001 から Q-008)
    - ✅ 1.4. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
    - ✅ 1.5. 食い違いの再確認 ([Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか)) の回答の受付と反映
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261223-cplat-windows-time-precision-design.md`) の作成
    - ✅ 3.2. 受入条件と整合性の確認
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. 変更の前の Windows での測定
    - ✅ 4.2. `framework/testfw` の mock 4 つの追加
    - ✅ 4.3. 単調時刻 (`clock/monotonic_time.c`) と UTC 時刻 (`clock/utc_time.c`) の変更と単体テスト
    - ✅ 4.4. 待機の共通の処理 (`include_internal/cplat/sync/wait_timer_windows.h`) と、`sync/sync_windows.c`、`net/socket_windows.c`、`net/socket_watch_windows.c`、`runtime/process.c` の変更と単体テスト
    - ✅ 4.5. `cplat_ipc/ipc_transport_pipe_windows.c` と `app/porter` の `tcpServer_windows.c` の変更
    - ✅ 4.6. 正本ドキュメント・コード コメントへの永続的知見の反映
    - ✅ 4.7. 局所テスト、機械的検証、変更の後の Windows での測定、CI
    - ✅ 4.8. 受入条件 (AC-01 から AC-10) への適合確認
    - ✅ 4.9. 簡易 ADR (`lightadr.md`) の最終確認
    - ✅ 4.10. 残課題一覧 (`backlog.md`) の再構築と整理
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の Windows の時刻の取得と待機の実装、公開ヘッダーの説明、関係する文書とテスト、`framework/testfw` の mock (細目は最終仕様で確定)

今回の対象範囲: 単調時刻の軽量化、待機の高分解能化、UTC 時刻の詳細化の 3 つ。Windows の最小の版は 10 1803 とし、過去のプラットフォームのための処理はなるべく持たない

書き込み可能な検討文書: この文書、検討用 Markdown (`discussion.md`)、簡易 ADR (`lightadr.md`)、残課題一覧 (`backlog.md`、必要時)

参照資料と版:

- [アドバイザリ](261222-windows-time-precision-advisory.md) (2026-12-22)
- [時計・時刻の機能仕様](../../functional-spec/clock.md)、[同期の機能仕様](../../functional-spec/sync.md)、[前提とする環境](../../prerequisites.md)
- Microsoft Learn、Go、CPython の公開の説明 (2026-12-23 に原文を確認。URL は各質問に記載)

### 着手前の実測

2026-12-23 に、Windows 11 (10.0.26300) の 1 台で、PowerShell から OS の関数を直接呼び出して測りました。管理者権限と設定の変更はありません。待機は 30 回から 150 回、取得の時間は 2 万回から 20 万回の平均です。cplat を通した測定ではないため、実装の後に cplat の関数で測り直します。

| 対象 | 結果 |
| --- | --- |
| `Sleep` の 1、5、16、100 ms (中央値) | 15.57、15.54、31.03、109.65 ms |
| 高分解能タイマーの 1、5、16、100 ms (中央値) | 1.54、5.51、16.48、100.41 ms |
| ハンドルの待ち、`WSAPoll` の時間切れ 10 ms (中央値) | 15.62、15.61 ms |
| ハンドルと高分解能タイマーを一緒に待つ 10 ms (中央値) | 10.10 ms |
| 条件変数の時間切れ 1 ms (中央値) | 15.52 ms |
| 高分解能タイマーの作成と破棄 | 約 1,430 ns |
| DLL の読み込み、関数の検索、解放 | 約 4,600 ns |
| `QueryUnbiasedInterruptTimePrecise` | 約 30 ns |
| `GetSystemTimeAsFileTime`、`GetSystemTimePreciseAsFileTime` | 約 17 ns、約 31 ns |

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | [Q-001](261223-cplat-windows-time-precision-discussion.md#q-001-この案件で扱う範囲) |
| 範囲・境界 | 確認済み | [Q-001](261223-cplat-windows-time-precision-discussion.md#q-001-この案件で扱う範囲)、[Q-004](261223-cplat-windows-time-precision-discussion.md#q-004-高分解能タイマーを使う待機の範囲)、[Q-005](261223-cplat-windows-time-precision-discussion.md#q-005-長い待機にも高分解能タイマーを使うか) |
| 入力・根拠 | 確認済み | アドバイザリ、公開の説明の原文、着手前の実測 |
| 整合性・依存関係 | 確認済み | [Q-006](261223-cplat-windows-time-precision-discussion.md#q-006-期限付きのロックの再試行の間隔)、[Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか)。porter の再編の実装中は `libcplat` を作り直さないため、実装の時期を調整する |
| 実現性・例外 | 確認済み | [Q-003](261223-cplat-windows-time-precision-discussion.md#q-003-待機の精度を上げる方法)、[Q-007](261223-cplat-windows-time-precision-discussion.md#q-007-高分解能タイマーを作れない場合の動作) |
| 受入条件・検証 | 確認済み | [Q-008](261223-cplat-windows-time-precision-discussion.md#q-008-utc-時刻の取得方法)。経過時間の上限で合否を決めるテストは新設しない ([時間判定テストの安定化](261220-cplat-timing-test-flakes-overview.md) の方針)。精度は Windows での測定で確かめる |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261223-cplat-windows-time-precision-discussion.md#q-001-この案件で扱う範囲) | この案件で扱う範囲 | 解決済み | なし | LADR-001 |
| [Q-002](261223-cplat-windows-time-precision-discussion.md#q-002-単調時刻の-os-の関数を呼び出す方法) | 単調時刻の OS の関数を呼び出す方法 | 解決済み | Q-001、Q-009 | LADR-007 |
| [Q-003](261223-cplat-windows-time-precision-discussion.md#q-003-待機の精度を上げる方法) | 待機の精度を上げる方法 | 解決済み | Q-001 | LADR-002、LADR-003 |
| [Q-004](261223-cplat-windows-time-precision-discussion.md#q-004-高分解能タイマーを使う待機の範囲) | 高分解能タイマーを使う待機の範囲 | 解決済み | Q-003 | LADR-003 |
| [Q-005](261223-cplat-windows-time-precision-discussion.md#q-005-長い待機にも高分解能タイマーを使うか) | 長い待機にも高分解能タイマーを使うか | 解決済み | Q-003 | LADR-003 |
| [Q-006](261223-cplat-windows-time-precision-discussion.md#q-006-期限付きのロックの再試行の間隔) | 期限付きのロックの再試行の間隔 | 解決済み | Q-003、Q-004 | LADR-004 |
| [Q-007](261223-cplat-windows-time-precision-discussion.md#q-007-高分解能タイマーを作れない場合の動作) | 高分解能タイマーを作れない場合の動作 | 解決済み | Q-003 | LADR-002、LADR-005 |
| [Q-008](261223-cplat-windows-time-precision-discussion.md#q-008-utc-時刻の取得方法) | UTC 時刻の取得方法 | 解決済み | Q-001 | LADR-006 |
| [Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか) | 単調時刻の関数を直接リンクするか | 解決済み | Q-002、Q-003、Q-007 | LADR-007、LADR-008 |

## 対象成果物と合意版

最終仕様の設計書: `261223-cplat-windows-time-precision-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 3 (2026-12-23)

最終仕様の合意版 (第 2 ゲート): 承認済み (2026-12-23 07:57)

更新予定の成果物: 最終仕様の「待機」「testfw の mock」「知見の反映」に記載したソース、テスト、文書

受入条件: 最終仕様の AC-01 から AC-10

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-23 07:10 | 案件の開始 | ユーザーの指示で、アドバイザリの残りの 3 項目の検討を開始。公開の説明の原文の確認と Windows の実測の後に、全体管理文書と検討用 Markdown (Q-001 から Q-008) を作成 |
| 2026-12-23 07:47 | 回答の確認 | Q-001 から Q-008 の回答を検証。7 件を解決済みにし、簡易 ADR を作成。Q-002 は、1803 以降を前提にする補足と食い違い、推奨の理由にも誤りがあったため、Q-009 で確かめ直す |
| 2026-12-23 07:54 | 第 1 ゲートの通過と最終仕様の作成 | Q-009 は B (直接リンク)。補足の mock の用意を LADR-008 に記録。未解決の質問がないことを確かめ、最終仕様を作成して承認を依頼 |
| 2026-12-23 07:57 | 第 2 ゲートの通過 | ユーザーが最終仕様を承認。porter の作業で必要になった場合は cplat を作り直せるため、porter の実装の区切りを待たずに先行して実装する指示を受けた。実装は Opus 5.6 xhigh に委譲 |
| 2026-12-23 10:38 | 実装の受領とコミット | Opus 5.6 xhigh が、testfw の mock、単調時刻、UTC 時刻、待機、文書、測定用のプログラムを作成した。Linux の関係するテストは、cplat の 20 ディレクトリの 539 件と testfw の 12 件がすべて成功した。`mincore.lib` だけを指定するとほかの関数の参照先まで変わることが分かり、直前に `kernel32.lib` を指定する形にした。まとめ役が製品コードの差分をすべて読み、問題がないことを確かめた。testfw 56dd9b9、cplat 3d2ce403、d8e432f5、78ba2e78、porter d0f2b45。Windows のテストと測定は未実施 |
| 2026-12-23 15:21 | Windows のテストの失敗と修正 | cmk-lab3 と CI 51221672553 で、時間に頼るテストの失敗が 4 件見つかった (`join_prefers_finished_thread_over_timer`、`WaitsReuseOneTimerUntilConnEndWaits`、`sleep_reports_failure`、`process-orchestration-sample` の `ExitedStateAndTransitionRules`)。どれも製品の不具合ではない。前の 3 件は、待つ前に期限へ達すると別の経路を通る作りで、同じ形の 2 件とあわせて、時計か残り時間を mock で決める形に直した (cplat e86040c6、d5b6ccf5)。最後の 1 件は、子の起動が、停止を要求する間隔より短い時間で終わると失敗する作りで、起動と停止が重なるまでやり直す形に直した |
| 2026-12-23 15:39 | Windows のテストの完了と測定の開始 | cmk-lab3 で、関係する cplat のテスト、IPC、結合テスト、`tcpServerWindowsTest` がすべて成功した。変更の前 (cplat 54ba6255) と後 (cplat bad50b8e) の測定を始めた。結果への影響を避けるため、WSL の重いビルドを止めた |
| 2026-12-23 16:11 | Windows の測定の完了 | cmk-lab3 で、変更の前後を測った。AC-03 から AC-06 と、AC-09 の `porter-bench` の条件に適合した。`porter-bench` の処理件数は 4 条件とも増えた。`bench-hashtable` の更新は 6.5% から 11.9% 遅くなった。まとめ役が、元のファイルから主な値を集計し直して確かめた |
| 2026-12-23 16:16 | `ExitedStateAndTransitionRules` の失敗の原因の確認 | cmk-lab3 で、テストと DLL の組み合わせごとに 100 回ずつ動かした。直す前のテストは、変更の前の DLL で 0 回、後の DLL で 8 回失敗した。直した後のテストは、どちらの DLL でも 0 回だった。待ちの改善で起きやすくなった、テストの側の問題と確かめた |
| 2026-12-23 17:14 | 検証機での確認の完了 | `porterCancelFailureTest` の 3 件が成功し、cmk-lab3 での確認がすべて終わった。確認のために入れた一時的な設定は戻した。残りは、CI での全テストの確認と、簡易 ADR と残課題の整理 |
| 2026-12-23 19:14 | CI の成功と作業の完了 | CI 51265016367 の全ジョブが成功し、受入条件の 10 件がすべて適合した。簡易 ADR を実装と照らし合わせ、食い違いがないことを確かめた。残課題 3 件 (すべて優先度は低) を整理した。成果物の承認は、全案件をまとめて依頼する |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

| 項目 | 状態 |
| --- | --- |
| testfw の mock | 最終仕様の 4 つに加え、`Sleep` に切り替わらないことを確かめるための `Sleep` の mock も追加した |
| 製品コードと単体テスト | Linux と Windows (cmk-lab3) で、ビルドと、変更に関係するテストがすべて成功した。時間に頼るテスト 3 件が失敗したため直し、直したテストは 100 回の繰り返しでも失敗がない |
| IPC の内部の操作表 | 送信と受信をまたいでタイマーを 1 つにするため、`conn_end_waits` を加えた。Linux では何もしない |
| ソケットの監視の失敗の詳細 | 待つ関数を `WaitForMultipleObjects` に替えたため、待機そのものの失敗の種別が Winsock から Windows に変わった |
| 正本の文書 | 最終仕様の「知見の反映」のうち、cplat の文書と公開ヘッダーは反映済み。`app/porter/docs` の関数名は、porter の再編の実装の中で直した |
| Windows でのビルド | cmk-lab3 で、testfw、cplat、porter の製品コードのビルドが成功し、警告はない |
| AC-02 (参照する DLL) | 適合。変更の前後の `dumpbin` の比較で、`libcplat.dll` に増えた参照先は `api-ms-win-core-realtime-l1-1-1.dll` だけだった。`Secur32.dll` もそのまま。`libcplat_ipc.dll` の参照先は変わらない |
| Windows での測定 | 完了。結果は次の節 |

### Windows での測定の結果

2026-12-23 15:39 から 16:08 に、cmk-lab3 (論理 CPU 8、メモリ 7 GB の仮想マシン) で測りました。変更の前は cplat 54ba6255、後は bad50b8e です。同じ実行ファイルのまま、`libcplat.dll` だけを替えています。待ちと時刻は各 200 回を 2 往復、`bench-hashtable` は各 3 回、`porter-bench` は 5 回の反復を交互に 5 回です。

Table: 待ちと時刻 (2 往復の中央値)

| 対象 | 変更の前 | 変更の後 |
| --- | --- | --- |
| `cplat_sleep` 1 ms の、指定との差 | 14.95、14.97 ms | 0.64、0.62 ms |
| `cplat_sleep` 5 ms の、指定との差 | 10.83、10.81 ms | 0.18、0.20 ms |
| `cplat_sleep` 16 ms の、指定との差 (99 パーセンタイル) | 16.20、16.28 ms | 0.72、0.68 ms |
| `cplat_sleep` 100 ms の、指定との差 (99 パーセンタイル) | 16.30、16.25 ms | 0.66、0.63 ms |
| ソケットの監視、スレッド、プロセスの時間切れ 10 ms の、指定との差 | 5.93 から 6.01 ms | 0.21 から 0.22 ms |
| ロックの解放から最初の取得まで | 5.25 から 5.66 ms | 0.55 から 1.05 ms |
| `cplat_monotonic_time_now` の 1 回 | 5,459、5,613 ns | 24、24 ns |
| `cplat_utc_time_now` の 1 回 | 3.6、3.6 ns | 24、24 ns |

- 指定より早く戻った回数は 0 です。
- ロックを待つ間の CPU の使用量は、1 回の取得あたり、待つスレッドが 1 本で約 3 倍 (0.06 から 0.09 ms が 0.17 から 0.27 ms)、8 本で約 1.6 倍になりました。再試行の間隔が短くなったためと見ています。

Table: `porter-bench` の処理件数 (毎秒、1,000 バイト、中央値)

| 条件 | 変更の前 | 変更の後 |
| --- | --- | --- |
| UDP の `unicast`、待ち合わせなし | 11,374 | 99,831 |
| UDP の `unicast`、待ち合わせあり | 7,517 | 10,895 |
| TCP、待ち合わせなし | 17,631 | 52,409 |
| TCP、待ち合わせあり | 7,567 | 9,422 |

- どの条件も、変更の後の最小値が、前の最大値を上回りました。単調時刻の取得が軽くなったことが主な理由と見ていますが、内訳は測っていません。
- `max_payload` を 1,376 にした場合の基準も測りました。4 条件とも、既定の 1,400 との差は変動の範囲内です。

`bench-hashtable` の更新は、1 件あたり 26 から 46 ns (6.5% から 11.9%)、追加は 4% から 7% 遅くなりました。更新のたびに UTC 時刻を 1 回取得しており、その分の約 20 ns が一因です。残りの理由は調べていません。

Table: 受入条件との照合

| ID | 判定 | 根拠 |
| --- | --- | --- |
| AC-01、AC-07、AC-08 | 適合 | コードの確認と、Windows の単体テスト |
| AC-02 | 適合 | `dumpbin` の比較 |
| AC-03、AC-04、AC-06 | 適合 | 指定との差の中央値は最大 0.64 ms、取得までの中央値は最大 1.05 ms |
| AC-05 | 適合 | 単体テストと測定 (早く戻った回数は 0) |
| AC-09 | 適合 | `porter-bench` の処理件数は下がっていない。`bench-hashtable` の値は上のとおり |
| AC-10 | 適合 | CI 51265016367 (ルート 663eb6ab) の 25 のジョブがすべて成功し、警告の成果物はない |
