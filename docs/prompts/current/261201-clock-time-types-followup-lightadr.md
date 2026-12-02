<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-02 07:50:00 JST
最終更新エージェント: claude code (Opus 5.5。主セッション session_01KJc53RXB6vnzTceeSeQ6NU から起動したサブエージェント)
稼働 OS: Linux (WSL)
上流文書: `261201-clock-time-types-followup-overview.md` (全体管理文書)、`261201-clock-time-types-followup-discussion.md` (検討用 Markdown)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認します。存在しない場合は、この文書を単体の決定事項の記録として扱います。この文書は正式な ADR ではありません。正式な ADR への転記はユーザーが必要時に行うため、エージェントは依頼なしに転記や正式な ADR の作成・更新を行わないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261201 時計・時刻型の継続 簡易 ADR

この文書は、検討で得られた事実、ユーザーの選択とコメント、およびそれらに基づく決定事項を、決定 1 件ごとにまとめた簡易 ADR (Architecture Decision Record: 設計判断の記録) です。正式な ADR ではなく、対案の比較や決定の影響の評価は記載していません。  
各決定の「決定」は、方針が変わるたびに書き換え、常に最新の決定だけを示します。変更の推移は「経緯」に時系列で記録します。

## 決定事項一覧

Table: 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-継続案件の開始と対象) | 継続案件の開始と対象 | 2026-12-01 | 2026-12-01 の対話での指示、[Q-002](261201-clock-time-types-followup-discussion.md#q-002-作業中摘出の小修正の範囲)、[Q-003](261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲)、[Q-004](261201-clock-time-types-followup-discussion.md#q-004-ipc-サーバー設定のゼロ既定値の扱い)、[Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) |
| [LADR-002](#ladr-002-元案件の第-3-ゲートへの進め方) | 元案件の第 3 ゲートへの進め方 | 2026-12-01 | [Q-001](261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) |
| [LADR-003](#ladr-003-サービス登録設定の時間項目の表し方) | サービス登録設定の時間項目の表し方 | 2026-12-02 | [Q-005](261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型)、[Q-006](261201-clock-time-types-followup-discussion.md#q-006-無効化フラグと制御種別の関係)、[Q-007](261201-clock-time-types-followup-discussion.md#q-007-時間幅ゼロの受理)、[Q-008](261201-clock-time-types-followup-discussion.md#q-008-os-の単位への変換規則)、[Q-009](261201-clock-time-types-followup-discussion.md#q-009-サービス登録設定の時間項目の名前)、[Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方) |
| [LADR-004](#ladr-004-ipc-サーバー設定の時間項目の表し方) | IPC サーバー設定の時間項目の表し方 | 2026-12-01 | [Q-004](261201-clock-time-types-followup-discussion.md#q-004-ipc-サーバー設定のゼロ既定値の扱い)、[Q-005](261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型)、[Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) |
| [LADR-005](#ladr-005-porter-の未設定状態の表し方) | porter の未設定状態の表し方 | 2026-12-02 | [Q-010](261201-clock-time-types-followup-discussion.md#q-010-porter-の未設定状態の表し方)、[Q-011](261201-clock-time-types-followup-discussion.md#q-011-seqlock-で保持する時刻の有効状態)、[Q-012](261201-clock-time-types-followup-discussion.md#q-012-porter-の移行範囲)、[Q-017](261201-clock-time-types-followup-discussion.md#q-017-tcp-の-ping-最終受信時刻のゼロ値の判定) |
| [LADR-006](#ladr-006-porter-の既定値定数の扱い) | porter の既定値定数の扱い | 2026-12-01 | [Q-013](261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) |

## LADR-001 継続案件の開始と対象

決定者: Tetsuo Honda  
最終更新日: 2026-12-01

### 背景と課題

元案件 `261129-clock-time-types` の残課題一覧には、元案件の最終仕様が表し方を定めていないため判断待ちとした BL-101 (サービス登録設定の時間項目) と BL-102 (porter の内部状態の単調時刻のゼロ値) があります。これらを、どの手順と案件で検討するかを決める必要がありました。  
あわせて、同じ残課題一覧の BL-103 から BL-107 と、調査で見つかった process-orchestration-sample の IPC サーバー設定を、この案件で扱うかどうかを決める必要がありました。

### 得られた事実

- 対策元 `261129-clock-time-types-backlog.md` の BL-101 と BL-102 は、状態が「要判断」でした (2026-12-01 の継続案件の開始前の記載)。
- BL-103、BL-106、BL-107 は振る舞いを変えない命名と説明の修正です。porter `672da04` と cplat `8a6caad2` で、`config_schema.h` の `_MS` 付き列挙子 18 種類、`porter_const.h` の 123 行目から 137 行目の説明、`bench_timer.c` の 34 行目と 35 行目の旧 API 名が残っています。見送り理由だった Windows 側の変更は、2026-12-01 にルート `d9201f97` へ取り込み済みです。
- BL-104 の測定条件は、元案件の全体管理文書に「1024 slot、実 helper の直接呼び出し、writer 競合と fallback を含む条件」の 1 文があるだけで、手順と評価項目は用意されていません。
- BL-105 は、実機の休止の操作と Windows 側のセッションが必要です。
- process-orchestration-sample の `pos_ipc_server_options` の `idle_timeout` と `io_timeout` は、時間幅のゼロを既定値の選択に使っています (`ipc.h` の 164 行目から 176 行目、`ipc_server.c` の 306 行目から 324 行目)。

### 決定

BL-101 と BL-102 を、agree-before-implement の手順による継続案件 `261201-clock-time-types-followup` で対策します。  
同じ案件で、BL-103 (porter の内部列挙子の改名)、BL-106 (porter の既定値定数の説明の修正)、BL-107 (`bench_timer.c` の説明の修正)、BL-104 (型付きの高速キャッシュの性能測定)、IPC サーバー設定の `idle_timeout` と `io_timeout` の移行を行います。  
BL-104 は、旧版 (porter `cd5a172` の親)、現在の版 (porter `672da04`)、BL-102 の移行の後の版の 3 つを同じ測定プログラムで測ります。測定プログラムはセッションの一時ディレクトリに置き、合否のしきい値は設けず、結果と測定環境を記録します。  
BL-105 (システム休止を伴う待機の実機確認) は、この案件では実施せず、この案件の残課題一覧へ転記します。

### 経緯

Table: LADR-001 の経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-01 (発言時刻未取得) | 対話での指示 | 「app/cplat/docs/prompts/current/261129-clock-time-types-backlog.md は、discussion を開始しましょう」 | なし | 新規に決定 (BL-101 と BL-102 を継続案件で検討) |
| 2026-12-01 19:19 | [Q-002](261201-clock-time-types-followup-discussion.md#q-002-作業中摘出の小修正の範囲) | A、B、C: BL-103、BL-106、BL-107 を対策する | なし | 決定を補足 (3 件を範囲に追加) |
| 2026-12-01 19:19 | [Q-003](261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲) | A: BL-104 の性能測定をこの継続案件で実施する (B の BL-105 は未選択) | なし | 決定を補足 (BL-104 を範囲に追加、BL-105 は範囲外) |
| 2026-12-01 19:19 | [Q-004](261201-clock-time-types-followup-discussion.md#q-004-ipc-サーバー設定のゼロ既定値の扱い) | A: この継続案件の範囲に含め、BL-101 と同じ表し方で移行する | なし | 決定を補足 (IPC サーバー設定を範囲に追加) |
| 2026-12-01 19:37 | [Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) | A: 旧版、現在の版、BL-102 の移行の後の版の 3 つを測る | なし | 決定を補足 (BL-104 の測定の対象の版) |

## LADR-002 元案件の第 3 ゲートへの進め方

決定者: Tetsuo Honda  
最終更新日: 2026-12-01

### 背景と課題

元案件の作業 WBS は、4.4 (受入条件との照合) が BL-101 と BL-102 の判断待ちで要注意のままでした。BL-101 と BL-102 をこの継続案件へ移した時点で、元案件を第 3 ゲート (成果物の承認) へ進めるかを決める必要がありました。

### 得られた事実

- 元案件の実装はコミット済みで、CI の実行 46540921063 は全ジョブが成功しています (元案件の全体管理文書の記録)。
- `app/general` の案件 `261128-reorder-topdown-conditional-blocks` の第 2 段と、cplat の案件 `261130-cplat-account-session` は、元案件の完了を着手または再開の条件にしています。

### 決定

BL-101 と BL-102 のこの継続案件への移管をもって、元案件の WBS 4.4 を完了にし、元案件を第 3 ゲートへ進めます。

### 経緯

Table: LADR-002 の経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-01 19:19 | [Q-001](261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) | A: 移管をもって元案件の WBS 4.4 を完了にし、元案件を第 3 ゲートへ進める | なし | 新規に決定 |

## LADR-003 サービス登録設定の時間項目の表し方

決定者: Tetsuo Honda  
最終更新日: 2026-12-02

### 背景と課題

`cplat_service_install_options` の 4 つの時間項目 (再起動遅延、起動回数の集計期間、watchdog、PRESHUTDOWN 猶予) は、単位付きの符号なし整数で、0 を既定値の選択に使っています。元案件の最終仕様は、制御状態と実効の時間幅を分けると定めており、型、無効化フラグとの関係、時間幅 0 の扱い、OS の単位への変換、項目名を決める必要がありました。

### 得られた事実

- 現在の定義は `prod/include/cplat/service/service.h` の 223 行目から 234 行目です。0 を既定値へ置き換える処理は `service_linux.c` の 330 行目から 338 行目と `service_windows.c` の 250 行目から 254 行目にあります。
- 値を設定している利用側は serviceLinuxTest と serviceWindowsTest だけです。service-sample は `NULL` を渡します。
- porter の `potr_time_setting` (`porter_type.h` の 143 行目から 148 行目) は、`value`、`control`、`uint32_t _pad` の並びです。porter の `POTR_TIME_CONTROL_VALUE` は 0 です。
- systemd の時間指定は `us`、`ms`、`s` の単位付きで空白なしに書け、内部の分解能はマイクロ秒です (see: https://www.freedesktop.org/software/systemd/man/latest/systemd.time.html)。`RestartSec=0` は待機なしの再起動、`StartLimitIntervalSec=0` は起動回数の制限の無効、`WatchdogSec=0` は watchdog の無効です。
- Windows の `SC_ACTION.Delay` の説明は「The time to wait before performing the specified action, in milliseconds.」で、0 に特別な意味や下限の記載はありません (see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-sc_action)。`SERVICE_PRESHUTDOWN_INFO.dwPreshutdownTimeout` の説明は「The time-out value, in milliseconds.」で、0 の扱いの記載はありません (see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_preshutdown_info)。再起動遅延 0 の実機での振る舞いは確認していません。
- 現在の Windows の実装は、再起動遅延が `DWORD` のミリ秒に収まらない場合に `CPLAT_ERR_INVALID_ARGUMENT` を返します (`service_windows.c` の 258 行目から 261 行目)。

### 決定

- cplat の clock に、公開の型として、制御種別 `cplat_timespan_control` (`CPLAT_TIMESPAN_CONTROL_DEFAULT = 0`、`CPLAT_TIMESPAN_CONTROL_VALUE = 1`、`CPLAT_TIMESPAN_CONTROL_DISABLED = 2`) と、時間幅との組 `cplat_timespan_setting` (`cplat_timespan value`、`cplat_timespan_control control`、`uint32_t _pad`) を追加します。ゼロ初期化は「利用先の既定値」になります。
- `cplat_service_install_options` の 4 項目を `cplat_timespan_setting` にし、名前を `restart_delay`、`start_limit_interval`、`watchdog_timeout`、`preshutdown_timeout` にします。
- `disable_watchdog` を削除し、`watchdog_timeout` の制御種別の「無効」で表します。`disable_auto_restart` はフラグとして残します。「無効」を受理する項目は `watchdog_timeout` だけです。
- 時間幅 0 は、再起動遅延だけ受理します (待機なしの再起動)。集計期間、watchdog の期限、PRESHUTDOWN 猶予の 0 は `CPLAT_ERR_INVALID_ARGUMENT` にします。
- OS の設定へ反映するときは、正の端数を OS の単位へ切り上げます (Linux はマイクロ秒、Windows はミリ秒)。負の時間幅と無期限は拒否し、OS の単位の表現範囲の超過は `CPLAT_ERR_INVALID_ARGUMENT` にします。起動回数の制限の検査は、OS の単位への変換の前の時間幅で計算します。
- porter の `potr_time_setting` は、継承と OS 既定値を持ち意味が異なるため、この案件では共通の型へ移しません。
- Windows で OS の構造体へ渡す値 (ミリ秒への切り上げの結果) は、testfw の `mock_windows` に加える `ChangeServiceConfig2W` の mock で確かめます。外部関数の mock は testfw で用意します。

### 経緯

Table: LADR-003 の経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-01 19:19 | [Q-005](261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型) | A: cplat の clock に、既定値を 0 とする共通の制御種別と時間幅の組の型を追加し、4 項目をその型にする | なし | 新規に決定 |
| 2026-12-01 19:19 | [Q-006](261201-clock-time-types-followup-discussion.md#q-006-無効化フラグと制御種別の関係) | A: watchdog の無効化だけを制御種別の「無効」へ統合し、`disable_auto_restart` はフラグとして残す | なし | 決定を補足 (無効化フラグの扱い) |
| 2026-12-01 19:19 | [Q-007](261201-clock-time-types-followup-discussion.md#q-007-時間幅ゼロの受理) | A: 再起動遅延だけ 0 を受理し、集計期間、watchdog の期限、PRESHUTDOWN 猶予の 0 は拒否する | なし | 決定を補足 (時間幅 0 の扱い) |
| 2026-12-01 19:19 | [Q-008](261201-clock-time-types-followup-discussion.md#q-008-os-の単位への変換規則) | A: 正の端数を OS の単位へ切り上げる | なし | 決定を補足 (変換規則。Context の前提の負値・無期限の拒否と範囲超過の結果コードを含む) |
| 2026-12-01 19:19 | [Q-009](261201-clock-time-types-followup-discussion.md#q-009-サービス登録設定の時間項目の名前) | A: `watchdog_timeout` (生存通知の期限) | なし | 決定を補足 (項目名) |
| 2026-12-02 12:11 | [Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方) | B: testfw に `ChangeServiceConfig2W` の mock を加えて確かめる | 「B であるべき。外部関数のモックは、testfw で用意したいので」 | 決定を補足 (Windows の切り上げの確かめ方) |

## LADR-004 IPC サーバー設定の時間項目の表し方

決定者: Tetsuo Honda  
最終更新日: 2026-12-01

### 背景と課題

process-orchestration-sample の `pos_ipc_server_options` の `idle_timeout` と `io_timeout` は、時間幅のゼロを既定値の選択に使っており、BL-101 と同じ種類の不一致です。この継続案件で扱うか、どの表し方にするかを決める必要がありました。

### 得られた事実

- `ipc_server.c` の 306 行目から 324 行目は、ゼロの時間幅を既定値 (アイドル 30 秒、入出力 5 秒) へ置き換えます。326 行目から 334 行目は、置き換えた後の値が無期限、負値、非正規形、ゼロのいずれかであれば `CPLAT_ERR_INVALID_ARGUMENT` を返します。
- 並行案件 `261130-process-orchestration-sample-remaining-backlog` (2026-12-01 時点で最終仕様の承認待ち) は、`ipc.h`、`ipc_server.c`、`ipcUnitTest.cc` の別の箇所を変更する予定です。実施順を示した指示と記録はありません。

### 決定

`idle_timeout` と `io_timeout` を、[LADR-003](#ladr-003-サービス登録設定の時間項目の表し方) の `cplat_timespan_setting` にし、この継続案件で移行します。  
IPC の作業は、並行案件 `261130-process-orchestration-sample-remaining-backlog` の U0、U3a、U5、U10、U11 の完了の後に行います。この継続案件の cplat と porter の作業は、並行案件を待たずに進めます。  
「値」で指定できる時間幅は正の有限値だけです。時間幅 0、負値、無期限、非正規形、「無効」は `CPLAT_ERR_INVALID_ARGUMENT` にします。

### 経緯

Table: LADR-004 の経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-01 19:19 | [Q-004](261201-clock-time-types-followup-discussion.md#q-004-ipc-サーバー設定のゼロ既定値の扱い) | A: この継続案件の範囲に含め、BL-101 と同じ表し方で移行する | なし | 新規に決定 |
| 2026-12-01 19:19 | [Q-005](261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型) | A: cplat の clock に共通の型を追加する | なし | 決定を補足 (使う型) |
| 2026-12-01 19:37 | [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) | A: 並行案件の該当する作業 (U0、U3a、U5、U10、U11) の完了の後に、この継続案件の IPC の作業を行う | なし | 決定を補足 (実施順) |

## LADR-005 porter の未設定状態の表し方

決定者: Tetsuo Honda  
最終更新日: 2026-12-02

### 背景と課題

porter の内部状態は、単調時刻の秒とナノ秒が両方 0 であることを「未設定」「要求なし」「未受信」などの状態に使っています。元案件の最終仕様は、この状態を単調時刻の数値 0 だけで表さないと定めており、表し方、seqlock で保持する時刻の扱い、移行する範囲を決める必要がありました。

### 得られた事実

- 内部ヘッダーには「ゼロ値は未受信」などの注記が 22 か所あります (`potr_context.h`、`protocol/receiver_report.h`、`potr_flow_control.h`)。判定の式と判定用の静的関数 (`receiver_report.c` の `monotonic_is_zero()`、`thread_recv_health.c` の `monotonic_time_unset()`) の呼び出しは、`potr_flow_control.c`、`receiver_report.c`、`potr_recv_thread.c`、`potr_send_thread.c`、`thread_recv_window.c`、`thread_recv_report.c`、`thread_recv_health.c`、`potr_context.h`、`potr_flow_control.h` にあります (porter `672da04`)。
- 注記のない項目にも同じ使い方があります。`potr_context.h` の `next_report_at` と `flow_slow_next_check_at`、`potr_flow_control.c` の 66 行目から 68 行目の 3 項目、関数の引数と戻り値 (`thread_recv_health_check_slow_peers()` の戻り値、`potr_internal_flow_control_note_queue_full()` の `now`、`potr_internal_flow_control_collect_slow_peers_locked()` の `next_check`、`flow_send_limit_judge()` の `stalled_at`)、時刻の取得に失敗したときにゼロ値を代わりに使う 3 か所 (`potr_flow_control.c`)、送出可能キャッシュへゼロ値の期限を格納する 2 か所 (`potr_context.h` の 902 行目と 929 行目) です。
- seqlock の単調時刻 (`potr_context.h` の 324 行目から 392 行目) を使う項目は 4 つで、ゼロ値を書き込んで状態を表しているのは `flow_request_expire_at` と `flow_first_limit_at` です。
- porter の内部の構造体は、明示パディングのメンバーで境界をそろえています。
- 該当する項目と関数を参照するテストのソースは、`receiverReportTest.cc`、`potrFlowControlTest.cc`、`threadRecvHealthTest.cc` など 12 ファイルで、ほかに `mock_porter` の 4 関数があります。

### 決定

- porter の内部に、有効状態付きの単調時刻の型 `potr_internal_optional_monotonic_time` (`cplat_monotonic_time value`、`bool is_set`) を 1 つ設け、補助関数で設定、解除、判定を行います。cplat の公開 API には追加しません。
- seqlock で保持する単調時刻は、同じ seqlock の世代の中に有効状態を加え、値と一体で読み書きします。
- ゼロ値を状態に使うすべての項目 (内部ヘッダーの注記のある項目、注記のない同じ使い方の項目、関数の引数と戻り値、関数内の局所変数、スロットの使用状態、送出可能キャッシュの記録なし) を移し、判定用の静的関数 2 つを廃止します。すでに有効状態の項目を別に持つものは対象にしません。
- TCP の PING 最終受信時刻 (`tcp_last_ping_recv_at`) も、PING タイムアウトの判定にゼロ値の判定があるため、同じ型へ移します。

### 経緯

Table: LADR-005 の経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-01 19:19 | [Q-010](261201-clock-time-types-followup-discussion.md#q-010-porter-の未設定状態の表し方) | A: porter 内部に有効状態付きの単調時刻の型を 1 つ設け、補助関数で設定・解除・判定する | なし | 新規に決定 |
| 2026-12-01 19:19 | [Q-011](261201-clock-time-types-followup-discussion.md#q-011-seqlock-で保持する時刻の有効状態) | A: 同じ seqlock の世代の中に有効状態を加え、値と一体で読み書きする | なし | 決定を補足 (seqlock の扱い) |
| 2026-12-01 19:19 | [Q-012](261201-clock-time-types-followup-discussion.md#q-012-porter-の移行範囲) | A: ゼロ値を状態に使うすべての項目を移し、判定用の静的関数 2 つを廃止する | なし | 決定を補足 (移行する範囲) |
| 2026-12-02 07:43 | [Q-017](261201-clock-time-types-followup-discussion.md#q-017-tcp-の-ping-最終受信時刻のゼロ値の判定) | A: 有効状態付きの型へ移す | 「A でよい」 | 決定を補足 (`tcp_last_ping_recv_at` を移行の対象に加える) |

## LADR-006 porter の既定値定数の扱い

決定者: Tetsuo Honda  
最終更新日: 2026-12-01

### 背景と課題

porter の公開ヘッダーの時間の既定値定数 (`POTR_DEFAULT_*_MS`) の説明に、「0 = 無効」など整数ミリ秒の設定だった時の意味が残っています。説明の修正だけにするか、定数の形も変えるかを決める必要がありました。

### 得られた事実

- 定数は `porter_const.h` の 123 行目から 137 行目にあり、ミリ秒の整数です。現在の設定では、無効、OS 既定値、継承は `potr_time_control` で指定します。
- 定数は、porter の製品コード、`docs/protocol.md`、`porter-bench.cc`、テストから参照されています。

### 決定

説明だけを制御種別と時間幅の意味に合わせて直し、整数ミリ秒の定数の名前と値は変えません。

### 経緯

Table: LADR-006 の経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-01 19:19 | [Q-013](261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) | A: 説明だけを制御種別と時間幅の意味に合わせて直し、整数ミリ秒の定数は残す | なし | 新規に決定 |
