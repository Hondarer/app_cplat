<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
最終更新日時: 2026-12-02 15:30:00 JST
最終更新エージェント: claude code (Opus 5.5。主セッション session_01KJc53RXB6vnzTceeSeQ6NU から起動したサブエージェント)
稼働 OS: Linux (WSL)
上流文書: `261201-clock-time-types-followup-overview.md` (全体管理文書)、`261201-clock-time-types-followup-design.md` (最終仕様)、`261201-clock-time-types-followup-discussion.md` (検討用 Markdown)、`261201-clock-time-types-followup-lightadr.md` (簡易 ADR)、`261129-clock-time-types-backlog.md` (転記元の残課題一覧)。いずれも未作成の場合や、削除されている場合があります。
下流文書: この残課題一覧を対策する継続作業が開始された場合は、その全体管理文書・検討用 Markdown・最終仕様・残課題一覧のパスを追記します。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「随時追記中」であれば、案件の作業中です。気付いた事項を追記し、第 3 ゲートの前に文書を再構築して整理します。上流文書が存在する場合は、各課題の背景と見送りの判断を上流文書で確認します。存在しない場合は、この文書を単体の残課題一覧として扱います。このファイルの残課題を参照して新たな成果物の作成または更新を始めるときは、元案件の再開とは別の作業として扱い、新しい全体管理文書と検討用 Markdown から開始してください。継続作業でこのファイルの残課題を対策する場合は、項目を削除せず、状態と経緯を更新してください。
-->

# 261201 時計・時刻型の継続 残課題一覧

ファイル名: `261201-clock-time-types-followup-backlog.md`

## 案件の識別

案件名: `cplat` の時計・時刻型の継続 (元案件 `261129-clock-time-types` の残課題の対策)  
作成日: `2026-12-01`  
整理状態: 整理済み (第 3 ゲート前の整理。2026-12-02)

この文書は、この継続案件で見送ると決まった事項と、作業中に見つかった範囲外の事項を記録します。  
第 3 ゲートの前に再構築して整理します。

## 残課題一覧

Table: 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-001 | システム休止を伴う待機の実機確認が未実施 | 過去 backlog からの転記 | 低 | 未着手 |
| BL-002 | 送出可能キャッシュの格納、fallback、単調時刻の読み取りが旧版の 2 倍を超える | 作業中の気付き (性能測定) | 低 | 未着手 |
| BL-003 | serviceApiTest の StartServiceCtrlDispatcherW が testfw の mock でなく自前の fake のまま | 作業中の気付き (外部関数の mock の方針) | 低 | 未着手 |

## BL-001 システム休止を伴う待機の実機確認が未実施

### 概要と問題点

- **現状の事象**: 元案件の受入条件の「休止時間」は、模擬時計による局所テストで確認しています。実機のシステム休止 (スリープ、ハイバネーション) を伴う確認はしていません。
- **本来あるべき姿**: 元案件の最終仕様は、実機の休止を伴う検証を、範囲とコストを説明して確認を得てから行うと定めています。

### 経緯と見送り理由

- **摘出契機**: 過去 backlog からの引き継ぎです。転記元は `261129-clock-time-types-backlog.md` の BL-105 です。
- **今回の見送り理由**: 2026-12-01 の検討で、この継続案件で実施する検証として BL-104 (性能測定) だけが選ばれました。実機の休止の確認は、WSL 上では再現できず、Windows 側のセッションとユーザーによる休止の操作が必要です。

### 影響範囲とリスク

- **影響対象**: cplat の単調時計と有限待機 (Linux の `CLOCK_MONOTONIC`、Windows の `QueryUnbiasedInterruptTimePrecise`) を使うすべての待機です。
- **放置した場合のリスク**: 待機中にシステムが休止した場合の期限の扱いが、模擬時計による確認だけにとどまります。

### 推奨される対応策

- **恒久対応案**: Linux と Windows の実機で、有限待機の途中にシステムを休止させ、復帰後の残り時間が休止時間を除いた値になることを確認します。実施の前に、範囲とコストをユーザーに説明して確認を得ます。
- **参考情報**: 元案件の最終仕様 `261129-clock-time-types-design.md` の「単調時計と有限待機はシステム休止時間を除く」

## BL-002 送出可能キャッシュの格納、fallback、単調時刻の読み取りが旧版の 2 倍を超える

### 概要と問題点

- **現状の事象**: U4 の性能測定 (2026-12-02) で、現在の版の 1 操作あたりの時間の中央値が、旧版 (時刻型の移行の前) の 2 倍を超えました。C2 キャッシュの格納 (外側の関数の経路) は 4.466 ns から 73.571 ns (16.5 倍)、C4 fallback は 23.7 ns から 88.7〜92.2 ns (3.7〜3.9 倍)、C5 単調時刻の読み取りは 0.260 ns から 0.782 ns (3.0 倍) です。数値と測定環境は全体管理文書の「性能測定 (U4)」にあります。 U9 (2026-12-02 07:47) の移行の後の版でも、C2 は 74.7 ns (旧版の 16.8 倍)、C4 は 96.4 ns (4.1 倍)、C5 は 2.344 ns (9.0 倍。現在の版の 3.0 倍) で、2 倍を超えたままです。C5 の増加は、seqlock に有効状態の読み取りが加わったことによる見込みです。
- **本来あるべき姿**: 最終仕様は合否のしきい値を設けず、2 倍を超えた条件を気付きとして記録すると定めています。原因の切り分けと、対策の要否の判断が必要です。

### 経緯と見送り理由

- **摘出契機**: この案件の U4 の性能測定です。
- **今回の見送り理由**: この案件の範囲は測定と記録で、性能の改善は含みません。旧版はキャッシュが 64 slot で、期限をミリ秒の 64 ビット原子変数 1 個に保持していました。現在の版は 1024 slot で、秒とナノ秒を seqlock で保持します。差には、型の移行以外の変更 (slot 数、検証の追加) も含まれる見込みです。

### 影響範囲とリスク

- **影響対象**: porter の N:1 の送出可能キャッシュ (`potr_internal_flow_control_peer_sync`、`potr_internal_flow_control_peer_state`) と、seqlock で保持する単調時刻の読み取り。
- **放置した場合のリスク**: 1 操作あたり数十〜百 ns 程度の差で、通常の送受信の頻度では影響は小さい見込みです。多数のピアへの高頻度の送出では、送出の経路の負荷が増えます。

### 推奨される対応策

- **恒久対応案**: perf などで C2 と C4 の経路の内訳を測り、slot 数の増加、seqlock、検証のどれが主因かを切り分けてから、対策の要否を判断します。
- **参考情報**: 全体管理文書の「性能測定 (U4)」と「性能測定 (U9)」。

## BL-003 serviceApiTest の StartServiceCtrlDispatcherW が testfw の mock でなく自前の fake のまま

### 概要と問題点

- **現状の事象**: `app/cplat/test/src/libcplatTest/win32/serviceApiTest` は、`service_api_fake.h` の置換マクロで `StartServiceCtrlDispatcherW` を自前の fake (`fake_StartServiceCtrlDispatcherW`) へ差し替えています。testfw の `mock_windows` には、この関数の mock がありません。
- **本来あるべき姿**: 外部関数 (OS の API) の mock は testfw で用意します ([Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方) の回答の補足)。

### 経緯と見送り理由

- **摘出契機**: Q-016 の回答 B で testfw に `ChangeServiceConfig2W` の mock を加えたところ、serviceApiTest の自前の fake と置換マクロが重なり、Windows で警告 C4005 が出ました (2026-12-02 の依頼 C3)。`ChangeServiceConfig2W` の分は、testfw の mock へ置き換えました。
- **今回の見送り理由**: 統括の判断で、この案件で置き換えるのは `ChangeServiceConfig2W` に限りました。`StartServiceCtrlDispatcherW` は testfw に mock を加える作業を伴い、この案件の範囲 (時間項目の移行) の外です。

### 影響範囲とリスク

- **影響対象**: `serviceApiTest` の `ConvertsServiceTable` などのサービス テーブルの変換のテスト。
- **放置した場合のリスク**: testfw に同じ関数の mock が加わると、今回と同じ置換マクロの重なりが起きます。

### 推奨される対応策

- **恒久対応案**: create-testfw-mock スキルで `mock_windows` に `StartServiceCtrlDispatcherW` の mock を加え、`service_api_fake.h` と `fake_StartServiceCtrlDispatcherW` を廃止して、Mock_windows の既定動作 (記録用の関数への Invoke) に置き換えます。
- **参考情報**: 同じテストの `ChangeServiceConfig2W` の置き換え (cplat の serviceApiTest.cc の `record_change_service_config2w`)。
