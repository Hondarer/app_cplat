<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` (対策元の残課題一覧。BL-013、BL-017、BL-020)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (推進計画の案件 P08)。いずれも削除されている場合があります。
下流文書: `261220-cplat-ipc-test-completion-discussion.md`、`261220-cplat-ipc-test-completion-lightadr.md`、`261220-cplat-ipc-test-completion-design.md`、`261220-cplat-ipc-test-completion-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat_ipc テストの補完 全体管理

## 案件の識別

検討 ID: 261220-cplat-ipc-test-completion

作成日: 2026-12-20

検討用 Markdown の版: 5

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (対策元の BL-013、BL-017、BL-020、推進計画の P08、並行する 2 案件、現行のソースとテスト、規範)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) から [Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録
    - ✅ 1.4. 回答検証、簡易 ADR (`261220-cplat-ipc-test-completion-lightadr.md`) 反映、WBS 見直し
    - ✅ 1.5. 対策元 `261205-process-orchestration-sample-backlog-phase3-backlog.md` の開始時の更新 (下流文書へこの案件を追記し、BL-013、BL-017、BL-020 を「検討中」へ。まとめ役が 2026-12-20 12:40 に実施
    - ✅ 1.6. 版 3: 第 1 ゲート後の追加確認 ([Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期)) の追記と回答の受付
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認 ([Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) と `261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001 の回答の一致の確認を含む)
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
    - ✅ 2.3. 版 3 の回答の検証、簡易 ADR への反映と、第 1 ゲートの再確認 ([Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期))
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261220-cplat-ipc-test-completion-design.md`) の作成 (版 4 の決定と残課題一覧の BL-002 の更新まで反映)
    - ✅ 3.2. 受入条件と整合性の確認 (最終仕様の「受入条件と確認手順」)
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)。承認済み (2026-12-20 17:37)
- ✅ 4. 承認された最終仕様に従った作業の実施 (先行案件 `261220-cplat-test-placement-exceptions` の完了後。BL-017 は [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) で決める時期から)
    - ✅ 4.1. 先行案件 `261220-cplat-test-placement-exceptions` の完了と、`app/cplat/test/`、`app/calc/test/`、`app/porter/test/` の競合がないことの確認 (cplat d5a425ba で完了)
    - ✅ 4.2. BL-013: `mock_cplat_ipc` の API 表方式への移行と、exportTest の同じ表での照合 ([Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成)、[Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件) の選択による。対象は 1.4 で確定)
    - ✅ 4.3. mock 自体の恒久テストの整理 ([Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、[Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期))。`mock_cplat` を除く 6 つの mock ライブラリ (`framework/testfw` の `mock_libc`、`mock_libssh`、`mock_syslog`、親リポジトリの `app/calc` の `mock_calc`、`mock_calcbase`、`app/porter` の `mock_porter`) への恒久テストの追加と、`mock_libc` を対象とする関数ごとのテストの削除 (`mockSyslogTest` で見つかった `mock_syslog` の公開範囲の不具合は Q-011 の A で直した)
    - ✅ 4.4. makefw の共有ライブラリのリンクの指定 ([Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) の選択による)
    - ✅ 4.5. BL-017 の移管 ([Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) の選択による。移す場合は対策元の状態を次フェーズへ転記にする) (確認済み: 移管先の backlog の BL-001 に転記し、対策元の BL-017 は次フェーズへ転記)
    - ✅ 4.6. 正本ドキュメント・コード コメントへの永続的知見の反映 (`framework/testfw/docs/how-to-test.md` の「計測は Linux を正本とする」節など、[Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) の決定による) (`how-to-mock.md`、`mock-cplat-guideline.md`)
    - ✅ 4.7. 局所テストおよび機械的検証 ([Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) の範囲。Linux の `make`、`make test`、`.warn` の確認、`check_c_blank_lines.py`、Windows のセッションへの `make`、`make test`、OpenCppCoverage の結果の依頼) (Linux はすべて成功。Windows は 11 ディレクトリとも成功し、mockSyslogTest はビルドの対象外、警告 0。確認方法: CI の結果と警告のまとめを見る) CI (ルート 9b421f77、実行 50610490851) は全ジョブ成功。注釈は Pages の成果物の大きさの警告 (既知) だけで、warnings-summary も成功。
    - ✅ 4.8. 受入条件への適合確認 (最終仕様の 300 から 311 行の受入条件にすべて適合。Linux の results/ と Windows の結果、CI (ルート 9b421f77) で確認)
    - ✅ 4.9. 簡易 ADR (`lightadr.md`) の最終確認 (LADR-001 から LADR-006 は Q-001 から Q-011 の回答と一致。リンクの誤り、決定事項一覧の源泉の漏れ (Q-011)、得られた事実の不足を、決定の内容を変えずに直した)
    - ✅ 4.10. 残課題一覧 (`261220-cplat-ipc-test-completion-backlog.md`) の再構築と整理、対策元 `261205-process-orchestration-sample-backlog-phase3-backlog.md` の BL-013、BL-017、BL-020 の最終状態の確認 (整理済み。BL-001: Windows 専用ソースの条件網羅の規範 (BL-017 からの転記)、BL-002: mock_cplat と exportTest の API 表の共通化、BL-003: 変更した 3 ファイルに残る既存の空行の指摘 61 件。対策元の BL-013 を対策済み、BL-017 は次フェーズへ転記、BL-020 は対応中のまま)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の `mock_cplat_ipc` (`test/include/mock_cplat_ipc.h`、`test/libsrc/mock_cplat_ipc/`) の実行時の委譲の確認、Windows 専用の IPC の単体テスト 3 ディレクトリ (`test/src/libcplat_ipcTest/ipcTransportUnixWindowsTest/`、`ipcTransportPipeTest/`、`ipcWinSecurityTest/`) の条件網羅の補完、および [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) の回答による `account_id.c` の SID の文字列化の Windows での確認です。  
[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock) の回答によっては `framework/testfw` の Windows API の mock も対象に加わります。

今回の対象範囲: 対策元の BL-013、BL-017、BL-020 の現状と対策案を整理し、検討用 Markdown の版 1 を提示するところまでです。  
実装は、実施中の先行案件 `261220-cplat-test-placement-exceptions` の完了後に始める前提です。  
BL-017 の 3 ソースは、作成中の案件 `261220-cplat-account-of-peer-and-owner-security` の Q-003、Q-004、Q-021 が書き換えや削除を提案しているため、着手の時期を [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) で確認します。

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
| 目的・利用者 | 確認済み | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成) |
| 範囲・境界 | 確認済み | API 表のない mock ライブラリのうち `mock_cplat` を除く 6 つに、この案件で恒久テストを置く ([Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期))。[Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)、[Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘) |
| 入力・根拠 | 確認済み | [Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差)、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-010 |
| 整合性・依存関係 | 確認済み | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)、[Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成)、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001、Q-002 |
| 実現性・例外 | 確認済み | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) |
| 受入条件・検証 | 確認済み | [Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、[Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) | Windows 専用ソースの条件網羅の規範 | 解決済み | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock)、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001、Q-002、Q-014 | [LADR-001](261220-cplat-ipc-test-completion-lightadr.md#ladr-001-windows-専用ソースの条件網羅の規範) |
| [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) | BL-017 を扱う案件と時期 | 解決済み | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock)、[Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘)、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-001、Q-002、Q-015 | [LADR-002](261220-cplat-ipc-test-completion-lightadr.md#ladr-002-bl-017-の移管と-testfw-の-windows-api-の-mock) |
| [Q-003](261220-cplat-ipc-test-completion-discussion.md#q-003-testfw-に足りない-windows-api-の-mock) | testfw に足りない Windows API の mock | 解決済み | [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範)、[Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期) | [LADR-002](261220-cplat-ipc-test-completion-lightadr.md#ladr-002-bl-017-の移管と-testfw-の-windows-api-の-mock) |
| [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成) | cplat の mock の構成 | 解決済み | [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) | [LADR-003](261220-cplat-ipc-test-completion-lightadr.md#ladr-003-cplat-の-mock-の-api-表方式への移行) |
| [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件) | mock_cplat を API 表方式へ移す案件 | 解決済み | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成) | [LADR-003](261220-cplat-ipc-test-completion-lightadr.md#ladr-003-cplat-の-mock-の-api-表方式への移行) |
| [Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範) | mock 自体のテストの規範 | 解決済み | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成)、[Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) | [LADR-004](261220-cplat-ipc-test-completion-lightadr.md#ladr-004-mock-自体のテストの規範) |
| [Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差) | ライブラリ内部の呼び出しの OS 差 | 解決済み | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成)、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、[Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) | [LADR-005](261220-cplat-ipc-test-completion-lightadr.md#ladr-005-ライブラリ内部の呼び出しの-os-差) |
| [Q-008](261220-cplat-ipc-test-completion-discussion.md#q-008-変更するテストの既存の空行の指摘) | 変更するテストの既存の空行の指摘 | 解決済み | [Q-002](261220-cplat-ipc-test-completion-discussion.md#q-002-bl-017-を扱う案件と時期)、対策元の BL-022 | [LADR-006](261220-cplat-ipc-test-completion-lightadr.md#ladr-006-既存の空行の指摘と受入確認の範囲) |
| [Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) | 受入確認の範囲 | 解決済み | [Q-004](261220-cplat-ipc-test-completion-discussion.md#q-004-cplat-の-mock-の構成)、[Q-007](261220-cplat-ipc-test-completion-discussion.md#q-007-ライブラリ内部の呼び出しの-os-差)、`261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-014 | [LADR-006](261220-cplat-ipc-test-completion-lightadr.md#ladr-006-既存の空行の指摘と受入確認の範囲) |
| [Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) | API 表のない mock ライブラリの恒久テストを置く時期 | 解決済み | [Q-005](261220-cplat-ipc-test-completion-discussion.md#q-005-mock_cplat-を-api-表方式へ移す案件)、[Q-006](261220-cplat-ipc-test-completion-discussion.md#q-006-mock-自体のテストの規範)、残課題一覧の BL-002 | [LADR-004](261220-cplat-ipc-test-completion-lightadr.md#ladr-004-mock-自体のテストの規範) |
| [Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-mock_syslog-の-syslog-が差し替えられない不具合の扱い) | mock_syslog の syslog が差し替えられない不具合の扱い | 解決済み | [Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) | [LADR-004](261220-cplat-ipc-test-completion-lightadr.md#ladr-004-mock-自体のテストの規範) |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-ipc-test-completion-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 4 (2026-12-20 17:27)。版 2 (2026-12-20 13:24) の通過後、版 3 で追加した [Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) の回答を反映して再確認

最終仕様の合意版 (第 2 ゲート): 2026-12-20 17:37 に Tetsuo Honda が承認 (対話の発言「3 つの最終仕様を承認します。」)

更新予定の成果物: 最終仕様の「変更するリポジトリとファイル」(`framework/makefw`、`framework/testfw`、`app/cplat`、`app/cjson`、`app/porter`、親リポジトリの `app/calc`)

受入条件: 最終仕様の「受入条件と確認手順」

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 12:12 | 案件の開始 | 推進計画の P08 (対策元の BL-013、BL-017、BL-020) の案件を開始し、現行のソース、規範、並行する 2 案件の状況を照合 |
| 2026-12-20 12:19 | 検討用 Markdown の版 1 の作成 | Q-001 (作り直す前の版) から Q-012 (作り直す前の版) を記載 |
| 2026-12-20 12:41 | 検討用 Markdown の作り直し (完全未回答のため同じ版で直接見直し) | 対話の指示 (局所対策に偏らず、問題の本質と、パッケージとしての簡素な形と各 app の結合を優先) により、Q を [Q-001](261220-cplat-ipc-test-completion-discussion.md#q-001-windows-専用ソースの条件網羅の規範) から [Q-009](261220-cplat-ipc-test-completion-discussion.md#q-009-受入確認の範囲) の 9 問に作り直した。アカウントの案件 (`261220-cplat-account-of-peer-and-owner-security`) と 1 つの最終像で整合させ、重複する判断は片方に置いた |
| 2026-12-20 13:20 | 回答の確認 (版 2) | 9 問すべてに回答があり、補足はなし。全問を解決済みとし、簡易 ADR に LADR-001 から LADR-006 を記録。BL-017 は新しい案件へ移し、この案件は BL-013 (mock_cplat_ipc の API 表方式への移行)、mock 自体のテストの規範、makefw のリンクの指定を扱う |
| 2026-12-20 13:24 | 第 1 ゲートの通過 | 6 観点がすべて確認済みで、未解決の Q がないことを確かめた。合意版は版 2。最終仕様と残課題一覧の作成を委譲 |
| 2026-12-20 17:15 | 第 1 ゲート後の追加確認 (検討用 Markdown の版 3) | 最終仕様の確認で、API 表のない 7 つの mock ライブラリの恒久テストを置く時期と、`mock_cplat` と `mock_libc` を対象とする関数ごとのテストを削除する時期が未決と分かったため、[Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) を追記。範囲・境界の観点を未解決に戻した。回答の後に最終仕様を更新し、第 2 ゲートへ進む |
| 2026-12-20 17:27 | 版 3 の回答の確認 (検討用 Markdown の版 4) | [Q-010](261220-cplat-ipc-test-completion-discussion.md#q-010-api-表のない-mock-ライブラリの恒久テストを置く時期) は推奨の B で、補足はなし。解決済みにし、簡易 ADR の [LADR-004](261220-cplat-ipc-test-completion-lightadr.md#ladr-004-mock-自体のテストの規範) に恒久テストを置く時期を追記。残課題一覧の BL-002 に `mockCplatTest` の追加と `mock_cplat` を対象とする関数ごとのテストの削除を追記 |
| 2026-12-20 17:27 | 第 1 ゲートの再確認 | 6 観点がすべて確認済みで、未解決の Q がないことを確かめた。合意版は版 4 |
| 2026-12-20 17:27 | 最終仕様の更新 | 6 つの mock ライブラリの恒久テスト、変更先の `app/porter` と親リポジトリの `app/calc`、`mock_cplat` を対象とするテストの削除の除外、確認するディレクトリを反映。第 2 ゲートの承認待ち |
| 2026-12-20 17:37 | 第 2 ゲートの通過 | ユーザーが対話で最終仕様を承認 (「3 つの最終仕様を承認します。」)。作業 4 に着手する |
| 2026-12-20 18:43 | 作業中の判断待ち (検討用 Markdown の版 5) | codex の途中停止を Claude Code が引き継いで実装。`mockSyslogTest` で既存の不具合が見つかり、最終仕様の「mock の動作を変えない」と食い違うため [Q-011](261220-cplat-ipc-test-completion-discussion.md#q-011-mock_syslog-の-syslog-が差し替えられない不具合の扱い) を追記し、4.3 を 🚫 にした。コミットは回答まで止める |
| 2026-12-20 18:57 | 判断待ちの解消 | Q-011 の回答 (A) を受け、`mock_syslog.c` を直した。Linux で `mockSyslogTest` と `overrideSampleIntegrationTest` が成功。4.3 を再開して完了 |
| 2026-12-20 19:25 | Windows の確認の完了 | Windows で 11 ディレクトリが成功 (exportTest 1、mockCplatIpcTest 3、ipcIntegrationTest 27、promptWindowsTest 25、mockCjsonTest 8、mockLibcTest 3、mockLibsshTest 3、mockCalcTest 3、mockCalcbaseTest 3、mockPorterTest 3。mockSyslogTest は SKIP_BUILD でビルドの対象外)。警告 0。makefw の変更は Windows のリンクに影響しない。残りは CI |
| 2026-12-21 00:00 | CI の確認 | ルート 9b421f77 の CI が全ジョブ成功。️ 4.7. を完了にした |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

| 日時 (JST) | 対象 | 結果 |
| --- | --- | --- |
| 2026-12-20 18:56 | Linux の局所テスト | exportTest 1、mockCplatIpcTest 3、mock の恒久テスト 6 ディレクトリ (計 16 件)、mockCjsonTest 8、ipcIntegrationTest 17、porterSendRecvTest 57、overrideSampleIntegrationTest 7 が成功。内容のある .warn なし |
| 2026-12-20 19:25 | Windows の局所テスト | 10 ディレクトリが成功 (ipcIntegrationTest 27、promptWindowsTest 25 を含む)、警告 0。mockSyslogTest は Windows でビルドの対象外 |
| 2026-12-21 00:11 | CI | ルート 9b421f77 (実行 50610490851) が全ジョブ成功。注釈は Pages の成果物の大きさの警告 (既知) だけ |
| 2026-12-21 00:11 | 受入条件、簡易 ADR、残課題 | 受入条件にすべて適合。簡易 ADR を直した (決定の内容は不変)。backlog は 3 件で整理済み |
| 2026-12-21 00:11 | 4.5 と 4.8 から 4.10 の完了 | 受入条件の照合、簡易 ADR の最終確認、残課題の整理を終えた。第 3 ゲートは、全案件の完了時にまとめて提示する |
