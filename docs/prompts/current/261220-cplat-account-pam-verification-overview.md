<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-20 12:18:13 JST
最終更新エージェント: claude code (Opus)
稼働 OS: Linux (WSL)
上流文書: `261130-cplat-account-session-backlog.md` (BL-001)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (案件 P13)。いずれも削除されている場合があります。
下流文書: `261220-cplat-account-pam-verification-discussion.md`、`261220-cplat-account-pam-verification-lightadr.md`、`261220-cplat-account-pam-verification-design.md`、`261220-cplat-account-pam-verification-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat の PAM によるパスワードの検証 全体管理

## 案件の識別

検討 ID: 261220-cplat-account-pam-verification

作成日: 2026-12-20

検討用 Markdown の版: 1

状態: 検討中

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- 🔁️ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (BL-001、推進計画の P13、Linux と Windows の現行の実装、testfw の mock の前例、CI のコンテナーの定義、調査役 (Fable) による独立の調査)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元) から [Q-022](261220-cplat-account-pam-verification-discussion.md#q-022-サービスの設定ファイルがない場合の事前の確認)) の作成
    - 🔁️ 1.3. ユーザー回答の受付と記録 ← **CURRENT**
    - ⏸️ 1.4. 回答検証、簡易 ADR (`261220-cplat-account-pam-verification-lightadr.md`) 反映、WBS 見直し
- ⏸️ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ⏸️ 2.1. 全論点の未解決事項・質問の解消確認
    - ⏸️ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ⏸️ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ⏸️ 3.1. 最終仕様 (`261220-cplat-account-pam-verification-design.md`) の作成
    - ⏸️ 3.2. 受入条件と整合性の確認
    - ⏸️ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ⏸️ 4. 承認された最終仕様に従った作業の実施 (testfw の変更は、案件 `261217-testfw-mock-teardown-race` の第 3 ゲートの承認の後に行います)
    - ⏸️ 4.1. 先行案件 `261217-testfw-mock-teardown-race` の完了の確認 (`framework/testfw/docs/prompts/current/261217-testfw-mock-teardown-race-overview.md` の作業 WBS の 5.2 が ✅ であること、`TESTFW_MOCK_ACQUIRE` のガードの形が正本 `framework/testfw/docs/how-to-mock.md` にあること)
    - ⏸️ 4.2. 開発の環境と CI のコンテナーへの `pam-devel` の導入 ([Q-017](261220-cplat-account-pam-verification-discussion.md#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入) で確定。`/home/user/oracle-linux-container/src/Dockerfile` のパッケージの一覧と、いまの WSL)
    - ⏸️ 4.3. testfw の PAM の mock の追加 ([Q-018](261220-cplat-account-pam-verification-discussion.md#q-018-testfw-の-pam-の-mock-の構成) で確定。`framework/testfw/include/mock_pam.h`、`framework/testfw/include_override/security/pam_appl.h`、`framework/testfw/libsrc/mock_pam/` の `makepart.mk`、`mock_pam.cc` と各関数の実装、`framework/testfw/docs/how-to-mock.md` の参照例)
    - ⏸️ 4.4. 公開ヘッダーの更新 (`app/cplat/prod/include/cplat/account/account_token.h`、`app/cplat/prod/include/cplat/runtime/process.h` の CREDENTIAL の行、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加) で追加する場合の `app/cplat/prod/include/cplat/base/error.h`)
    - ⏸️ 4.5. 実装の更新 (`app/cplat/prod/libsrc/cplat/account/account_token_linux.c` の PAM による検証と会話関数、`app/cplat/prod/libsrc/cplat/runtime/process.c` の Linux の CREDENTIAL の経路、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加) で追加する場合の `app/cplat/prod/libsrc/cplat/base/error.c`、`app/cplat/prod/libsrc/cplat/makepart.mk` の `LIBS += pam` と開発パッケージの検出)
    - ⏸️ 4.6. 単体テストと mock の更新 (`app/cplat/test/src/libcplatTest/account/accountTokenLinuxTest/accountTokenLinuxTest.cc` と `makepart.mk`、`app/cplat/test/src/libcplatTest/runtime/processTest/` の CREDENTIAL のテスト、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加) で追加する場合の詳細エラーのテスト。`mock_cplat` と `exportTest.cc` は公開関数を増やさない限り変更なし)
    - ⏸️ 4.7. 正本ドキュメントとコード コメントへの永続的知見の反映 (`app/cplat/docs/functional-spec/account.md` の FUNC-004 と表と適用範囲外、`app/cplat/docs/api-cheatsheet.md` の 1174 行目と 1188 行目付近、`app/cplat/docs/link-policy.md`、`app/cplat/docs/prerequisites.md` の開発パッケージと `/etc/pam.d/cplat` の置き方)
    - ⏸️ 4.8. 局所ビルドとテスト (`app/cplat/prod/libsrc/cplat`、`framework/testfw/libsrc/mock_pam`、`app/cplat/test/src/libcplatTest/account/accountTokenLinuxTest`、`app/cplat/test/src/libcplatTest/runtime/processTest` の `make` と `make test`、`.warn` の確認、Windows 側のビルドへの影響がないことの確認)、変更した Markdown への `text_style_jp.py`
    - ⏸️ 4.9. 実際の PAM での手動の検証 ([Q-019](261220-cplat-account-pam-verification-discussion.md#q-019-受入確認の方法) で A の場合。`app/cplat/docs/account-session-manual-verification.md` への手順の追加と WSL での実施。OS の設定の変更はユーザーの許可の後)
    - ⏸️ 4.10. 受入条件への適合確認
    - ⏸️ 4.11. 簡易 ADR (`261220-cplat-account-pam-verification-lightadr.md`) の最終確認
    - ⏸️ 4.12. 残課題一覧 (`261220-cplat-account-pam-verification-backlog.md`) の再構築と整理、対策元 `261130-cplat-account-session-backlog.md` の BL-001 の最終状態の確認
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat` の Linux のアカウントのトークンの取得 (`prod/include/cplat/account/account_token.h`、`prod/libsrc/cplat/account/account_token_linux.c`)、Linux の資格情報を指定する起動 (`prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c`)、必要に応じて詳細エラー (`prod/include/cplat/base/error.h`、`prod/libsrc/cplat/base/error.c`)、ビルドの設定 (`prod/libsrc/cplat/makepart.mk`)、testfw の PAM の mock (`framework/testfw`)、cplat の正本文書と単体テストです。CI のコンテナーの定義 (`/home/user/oracle-linux-container/src/Dockerfile`) は、[Q-017](261220-cplat-account-pam-verification-discussion.md#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入) の回答により対象に加えます。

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
- 調査役 (Fable、読み取り専用) の独立の調査 (2026-12-20): Linux-PAM の上流のソースと man ページ、yum.oracle.com、cwrap の pam_wrapper、PostgreSQL と util-linux の事例。見立ての違いは [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-pam-のサービス名の決め方)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応) の Context に両論で記載

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 未解決 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元)、[Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-pam-で提供する公開関数の範囲) |
| 範囲・境界 | 未解決 | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-pam-で提供する公開関数の範囲)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-cplat_session_token_logon-の扱い)、[Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-pam-の呼び出しの段階)、[Q-017](261220-cplat-account-pam-verification-discussion.md#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入) |
| 入力・根拠 | 未解決 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元)、[Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-pam-のサービス名の決め方)、[Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-名前の書式の扱い)、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-トークンに格納するユーザーの決め方) |
| 整合性・依存関係 | 未解決 | [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応)、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加)、[Q-013](261220-cplat-account-pam-verification-discussion.md#q-013-スレッド-セーフの契約)、[Q-015](261220-cplat-account-pam-verification-discussion.md#q-015-libpam-のリンク方式)、[Q-016](261220-cplat-account-pam-verification-discussion.md#q-016-ビルド時の開発パッケージの検出)、[Q-018](261220-cplat-account-pam-verification-discussion.md#q-018-testfw-の-pam-の-mock-の構成)、[Q-020](261220-cplat-account-pam-verification-discussion.md#q-020-機能仕様の要件-func-004-の-uuid-の扱い) |
| 実現性・例外 | 未解決 | [Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-パスワードの渡し方)、[Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-会話関数が想定外の問い合わせを受けた場合)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-root-以外からの呼び出しの扱い)、[Q-014](261220-cplat-account-pam-verification-discussion.md#q-014-失敗時の遅延の扱い)、[Q-021](261220-cplat-account-pam-verification-discussion.md#q-021-空のパスワードの扱い)、[Q-022](261220-cplat-account-pam-verification-discussion.md#q-022-サービスの設定ファイルがない場合の事前の確認) |
| 受入条件・検証 | 未解決 | [Q-019](261220-cplat-account-pam-verification-discussion.md#q-019-受入確認の方法) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元) | 利用の要求と想定する呼び出し元 | 未回答 | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-pam-で提供する公開関数の範囲)、[Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-root-以外からの呼び出しの扱い) | 未反映 |
| [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-pam-で提供する公開関数の範囲) | PAM で提供する公開関数の範囲 | 未回答 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元)、[Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-cplat_session_token_logon-の扱い) | 未反映 |
| [Q-003](261220-cplat-account-pam-verification-discussion.md#q-003-cplat_session_token_logon-の扱い) | cplat_session_token_logon の扱い | 未回答 | [Q-002](261220-cplat-account-pam-verification-discussion.md#q-002-pam-で提供する公開関数の範囲) | 未反映 |
| [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-pam-の呼び出しの段階) | PAM の呼び出しの段階 | 未回答 | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-pam-のサービス名の決め方)、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-トークンに格納するユーザーの決め方)、[Q-021](261220-cplat-account-pam-verification-discussion.md#q-021-空のパスワードの扱い) | 未反映 |
| [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-pam-のサービス名の決め方) | PAM のサービス名の決め方 | 未回答 | [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-pam-の呼び出しの段階)、[Q-019](261220-cplat-account-pam-verification-discussion.md#q-019-受入確認の方法)、[Q-022](261220-cplat-account-pam-verification-discussion.md#q-022-サービスの設定ファイルがない場合の事前の確認) | 未反映 |
| [Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-パスワードの渡し方) | パスワードの渡し方 | 未回答 | [Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-会話関数が想定外の問い合わせを受けた場合) | 未反映 |
| [Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-会話関数が想定外の問い合わせを受けた場合) | 会話関数が想定外の問い合わせを受けた場合 | 未回答 | [Q-006](261220-cplat-account-pam-verification-discussion.md#q-006-パスワードの渡し方)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応) | 未反映 |
| [Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-名前の書式の扱い) | 名前の書式の扱い | 未回答 | [Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-トークンに格納するユーザーの決め方) | 未反映 |
| [Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-トークンに格納するユーザーの決め方) | トークンに格納するユーザーの決め方 | 未回答 | [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-pam-の呼び出しの段階)、[Q-008](261220-cplat-account-pam-verification-discussion.md#q-008-名前の書式の扱い) | 未反映 |
| [Q-010](261220-cplat-account-pam-verification-discussion.md#q-010-root-以外からの呼び出しの扱い) | root 以外からの呼び出しの扱い | 未回答 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応) | 未反映 |
| [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応) | PAM の結果と cplat の結果コードの対応 | 未回答 | [Q-007](261220-cplat-account-pam-verification-discussion.md#q-007-会話関数が想定外の問い合わせを受けた場合)、[Q-009](261220-cplat-account-pam-verification-discussion.md#q-009-トークンに格納するユーザーの決め方)、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加) | 未反映 |
| [Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加) | 詳細エラーへの PAM のドメインの追加 | 未回答 | [Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応) | 未反映 |
| [Q-013](261220-cplat-account-pam-verification-discussion.md#q-013-スレッド-セーフの契約) | スレッド セーフの契約 | 未回答 | [Q-014](261220-cplat-account-pam-verification-discussion.md#q-014-失敗時の遅延の扱い) | 未反映 |
| [Q-014](261220-cplat-account-pam-verification-discussion.md#q-014-失敗時の遅延の扱い) | 失敗時の遅延の扱い | 未回答 | [Q-013](261220-cplat-account-pam-verification-discussion.md#q-013-スレッド-セーフの契約) | 未反映 |
| [Q-015](261220-cplat-account-pam-verification-discussion.md#q-015-libpam-のリンク方式) | libpam のリンク方式 | 未回答 | [Q-016](261220-cplat-account-pam-verification-discussion.md#q-016-ビルド時の開発パッケージの検出)、[Q-018](261220-cplat-account-pam-verification-discussion.md#q-018-testfw-の-pam-の-mock-の構成) | 未反映 |
| [Q-016](261220-cplat-account-pam-verification-discussion.md#q-016-ビルド時の開発パッケージの検出) | ビルド時の開発パッケージの検出 | 未回答 | [Q-015](261220-cplat-account-pam-verification-discussion.md#q-015-libpam-のリンク方式)、[Q-017](261220-cplat-account-pam-verification-discussion.md#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入) | 未反映 |
| [Q-017](261220-cplat-account-pam-verification-discussion.md#q-017-ci-コンテナーと-wsl-への-pam-devel-の導入) | CI コンテナーと WSL への pam-devel の導入 | 未回答 | [Q-016](261220-cplat-account-pam-verification-discussion.md#q-016-ビルド時の開発パッケージの検出) | 未反映 |
| [Q-018](261220-cplat-account-pam-verification-discussion.md#q-018-testfw-の-pam-の-mock-の構成) | testfw の PAM の mock の構成 | 未回答 | [Q-015](261220-cplat-account-pam-verification-discussion.md#q-015-libpam-のリンク方式)、[Q-019](261220-cplat-account-pam-verification-discussion.md#q-019-受入確認の方法) | 未反映 |
| [Q-019](261220-cplat-account-pam-verification-discussion.md#q-019-受入確認の方法) | 受入確認の方法 | 未回答 | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-pam-のサービス名の決め方)、[Q-018](261220-cplat-account-pam-verification-discussion.md#q-018-testfw-の-pam-の-mock-の構成) | 未反映 |
| [Q-020](261220-cplat-account-pam-verification-discussion.md#q-020-機能仕様の要件-func-004-の-uuid-の扱い) | 機能仕様の要件 FUNC-004 の UUID の扱い | 未回答 | なし | 未反映 |
| [Q-021](261220-cplat-account-pam-verification-discussion.md#q-021-空のパスワードの扱い) | 空のパスワードの扱い | 未回答 | [Q-004](261220-cplat-account-pam-verification-discussion.md#q-004-pam-の呼び出しの段階)、[Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-pam-の結果と-cplat-の結果コードの対応) | 未反映 |
| [Q-022](261220-cplat-account-pam-verification-discussion.md#q-022-サービスの設定ファイルがない場合の事前の確認) | サービスの設定ファイルがない場合の事前の確認 | 未回答 | [Q-005](261220-cplat-account-pam-verification-discussion.md#q-005-pam-のサービス名の決め方)、[Q-012](261220-cplat-account-pam-verification-discussion.md#q-012-詳細エラーへの-pam-のドメインの追加) | 未反映 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-account-pam-verification-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 未確定

最終仕様の合意版 (第 2 ゲート): 未承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 12:11 | 案件の開始 | BL-001 の対策の案件を開始し、現行のソース、規範、推進計画、先行案件、CI のコンテナーの定義を照合 |
| 2026-12-20 12:18 | 検討用 Markdown の版 1 の作成 | [Q-001](261220-cplat-account-pam-verification-discussion.md#q-001-利用の要求と想定する呼び出し元) から [Q-022](261220-cplat-account-pam-verification-discussion.md#q-022-サービスの設定ファイルがない場合の事前の確認) を記載 |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
