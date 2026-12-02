<!--
生成元: agree-before-implement スキル
文書種別: 検討用 Markdown (discussion)
最終更新日時: 2026-12-02 05:40:00 JST
最終更新エージェント: claude code (Opus 5.5。主セッション session_01KJc53TZjC4n3HNnmdD9bpw から起動したサブエージェント)
稼働 OS: Linux (WSL)
上流文書: `261201-clock-time-types-followup-overview.md` (全体管理文書)。削除されている場合があります。
下流文書: `261201-clock-time-types-followup-lightadr.md` (簡易 ADR)、`261201-clock-time-types-followup-design.md` (最終仕様)、`261201-clock-time-types-followup-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。ユーザーが編集した最新版を読み直し、上流文書の全体管理文書が存在する場合は、その再開手順に従って作業 WBS の `← **CURRENT**` の項目から再開します。存在しない場合は、各 Q の **Status** から未回答と未解決の Q を特定し、扱いをユーザーに確認してください。この文書には Q&A の本文だけを置き、新しい Q は末尾へ追記します。作業 WBS、質問一覧、観点別の確認などの管理情報をこの文書へ追加しないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261201 時計・時刻型の継続 検討

## 明確化のための確認項目

元案件 `261129-clock-time-types` の残課題 BL-101 と BL-102 は、元案件の最終仕様が表し方を定めていないため、判断待ちになっています。  
この文書では、範囲の確認 (Q-001 から Q-004)、BL-101 のサービス登録設定 (Q-005 から Q-009)、BL-102 の porter の内部状態 (Q-010 から Q-012)、BL-106 の既定値定数 (Q-013) を順に確認します。  
調査の基準は、ルート `d9201f97`、`app/cplat` `8a6caad2`、`app/porter` `672da04` の作業ツリーです。

### Q-001 元案件の第 3 ゲートへの進め方

**Status**

解決済み

**Question**

BL-101 と BL-102 をこの継続案件へ移した時点で、元案件 `261129-clock-time-types` を第 3 ゲート (成果物の承認) へ進めますか。

**Context**

- **経緯と背景**: 元案件の作業 WBS は、4.4 (受入条件との照合) が要注意 (⚠️) で、理由は BL-101・BL-102 の判断待ちです。5 (第 3 ゲート) は未着手です。元案件の実装はコミット済みで、CI の実行 46540921063 は全ジョブが成功しています。
- **ほかの案件の待ち**: `app/general` の案件 `261128-reorder-topdown-conditional-blocks` の第 2 段は、着手条件に「並行案件 `261129-clock-time-types` の完了」を含み、その解釈を同案件の Q-009 で確認中です。cplat の案件 `261130-cplat-account-session` (保留中) も、`261129-clock-time-types` の第 3 ゲートの後に最終仕様の作成を再開するとしています。
- **影響**: 案 A では、元案件の WBS 4.4 を「BL-101・BL-102 は継続案件へ移管」として完了にし、元案件の成果物の承認を先に受けられます。案 B では、この継続案件の完了まで、元案件と上記 2 案件の待ちが続きます。
- どちらの案でも、元案件の文書を `past/` へ移すかどうかは別の判断です。対策元 backlog の BL-101・BL-102 は、この継続案件の完了まで「検討中」以降の状態で残ります。

```text
案 A: 元案件の overview
  - ✅ 4.4. 対象範囲の検証、受入条件との照合。BL-101・BL-102 は継続案件 261201-clock-time-types-followup へ移管
  - ⏸️ 5. 成果物の承認 (第 3 ゲート) ← 次に提示
```

```text
案 B: 元案件の overview
  - ⚠️ 4.4. ... BL-101・BL-102 は継続案件 261201-clock-time-types-followup の完了待ち
  - ⏸️ 5. 成果物の承認 (第 3 ゲート) ← 継続案件の完了後に提示
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 移管をもって元案件の WBS 4.4 を完了にし、元案件を第 3 ゲートへ進める
- [ ] B: この継続案件が完了するまで、元案件の第 3 ゲートを保留する
- [ ] C: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (移管をもって元案件の WBS 4.4 を完了にし、元案件を第 3 ゲートへ進める) の選択を確認しました。補足はありません。元案件の全体管理文書と残課題一覧の更新は、この継続案件とは別の担当が行うため、この案件の文書からは変更しません。対策元の BL-101・BL-102 が、この継続案件の完了まで「検討中」以降の状態で残ることと矛盾しません。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 実装済みの成果物の受入と、未決の仕様判断の分離を優先し、ほかの案件の待ちの解消を次に置きました。  
理由: BL-101・BL-102 は元案件の最終仕様が定めていない表し方の判断であり、元案件で実装した型・API・通信の受入とは独立しています。判断と実装をこの継続案件で行えば、元案件の成果物の承認を待たせる理由がなくなります。案 B は、元案件の範囲で全不一致を解消してから受入を受ける点で一貫していますが、2 案件の待ちが長引きます。

### Q-002 作業中摘出の小修正の範囲

**Status**

解決済み

**Question**

対策元 backlog の BL-103、BL-106、BL-107 のうち、この継続案件で対策するものはどれですか。

**Context**

3 件とも振る舞いを変えない命名・説明の修正で、元案件では「Windows 側の整形の取り込みと衝突しないよう」または「コードを変更しない指示のため」に見送りました。Windows 側の変更は 2026-12-01 にルート `d9201f97` へ取り込み済みで、見送り理由のうち前者は解消しています。また、トップ ダウン順の並べ替えの案件 `261128-reorder-topdown-conditional-blocks` の対象 (2026-12-01 の実測で 19 ファイル) に porter のファイルは含まれていません。

Table: 3 件の現状

| 課題 | 対象 | 現状 (2026-12-01 の確認) |
| --- | --- | --- |
| BL-103 | porter の `config_schema.h`、`config_schema.c`、`config_check.c` | `POTR_CONFIG_GFIELD_*_MS` と `POTR_CONFIG_SFIELD_*_MS` の 18 種類が残る。設定キーからは `_ms` を除いた後 |
| BL-106 | porter の公開ヘッダー `porter_const.h` | `POTR_DEFAULT_CONNECT_TIMEOUT_MS` (「0 = OS デフォルト」)、ヘルス チェックの既定値 4 件 (「0 = 無効」)、close 待機 (「0 = 待機なし」) など。定数の扱いは [Q-013](#q-013-porter-の既定値定数の扱い) |
| BL-107 | cplat の `prod/src/cmd/bench-io/bench_timer.c` 33 行目から 35 行目 | `elapsed_ns()` の前方宣言の説明に、廃止した `cplat_timespec_diff_ms()` と `cplat_timespec_sub()` の名前が残る |

**Answer**

選択方式: 複数選択

- [x] A: (推奨) BL-103 (内部列挙子の改名) を対策する
- [x] B: (推奨) BL-106 (既定値定数の説明の修正) を対策する
- [x] C: (推奨) BL-107 (bench_timer.c の説明の修正) を対策する
- [ ] D: いずれも対策せず、対策元 backlog に残す
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A、B、C (BL-103、BL-106、BL-107 のすべてを対策) の選択を確認しました。案 D は未選択で、複数選択の内容に矛盾はありません。現在のソース (porter `672da04`、cplat `8a6caad2`) で、`config_schema.h` の `_MS` 付き列挙子 18 種類 (参照は `config_schema.c` に 36 行、`config_check.c` に 11 行)、`porter_const.h` の 123 行目から 137 行目の説明、`bench_timer.c` の 34 行目と 35 行目の旧 API 名が残っていることを確認しました。BL-103 (内部列挙子の改名) と [Q-013](#q-013-porter-の既定値定数の扱い) の案 A (公開の整数ミリ秒の定数は `_MS` を残す) は対象が異なり、整合します。未解決事項はありません。

**Recommendation**

推奨: A、B、C  
優先した基準: 移行を先送りせず理想の最終形を保つこと (リポジトリの方針) を優先し、変更量の小ささを補助の判断材料にしました。  
理由: 3 件とも元案件の「互換層を残さず利用側と検証を同期する」の残りであり、見送り理由 (Windows 側の整形との衝突) は取り込みで解消しています。BL-102 と BL-103 は porter の同じ時期の変更になり、検証をまとめられます。

**Related**

[Q-013](#q-013-porter-の既定値定数の扱い)、`261129-clock-time-types-backlog.md` の BL-103、BL-106、BL-107

### Q-003 検証の残りの範囲

**Status**

解決済み

**Question**

対策元 backlog の BL-104 (型付きの高速キャッシュの性能測定) と BL-105 (システム休止を伴う待機の実機確認) のうち、この継続案件で実施するものはどれですか。

**Context**

- **BL-104**: 元案件で計画した旧版と新版の比較測定 (1024 slot、実 helper の直接呼び出し、writer 競合と fallback を含む条件) は、外部のエージェントの利用枠が尽きたため未実施です。現在の委譲先は Claude の Opus・Sonnet のサブエージェントに限られます。測定にかかる時間は見積もっていません。
- **BL-105**: 受入条件の「休止時間」は模擬時計の局所テストで確認済みです。実機の休止を伴う確認は、元案件の最終仕様で「範囲とコストを説明して確認を得てから行う」としています。WSL 上では実機の休止を再現できず、Windows 側のセッション (cplat の Windows テストは約 2 時間) とユーザーによる休止の操作が必要です。
- 2 件は BL-101・BL-102 とは独立しており、この継続案件に含めなくても、BL-101・BL-102 の判断と実装には影響しません。

**Answer**

選択方式: 複数選択

- [x] A: (推奨) BL-104 の性能測定をこの継続案件で実施する
- [ ] B: BL-105 の実機確認をこの継続案件で実施する
- [ ] C: どちらも実施せず、対策元 backlog に残す
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (BL-104 の性能測定を実施) だけの選択を確認しました。案 B は未選択のため、BL-105 (システム休止を伴う実機確認) はこの継続案件では実施せず、この案件の残課題一覧へ転記します。BL-104 の測定条件 (1024 slot、実 helper の直接呼び出し、writer 競合、fallback) は元案件の記録に 1 文があるだけで、手順と評価項目は用意されていません。測定の対象は porter の送出可能キャッシュ (`potr_internal_flow_peer_ready_entry`) と seqlock の単調時刻 (`potr_internal_atomic_monotonic_time`) で、どちらも [Q-011](#q-011-seqlock-で保持する時刻の有効状態) と [Q-012](#q-012-porter-の移行範囲) の回答により BL-102 で形が変わります。測定する版 (BL-102 の移行の前か後か) をこの回答からは決められないため、[Q-015](#q-015-性能測定の対象の版) で確認します。BL-104 を実施する判断自体は確定しています。

**Recommendation**

推奨: A  
優先した基準: 性能の受入記録の欠落を埋めることを優先し、ユーザーの操作と長時間の実機作業を要するものは別に扱いました。  
理由: BL-104 は元案件で計画済みの受入記録であり、担当を Claude のサブエージェントへ変えれば WSL 上で実施できます。BL-105 は実機の休止操作が必要で、範囲とコストの説明と確認が別途要るため、この案件の進行を止めないよう分けることを推奨します。BL-104 の所要時間は未見積もりのため、実施する場合は最終仕様で測定の手順と上限を定めます。

**Related**

[Q-015](#q-015-性能測定の対象の版)

### Q-004 IPC サーバー設定のゼロ既定値の扱い

**Status**

解決済み

**Question**

process-orchestration-sample の IPC サーバー設定で、時間幅のゼロを既定値の選択に使っている `idle_timeout` と `io_timeout` を、この継続案件で扱いますか。

**Context**

- **経緯と背景**: BL-101 と同じ種類の不一致を調べる過程で見つけました。対策元 backlog には記録がありません。元案件の最終仕様は「service の登録設定や IPC の既定値選択も、その制御状態と実効の時間幅を分けます」と定めています。
- **根拠資料**: [ipc.h](../../../../process-orchestration-sample/prod/include/process_orchestration/ipc.h) の 164 行目から 176 行目、[ipc_server.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_server.c) の 306 行目から 330 行目

```c
/* ipc.h (現状) */
 *  idle_timeout と io_timeout は有限の正規形の非負時間を指定します。無期限と負値は指定できません。
 *  ゼロは各既定値の選択に使います。
    cplat_timespan idle_timeout;         /**< 持続接続アイドル切断期限 (ゼロ時は既定値)。 */
    cplat_timespan io_timeout;           /**< 1 要求の送受信タイムアウト (ゼロ時は既定値)。 */

/* ipc_server.c (現状) */
    if (cplat_timespan_is_zero(server->options.idle_timeout))
    {
        rc = cplat_timespan_from_seconds(POS_IPC_DEFAULT_IDLE_TIMEOUT_SECONDS, &server->options.idle_timeout);
```

- 同じ構造体の `worker_count`、`max_connections`、`max_payload_size` も「0 時は既定値」ですが、時間幅ではないため、この Q の対象外として扱っています。
- process-orchestration-sample には進行中の案件 `261130-process-orchestration-sample-remaining-backlog` がありますが、その文書に `idle_timeout` と「ゼロ時は既定値」の記載はありません。
- 案 A を選ぶ場合、表し方は [Q-005](#q-005-サービス登録設定の時間項目の型) の回答に合わせます。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) この継続案件の範囲に含め、BL-101 と同じ表し方で移行する
- [ ] B: この継続案件の残課題一覧に記録し、別の案件で扱う
- [ ] C: process-orchestration-sample の進行中の案件へ引き継ぐ
- [ ] D: 時間幅のゼロを既定値の選択に使う現状を容認する
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (この継続案件の範囲に含め、BL-101 と同じ表し方で移行) の選択を確認しました。[Q-005](#q-005-サービス登録設定の時間項目の型) の案 A により、`idle_timeout` と `io_timeout` を cplat の共通の制御種別と時間幅の組の型にします。現在の `ipc_server.c` (326 行目から 330 行目) は、既定値を解決した後の値が無期限、負値、非正規形、ゼロのいずれかであれば `CPLAT_ERR_INVALID_ARGUMENT` を返します。このため、移行後も「値」で指定できる時間幅は正の有限値だけで、時間幅 0 の指定は現行の検査と同じく拒否になります。「無効」は、元案件の最終仕様の「その意味を持つ設定だけが受理する制御指定」に従い、この 2 項目では拒否になります。並行案件 `261130-process-orchestration-sample-remaining-backlog` (最終仕様の承認待ち) が `ipc_server.c`、`ipc.h`、`ipcUnitTest.cc` の別の箇所を変更する予定で、どちらを先に行うかは決まっていません。[Q-014](#q-014-ipc-の作業と並行案件の実施順) で確認します。範囲に含める判断自体は確定しています。

**Recommendation**

推奨: A  
優先した基準: 同じ規則の違反を同じ判断で揃えること (設計ポリシーの統一) を優先しました。  
理由: BL-101 で決める「既定値の選択と時間幅を分ける表し方」をそのまま適用でき、別々に決めると表し方が分かれるおそれがあります。案 C は進行中の案件の範囲を変えるため、その案件側での確認も必要になります。

**Related**

[Q-005](#q-005-サービス登録設定の時間項目の型)、[Q-014](#q-014-ipc-の作業と並行案件の実施順)

### Q-005 サービス登録設定の時間項目の型

**Status**

解決済み

**Question**

`cplat_service_install_options` の 4 つの時間項目 (再起動遅延、起動回数の集計期間、watchdog、PRESHUTDOWN 猶予) を、どの型で表しますか。

**Context**

- **現状**: [service.h](../../../prod/include/cplat/service/service.h) の 223 行目から 234 行目です。4 項目は単位付きの符号なし整数で、0 を既定値の選択に使います。構造体の説明は「NULL またはゼロ初期化 (`{0}`) を渡した場合、すべての項目に安全な既定値を適用します」です。

```c
typedef struct cplat_service_install_options
{
    const char *run_args;
    unsigned int restart_delay_sec;        /**< 自動再起動遅延 [s] (0 時は既定 5 [s])。 */
    unsigned int start_limit_interval_sec; /**< Linux: 起動回数集計期間 [s] (0 時は既定 60 [s])。 */
    unsigned int start_limit_burst;        /**< Linux: 期間内最大起動回数 (0 時は既定 5 回)。 */
    unsigned int watchdog_sec;             /**< Linux: WatchdogSec [s] (0 時は既定 30 [s])。 */
    unsigned int preshutdown_timeout_ms;   /**< Windows: PRESHUTDOWN 猶予 [ms] (0 時は既定 30000 [ms])。 */
    int disable_auto_restart;
    int disable_watchdog;
    int disable_oom_protection;
} cplat_service_install_options;
```

- **実装**: `service_linux.c` (330 行目から 340 行目) と `service_windows.c` (250 行目から 254 行目) が、0 を `service_internal.h` の既定値 (`CPLAT_SERVICE_DEFAULT_*`) へ置き換えます。
- **利用側**: 製品コードで値を設定している箇所はありません。service-sample は `cplat_service_install(def, NULL)` で既定値だけを使います。値を設定しているのは serviceLinuxTest (4 か所) と serviceWindowsTest (2 か所) です。
- **porter の先例**: porter は `potr_time_control` (`VALUE = 0`、`INHERIT`、`DISABLED`、`OS_DEFAULT`) と `cplat_timespan` の組 `potr_time_setting` で設定を表しています。porter の `VALUE = 0` はゼロ初期化で「時間幅を使う」になるため、service の「ゼロ初期化は既定値」の契約にはそのまま使えません。
- **判断の影響**: 公開構造体の破壊的変更です。案 A は cplat の clock に公開の型を追加し、[Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い) の IPC 設定でも同じ型を使えます。案 B は service だけで閉じます。案 C は型を増やしませんが、項目ごとにフラグが増えます。案 D は元案件の最終仕様との不一致を容認します。
- 制御種別の具体的な列挙子 (無効を持つか) は [Q-006](#q-006-無効化フラグと制御種別の関係) と [Q-007](#q-007-時間幅ゼロの受理)、項目名は [Q-009](#q-009-サービス登録設定の時間項目の名前) で確認します。

```c
/* 案 A (推奨): cplat の clock に、既定値を 0 とする共通の制御付き時間幅を置く */
typedef enum cplat_timespan_control
{
    CPLAT_TIMESPAN_CONTROL_DEFAULT = 0,  /* 利用先の既定値。ゼロ初期化で選ばれる */
    CPLAT_TIMESPAN_CONTROL_VALUE = 1,    /* value の時間幅を使う */
    CPLAT_TIMESPAN_CONTROL_DISABLED = 2  /* 機能を無効にする (Q-006 の回答次第) */
} cplat_timespan_control;

typedef struct cplat_timespan_setting
{
    cplat_timespan value;            /* control が VALUE の場合だけ参照 */
    cplat_timespan_control control;
    uint32_t _pad;
} cplat_timespan_setting;

typedef struct cplat_service_install_options
{
    const char *run_args;
    cplat_timespan_setting restart_delay;
    cplat_timespan_setting start_limit_interval;
    unsigned int start_limit_burst;
    cplat_timespan_setting watchdog_timeout;
    cplat_timespan_setting preshutdown_timeout;
    ...
} cplat_service_install_options;

/* 利用例: 再起動遅延だけを 1.5 秒にし、ほかは既定値 */
cplat_service_install_options options = {0};
options.restart_delay.control = CPLAT_TIMESPAN_CONTROL_VALUE;
(void)cplat_timespan_from_milliseconds(1500, &options.restart_delay.value);
```

```c
/* 案 B: service だけの制御付き時間幅を service.h に置く */
typedef enum cplat_service_time_control
{
    CPLAT_SERVICE_TIME_CONTROL_DEFAULT = 0,
    CPLAT_SERVICE_TIME_CONTROL_VALUE = 1
} cplat_service_time_control;

typedef struct cplat_service_time_setting
{
    cplat_timespan value;
    cplat_service_time_control control;
    uint32_t _pad;
} cplat_service_time_setting;
```

```c
/* 案 C: 時間幅と「指定あり」のフラグを項目ごとに並べる (フラグが 0 なら既定値) */
typedef struct cplat_service_install_options
{
    const char *run_args;
    cplat_timespan restart_delay;
    bool restart_delay_specified;
    cplat_timespan start_limit_interval;
    bool start_limit_interval_specified;
    ...
} cplat_service_install_options;
```

```c
/* 案 D: 現状の整数のまま。元案件の最終仕様の例外として、正本に「0 は既定値」の意味を明記する */
unsigned int restart_delay_sec; /* 0 時は既定 5 [s] */
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) cplat の clock に、既定値を 0 とする共通の制御種別と時間幅の組の型を追加し、4 項目をその型にする
- [ ] B: service.h に service だけの制御種別と時間幅の組の型を置き、4 項目をその型にする
- [ ] C: 4 項目を `cplat_timespan` にし、項目ごとに「指定あり」のフラグを加える
- [ ] D: 現状の整数のまま容認し、正本に例外として明記する
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (cplat の clock に、既定値を 0 とする共通の制御種別と時間幅の組の型を追加し、4 項目をその型にする) の選択を確認しました。型と列挙子の名前は、案 A の例示 (`cplat_timespan_control` の `DEFAULT = 0`、`VALUE = 1`、`DISABLED = 2`、`cplat_timespan_setting` の `value`、`control`、`_pad`) を使います。porter の `potr_time_setting` (`porter_type.h` の 143 行目から 148 行目) も同じ並び (`value`、`control`、`uint32_t _pad`) で、明示パディングの形がそろいます。ゼロ初期化が既定値になる現行契約 (`service.h` の 219 行目から 221 行目) を保てます。値を設定している利用側は serviceLinuxTest と serviceWindowsTest だけで、製品コードの利用側 (service-sample) は `NULL` を渡すため影響しません。cplat の案件 `261130-cplat-account-session` (保留中) も `service.h` のセッションのイベントの型を変更する予定ですが、登録オプションとは別の箇所で、最終仕様は再開時点のソースを読み直して作るとしているため、判断の食い違いはありません。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 元案件の最終仕様 (制御指定と時間幅の分離) との整合を最優先し、次に設計ポリシーの統一 (service と IPC で同じ表し方)、ゼロ初期化を既定値とする現行契約の維持の順に置きました。互換性は、初期段階では正しい最終形を優先するリポジトリの方針により判断材料にしていません。  
理由: 案 A は「既定値」「時間幅」「無効」を 1 つの型で区別でき、IPC 設定など cplat を使うほかの設定にも同じ形を使えます。案 B は service に閉じるため、IPC で同じ判断が要ると型が並立します。案 C は型を増やさない一方、フラグと値の組を項目ごとに書くため、無効の表し方を加えると項目がさらに増えます。案 D は元案件の最終仕様に反します。案 A でも porter の `potr_time_setting` (継承と OS 既定値を持ち、`VALUE = 0`) は意味が異なるため、この案件では porter を共通の型へ移しません。

**Related**

[Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い)、[Q-006](#q-006-無効化フラグと制御種別の関係)、[Q-007](#q-007-時間幅ゼロの受理)、[Q-008](#q-008-os-の単位への変換規則)、[Q-009](#q-009-サービス登録設定の時間項目の名前)

### Q-006 無効化フラグと制御種別の関係

**Status**

解決済み

**Question**

`disable_watchdog` と `disable_auto_restart` の 2 つの無効化フラグを、時間項目の制御種別の「無効」へ統合しますか。

**Context**

- **現状**: watchdog は `disable_watchdog` が非 0 のとき `WatchdogSec=` 行を出力しません。自動再起動は `disable_auto_restart` が非 0 のとき、Linux では `Restart=on-failure`・`RestartSec=`・`StartLimitIntervalSec=`・`StartLimitBurst=` のすべてを、Windows では再起動の失敗時動作を出力しません ([service_linux.c](../../../prod/libsrc/cplat/service/service_linux.c) の 394 行目から 411 行目)。
- watchdog のフラグは 1 つの時間項目 (watchdog の期限) だけに対応します。自動再起動のフラグは、再起動遅延、集計期間、上限回数 (時間幅でない) の 3 項目をまとめて切り替えます。
- この Q は [Q-005](#q-005-サービス登録設定の時間項目の型) で案 A、B、C のいずれかを選んだ場合に意味を持ちます。案 D の場合は回答不要です。

```c
/* 案 A (推奨): watchdog だけを統合する */
options.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED; /* disable_watchdog は削除 */
options.disable_auto_restart = true;                                 /* 自動再起動は従来どおりフラグ */
```

```c
/* 案 B: 両方を統合する。再起動遅延の DISABLED を「自動再起動なし」とする */
options.watchdog_timeout.control = CPLAT_TIMESPAN_CONTROL_DISABLED;
options.restart_delay.control = CPLAT_TIMESPAN_CONTROL_DISABLED; /* 集計期間と上限回数も無視される */
```

```c
/* 案 C: 統合しない。制御種別は DEFAULT と VALUE だけを持つ */
options.disable_watchdog = 1;
options.disable_auto_restart = 1;
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) watchdog の無効化だけを制御種別の「無効」へ統合し、`disable_auto_restart` はフラグとして残す
- [ ] B: 両方を統合し、再起動遅延の「無効」を自動再起動なしとする
- [ ] C: 統合せず、2 つのフラグを残す
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (watchdog の無効化だけを制御種別の「無効」へ統合し、`disable_auto_restart` はフラグとして残す) の選択を確認しました。`disable_watchdog` は削除し、`watchdog_timeout` の制御種別の「無効」で表します。再起動遅延、集計期間、PRESHUTDOWN 猶予には「無効」の意味を与えないため、元案件の最終仕様の「その意味を持つ設定だけが受理する制御指定」に従い、これらの項目の「無効」と未定義の制御種別は `CPLAT_ERR_INVALID_ARGUMENT` になります。[Q-005](#q-005-サービス登録設定の時間項目の型) の案 A の列挙子 `DISABLED` と整合します。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 1 つの意味を 1 か所で表すこと (同じ状態を 2 つの項目で指定できる矛盾を作らない) を優先し、次に項目の意味の正確さを置きました。  
理由: watchdog は「期限」と「無効」が同じ機能の選択肢であり、統合すると「無効なのに期限を指定」という組み合わせがなくなります。自動再起動は時間幅でない上限回数も切り替えるため、再起動遅延の「無効」に意味を持たせると、遅延という項目名と機能全体の無効が食い違います。案 C は制御種別に「無効」を持たせない分単純ですが、watchdog で同じ状態を 2 か所で指定できる状態が残ります。

**Related**

[Q-005](#q-005-サービス登録設定の時間項目の型)、[Q-007](#q-007-時間幅ゼロの受理)

### Q-007 時間幅ゼロの受理

**Status**

解決済み

**Question**

時間幅として 0 を明示的に指定された場合 (案 A・B では制御種別が「値」で時間幅が 0) に、4 つの時間項目のうちどれを受理しますか。

**Context**

- **現状**: 0 は既定値の選択に使っているため、時間幅 0 そのものは指定できません。
- **OS 側の 0 の意味** (公開文書の記載):
    - systemd の `RestartSec=0` は待機なしで再起動します (既定値は 100ms)。see: https://www.freedesktop.org/software/systemd/man/latest/systemd.service.html
    - systemd の `StartLimitIntervalSec=0` は起動回数の制限そのものを無効にします。see: https://www.freedesktop.org/software/systemd/man/latest/systemd.unit.html
    - systemd の `WatchdogSec=0` は watchdog を無効にします (systemd 側の既定値)。
    - Windows の `SC_ACTION.Delay` と `SERVICE_PRESHUTDOWN_INFO.dwPreshutdownTimeout` に 0 を渡した場合の振る舞いは、今回の調査では確認していません。
- 元案件の最終仕様は「既定値・継承・無効・OS 既定値を、実際の時間幅ゼロと混同しません」と定めています。集計期間や watchdog の 0 を OS へそのまま渡すと、時間幅 0 が「機能の無効」の意味になります。
- 既存の検査 `((burst - 1) * restart_delay) < interval` は、再起動遅延 0 でも集計期間が正なら成り立ちます。

```c
/* 案 A (推奨) の場合の受理・拒否 */
restart_delay       = 0s  -> 受理 (待機なしで再起動。Linux は RestartSec=0、Windows は Delay=0)
start_limit_interval = 0s -> CPLAT_ERR_INVALID_ARGUMENT
watchdog_timeout    = 0s  -> CPLAT_ERR_INVALID_ARGUMENT (無効化は Q-006 の方式で指定)
preshutdown_timeout = 0s  -> CPLAT_ERR_INVALID_ARGUMENT
```

```c
/* 案 B: すべて拒否 */
restart_delay = 0s -> CPLAT_ERR_INVALID_ARGUMENT (即時再起動は指定できない)
```

```c
/* 案 C: すべて OS へそのまま渡す */
watchdog_timeout = 0s -> WatchdogSec=0 (結果として watchdog は無効)
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 再起動遅延だけ 0 を受理し、集計期間、watchdog の期限、PRESHUTDOWN 猶予の 0 は拒否する
- [ ] B: 4 項目すべてで 0 を拒否する
- [ ] C: 4 項目すべてで 0 を OS へそのまま渡す
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (再起動遅延だけ 0 を受理し、集計期間、watchdog の期限、PRESHUTDOWN 猶予の 0 は拒否) の選択を確認しました。Recommendation に記した確認として、Microsoft の文書を参照しました。`SC_ACTION.Delay` の説明は「The time to wait before performing the specified action, in milliseconds.」で、0 に特別な意味や下限の記載はありません (see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-sc_action)。`SERVICE_PRESHUTDOWN_INFO.dwPreshutdownTimeout` の説明も「The time-out value, in milliseconds.」だけで、0 の扱いの記載はありません (see: https://learn.microsoft.com/en-us/windows/win32/api/winsvc/ns-winsvc-service_preshutdown_info)。再起動遅延 0 を「待機 0 ミリ秒」として渡すことは文書の記載と矛盾しませんが、実機での振る舞いは確認していません (単体テストは Win32 API を mock します)。案 A の例示は拒否に OS の条件を付けていないため、3 項目の 0 の拒否は、その項目を OS へ反映しない側の OS でも同じ結果にします。[Q-006](#q-006-無効化フラグと制御種別の関係) の案 A (watchdog の無効化は制御種別で指定) と整合します。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 無効と時間幅ゼロを混同しないこと (元案件の最終仕様) を優先し、次に、時間幅として意味の通る値は受理することを置きました。  
理由: 再起動遅延の 0 は「待たずに再起動する」という時間幅として意味が通り、Linux では公開文書で振る舞いが定まっています。集計期間と watchdog の 0 は OS 側で「無効」の意味になるため、時間幅として受理すると混同が生じます。PRESHUTDOWN 猶予の 0 は振る舞いが未確認のため、受理しない側を推奨します。Windows の再起動遅延 0 の振る舞いは未確認であり、案 A を採る場合は最終仕様の作成前に Microsoft の文書で確かめます。

**Related**

[Q-005](#q-005-サービス登録設定の時間項目の型)、[Q-006](#q-006-無効化フラグと制御種別の関係)、[Q-008](#q-008-os-の単位への変換規則)

### Q-008 OS の単位への変換規則

**Status**

解決済み

**Question**

時間項目を OS の設定へ反映するとき、OS が表せない端数をどう扱いますか。

**Context**

- **現状**: Linux はユニット ファイルへ `RestartSec=%u` のように秒の整数を書きます。Windows は `restart_delay_sec * 1000U` をミリ秒の `DWORD` にし、`UINT32_MAX / 1000U` を超えると `CPLAT_ERR_INVALID_ARGUMENT` を返します。`preshutdown_timeout_ms` はそのまま `DWORD` にします。
- **OS の分解能**: systemd の時間指定は `500ms` や `1min 30s` のように単位付きで書け、内部はマイクロ秒です。Windows の 2 項目はミリ秒の `DWORD` です。`cplat_timespan` はナノ秒まで表せるため、どちらの OS でも端数が生じえます。
- **元案件の規則**: 整数単位への変換は 0 方向へ切り捨て、待機の単位変換は正の端数を切り上げます。表現範囲を超えた場合は飽和させずエラーにします。
- どの案でも、負の時間幅と無期限は拒否し、表現範囲の超過は `CPLAT_ERR_INVALID_ARGUMENT` にする前提です (この前提と異なる場合は「その他」へ記入してください)。
- 起動回数の制限の検査 `((burst - 1) * restart_delay) < interval` は、どの案でも OS 単位への変換前の時間幅で計算します。

```text
案 A (推奨): 正の端数を切り上げる (待機の単位変換と同じ)
  restart_delay = 1.5s       -> Linux: RestartSec=1500ms   Windows: Delay=1500
  restart_delay = 1.0000005s -> Linux: RestartSec=1000001us Windows: Delay=1001
```

```text
案 B: OS が表せない端数を持つ値を拒否する
  restart_delay = 1.0000005s -> CPLAT_ERR_INVALID_ARGUMENT (両 OS)
  restart_delay = 1.0005s    -> Linux: 受理 / Windows: CPLAT_ERR_INVALID_ARGUMENT
```

```text
案 C: 0 方向へ切り捨てる (整数単位への変換と同じ)
  restart_delay = 1.0000005s -> Linux: RestartSec=1000000us Windows: Delay=1000
  restart_delay = 0.0005s    -> Windows: Delay=0 (Q-007 で拒否したはずの 0 になる)
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 正の端数を OS の単位へ切り上げる
- [ ] B: OS が表せない端数を持つ値を `CPLAT_ERR_INVALID_ARGUMENT` で拒否する
- [ ] C: 0 方向へ切り捨てる
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (正の端数を OS の単位へ切り上げる) の選択を確認しました。補足がないため、Context に示した前提 (負の時間幅と無期限は拒否、表現範囲の超過は `CPLAT_ERR_INVALID_ARGUMENT`) も合意済みとして扱います。この結果コードは、現在の `service_windows.c` (258 行目から 261 行目) と `cplat_service_install()` の Doxygen の戻り値の記載に一致します。元案件の最終仕様の表 (範囲超過は `CPLAT_ERR_OUT_OF_RANGE`) は時刻の構築・演算・変換の API を対象にした対応で、登録設定の検査とは対象が異なります。systemd の時間指定は `us`、`ms`、`s` の単位付きで空白なしに書け、内部の分解能はマイクロ秒です (see: https://www.freedesktop.org/software/systemd/man/latest/systemd.time.html)。Linux はマイクロ秒へ、Windows はミリ秒へ切り上げます。[Q-007](#q-007-時間幅ゼロの受理) の判断 (0 でない値が 0 にならない) と整合します。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 指定した時間幅を下回らないこと (期限や猶予が短くならない) を優先し、次に両 OS で同じ入力を受理すること、元案件の待機の規則との統一の順に置きました。  
理由: 4 項目はいずれも「少なくともこの時間待つ・猶予する」という意味であり、切り上げなら指定より短くなりません。案 B は OS で受理範囲が変わり、Linux で通る値が Windows で拒否されます。案 C は 0 でない値が 0 になり、[Q-007](#q-007-時間幅ゼロの受理) の判断と食い違う場合があります。

**Related**

[Q-005](#q-005-サービス登録設定の時間項目の型)、[Q-007](#q-007-時間幅ゼロの受理)

### Q-009 サービス登録設定の時間項目の名前

**Status**

解決済み

**Question**

単位の接尾辞を除いた後の watchdog の項目名をどうしますか。

**Context**

- 時間幅の型へ移すと `_sec` と `_ms` の接尾辞は不要になります。元案件では porter の設定キーから `_ms` を除いています。
- 再起動遅延 (`restart_delay`)、集計期間 (`start_limit_interval`)、PRESHUTDOWN 猶予 (`preshutdown_timeout`) は、接尾辞を除いても時間であることが名前から分かります。
- `watchdog_sec` は接尾辞を除くと `watchdog` になり、時間幅の項目であることが名前から分かりません。systemd の `WatchdogSec=` は、サービスが生存通知を送るまでの期限であり、その期限を過ぎるとサービスを異常とみなします。
- この Q は [Q-005](#q-005-サービス登録設定の時間項目の型) で案 A、B、C のいずれかを選んだ場合に意味を持ちます。

```c
/* 案 A (推奨) */
cplat_timespan_setting watchdog_timeout;

/* 案 B */
cplat_timespan_setting watchdog;

/* 案 C */
cplat_timespan_setting watchdog_interval;
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) `watchdog_timeout` (生存通知の期限)
- [ ] B: `watchdog` (接尾辞を除くだけ)
- [ ] C: `watchdog_interval`
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (`watchdog_timeout`) の選択を確認しました。ほかの 3 項目は、Recommendation に示した `restart_delay`、`start_limit_interval`、`preshutdown_timeout` とし、[Q-005](#q-005-サービス登録設定の時間項目の型) の案 A の例示と一致します。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 識別子が値の意味を正確に表すこと (略語や曖昧な名前を避けるリポジトリの方針) を優先しました。  
理由: systemd の `WatchdogSec=` は通知を送る周期ではなく、通知が途絶えたと判断するまでの期限です。`watchdog_interval` は cplat が内部で使う確認周期 (期限の 1/4) と混同しやすく、`watchdog` は時間幅であることが分かりません。ほかの 3 項目は接尾辞を除いた名前 (`restart_delay`、`start_limit_interval`、`preshutdown_timeout`) を想定しています。異なる名前を望む場合は「その他」へ記入してください。

**Related**

[Q-005](#q-005-サービス登録設定の時間項目の型)

### Q-010 porter の未設定状態の表し方

**Status**

解決済み

**Question**

porter の内部状態で、単調時刻のゼロ値が表している「未設定」「要求なし」「未受信」などの状態を、どう表しますか。

**Context**

- **現状**: porter の内部ヘッダーには、単調時刻の項目に「ゼロ値は未受信」「ゼロ値は要求なし」などと書いた注記が 22 か所あります ([potr_context.h](../../../../porter/prod/include_internal/porter/potr_context.h) の 202、253、255、264、266、269、273、275、307、444、455、461、567、569、573、611、614 行目、[receiver_report.h](../../../../porter/prod/include_internal/porter/protocol/receiver_report.h) の 27、34 行目、`potr_flow_control.h` の 3 か所)。
- **判定箇所**: 秒とナノ秒の両方が 0 かを調べる式が `potr_flow_control.c` (18 行) など 7 ファイルに 27 行あります。このうち 2 行は判定用の静的関数 (`receiver_report.c` の `monotonic_is_zero()`、`thread_recv_health.c` の `monotonic_time_unset()`) の本体で、その呼び出しが 13 行あります。そのほか、`potr_context.h` の inline 関数内に 5 行あります。関数内の局所変数 (`idle_since`、`full_at`、`since` など) でも同じ判定をしています。
- **元案件の規則**: 「未使用・未受信・期限なしの状態を、単調時刻の数値 0 だけで表しません」。
- **調査の範囲**: 同じ検索式 (`.tv_sec == 0 &&` などの形) では、porter 以外の app の製品コードに、単調時刻のゼロ値を未設定に使う箇所は見つかりませんでした (cplat の該当は時間幅の判定)。
- 実際の単調時計が 0 を返すことは、通常の運用ではありません。不一致の実害は、意味が値に隠れることと、模擬時計で 0 を使うテストで誤判定することです。

```c
/* 現状 (potr_context.h) */
cplat_monotonic_time last_recv_at; /**< 最終受信時刻。ゼロ値は未受信。 */

/* 現状 (potr_flow_control.c) */
if ((peer->flow_limit_stalled_at.tv_sec != 0 || peer->flow_limit_stalled_at.tv_nsec != 0) || ...)
```

```c
/* 案 A (推奨): porter 内部に有効状態付きの単調時刻を 1 つ設け、補助関数で扱う */
typedef struct potr_internal_optional_monotonic_time
{
    cplat_monotonic_time value; /* is_set が true の場合だけ参照 */
    bool is_set;
} potr_internal_optional_monotonic_time;

potr_internal_optional_monotonic_time last_recv_at; /**< 最終受信時刻。未受信は is_set が false。 */
if (potr_internal_optional_monotonic_time_is_set(&peer->flow_limit_stalled_at)) { ... }
```

```c
/* 案 B: 同じ型を cplat の公開 API (clock/monotonic_time.h) に追加する */
typedef struct cplat_optional_monotonic_time
{
    cplat_monotonic_time value;
    bool is_set;
} cplat_optional_monotonic_time;
```

```c
/* 案 C: 項目ごとに意味のある状態の項目を別に持つ */
cplat_monotonic_time last_recv_at;
bool has_received;
cplat_monotonic_time flow_request_expire_at;
bool flow_request_active;
```

```c
/* 案 D: 現状を容認し、正本に「porter の内部状態は単調時刻のゼロ値を未設定に使う」と例外を明記する */
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) porter 内部に有効状態付きの単調時刻の型を 1 つ設け、補助関数で設定・解除・判定する
- [ ] B: 同じ型を cplat の公開 API に追加し、porter はそれを使う
- [ ] C: 項目ごとに意味のある状態の項目 (フラグや列挙) を別に追加する
- [ ] D: 現状を容認し、正本に例外として明記する
- [ ] E: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (porter 内部に有効状態付きの単調時刻の型を 1 つ設け、補助関数で設定・解除・判定する) の選択を確認しました。型は案 A の例示 (`potr_internal_optional_monotonic_time` の `value` と `is_set`) を使います。porter の内部の構造体は明示パディングで境界をそろえているため (`potr_context.h` の各 `_pad` メンバー)、新しい型にも明示パディングが要ります。[Q-005](#q-005-サービス登録設定の時間項目の型) の案 A (cplat の公開の型) は設定の制御種別を表す型で、内部状態の有効・無効を表すこの型とは役割が異なり、食い違いはありません。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 元案件の最終仕様との整合を最優先し、次に、状態の判定を 1 つの型と補助関数に集めること (判定の書き方の統一)、必要とする利用者の範囲に合わせた公開範囲の順に置きました。  
理由: 案 A は 22 項目と約 40 行の判定を同じ書き方に揃えられ、状態と値の不整合 (状態は未設定なのに値を読む) を補助関数で防げます。調査では porter 以外に同じ使い方が見つからなかったため、cplat の公開 API を増やす案 B は利用者がいないまま公開の型を追加することになります。ほかの app で必要になった場合は、その時点で cplat へ移せます。案 C は意味の名前が付く利点がありますが、項目ごとに状態の名前と更新の規則が分かれ、22 項目で書き方が揃いません。

**Related**

[Q-011](#q-011-seqlock-で保持する時刻の有効状態)、[Q-012](#q-012-porter-の移行範囲)

### Q-011 seqlock で保持する時刻の有効状態

**Status**

解決済み

**Question**

ロックを取らずに読み書きする単調時刻 (seqlock の `potr_internal_atomic_monotonic_time`) で、有効状態をどこに持たせますか。

**Context**

- **現状**: 双方向 UDP (1:1) と TCP の送信側の `flow_request_expire_at` (抑制の要求の期限。ゼロ値は要求なし) は、[potr_context.h](../../../../porter/prod/include_internal/porter/potr_context.h) の 324 行目からの seqlock 構造体 (`sequence`、`seconds`、`nanoseconds` の 3 つの原子変数) で保持します。送信スレッドは `potr_internal_monotonic_atomic_time_load()` で期限を読み、ゼロ値なら要求なしと判断します (`potr_send_thread.c` の 1430 行目から 1432 行目)。
- 期限と有効状態は、読み手から常に一体で見える必要があります。別々に読むと「有効になったが期限は古い値」などの組み合わせを読むおそれがあります。
- この Q は [Q-010](#q-010-porter-の未設定状態の表し方) で案 A、B、C のいずれかを選んだ場合に意味を持ちます。

```c
/* 案 A (推奨): 同じ seqlock の世代の中に有効状態を加える */
typedef struct potr_internal_atomic_optional_monotonic_time
{
    cplat_atomic_u64 sequence;
    cplat_atomic_u64 seconds;
    cplat_atomic_u64 nanoseconds;
    cplat_atomic_u64 is_set;      /* 同じ sequence の偶数世代で value と一緒に検証する */
} potr_internal_atomic_optional_monotonic_time;
```

```c
/* 案 B: seqlock の外に有効状態の原子変数を別に置く */
potr_internal_atomic_monotonic_time flow_request_expire_at;
cplat_atomic_i32 flow_request_active; /* 期限の書込みの後に release で 1 を書く */
```

```c
/* 案 C: 有効状態は flow_limit_mutex の下だけで読み書きし、ロックなしの読み取りをやめる */
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 同じ seqlock の世代の中に有効状態を加え、値と一体で読み書きする
- [ ] B: seqlock の外に有効状態の原子変数を別に置き、書込みの順序で整合を取る
- [ ] C: 有効状態の読み書きをロックの下に限る
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (同じ seqlock の世代の中に有効状態を加え、値と一体で読み書きする) の選択を確認しました。現在の seqlock (`potr_context.h` の 324 行目から 392 行目) を使う項目は `flow_request_expire_at`、`flow_first_limit_at`、`flow_limit_received_at`、`flow_last_packet_at` の 4 つです。ゼロ値を書き込んで状態を表しているのは `flow_request_expire_at` と `flow_first_limit_at` (`potr_connect_thread.c` の 356、357、420、421 行目、`thread_recv_session.c` の 384、385 行目、`potr_flow_control.c` の 1678 行目) です。[Q-010](#q-010-porter-の未設定状態の表し方) の案 A と整合します。この変更は BL-104 の測定の対象の形を変えるため、測定する版を [Q-015](#q-015-性能測定の対象の版) で確認します。この Q の判断自体に未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 読み手が値と状態を常に一体で見られること (正しさ) を優先し、次に送信経路の既存の並行設計 (ロックなしの読み取り) を変えないことを置きました。  
理由: seqlock は複数の原子変数を同じ世代で検証する仕組みであり、有効状態を同じ世代に入れれば、値と状態の組の一貫性を既存の検証でそのまま保証できます。案 B は書込み順序と読取り順序の両方を正しく組む必要があり、解除と再設定が重なる場合の検証が増えます。案 C は送信スレッドがロックを取るようになり、元案件で計測を計画した高速経路の性質が変わります。

**Related**

[Q-010](#q-010-porter-の未設定状態の表し方)、[Q-015](#q-015-性能測定の対象の版)

### Q-012 porter の移行範囲

**Status**

解決済み

**Question**

BL-102 の対策で、porter のどの範囲を有効状態付きの表し方へ移しますか。

**Context**

- 対策元 backlog の BL-102 は、`flow_request_expire_at`、`last_recv_at`、`next_report_at`、`flow_limit_stalled_at`、`flow_last_data_send_at`、`flow_monitor_next_at` などを例に挙げ、「約 30 か所」としています。
- 2026-12-01 の調査では、内部ヘッダーの注記が 22 か所、判定の式と補助関数の呼び出しが約 40 行あり、構造体のメンバーのほか、関数内の局所変数 (`potr_flow_control.c` の `idle_since`、`full_at`、`since` など) も同じ判定を使っています。`thread_recv_window.c` の `processed_at` (ゼロ値は未使用スロット) のように、時刻の有無でスロットの使用状態を表す項目もあります。
- この Q は [Q-010](#q-010-porter-の未設定状態の表し方) で案 A、B、C のいずれかを選んだ場合に意味を持ちます。

**Answer**

選択方式: 単一選択

- [x] A: (推奨) ゼロ値を状態に使うすべての項目 (内部ヘッダーの 22 か所の項目、関数内の局所変数、スロットの使用状態を含む) を移し、判定用の静的関数 2 つを廃止する
- [ ] B: 構造体のメンバーだけを移し、関数内の局所変数はゼロ値の判定のまま残す
- [ ] C: BL-102 に例として挙げた期限・予定・受信の項目だけを移す
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (ゼロ値を状態に使うすべての項目を移し、判定用の静的関数 2 つを廃止する) の選択を確認しました。現在のソースを再調査した結果、内部ヘッダーの注記のない項目にも、同じ使い方があります。例は、`potr_context.h` の `next_report_at` と `flow_slow_next_check_at`、`potr_flow_control.c` の内部の構造体の 3 項目 (66 行目から 68 行目)、関数の引数と戻り値 (`thread_recv_health_check_slow_peers()` の戻り値、`potr_internal_flow_control_note_queue_full()` の `now`、`potr_internal_flow_control_collect_slow_peers_locked()` の `next_check`、`flow_send_limit_judge()` の `stalled_at`)、時刻の取得に失敗したときにゼロ値を代わりに使う箇所 (`potr_flow_control.c` の 3 か所)、送出可能キャッシュへゼロ値の期限を格納して「記録なし」を表す箇所 (`potr_context.h` の 902 行目と 929 行目) です。いずれも「ゼロ値を状態に使うすべての項目」に含まれるため、最終仕様で一覧にして移します。すでに有効状態の項目を別に持つもの (`has_last_ping_send`、`flow_judge_has_last`、`tcp_close_deadline_active` など) は、ゼロ値を状態に使っていないため対象にしません。porter の単体テストと mock (`mock_porter` の 4 関数) も同じ変更で同期します。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 移行を先送りせず、元案件の規則の例外を残さないこと (リポジトリの方針) を優先しました。  
理由: 一部だけ移すと、同じファイル内でゼロ値の判定と有効状態の判定が混在し、どちらの規則で読むべきかが項目ごとに変わります。局所変数も同じ意味の判定であり、残すと規則の例外になります。変更は porter の 7 ファイル前後と内部ヘッダーに限られ、公開 ABI には影響しません。

**Related**

[Q-010](#q-010-porter-の未設定状態の表し方)

### Q-013 porter の既定値定数の扱い

**Status**

解決済み

**Question**

BL-106 を対策する場合、porter の公開ヘッダーの時間の既定値定数 (`POTR_DEFAULT_*_MS`) を、説明の修正だけにしますか、それとも定数の形も変えますか。

**Context**

- **現状**: `porter_const.h` の 123 行目から 137 行目の時間の既定値は、ミリ秒の整数の定数です (例: `POTR_DEFAULT_CONNECT_TIMEOUT_MS 10000U`)。説明には「0 = OS デフォルト」「0 = 無効」「0 = 待機なし」と、整数ミリ秒の設定だった時の意味が残っています。porter の製品コードの `.c` で 23 か所が参照しています。
- 現在の設定では、無効・OS 既定値・継承は `potr_time_control` で指定し、時間幅の 0 とは区別します。
- 定数名の `_MS` は、整数のリテラルの単位を示しており、BL-103 の内部列挙子 (設定キーから `_ms` を除いた後も旧名のまま) とは事情が異なります。
- この Q は [Q-002](#q-002-作業中摘出の小修正の範囲) で BL-106 を範囲に含めた場合に意味を持ちます。含めない場合は回答不要です。

```c
/* 案 A (推奨): 説明だけを直す */
#define POTR_DEFAULT_CONNECT_TIMEOUT_MS \
    10000U /**< SENDER TCP 接続タイムアウトの既定値 [ms]。OS 既定値の選択は POTR_TIME_CONTROL_OS_DEFAULT で指定します。 */
```

```c
/* 案 B: 既定値を時間幅で返す関数に置き換え、整数の定数を削除する */
POTR_EXPORT cplat_timespan POTR_API potr_default_connect_timeout(void);
```

```c
/* 案 C: 整数の定数を内部ヘッダーへ移し、公開しない */
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 説明だけを制御種別と時間幅の意味に合わせて直し、整数ミリ秒の定数は残す
- [ ] B: 既定値を時間幅で返す公開関数に置き換え、整数の定数を削除する
- [ ] C: 整数の定数を内部ヘッダーへ移し、公開をやめる
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:19:42 JST

**Assessment**

案 A (説明だけを制御種別と時間幅の意味に合わせて直し、整数ミリ秒の定数は残す) の選択を確認しました。[Q-002](#q-002-作業中摘出の小修正の範囲) の案 B (BL-106 を対策) と整合します。定数の名前と値は変えないため、参照している製品コード、`docs/protocol.md`、テストは変更不要です。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 名前と説明が値の意味を正しく表すことを優先し、公開 API の変更は意味の誤りを正すのに必要な範囲に限ることを次に置きました。互換性の維持は判断材料にしていません。  
理由: 誤っているのは「0 = 無効」などの説明であり、`_MS` 付きの整数の定数そのものは単位を正しく示しています。案 B は時間幅で受け取れる利点がありますが、公開関数とモック・エクスポート確認の追加が要り、BL-106 の問題 (説明の誤り) を超える変更になります。案 C は利用側が既定値を参照できなくなるため、公開している理由 (設定の既定値の提示) を確かめる必要があります。

**Related**

[Q-002](#q-002-作業中摘出の小修正の範囲)

### Q-014 IPC の作業と並行案件の実施順

**Status**

解決済み

**Question**

この継続案件の IPC サーバー設定の作業 ([Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い) で範囲に含めた `idle_timeout` と `io_timeout` の移行) を、並行案件 `261130-process-orchestration-sample-remaining-backlog` の作業の前と後のどちらで行いますか。

**Context**

- **経緯と背景**: [Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い) の回答の検証で、同じ 3 つのファイルを 2 つの案件が変更する予定であることを確認しました。どちらを先に行うかを示した指示と記録はありません。
- **並行案件の状態** (2026-12-01 時点): 最終仕様の承認待ち (第 2 ゲート) です。最終仕様の行番号は、ルート `d9201f97` のソースを基準にしています。「実装の時点で行がずれている場合は、関数名で位置を特定してください」と記載しています。

Table: 2 つの案件が変更する箇所

| ファイル | この継続案件の変更 | 並行案件の変更 (最終仕様の作業の単位) |
| --- | --- | --- |
| `prod/include/process_orchestration/ipc.h` | `pos_ipc_server_options` の説明と 2 項目の型 (159 行目から 176 行目) | `POS_IPC_BACKEND_DEFAULT` の説明 (89 行目。U10)、`pos_ipc_server_stop` の説明 (314 行目から 335 行目。U3a) |
| `prod/libsrc/process_orchestration/ipc/ipc_server.c` | `pos_ipc_server_create` の既定値の解決と検査 (306 行目から 334 行目) | 空行の挿入 3 か所 (913、1108、1185 行目。U0)、サーバーの停止の手順 (U3a)、確保の失敗のテストが参照する 7 か所 (277 行目から 882 行目。U5) |
| `test/src/libprocess_orchestrationTest/ipcUnitTest/ipcUnitTest.cc` | 2 項目を設定している 7 行 (292、336、496、500、501、505、639 行目) | 説明コメントの整理 7 か所 (U11)、既定のトランスポートのテストの追加 (U10) |

- 変更する箇所は重なりませんが、同じファイルです。この継続案件の変更は `ipc_server.c` の 306 行目以降の行数を変えるため、先に行うと、並行案件の最終仕様の `ipc_server.c` の行番号 (351 行目以降) がずれます。
- 並行案件の U0 は、受入条件に `git diff --numstat` の結果 (`ipc_server.c` は挿入 3 行) を使います。2 つの案件の未コミットの変更が同じ作業ツリーに混ざると、この確認ができません。
- この継続案件の IPC の作業は、cplat の公開ヘッダーへの型の追加 (BL-101 の最初の作業) に依存します。並行案件は、この継続案件に依存しません。
- 並行案件は Windows の実機での作業 (U3b、U4、U6 から U10) を含みます。`ipc.h` と `ipcUnitTest.cc` を変更する U10 は、Windows の計測 (U9) の後です。
- どの案でも、2 つの案件が同じファイルを同時に編集しないこと、同時に実行する `make` を 1 本にすることは前提です (この前提と異なる場合は「その他」へ記入してください)。

```text
案 A (推奨): 並行案件の後
  並行案件の U0、U3a、U5、U10、U11 の完了とコミットの後に、この継続案件の IPC の作業を行う。
  この継続案件のほかの作業 (cplat、porter) は、並行案件を待たずに進める。
  この継続案件の第 3 ゲートは、並行案件の U10 (Windows の計測の後) を待つ。
```

```text
案 B: 並行案件の前
  並行案件が U0 に着手する前に、この継続案件の型の追加と IPC の作業を行い、コミットする。
  並行案件は、行番号のずれを関数名で読み替えて進める。
  並行案件の着手は、この継続案件の第 2 ゲートと 2 つの作業の完了を待つ。
```

```text
案 C: この継続案件から IPC の作業を外す
  IPC の作業を並行案件の完了後の別の案件として扱い、この継続案件の残課題一覧へ記録する。
  Q-004 の回答 (この継続案件の範囲に含める) を改めることになる。
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 並行案件の該当する作業 (U0、U3a、U5、U10、U11) の完了の後に、この継続案件の IPC の作業を行う
- [ ] B: 並行案件が着手する前に、この継続案件の型の追加と IPC の作業を行う
- [ ] C: IPC の作業をこの継続案件から外し、この継続案件の残課題一覧へ記録する
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:37:48 JST

**Assessment**

案 A (並行案件の U0、U3a、U5、U10、U11 の完了の後に、この継続案件の IPC の作業を行う) の選択を確認しました。補足がないため、Context の前提 (同じファイルを同時に編集しない、同時に実行する `make` は 1 本) も合意済みとして扱います。この継続案件の cplat と porter の作業は並行案件を待たずに進め、IPC の作業だけを最後に置きます。第 3 ゲートは並行案件の U10 の完了を待ちます。[Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い) の案 A (この継続案件の範囲に含める) と整合します。cplat の案件 `261130-cplat-account-session` (最終仕様を作成中) とは `service.h` などのファイルが重なりますが、変更箇所は別で、どちらの案件も相手の変更に依存しません。最終仕様では、識別子で位置を特定し、一方の案件の該当する作業が検証とコミットまで終わってから他方が着手する、という排他の規則を定めます。どちらを先にしても成果物は変わらないため、順序の判断は求めません。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 承認待ちの最終仕様の行番号と受入条件を変えないことを優先し、次に、後から加わる小さい変更の側が合わせることを置きました。この継続案件の完了の早さは、その後に置きました。  
理由: 並行案件は最終仕様まで進んでおり、行番号と `git diff --numstat` による確認を含みます。この継続案件の IPC の変更は 3 ファイルの小さな変更で、関数名と項目名で位置を特定できます。案 A では、この継続案件の第 3 ゲートが並行案件の Windows の作業を待ちます。案 B は並行案件の着手を遅らせ、最終仕様の行番号の読み替えが要ります。案 C は [Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い) で選んだ「同じ判断でそろえる」ことを先へ送ります。

**Related**

[Q-004](#q-004-ipc-サーバー設定のゼロ既定値の扱い)、`../../../../process-orchestration-sample/docs/prompts/current/261130-process-orchestration-sample-remaining-backlog-design.md` の「作業の単位」

### Q-015 性能測定の対象の版

**Status**

解決済み

**Question**

BL-104 の性能測定で、旧版と比べる「新版」を、BL-102 の移行の前と後のどの版にしますか。

**Context**

- **経緯と背景**: [Q-003](#q-003-検証の残りの範囲) で BL-104 の実施が決まりました。測定の対象は、porter の N:1 の送出可能キャッシュ (1024 slot の `flow_peer_ready`) と、seqlock で保持する単調時刻です。[Q-011](#q-011-seqlock-で保持する時刻の有効状態) と [Q-012](#q-012-porter-の移行範囲) の回答により、BL-102 がこの 2 つの形を変えます。BL-104 は元案件の成果物 (移行の前の現在の版) の受入記録として計画したものですが、この継続案件では、同じ対象を BL-102 で変更します。
- **版の違い**:

Table: 測定の対象の 3 つの版

| 版 | 送出可能キャッシュ | seqlock の単調時刻 |
| --- | --- | --- |
| 旧版 (porter `cd5a172` の親。時刻型の移行の前) | 64 ビットの原子変数 1 個 (ピア ID と期限 [ms])。0 は未記録 | なし (ミリ秒の整数の原子変数) |
| 現在の版 (porter `672da04`。元案件の成果物) | 原子変数 3 個の seqlock (`potr_context.h` の 311 行目から 316 行目)。記録なしはゼロ値の期限を格納 | 原子変数 3 個 (324 行目から 329 行目)。ゼロ値は要求なし |
| BL-102 の移行の後 | 記録なしを、ゼロ値の期限ではなく無効の印で格納 | 有効状態の原子変数を同じ世代に追加 (4 個) |

- 元案件の記録にある測定の条件は「1024 slot、実 helper の直接呼び出し、writer 競合と fallback を含む条件」の 1 文だけで、手順と評価項目は用意されていません。最終仕様で、測定プログラム、実行回数、上限時間を定めます。
- どの案でも、次を前提にします (異なる場合は「その他」へ記入してください)。
    - 測定プログラムはセッションの一時ディレクトリに置き、リポジトリには加えません。旧版は `git archive` で一時ディレクトリへ取り出し、作業ツリーは切り替えません。
    - 合否のしきい値は設けず、測定結果と測定環境を記録します。旧版より明らかに遅い結果が出た場合は、この案件の残課題一覧に記録して報告します。
    - 結果は、この継続案件の全体管理文書の「反映と検証の記録」と、対策元の BL-104 の経緯に記録します。

```text
案 A (推奨): 3 つの版を同じ測定プログラムで測る
  旧版と現在の版の比較 (元案件の受入記録) と、BL-102 の移行の後の版の測定 (この継続案件の変更の影響の確認) を行う。
  実施の時期: 旧版と現在の版は BL-102 の実装の前、移行の後の版は BL-102 の検証の後。
```

```text
案 B: 旧版と、BL-102 の移行の後の版だけを測る
  最終形だけを受入記録にする。現在の版 (元案件の成果物そのもの) の記録は残らない。
  実施の時期: BL-102 の検証の後。
```

```text
案 C: 旧版と現在の版だけを測る
  元案件の受入記録だけを残す。BL-102 の移行の後の版は測らない。
  実施の時期: BL-102 の実装の前。
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 旧版、現在の版、BL-102 の移行の後の版の 3 つを測る
- [ ] B: 旧版と、BL-102 の移行の後の版の 2 つを測る
- [ ] C: 旧版と、現在の版の 2 つを測る
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足:

回答者: Tetsuo Honda  
回答日時: 2026-12-01 19:37:48 JST

**Assessment**

案 A (旧版、現在の版、BL-102 の移行の後の版の 3 つを測る) の選択を確認しました。補足がないため、Context の前提 (測定プログラムは一時ディレクトリに置く、合否のしきい値は設けず記録する、結果はこの継続案件の全体管理文書と対策元の BL-104 の経緯に記録する) も合意済みとして扱います。旧版と現在の版は BL-102 の実装の前に、移行の後の版は BL-102 の検証の後に測ります。[Q-003](#q-003-検証の残りの範囲) の案 A、[Q-011](#q-011-seqlock-で保持する時刻の有効状態) の案 A と整合します。未解決事項はありません。

**Recommendation**

推奨: A  
優先した基準: 性能の受入記録が、どの版の結果かを取り違えないことを優先し、次に、この継続案件が高速経路へ加える変更の影響を確認できることを置きました。測定の手間は、その後に置きました。  
理由: BL-104 は元案件の成果物の受入記録であり、現在の版を測らないと、その記録が残りません。一方、BL-102 は seqlock へ原子変数を 1 個加えるため、送信経路の読み取りが 1 回増えます。同じ測定プログラムを移行の後にもう 1 回実行すれば、その影響を同じ条件で比べられます。案 B は最終形だけが残り、案 C は BL-102 の影響を確認できません。

**Related**

[Q-003](#q-003-検証の残りの範囲)、[Q-011](#q-011-seqlock-で保持する時刻の有効状態)、[Q-012](#q-012-porter-の移行範囲)

### Q-016 Windows の時間項目の切り上げの確かめ方

**Status**

解決済み (2026-12-02 12:11、回答 B)

**Question**

最終仕様の U2 の `serviceWindowsTest` の追加テスト `install_rounds_up_time_settings_to_milliseconds` は、`ChangeServiceConfig2W` へ渡した `Delay` と `dwPreshutdownTimeout` を確かめると定めています。`ChangeServiceConfig2W` を差し替える手段がないため、どの方法で確かめますか。

**Context**

- **事実**: `service_windows.c` は `SERVICE_CONFIG_PRESHUTDOWN_INFO` と `SERVICE_CONFIG_FAILURE_ACTIONS` を Win32 の `ChangeServiceConfig2W` で直接設定します。`mock_cplat` が差し替えられるのは `ChangeServiceConfig2U` (説明の設定だけに対応) で、testfw の `mock_windows.h` にも `ChangeServiceConfig2W` はありません (2026-12-02 の作業ツリー)。既存のテスト `install_continues_when_description_setting_fails` は、実在するサービスを照会の権限だけで開いたハンドルを使い、`ChangeServiceConfig2W` を失敗させています。渡した値は観察できません。
- **影響**: testfw へ mock を加えると、並行している testfw の再発防止の案件と同じ領域を変更します。
- 実装は案 A で進めています。`serviceWindowsTest` の注入用ファイル (`service_windows.inject.c`) から、ファイル内の変換関数 `timespan_to_dword_milliseconds` を呼び、1.0005 秒が 1001、2.0000001 秒が 2001、`UINT32_MAX` ミリ秒がそのまま、それを超える値が拒否されることを確かめます。テスト名は `timespan_to_dword_milliseconds_rounds_up` です。

```text
案 A (推奨): 変換関数を注入用ファイル経由で直接確かめる
  OS の構造体への代入 (1 行ずつ) はコードの確認で担保する。testfw は変更しない。
```

```text
案 B: testfw の mock_windows に ChangeServiceConfig2W を加え、渡した値を確かめる
  testfw の再発防止の案件の完了後に、この案件で追加する。最終仕様のとおりの確認になるが、framework の変更が増える。
```

```text
案 C: 案 A で進め、案 B は残課題一覧へ送る
```

**Answer**

選択方式: 単一選択

- [ ] A: (推奨) 変換関数を注入用ファイル経由で直接確かめる
- [x] B: testfw に ChangeServiceConfig2W の mock を加えて確かめる
- [ ] C: A で進め、B は残課題一覧へ送る
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 「B であるべき。外部関数のモックは、testfw で用意したいので」(対話での回答。統括の主セッション経由で受領)

回答者: Tetsuo Honda  
回答日時: 2026-12-02 12:11 JST

**Assessment**

回答は案 B です。外部関数 (OS の API) の mock は testfw で用意するという方針で、推奨案 A の「testfw の変更が並行案件と重なる」という懸念は、testfw の再発防止の案件が完了しているため当たりません。testfw の `mock_windows` に `ChangeServiceConfig2W` の mock (未注入時と既定は実体への委譲) を加え、`serviceWindowsTest` の `install_rounds_up_time_settings_to_milliseconds` で、渡した `SERVICE_PRESHUTDOWN_INFO` の `dwPreshutdownTimeout` と `SERVICE_FAILURE_ACTIONSW` の `Delay` を確かめます。実装済みの変換関数のテスト (`timespan_to_dword_milliseconds_rounds_up`) は、範囲の境界を確かめるテストとして残します。最終仕様の [テスト](261201-clock-time-types-followup-design.md#テスト) の表と作業対象の表、[LADR-003](261201-clock-time-types-followup-lightadr.md#ladr-003-サービス登録設定の時間項目の表し方) に反映しました。ほかの回答や決定との矛盾はありません。

**Recommendation**

推奨: A  
優先した基準: 最終仕様が確かめたい事実 (ミリ秒への切り上げと範囲の検査) を、ほかの案件の領域を変えずに確かめられることを優先しました。  
理由: 切り上げと範囲の検査はすべて変換関数にあり、OS の構造体へは変換結果をそのまま代入するだけです。案 B は確認の経路が長くなりますが、testfw の変更が並行案件と重なります。

**Related**

[Q-005](#q-005-サービス登録設定の時間項目の型)、[Q-008](#q-008-os-の単位への変換規則)

### Q-017 TCP の PING 最終受信時刻のゼロ値の判定

**Status**

解決済み (2026-12-02 07:43、回答 A)

**Question**

最終仕様の「型を変えない項目」の表は `tcp_last_ping_recv_at` を「ゼロ値の判定がありません」として型を変えない項目にしていますが、`potr_recv_thread.c` (`tcp_last_ping_recv_at` を読む PING タイムアウトの判定) に `(last.tv_sec != 0 || last.tv_nsec != 0)` の判定があります。この箇所をどう扱いますか。

**Context**

- **事実**: `tcp_last_ping_recv_at[path]` は、接続の確立時 (`potr_connect_thread.c` の 2 か所) に接続時刻で初期化し、PING の受信時 (`potr_recv_thread.c`) に更新します。ゼロ値になるのは、構造体をゼロ初期化した後、最初の接続の前だけです。TCP の受信スレッドは接続の後に動くため、ゼロ値の判定は防御的な分岐です。
- **最終仕様との不一致**: 表の前提 (ゼロ値の判定がない) が事実と異なります。受入条件「手順 1 の 1 つ目の一覧に残るのは `packet.c` と `config_check.c` だけ」と、「型を変えない」の表が両立しません。最終仕様は、判定できない箇所は変更を止めて報告すると定めているため、この箇所は変更していません。

```text
案 A (推奨): ほかの項目と同じく potr_internal_optional_monotonic_time へ移す
  接続時に set、ゼロ値の判定は is_set に置き換える。振る舞いは変わらない。最終仕様の表を「型を変える項目」へ移す。
```

```text
案 B: 型を変えず、ゼロ値の判定を削除する
  常に接続時刻で初期化されるため、判定を省いても振る舞いは変わらない見込み。ただし防御的な分岐がなくなる。
```

```text
案 C: 型も判定も変えず、受入条件の例外に加える
```

**Answer**

選択方式: 単一選択

- [x] A: (推奨) 有効状態付きの型へ移す
- [ ] B: 型を変えず、ゼロ値の判定を削除する
- [ ] C: 変えずに受入条件の例外に加える
- [ ] D: その他
- [ ] X: 意図不明 (詳細な質問内容に再生成すること)

その他の回答 / 補足: 「A でよい」(対話での回答。統括の主セッション経由で受領)

回答者: Tetsuo Honda  
回答日時: 2026-12-02 07:43 JST

**Assessment**

回答は推奨案 A の採用です。`tcp_last_ping_recv_at` をほかの項目と同じ `potr_internal_optional_monotonic_time` へ移し、接続の確立時 (`potr_connect_thread.c` の 2 か所) と PING の受信時 (`potr_recv_thread.c`) は `set`、PING タイムアウトの判定のゼロ値の判定は `is_set` に置き換えます。振る舞いは変わりません。最終仕様の「型を変えない項目」の表から `tcp_last_ping_recv_at` を除き、「型を変える項目」の表へ移しました。決定は [LADR-005](261201-clock-time-types-followup-lightadr.md#ladr-005-porter-の未設定状態の表し方) に記録しました。ほかの回答や決定との矛盾はありません。

**Recommendation**

推奨: A  
優先した基準: 受入条件「単調時刻のゼロ値で状態を判定する式が残っていないこと」を満たし、ほかの項目と同じ規則で扱うことを優先しました。  
理由: 案 A はほかの 20 項目と同じ書き換えで済み、防御的な分岐も残せます。案 B は分岐を消すため、将来の初期化順の変更に弱くなります。案 C は受入条件の趣旨に反します。

**Related**

[Q-010](#q-010-porter-の未設定状態の表し方)、[Q-012](#q-012-porter-の移行範囲)
