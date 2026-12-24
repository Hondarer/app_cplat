<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-24 16:43:01 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` (BL-002、BL-003、および採否確認対象の BL-020)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (案件 P08、P09、P10)。いずれも削除されている場合があります。
下流文書: `261220-cplat-account-of-peer-and-owner-security-discussion.md`、`261220-cplat-account-of-peer-and-owner-security-lightadr.md`、`261220-cplat-account-of-peer-and-owner-security-design.md`、`261220-cplat-account-of-peer-and-owner-security-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 他プロセス・接続相手アカウントと所有者属性 全体管理

## 案件の識別

検討 ID: 261220-cplat-account-of-peer-and-owner-security

作成日: 2026-12-20

検討用 Markdown の版: 7

状態: 作業中

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (BL-002、BL-003、BL-020、推進計画、先行案件、現行ソース)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) から [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録
    - ✅ 1.4. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
    - ✅ 1.4.1. 版 2: 3 案件の実装の順序 ([Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序)) の回答の受付
    - ✅ 1.5. 版 3: 最終仕様の点検で見つかった未確定の事項の確認 ([Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し)) の追記と回答の受付
    - ✅ 1.6. 版 4: プロセス間ロックの所有者限定の細部の確認 ([Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い)) の追記と回答の受付
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
    - ✅ 2.3. 版 3 の回答の検証と簡易 ADR (LADR-003、LADR-004、LADR-005) への反映 ([Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し))。5 問とも解決済み。Q-019 の A で回答から一意に決まらない細部があり、[Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) を追加
    - ✅ 2.4. 版 4 の回答の検証、簡易 ADR (LADR-004、LADR-007) への反映と、第 1 ゲートの再確認 ([Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い))。3 問とも A で解決済み。6 観点がすべて確認済みのため第 1 ゲートを通過 (合意版は版 5)
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261220-cplat-account-of-peer-and-owner-security-design.md`) の作成 (第 1 ゲートの再通過の後に、「未確定の事項」の章を削除し、版 3 と版 4 の回答と実装の順序で確定)
    - ✅ 3.2. 受入条件と整合性の確認 (簡易 ADR の LADR-001 から LADR-007 と最終仕様の照合)
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート。2026-12-20 18:39 に承認)
- 🔁️ 4. 承認された最終仕様に従った作業の実施 (先行案件 `261220-cplat-test-placement-exceptions` の完了後、`261220-cplat-ipc-test-completion`、`261220-cplat-fork-child-contract`、`261220-cplat-account-pam-verification` の順の実装の完了後。LADR-006、LADR-007)
    - ✅ 4.1. 先行 4 案件の完了と、重なるファイル (`app/cplat/test/include/mock_cplat.h`、`test/libsrc/mock_cplat/`、両ライブラリの `exportTest`、`processTest`、`docs/functional-spec/account.md`、`docs/api-cheatsheet.md` など) の反映状況の確認
    - 🔁️ 4.2. 公開ヘッダー (`app/cplat/prod/include/cplat.h`、新設の `cplat/net/socket_linux.h` と `cplat/net/named_pipe_windows.h`、`cplat/sync/sync.h`、`cplat/ipc/ipc.h`) の作成・更新
    - 🔁️ 4.3. `libcplat` の内部ヘッダーと実装 (新設の `security_windows.h`、`account_security_windows.c`、`named_pipe_windows.c`、`account_windows.c`、`account_token_windows.c`、`socket_linux.c`、`file.c`、`elevated_process.c`、`process.c`、`sync_descriptor.h`、`sync_descriptor.c`、`sync_linux.c`、`sync_windows.c`、`trace_eventlog.c`、`trace_file.c`) の作成・更新
    - ⏸️ 4.4. `cplat_ipc` の内部処理と利用箇所 (`app/cplat/prod/libsrc/cplat_ipc/` の `ipc_endpoint.c`、`ipc_client.c`、`ipc_server.c`、`ipc_transport_unix_linux.c`、`ipc_transport_pipe_windows.c`、削除する `ipc_transport_unix_windows.c` と `ipc_win_security.c`、`app/cplat/prod/include_internal/cplat_ipc/`) の置き換え・整理
    - 🔁️ 4.5. 利用側の変更 (`app/process-orchestration-sample/` の製品ソース、テスト、文書、`app/string-catalog-sample/` の `sample_filter_share_region.c` と `sampleFilterShareRegionClockTest.cc`)
    - 🔁️ 4.6. エクスポート確認 (`app/cplat/test/src/libcplatTest/exportTest/exportTest.cc`、`libcplat_ipcTest/exportTest`) と `mock_cplat` (`app/cplat/test/include/mock_cplat.h`、`test/libsrc/mock_cplat/`)、`stub_cplat/stub_sync_descriptor.c` の更新
    - 🔁️ 4.7. 単体テストと結合テスト (最終仕様の「テストの追加と期待する結果」の各テスト。`syncTest`、`syncDescriptorTest`、`traceFileTest`、BL-020 の `accountIdTest`、新設の 3 ディレクトリ、IPC の各テスト) の更新
    - 🔁️ 4.8. 正本ドキュメント (`app/cplat/docs/functional-spec/` の `account.md`、`crt.md`、`net.md`、`sync.md`、`ipc.md`、`docs/api-cheatsheet.md`、`docs/ipc-manual-verification.md` ほか) とコード コメントへの永続的知見の反映
    - 🔁️ 4.9. 局所ビルドとテスト (最終仕様の表の 13 行)、`.warn` 確認、網羅計測 (Linux の `gcov`/`gcovr`、Windows の OpenCppCoverage と条件対応表・実機確認)、および `check_c_blank_lines.py` の確認
    - ⏸️ 4.10. 受入条件への適合確認 (CI を含む)
    - ⏸️ 4.11. 簡易 ADR (`lightadr.md`) の最終確認
    - ⏸️ 4.12. 残課題一覧 (`backlog.md`) の再構築と整理、対策元 `261205-process-orchestration-sample-backlog-phase3-backlog.md` の最終状態確認
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の公開 API と実装 (`prod/include/cplat/net/`、`prod/include/cplat/sync/sync.h`、`prod/libsrc/cplat/account/`、`net/`、`sync/` ほか)、`cplat_ipc` のセキュリティ処理とトランスポート (`prod/libsrc/cplat_ipc/`、`prod/include_internal/cplat_ipc/`)、`mock_cplat`、`libcplatTest`・`libcplat_ipcTest`、`app/cplat/docs/` の該当正本、および利用側 (`app/process-orchestration-sample`、`app/string-catalog-sample`) です。具体的なファイルは最終仕様の「変更するリポジトリとファイル」の表のとおりです。

今回の対象範囲: 残課題 `BL-002` (別プロセスと接続相手のアカウント取得 API) と `BL-003` (所有者限定セキュリティ属性作成 API) を `cplat` の公開 API へ引き上げます。  
`BL-020` (権限が `2^32` 以上の SID の文字列化の Windows 実機確認) もこの案件で扱います (LADR-005)。  
実装は `261220-cplat-test-placement-exceptions` の完了後、`261220-cplat-ipc-test-completion`、`261220-cplat-fork-child-contract`、`261220-cplat-account-pam-verification` の順の実装の完了後に開始します (LADR-006、LADR-007)。  
第 2 ゲートの承認までは、ソース コード、正本文書、テスト、対策元 `backlog.md` のいずれも変更しません。

書き込み可能な検討文書: この文書、`261220-cplat-account-of-peer-and-owner-security-discussion.md`、`261220-cplat-account-of-peer-and-owner-security-lightadr.md`、`261220-cplat-account-of-peer-and-owner-security-design.md` (第 1 ゲートの通過後) です。  
対策元 `backlog.md` やその他のファイルは、依頼の制約により、この案件の文書の更新とは別の機会に更新します。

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
| 目的・利用者 | 確認済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準) |
| 範囲・境界 | 確認済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲)、[Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) |
| 入力・根拠 | 確認済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象)、[Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形)、[Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い) |
| 整合性・依存関係 | 確認済み | [Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他) (Q-002 の B と Q-007 の A の矛盾を解消)、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し) (Q-004 のソケットの関数の配置を改めた)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) (Q-017 の A の後に、ロックの所有者限定を一般の機能として追加)、[Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形)、[Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-機能仕様の記載先)、[Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) |
| 実現性・例外 | 確認済み | [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い) (既存のロック ファイルの扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い) (ディスクリプターの扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) (未定義のビット)、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式)、[Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-同一ユーザー確認の便利関数の要否) |
| 受入条件・検証 | 確認済み | [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形)、[Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-受入確認の-os-範囲)、[Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) | セキュリティ契約を所有する層 | 解決済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形)、[Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲)、`261220-cplat-ipc-test-completion-discussion.md` の Q-001 | [LADR-001](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-001-セキュリティの契約を所有する層) |
| [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成) | Windows のトランスポートの構成 | 解決済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式)、`261220-cplat-ipc-test-completion-discussion.md` の Q-002 | [LADR-002](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-002-windows-の-ipc-の経路) |
| [Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準) | 接続相手のアカウントを得る公開関数の基準 | 解決済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-同一ユーザー確認の便利関数の要否) | [LADR-003](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-003-接続相手の公開関数) |
| [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置) | 接続相手の関数と所有者限定の生成の配置 | 解決済み | [Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形)、[Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-機能仕様の記載先) | [LADR-003](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-003-接続相手の公開関数) |
| [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形) | 所有者限定の公開の形 | 解決済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象) | 所有者限定の DACL の許可対象 | 解決済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式) | Windows の二重起動の排他の方式 | 解決済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式) | セキュリティ記述子の構築方式 | 解決済み | [Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象)、[Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲) | libcplat の内部の重複の移行範囲 | 解決済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象) | [LADR-001](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-001-セキュリティの契約を所有する層) |
| [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) | BL-020 を扱う案件と確認の形 | 解決済み | [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式)、[Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い)、`261220-cplat-ipc-test-completion-discussion.md` の Q-002 | [LADR-005](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-005-bl-020-の-sid-の書式) |
| [Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い) | SID の書式が Windows と異なる場合の扱い | 解決済み | [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) | [LADR-005](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-005-bl-020-の-sid-の書式) |
| [Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-同一ユーザー確認の便利関数の要否) | 同一ユーザー確認の便利関数の要否 | 解決済み | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準) | [LADR-003](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-003-接続相手の公開関数) |
| [Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-機能仕様の記載先) | 機能仕様の記載先 | 解決済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象) | [LADR-006](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-006-機能仕様受入確認実施の順序) |
| [Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-受入確認の-os-範囲) | 受入確認の OS 範囲 | 解決済み | [Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲)、[Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形)、`261220-cplat-ipc-test-completion-discussion.md` の Q-001、Q-009 | [LADR-006](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-006-機能仕様受入確認実施の順序) |
| [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) | 先行案件との実施順序 | 解決済み | `261220-cplat-ipc-test-completion-discussion.md` の Q-002 | [LADR-006](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-006-機能仕様受入確認実施の順序) |
| [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序) | 重なるファイルを変える 3 案件の実装の順序 | 解決済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) | [LADR-007](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-007-重なるファイルを変える-3-案件の実装の順序) |
| [Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他) | 名前付きパイプへ固定した後の二重起動の排他 | 解決済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数) | 名前付きパイプの作成関数の引数 | 解決済み | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象)、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) | プロセス間ロックへの所有者限定の指定 | 解決済み | [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式)、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い) | 識別子権限が 2 の 32 乗以上の SID を Windows が拒否した場合の扱い | 解決済み | [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形)、[Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い) | [LADR-005](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-005-bl-020-の-sid-の書式) |
| [Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し) | ソケットの接続相手の関数の配置の見直し | 解決済み | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置) | [LADR-003](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-003-接続相手の公開関数) |
| [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い) | 所有者限定で開く既存のロック ファイルが所有者限定でない場合の扱い | 解決済み | [Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い) | ディスクリプターから開くロックの所有者限定の扱い | 解決済み | [Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定)、[Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) | ロックの flags の未定義のビットの扱い | 解決済み | [Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) | [LADR-004](261220-cplat-account-of-peer-and-owner-security-lightadr.md#ladr-004-所有者限定の指定とセキュリティ記述子) |
| [Q-025](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-025-windows-のサーバーが接続相手を確かめる時点) | Windows のサーバーが接続相手を確かめる時点 | 未回答 | なし | 未反映 |
| [Q-026](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-026-相手のユーザーとしての振る舞いを解除できない場合) | 相手のユーザーとしての振る舞いを解除できない場合 | 未回答 | なし | 未反映 |
| [Q-027](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-027-custom_dir-の区切り文字の違いの扱い) | custom_dir の区切り文字の違いの扱い | 未回答 | なし | 未反映 |
| [Q-028](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-028-16-進で書かれた識別子権限の読み取りの範囲) | 16 進で書かれた識別子権限の読み取りの範囲 | 未回答 | Q-011、Q-020 | 未反映 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-account-of-peer-and-owner-security-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 5 (2026-12-20 18:35)。版 2 (2026-12-20 14:27) で一度通過し、最終仕様の点検で追加した版 3 と版 4 の確認の解決後に再通過

最終仕様の合意版 (第 2 ゲート): 2026-12-20 18:39 に Tetsuo Honda が承認 (対話の発言「3 つの最終仕様を承認」)

更新予定の成果物: 最終仕様の「変更するリポジトリとファイル」の表のとおり (`app/cplat` の公開ヘッダー、内部ヘッダー、`libcplat` と `libcplat_ipc` の実装、mock とテスト、文書、`app/string-catalog-sample` の 2 ファイル、`app/process-orchestration-sample` の製品ソース、テスト、文書、対策元の残課題一覧、`app/general` の推進計画の記録)

受入条件: 最終仕様の「受入条件と検証手順」のとおり。両 OS で表の 13 行の局所ビルドとテストが成功し、公開名と型に過不足がなく、grep で廃止した指定と 2 引数のロックの呼び出しが残らず、`.warn` と空行の検査に変更起因の指摘がなく、Linux と Windows の CI がともに成功すること

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 11:50 | 案件の開始 | BL-002、BL-003 の対策案件を開始し、現行ソース・規範・推進計画・先行案件の状況を照合 |
| 2026-12-20 11:50 | 検討用 Markdown の版 1 の作成 | Q-001 (作り直す前の版) から Q-024 (作り直す前の版) を記載 |
| 2026-12-20 12:41 | 検討用 Markdown の作り直し (完全未回答のため同じ版で直接見直し) | 対話の指示 (局所対策に偏らず、問題の本質と、パッケージとしての簡素な形と各 app の結合を優先) により、Q を [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) から [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) の 15 問に作り直した。IPC のテストの補完の案件 (`261220-cplat-ipc-test-completion`) と 1 つの最終像で整合させ、重複する判断は片方に置いた |
| 2026-12-20 14:23 | 回答の確認 (版 2) | Q-001 から Q-015 に回答があり、補足はなし。全問を解決済みとし、簡易 ADR に記録。重なるファイルを変える 3 案件の実装の順序が未決のため、[Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序) を追加 |
| 2026-12-20 14:27 | Q-016 の回答の確認と第 1 ゲートの通過 | A (IPC の案件、PAM の案件、この案件の順) を選択、補足なし。LADR-007 に記録。6 観点がすべて確認済みのため第 1 ゲートを通過 (合意版は版 2)。最終仕様の作成を委譲 |
| 2026-12-20 17:41 | 第 1 ゲート後の追加確認 (検討用 Markdown の版 3) | 最終仕様の点検で、未確定の事項 4 件 (二重起動の排他、名前付きパイプの作成関数の引数、プロセス間ロックの所有者限定、Windows が大きな識別子権限の SID を拒否した場合) と、解決済みの [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置) の見直しが必要と分かったため、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し) を追記。整合性・依存関係と実現性・例外の観点を未解決に戻した。回答の後に簡易 ADR と最終仕様を更新し、第 2 ゲートへ進む |
| 2026-12-20 18:04 | 版 3 の回答の確認と追加確認 (検討用 Markdown の版 4) | [Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い) は A、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し) は B (いずれも推奨) で解決済み。[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) は A (推奨は C) で解決済み。LADR-003、LADR-004、LADR-005 を更新し、Q-007 の A の決定を Q-017 の A で置き換え、Q-004 のソケットの関数の配置を Q-021 の B で改めた。Q-019 の A で回答から一意に決まらない細部のため [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) を追記。実現性・例外の観点が未解決のため、第 1 ゲートの再確認は回答の後 |
| 2026-12-20 18:35 | 版 4 の回答の確認と第 1 ゲートの再通過 (検討用 Markdown の版 5) | [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) はいずれも A (推奨) で、補足はなし。3 問とも解決済み (LADR-004)。Q-023 の版 2 のディスクリプターの未定義のビットは、現行のインポートの形式不正の扱いに合わせて `CPLAT_ERR_CORRUPT_DESCRIPTOR` と判断 (Q-023 の Assessment)。PAM の案件の Q-011 で決まった fork の契約の案件の先行を LADR-007 に反映。6 観点がすべて確認済みで、簡易 ADR の各決定が回答と一致するため、第 1 ゲートを再通過 (合意版は版 5) |
| 2026-12-20 18:35 | 最終仕様の確定と第 2 ゲートの提示 | `261220-cplat-account-of-peer-and-owner-security-design.md` から「未確定の事項」の章を削除し、版 3 と版 4 の回答 (名前付きパイプの作成と排他、ソケットの接続相手の Linux 専用ヘッダー、ロックの所有者限定とディスクリプターの版 2、BL-020 の両経路のテスト)、利用側の変更、実装の順序を反映。第 2 ゲートの承認待ち |
| 2026-12-20 18:39 | 第 2 ゲートの通過 | ユーザーが対話で最終仕様を承認 (「3 つの最終仕様を承認」)。作業 4 は先行案件の完了を待って着手する |
| 2026-12-24 13:43 | 実装の計画の作成の開始 | 先行の 4 案件の実装がすべて完了している (残りは成果物の承認だけ) ことを、それぞれの全体管理文書で確かめた。承認の後に cplat に入った変更との違いを調べ、実装の計画を作る作業を Opus 5.6 xhigh に委譲した。計画の間は、リポジトリのファイルを変えない |
| 2026-12-24 13:56 | 実装の計画の確認と検討用 Markdown の版 6 | 最終仕様の骨格は、いまのソースにそのまま適用できることを確かめた。承認の後の修正で変わった点は、昇格用のパイプの Administrators の権限で、cplat 5f42b0bd の値を保つ (最終仕様の文面に戻すと、直した不具合が再発する)。最終仕様から決まらない 3 点を、Q-025 から Q-027 で確認する。コミットは testfw 1、cplat 7、ルート 3 に分け、サーバーの照合を、Windows の Unix ドメイン ソケットの削除より先に入れる。回答に依存しない部分 (testfw のモック、識別子のテスト、セキュリティ記述子の作成の集約、ロックの所有者限定) の実装と、cmk-lab3 での OS の動作の確認を始めた |
| 2026-12-24 14:04 | 検証機での OS の動作の確認と検討用 Markdown の版 7 | cmk-lab3 (Windows 11 LTSC 24H2) で確かめた。`ImpersonateNamedPipeClient` は、いまの cplat のクライアントの接続の指定なら、1 バイトも読む前でも成功した。ほかの指定では、読む前はエラー 1368、読んだ後は成功だった。読む前の成功は公式の文書にないため、Q-025 の推奨は変えない。特権のない一般ユーザーのサーバーでも、相手のユーザーと主グループを読めた。呼び出し元が先に別のユーザーとして振る舞っていた場合は、控えたトークンで元に戻せた (Q-026 の材料)。識別子権限が 2^32 以上の SID の文字列は、Windows の出力と違っていたため、Q-011 の回答のとおり出力を合わせる。読み取りの範囲は決まっていないため、Q-028 で確認する |
| 2026-12-24 16:43 | testfw の mock と内部関数への集約 | Windows のアクセス制御、名前付きパイプ、イベント ログの API 18 個の mock を testfw に加えた (testfw 82f9d4d)。`libcplat` の 6 ファイルで重複していた、トークンの識別子の取得と、所有者限定の権限の組み立てと確認を、内部関数 6 つに集約した (d4980c46)。公開 API、許可する主体、許可する権利は変えていない。cmk-lab3 で、集約だけの状態の 14 ディレクトリが成功した。Linux は、次の段階のプロセス間ロックの変更と合わせた状態で 10 ディレクトリの 397 件が成功した。集約だけの Linux の状態は CI で確かめる。差分は自分で読み、許可する主体と権利が変わらないことを確かめた。プロセス間ロックの変更は、Windows での確認中 |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
