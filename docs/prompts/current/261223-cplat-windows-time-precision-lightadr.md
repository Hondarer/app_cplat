<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-23 07:53:19 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261223-cplat-windows-time-precision-overview.md`、`261223-cplat-windows-time-precision-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261223 cplat Windows の時刻の精度 簡易 ADR

この文書は、検討で得られた事実、ユーザーの選択とコメント、および現時点で有効な決定事項をまとめた簡易 ADR (Architectural Decision Record) です。

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-扱う範囲と進め方) | 扱う範囲と進め方 | 2026-12-23 | [Q-001](261223-cplat-windows-time-precision-discussion.md#q-001-この案件で扱う範囲) |
| [LADR-002](#ladr-002-windows-の最小の版) | Windows の最小の版 | 2026-12-23 | [Q-003](261223-cplat-windows-time-precision-discussion.md#q-003-待機の精度を上げる方法)、[Q-007](261223-cplat-windows-time-precision-discussion.md#q-007-高分解能タイマーを作れない場合の動作) |
| [LADR-003](#ladr-003-待機に高分解能タイマーを使う) | 待機に高分解能タイマーを使う | 2026-12-23 | [Q-003](261223-cplat-windows-time-precision-discussion.md#q-003-待機の精度を上げる方法)、[Q-004](261223-cplat-windows-time-precision-discussion.md#q-004-高分解能タイマーを使う待機の範囲)、[Q-005](261223-cplat-windows-time-precision-discussion.md#q-005-長い待機にも高分解能タイマーを使うか) |
| [LADR-004](#ladr-004-期限付きのロックの再試行の間隔) | 期限付きのロックの再試行の間隔 | 2026-12-23 | [Q-006](261223-cplat-windows-time-precision-discussion.md#q-006-期限付きのロックの再試行の間隔) |
| [LADR-005](#ladr-005-高分解能タイマーを作れない場合の動作) | 高分解能タイマーを作れない場合の動作 | 2026-12-23 | [Q-007](261223-cplat-windows-time-precision-discussion.md#q-007-高分解能タイマーを作れない場合の動作) |
| [LADR-006](#ladr-006-utc-時刻の取得方法) | UTC 時刻の取得方法 | 2026-12-23 | [Q-008](261223-cplat-windows-time-precision-discussion.md#q-008-utc-時刻の取得方法) |
| [LADR-007](#ladr-007-単調時刻の関数の直接リンク) | 単調時刻の関数の直接リンク | 2026-12-23 | [Q-002](261223-cplat-windows-time-precision-discussion.md#q-002-単調時刻の-os-の関数を呼び出す方法)、[Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか) |
| [LADR-008](#ladr-008-os-の関数の-mock-の用意) | OS の関数の mock の用意 | 2026-12-23 | [Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか) |

## LADR-001 扱う範囲と進め方

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

アドバイザリに残っていた 3 つの改善を、どこまで、いくつの案件で扱うかを決める必要がありました。

### 得られた事実

- 3 つとも Windows だけの弱点で、Linux の実装には同じ問題がありません。

### 決定

単調時刻の軽量化、待機の高分解能化、UTC 時刻の詳細化の 3 つを、この 1 つの案件で行います。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-001](261223-cplat-windows-time-precision-discussion.md#q-001-この案件で扱う範囲) | A: 3 つすべてを 1 つの案件で行う | なし | 新規に決定 |

## LADR-002 Windows の最小の版

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

高分解能タイマーは Windows 10 1803 以降で使えます。より古い Windows をどう扱うかを決める必要がありました。

### 得られた事実

- `docs/prerequisites.md` には機能ごとの最小の版だけがあり、cplat 全体の最小の版の記載はありませんでした。
- コンソールの UTF-8 の扱いは Windows 10 1903 以降が必要です。
- Windows Server 2016 の内部の版は 1607 で、1803 より前です。

### 決定

cplat は Windows 10 1803 以降を前提にします。過去のプラットフォームのための互換の処理は、なるべく持ちません。より新しい版が必要な機能は、機能ごとの記載を残します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-003](261223-cplat-windows-time-precision-discussion.md#q-003-待機の精度を上げる方法) | A: 高分解能タイマーを使う | 「cplat は Windows 10 1803 以降 を前提にする。すでに記載があったかも。」 | 新規に決定 |
| 2026-12-23 07:45 | [Q-007](261223-cplat-windows-time-precision-discussion.md#q-007-高分解能タイマーを作れない場合の動作) | B: 待機の関数がエラーを返す | 「コードを簡素にし、過去のプラットフォームへの互換性コードはなるべくならないほうが望ましい。」 | 決定を補足 |

## LADR-003 待機に高分解能タイマーを使う

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

Windows の待機の時間切れは、約 15.6 ms の時計の刻みに左右されます。精度を上げる方法、使う範囲、長い待機での扱いを決める必要がありました。

### 得られた事実

- 2026-12-23 の実測で、1 ms の指定は、`Sleep` が中央値 15.57 ms、高分解能タイマーが 1.54 ms でした。
- ハンドルの待ちの時間切れ 10 ms は中央値 15.62 ms で、高分解能タイマーを一緒に待つと 10.10 ms でした。
- タイマーの作成と破棄は 1 回あたり約 1.4 µs でした。
- 長い待機での消費電力への影響は測っていません。

### 決定

- 高分解能の待機可能タイマーを使います。`timeBeginPeriod` は cplat から呼びません。
- 使う範囲は、時間が過ぎるのだけを待つ箇所と、OS のハンドルを待つ箇所のすべてです。cplat が内部で見回る間隔は対象外です。
- 条件変数、プロセス内の読み書きロック、`WSAPoll`、入出力完了ポートの待ちは変えず、違いを関数の説明に書きます。
- 長さにかかわらず、有限の待機のすべてに使います。無期限の待機は変えません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-003](261223-cplat-windows-time-precision-discussion.md#q-003-待機の精度を上げる方法) | A: 高分解能タイマーを使う | 最小の版の指定 (LADR-002 に記録) | 新規に決定 |
| 2026-12-23 07:45 | [Q-004](261223-cplat-windows-time-precision-discussion.md#q-004-高分解能タイマーを使う待機の範囲) | A: (1) と (2) のすべてに使う | なし | 決定を補足 |
| 2026-12-23 07:45 | [Q-005](261223-cplat-windows-time-precision-discussion.md#q-005-長い待機にも高分解能タイマーを使うか) | A: 長さにかかわらず使う | なし | 決定を補足 |

## LADR-004 期限付きのロックの再試行の間隔

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

Windows の `Sleep(1)` は約 15.6 ms かかるため、ロックの再試行の間隔が Linux と異なっていました。

### 得られた事実

- 実測で、高分解能タイマーでの再試行は 1 スレッドで毎秒約 665 回、CPU の使用量は 1 コアの約 1% でした。

### 決定

期限付きのロックの再試行は、Windows でも高分解能タイマーを使い、Linux と同じ約 1 ms ごとに行います。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-006](261223-cplat-windows-time-precision-discussion.md#q-006-期限付きのロックの再試行の間隔) | A: 約 1 ms ごとに試す | なし | 新規に決定 |

## LADR-005 高分解能タイマーを作れない場合の動作

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

高分解能タイマーの作成に失敗したときに、従来の待ちに切り替えるか、失敗を返すかを決める必要がありました。

### 得られた事実

- Windows 10 1803 以降を前提にすると、残る失敗の原因はハンドルやメモリの不足です。

### 決定

従来の待ちには切り替えず、待機の関数がエラーを返します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-007](261223-cplat-windows-time-precision-discussion.md#q-007-高分解能タイマーを作れない場合の動作) | B: 待機の関数がエラーを返す | LADR-002 に記録 | 新規に決定 |

## LADR-006 UTC 時刻の取得方法

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

Windows の `cplat_utc_time_now()` は時計の刻みごとにしか進まず、Linux と細かさが異なっていました。

### 得られた事実

- `GetSystemTimePreciseAsFileTime` は Windows 8 以降で使え、1 µs より細かい UTC を返します。
- 実測で、1 回あたり約 17 ns が約 31 ns になりました。

### 決定

`cplat_utc_time_now()` の実装を `GetSystemTimePreciseAsFileTime` に替えます。公開関数は増やしません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-008](261223-cplat-windows-time-precision-discussion.md#q-008-utc-時刻の取得方法) | A: 細かい時刻に替える | なし | 新規に決定 |

## LADR-007 単調時刻の関数の直接リンク

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

`cplat_monotonic_time_now()` は、呼び出しのたびに DLL の読み込みと関数の検索を行っていました。この余分な処理をなくす方法を決める必要がありました。

### 得られた事実

- 実測で、DLL の読み込み、関数の検索、解放は 1 回あたり約 4,600 ns、時刻の読み取りは約 30 ns でした。
- `QueryUnbiasedInterruptTimePrecise` は Windows 10 と Windows Server 2016 以降にあり、Windows 10 1803 以降では必ず使えます。
- cplat は静的ライブラリを作らず、OS のライブラリはソースの中で指定しています。

### 決定

`QueryUnbiasedInterruptTimePrecise` を、`mincore.lib` で直接リンクして呼び出します。実行中に関数を探す処理と、見つからない場合に `CPLAT_ERR_UNSUPPORTED` を返す処理は削除します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:45 | [Q-002](261223-cplat-windows-time-precision-discussion.md#q-002-単調時刻の-os-の関数を呼び出す方法) | A: 最初に 1 回だけ探して覚える | なし | 最小の版の決定 (LADR-002) と食い違うため、決定にせず再確認 |
| 2026-12-23 07:52 | [Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか) | B: ビルドのときに直接リンクする | mock の用意の指示 (LADR-008 に記録) | 新規に決定 |

## LADR-008 OS の関数の mock の用意

決定者: Tetsuo Honda  
最終更新日: 2026-12-23

### 背景と課題

新しく使う OS の関数の一部は、testfw に mock がありません。テストの用意の方針を決める必要がありました。

### 得られた事実

- testfw に mock がないのは、`QueryUnbiasedInterruptTimePrecise`、`CreateWaitableTimerExW`、`SetWaitableTimer`、`GetSystemTimePreciseAsFileTime` の 4 つです。

### 決定

テストに必要な mock が testfw にない場合は、testfw に用意します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-23 07:52 | [Q-009](261223-cplat-windows-time-precision-discussion.md#q-009-単調時刻の関数を直接リンクするか) | B: ビルドのときに直接リンクする | 「テストのための mock が testfw に存在しない場合は、用意すること。」 | 新規に決定 |
