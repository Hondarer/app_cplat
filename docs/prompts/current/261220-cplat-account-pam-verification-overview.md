<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-20 18:00:05 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261130-cplat-account-session-backlog.md` (BL-001)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (案件 P13)。いずれも削除されている場合があります。
下流文書: `261220-cplat-account-pam-verification-discussion.md`、`261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat の PAM によるパスワードの検証 全体管理

## 案件の識別

検討 ID: 261220-cplat-account-pam-verification

作成日: 2026-12-20

検討用 Markdown の版: 4

状態: 検討中

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- 🔁️ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (BL-001、推進計画の P13、Linux と Windows の現行の実装、testfw の mock の前例、CI のコンテナーの定義、調査役 (Fable) による独立の調査)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) から [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録
    - ✅ 1.4. 回答検証、簡易 ADR (`261220-cplat-account-pam-verification-lightadr.md`) 反映、WBS 見直し
    - ✅ 1.5. 版 3: 最終仕様の点検で見つかった追加の確認 ([Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序)) の追記と回答の受付
    - 🔁️ 1.6. 版 4: 新しい案件名の確認 ([Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名)) の追記と回答の受付 ← **CURRENT**
- 🔁️ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
    - ✅ 2.3. 版 3 の回答の検証と簡易 ADR への反映 ([Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序))。Q-010 と Q-011 は解決済み (LADR-003、LADR-006)、Q-009 は新しい案件名が未指定のため未解決 (LADR-007、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) を追加)
    - ⏸️ 2.4. 版 4 の回答の検証、簡易 ADR (LADR-007) への反映と、第 1 ゲートの再確認 ([Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名))
- 🔁️ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - 🔁️ 3.1. 最終仕様 (`261220-cplat-account-pam-verification-design.md`) の作成 (作成済み。第 1 ゲートの再通過の後に、H1 の案件名 ([Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名)) と実装の順序 (LADR-006) を反映)
    - ⏸️ 3.2. 受入条件と整合性の確認
    - ⏸️ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ⏸️ 4. 承認された最終仕様に従った作業の実施 (具体的な対象は [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) の回答で決まるため、1.4 で見直します)
    - ⏸️ 4.1. 資格の API の公開面の整理 (共通のヘッダーと Windows 専用のヘッダー、実装、mock、テスト。対象は 1.4 で確定)
    - ⏸️ 4.2. 正本ドキュメントとコード コメントへの永続的知見の反映 (`app/cplat/docs/functional-spec/account.md`、`app/cplat/docs/api-cheatsheet.md` ほか。対象は 1.4 で確定)
    - ⏸️ 4.3. 局所ビルドとテスト (変更を含む最も狭いディレクトリ。Windows 側のセッションでの確認を含む。対象は 1.4 で確定)
    - ⏸️ 4.4. 受入条件への適合確認
    - ⏸️ 4.5. 簡易 ADR (`261220-cplat-account-pam-verification-lightadr.md`) の最終確認
    - ⏸️ 4.6. 残課題一覧 (`261220-cplat-account-pam-verification-backlog.md`) の再構築と整理、対策元 `261130-cplat-account-session-backlog.md` の BL-001 の最終状態の確認
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の資格 (アカウントのトークン、セッションのトークン、起動ユーザーの指定) の公開 API の形。具体的なファイルは [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) の回答で決まります

今回の対象範囲: 対策元の BL-001 (Linux での PAM によるパスワードの検証) の前提の確認と、検討用 Markdown の版 1 の提示までです。  
testfw の変更は、案件 `261217-testfw-mock-teardown-race` (第 3 ゲートの承認待ち) の完了の後に行う前提です。  
今回の段階では、ソース コード、正本文書、テスト、対策元の `backlog.md` のいずれも変更しません。

書き込み可能な検討文書: この文書と `261220-cplat-account-pam-verification-discussion.md` です。  
今回の依頼の制約により、対策元の `backlog.md` (案件の開始時の状態の更新を含む) と簡易 ADR は、この段階では作成も変更もしません。対策元の BL-001 の状態の更新は、次の更新の機会に行います。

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
| 範囲・境界 | 未解決 | [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) (新しい案件名)、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) (案件名と H1)、[Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-windows-だけの資格の機能の扱い)、[Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-セッションのトークンの昇格の指定) |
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
| [Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) | 案件名と H1 の扱い | 未解決 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形)、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) | [LADR-007](261220-cplat-account-pam-verification-lightadr.md#ladr-007-案件名と-h1) |
| [Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い) | 資格情報による起動でのシェルへの回送の扱い | 解決済み | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) | [LADR-003](261220-cplat-account-pam-verification-lightadr.md#ladr-003-起動ユーザーの指定の形) |
| [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) | fork の契約の案件との実装の順序 | 解決済み | `261220-cplat-account-of-peer-and-owner-security-discussion.md` の Q-016、`261220-cplat-fork-child-contract-design.md` | [LADR-006](261220-cplat-account-pam-verification-lightadr.md#ladr-006-fork-の契約の案件との実装の順序) |
| [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) | 最終像に合わせた新しい案件名 | 未回答 | [Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) | 未定 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-account-pam-verification-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 2 (2026-12-20 14:23)。版 4 の [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) の回答の後に再確認

最終仕様の合意版 (第 2 ゲート): 未承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 12:11 | 案件の開始 | BL-001 の対策の案件を開始し、現行のソース、規範、推進計画、先行案件、CI のコンテナーの定義を照合 |
| 2026-12-20 12:18 | 検討用 Markdown の版 1 の作成 | Q-001 から Q-022 (作り直す前の版) を記載 |
| 2026-12-20 12:34 | 検討用 Markdown の作り直し (完全未回答のため同じ版で直接見直し) | 対話の指示 (局所対策に偏らず、問題の本質と、パッケージとしての簡素な形と各 app の結合を優先) により、Q を [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-資格の-api-のパッケージとしての形) から [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-受入確認の方法) の 8 問に作り直した。PAM を導入せず、Windows だけの資格の機能を Windows 専用ヘッダーへ分ける案を推奨。作業 WBS のフェーズ 4 を、回答待ちの形へ簡略化 |
| 2026-12-20 14:23 | 回答の確認と第 1 ゲートの通過 | 全問に回答があり、補足はなし。全問を解決済みとし、簡易 ADR に記録。6 観点がすべて確認済みのため第 1 ゲートを通過 (合意版は版 2)。最終仕様の作成を委譲 |
| 2026-12-20 17:41 | 第 1 ゲート後の追加確認 (検討用 Markdown の版 3) | 最終仕様の点検で、案件名と決定の食い違い、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-資格情報による起動の-windows-専用の関数の形) の Context と実装の食い違い (シェルへの回送)、fork の契約の案件との実装の順序の未決が分かったため、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) を追記。範囲・境界と整合性・依存関係の観点を未解決に戻した。回答の後に最終仕様を更新し、第 2 ゲートへ進む |
| 2026-12-20 18:00 | 版 3 の回答の確認と追加確認 (検討用 Markdown の版 4) | [Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-資格情報による起動でのシェルへの回送の扱い) と [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) は A (推奨) で解決済み (LADR-003、LADR-006)。[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-案件名と-h1-の扱い) は B (推奨ではない) で、補足は案件名を最終像に追従させる趣旨。新しい案件名の指定がないため [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-最終像に合わせた新しい案件名) を追記し、Q-009 は未解決のまま。範囲・境界の観点が未解決のため、第 1 ゲートの再確認は Q-012 の回答の後 |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
