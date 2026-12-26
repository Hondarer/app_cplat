<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `../../../../../framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-backlog.md` (BL-001)
下流文書: `261220-cplat-timing-test-flakes-discussion.md`、`261220-cplat-timing-test-flakes-lightadr.md`、`261220-cplat-timing-test-flakes-design.md`、`261220-cplat-timing-test-flakes-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat の時間判定テストの安定化 全体管理

## 案件の識別

検討 ID: 261220-cplat-timing-test-flakes

作成日: 2026-12-20

検討用 Markdown の版: 2

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査
    - ✅ 1.2. 課題・論点の抽出と確認項目 (版 1、[Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定) から [Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) まで) の作成
    - ✅ 1.3. 版 1 のユーザー回答の受付と記録
    - ✅ 1.4. 版 1 の回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 6 観点と全質問の解決を確認
    - ✅ 2.2. 簡易 ADR と回答を照合し、更新対象、受入条件、合意版を記録
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261220-cplat-timing-test-flakes-design.md`) の作成
    - ✅ 3.2. 受入条件と整合性の確認
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. `syncSleepMsTest.cc` の負値の判定と、合意した場合は 0 ms の判定を変更 (agy の gemini-helium-high が実施。Linux で syncTest 102 件、ipcIntegrationTest 17 件が成功し、.warn なし。Windows (ルート 6df9ed37) で syncTest 27 件、ipcIntegrationTest 27 件が成功し、.warn なし)
    - ✅ 4.2. `ipcIntegrationBackendTest.cc` の接続開始と要求の結果を記録し、合意した条件で判定 (agy の gemini-helium-high が実施。Linux で syncTest 102 件、ipcIntegrationTest 17 件が成功し、.warn なし。Windows (ルート 6df9ed37) で syncTest 27 件、ipcIntegrationTest 27 件が成功し、.warn なし)
    - ✅ 4.3. `syncSleepMsTest.cc` と `ipcIntegrationBackendTest.cc` の確認タグと判定理由を更新し、正本への反映要否を確認 (agy の gemini-helium-high が実施。Linux で syncTest 102 件、ipcIntegrationTest 17 件が成功し、.warn なし。Windows (ルート 6df9ed37) で syncTest 27 件、ipcIntegrationTest 27 件が成功し、.warn なし)
    - ✅ 4.4. 実行許可後に `syncTest/makepart.mk` と `ipcIntegrationTest/makepart.mk` の構成で局所検証し、各 `results/all_tests/summary.md` と内容のある `.warn` を確認 (agy の gemini-helium-high が実施。Linux で syncTest 102 件、ipcIntegrationTest 17 件が成功し、.warn なし。Windows (ルート 6df9ed37) で syncTest 27 件、ipcIntegrationTest 27 件が成功し、.warn なし)
    - ✅ 4.5. 合意した負荷条件での調査結果を `261220-cplat-timing-test-flakes-overview.md` に記録し、2 件の受入条件と照合
    - ✅ 4.6. `261220-cplat-timing-test-flakes-lightadr.md` の決定と反映内容を照合
    - ✅ 4.7. 残課題があれば `261220-cplat-timing-test-flakes-backlog.md` に整理し、対策元の BL-001 と照合 (失敗の原因が未特定のため、BL-001 として記録。対策元は依頼に従い更新していない)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (全案件の完了時にまとめて提示)
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: BL-001 で失敗した次のテスト 2 件です。

- [syncSleepMsTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc) の `syncSleepMsTest.negative_returns_immediately`
- [ipcIntegrationBackendTest.cc](../../../test/src/integration/ipc/ipcIntegrationTest/ipcIntegrationBackendTest.cc) の `Backends/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/0` (AF_UNIX)

今回の対象範囲: 全体テストの負荷による誤判定と製品の不具合を区別するため、2 件の判定方法と調査手順を検討します。経過時間の上限で合否を決めるテストは新設しません。0 ms の扱い、製品の修正範囲、受入条件は未確定です。

書き込み可能な検討文書: この文書と [検討用 Markdown](261220-cplat-timing-test-flakes-discussion.md) のみです。今回の依頼は版 1 の作成までです。Git の書き込み、ビルド、テストは行いません。

対策元の BL-001 は依頼に従い「未着手」のまま保持します。案件開始時の継続先、検討・設計時の方針、実装・検証時の結果、整理時の最終状態は、対策元の更新が許可された場合に限り、各段階で記録します。後続の作業 WBS は今回の許可範囲を広げません。

参照資料と版: 2026-12-20 の作業ツリーを参照しました。括弧内は各リポジトリの HEAD です。

- 依頼文と BL-001 (2026-12-20 04:22:00 JST、26–49 行)。Windows での初回の失敗と単独実行の成功は過去の記録です。
- cplat (`11b9808b`) の [同期の機能仕様](../../functional-spec/sync.md)、[IPC の機能仕様](../../functional-spec/ipc.md)、[固有の規範](../../coding-guideline.md)、`sync.h`、`ipc.h`、`deadline.c`、`sync_linux.c`、`sync_windows.c`、`ipc_client.c`、`ipc_server.c`、対象テストと各 `makepart.mk`。
- testfw (`b941939`) の [テスト方法](../../../../../framework/testfw/docs/how-to-test.md) と [テスト フェーズ](../../../../../framework/testfw/docs/about-test-phase.md)。
- ルート (`b897edd0`) の [共通コーディング規範](../../../../../app/general/docs/coding-guideline.md) と `agree-before-implement` の 3 テンプレート。docsfw (`368fc9e`) の [日本語技術文書の文章規範](../../../../../framework/docsfw/docs/japanese-technical-writing-guideline.md)。
- 既存の [IPC の結果](../../../test/src/integration/ipc/ipcIntegrationTest/results/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/Backends/0/results.md) (2026-12-19 18:56:22 JST) と [同期の結果](../../../test/src/libcplatTest/sync/syncTest/results/syncSleepMsTest.negative_returns_immediately/results.md) (同日 19:40:56 JST) はいずれも成功です。Windows の全体テスト開始前の記録であり、当該失敗時の戻り値は分かりません。

## 観点別の確認

Table: BL-001 の検討状況

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | BL-001 の 30–33 行。全体テストを実行する開発者が、負荷による誤判定と製品の不具合を区別できるようにする。版 2 の回答により確定 (lightadr.md) |
| 範囲・境界 | 確認済み | 0 ms と製品修正の扱い [Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い)、[Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲)。版 2 の回答により確定 (lightadr.md) |
| 入力・根拠 | 確認済み | 判定箇所は確認済み。失敗した要求の戻り値と接続状態が不明 [Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定)、[Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)。版 2 の回答により確定 (lightadr.md) |
| 整合性・依存関係 | 確認済み | 有限負値の契約と切断時の再送禁止 [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定)、[Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否)。版 2 の回答により確定 (lightadr.md) |
| 実現性・例外 | 確認済み | Windows の待機の監視、切断の確認、未再現時の扱い [Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法)、[Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件)、[Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件)。版 2 の回答により確定 (lightadr.md) |
| 受入条件・検証 | 確認済み | 両 OS での確認と負荷条件 [Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象)、[Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査)。版 2 の回答により確定 (lightadr.md) |

## 質問一覧

Table: 版 1 の質問と関連する判断

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定) | 待機時間の上限に代わる判定 | 解決済み | [Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法)、[Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い)、[Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | LADR-001 |
| [Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法) | 待機処理の監視方法 | 解決済み | [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定)、[Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い)、[Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲) | LADR-001 |
| [Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い) | ゼロ指定の扱い | 解決済み | [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定)、[Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法)、[Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | LADR-001 |
| [Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定) | 接続を開けなかった場合の判定 | 解決済み | [Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)、[Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否)、[Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | LADR-002 |
| [Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲) | 接続状態の記録範囲 | 解決済み | [Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定)、[Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否)、[Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件)、[Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件)、[Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲) | LADR-002 |
| [Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否) | 切断境界での合否 | 解決済み | [Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定)、[Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)、[Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件)、[Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件) | LADR-002 |
| [Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件) | アイドル切断の試験条件 | 解決済み | [Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)、[Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否)、[Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件) | LADR-002 |
| [Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件) | 原因未確定時の完了条件 | 解決済み | [Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)、[Q-006](261220-cplat-timing-test-flakes-discussion.md#q-006-切断境界での合否)、[Q-007](261220-cplat-timing-test-flakes-discussion.md#q-007-アイドル切断の試験条件)、[Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲)、[Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) | LADR-003 |
| [Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲) | 実装修正の範囲 | 解決済み | [Q-002](261220-cplat-timing-test-flakes-discussion.md#q-002-待機処理の監視方法)、[Q-005](261220-cplat-timing-test-flakes-discussion.md#q-005-接続状態の記録範囲)、[Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件)、[Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | LADR-003 |
| [Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | 局所検証の対象 | 解決済み | [Q-001](261220-cplat-timing-test-flakes-discussion.md#q-001-待機時間の上限に代わる判定)、[Q-003](261220-cplat-timing-test-flakes-discussion.md#q-003-ゼロ指定の扱い)、[Q-004](261220-cplat-timing-test-flakes-discussion.md#q-004-接続を開けなかった場合の判定)、[Q-009](261220-cplat-timing-test-flakes-discussion.md#q-009-実装修正の範囲)、[Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) | LADR-004 |
| [Q-011](261220-cplat-timing-test-flakes-discussion.md#q-011-負荷をかけた再現調査) | 負荷をかけた再現調査 | 解決済み | [Q-008](261220-cplat-timing-test-flakes-discussion.md#q-008-原因未確定時の完了条件)、[Q-010](261220-cplat-timing-test-flakes-discussion.md#q-010-局所検証の対象) | LADR-003 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-timing-test-flakes-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 2 (2026-12-20 09:45。全 Q が解決済みで、6 観点に根拠があり、lightadr.md の決定が各 Q の最終回答と一致することを確認)

最終仕様の合意版 (第 2 ゲート): 2026-12-20 09:45:33 JST 版 (Tetsuo Honda が 2026-12-20 09:51 に承認)

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

Table: 案件の経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 07:59 | 案件の開始 | BL-001 を対象に検討を開始 |
| 2026-12-20 08:02 | 検討用 Markdown の版 1 の作成 | 11 件の判断を質問一覧に整理 |
| 2026-12-20 08:55 | 版 1 の回答の記録 | 全 11 件が回答済みで補足はありません。Q-009 だけが推奨と異なる B (原因が製品側なら最終仕様を改版し、再承認を経て修正まで含める) です。決定は lightadr.md の LADR-001 から LADR-004 に記録しました |
| 2026-12-20 09:45 | 第 1 ゲートの自動通過 | 全 Q の解決と 6 観点の根拠を確認し、版 2 を合意版としました。最終仕様の作成に進みます |
| 2026-12-20 09:45 | 最終仕様の作成 | codex が作成し、まとめ役が決定との一致を確かめ、決定と既存の規則から一意に決まる細部を補いました。第 2 ゲートの承認を依頼します |
| 2026-12-20 09:51 | 第 2 ゲートの承認 | Tetsuo Honda が最終仕様を承認しました |
| 2026-12-20 09:55 | 実装の委譲 | 4.1 から 4.4 を agy (gemini-helium-medium、effort high) に委譲しました。codex は 5 時間の枠の残りが少ないため使いません。make は mock_cplat の作り直しの完了を待ってから、syncTest と ipcIntegrationTest に限って行います |
| 2026-12-20 11:30 | 実装の受け取り | 初回の委譲はモデル名と effort の指定の競合で起動しなかったため、gemini-helium-high で起動し直しました。変更は 2 ファイルで、Linux の局所検証は成功しました。Windows の確認と負荷をかけた調査は、Windows に依頼します |
| 2026-12-20 14:20 | 作業の完了 | Windows での局所の確認と負荷をかけた調査が成功し、失敗は再現しなかった。原因が未特定のため残課題一覧を作成。第 3 ゲートは全案件の完了時にまとめて提示する |
| 2026-12-22 18:15 | 検証機での全体テストの 1 回目 | cmk-lab3 で cplat の全体テストを 8 並列で 1 回実行し、BL-001 の 2 件は再発しなかった。閉じる条件の 3 回のうちの 1 回と数える |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

Table: 変更と検証の結果

| 対象 | 内容 | Linux (WSL) | Windows |
| --- | --- | --- | --- |
| `syncSleepMsTest.cc` | 0 ms と負値の判定を、戻り値と時計の取得 (Linux では nanosleep も) の呼び出し 0 回の確認に置き換えた | syncTest 102 件成功、.warn なし | syncTest 27 件成功、.warn なし |
| `ipcIntegrationBackendTest.cc` | 接続を開けなかった回数と要求の失敗の回数を分けて数え、診断を出す | ipcIntegrationTest 17 件成功、.warn なし | ipcIntegrationTest 27 件成功、.warn なし |

負荷をかけた再現の調査 (Windows、ルート 6df9ed37): PowerShell の Start-Job による無限ループを 72 個 (論理コア数と同じ) 起こし、各回の直前の CPU の使用率は 100% でした。`syncSleepMsTest.negative_returns_immediately` は 10 回中 10 回成功 (135 から 179 ms)、`Backends/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/0` は 10 回中 10 回成功 (2,736 から 2,899 ms。負荷なしでは 2,663 ms) で、失敗は再現しませんでした。負荷のジョブは、記録したジョブの ID で止めました。

受入条件との照合: 原因を特定できなかったため、最終仕様に従い、追加した診断と調査の記録を成果とします。全体テストでの失敗の解消は立証していないため、原因の究明と恒久対策を `261220-cplat-timing-test-flakes-backlog.md` の BL-001 に残しました。

### 検証機での全体テストの 1 回目 (2026-12-22)

- **環境**: Hyper-V の仮想マシン (cmk-lab3)、仮想 CPU 8、動的メモリ 4 GB から 16 GB、Windows 11 24H2 (10.0.26100.10251)、昇格なしの対話セッション。ルート 168a6158、cplat d135e5b8、testfw c9ecb6f。
- **実行の方法**: `app/cplat` で `MAKEFW_TEST_RUN_JOBS=8` を設定した `make -k test`。`app/cplat` での `make test` は、指定がないとテストのディレクトリを 1 つずつ実行します。元の失敗はルートの `make test` の並列の負荷の中で起きたため、CPU の数に合わせて並列にしました。
- **時間**: ビルドが 14:03 から 15:50、テストが 15:50 から 18:11。テストの約 137 分のうち、同時に 8 個が約 44 分、7 個が約 53 分、6 個が約 28 分動きました。
- **BL-001 の 2 件**: `syncSleepMsTest.negative_returns_immediately` は成功、`Backends/ipcIntegrationBackendTest.RepeatedIdleDisconnectsAreSafe/0` は成功 (2,750 ms) で、再発しませんでした。
- **全体の結果**: 142 ディレクトリの 2,970 件のうち、成功 2,961 件、警告 3 件、失敗 6 件。
    - 失敗の 6 件は、すべて `etwSessionIntegrationSubscribeTest` です。検証機のユーザーが `Performance Log Users` に入っておらず、ETW のセッションを始める権限がないことを、テストが準備の段階で示しました。負荷や時間による失敗ではありません。
    - 警告の 3 件は、`accountLsaLogonFailureTest` のパラメーターの型に `PrintTo()` がなく、バイト列で印字されたためです。`PrintTo()` を加えました。
- **やり直し**: ユーザーを `Performance Log Users` に加え、昇格なしのプロセスで `etwSessionIntegrationTest` だけを実行し、9 件すべてが成功しました。`accountLsaTest` は、`PrintTo()` を加えた cplat 10a74f34 で 22 件すべてが成功し、警告はありませんでした。
