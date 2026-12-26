<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261130-cplat-account-session-backlog.md` (BL-001)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (案件 P13)。いずれも削除されている場合があります。
下流文書: `261220-cplat-account-pam-verification-discussion.md`、`261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-backlog.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat の資格の API の公開面の整理 全体管理

## 案件の識別

検討 ID: 261220-cplat-account-pam-verification

作成日: 2026-12-20

検討用 Markdown の版: 5

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (BL-001、推進計画の P13、Linux と Windows の現行の実装、testfw の mock の前例、CI のコンテナーの定義、調査役 (Fable) による独立の調査)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) から [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録
    - ✅ 1.4. 回答検証、簡易 ADR (`261220-cplat-account-pam-verification-lightadr.md`) 反映、WBS 見直し
    - ✅ 1.5. 版 3: 最終仕様の点検で見つかった追加の確認 ([Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序)) の追記と回答の受付
    - ✅ 1.6. 版 4: 新しい案件名の確認 ([Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名)) の追記と回答の受付
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
    - ✅ 2.3. 版 3 の回答の検証と簡易 ADR への反映 ([Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序))。Q-010 と Q-011 は解決済み (LADR-003、LADR-006)、Q-009 は新しい案件名が未指定のため未解決 (LADR-007、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) を追加)
    - ✅ 2.4. 版 4 の回答の検証、簡易 ADR (LADR-007) への反映と、第 1 ゲートの再確認 ([Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名))。Q-012 は A で解決済み、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) も解決済み。6 観点がすべて確認済みのため第 1 ゲートを通過 (合意版は版 5)
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261220-cplat-account-pam-verification-design.md`) の作成 (第 1 ゲートの再通過の後に、H1 の案件名 (LADR-007) と実装の順序 (LADR-006) を反映して確定)
    - ✅ 3.2. 受入条件と整合性の確認 (簡易 ADR の LADR-001 から LADR-007 と最終仕様の照合)
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート。2026-12-20 18:39 に承認)
- ✅ 4. 承認された最終仕様に従った作業の実施 (`261220-cplat-ipc-test-completion` と `261220-cplat-fork-child-contract` の完了後。LADR-006)
    - ✅ 4.1. 先行 2 案件の完了と、共通に変更する 5 ファイル (`app/cplat/prod/include/cplat/runtime/process.h`、`test/src/libcplatTest/runtime/processTest/processTest.cc`、`docs/functional-spec/runtime.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md`) の反映状況の確認 (確認済み: 先行 2 案件は第 3 ゲートの前までの作業を終え、5 ファイルは cplat 3b0fce21 で反映済みで、作業ツリーに差分なし)
    - ✅ 4.2. 資格の API の公開面の整理 (`app/cplat/prod/include/` の `cplat.h`、`account_token.h`、`session.h`、`process.h` と新設の `account_token_windows.h`、`session_windows.h`、`process_windows.h`、`prod/libsrc/cplat/` の account、session、runtime の実装)
    - ✅ 4.3. mock_cplat、exportTest、単体テストの更新 (`app/cplat/test/include/mock_cplat.h`、`test/libsrc/mock_cplat/`、`test/src/libcplatTest/` の `exportTest`、`accountTokenLinuxTest`、`accountTokenWindowsTest`、`sessionLinuxTest`、`sessionWindowsTest`、`processTest`)
    - ✅ 4.4. 正本ドキュメントとコード コメントへの永続的知見の反映 (`app/cplat/docs/functional-spec/account.md`、`session.md`、`runtime.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md`)
    - ✅ 4.5. 局所ビルドとテスト (最終仕様の表の 6 ディレクトリ。Windows 側のセッションでの確認を含む) と CI の 1 回の実行 (Linux と Windows の 6 ディレクトリずつと、CI の実行 50753398002 が成功。CI の docs-warns に出た `session_windows.h` の `@ref` の警告 (Linux の Doxygen では Windows 専用の宣言が除かれ解決できない) をコード表記に直した (app/cplat a2a19800))
    - ✅ 4.6. 受入条件への適合確認 (両 OS の 6 ディレクトリと CI が成功。exportTest で公開宣言とエクスポートが一致。app/ の配下のソース、テスト、文書に旧名の 3 関数、`CPLAT_PROCESS_IDENTITY_CREDENTIAL`、`identity.kind`、`identity.name`、`identity.password` の参照なし。内容のある .warn は CI の docs-warns の 1 件で、修正済み)
    - ✅ 4.7. 簡易 ADR (`261220-cplat-account-pam-verification-lightadr.md`) の最終確認
    - ✅ 4.8. 残課題一覧 (`261220-cplat-account-pam-verification-backlog.md`) の再構築と整理、対策元 `261130-cplat-account-session-backlog.md` の BL-001 の最終状態の確認
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の資格 (アカウントのトークン、セッションのトークン、起動ユーザーの指定) の公開 API の形。具体的なファイルは、最終仕様の「変更するリポジトリとファイル」の表のとおりです (Linux に PAM は導入しません。LADR-001)

今回の対象範囲: 対策元の BL-001 (Linux での PAM によるパスワードの検証) を起点に、資格の API の公開面を整理します。BL-001 は対策不要として閉じます (LADR-001)。  
PAM を導入しないため、testfw の変更はありません。  
第 2 ゲートの承認までは、ソース コード、正本文書、テスト、対策元の `backlog.md` のいずれも変更しません。

書き込み可能な検討文書: この文書、`261220-cplat-account-pam-verification-discussion.md`、`261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md` (第 1 ゲートの通過後) です。  
対策元の `backlog.md` (BL-001 の状態の更新) は、依頼の制約により、この案件の文書の更新とは別の機会に行います。

参照資料と版: 2026-12-20 の作業ツリー (ルート `472dcc8f`、`app/cplat` `7ba169f9`、`framework/testfw` `2c7e23b`、`/home/user/oracle-linux-container` `9c3c979`) を参照しました。

- 対策元の残課題一覧 (`261130-cplat-account-session-backlog.md`、2026-12-11 07:50:06 JST、随時追記中): BL-001
- 元の案件の検討用 Markdown (`261130-cplat-account-session-discussion.md`): Q-006、Q-009
- 推進計画の最終仕様 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md`): 68 行目 (F01)、185 行目 (P13。前提は testfw の PAM の mock、testfw の mock を変更している間は P16 と P17 を並行させない)
- 先行案件の全体管理 (`framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md`、2026-12-20 04:20:00 JST、実装待ち。作業 WBS の 4.6 が ⚠️ で CI の確認待ち、5.1 が提示の待機)
- 対象ソース: `app/cplat/prod/include/cplat/account/account_token.h`、`app/cplat/prod/libsrc/cplat/account/account_token_linux.c`、`account_token_windows.c`、`app/cplat/prod/include_internal/cplat/account/account_internal.h`、`app/cplat/prod/include/cplat/runtime/process.h`、`app/cplat/prod/libsrc/cplat/runtime/process.c`、`app/cplat/prod/include/cplat/session/session.h`、`app/cplat/prod/libsrc/cplat/session/session_linux.c`、`app/cplat/prod/include/cplat/base/result.h`、`error.h`、`app/cplat/prod/libsrc/cplat/makepart.mk`、`app/cplat/test/src/libcplatTest/account/accountTokenLinuxTest/`
- testfw: `framework/testfw/docs/how-to-mock.md`、`framework/testfw/include/mock_systemd.h`、`framework/testfw/include_override/systemd/`、`framework/testfw/libsrc/mock_systemd/makepart.mk`、`framework/testfw/include/mock_pwd.h`、`framework/testfw/include/mock_windows.h`
- 規範と正本: `AGENTS.md`、`app/cplat/AGENTS.md`、`app/general/docs/coding-guideline.md`、`app/cplat/docs/coding-guideline.md`、`app/general/docs/functional-spec-guideline.md`、`app/cplat/docs/functional-spec/account.md`、`app/cplat/docs/api-cheatsheet.md`、`app/cplat/docs/link-policy.md`、`app/cplat/docs/prerequisites.md`、`framework/testfw/docs/how-to-test.md`、`framework/docsfw/docs/japanese-technical-writing-guideline.md`
- CI のコンテナー: `/home/user/oracle-linux-container/src/Dockerfile` (186 行目の `systemd-devel`。`pam-devel` はない)、`src/Containerfile.wsl`
- このマシン (Oracle Linux 8.10、WSL): `pam-1.3.1-40.0.1.el8_10` は導入済み、`pam-devel` は未導入 (`ol8_baseos_latest` から入手可)、`/usr/sbin/unix_chkpwd` は setuid root、`/etc/pam.d/su`、`runuser`、`login`、`other`、`system-auth` の内容
- 調査役 (Fable、読み取り専用) の独立の調査 (2026-12-20): Linux-PAM の上流のソースと man ページ、yum.oracle.com、cwrap の pam_wrapper、PostgreSQL と util-linux の事例。見立ての違いは、検討用 Markdown の各 Q の Context に両論として記載

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い) |
| 範囲・境界 | 確認済み | [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) (新しい案件名を決定)、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) (案件名と H1)、[Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い)、[Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) |
| 入力・根拠 | 確認済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い) |
| 整合性・依存関係 | 確認済み | [Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い) (Q-005 の Context の誤りを訂正し、現行の動作を維持)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) (fork の契約の案件の後に実装)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形)、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形)、[Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) |
| 実現性・例外 | 確認済み | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形)、[Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-linux-のトークンの取得時の特権の確認) |
| 受入条件・検証 | 確認済み | [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) | 資格の API のパッケージとしての形 | 解決済み | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形)、[Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) | [LADR-001](261220-cplat-account-pam-verification-lightadr.md#ladr-001-資格の-api-の公開面) |
| [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い) | Windows だけの資格の機能の扱い | 解決済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名)、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | [LADR-001](261220-cplat-account-pam-verification-lightadr.md#ladr-001-資格の-api-の公開面) |
| [Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名) | Windows 専用ヘッダーの配置と関数名 | 解決済み | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い)、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | [LADR-002](261220-cplat-account-pam-verification-lightadr.md#ladr-002-windows-専用ヘッダーと昇格の指定) |
| [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形) | 起動ユーザーの指定の形 | 解決済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | [LADR-003](261220-cplat-account-pam-verification-lightadr.md#ladr-003-起動ユーザーの指定の形) |
| [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | 資格情報による起動の Windows 専用の関数の形 | 解決済み | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名)、[Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形) | [LADR-003](261220-cplat-account-pam-verification-lightadr.md#ladr-003-起動ユーザーの指定の形) |
| [Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) | セッションのトークンの昇格の指定 | 解決済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名) | [LADR-002](261220-cplat-account-pam-verification-lightadr.md#ladr-002-windows-専用ヘッダーと昇格の指定) |
| [Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-linux-のトークンの取得時の特権の確認) | Linux のトークンの取得時の特権の確認 | 解決済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-起動ユーザーの指定の形) | [LADR-004](261220-cplat-account-pam-verification-lightadr.md#ladr-004-linux-のトークンの取得時の特権) |
| [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) | 受入確認の方法 | 解決済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-windows-専用ヘッダーの配置と関数名) | [LADR-005](261220-cplat-account-pam-verification-lightadr.md#ladr-005-受入確認の方法) |
| [Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) | 案件名と H1 の扱い | 解決済み | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) | [LADR-007](261220-cplat-account-pam-verification-lightadr.md#ladr-007-案件名と-h1) |
| [Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い) | 資格情報による起動でのシェルへの回送の扱い | 解決済み | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | [LADR-003](261220-cplat-account-pam-verification-lightadr.md#ladr-003-起動ユーザーの指定の形) |
| [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) | fork の契約の案件との実装の順序 | 解決済み | `261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-016、`261220-cplat-fork-child-contract-design.md` | [LADR-006](261220-cplat-account-pam-verification-lightadr.md#ladr-006-fork-の契約の案件との実装の順序) |
| [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) | 最終像に合わせた新しい案件名 | 解決済み | [Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) | [LADR-007](261220-cplat-account-pam-verification-lightadr.md#ladr-007-案件名と-h1) |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-account-pam-verification-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 5 (2026-12-20 18:29)。版 2 (2026-12-20 14:23) で一度通過し、最終仕様の点検で追加した版 3 と版 4 の確認の解決後に再通過

最終仕様の合意版 (第 2 ゲート): 2026-12-20 18:39 に Tetsuo Honda が承認 (対話の発言「3 つの最終仕様を承認」)

更新予定の成果物: 最終仕様の「変更するリポジトリとファイル」の表のとおり (`app/cplat` の公開ヘッダー 4 個と新設の Windows 専用ヘッダー 3 個、account、session、runtime の実装、mock_cplat、exportTest と 5 つの単体テスト、機能仕様 3 文書、`api-cheatsheet.md`、`account-session-manual-verification.md`、対策元の BL-001)

受入条件: 最終仕様の「作業の順序と受入条件」のとおり。両 OS で 6 ディレクトリの局所ビルドとテストが成功し、各テストが期待結果を満たし、CI の 1 回の実行が成功すること。旧名の 3 関数は両 OS で公開せず、新しい 5 関数は Windows だけで公開すること

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 12:11 | 案件の開始 | BL-001 の対策の案件を開始し、現行のソース、規範、推進計画、先行案件、CI のコンテナーの定義を照合 |
| 2026-12-20 12:18 | 検討用 Markdown の版 1 の作成 | Q-001 から Q-022 (作り直す前の版) を記載 |
| 2026-12-20 12:34 | 検討用 Markdown の作り直し (完全未回答のため同じ版で直接見直し) | 対話の指示 (局所対策に偏らず、問題の本質と、パッケージとしての簡素な形と各 app の結合を優先) により、Q を [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) から [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) の 8 問に作り直した。PAM を導入せず、Windows だけの資格の機能を Windows 専用ヘッダーへ分ける案を推奨。作業 WBS のフェーズ 4 を、回答待ちの形へ簡略化 |
| 2026-12-20 14:23 | 回答の確認と第 1 ゲートの通過 | 全問に回答があり、補足はなし。全問を解決済みとし、簡易 ADR に記録。6 観点がすべて確認済みのため第 1 ゲートを通過 (合意版は版 2)。最終仕様の作成を委譲 |
| 2026-12-20 17:41 | 第 1 ゲート後の追加確認 (検討用 Markdown の版 3) | 最終仕様の点検で、案件名と決定の食い違い、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) の Context と実装の食い違い (シェルへの回送)、fork の契約の案件との実装の順序の未決が分かったため、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) を追記。範囲・境界と整合性・依存関係の観点を未解決に戻した。回答の後に最終仕様を更新し、第 2 ゲートへ進む |
| 2026-12-20 18:00 | 版 3 の回答の確認と追加確認 (検討用 Markdown の版 4) | [Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い) と [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) は A (推奨) で解決済み (LADR-003、LADR-006)。[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) は B (推奨ではない) で、補足は案件名を最終像に追従させる趣旨。新しい案件名の指定がないため [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) を追記し、Q-009 は未解決のまま。範囲・境界の観点が未解決のため、第 1 ゲートの再確認は Q-012 の回答の後 |
| 2026-12-20 18:29 | 版 4 の回答の確認と第 1 ゲートの再通過 (検討用 Markdown の版 5) | [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) は A (推奨) で、補足はなし。新しい案件名を「cplat の資格の API の公開面の整理」とし、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) も解決済み (LADR-007)。4 文書の H1 を改めた。6 観点がすべて確認済みで、簡易 ADR の各決定が回答と一致するため、第 1 ゲートを再通過 (合意版は版 5) |
| 2026-12-20 18:29 | 最終仕様の確定と第 2 ゲートの提示 | `261220-cplat-account-pam-verification-design.md` の H1 と、実装の順序 (IPC のテストの補完、fork の契約、この案件、接続相手のアカウントの案件) を反映 (LADR-006、LADR-007)。第 2 ゲートの承認待ち |
| 2026-12-20 18:39 | 第 2 ゲートの通過 | ユーザーが対話で最終仕様を承認 (「3 つの最終仕様を承認」)。作業 4 は先行案件の完了を待って着手する |
| 2026-12-21 02:38 | 作業 4 の開始と 4.1 の完了 | 先行 2 案件 (IPC のテストの補完、fork の契約) が第 3 ゲートの前までの作業を終えたため、作業 4 に着手した。4.2 以降は、cplat の作業ツリーにある別の案件 (テスト配置の例外、Q-020 の回答待ち) の未コミットの mock_cplat.h の変更がコミットされてから行う (同じファイルを変更するため) |
| 2026-12-21 07:44 | 4.2 の着手の時期の見直し | テスト配置の例外の mock_cplat.h の変更は cplat 90dc356d でコミットされた。一方、porter の再編成の実装 (agy) が cplat のライブラリとヘッダーに依存して porter のビルドとテストを動かしている。4.2 は cplat の公開ヘッダーと mock_cplat.h を変え、cplat と mock_cplat の作り直しを伴うため、並行させると porter の成果物が壊れる。agy の作業の完了後に 4.2 に着手する |
| 2026-12-21 13:30 | 4.2 の着手 | porter の再編成のローカルのビルドと回帰が終わり、cplat を作り直しても porter のビルドと競合しなくなったため着手した。4.2〜4.4 と Linux の局所確認を agy (gemini-helium-high、権限の確認を省く起動) に委譲した |
| 2026-12-21 15:12 | 4.2〜4.4 の完了と Linux の局所確認 | agy が公開ヘッダー、両 OS の実装、mock_cplat、exportTest、単体テスト、機能仕様と手順書を変えた。Linux の 6 ディレクトリが成功した (accountTokenLinuxTest 23 件、sessionLinuxTest 30 件、processTest 77 件、exportTest 2 件。内容のある .warn なし)。変更した条件は gcov で真偽の両方を通った。旧名の参照は app/ に 0 件。Windows の確認のため、CI を起動せずにコミットした (cplat 43353f97)。CI は porter の CI の完了後に起動する |
| 2026-12-21 15:58 | Windows の局所確認の 1 回目と修正 | Windows 側のセッションの確認で、prod/libsrc/cplat、mock_cplat、accountTokenWindowsTest (27 件)、exportTest (2 件、エクスポート 691 件が期待表と一致) は成功した。Windows だけでコンパイルするテストに 2 か所の取り残しがあった (sessionWindowsTest の 1 件が旧の open_user を呼んでいた、processTest が cplat_error_get_last() を旧の形で呼んでいてコンパイル エラー)。2 か所を直して push し (cplat 916d26e9)、2 ディレクトリの再実行を依頼した |
| 2026-12-21 16:10 | Windows の局所確認の完了 | 修正後の再実行で、sessionWindowsTest (49 件、session_windows.c の行網羅 95%) と processTest (64 件、CredentialStart* の 4 件を含む。process.c の行網羅 84%) が成功した。内容のある .warn なし。Windows/MSVC の 6 ディレクトリがすべて成功した。CI は porter の CI の完了後に起動する |
| 2026-12-21 16:41 | CI の起動 | porter の CI の完了後に、porter の Doxygen の修正とまとめて CI を起動した (結果は次の行に記録する) |
| 2026-12-21 23:00 | CI の成功 | CI (実行 50753398002) が成功した。docs-warns の `@ref` の警告 1 件を直した (app/cplat a2a19800、ルート 2f1c2bff)。受入条件の確認に進む |
| 2026-12-21 23:01 | 受入条件の確認と整理 | 受入条件に適合し、簡易 ADR の 7 件が解決済みの Q と一致することを確かめた。残課題一覧を整理済みにした (BL-001 の 1 件)。対策元の BL-001 は「対策不要」のまま。第 3 ゲートは、ほかの案件と合わせて提示する |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
