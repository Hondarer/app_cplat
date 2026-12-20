<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-20 12:20:07 JST
最終更新エージェント: claude code (Opus) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` (対策元の残課題一覧。BL-013、BL-017、BL-020)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (推進計画の案件 P08)。いずれも削除されている場合があります。
下流文書: `261220-cplat-ipc-test-completion-discussion.md`、`261220-cplat-ipc-test-completion-lightadr.md`、`261220-cplat-ipc-test-completion-design.md`、`261220-cplat-ipc-test-completion-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat_ipc テストの補完 全体管理

## 案件の識別

検討 ID: 261220-cplat-ipc-test-completion

作成日: 2026-12-20

検討用 Markdown の版: 1

状態: 検討中

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- 🔁️ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (対策元の BL-013、BL-017、BL-020、推進計画の P08、並行する 2 案件、現行のソースとテスト、規範)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) から [Q-012](261220-cplat-ipc-test-completion-discussion.md#q-012-受入確認の範囲)) の作成
    - 🔁️ 1.3. ユーザー回答の受付と記録 ← **CURRENT**
    - ⏸️ 1.4. 回答検証、簡易 ADR (`261220-cplat-ipc-test-completion-lightadr.md`) 反映、WBS 見直し
    - ⏸️ 1.5. 対策元 `261205-process-orchestration-sample-backlog-phase3-backlog.md` の開始時の更新 (下流文書へこの案件を追記し、BL-013、BL-017、BL-020 を「検討中」へ。ユーザーの許可を得てから実施)
- ⏸️ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ⏸️ 2.1. 全論点の未解決事項・質問の解消確認 ([Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) と `261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001 の回答の一致の確認を含む)
    - ⏸️ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ⏸️ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ⏸️ 3.1. 最終仕様 (`261220-cplat-ipc-test-completion-design.md`) の作成
    - ⏸️ 3.2. 受入条件と整合性の確認
    - ⏸️ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ⏸️ 4. 承認された最終仕様に従った作業の実施 (先行案件 `261220-cplat-test-placement-exceptions` の完了後。BL-017 は [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-bl-017-の着手の時期) で決める時期から)
    - ⏸️ 4.1. 先行案件 `261220-cplat-test-placement-exceptions` の完了と、`app/cplat/test/` の競合がないことの確認
    - ⏸️ 4.2. BL-013: 委譲の確認のテスト (`app/cplat/test/src/libcplat_ipcTest/mockCplatIpcTest/` の `makepart.mk`、`mockCplatIpcTest.cc`。[Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-bl-013-の委譲の確認の方法) で確定する置き場所と残し方) の作成
    - ⏸️ 4.3. BL-013: Linux (WSL) での `mockCplatIpcTest` の `make`、`make test` と、Windows のセッションへの同じ確認の依頼
    - ⏸️ 4.4. BL-013: 不具合が見つかった場合の `app/cplat/test/include/mock_cplat_ipc.h` と `app/cplat/test/libsrc/mock_cplat_ipc/` の修正
    - ⏸️ 4.5. BL-013: [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-bl-013-の委譲の確認の方法) で一時的とした場合の `mockCplatIpcTest/` の削除と、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-一時的な-mock-のテストの運用の明記) で決める `app/cplat/docs/mock-cplat-guideline.md` の更新
    - ⏸️ 4.6. BL-017: 先行条件 ([Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-bl-017-の着手の時期)) の成立の確認と、対象ソース (`ipc_transport_unix_windows.c`、`ipc_transport_pipe_windows.c`、`ipc_win_security.c` のうち残るもの) の確定
    - ⏸️ 4.7. BL-017: 3 ソースの条件対応表の作成 ([Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-条件対応表の置き場所) で決める置き場所)
    - ⏸️ 4.8. BL-017: testfw の Windows API の mock の追加 ([Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-testfw-に足りない-windows-api-の-mock) で決める範囲。`framework/testfw/include/mock_windows.h` などと `framework/testfw/libsrc/mock_libc/` の該当ファイル)
    - ⏸️ 4.9. BL-017: `ipcTransportUnixWindowsTest/ipcTransportUnixWindowsTest.cc` のテストの追加と、必要時の `ipc_transport_unix_windows.inject.c`、`makepart.mk` の作成・更新
    - ⏸️ 4.10. BL-017: `ipcTransportPipeTest/ipcTransportPipeTest.cc`、`ipcTransportPipeProtectionTest.cc` のテストの追加と、必要時の `ipc_transport_pipe_windows.inject.c`、`makepart.mk` の作成・更新
    - ⏸️ 4.11. BL-017: `ipcWinSecurityTest/ipcWinSecurityTest.cc` のテストの追加 (対象に残る場合だけ)
    - ⏸️ 4.12. BL-017: 到達できない条件の理由のテスト コードへの記録と、[Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-変更するテストの既存の空行の指摘) で決める空行の指摘の扱い
    - ⏸️ 4.13. BL-020: [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) でこの案件に含めた場合の `app/cplat/test/src/libcplatTest/account/accountIdTest/accountIdTest.cc` と `makepart.mk` の更新、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-sid-の書式が-windows-と異なる場合の扱い) で決める `app/cplat/prod/libsrc/cplat/account/account_id.c` の修正
    - ⏸️ 4.14. 正本ドキュメント・コード コメントへの永続的知見の反映 (`framework/testfw/docs/how-to-test.md` の「計測は Linux を正本とする」節など、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式) の決定による)
    - ⏸️ 4.15. 局所テストおよび機械的検証 ([Q-012](261220-cplat-ipc-test-completion-discussion.md#q-012-受入確認の範囲) の範囲。Linux の `make`、`make test`、`.warn` の確認、`check_c_blank_lines.py`、Windows のセッションへの `make`、`make test`、OpenCppCoverage の結果の依頼)
    - ⏸️ 4.16. 受入条件への適合確認
    - ⏸️ 4.17. 簡易 ADR (`lightadr.md`) の最終確認
    - ⏸️ 4.18. 残課題一覧 (`261220-cplat-ipc-test-completion-backlog.md`) の再構築と整理、対策元 `261205-process-orchestration-sample-backlog-phase3-backlog.md` の BL-013、BL-017、BL-020 の最終状態の確認
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の `mock_cplat_ipc` (`test/include/mock_cplat_ipc.h`、`test/libsrc/mock_cplat_ipc/`) の実行時の委譲の確認、Windows 専用の IPC の単体テスト 3 ディレクトリ (`test/src/libcplat_ipcTest/ipcTransportUnixWindowsTest/`、`ipcTransportPipeTest/`、`ipcWinSecurityTest/`) の条件網羅の補完、および [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) の回答による `account_id.c` の SID の文字列化の Windows での確認です。  
[Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-testfw-に足りない-windows-api-の-mock) の回答によっては `framework/testfw` の Windows API の mock も対象に加わります。

今回の対象範囲: 対策元の BL-013、BL-017、BL-020 の現状と対策案を整理し、検討用 Markdown の版 1 を提示するところまでです。  
実装は、実施中の先行案件 `261220-cplat-test-placement-exceptions` の完了後に始める前提です。  
BL-017 の 3 ソースは、作成中の案件 `261220-cplat-account-of-peer-and-owner-security` の Q-003、Q-004、Q-021 が書き換えや削除を提案しているため、着手の時期を [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-bl-017-の着手の時期) で確認します。

書き込み可能な検討文書: この文書と `261220-cplat-ipc-test-completion-discussion.md` だけです。  
依頼の制約により、対策元の残課題一覧、正本の文書、コード、テストは変更しません。  
Git の書き込み、`make`、テストの実行も行いません。  
対策元の残課題一覧の開始時の更新は、WBS の 1.5 としてユーザーの許可を待ちます。

参照資料と版: 2026-12-20 12:12 JST の作業ツリー (ルート `b1f19b0b`、`app/cplat` `af663698`、`framework/testfw` `2c7e23b`) を参照しました。  
並行する作業者がコミットを進めているため、コミット ID は照合用です。  
既存の計測結果 (`results/`) は、今回の実行結果ではありません。

- 対策元の残課題一覧: `app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` (2026-12-12 19:54:29 JST、整理済み) の BL-013、BL-017、BL-020
- 対策元の判断の経緯: 同じディレクトリの `261205-process-orchestration-sample-backlog-phase3-discussion.md` の Q-053 (2896 行)、`261205-process-orchestration-sample-backlog-phase3-lightadr.md` の LADR-005 (163 行) と LADR-009 (361 行)
- 推進計画: `app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (2026-12-11 07:46:26 JST) の案件 P08 (180 行) と着手時の確認事項 (226 行)
- 並行する案件: `app/cplat/docs/prompts/current/261220-cplat-test-placement-exceptions-overview.md` (2026-12-20 11:47:00 JST、作業の実施中)、`261220-cplat-account-of-peer-and-owner-security-overview.md` と `-discussion.md` (2026-12-20 11:50:28 JST、版 1 の回答待ち)
- 前例: `app/cplat/docs/prompts/past/261204-managed-system-overview.md` の 386 行と 409 行 (mock の委譲を一時的なテストで確かめ、確認の後に削除した記録)
- 対象のソース: `app/cplat/prod/libsrc/cplat_ipc/ipc_transport_unix_windows.c`、`ipc_transport_pipe_windows.c`、`ipc_win_security.c`、`ipc_server.c`、`exports.map`、`makepart.mk`、`app/cplat/prod/libsrc/cplat/account/account_id.c`
- 対象のテストと mock: `app/cplat/test/include/mock_cplat_ipc.h`、`app/cplat/test/libsrc/mock_cplat_ipc/`、`app/cplat/test/src/libcplat_ipcTest/` の 3 ディレクトリと `ipcTransportUnixLinuxTest/`、`app/cplat/test/src/libcplatTest/account/accountIdTest/`、`app/process-orchestration-sample/test/src/libprocess_orchestrationTest/orchestratorClientTest/`
- 規範と正本: `AGENTS.md`、`app/cplat/AGENTS.md`、`app/general/docs/coding-guideline.md`、`app/cplat/docs/coding-guideline.md`、`app/cplat/docs/mock-cplat-guideline.md`、`framework/testfw/docs/how-to-test.md`、`framework/testfw/docs/how-to-mock.md`、`framework/docsfw/docs/japanese-technical-writing-guideline.md`

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 未解決 | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-bl-013-の委譲の確認の方法)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式) |
| 範囲・境界 | 未解決 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件)、[Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-bl-013-で確かめる範囲)、[Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-testfw-に足りない-windows-api-の-mock)、[Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-変更するテストの既存の空行の指摘) |
| 入力・根拠 | 未解決 | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-020-の確認の形)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-sid-の書式が-windows-と異なる場合の扱い) |
| 整合性・依存関係 | 未解決 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件)、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-一時的な-mock-のテストの運用の明記)、[Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-bl-017-の着手の時期) |
| 実現性・例外 | 未解決 | [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式)、[Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-testfw-に足りない-windows-api-の-mock) |
| 受入条件・検証 | 未解決 | [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-bl-013-で確かめる範囲)、[Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-条件対応表の置き場所)、[Q-012](261220-cplat-ipc-test-completion-discussion.md#q-012-受入確認の範囲) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) | BL-020 を扱う案件 | 未回答 | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-020-の確認の形)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-sid-の書式が-windows-と異なる場合の扱い)、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001 | 未反映 |
| [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-020-の確認の形) | BL-020 の確認の形 | 未回答 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) | 未反映 |
| [Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-sid-の書式が-windows-と異なる場合の扱い) | SID の書式が Windows と異なる場合の扱い | 未回答 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件)、[Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-020-の確認の形) | 未反映 |
| [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-bl-013-の委譲の確認の方法) | BL-013 の委譲の確認の方法 | 未回答 | [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-bl-013-で確かめる範囲)、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-一時的な-mock-のテストの運用の明記) | 未反映 |
| [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-bl-013-で確かめる範囲) | BL-013 で確かめる範囲 | 未回答 | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-bl-013-の委譲の確認の方法) | 未反映 |
| [Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-一時的な-mock-のテストの運用の明記) | 一時的な mock のテストの運用の明記 | 未回答 | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-bl-013-の委譲の確認の方法) | 未反映 |
| [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式) | BL-017 の完了の判定の方式 | 未回答 | [Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-testfw-に足りない-windows-api-の-mock)、[Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-条件対応表の置き場所) | 未反映 |
| [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-bl-017-の着手の時期) | BL-017 の着手の時期 | 未回答 | `261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-003、Q-004、Q-021、Q-023 | 未反映 |
| [Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-testfw-に足りない-windows-api-の-mock) | testfw に足りない Windows API の mock | 未回答 | [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式)、[Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-bl-017-の着手の時期) | 未反映 |
| [Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-条件対応表の置き場所) | 条件対応表の置き場所 | 未回答 | [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式) | 未反映 |
| [Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-変更するテストの既存の空行の指摘) | 変更するテストの既存の空行の指摘 | 未回答 | 対策元の BL-022 | 未反映 |
| [Q-012](261220-cplat-ipc-test-completion-discussion.md#q-012-受入確認の範囲) | 受入確認の範囲 | 未回答 | [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-bl-013-で確かめる範囲)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-bl-017-の完了の判定の方式) | 未反映 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-ipc-test-completion-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 未確定

最終仕様の合意版 (第 2 ゲート): 未承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 12:12 | 案件の開始 | 推進計画の P08 (対策元の BL-013、BL-017、BL-020) の案件を開始し、現行のソース、規範、並行する 2 案件の状況を照合 |
| 2026-12-20 12:19 | 検討用 Markdown の版 1 の作成 | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-bl-020-を扱う案件) から [Q-012](261220-cplat-ipc-test-completion-discussion.md#q-012-受入確認の範囲) を記載 |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
