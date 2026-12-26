<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261212-cplat-defect-suspects-backlog.md` (BL-001、BL-002、BL-003、BL-004)。いずれも削除されている場合があります。
下流文書: `261220-cplat-fork-child-contract-discussion.md`、`261220-cplat-fork-child-contract-lightadr.md`、`261220-cplat-fork-child-contract-design.md`、`261220-cplat-fork-child-contract-backlog.md` (削除されている場合あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat の fork 子契約と残課題 全体管理

## 案件の識別

検討 ID: 261220-cplat-fork-child-contract

作成日: 2026-12-20

検討用 Markdown の版: 4

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 対策元の残課題 4 件 (BL-001 から BL-004) と関連案件・正本文書・現行ソースの照合
    - ✅ 1.2. 課題・論点の抽出と確認項目 (版 1、[Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) から [Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期)) の作成
    - ✅ 1.3. 版 1 のユーザー回答の受付と記録
    - ✅ 1.4. 版 1 の回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
    - ✅ 1.5. 版 3: 第 1 ゲート後の追加確認 ([Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果)) の追記と回答の受付
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 6 観点と全質問の未解決事項の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版の記録
    - ✅ 2.3. 版 3 の回答の検証、簡易 ADR への反映と、第 1 ゲートの再確認 ([Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果))
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261220-cplat-fork-child-contract-design.md`) の作成 (版 4 の決定まで反映)
    - ✅ 3.2. 受入条件と各規範との整合性の確認 (最終仕様の「受入条件と検証手順」)
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)。承認済み (2026-12-20 17:37)
- ✅ 4. 承認された最終仕様に従った作業の実施 (対象は最終仕様で確定)
    - ✅ 4.1. `app/cplat/docs/account-session-manual-verification.md` の検証用サービスの整理 (BL-001、[Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス) の選択による)
    - ✅ 4.2. `app/cplat/prod/libsrc/cplat/runtime/shutdown.c` と `app/cplat/prod/include/cplat/runtime/shutdown.h`、`app/cplat/prod/include_internal/cplat/runtime/shutdown_internal.h` の fork の子の契約の実装 ([Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) の `cplat_internal_cleanup_register()` を含む) (BL-002、[Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) から [Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲) の選択による)
    - ✅ 4.3. `app/cplat/docs/prerequisites.md`、`app/cplat/docs/functional-spec/runtime.md`、`app/cplat/docs/api-cheatsheet.md` の同期 (BL-002)
    - ✅ 4.4. testfw の 2 つの main の死亡テストの方式の変更 ([Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) の選択による)
    - ✅ 4.5. `app/cplat/test/src/libcplatTest/runtime/processTest/` と `shutdownTest/` のテストの更新 (BL-003、[Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成)、[Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い) の選択による)
    - ✅ 4.6. `app/porter` の tcpServer の fork の子の終わり方の更新 ([Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) の選択による)
    - ✅ 4.7. `framework/testfw/docs/how-to-mock.md` の更新 (BL-004、[Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い)、[Q-010](261220-cplat-fork-child-contract-discussion.md#q-010-testfw-の文書への-mock-の寿命の前提の追記) の選択による)
    - ✅ 4.8. 対象範囲の局所 `make`・`make test`・Markdown 機械整形 (`text_style_jp.py`) と `.warn` の確認 ([Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲) の選択による)
    - ✅ 4.9. 受入条件への適合確認と簡易 ADR (`lightadr.md`) の最終確認 (11 件すべて適合)
    - ✅ 4.10. 残課題一覧 (`backlog.md`) の整理と対策元 `261212-cplat-defect-suspects-backlog.md` の最終状態の更新 ([Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) の選択による)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat/docs/prompts/current/261212-cplat-defect-suspects-backlog.md` の残課題 4 件 (BL-001、BL-002、BL-003、BL-004) に対する文書・実装・テスト・残課題状態の整理です。具体的な変更対象ファイルは第 1 ゲートと第 2 ゲートで確定します。

今回の対象範囲:

- BL-001: `app/cplat/docs/account-session-manual-verification.md` の個別 app (`service-sample`) 参照の解消
- BL-002: `exec` しない `fork()` の子における `shutdown.c` のロック・`cplat_call_once`・中継状態 (`s_relay_waiters`、`s_relay_active`)・公開契約の整理
- BL-003: `processTest.cc` の `managed_run_sync_returns_canceled_while_parent_termination_is_pending` (および `EXPECT_EXIT` を用いる同種テスト) の事実確認と整合性の整理
- BL-004: `261217-testfw-mock-teardown-race` による対策状況の事実確認と残課題の扱い・テスト文書方針の確認

今回の版 1 の作成では、依頼の制約により対象ソース、正本文書、対策元の `backlog.md` を変更していません。また、ビルドとテストは実行していません。

書き込み可能な検討文書: この文書、検討用 Markdown (`261220-cplat-fork-child-contract-discussion.md`)、および今後の進行で必要になる簡易 ADR (`lightadr.md`)、残課題一覧 (`backlog.md`、対策元の過去分を含む)。

参照資料と版 (2026-12-20 時点。括弧内は各リポジトリの HEAD):

- ルート (`db69381e`): `AGENTS.md`、`app/general/docs/coding-guideline.md`、`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (案件 P03 の親計画。BL-001 から BL-004 は P03 完了時に摘出された後発の残課題のため個別割り当てなし)、`app/service-sample/prod/src/cmd/service-sample/README.md`、`.claude/skills/agree-before-implement/SKILL.md` および `assets/` の各テンプレート
- `app/cplat` (`7ba169f9`):
    - `AGENTS.md`、`docs/coding-guideline.md`、`docs/api-cheatsheet.md`、`docs/prerequisites.md`、`docs/functional-spec/README.md`、`docs/functional-spec/runtime.md`
    - `docs/account-session-manual-verification.md`、`docs/ipc-manual-verification.md` (コミット `b51dbc46` の前例)
    - `docs/prompts/current/261212-cplat-defect-suspects-backlog.md` (コミット `27246bda`)、`261212-cplat-defect-suspects-design.md`、`261212-cplat-defect-suspects-overview.md` (WBS 4.8 のコミット `655c53be` を含む)
    - `prod/include/cplat/runtime/shutdown.h`、`prod/include_internal/cplat/sync/sync_internal.h`、`prod/libsrc/cplat/runtime/shutdown.c`、`prod/libsrc/cplat/sync/sync_linux.c`
    - `test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc`、`test/src/libcplatTest/runtime/processTest/processTest.cc`
    - `test/src/libcplat_ipcTest/ipcClientTest/ipcClientTest.cc`、`test/src/libcplat_ipcTest/ipcServerTest/ipcServerTest.cc` (コミット `b29b11f4` による移行後)
- `framework/testfw` (`223a66f`):
    - `include/mock_instance.h`、`docs/how-to-mock.md` (コミット `5333850`、`2edf2a8`、`7ed7877`)
    - `docs/prompts/current/261217-testfw-mock-teardown-race-overview.md`、`261217-testfw-mock-teardown-race-design.md`、`261217-testfw-mock-teardown-race-lightadr.md`、`261217-testfw-mock-teardown-race-backlog.md`
- `framework/docsfw` (`368fc9e`): `docs/japanese-technical-writing-guideline.md`、`bin/text_style_jp.py`

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲)、[Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) |
| 範囲・境界 | 確認済み | [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲)、[Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方)、[Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス)、[Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い)、[Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) |
| 入力・根拠 | 確認済み | 現行ソースと関連案件で事実の食い違いを確認済み (BL-001 の他行参照、BL-002 の子の `exit()` の経路、BL-003 の `655c53be` での解消、BL-004 の件数差と対策済み)。扱いを [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成)、[Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス)、[Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) で確認 |
| 整合性・依存関係 | 確認済み | [Q-002](261220-cplat-fork-child-contract-discussion.md#q-002-fork-の子での登録と中継の対象の実行の結果)、[Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式)、[Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成)、[Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い)、[Q-010](261220-cplat-fork-child-contract-discussion.md#q-010-testfw-の文書への-mock-の寿命の前提の追記) |
| 実現性・例外 | 確認済み | fork の子での `cplat_internal_cleanup_register()` は、ロックと once に触れずに `CPLAT_ERR_UNSUPPORTED` を返す ([Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果))。[Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約)、[Q-002](261220-cplat-fork-child-contract-discussion.md#q-002-fork-の子での登録と中継の対象の実行の結果)、[Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) |
| 受入条件・検証 | 確認済み | [Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い)、[Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲)、[Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) | exec しない fork の子と終了処理の状態の契約 | 解決済み | なし | [LADR-001](261220-cplat-fork-child-contract-lightadr.md#ladr-001-fork-の子の契約) |
| [Q-002](261220-cplat-fork-child-contract-discussion.md#q-002-fork-の子での登録と中継の対象の実行の結果) | fork の子での登録と中継の対象の実行の結果 | 解決済み | Q-001 | [LADR-001](261220-cplat-fork-child-contract-lightadr.md#ladr-001-fork-の子の契約) |
| [Q-003](261220-cplat-fork-child-contract-discussion.md#q-003-fork-の子で使える-cplat-の関数の範囲) | fork の子で使える cplat の関数の範囲 | 解決済み | Q-001 | [LADR-001](261220-cplat-fork-child-contract-lightadr.md#ladr-001-fork-の子の契約) |
| [Q-004](261220-cplat-fork-child-contract-discussion.md#q-004-linux-の死亡テストの子プロセスの起動方式) | Linux の死亡テストの子プロセスの起動方式 | 解決済み | Q-001 | [LADR-002](261220-cplat-fork-child-contract-lightadr.md#ladr-002-死亡テストの方式とテストの構成) |
| [Q-005](261220-cplat-fork-child-contract-discussion.md#q-005-processtest-の中継のシナリオの構成) | processTest の中継のシナリオの構成 | 解決済み | Q-004 | [LADR-002](261220-cplat-fork-child-contract-lightadr.md#ladr-002-死亡テストの方式とテストの構成) |
| [Q-006](261220-cplat-fork-child-contract-discussion.md#q-006-shutdowntest-の-fork-テストの扱い) | shutdownTest の fork テストの扱い | 解決済み | Q-001、Q-002 | [LADR-002](261220-cplat-fork-child-contract-lightadr.md#ladr-002-死亡テストの方式とテストの構成) |
| [Q-007](261220-cplat-fork-child-contract-discussion.md#q-007-porter-の-tcpserver-の-fork-の子の終わり方) | porter の tcpServer の fork の子の終わり方 | 解決済み | Q-001、Q-003 | [LADR-003](261220-cplat-fork-child-contract-lightadr.md#ladr-003-porter-の-tcpserver-の-fork-の子) |
| [Q-008](261220-cplat-fork-child-contract-discussion.md#q-008-account-session-の-m9-の検証用サービス) | account-session の M9 の検証用サービス | 解決済み | なし | [LADR-004](261220-cplat-fork-child-contract-lightadr.md#ladr-004-account-session-の検証用サービス) |
| [Q-009](261220-cplat-fork-child-contract-discussion.md#q-009-bl-004-の扱い) | BL-004 の扱い | 解決済み | なし | [LADR-005](261220-cplat-fork-child-contract-lightadr.md#ladr-005-bl-004-と-testfw-の文書) |
| [Q-010](261220-cplat-fork-child-contract-discussion.md#q-010-testfw-の文書への-mock-の寿命の前提の追記) | testfw の文書への mock の寿命の前提の追記 | 解決済み | Q-004、Q-009 | [LADR-005](261220-cplat-fork-child-contract-lightadr.md#ladr-005-bl-004-と-testfw-の文書) |
| [Q-011](261220-cplat-fork-child-contract-discussion.md#q-011-変更後の検証の範囲) | 変更後の検証の範囲 | 解決済み | Q-004、Q-005 | [LADR-006](261220-cplat-fork-child-contract-lightadr.md#ladr-006-検証の範囲と対策元の更新) |
| [Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) | 対策元の残課題一覧の更新時期 | 解決済み | Q-005、Q-008、Q-009 | [LADR-006](261220-cplat-fork-child-contract-lightadr.md#ladr-006-検証の範囲と対策元の更新) |
| [Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) | fork の子での内部の後始末の登録の結果 | 解決済み | Q-002 | [LADR-001](261220-cplat-fork-child-contract-lightadr.md#ladr-001-fork-の子の契約) |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-fork-child-contract-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 4 (2026-12-20 17:28)。版 2 (2026-12-20 14:23) の通過後、版 3 で追加した [Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) の回答を反映して再確認

最終仕様の合意版 (第 2 ゲート): 2026-12-20 17:37 に Tetsuo Honda が承認 (対話の発言「3 つの最終仕様を承認します。」)

更新予定の成果物: 最終仕様の「変更対象ファイルと変更内容の一覧」

受入条件: 最終仕様の「受入条件と検証手順」

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 11:50 | 案件の開始 | 対策元 `261212-cplat-defect-suspects-backlog.md` の BL-001 から BL-004 を対象に、現行ソースと関連案件 (`261217-testfw-mock-teardown-race` など) を照合し、全体管理文書を作成 |
| 2026-12-20 11:50 | 検討用 Markdown の版 1 の作成 | [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) から Q-014 を `261220-cplat-fork-child-contract-discussion.md` (版 1) に作成し、ユーザー回答待ちへ移行 |
| 2026-12-20 12:37 | 検討用 Markdown の作り直し (完全未回答のため同じ版で直接見直し) | 対話の指示 (局所対策に偏らず、問題の本質と、パッケージとしての簡素な形と各 app の結合を優先) により、Q を [Q-001](261220-cplat-fork-child-contract-discussion.md#q-001-exec-しない-fork-の子と終了処理の状態の契約) から [Q-012](261220-cplat-fork-child-contract-discussion.md#q-012-対策元の残課題一覧の更新時期) の 12 問に作り直した。プロセスの状態を exec しない fork の子へ引き継がない契約を推奨。作業 WBS のフェーズ 4 を新しい Q に合わせて見直した |
| 2026-12-20 14:23 | 回答の確認と第 1 ゲートの通過 | 全問に回答があり、補足はなし。全問を解決済みとし、簡易 ADR に記録。6 観点がすべて確認済みのため第 1 ゲートを通過 (合意版は版 2)。最終仕様の作成を委譲 |
| 2026-12-20 17:16 | 第 1 ゲート後の追加確認 (検討用 Markdown の版 3) | 最終仕様の確認で、fork の子での `cplat_internal_cleanup_register()` の扱いが未決で、子が終了処理のロックを取る経路が残ると分かったため、[Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) を追記。実現性・例外の観点を未解決に戻した。回答の後に最終仕様を更新し、第 2 ゲートへ進む |
| 2026-12-20 17:28 | 版 3 の回答の確認 (検討用 Markdown の版 4) | [Q-013](261220-cplat-fork-child-contract-discussion.md#q-013-fork-の子での内部の後始末の登録の結果) は推奨の A で、補足はなし。解決済みにし、簡易 ADR の [LADR-001](261220-cplat-fork-child-contract-lightadr.md#ladr-001-fork-の子の契約) に内部の後始末の登録の結果を追記 |
| 2026-12-20 17:28 | 第 1 ゲートの再確認 | 6 観点がすべて確認済みで、未解決の Q がないことを確かめた。合意版は版 4 |
| 2026-12-20 17:28 | 最終仕様の更新 | `cplat_internal_cleanup_register()` の子での拒否、`shutdown_internal.h` の `@retval`、shutdownTest の追加テスト、受入条件を反映。第 2 ゲートの承認待ち |
| 2026-12-20 17:37 | 第 2 ゲートの通過 | ユーザーが対話で最終仕様を承認 (「3 つの最終仕様を承認します。」)。作業 4 に着手する |
| 2026-12-20 18:41 | 作業 4 の委譲 | 作業 4 の実装を agy (gemini-helium-high) に委譲。IPC のテストの補完と重なる testfw の文書は変更を保留させ、IPC の完了後にまとめ役が反映する |
| 2026-12-20 22:17 | 実装と両 OS の局所検証の完了 | agy の実装 (4.1〜4.6) を受け取り、how-to-mock.md の前提 2 点 (4.7) をまとめ役が追記した。Linux は 8 ディレクトリの 311 件が成功、警告 0。Windows は processTest 63、shutdownTest 30、tcpServerWindowsTest 17 が成功し、C4505 を直した後は警告 0 |
| 2026-12-21 02:37 | 4.9 と 4.10 の完了 | CI の成功を確かめ、受入条件の照合、簡易 ADR の最終確認、残課題の整理を終えた。対策元の設計時と実装時の状態の更新が抜けていたため、整理時にまとめて反映した |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

| 日時 (JST) | 対象 | 結果 |
| --- | --- | --- |
| 2026-12-20 22:17 | 局所テスト | Linux の 8 ディレクトリで 311 件が成功 (unistd 27、abort 11、process 78、shutdown 36、stackLimit 8、serviceLinuxEvents 47、sync 102、tcpServerLinux 2)、内容のある .warn なし。Windows は processTest 63、shutdownTest 30、tcpServerWindowsTest 17 が成功し、C4505 の修正後は警告 0 |
| 2026-12-20 22:17 | コミット | cplat 3b0fce21、testfw 4df88a5、porter 77b6d6c |
| 2026-12-21 02:37 | CI | ルート 1cc689fb の実行 50630940194 の 25 ジョブが成功。注釈は Pages の成果物の大きさの警告 (既知) だけ |
| 2026-12-21 02:37 | 受入条件と簡易 ADR | 受入条件 11 件にすべて適合。簡易 ADR はリンクと記載の誤りを直した (決定は不変) |
| 2026-12-21 02:37 | 残課題 | 3 件 (BL-001: cplatverify の service-events と M9 の手順の未確認、BL-002: processTest の Windows 区間の重複、BL-003: fork の子での cplat_exit と同期の実行の公開関数での直接のテスト)。対策元の BL-001 から BL-003 を対応済み、BL-004 を完了 (確認のみ) にした |
