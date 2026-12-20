<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-20 11:50:28 JST
最終更新エージェント: agy
稼働 OS: Linux (WSL)
上流文書: `../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` (BL-002、BL-003、および採否確認対象の BL-020)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (案件 P08、P09、P10)。いずれも削除されている場合があります。
下流文書: `261220-cplat-account-of-peer-and-owner-security-discussion.md`、`261220-cplat-account-of-peer-and-owner-security-lightadr.md`、`261220-cplat-account-of-peer-and-owner-security-design.md`、`261220-cplat-account-of-peer-and-owner-security-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 他プロセス・接続相手アカウントと所有者属性 全体管理

## 案件の識別

検討 ID: 261220-cplat-account-of-peer-and-owner-security

作成日: 2026-12-20

検討用 Markdown の版: 1

状態: 検討中

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- 🔁️ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (BL-002、BL-003、BL-020、推進計画、先行案件、現行ソース)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか) から [Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-別プロセス取得で-process_id-に-0-を渡したときの扱い)) の作成
    - 🔁️ 1.3. ユーザー回答の受付と記録 ← **CURRENT**
    - ⏸️ 1.4. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
- ⏸️ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ⏸️ 2.1. 全論点の未解決事項・質問の解消確認
    - ⏸️ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ⏸️ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ⏸️ 3.1. 最終仕様 (`261220-cplat-account-of-peer-and-owner-security-design.md`) の作成
    - ⏸️ 3.2. 受入条件と整合性の確認
    - ⏸️ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ⏸️ 4. 承認された最終仕様に従った作業の実施 (先行案件 `261220-cplat-test-placement-exceptions` の完了後)
    - ⏸️ 4.1. 先行案件 `261220-cplat-test-placement-exceptions` の完了と競合解消の確認 (`app/cplat/test/`、`mock_cplat.h`、`mock_cplat/`)
    - ⏸️ 4.2. 公開ヘッダー (`app/cplat/prod/include/cplat/account/account.h`、および [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-bl-003-のプラットフォーム範囲とヘッダー配置) で確定する所有者属性ヘッダー) の作成・更新
    - ⏸️ 4.3. 実装ソース (`app/cplat/prod/libsrc/cplat/account/account_linux.c`、`account_windows.c`、および所有者属性の実装ファイル) の作成・更新
    - ⏸️ 4.4. `cplat_ipc` の内部処理と利用箇所 (`app/cplat/prod/libsrc/cplat_ipc/ipc_win_security.c`、`ipc_transport_pipe_windows.c`、`ipc_transport_unix_windows.c`、`ipc_transport_unix_linux.c`、`app/cplat/prod/include_internal/cplat_ipc/ipc_win_security.h`、および [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-既存の所有者限定-dacl-作成箇所の統合範囲)・[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手検証の書き換え対象範囲) で確定する関連箇所) の置き換え・整理
    - ⏸️ 4.5. エクスポート確認 (`app/cplat/test/src/libcplatTest/exportTest/exportTest.cc`) と `mock_cplat` (`app/cplat/test/include/mock_cplat.h`、`app/cplat/test/libsrc/mock_cplat/account/` 等) の更新
    - ⏸️ 4.6. 単体テスト (`app/cplat/test/src/libcplatTest/account/` の各テスト、[Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか) で含める場合の権限 `2^32` 以上の合成 SID の Windows テスト、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ipcwinsecuritytest-等の既存テスト構成の扱い) で確定する `app/cplat/test/src/libcplat_ipcTest/ipcWinSecurityTest/`・`ipcTransportPipeTest/makepart.mk`・`ipcTransportUnixWindowsTest/makepart.mk`) の更新
    - ⏸️ 4.7. 正本ドキュメント (`app/cplat/docs/api-cheatsheet.md`、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-bl-003-の機能仕様の記載先) で確定する機能仕様文書) とコード コメントへの永続的知見の反映
    - ⏸️ 4.8. 局所ビルドとテスト、`.warn` 確認、網羅計測 (Linux の `gcov`/`gcovr`、Windows の OpenCppCoverage と条件対応表・実機確認)、および `check_c_blank_lines.py` の確認
    - ⏸️ 4.9. 受入条件への適合確認
    - ⏸️ 4.10. 簡易 ADR (`lightadr.md`) の最終確認
    - ⏸️ 4.11. 残課題一覧 (`backlog.md`) の再構築と整理、対策元 `261205-process-orchestration-sample-backlog-phase3-backlog.md` の最終状態確認
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の公開 API と実装 (`prod/include/cplat/account/`、`prod/libsrc/cplat/account/`、所有者属性の配置先)、`cplat_ipc` のセキュリティ処理とトランスポート (`prod/libsrc/cplat_ipc/`、`prod/include_internal/cplat_ipc/`)、`mock_cplat`、`libcplatTest`・`libcplat_ipcTest`、および `app/cplat/docs/` の該当正本です。

今回の対象範囲: 残課題 `BL-002` (別プロセスと接続相手のアカウント取得 API) と `BL-003` (所有者限定セキュリティ属性作成 API) を `cplat` の公開 API へ引き上げる設計の前提確認と検討用 Markdown 版 1 の提示までです。  
`BL-020` (権限が `2^32` 以上の SID の文字列化の Windows 実機確認) の組み込み要否も確認項目に含めます。  
実装は別作業者が実施中の `261220-cplat-test-placement-exceptions` の完了後に開始する前提です。  
今回の段階では、ソース コード、正本文書、テスト、対策元 `backlog.md` のいずれも変更しません。

書き込み可能な検討文書: この文書と `261220-cplat-account-of-peer-and-owner-security-discussion.md` のみです。  
本依頼の制約により、対策元 `backlog.md` やその他のファイルは変更しません。

参照資料と版: 2026-12-20 の作業ツリー (ルート `db69381e`、`app/cplat` `7ba169f9`) を参照しました。

- 残課題一覧 (`app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md`、2026-12-12 19:54:29 JST、整理済み): `BL-002`、`BL-003`、`BL-020`
- 推進計画最終仕様 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md`、2026-12-11 07:46:26 JST): `P08` (`BL-013`、`BL-017`、`BL-020`)、`P09` (`BL-002`)、`P10` (`BL-003`)
- 先行案件の全体管理と最終仕様 (`app/cplat/docs/prompts/current/261220-cplat-test-placement-exceptions-overview.md`、`261220-cplat-test-placement-exceptions-design.md`、2026-12-20 11:47:00 JST)
- 対象ソース: `app/cplat/prod/libsrc/cplat_ipc/ipc_win_security.c`、`app/cplat/prod/include_internal/cplat_ipc/ipc_win_security.h`、`ipc_transport_pipe_windows.c`、`ipc_transport_unix_windows.c`、`ipc_transport_unix_linux.c`、`app/cplat/prod/include/cplat/account/account.h`、`account_token.h`、`app/cplat/prod/libsrc/cplat/account/account_id.c`、`account_windows.c`、`account_linux.c`、`account_token_windows.c`、`account_token_linux.c`、`app/cplat/prod/libsrc/cplat/crt/file.c`、`app/cplat/prod/libsrc/cplat/runtime/elevated_process.c`、`app/cplat/prod/include/cplat/net/socket.h`、`app/cplat/prod/include/cplat/win32/win32.h`、`app/cplat/prod/include/cplat/ipc/ipc.h`
- 規範と正本: `AGENTS.md`、`app/cplat/AGENTS.md`、`app/general/docs/coding-guideline.md`、`app/cplat/docs/coding-guideline.md`、`app/cplat/docs/functional-spec/account.md`、`app/cplat/docs/functional-spec/win32.md`、`app/cplat/docs/api-cheatsheet.md`、`app/cplat/docs/mock-cplat-guideline.md`、`framework/docsfw/docs/japanese-technical-writing-guideline.md`
- テストとエクスポート設定: `app/cplat/prod/libsrc/cplat/exports.map`、`app/cplat/prod/libsrc/cplat_ipc/exports.map`、`app/cplat/test/src/libcplatTest/exportTest/exportTest.cc`、`app/cplat/test/src/libcplat_ipcTest/exportTest/exportTest.cc`、`ipcWinSecurityTest/ipcWinSecurityTest.cc`、`ipcWinSecurityTest/makepart.mk`、`ipcTransportPipeTest/makepart.mk`、`ipcTransportUnixWindowsTest/makepart.mk`、`ipcTransportUnixLinuxTest/makepart.mk`、`accountIdTest/accountIdTest.cc`

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 未解決 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型)、[Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-同一ユーザー確認の便利関数の要否) |
| 範囲・境界 | 未解決 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか)、[Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-既存の所有者限定-dacl-作成箇所の統合範囲)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-現在ユーザー-sid-文字列取得の内部関数の扱い)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手検証の書き換え対象範囲)、[Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-bl-003-のプラットフォーム範囲とヘッダー配置)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-bl-003-の機能仕様の記載先) |
| 入力・根拠 | 未解決 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-別プロセス取得の対象種別)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-別プロセス取得の-linux-の-id-区分)、[Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-接続相手ソケット取得の対象種別)、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-所有者属性の許可対象の指定方式) |
| 整合性・依存関係 | 未解決 | [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型)、[Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-接続相手ソケット取得の配置カテゴリ)、[Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-bl-002-新設関数の引数順序)、[Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-bl-003-のプラットフォーム範囲とヘッダー配置)、[Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-所有者限定セキュリティ属性の-abi)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-先行案件との実施順序と着手条件) |
| 実現性・例外 | 未解決 | [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-接続相手ソケット取得の対象プロトコルと失敗結果)、[Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-別プロセス取得失敗時の結果コード分類)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-所有者属性のハンドル継承の扱い)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-セキュリティ記述子の構築方式)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-別プロセス取得で-process_id-に-0-を渡したときの扱い) |
| 受入条件・検証 | 未解決 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか)、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ipcwinsecuritytest-等の既存テスト構成の扱い)、[Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-受入確認の-os-範囲と網羅基準)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-先行案件との実施順序と着手条件) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか) | BL-020 をこの案件に含めるか | 未回答 | [Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-セキュリティ記述子の構築方式)、[Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-受入確認の-os-範囲と網羅基準) | 未反映 |
| [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-既存の所有者限定-dacl-作成箇所の統合範囲) | 既存の所有者限定 DACL 作成箇所の統合範囲 | 未回答 | [Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-所有者属性の許可対象の指定方式) | 未反映 |
| [Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-現在ユーザー-sid-文字列取得の内部関数の扱い) | 現在ユーザー SID 文字列取得の内部関数の扱い | 未回答 | [Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ipcwinsecuritytest-等の既存テスト構成の扱い) | 未反映 |
| [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手検証の書き換え対象範囲) | 接続相手検証の書き換え対象範囲 | 未回答 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型) | 未反映 |
| [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型) | 別プロセス取得の対象識別子と型 | 未回答 | [Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-別プロセス取得の対象種別)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-別プロセス取得で-process_id-に-0-を渡したときの扱い) | 未反映 |
| [Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-別プロセス取得の対象種別) | 別プロセス取得の対象種別 | 未回答 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-別プロセス取得の-linux-の-id-区分) | 未反映 |
| [Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-別プロセス取得の-linux-の-id-区分) | 別プロセス取得の Linux の ID 区分 | 未回答 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-別プロセス取得の対象種別) | 未反映 |
| [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型) | 接続相手ソケット取得の要否とハンドル型 | 未回答 | [Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-接続相手ソケット取得の配置カテゴリ)、[Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-接続相手ソケット取得の対象プロトコルと失敗結果)、[Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-接続相手ソケット取得の対象種別) | 未反映 |
| [Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-接続相手ソケット取得の配置カテゴリ) | 接続相手ソケット取得の配置カテゴリ | 未回答 | [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型) | 未反映 |
| [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-接続相手ソケット取得の対象プロトコルと失敗結果) | 接続相手ソケット取得の対象プロトコルと失敗結果 | 未回答 | [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型) | 未反映 |
| [Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-接続相手ソケット取得の対象種別) | 接続相手ソケット取得の対象種別 | 未回答 | [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型) | 未反映 |
| [Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-別プロセス取得失敗時の結果コード分類) | 別プロセス取得失敗時の結果コード分類 | 未回答 | [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手検証の書き換え対象範囲)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型) | 未反映 |
| [Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-bl-002-新設関数の引数順序) | BL-002 新設関数の引数順序 | 未回答 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-接続相手ソケット取得の要否とハンドル型) | 未反映 |
| [Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-同一ユーザー確認の便利関数の要否) | 同一ユーザー確認の便利関数の要否 | 未回答 | [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手検証の書き換え対象範囲) | 未反映 |
| [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-bl-003-のプラットフォーム範囲とヘッダー配置) | BL-003 のプラットフォーム範囲とヘッダー配置 | 未回答 | [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-所有者限定セキュリティ属性の-abi)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-bl-003-の機能仕様の記載先) | 未反映 |
| [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-所有者限定セキュリティ属性の-abi) | 所有者限定セキュリティ属性の ABI | 未回答 | [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-bl-003-のプラットフォーム範囲とヘッダー配置)、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-所有者属性の許可対象の指定方式)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-所有者属性のハンドル継承の扱い) | 未反映 |
| [Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-所有者属性の許可対象の指定方式) | 所有者属性の許可対象の指定方式 | 未回答 | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-既存の所有者限定-dacl-作成箇所の統合範囲)、[Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-所有者限定セキュリティ属性の-abi) | 未反映 |
| [Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-所有者属性のハンドル継承の扱い) | 所有者属性のハンドル継承の扱い | 未回答 | [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-所有者限定セキュリティ属性の-abi) | 未反映 |
| [Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-セキュリティ記述子の構築方式) | セキュリティ記述子の構築方式 | 未回答 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか) | 未反映 |
| [Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-bl-003-の機能仕様の記載先) | BL-003 の機能仕様の記載先 | 未回答 | [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-bl-003-のプラットフォーム範囲とヘッダー配置) | 未反映 |
| [Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ipcwinsecuritytest-等の既存テスト構成の扱い) | ipcWinSecurityTest 等の既存テスト構成の扱い | 未回答 | [Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-現在ユーザー-sid-文字列取得の内部関数の扱い)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手検証の書き換え対象範囲) | 未反映 |
| [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-受入確認の-os-範囲と網羅基準) | 受入確認の OS 範囲と網羅基準 | 未回答 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか) | 未反映 |
| [Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-先行案件との実施順序と着手条件) | 先行案件との実施順序と着手条件 | 未回答 | なし | 未反映 |
| [Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-別プロセス取得で-process_id-に-0-を渡したときの扱い) | 別プロセス取得で process_id に 0 を渡したときの扱い | 未回答 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-別プロセス取得の対象識別子と型) | 未反映 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-account-of-peer-and-owner-security-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 未確定

最終仕様の合意版 (第 2 ゲート): 未承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 11:50 | 案件の開始 | BL-002、BL-003 の対策案件を開始し、現行ソース・規範・推進計画・先行案件の状況を照合 |
| 2026-12-20 11:50 | 検討用 Markdown の版 1 の作成 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-bl-020-をこの案件に含めるか) から [Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-別プロセス取得で-process_id-に-0-を渡したときの扱い) を記載 |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
