<!--
生成元: agree-before-implement スキル
文書種別: 残課題一覧 (backlog)
作成日: 2026-11-30
最終更新日時: 2026-12-01 19:34:27 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53SJRB158pcoMsVAZVz
稼働 OS: Linux (WSL)
上流文書: `261129-clock-time-types-overview.md`、`261129-clock-time-types-design.md` (最終仕様)、`261129-clock-time-types-lightadr.md`、`261127-clock-time-types-backlog.md` (対策元)。削除されている場合があります。
下流文書: 継続案件 `261201-clock-time-types-followup-overview.md` (全体管理文書)、`261201-clock-time-types-followup-discussion.md` (検討用 Markdown)、`261201-clock-time-types-followup-backlog.md` (残課題一覧)。削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。「整理状態」が「整理済み」であり、元案件は第 3 ゲート (成果物の承認) を通過して完了しています (2026-12-01)。「次フェーズへ転記」の項目の最新の状態は、継続案件の文書で確認してください。このファイルの残課題を参照して新たな成果物の作成または更新を始めるときは、元案件の再開とは別の作業として扱い、新しい検討用 Markdown から開始してください。継続作業でこのファイルの残課題を対策する場合は、項目を削除せず、状態と経緯を更新してください。
-->

# 261129 時計・時刻型 残課題一覧

ファイル名: `261129-clock-time-types-backlog.md`

## 案件の識別

案件名: `cplat` の時刻と時間幅の型の分離と、待機 API の timespan への統一  
作成日: `2026-11-30`  
整理状態: 整理済み (第 3 ゲート前の整理。2026-12-01)

この文書は、見送ると決めた事項と、作業中に判明したものの今回は対策しなかった事項を記録します。  
最終仕様の版 1 による実装と検証の後に残った課題のうち、BL-101 から BL-104、BL-106、BL-107 は、継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管しました。継続案件の [Q-001](../current/261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) から [Q-003](../current/261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲) の回答 (2026-12-01 19:19:42 JST) による決定です。  
移管した項目の詳細な検討、対処、最新の状態は継続案件の文書が正本です。この文書の該当項目には、移管の事実だけを記録します。  
この案件で対策しなかった BL-105 は、継続案件の残課題一覧 [261201-clock-time-types-followup-backlog.md](../current/261201-clock-time-types-followup-backlog.md) の BL-001 へ転記しました。最新の状態は継続案件の残課題一覧で確認してください。

## 残課題一覧

Table: 残課題一覧

| 課題 ID | 題名 | 区分 | 優先度 / 影響度 | 状態 |
| --- | --- | --- | --- | --- |
| BL-101 | サービス登録設定の時間項目が「0 は既定値」の整数のまま | 仕様との不一致 | 中 | 対策済み (継続案件) |
| BL-102 | porter の内部状態で単調時刻のゼロ値を「未設定」に使っている | 仕様との不一致 | 中 | 対策済み (継続案件) |
| BL-103 | porter の設定項目の内部列挙子に `_MS` の接尾辞が残っている | 作業中摘出 | 低 | 対策済み (継続案件) |
| BL-104 | 型付きの高速キャッシュの性能測定が未実施 | 検証の残り | 中 | 対策済み (継続案件) |
| BL-105 | システム休止を伴う待機の実機確認が未実施 | 検証の残り | 低 | 移管済 (../current/261201-clock-time-types-followup-backlog.md の BL-001)。それまでの状態: 次フェーズへ転記 |
| BL-106 | porter の既定値の定数の説明に「0 は無効」などの旧い意味が残っている | 作業中摘出 | 低 | 対策済み (継続案件) |
| BL-107 | bench-io の経過時間の補助関数の説明に、廃止した旧 API の名前が残っている | 作業中摘出 | 低 | 対策済み (継続案件) |

継続案件への転記分 (BL-101 から BL-104、BL-106、BL-107) の対応表は、各項目の節にあります。

## BL-101 サービス登録設定の時間項目が「0 は既定値」の整数のまま

### 概要と問題点

`cplat_service_install_options` の `restart_delay_sec`、`start_limit_interval_sec`、`watchdog_sec`、`preshutdown_timeout_ms` が、0 を既定値の選択に使う整数のままです。最終仕様の「設定の時間幅と制御指定を分離する」に合いません。

### 継続作業での経緯と対処

Table: BL-101 の継続作業

| 日時 (JST) | 状態 | 経緯と対処 |
| --- | --- | --- |
| 2026-12-01 19:24 | 次フェーズへ転記 | 継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管。型の表し方などは [Q-005](../current/261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型) から [Q-009](../current/261201-clock-time-types-followup-discussion.md#q-009-サービス登録設定の時間項目の名前) で合意済み (検討時の記録は継続案件の簡易 ADR を参照)。詳細な検討、対処、最新の状態は継続案件の文書に委ねる |
| 2026-12-02 04:55 | 対応中 | 継続案件の最終仕様 `261201-clock-time-types-followup-design.md` (版 1) がユーザーに承認され (2026-12-02)、実装に着手 |
| 2026-12-02 10:40 | 対策済み | 継続案件の U1 と U2 で、`cplat_timespan_setting` を追加し、`cplat_service_install_options` の 4 つの時間項目を移した (cplat `414f5713`)。Linux と Windows の単体テストで合格 |

## BL-102 porter の内部状態で単調時刻のゼロ値を「未設定」に使っている

### 概要と問題点

porter の `potr_context` と `potr_peer_context` などが、単調時刻の秒・ナノ秒が両方 0 であることを「未設定」「要求なし」として判定しています (約 30 か所)。最終仕様の「互換層を残さず利用側と検証を同期する」に合いません。

### 継続作業での経緯と対処

Table: BL-102 の継続作業

| 日時 (JST) | 状態 | 経緯と対処 |
| --- | --- | --- |
| 2026-12-01 19:24 | 次フェーズへ転記 | 継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管。状態の表し方と移行範囲は [Q-010](../current/261201-clock-time-types-followup-discussion.md#q-010-porter-の未設定状態の表し方) から [Q-012](../current/261201-clock-time-types-followup-discussion.md#q-012-porter-の移行範囲) で合意済み。詳細な検討、対処、最新の状態は継続案件の文書に委ねる |
| 2026-12-02 04:55 | 対応中 | 継続案件の最終仕様 `261201-clock-time-types-followup-design.md` (版 1) がユーザーに承認され (2026-12-02)、実装に着手 |
| 2026-12-02 15:05 | 対策済み | 継続案件の U5 と U6 で、有効状態付きの単調時刻の型と seqlock を追加し、ゼロ値で「未設定」を表していた内部状態と関数を移した (porter `ba38e02`。Windows の C4576 と C4701 の修正を続けてコミット)。`monotonic_is_zero` と `monotonic_time_unset` を廃止。Linux と Windows の単体テストで合格 |

## BL-103 porter の設定項目の内部列挙子に _MS の接尾辞が残っている

### 概要と問題点

`config_schema.h` の `POTR_CONFIG_GFIELD_*_MS` と `POTR_CONFIG_SFIELD_*_MS` (18 種類) が、設定キーから `_ms` を除いた後も旧名のままです。

### 継続作業での経緯と対処

Table: BL-103 の継続作業

| 日時 (JST) | 状態 | 経緯と対処 |
| --- | --- | --- |
| 2026-12-01 19:24 | 次フェーズへ転記 | 継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管。[Q-002](../current/261201-clock-time-types-followup-discussion.md#q-002-作業中摘出の小修正の範囲) の A で範囲に含めた。詳細な検討、対処、最新の状態は継続案件の文書に委ねる |
| 2026-12-02 04:55 | 対応中 | 継続案件の最終仕様 `261201-clock-time-types-followup-design.md` (版 1) がユーザーに承認され (2026-12-02)、実装に着手 |
| 2026-12-02 10:20 | 対策済み | 継続案件の U7 で、`config_schema.h` の 18 種類の列挙子から `_MS` を除き、`config_schema.c` と `config_check.c` の参照を改めた。porter の全体テストで合格 |

## BL-104 型付きの高速キャッシュの性能測定が未実施

### 概要と問題点

型付きキャッシュの旧版と新版の比較測定 (1024 slot、実 helper の直接呼び出し、writer 競合と fallback を含む条件) を実施していません。

### 継続作業での経緯と対処

Table: BL-104 の継続作業

| 日時 (JST) | 状態 | 経緯と対処 |
| --- | --- | --- |
| 2026-12-01 19:24 | 次フェーズへ転記 | 継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管。[Q-003](../current/261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲) の A で範囲に含め、担当を Claude のサブエージェントへ変えて実施する。詳細な検討、対処、最新の状態は継続案件の文書に委ねる |
| 2026-12-02 04:55 | 対応中 | 継続案件の最終仕様 `261201-clock-time-types-followup-design.md` (版 1) がユーザーに承認され (2026-12-02)、実装に着手 |
| 2026-12-02 10:20 | 対策済み | 継続案件の U4 と U9 で、旧版、現在の版、移行の後の版を測定し、結果を継続案件の全体管理文書の「性能測定 (U4)」「性能測定 (U9)」に記録した。旧版の 2 倍を超えた条件 (キャッシュの格納、fallback、単調時刻の読み取り) は、継続案件の残課題一覧の BL-002 へ記録 |

## BL-105 システム休止を伴う待機の実機確認が未実施

### 概要と問題点

- **現状の事象**: 受入条件の「休止時間」(システム休止の時間を、単調時計と有限の待機から除く) は、模擬時計を使う局所テストで確認しています。Linux と Windows の実機で、待機中にシステムを休止した場合の挙動は確認していません。
- **本来あるべき姿**: 最終仕様は、実機の休止を伴う検証を、範囲とコストを説明してユーザーの確認を得てから行うと定めています。確認を得て実機で検証し、結果を記録します。

### 経緯と見送り理由

- **摘出契機**: 引き継ぎ後の受入条件との照合で、模擬時計による確認と実機の確認が別であることを確認しました。
- **今回の見送り理由**: WSL 上では実機の休止を再現できません。Windows 側のセッション (cplat の Windows テストは約 2 時間) と、ユーザーによる休止の操作が必要です。範囲とコストの確認が別に要るため、継続案件の [Q-003](../current/261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲) で、継続案件の範囲に含めないことを選びました (2026-12-01)。
- **継続作業での経緯と対処**: 継続案件の対策の範囲には含めませんが、残課題を最新の作業の残課題一覧で把握できるように、継続案件の [261201-clock-time-types-followup-backlog.md](../current/261201-clock-time-types-followup-backlog.md) の BL-001 へ転記しました (2026-12-01 19:34)。

### 影響範囲とリスク

- **影響対象**: cplat の単調時刻の取得と、有限の待機・期限の実装 (Linux と Windows)。実機の休止後に待機が満了するまでの時間を使う利用側 (porter の送受信とヘルス チェックなど)。
- **放置した場合のリスク**: 模擬時計の想定と、実機の OS の挙動がずれている場合に、休止から復帰した後の待機が、意図より長い、または短い時間で満了する不具合を見逃します。通常の運用では休止は稀であり、影響度は低いと判断しています。

### 推奨される対応策

- **恒久対応案**: Linux と Windows の実機で、有限の待機の途中でシステムを休止し、復帰後の満了までの時間が、最終仕様の「休止時間を除く」規則に合うことを確認します。待機の長さと休止の長さの組み合わせを数通り決め、結果を記録します。実施の前に、範囲 (対象 OS、テスト ケース数)、所要時間、ユーザーの操作の要否を説明して確認を得ます。
- **参考情報**: 最終仕様 [261129-clock-time-types-design.md](261129-clock-time-types-design.md)、継続案件の [Q-003](../current/261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲)、overview の「システム休止時間の意味を待機の時計とそろえる」の節。

## BL-106 porter の既定値の定数の説明に「0 は無効」などの旧い意味が残っている

### 概要と問題点

公開ヘッダー porter_const.h の既定値の定数の説明 (「0 = OS デフォルト」「0 = 無効」「0 = 待機なし」) が、整数ミリ秒の設定だった時の意味のままです。

### 継続作業での経緯と対処

Table: BL-106 の継続作業

| 日時 (JST) | 状態 | 経緯と対処 |
| --- | --- | --- |
| 2026-12-01 19:24 | 次フェーズへ転記 | 継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管。[Q-002](../current/261201-clock-time-types-followup-discussion.md#q-002-作業中摘出の小修正の範囲) の A と、[Q-013](../current/261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) の A (説明だけを直す) で扱いを合意済み。詳細な検討、対処、最新の状態は継続案件の文書に委ねる |
| 2026-12-02 04:55 | 対応中 | 継続案件の最終仕様 `261201-clock-time-types-followup-design.md` (版 1) がユーザーに承認され (2026-12-02)、実装に着手 |
| 2026-12-02 10:20 | 対策済み | 継続案件の U8 で、`porter_const.h` の既定値定数の説明を、制御種別 (`POTR_TIME_CONTROL_DISABLED` など) と時間幅 0 の意味に合わせて改めた。定数の名前と値は変えていない |

## BL-107 bench-io の経過時間の補助関数の説明に、廃止した旧 API の名前が残っている

### 概要と問題点

cplat の `prod/src/cmd/bench-io/bench_timer.c` の `elapsed_ns()` の前方宣言の説明が、廃止した `cplat_timespec_diff_ms()` と `cplat_timespec_sub()` を挙げています。

### 継続作業での経緯と対処

Table: BL-107 の継続作業

| 日時 (JST) | 状態 | 経緯と対処 |
| --- | --- | --- |
| 2026-12-01 19:24 | 次フェーズへ転記 | 継続案件 [261201-clock-time-types-followup-overview.md](../current/261201-clock-time-types-followup-overview.md) (検討 ID `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`) へ移管。[Q-002](../current/261201-clock-time-types-followup-discussion.md#q-002-作業中摘出の小修正の範囲) の A で範囲に含めた。詳細な検討、対処、最新の状態は継続案件の文書に委ねる |
| 2026-12-02 04:55 | 対応中 | 継続案件の最終仕様 `261201-clock-time-types-followup-design.md` (版 1) がユーザーに承認され (2026-12-02)、実装に着手 |
| 2026-12-02 09:20 | 対策済み | 継続案件の U3 で `bench_timer.c` の `elapsed_ns()` の説明から廃止した API の名前を除き、「単調時刻差の秒部とナノ秒部から算出します」に改めた。cplat の make でコンパイルを確認 |
