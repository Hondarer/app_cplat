<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `../../../../porter/docs/prompts/current/261219-porter-test-layout-backlog.md` (削除あり)
下流文書: `261220-cplat-test-placement-exceptions-discussion.md`、`261220-cplat-test-placement-exceptions-lightadr.md`、`261220-cplat-test-placement-exceptions-design.md`、`261220-cplat-test-placement-exceptions-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261220 cplat テスト配置の例外解消 全体管理

## 案件の識別

検討 ID: 261220-cplat-test-placement-exceptions

作成日: 2026-12-20

検討用 Markdown の版: 11

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. BL-001、BL-002 の現行ソースと既存の計測結果の確認
    - ✅ 1.2. 版 1 の確認項目 ([Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所) から [Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲)) の作成と書式の確認
    - ✅ 1.3. 版 1 のユーザー回答の受付と記録 (Q-001 と Q-002 を記録。Q-003 から Q-014 は回答待ち)
    - ✅ 1.5. 版 2 の追加質問 ([Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法)。Q-002 の補足の方針の掘り下げ) の作成
    - ✅ 1.6. 版 3 の回答の記録と版 4 の追加質問 ([Q-016](261220-cplat-test-placement-exceptions-discussion.md#q-016-端末の内部関数を置き換える手段)。Q-007 と Q-015 の手段の統一)
    - ✅ 1.4. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261220-cplat-test-placement-exceptions-design.md`) の作成 (agy の gemini-helium-medium が下書きを作成。Q-017 と Q-018 の回答を受けて grok が手直し)
    - ✅ 3.2. 受入条件と整合性の確認
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. 変更前の `results.md`、`*.c.gcov.md`、スイート名とケース名の記録 (4.1 から 4.12 を agy の gemini-helium-high に委譲。cplat d5a425ba でコミット)
    - ✅ 4.2. `crt/fileTest/makepart.mk`、`fileTest.cc`、`fileFailureInjectionTest.cc` の取得と比較の確認の切り分け
    - ✅ 4.3. `crt/pathIdentityTest/makepart.mk`、`pathIdentityTest.cc` の Windows の照会と後始末の分離
    - ✅ 4.4. `crt/fileIdTest/makepart.mk` と `fileIdTest.cc` の直接試験の照合と補足、必要時の `crt/support/fileIdFake.c`、`crt/fileIdTestSupport.h` の作成
    - ✅ 4.5. `prompt/pinnedPromptTest/makepart.mk`、`promptPlatformFake.c`、`pinned_prompt.inject.c`、`pinned_prompt.inject.h` の端末依存の切り分け
    - ✅ 4.6. `pinnedPromptTest.cc`、`pinnedPromptCoverageTest.cc`、`pinnedPromptFailureTest.cc` の確認の分割
    - ✅ 4.7. `pinnedPromptTestSupport.h`、`pinnedPromptResizeTest.cc`、`pinnedPromptCompletionKeysTest.cc`、`pinnedPromptCompletionWidthTest.cc` の入力と寸法の設定の照合
    - ✅ 4.8. `prompt/promptPlatformTest/promptPlatformTest.cc` と `makepart.mk` の端末判定と寸法補正の確認
    - ✅ 4.9. `prompt/promptLinuxTest/` の `promptLinuxTest.cc`、`promptLinuxFailureTest.cc`、`prompt_linux.inject.c`、`prompt_linux.inject.h`、`makepart.mk` の通知と入力停止の確認
    - ✅ 4.10. `prompt/promptWindowsTest/` の `promptWindowsTest.cc`、`promptWindowsFailureTest.cc`、`prompt_windows.inject.c`、`prompt_windows.inject.h`、`makepart.mk` のコンソール操作の確認
    - ✅ 4.11. 各 `makepart.mk` と補助コードへの理由の記録、`how-to-test.md` への反映要否の照合
    - ✅ 4.12. 実行許可後の変更先ごとの局所ビルドとテスト、`.warn` と両 OS の結果の確認 (Linux: 8 ディレクトリとも make test の rc=0。Windows: 8 ディレクトリとも成功、警告 0。Windows では TEST_SRCS から外した古い `file_id.c` の複製が make clean で消えず pathIdentityTest が 17/20 になったため、複製を消して再実行した)
    - ✅ 4.13. `results.md` と `*.c.gcov.md` の比較、`makepart.mk` の重複と本番ソースの取り込みの走査、受入条件との照合 (Q-019 と Q-020 は A で解決。5 つの正規表現の内部関数を extern "C" にし、CI の実行 50685862346 で Windows の cplat のテストを含む全ジョブが成功、警告のアーティファクトなし)
    - ✅ 4.14. 簡易 ADR (`lightadr.md`) の最終確認 (LADR-009 の源泉に Q-020 を加え、最終更新日を直した)
    - ✅ 4.15. 残課題一覧 (`backlog.md`) の再構築と整理、BL-001 と BL-002 の最終状態の確認 (当該の BL-001 は 1 件のまま整理済み。対策元の porter の BL-001 と BL-002 は対応済み)

- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (全案件の完了時にまとめて提示する)
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: `app/cplat/test/src/libcplatTest/` 配下のファイル識別子と固定表示プロンプトの単体テスト、補助実装、差し込み、ビルド設定です。  
WBS の 4.2〜4.10 はこのディレクトリを起点とする候補です。  
ファイル名だけの項目は直前の対象ディレクトリに属します。

今回の対象範囲: BL-001 の `file_id.c` の重複指定と BL-002 の本番ソースの直接取り込み、関数の改名について、現状と対策案を整理します。  
今回の依頼は版 1 の提示までです。  
第 1 ゲート以降の作業や候補ファイルの変更は未承認です。

書き込み可能な検討文書: この文書と `261220-cplat-test-placement-exceptions-discussion.md` のみです。  
ユーザーの指示により、対策元への開始、方針、対処結果、最終状態の追記は行いません。  
Git の書き込み、ビルド、テストも行いません。

参照資料と版: 2026-12-20 の作業ツリーを参照しました。  
コミット ID は照合用です。  
既存の計測結果は今回の実行結果ではありません。

- porter (`85e7479`) の残課題一覧 (2026-12-20 05:10:00 JST、随時追記中) の BL-001、BL-002 と [承認済み最終仕様](../../../../porter/docs/prompts/current/261219-porter-test-layout-design.md#各テストを試験対象のソースのディレクトリに置く) (2026-12-19 22:23:34 JST) の配置原則、T-01、T-02、受入条件
- testfw (`b941939`) の [主な確認点に基づく配置](../../../../../framework/testfw/docs/how-to-test.md#主な確認点に基づいて単体テストの配置先を決める)、依存実装、共有、差し込み、統合テストの規則
- cplat (`11b9808b`) の `prod/libsrc/cplat/{crt,prompt}/`、WBS の対象、`results/all_tests/`、`net/socketWatchTest/makepart.mk`、`net/socketTestSupport.h`、`clock/clockLocalRulesTest/makepart.mk`、`prompt/promptTest/promptPlatformFake.cc`
- ワークスペース (`b897edd0`) の [共通コーディング規範](../../../../general/docs/coding-guideline.md)、`agree-before-implement` の手順とテンプレート、docsfw (`368fc9e`) の [文章規範](../../../../../framework/docsfw/docs/japanese-technical-writing-guideline.md)

## 観点別の確認

Table: テスト配置の前提と未解決の判断

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 依頼と先行仕様の配置原則。cplat の保守担当者が試験対象ごとに確認内容と計測結果を追えるようにする |
| 範囲・境界 | 確認済み | 共有、統合試験、正本、本番側への影響 [Q-005](261220-cplat-test-placement-exceptions-discussion.md#q-005-識別子の代替実装の共有)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲)、[Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験)、[Q-013](261220-cplat-test-placement-exceptions-discussion.md#q-013-配置理由の記録先)、[Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) |
| 入力・根拠 | 確認済み | 3 か所の指定、既存の Linux 計測、端末処理の取り込みを照合 [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所)、[Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲) |
| 整合性・依存関係 | 確認済み | override が効く範囲と主な確認点 [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会)、[Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け)、[Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作) |
| 実現性・例外 | 確認済み | 疑似値の隔離、実 FD の待ち解除、定義の衝突 [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験)、[Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) |
| 受入条件・検証 | 確認済み | 確認内容、実行行、両 OS、走査範囲 [Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準)、[Q-011](261220-cplat-test-placement-exceptions-discussion.md#q-011-両-os-の受入確認)、[Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲) |

## 質問一覧

Table: 版 1 の質問と関連する判断

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所) | ファイル識別子の試験場所 | 解決済み | [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会)、[Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験) | LADR-001 |
| [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験) | 疑似 FD を使う取得試験 | 解決済み | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所)、[Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会)、[Q-005](261220-cplat-test-placement-exceptions-discussion.md#q-005-識別子の代替実装の共有)、[Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) | LADR-002 |
| [Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会) | Windows のパス照会 | 解決済み | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所)、[Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-005](261220-cplat-test-placement-exceptions-discussion.md#q-005-識別子の代替実装の共有)、[Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) | LADR-003 |
| [Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験) | 識別子の補足試験 | 解決済み | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所)、[Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) | LADR-003 |
| [Q-005](261220-cplat-test-placement-exceptions-discussion.md#q-005-識別子の代替実装の共有) | 識別子の代替実装の共有 | 取り下げ | [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会) | なし (Q-015 の決定で不要) |
| [Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け) | 端末処理の直接試験の振り分け | 解決済み | [Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲)、[Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作)、[Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験)、[Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) | LADR-004 |
| [Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲) | 端末の代替実装の範囲 | 解決済み | [Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け)、[Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作)、[Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験)、[Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲)、[Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) | LADR-004 |
| [Q-008](261220-cplat-test-placement-exceptions-discussion.md#q-008-linux-の内部状態の操作) | Linux の内部状態の操作 | 解決済み | [Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲) | LADR-004 |
| [Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験) | 実際の入力待ちを解除する試験 | 解決済み | [Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲)、[Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) | LADR-004 |
| [Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) | 変更前後の比較基準 | 解決済み | [Q-004](261220-cplat-test-placement-exceptions-discussion.md#q-004-識別子の補足試験)、[Q-006](261220-cplat-test-placement-exceptions-discussion.md#q-006-端末処理の直接試験の振り分け)、[Q-009](261220-cplat-test-placement-exceptions-discussion.md#q-009-実際の入力待ちを解除する試験)、[Q-011](261220-cplat-test-placement-exceptions-discussion.md#q-011-両-os-の受入確認)、[Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲) | LADR-005 |
| [Q-011](261220-cplat-test-placement-exceptions-discussion.md#q-011-両-os-の受入確認) | 両 OS の受入確認 | 解決済み | [Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準) | LADR-005 |
| [Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲) | 配置規則の走査範囲 | 解決済み | [Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲)、[Q-010](261220-cplat-test-placement-exceptions-discussion.md#q-010-変更前後の比較基準)、[Q-013](261220-cplat-test-placement-exceptions-discussion.md#q-013-配置理由の記録先) | LADR-006 |
| [Q-013](261220-cplat-test-placement-exceptions-discussion.md#q-013-配置理由の記録先) | 配置理由の記録先 | 解決済み | [Q-012](261220-cplat-test-placement-exceptions-discussion.md#q-012-配置規則の走査範囲) | LADR-006 |
| [Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) | 本番コードの変更範囲 | 解決済み | [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲) | LADR-007 |
| [Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) | ファイル識別子の内部関数を mock にする方法 | 解決済み | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所)、[Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-005](261220-cplat-test-placement-exceptions-discussion.md#q-005-識別子の代替実装の共有)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲) | LADR-002 |
| [Q-016](261220-cplat-test-placement-exceptions-discussion.md#q-016-端末の内部関数を置き換える手段) | 端末の内部関数を置き換える手段 | 解決済み | [Q-002](261220-cplat-test-placement-exceptions-discussion.md#q-002-疑似-fd-を使う取得試験)、[Q-007](261220-cplat-test-placement-exceptions-discussion.md#q-007-端末の代替実装の範囲)、[Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) | LADR-004 |
| [Q-017](261220-cplat-test-placement-exceptions-discussion.md#q-017-端末の内部関数の宣言を-mock-から参照する方法) | 端末の内部関数の宣言を mock から参照する方法 | 解決済み | [Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲)、[Q-016](261220-cplat-test-placement-exceptions-discussion.md#q-016-端末の内部関数を置き換える手段) | LADR-004 |
| [Q-018](261220-cplat-test-placement-exceptions-discussion.md#q-018-パスの同一性のテストで識別子の比較を置き換える範囲) | パスの同一性のテストで識別子の比較を置き換える範囲 | 解決済み | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所)、[Q-003](261220-cplat-test-placement-exceptions-discussion.md#q-003-windows-のパス照会)、[Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) | LADR-003、LADR-008 |
| [Q-019](261220-cplat-test-placement-exceptions-discussion.md#q-019-正規表現のテストに残る改名の取り込みの扱い) | 正規表現のテストに残る改名の取り込みの扱い | 解決済み | 配置規則の全件走査の結果 | LADR-009 |
| [Q-020](261220-cplat-test-placement-exceptions-discussion.md#q-020-c-の内部関数の-mock-を-windows-で成り立たせる方法) | C++ の内部関数の mock を Windows で成り立たせる方法 | 解決済み | [Q-019](261220-cplat-test-placement-exceptions-discussion.md#q-019-正規表現のテストに残る改名の取り込みの扱い) | LADR-009 |

## 対象成果物と合意版

最終仕様の設計書: `261220-cplat-test-placement-exceptions-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 5 (2026-12-20 09:53。Q-005 の取り下げを除く全 Q が解決済みで、6 観点に根拠があり、lightadr.md の決定が各 Q の最終回答と一致することを確認)

最終仕様の合意版 (第 2 ゲート): 2026-12-20 11:40:27 JST 版 (Tetsuo Honda が 2026-12-20 11:46 に承認)

更新予定の成果物: `app/cplat/test/src/libcplatTest/` の crt、prompt、regex の各テスト ディレクトリ、`app/cplat/test/libsrc/mock_cplat/`、`app/cplat/test/include/mock_cplat.h`、`app/cplat/prod/include_internal/cplat/regex/regex_utf8.h` と `prod/libsrc/cplat/regex/` の 2 本 (最終仕様の「対象」の節と Q-019、Q-020 の回答による)

受入条件: 最終仕様の「受入条件と検証手順」の節のとおり

## 経緯

Table: 案件の開始と質問の提示

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-20 07:58 | 案件の開始 | BL-001 と BL-002 の調査を開始 |
| 2026-12-20 08:02 | 検討用 Markdown の版 1 の作成 | [Q-001](261220-cplat-test-placement-exceptions-discussion.md#q-001-ファイル識別子の試験場所) から [Q-014](261220-cplat-test-placement-exceptions-discussion.md#q-014-本番コードの変更範囲) を記載 |
| 2026-12-20 08:50 | 回答の記録と版 2 | Q-001 は A を選択しました (LADR-001)。Q-002 は C で、試験の対象の外は mock にする方針の深掘りを求める補足があったため、未解決とし、[Q-015](261220-cplat-test-placement-exceptions-discussion.md#q-015-ファイル識別子の内部関数を-mock-にする方法) を追加しました。Q-003 から Q-014 は回答待ちです |
| 2026-12-20 08:55 | 回答の記録と版 3 | Q-015 は推奨の A (mock_cplat に file_id.c の 2 つの内部関数の mock を足す) を選択し、Q-002 も解決済みにしました (LADR-002)。Q-005 は代わりの実装を共有する必要がなくなったため取り下げました。Q-003、Q-004、Q-006 から Q-014 は回答待ちです |
| 2026-12-20 09:38 | 回答の記録と版 4 | Q-003、Q-004、Q-006、Q-008 から Q-014 を記録しました (LADR-003 から LADR-007)。Q-014 は推奨と異なる B (内部の実装の分割も設計の候補に含める) です。Q-007 の A (代わりの実装) と Q-015 の A (mock_cplat の mock) で置き換えの手段が分かれたため、Q-007 を未解決とし、[Q-016](261220-cplat-test-placement-exceptions-discussion.md#q-016-端末の内部関数を置き換える手段) を追加しました |
| 2026-12-20 09:53 | 回答の記録と第 1 ゲートの自動通過 | Q-016 は推奨の B (端末の内部関数も mock_cplat の mock で置き換える) で、Q-007 も解決済みにしました (LADR-004)。残る懸念がないことを確かめ、版 5 を合意版としました |
| 2026-12-20 11:03 | 最終仕様の作成の中断と版 6 | 下書きの作成中に、決定から一意に決まらない 2 点 (端末の宣言の参照方法、パスの同一性のテストの Linux の比較) が見つかったため、Q-017 と Q-018 を追加しました。回答を受けて下書きを直します |
| 2026-12-20 11:32 | 回答の記録と版 7 | Q-017 と Q-018 は推奨の A です。Q-018 の補足で、可能な限り OS や言語の関数を mock にする方式が testfw の優先事項と示されたため、LADR-008 に記録しました。最終仕様の下書きの手直しを再開します |
| 2026-12-20 11:42 | 最終仕様の作成 | grok が手直しし、まとめ役が決定との一致を確かめました。補助手順のファイル名と mock が返す具体値は、テストの内部の実装として最終仕様に含めていません。第 2 ゲートの承認を依頼します |
| 2026-12-20 11:47 | 第 2 ゲートの承認と実装の委譲 | Tetsuo Honda が最終仕様を承認しました。4.1 から 4.12 を agy (gemini-helium-high) に委譲しました。共有の成果物 (cplat の prod、mock_cplat、公開と内部のヘッダー) の変更と make は、WSL の porter の回帰が終わってから始めます |
| 2026-12-20 18:29 | 局所検証の完了 | Linux と Windows で 8 ディレクトリの局所テストを確認 (4.12)。Windows で TEST_SRCS から外したソースの複製が make clean で残る問題を見つけ、残課題一覧の BL-001 に記録した |
| 2026-12-20 22:11 | CI の成功と受入条件の照合 | CI (ルート 7d67a80b) が成功し、警告のまとめの成果物はなかった (注釈は Pages の成果物の大きさの警告 1 件だけ)。変更前後の比較で、網羅率の低下はなかった。受入条件のうち、移動先との対応表と、改名の取り込み 0 件の 2 つが未達。後者は既存の別件のため Q-019 で範囲を確認する |
| 2026-12-20 22:22 | 回答の反映と検討用 Markdown の版 9 | Q-019 は A (この案件で直す)。LADR-009 に記録し、4.13 を再開した |
| 2026-12-21 00:00 | 4.13 の停止と検討用 Markdown の版 10 | agy が正規表現のテストの改名の取り込みを mock_cplat の mock に置き換え、Linux で成功した (regexTest 48 件、regexUtf8Test 13 件、promptLinuxTest 28 件、警告 0 件)。Windows で差し替わらない見込みのため Q-020 を追加した |
| 2026-12-21 06:23 | 回答の反映と検討用 Markdown の版 11 | 対話で Q-020 は A (5 つの内部関数を extern "C" にする)。LADR-009 に記録し、4.13 を再開した |
| 2026-12-21 07:03 | 正規表現の置き換えのコミットと CI の起動 | 5 つの内部関数を extern "C" にした変更と、agy の正規表現のテストの置き換えを、cplat 90dc356d (ルート e9844bc0) でコミットした。ユーザーの指示 (ランナーに余裕があればローカルの確認と CI を並行してよい) により、Linux の局所テストと並行して CI を起動した。CI の Windows のジョブで MSVC での mock の差し替えも確かめる |
| 2026-12-21 07:55 | 局所テストの完了と対応表の配置 | Q-020 の変更の後の Linux の局所テストが成功した。変更前後の対応表 2 件を「反映と検証の記録」に置いた |
| 2026-12-21 11:02 | CI の成功と 4.13 の完了 | CI の実行 50685862346 が成功した (Windows の cplat のテストで、extern "C" にした正規表現の内部関数の mock への差し替えを確認)。警告のアーティファクトはなく、警告のまとめの注釈もない。4.14 に進む |
| 2026-12-21 11:03 | 4.14 と 4.15 の完了 | 簡易 ADR の LADR-009 に Q-020 の源泉を加えた。残課題一覧を整理済みにし (BL-001 の 1 件)、対策元の porter の BL-001 と BL-002 を対応済みにした。第 3 ゲートは全案件の完了時にまとめて提示する |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

| 日時 (JST) | 対象 | 結果 | 未完了 |
| --- | --- | --- | --- |
| 2026-12-21 07:55 | 4.13 の Linux の局所テスト (Q-020 の変更の後) | regexTest 48/48、regexUtf8Test 13/13、promptLinuxTest 28/28、pinnedPromptTest 88/88 が成功し、内容のある `.warn` なし。mock_cplat の再ビルドも成功 (警告なし)。Windows は CI (実行 50685862346) で確かめる | CI |

### cplat テスト配置の例外解消 変更前後ケース対応表

- 作成日: 2026-12-20
- 変更前の基準: `/tmp/claude-1000/s/658234947632/scratchpad/tp-before/`
- 変更後の対象: `app/cplat/test/src/libcplatTest/` (Linux 実行結果、復元修正・再実行後)
- 方針: 画面のケース (`pinnedPromptTest`) は端末の内部関数 (`prompt_platform_*`) を `mock_cplat` の mock へ置き換え、端末の OS API 確認は OS 別テスト (`promptLinuxTest` / `promptWindowsTest` / `promptPlatformTest`) へ集約する。

#### スイート別サマリー

| スイート | 変更前 (summary) | 変更後 (summary) | 個別結果 md 数 (前→後) | 備考 |
| --- | --- | --- | --- | --- |
| `crt/fileIdTest` | 10 件 (PASSED 10 / Warn 0 / Fail 0) | 10 件 (PASSED 10 / Warn 0 / Fail 0) | 10 → 10 | 変更なし |
| `crt/fileTest` | 56 件 (PASSED 56 / Warn 0 / Fail 0) | 56 件 (PASSED 56 / Warn 0 / Fail 0) | 56 → 56 | file_id.c を TEST_SRCS から外し、mock_cplat の内部関数 mock を使用 |
| `crt/pathIdentityTest` | 18 件 (PASSED 18 / Warn 0 / Fail 0) | 18 件 (PASSED 18 / Warn 0 / Fail 0) | 18 → 18 | file_id.c を TEST_SRCS から外し、比較関数を mock_cplat + テスト補助手順へ移行 |
| `prompt/pinnedPromptTest` | 96 件 (PASSED 96 / Warn 0 / Fail 0) | 88 件 (PASSED 88 / Warn 0 / Fail 0) | 74 → 66 | prompt_platform_* を mock_cplat へ移行し、端末直接試験 8 件を移動先へ集約 |
| `prompt/promptPlatformTest` | 4 件 (PASSED 4 / Warn 0 / Fail 0) | 4 件 (PASSED 4 / Warn 0 / Fail 0) | 4 → 4 | 端末判定と 80x24 寸法補正の受け入れ先 (既存 4 件で網羅) |
| `prompt/promptWindowsTest` | 0 件 (PASSED 0 / Warn 0 / Fail 0) | 0 件 (PASSED 0 / Warn 0 / Fail 0) | 0 → 0 | Linux 環境では 0 件 (Windows で要確認) |
| `prompt/promptLinuxTest` | 26 件 (PASSED 26 / Warn 0 / Fail 0) | 28 件 (PASSED 28 / Warn 0 / Fail 0) | 26 → 28 | Linux 端末処理の受け入れ先 (2 件追加、不足確認を復元) |

#### 今回の復元で変更した箇所

| 対象ファイル | ケース名 | 復元・修正内容 | 件数の変化 |
| --- | --- | --- | --- |
| `promptLinuxTest/promptLinuxTest.cc` | `promptLinuxTest.enter_and_leave_raw_on_terminal` | `Mock_signal` を追加し、`sigemptyset()` 1 回と `sigaction(SIGWINCH)` 2 回を復元 | 正常:6 → 正常:8 |
| `promptLinuxTest/promptLinuxTest.cc` | `promptLinuxTest.enter_raw_preserves_unrestored_signal_owner` | `[Pre-Assert確認_異常系]` の記述を `tcgetattr() が呼び出されないこと。(…)` へ統一 | 異常:3 (変化なし) |
| `promptLinuxTest/promptLinuxTest.cc` | `promptLinuxTest.read_char_reports_resize_on_interrupted_read` | `test_prompt_resize_pending() == 0` の確認を復元し、開始前の `[状態]` コメントを実態に合わせて修正 | 正常:2 / 異常:2 → 正常:3 / 異常:2 |
| `promptLinuxTest/promptLinuxTest.cc` | `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` | 合算していた `ioctl` 4 回を 3 フェーズ (`2 回` / `1 回` / `1 回`) へ分割 (`VerifyAndClearExpectations` 使用) | 正常:3 / 異常:6 → 正常:3 / 異常:8 |
| `promptLinuxTest/promptLinuxTest.cc` | `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` | 4 フェーズ コメント (`Arrange`/`Pre-Assert`/`Act`/`Assert` と `_2`/`_3`/`Cleanup`)、準備兼確認 `ASSERT_*` の `[状態]` + `[状態確認]` 併記、`read()` 戻り値の変数受けを整備 | 正常:8 → 正常:9 (`line_drained` を `[確認_正常系]` として計上) |
| `pinnedPromptTest/pinnedPromptCoverageTest.cc` | `render_and_prepare_output_cover_hidden_bottom_status_and_full_height` (Linux / Windows 両方) | `text_style_jp.py` 診断 (`test-comment-expect-call-step`) に従い、`[Pre-Assert確認_正常系]` と `[Pre-Assert手順]` に分離 | 正常:1 → 正常:2 |
| `pinnedPromptTest/pinnedPromptTest.cc` | `stop_input_unblocks_cross_thread_partial_line_without_closing_stdin_or_deadlocking` | `Pre-Assert`/`Act`/`Assert`/`Pre-Assert_2`/`Act_2`/`Assert_2` を補い、`EXPECT_CALL(prompt_platform_read_line).Times(0)` に `[Pre-Assert確認_正常系]` を付与 | 正常:5 → 正常:6 |

#### 削除・移動されたケース (pinnedPromptTest → promptPlatformTest / promptLinuxTest)

| 変更前のケース名 | 変更前の件数 | 移動先 (スイート名・ケース名) | 確認内容の対応・差 | 件数の差 |
| --- | --- | --- | --- | --- |
| `pinnedPromptCoverageTest.platform_helpers_cover_short_circuits_and_installed_signal` | 正常:5 / 異常:5 | `promptPlatformTest.tty_requires_both_streams` / `promptPlatformTest.acquisition_distinguishes_fallback_and_unrestored_state` / `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` (第 3 フェーズ) / `promptLinuxTest.enter_raw_preserves_unrestored_signal_owner` / `promptLinuxTest.leave_raw_handles_uninstalled_sigwinch_handler` / `promptLinuxTest.sigwinch_handler_records_pending_resize` | 短絡条件 (`cplat_isatty` 5 回、入出力 TTY 判定 0/0/1)、80x0 の `ioctl` 1 回→80x24、SIGWINCH 登録済み時の `tcgetattr` 0 回と状態非変更、未登録時の `leave_raw`、SIGWINCH ハンドラー後の `resize_pending==1` を各移動先で維持。今回 `get_size_validates_dimensions_and_fallbacks` を 3 フェーズへ分割して 80x0 の 1 回を明示し、`enter_raw_preserves_unrestored_signal_owner` の確認文言を `tcgetattr() が呼び出されないこと。` に修正。 | 移動先合計で維持 (単一ケース比較不可) |
| `pinnedPromptTest.platform_get_size_rejects_zero_ioctl_dimensions` | 正常:0 / 異常:3 | `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` (第 2 フェーズ) | `ioctl(STDOUT_FILENO, TIOCGWINSZ)` 1 回 (0x0) → 80x24 を復元。今回 4 回合算を 3 フェーズ (2 回 / 1 回 / 1 回) へ分割し、第 2 フェーズを正常:0 / 異常:3 に完全一致させた。 | 正常:+0 / 異常:+0 (第 2 フェーズ) |
| `pinnedPromptTest.platform_get_size_uses_valid_ioctl_dimensions` | 正常:3 / 異常:2 | `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` (第 1 フェーズ) | `ioctl(STDOUT_FILENO, TIOCGWINSZ)` 2 回 (120x40、-1) → 120x40 と 80x24 を復元。今回第 1 フェーズを正常:3 / 異常:2 に完全一致させた。 | 正常:+0 / 異常:+0 (第 1 フェーズ) |
| `pinnedPromptTest.platform_raw_mode_enters_and_leaves_once` | 正常:6 / 異常:0 | `promptLinuxTest.enter_and_leave_raw_on_terminal` (再入抑止は `enter_raw_is_ignored_while_already_raw` / `leave_raw_is_ignored_when_not_raw`) | 今回 `enter_and_leave_raw_on_terminal` に `Mock_signal` を追加し、`sigemptyset()` 1 回と `sigaction(SIGWINCH)` 2 回を復元 (`tcgetattr` 1 回、`tcsetattr` 2 回、raw 有効/無効、SIGWINCH 登録 1→0 と併せて正常:8)。再入抑止は既存 2 ケースで確認。 | 正常:+2 / 異常:+0 (`enter_and_leave_raw_on_terminal`) |
| `pinnedPromptTest.platform_raw_mode_handles_failures_and_reentry` | 正常:4 / 異常:4 | `promptLinuxTest.enter_raw_does_nothing_for_non_terminal` / `enter_raw_does_nothing_when_tcsetattr_fails` / `enter_and_leave_raw_on_terminal` / `enter_raw_is_ignored_while_already_raw` / `leave_raw_is_ignored_when_not_raw` | `tcgetattr` 失敗・`tcsetattr` 失敗・成功経路・再入抑止を既存ケースへ分割維持。今回 `enter_and_leave_raw_on_terminal` に `sigemptyset()` 1 回と `sigaction(SIGWINCH)` 2 回を復元したため、成功経路のシグナル API 回数確認も維持。 | 移動先合計で維持 (単一ケース比較不可) |
| `pinnedPromptTest.platform_read_char_handles_resize_and_eof` | 正常:6 / 異常:0 | `promptLinuxTest.read_char_reports_resize_on_interrupted_read` / `read_char_returns_next_byte` / `read_char_returns_minus1_at_eof` | 1 ケースにまとめていた `poll(-1)` 3 回 / `read(STDIN_FILENO, 1)` 3 回を各 1 回 × 3 ケースへ分割。今回 `read_char_reports_resize_on_interrupted_read` に `test_prompt_resize_pending() == 0` を復元 (正常:3 / 異常:2)。 | 移動先合計で維持 (`poll`/`read` は各 1 回 × 3) |
| `pinnedPromptTest.platform_read_char_nb_handles_select_timeout` | 正常:4 / 異常:0 | `promptLinuxTest.read_char_nb_reports_timeout` / `read_char_nb_returns_next_byte_when_available` | `poll(PROMPT_PLATFORM_SHORT_WAIT_MS)` 2 回・`read` 1 回・タイムアウト・1 バイト取得を 2 ケースへ分割維持。戻り値は変更前の `-1` 表記から定数 `PROMPT_PLATFORM_TIMEOUT` (`-4`) に更新 (実コードの契約と一致)。 | 移動先合計で維持 (`poll` 1 回 × 2、`read` 1 回) |
| `pinnedPromptTest.platform_read_helpers_handle_interrupt_and_select_results` | 正常:1 / 異常:5 | `promptLinuxTest.read_char_retries_after_interrupt_without_resize` / `read_char_nb_reports_timeout` / `read_char_nb_returns_next_byte_when_available` | EINTR 後の非 EINTR 失敗 (`EAGAIN` → `EIO`、どちらも非 EINTR 経路)、タイムアウト、1 バイト読取の 3 ケースへ分割維持。`read` 合計 3 回、`poll(-1)` 合計 2 回、`poll(PROMPT_PLATFORM_SHORT_WAIT_MS)` 合計 2 回。 | 移動先合計で維持 |

#### 追加されたケース (promptLinuxTest)

| 変更後のケース名 | 変更後の件数 | 元の移動元 | 概要 |
| --- | --- | --- | --- |
| `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` | 正常:3 / 異常:8 | `platform_get_size_uses_valid_ioctl_dimensions` / `platform_get_size_rejects_zero_ioctl_dimensions` / `platform_helpers_cover_short_circuits_and_installed_signal` (80x0) | prompt_platform_get_size が ioctl の正常値、失敗、0 幅/0 高さを 80x24 へ補正することの確認 |
| `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` | 正常:9 / 異常:0 | `stop_input_unblocks_cross_thread_partial_line_without_closing_stdin_or_deadlocking` (実パイプ部分行・stdin 非クローズ) / `stop_input_unblocks_real_fd_tty_escape_wait_and_prioritizes_restore_failure` (実 FD での `read_char_nb` 解除) | 実パイプと別スレッドで read_line の部分行待機と read_char_nb の待機が解除され stdin を閉じないことの確認 |

#### 全 7 スイート ケース別対応表

##### crt/fileIdTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `fileIdTest.equals_both_null_returns_zero` | `fileIdTest.equals_both_null_returns_zero` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileIdTest.equals_different_index_returns_zero` | `fileIdTest.equals_different_index_returns_zero` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileIdTest.equals_different_upper_8_bytes_returns_zero` | `fileIdTest.equals_different_upper_8_bytes_returns_zero` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileIdTest.equals_different_volume_returns_zero` | `fileIdTest.equals_different_volume_returns_zero` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileIdTest.equals_left_null_returns_zero` | `fileIdTest.equals_left_null_returns_zero` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileIdTest.equals_right_null_returns_zero` | `fileIdTest.equals_right_null_returns_zero` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileIdTest.equals_same_id_returns_one` | `fileIdTest.equals_same_id_returns_one` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileIdTest.from_handle_ebadf_returns_unknown_on_linux` | `fileIdTest.from_handle_ebadf_returns_unknown_on_linux` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileIdTest.from_handle_eio_returns_unknown_on_linux` | `fileIdTest.from_handle_eio_returns_unknown_on_linux` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileIdTest.from_handle_success_on_linux` | `fileIdTest.from_handle_success_on_linux` | 一致 (変更なし) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |

##### crt/fileTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `fileFailureInjectionTest.close_rejects_null_file` | `fileFailureInjectionTest.close_rejects_null_file` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.close_reports_os_failure` | `fileFailureInjectionTest.close_reports_os_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_copies_mode` | `fileFailureInjectionTest.copy_security_copies_mode` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_rejects_null_dst_path` | `fileFailureInjectionTest.copy_security_rejects_null_dst_path` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_rejects_null_src_path` | `fileFailureInjectionTest.copy_security_rejects_null_src_path` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_reports_chmod_failure` | `fileFailureInjectionTest.copy_security_reports_chmod_failure` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_reports_chown_failure` | `fileFailureInjectionTest.copy_security_reports_chown_failure` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_reports_missing_source` | `fileFailureInjectionTest.copy_security_reports_missing_source` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.copy_security_reports_stat_failure` | `fileFailureInjectionTest.copy_security_reports_stat_failure` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.flush_rejects_unopened_file` | `fileFailureInjectionTest.flush_rejects_unopened_file` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.flush_reports_os_failure` | `fileFailureInjectionTest.flush_reports_os_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.get_id_rejects_null_output_when_open` | `fileFailureInjectionTest.get_id_rejects_null_output_when_open` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.get_id_reports_errno_when_fstat_fails` | `fileFailureInjectionTest.get_id_reports_errno_when_fstat_fails` | 仕様どおり `fstat()` 呼び出し確認を `cplat_internal_file_id_from_handle()` へ置換 (`fstat()` は `fileIdTest.from_handle_success_on_linux` で維持) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.get_size_rejects_null_output_when_open` | `fileFailureInjectionTest.get_size_rejects_null_output_when_open` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.get_size_reports_errno_when_fstat_fails` | `fileFailureInjectionTest.get_size_reports_errno_when_fstat_fails` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.init_accepts_null` | `fileFailureInjectionTest.init_accepts_null` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_owner_only_creates_mode_0600_regardless_of_umask` | `fileFailureInjectionTest.open_owner_only_creates_mode_0600_regardless_of_umask` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_owner_only_rejects_wrong_owner` | `fileFailureInjectionTest.open_owner_only_rejects_wrong_owner` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_owner_only_rejects_wrong_permission` | `fileFailureInjectionTest.open_owner_only_rejects_wrong_permission` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_owner_only_reports_fchmod_failure` | `fileFailureInjectionTest.open_owner_only_reports_fchmod_failure` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_owner_only_reports_fstat_failure` | `fileFailureInjectionTest.open_owner_only_reports_fstat_failure` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_owner_only_requires_create_new` | `fileFailureInjectionTest.open_owner_only_requires_create_new` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.open_reports_close_failure_before_opening_new_path` | `fileFailureInjectionTest.open_reports_close_failure_before_opening_new_path` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.read_rejects_null_buffer_when_open` | `fileFailureInjectionTest.read_rejects_null_buffer_when_open` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.read_rejects_null_output_when_open` | `fileFailureInjectionTest.read_rejects_null_output_when_open` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.read_reports_os_failure` | `fileFailureInjectionTest.read_reports_os_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.read_retries_after_interrupt` | `fileFailureInjectionTest.read_retries_after_interrupt` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.read_succeeds_for_zero_length` | `fileFailureInjectionTest.read_succeeds_for_zero_length` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.set_size_reports_errno_when_ftruncate_fails` | `fileFailureInjectionTest.set_size_reports_errno_when_ftruncate_fails` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.write_rejects_null_buffer_for_positive_length` | `fileFailureInjectionTest.write_rejects_null_buffer_for_positive_length` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.write_reports_os_failure` | `fileFailureInjectionTest.write_reports_os_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.write_retries_after_interrupt` | `fileFailureInjectionTest.write_retries_after_interrupt` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileFailureInjectionTest.write_succeeds_for_zero_length` | `fileFailureInjectionTest.write_succeeds_for_zero_length` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.append_open_reports_existing_size` | `fileTest.append_open_reports_existing_size` | 一致 (変更なし) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.create_new_fails_for_existing_file` | `fileTest.create_new_fails_for_existing_file` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileTest.create_new_succeeds_for_absent_file` | `fileTest.create_new_succeeds_for_absent_file` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.create_new_without_create_fails` | `fileTest.create_new_without_create_fails` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileTest.default_access_remains_write_only` | `fileTest.default_access_remains_write_only` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.explicit_write_only_open_allows_write` | `fileTest.explicit_write_only_open_allows_write` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.file_id_differs_when_path_stat_differs` | `fileTest.file_id_differs_when_path_stat_differs` | 仕様どおり `fstat()` 呼び出し確認を `cplat_internal_file_id_from_handle()` へ置換 (`fstat()` は `fileIdTest.from_handle_success_on_linux` で維持) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.file_id_invalid_arguments_fail` | `fileTest.file_id_invalid_arguments_fail` | 一致 (変更なし) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `fileTest.file_id_matches_between_handle_and_path` | `fileTest.file_id_matches_between_handle_and_path` | 仕様どおり `fstat()` 呼び出し確認を `cplat_internal_file_id_from_handle()` へ置換 (`fstat()` は `fileIdTest.from_handle_success_on_linux` で維持) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.flush_reports_success` | `fileTest.flush_reports_success` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.init_and_close_are_safe_for_unopened_handle` | `fileTest.init_and_close_are_safe_for_unopened_handle` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.invalid_arguments_fail` | `fileTest.invalid_arguments_fail` | 一致 (変更なし) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `fileTest.open_rejects_negative_flags` | `fileTest.open_rejects_negative_flags` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileTest.read_at_end_of_file_returns_zero_length` | `fileTest.read_at_end_of_file_returns_zero_length` | 一致 (変更なし) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.read_invalid_arguments_fail` | `fileTest.read_invalid_arguments_fail` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileTest.read_only_open_fails_for_missing_file` | `fileTest.read_only_open_fails_for_missing_file` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileTest.read_only_open_rejects_write` | `fileTest.read_only_open_rejects_write` | 一致 (変更なし) | 正常:2 / 異常:2 → 正常:2 / 異常:2 | 正常:+0 / 異常:+0 |
| `fileTest.read_returns_written_content` | `fileTest.read_returns_written_content` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.read_write_open_allows_write_and_reports_size` | `fileTest.read_write_open_allows_write_and_reports_size` | 一致 (変更なし) | 正常:7 / 異常:0 → 正常:7 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.set_size_extends_and_truncates_file` | `fileTest.set_size_extends_and_truncates_file` | 一致 (変更なし) | 正常:10 / 異常:0 → 正常:10 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.set_size_invalid_arguments_fail` | `fileTest.set_size_invalid_arguments_fail` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `fileTest.truncate_open_resets_existing_file_size` | `fileTest.truncate_open_resets_existing_file_size` | 一致 (変更なし) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `fileTest.write_then_reopen_appends` | `fileTest.write_then_reopen_appends` | 一致 (変更なし) | 正常:11 / 異常:0 → 正常:11 / 異常:0 | 正常:+0 / 異常:+0 |

##### crt/pathIdentityTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `pathIdentityTest.both_missing_are_not_same_file` | `pathIdentityTest.both_missing_are_not_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.different_files_are_not_same_file` | `pathIdentityTest.different_files_are_not_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.directory_and_file_are_not_same_file` | `pathIdentityTest.directory_and_file_are_not_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.empty_path_returns_invalid_argument` | `pathIdentityTest.empty_path_returns_invalid_argument` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.hard_link_is_same_file` | `pathIdentityTest.hard_link_is_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.missing_lhs_is_not_same_file` | `pathIdentityTest.missing_lhs_is_not_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.missing_rhs_is_not_same_file` | `pathIdentityTest.missing_rhs_is_not_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.not_directory_component_is_not_same_file` | `pathIdentityTest.not_directory_component_is_not_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.null_lhs_returns_invalid_argument` | `pathIdentityTest.null_lhs_returns_invalid_argument` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.null_rhs_returns_invalid_argument` | `pathIdentityTest.null_rhs_returns_invalid_argument` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.null_same_out_returns_invalid_argument` | `pathIdentityTest.null_same_out_returns_invalid_argument` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.relative_and_absolute_paths_are_same_file` | `pathIdentityTest.relative_and_absolute_paths_are_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.same_directory_is_same_file` | `pathIdentityTest.same_directory_is_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.same_path_is_same_file` | `pathIdentityTest.same_path_is_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.stat_name_too_long_returns_buffer_too_small` | `pathIdentityTest.stat_name_too_long_returns_buffer_too_small` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:1 / 異常:4 → 正常:1 / 異常:4 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.stat_other_failure_returns_unknown` | `pathIdentityTest.stat_other_failure_returns_unknown` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:1 / 異常:4 → 正常:1 / 異常:4 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.stat_permission_denied_returns_permission_denied` | `pathIdentityTest.stat_permission_denied_returns_permission_denied` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `pathIdentityTest.symbolic_link_is_same_file` | `pathIdentityTest.symbolic_link_is_same_file` | SetUp の `[状態]` に「cplat_internal_file_id_equals() の既定動作にこのテストの比較補助手順を設定する。」の 1 行追加のみ (手順・期待値・件数は一致) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |

##### prompt/pinnedPromptTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `pinnedPromptCompletionKeysTest.keys_and_trigger_conditions` | `pinnedPromptCompletionKeysTest.keys_and_trigger_conditions` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:10 / 異常:0 → 正常:3 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptCompletionWidthTest.clips_at_right_edge` | `pinnedPromptCompletionWidthTest.clips_at_right_edge` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:11 / 異常:0 → 正常:4 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptCoverageTest.clear_control_area_uses_current_row_when_previous_row_is_unset` | `pinnedPromptCoverageTest.clear_control_area_uses_current_row_when_previous_row_is_unset` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.create_reports_each_resource_failure` | `pinnedPromptCoverageTest.create_reports_each_resource_failure` | 一致 (変更なし) | 正常:0 / 異常:11 → 正常:0 / 異常:11 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.drawing_helpers_cover_hidden_narrow_and_clear_ranges` | `pinnedPromptCoverageTest.drawing_helpers_cover_hidden_narrow_and_clear_ranges` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:2 / 異常:0 → 正常:1 / 異常:0 | 正常:-1 / 異常:+0 |
| `pinnedPromptCoverageTest.edit_helpers_preserve_text_when_capacity_is_exhausted` | `pinnedPromptCoverageTest.edit_helpers_preserve_text_when_capacity_is_exhausted` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.format_helper_grows_buffer_when_realloc_succeeds` | `pinnedPromptCoverageTest.format_helper_grows_buffer_when_realloc_succeeds` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.format_helper_handles_allocation_and_format_failures` | `pinnedPromptCoverageTest.format_helper_handles_allocation_and_format_failures` | 一致 (変更なし) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.history_context_reports_allocation_failures` | `pinnedPromptCoverageTest.history_context_reports_allocation_failures` | 一致 (変更なし) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.history_helpers_cover_capacity_and_null_entries` | `pinnedPromptCoverageTest.history_helpers_cover_capacity_and_null_entries` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.internal_state_handles_inactive_mutex_and_prompt_failure` | `pinnedPromptCoverageTest.internal_state_handles_inactive_mutex_and_prompt_failure` | 一致 (変更なし) | 正常:1 / 異常:2 → 正常:1 / 異常:2 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.layout_and_view_cover_narrow_and_status_boundaries` | `pinnedPromptCoverageTest.layout_and_view_cover_narrow_and_status_boundaries` | 一致 (変更なし) | 正常:7 / 異常:0 → 正常:7 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.platform_helpers_cover_short_circuits_and_installed_signal` | `promptPlatformTest.tty_requires_both_streams` / `promptPlatformTest.acquisition_distinguishes_fallback_and_unrestored_state` / `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` (第 3 フェーズ) / `promptLinuxTest.enter_raw_preserves_unrestored_signal_owner` / `promptLinuxTest.leave_raw_handles_uninstalled_sigwinch_handler` / `promptLinuxTest.sigwinch_handler_records_pending_resize` | 削除・集約: 短絡条件 (`cplat_isatty` 5 回、入出力 TTY 判定 0/0/1)、80x0 の `ioctl` 1 回→80x24、SIGWINCH 登録済み時の `tcgetattr` 0 回と状態非変更、未登録時の `leave_raw`、SIGWINCH ハンドラー後の `resize_pending==1` を各移動先で維持。今回 `get_size_validates_dimensions_and_fallbacks` を 3 フェーズへ分割して 80x0 の 1 回を明示し、`enter_raw_preserves_unrestored_signal_owner` の確認文言を `tcgetattr() が呼び出されないこと。` に修正。 | 正常:5 / 異常:5 → (移動先参照) | 移動先合計で維持 (単一ケース比較不可) |
| `pinnedPromptCoverageTest.read_key_and_status_cover_remaining_conditions` | `pinnedPromptCoverageTest.read_key_and_status_cover_remaining_conditions` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl, poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:4 / 異常:2 → 正常:2 / 異常:1 | 正常:-2 / 異常:-1 |
| `pinnedPromptCoverageTest.read_key_classifies_unknown_csi_default` | `pinnedPromptCoverageTest.read_key_classifies_unknown_csi_default` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (read, select) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:0 / 異常:4 → 正常:0 / 異常:2 | 正常:+0 / 異常:-2 |
| `pinnedPromptCoverageTest.readline_covers_remaining_key_actions` | `pinnedPromptCoverageTest.readline_covers_remaining_key_actions` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl, poll, read, tcsetattr) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:9 / 異常:0 → 正常:5 / 異常:0 | 正常:-4 / 異常:+0 |
| `pinnedPromptCoverageTest.readline_fmt_uses_empty_prompt_when_format_allocation_fails` | `pinnedPromptCoverageTest.readline_fmt_uses_empty_prompt_when_format_allocation_fails` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:0 / 異常:5 → 正常:0 / 異常:3 | 正常:+0 / 異常:-2 |
| `pinnedPromptCoverageTest.readline_fmt_uses_empty_prompt_when_format_reallocation_fails` | `pinnedPromptCoverageTest.readline_fmt_uses_empty_prompt_when_format_reallocation_fails` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.readline_fmt_uses_empty_prompt_when_formatting_fails` | `pinnedPromptCoverageTest.readline_fmt_uses_empty_prompt_when_formatting_fails` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.readline_reports_setup_failures` | `pinnedPromptCoverageTest.readline_reports_setup_failures` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read, tcgetattr, tcsetattr) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:0 / 異常:10 → 正常:0 / 異常:6 | 正常:+0 / 異常:-4 |
| `pinnedPromptCoverageTest.remaining_conditions_cover_null_status_history_and_write` | `pinnedPromptCoverageTest.remaining_conditions_cover_null_status_history_and_write` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.remaining_five_branches` | `pinnedPromptCoverageTest.remaining_five_branches` | 一致 (変更なし) | 正常:1 / 異常:2 → 正常:1 / 異常:2 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.render_and_prepare_output_cover_hidden_bottom_status_and_full_height` | `pinnedPromptCoverageTest.render_and_prepare_output_cover_hidden_bottom_status_and_full_height` | `ioctl` 1 回以上確認を `prompt_platform_get_size()` 1 回以上確認へ置換。今回 `[Pre-Assert確認_正常系]` と `[Pre-Assert手順]` の分離を修正し、正常:2。 | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.status_apis_cover_toggle_and_allocation_failure` | `pinnedPromptCoverageTest.status_apis_cover_toggle_and_allocation_failure` | 一致 (変更なし) | 正常:2 / 異常:3 → 正常:2 / 異常:3 | 正常:+0 / 異常:+0 |
| `pinnedPromptCoverageTest.tty_write_and_printf_cover_empty_short_and_failure_paths` | `pinnedPromptCoverageTest.tty_write_and_printf_cover_empty_short_and_failure_paths` | 一致 (変更なし) | 正常:1 / 異常:8 → 正常:1 / 異常:8 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.acquisition_failure_requires_restoration_before_fallback` | `pinnedPromptFailureTest.acquisition_failure_requires_restoration_before_fallback` | 端末 API (`poll(-1)` 1 回、`read` 0 回) を `prompt_platform_read_line()` 1 回確認へ置換。方針どおり内部関数 mock 境界での確認へ移行。 | 正常:3 / 異常:1 → 正常:2 / 異常:1 | 正常:-1 / 異常:+0 |
| `pinnedPromptFailureTest.confirmed_line_growth_failure_clears_output` | `pinnedPromptFailureTest.confirmed_line_growth_failure_clears_output` | 一致 (変更なし) | 正常:1 / 異常:5 → 正常:1 / 異常:5 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.eof_after_escape_and_resize_are_not_input_errors` | `pinnedPromptFailureTest.eof_after_escape_and_resize_are_not_input_errors` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.escape_sequence_errors_reach_caller` | `pinnedPromptFailureTest.escape_sequence_errors_reach_caller` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.restoration_failure_overrides_allocation_and_fallback` | `pinnedPromptFailureTest.restoration_failure_overrides_allocation_and_fallback` | 端末 API (`poll` 0 回) を `prompt_platform_read_line()` 0 回確認へ置換。 | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.restoration_failure_overrides_history_context_allocation_failure` | `pinnedPromptFailureTest.restoration_failure_overrides_history_context_allocation_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.restoration_failure_overrides_input_results` | `pinnedPromptFailureTest.restoration_failure_overrides_input_results` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.restoration_failure_overrides_prompt_allocation_failure` | `pinnedPromptFailureTest.restoration_failure_overrides_prompt_allocation_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.stop_input_prioritizes_restoration_failure_and_persists_canceled_state` | `pinnedPromptFailureTest.stop_input_prioritizes_restoration_failure_and_persists_canceled_state` | 一致 (変更なし) | 正常:1 / 異常:4 → 正常:1 / 異常:4 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.write_reports_flush_failure_with_tty` | `pinnedPromptFailureTest.write_reports_flush_failure_with_tty` | 一致 (変更なし) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `pinnedPromptFailureTest.write_reports_flush_failure_without_tty` | `pinnedPromptFailureTest.write_reports_flush_failure_without_tty` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `pinnedPromptResizeTest.redraws_only_when_dimensions_change` | `pinnedPromptResizeTest.redraws_only_when_dimensions_change` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:2 / 異常:0 → 正常:1 / 異常:0 | 正常:-1 / 異常:+0 |
| `pinnedPromptResizeTest.typing_preserves_fixed_area` | `pinnedPromptResizeTest.typing_preserves_fixed_area` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:8 / 異常:0 → 正常:7 / 異常:0 | 正常:-1 / 異常:+0 |
| `pinnedPromptResizeTest.utf8_renders_only_complete_characters` | `pinnedPromptResizeTest.utf8_renders_only_complete_characters` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:6 / 異常:0 → 正常:5 / 異常:0 | 正常:-1 / 異常:+0 |
| `pinnedPromptTest.completion_set_rejects_null_and_unregisters` | `pinnedPromptTest.completion_set_rejects_null_and_unregisters` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:11 / 異常:1 → 正常:4 / 異常:1 | 正常:-7 / 異常:+0 |
| `pinnedPromptTest.edit_helpers_update_line_at_boundaries` | `pinnedPromptTest.edit_helpers_update_line_at_boundaries` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.fallback_readline_reports_eof` | `pinnedPromptTest.fallback_readline_reports_eof` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:0 / 異常:3 → 正常:0 / 異常:1 | 正常:+0 / 異常:-2 |
| `pinnedPromptTest.fallback_readline_reports_limit_exceeded` | `pinnedPromptTest.fallback_readline_reports_limit_exceeded` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:4 / 異常:5 → 正常:4 / 異常:3 | 正常:+0 / 異常:-2 |
| `pinnedPromptTest.fallback_readline_strips_newline` | `pinnedPromptTest.fallback_readline_strips_newline` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:4 / 異常:0 → 正常:2 / 異常:0 | 正常:-2 / 異常:+0 |
| `pinnedPromptTest.fallback_readline_with_initial_ignores_initial_text` | `pinnedPromptTest.fallback_readline_with_initial_ignores_initial_text` | 非 TTY 読取の `poll`/`read` 確認を削除 (OS 側確認は `promptLinuxTest.read_line_matches_crlf_empty_eof_and_limit_exceeded` 等へ集約)。総合期待の関数名を `prompt_platform_read_line()` へ更新。 | 正常:4 / 異常:0 → 正常:2 / 異常:0 | 正常:-2 / 異常:+0 |
| `pinnedPromptTest.history_helpers_cover_empty_and_duplicate_entries` | `pinnedPromptTest.history_helpers_cover_empty_and_duplicate_entries` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.platform_get_size_rejects_zero_ioctl_dimensions` | `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` (第 2 フェーズ) | 削除・集約: `ioctl(STDOUT_FILENO, TIOCGWINSZ)` 1 回 (0x0) → 80x24 を復元。今回 4 回合算を 3 フェーズ (2 回 / 1 回 / 1 回) へ分割し、第 2 フェーズを正常:0 / 異常:3 に完全一致させた。 | 正常:0 / 異常:3 → (移動先参照) | 正常:+0 / 異常:+0 (第 2 フェーズ) |
| `pinnedPromptTest.platform_get_size_uses_valid_ioctl_dimensions` | `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` (第 1 フェーズ) | 削除・集約: `ioctl(STDOUT_FILENO, TIOCGWINSZ)` 2 回 (120x40、-1) → 120x40 と 80x24 を復元。今回第 1 フェーズを正常:3 / 異常:2 に完全一致させた。 | 正常:3 / 異常:2 → (移動先参照) | 正常:+0 / 異常:+0 (第 1 フェーズ) |
| `pinnedPromptTest.platform_raw_mode_enters_and_leaves_once` | `promptLinuxTest.enter_and_leave_raw_on_terminal` (再入抑止は `enter_raw_is_ignored_while_already_raw` / `leave_raw_is_ignored_when_not_raw`) | 削除・集約: 今回 `enter_and_leave_raw_on_terminal` に `Mock_signal` を追加し、`sigemptyset()` 1 回と `sigaction(SIGWINCH)` 2 回を復元 (`tcgetattr` 1 回、`tcsetattr` 2 回、raw 有効/無効、SIGWINCH 登録 1→0 と併せて正常:8)。再入抑止は既存 2 ケースで確認。 | 正常:6 / 異常:0 → (移動先参照) | 正常:+2 / 異常:+0 (`enter_and_leave_raw_on_terminal`) |
| `pinnedPromptTest.platform_raw_mode_handles_failures_and_reentry` | `promptLinuxTest.enter_raw_does_nothing_for_non_terminal` / `enter_raw_does_nothing_when_tcsetattr_fails` / `enter_and_leave_raw_on_terminal` / `enter_raw_is_ignored_while_already_raw` / `leave_raw_is_ignored_when_not_raw` | 削除・集約: `tcgetattr` 失敗・`tcsetattr` 失敗・成功経路・再入抑止を既存ケースへ分割維持。今回 `enter_and_leave_raw_on_terminal` に `sigemptyset()` 1 回と `sigaction(SIGWINCH)` 2 回を復元したため、成功経路のシグナル API 回数確認も維持。 | 正常:4 / 異常:4 → (移動先参照) | 移動先合計で維持 (単一ケース比較不可) |
| `pinnedPromptTest.platform_read_char_handles_resize_and_eof` | `promptLinuxTest.read_char_reports_resize_on_interrupted_read` / `read_char_returns_next_byte` / `read_char_returns_minus1_at_eof` | 削除・集約: 1 ケースにまとめていた `poll(-1)` 3 回 / `read(STDIN_FILENO, 1)` 3 回を各 1 回 × 3 ケースへ分割。今回 `read_char_reports_resize_on_interrupted_read` に `test_prompt_resize_pending() == 0` を復元 (正常:3 / 異常:2)。 | 正常:6 / 異常:0 → (移動先参照) | 移動先合計で維持 (`poll`/`read` は各 1 回 × 3) |
| `pinnedPromptTest.platform_read_char_nb_handles_select_timeout` | `promptLinuxTest.read_char_nb_reports_timeout` / `read_char_nb_returns_next_byte_when_available` | 削除・集約: `poll(PROMPT_PLATFORM_SHORT_WAIT_MS)` 2 回・`read` 1 回・タイムアウト・1 バイト取得を 2 ケースへ分割維持。戻り値は変更前の `-1` 表記から定数 `PROMPT_PLATFORM_TIMEOUT` (`-4`) に更新 (実コードの契約と一致)。 | 正常:4 / 異常:0 → (移動先参照) | 移動先合計で維持 (`poll` 1 回 × 2、`read` 1 回) |
| `pinnedPromptTest.platform_read_helpers_handle_interrupt_and_select_results` | `promptLinuxTest.read_char_retries_after_interrupt_without_resize` / `read_char_nb_reports_timeout` / `read_char_nb_returns_next_byte_when_available` | 削除・集約: EINTR 後の非 EINTR 失敗 (`EAGAIN` → `EIO`、どちらも非 EINTR 経路)、タイムアウト、1 バイト読取の 3 ケースへ分割維持。`read` 合計 3 回、`poll(-1)` 合計 2 回、`poll(PROMPT_PLATFORM_SHORT_WAIT_MS)` 合計 2 回。 | 正常:1 / 異常:5 → (移動先参照) | 移動先合計で維持 |
| `pinnedPromptTest.prepare_output_handles_tty_visibility` | `pinnedPromptTest.prepare_output_handles_tty_visibility` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:2 / 異常:0 → 正常:1 / 異常:0 | 正常:-1 / 異常:+0 |
| `pinnedPromptTest.read_key_classifies_control_and_escape_sequences` | `pinnedPromptTest.read_key_classifies_control_and_escape_sequences` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:19 / 異常:4 → 正常:17 / 異常:4 | 正常:-2 / 異常:+0 |
| `pinnedPromptTest.readline_fmt_formats_and_accepts_null_format` | `pinnedPromptTest.readline_fmt_formats_and_accepts_null_format` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (poll, read) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:6 / 異常:2 → 正常:4 / 異常:2 | 正常:-2 / 異常:+0 |
| `pinnedPromptTest.readline_with_initial_rejects_invalid_initial_text_and_arguments` | `pinnedPromptTest.readline_with_initial_rejects_invalid_initial_text_and_arguments` | 端末 API (`poll` 0 回) を `prompt_platform_read_line()` 0 回確認へ置換。 | 正常:0 / 異常:5 → 正常:0 / 異常:5 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.render_handles_status_regions_and_empty_layout` | `pinnedPromptTest.render_handles_status_regions_and_empty_layout` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、画面ケース内の端末 API (ioctl) 確認を除外。OS API の直接確認は `promptLinuxTest` 側で実施。 | 正常:2 / 異常:0 → 正常:1 / 異常:0 | 正常:-1 / 異常:+0 |
| `pinnedPromptTest.status_apis_accept_valid_positions_and_alignments` | `pinnedPromptTest.status_apis_accept_valid_positions_and_alignments` | 一致 (変更なし) | 正常:6 / 異常:0 → 正常:6 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.status_apis_reject_invalid_position_and_alignment` | `pinnedPromptTest.status_apis_reject_invalid_position_and_alignment` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.status_apis_reject_null_screen` | `pinnedPromptTest.status_apis_reject_null_screen` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.stop_input_cancels_escape_waits_without_registering_history` | `pinnedPromptTest.stop_input_cancels_escape_waits_without_registering_history` | 一致 (変更なし) | 正常:9 / 異常:0 → 正常:9 / 異常:0 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.stop_input_rejects_null_and_create_cleans_up_on_init_failure` | `pinnedPromptTest.stop_input_rejects_null_and_create_cleans_up_on_init_failure` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `pinnedPromptTest.stop_input_unblocks_cross_thread_partial_line_without_closing_stdin_or_deadlocking` | `pinnedPromptTest.stop_input_unblocks_cross_thread_partial_line_without_closing_stdin_or_deadlocking` | 画面側の停止要求 (デッドロック非発生、永続中止、`prompt_platform_read_line()` 0 回) を維持し、実パイプ部分行の解除と stdin 非クローズ確認 5 件は `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` へ移動。今回 `EXPECT_CALL(prompt_platform_read_line).Times(0)` へ `[Pre-Assert確認_正常系]` を補完し、正常:5→6。 | 正常:10 / 異常:0 → 正常:6 / 異常:0 | 正常:-4 / 異常:+0 |
| `pinnedPromptTest.stop_input_unblocks_real_fd_tty_escape_wait_and_prioritizes_restore_failure` | `pinnedPromptTest.stop_input_unblocks_real_fd_tty_escape_wait_and_prioritizes_restore_failure` | 画面側 (ESC 待機中止で CANCELED・空出力・履歴 0、復元失敗優先で UNKNOWN・空出力) を維持。`tcsetattr` 2 回は `promptLinuxTest.enter_and_leave_raw_on_terminal`、`tcsetattr` 3 回 (0/-1/0) は `promptLinuxFailureTest.registration_failure_retains_failed_restoration`、実 FD での `read_char_nb` 解除は `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` で確認 (`cplat_pinned_prompt_stop_input` 自体の `CPLAT_OK` は `pinnedPromptFailureTest.stop_input_prioritizes_restoration_failure_and_persists_canceled_state` ほかで確認)。 | 正常:8 / 異常:1 → 正常:5 / 異常:0 | 正常:-3 / 異常:-1 |
| `pinnedPromptTest.tty_readline_accepts_character_and_enter` | `pinnedPromptTest.tty_readline_accepts_character_and_enter` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:9 / 異常:0 → 正常:2 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptTest.tty_readline_continues_after_resize` | `pinnedPromptTest.tty_readline_continues_after_resize` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:9 / 異常:0 → 正常:2 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptTest.tty_readline_handles_editing_and_history` | `pinnedPromptTest.tty_readline_handles_editing_and_history` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:13 / 異常:0 → 正常:6 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptTest.tty_readline_reports_canceled_on_ctrl_c` | `pinnedPromptTest.tty_readline_reports_canceled_on_ctrl_c` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:0 / 異常:9 → 正常:0 / 異常:2 | 正常:+0 / 異常:-7 |
| `pinnedPromptTest.tty_readline_with_initial_allows_editing_from_end` | `pinnedPromptTest.tty_readline_with_initial_allows_editing_from_end` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:9 / 異常:0 → 正常:2 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptTest.tty_readline_with_initial_reports_out_of_memory_when_edit_buffer_expansion_fails` | `pinnedPromptTest.tty_readline_with_initial_reports_out_of_memory_when_edit_buffer_expansion_fails` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:14 / 異常:3 → 正常:0 / 異常:3 | 正常:-14 / 異常:+0 |
| `pinnedPromptTest.tty_readline_with_initial_restores_initial_text_after_history` | `pinnedPromptTest.tty_readline_with_initial_restores_initial_text_after_history` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:16 / 異常:0 → 正常:2 / 異常:0 | 正常:-14 / 異常:+0 |
| `pinnedPromptTest.tty_readline_with_initial_returns_initial_text_on_enter` | `pinnedPromptTest.tty_readline_with_initial_returns_initial_text_on_enter` | 方針どおり `prompt_platform_*` を `mock_cplat` へ置き換えたため、端末 API (`tcgetattr`/`tcsetattr`/`sigemptyset`/`sigaction`/`ioctl`/`poll`/`read`) の確認を除外。対応する OS API 確認は `promptLinuxTest` (`enter_and_leave_raw_on_terminal`、`get_size_validates_dimensions_and_fallbacks`、`read_char_*` 等) で実施。 | 正常:9 / 異常:0 → 正常:2 / 異常:0 | 正常:-7 / 異常:+0 |
| `pinnedPromptTest.write_and_printf_handle_arguments_and_short_write` | `pinnedPromptTest.write_and_printf_handle_arguments_and_short_write` | 一致 (変更なし) | 正常:5 / 異常:5 → 正常:5 / 異常:5 | 正常:+0 / 異常:+0 |

##### prompt/promptPlatformTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `promptPlatformTest.acquisition_distinguishes_fallback_and_unrestored_state` | `promptPlatformTest.acquisition_distinguishes_fallback_and_unrestored_state` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptPlatformTest.dimensions_are_validated_independently` | `promptPlatformTest.dimensions_are_validated_independently` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptPlatformTest.failed_size_query_uses_both_defaults` | `promptPlatformTest.failed_size_query_uses_both_defaults` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `promptPlatformTest.tty_requires_both_streams` | `promptPlatformTest.tty_requires_both_streams` | 一致 (変更なし) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |

##### prompt/promptWindowsTest

Linux 環境では対象ケース 0 件 (Windows 環境で `promptWindowsTest` の結果・対応を別途確認すること)。

##### prompt/promptLinuxTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `promptLinuxFailureTest.both_restore_items_are_retried_without_overwriting_saved_state` | `promptLinuxFailureTest.both_restore_items_are_retried_without_overwriting_saved_state` | 一致 (変更なし) | 正常:3 / 異常:6 → 正常:3 / 異常:6 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.init_cancelable_handles_pipe_and_fcntl_failures` | `promptLinuxFailureTest.init_cancelable_handles_pipe_and_fcntl_failures` | 一致 (変更なし) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.mask_failure_rolls_back_before_fallback` | `promptLinuxFailureTest.mask_failure_rolls_back_before_fallback` | 一致 (変更なし) | 正常:1 / 異常:5 → 正常:1 / 異常:5 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.pending_resize_does_not_block_on_input` | `promptLinuxFailureTest.pending_resize_does_not_block_on_input` | 一致 (変更なし) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.read_and_poll_errors_are_distinct_from_timeout` | `promptLinuxFailureTest.read_and_poll_errors_are_distinct_from_timeout` | 一致 (変更なし) | 正常:1 / 異常:5 → 正常:1 / 異常:5 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.read_line_handles_cancel_errors_and_invalid_limit` | `promptLinuxFailureTest.read_line_handles_cancel_errors_and_invalid_limit` | 一致 (変更なし) | 正常:0 / 異常:8 → 正常:0 / 異常:8 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.registration_failure_retains_failed_restoration` | `promptLinuxFailureTest.registration_failure_retains_failed_restoration` | 一致 (変更なし) | 正常:2 / 異常:6 → 正常:2 / 異常:6 | 正常:+0 / 異常:+0 |
| `promptLinuxFailureTest.stop_input_handles_errors_and_eagain` | `promptLinuxFailureTest.stop_input_handles_errors_and_eagain` | 一致 (変更なし) | 正常:1 / 異常:6 → 正常:1 / 異常:6 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.cancel_pipe_init_stop_and_dispose_never_closes_stdin` | `promptLinuxTest.cancel_pipe_init_stop_and_dispose_never_closes_stdin` | 一致 (変更なし) | 正常:10 / 異常:0 → 正常:10 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.columns_use_winsize_and_fallback` | `promptLinuxTest.columns_use_winsize_and_fallback` | 一致 (変更なし) | 正常:2 / 異常:2 → 正常:2 / 異常:2 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.enter_and_leave_raw_on_terminal` | `promptLinuxTest.enter_and_leave_raw_on_terminal` | 今回 `sigemptyset()` 1 回と `sigaction(SIGWINCH)` 2 回を追加 | 正常:6 / 異常:0 → 正常:8 / 異常:0 | 正常:+2 / 異常:+0 |
| `promptLinuxTest.enter_raw_does_nothing_for_non_terminal` | `promptLinuxTest.enter_raw_does_nothing_for_non_terminal` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.enter_raw_does_nothing_when_tcsetattr_fails` | `promptLinuxTest.enter_raw_does_nothing_when_tcsetattr_fails` | 一致 (変更なし) | 正常:1 / 異常:3 → 正常:1 / 異常:3 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.enter_raw_is_ignored_while_already_raw` | `promptLinuxTest.enter_raw_is_ignored_while_already_raw` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.enter_raw_preserves_unrestored_signal_owner` | `promptLinuxTest.enter_raw_preserves_unrestored_signal_owner` | 確認文言を `tcgetattr() が呼び出されないこと。(…)` へ統一 | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| (新規) | `promptLinuxTest.get_size_validates_dimensions_and_fallbacks` | 変更前の移動元から集約して追加 (第 4 節参照) | (なし) → 正常:3 / 異常:8 | 正常:+3 / 異常:+8 |
| `promptLinuxTest.leave_raw_handles_uninstalled_sigwinch_handler` | `promptLinuxTest.leave_raw_handles_uninstalled_sigwinch_handler` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.leave_raw_is_ignored_when_not_raw` | `promptLinuxTest.leave_raw_is_ignored_when_not_raw` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.poll_distinguishes_cancel_pipe_hup_and_errors` | `promptLinuxTest.poll_distinguishes_cancel_pipe_hup_and_errors` | 一致 (変更なし) | 正常:3 / 異常:2 → 正常:3 / 異常:2 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.read_char_nb_reports_timeout` | `promptLinuxTest.read_char_nb_reports_timeout` | 一致 (変更なし) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.read_char_nb_returns_next_byte_when_available` | `promptLinuxTest.read_char_nb_returns_next_byte_when_available` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.read_char_reports_resize_on_interrupted_read` | `promptLinuxTest.read_char_reports_resize_on_interrupted_read` | 今回 `test_prompt_resize_pending() == 0` の確認と `[状態]` コメント修正を反映 | 正常:2 / 異常:2 → 正常:3 / 異常:2 | 正常:+1 / 異常:+0 |
| `promptLinuxTest.read_char_retries_after_interrupt_without_resize` | `promptLinuxTest.read_char_retries_after_interrupt_without_resize` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.read_char_returns_minus1_at_eof` | `promptLinuxTest.read_char_returns_minus1_at_eof` | 一致 (変更なし) | 正常:0 / 異常:3 → 正常:0 / 異常:3 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.read_char_returns_next_byte` | `promptLinuxTest.read_char_returns_next_byte` | 一致 (変更なし) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.read_line_matches_crlf_empty_eof_and_limit_exceeded` | `promptLinuxTest.read_line_matches_crlf_empty_eof_and_limit_exceeded` | 一致 (変更なし) | 正常:10 / 異常:4 → 正常:10 / 異常:4 | 正常:+0 / 異常:+0 |
| `promptLinuxTest.sigwinch_handler_records_pending_resize` | `promptLinuxTest.sigwinch_handler_records_pending_resize` | 一致 (変更なし) | 正常:1 / 異常:0 → 正常:1 / 異常:0 | 正常:+0 / 異常:+0 |
| (新規) | `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` | 変更前の移動元から集約して追加 (第 4 節参照) | (なし) → 正常:9 / 異常:0 | 正常:+9 / 異常:+0 |

#### 残存・保留・Windows で確認すべき点

- **Windows 確認**: `promptWindowsTest` は Linux 環境では 0 件のため、Windows/MSVC で `promptWindowsTest`、`fileIdTest`、`fileTest`、`pathIdentityTest`、`pinnedPromptTest` のビルド・テスト・`.warn`・対応表照合が必要。また `promptWindowsTest.cc:869-870` の `cplat_internal_line_buffer_read` スタブ内の `EXPECT_EQ` 2 行は Linux では実行されないため Windows 側で確認すること。
- **`promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin`**: `line_drained` はテスト補助側の事前条件確認であり `[状態確認]` 相当だが、今回は `[確認_正常系]` として集計されている (正常:8 → 正常:9)。厳密に `[状態確認]` へ戻すかはまとめ役で判断すること。
- **既存別件 (`#define` 改名取り込み)**: `app/cplat/test/src/libcplatTest/regex/regexTest/regexUtf8Fake.cc` (13-15 行) は本件の指示で対象外・未変更 (ユーザー判断待ち)。
- **非 TTY の `errno` 差**: 旧 `pinnedPromptTest.platform_read_helpers_handle_interrupt_and_select_results` は `EAGAIN`、移動先 `promptLinuxTest.read_char_retries_after_interrupt_without_resize` は `EIO` を使用 (本番 `prompt_linux.c` ではどちらも非 EINTR エラーの同一分岐)。

### cplat テスト配置の例外解消 (Q-019: regex) 変更前後ケース対応表

- 作成日: 2026-12-20
- 変更前の基準: `app/cplat/test/src/libcplatTest/regex/regexTest/results/all_tests/summary.md` (2026-12-19 19:14:42 JST)、`regexUtf8Test/results/all_tests/summary.md` (2026-12-19 19:25:45 JST)、`promptLinuxTest/results/all_tests/summary.md` (2026-12-20 22:19:59 JST)
- 変更後の対象: `app/cplat/test/src/libcplatTest/regex/regexTest/`、`regexUtf8Test/`、`prompt/promptLinuxTest/` (Linux 実行結果)
- 方針: `regexTest` から `regexUtf8Fake.cc` / `regexUtf8Fake.h` (本番 `regex_utf8.cc` の改名 `#include` とモード切り替え) を削除し、`regex_utf8.h` の 5 つの内部関数 (Q-020 により名前空間の外の `extern "C"` の関数) (`cplat_internal_regex_utf8_decode`、`cplat_internal_regex_utf8_encode`、`cplat_internal_regex_offset_of_begin`、`cplat_internal_regex_offset_of_end`、`cplat_internal_regex_index_of_offset`) を `mock_cplat` の弱リンク内部関数 mock と `regexTestSupport.h` の補助手順へ置き換える。本物の UTF-8 変換とオフセット写像の確認は `regexUtf8Test` (`regex_utf8.cc` を `TEST_SRCS` に持つ) で行う。

#### スイート別サマリー

| スイート | 変更前 (summary) | 変更後 (summary) | 個別結果 md 数 (前→後) | 備考 |
| --- | --- | --- | --- | --- |
| `regex/regexTest` | 48 件 (PASSED 48 / Warn 0 / Fail 0) | 48 件 (PASSED 48 / Warn 0 / Fail 0) | 48 → 48 | `regexUtf8Fake.{h,cc}` を削除し、`mock_cplat` の内部関数 mock + `regexTestSupport.h` へ移行 (`regex.cc` 行カバレッジ 465/488 = 95%、分岐 442 = 94% を維持) |
| `regex/regexUtf8Test` | 12 件 (PASSED 12 / Warn 0 / Fail 0) | 13 件 (PASSED 13 / Warn 0 / Fail 0) | 12 → 13 | 非 null 空入力・複数バイト幅混在・2 バイト Latin-1 文字の直接検証ケースを 1 件追加 (`regex_utf8.cc` 行カバレッジ 117/117 = 100%、分岐 102 = 92%) |
| `prompt/promptLinuxTest` | 28 件 (PASSED 28 / Warn 0 / Fail 0) | 28 件 (PASSED 28 / Warn 0 / Fail 0) | 28 → 28 | 前回保留点の `line_drained` を `[状態確認]` として `Act` へ移動し、確認件数を 9 → 8 へ戻した (`prompt_linux.c` 行カバレッジ 176/195 = 90%、分岐 148 = 86%) |

#### 今回の変更で差し替え・補足した箇所

| 対象ファイル | ケース名 | 変更内容 | 件数の変化 |
| --- | --- | --- | --- |
| `regexTest/regexCoverageTest.cc` | `regexCoverageTest.public_apis_translate_decode_exceptions` | `test_regex_utf8_set_decode_mode(...)` を `ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_decode(...)).WillByDefault(Invoke(...))` へ置き換え、`ON_CALL` と `[状態]` を `Arrange` / `Arrange_2` / `Arrange_3` に配置 | 正常:0 / 異常:6 (変化なし) |
| `regexTest/regexCoverageTest.cc` | `regexCoverageTest.replace_encode_failure_and_iter_position_past_end` | `test_regex_utf8_set_encode_mode(...)` を `ON_CALL(utf8_mock_.mock(), cplat_internal_regex_utf8_encode(...))` と `utf8_mock_.bind_defaults()` へ置き換え、3 フェーズ (`Arrange`/`Act`/`Assert` と `_2`/`_3`) に整理 | 正常:3 / 異常:2 (変化なし) |
| `regexTest/regexTest.cc` | `regexTest` フィクスチャ全体 (42 ケース) | `RegexTestUtf8Mock utf8_mock_;` メンバーを追加し、全ケースで `mock_cplat` の内部関数 mock 経由の補助手順へ接続 | 変化なし |
| `regexUtf8Test/regexUtf8Test.cc` | `regexUtf8Test.decode_handles_non_null_empty_mixed_widths_and_latin` | 新規追加。`regexTest` の本物モードで入力していた非 null 空文字列 `""`、複数バイト幅混在 `u8"aあ\U0001F600z"` の各コード単位と `offsets`、2 バイト Latin-1 文字 `u8"Ää"` の直接確認を追加 | 正常:+26 / 異常:+0 |
| `promptLinuxTest/promptLinuxTest.cc` | `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` | `line_drained` の確認を `Assert` の `EXPECT_TRUE` (`[確認_正常系]`) から `Act` の `ASSERT_TRUE` (`[状態確認]`) へ移動 | 正常:9 → 正常:8 |

#### 削除されたファイルと置き換え対応

| 変更前のファイル・機能 | 変更後の扱い | 備考 |
| --- | --- | --- |
| `regexTest/regexUtf8Fake.h` (`enum regex_utf8_fake_mode`, `test_regex_utf8_set_decode_mode`, `test_regex_utf8_set_encode_mode`) | 削除 (`rm`) | `mock_cplat` の `ON_CALL` で直接動作・例外を設定 |
| `regexTest/regexUtf8Fake.cc` (`#define` 改名による `prod/libsrc/cplat/regex/regex_utf8.cc` の `#include`) | 削除 (`rm`) | `mock_cplat/regex/mock_cplat_internal_regex_*.cc` (弱リンク内部関数 mock 5 件) と `regexTest/regexTestSupport.h` (`RegexTestUtf8Mock`) に置き換え |

#### 全 3 スイート ケース別対応表

##### regex/regexTest

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `regexCoverageTest.public_apis_translate_decode_exceptions` | `regexCoverageTest.public_apis_translate_decode_exceptions` | モード切り替え関数を `mock_cplat` の `ON_CALL` + `[状態]` (3 フェーズ) へ置換。確認内容は一致 | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `regexCoverageTest.replace_encode_failure_and_iter_position_past_end` | `regexCoverageTest.replace_encode_failure_and_iter_position_past_end` | モード切り替え関数を `mock_cplat` の `ON_CALL` + `bind_defaults()` (3 フェーズ) へ置換。確認内容は一致 | 正常:3 / 異常:2 → 正常:3 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexCoverageTest.traits_cover_remaining_classname_and_isctype_conditions` | `regexCoverageTest.traits_cover_remaining_classname_and_isctype_conditions` | 一致 (`TearDown` は `bind_defaults()` へ変更) | 正常:3 / 異常:7 → 正常:3 / 異常:7 | 正常:+0 / 異常:+0 |
| `regexCoverageTest.syntax_option_and_remaining_class_boundaries` | `regexCoverageTest.syntax_option_and_remaining_class_boundaries` | 一致 (`TearDown` は `bind_defaults()` へ変更) | 正常:3 / 異常:7 → 正常:3 / 異常:7 | 正常:+0 / 異常:+0 |
| `regexCoverageTest.remaining_source_conditions` | `regexCoverageTest.remaining_source_conditions` | 一致 (`TearDown` は `bind_defaults()` へ変更) | 正常:4 / 異常:9 → 正常:4 / 異常:9 | 正常:+0 / 異常:+0 |
| `regexCoverageTest.iter_next_translates_allocation_failure` | `regexCoverageTest.iter_next_translates_allocation_failure` | 一致 (`TearDown` は `bind_defaults()` へ変更) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `regexTest.create_reports_group_count` | `regexTest.create_reports_group_count` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_returns_byte_offsets` | `regexTest.search_returns_byte_offsets` | 一致 (`utf8_mock_` 経由) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_reports_no_match_as_success` | `regexTest.search_reports_no_match_as_success` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.matches_requires_whole_text` | `regexTest.matches_requires_whole_text` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.matches_treats_bmp_character_as_one_character` | `regexTest.matches_treats_bmp_character_as_one_character` | 一致 (`utf8_mock_` 経由。実変換は `regexUtf8Test.decode_japanese_maps_three_bytes_to_one_unit` で確認) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.matches_treats_astral_character_as_two_characters` | `regexTest.matches_treats_astral_character_as_two_characters` | 一致 (`utf8_mock_` 経由。実変換は `regexUtf8Test.decode_astral_maps_one_code_point_to_surrogate_pair` と `decode_encode_cover_two_byte_and_boundary_units` で確認) | 正常:6 / 異常:0 → 正常:6 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_stores_capture_groups` | `regexTest.search_stores_capture_groups` | 一致 (`utf8_mock_` 経由。混在バイト幅オフセットの実変換は `regexUtf8Test.decode_handles_non_null_empty_mixed_widths_and_latin` で補足) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_marks_unmatched_group_as_npos` | `regexTest.search_marks_unmatched_group_as_npos` | 一致 (`utf8_mock_` 経由) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_truncates_groups_to_capacity` | `regexTest.search_truncates_groups_to_capacity` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.create_with_nosub_reports_single_group` | `regexTest.create_with_nosub_reports_single_group` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.icase_folds_ascii_only` | `regexTest.icase_folds_ascii_only` | 一致 (`utf8_mock_` 経由。`u8"Ää"` の実変換は `regexUtf8Test.decode_handles_non_null_empty_mixed_widths_and_latin` で補足) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.create_with_extended_uses_posix_ere` | `regexTest.create_with_extended_uses_posix_ere` | 一致 (`utf8_mock_` 経由) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_supports_ascii_character_classes` | `regexTest.search_supports_ascii_character_classes` | 一致 (`utf8_mock_` 経由。混在バイト幅の実変換は `regexUtf8Test.decode_handles_non_null_empty_mixed_widths_and_latin` で補足) | 正常:6 / 異常:0 → 正常:6 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_from_offset_does_not_treat_offset_as_line_start` | `regexTest.search_from_offset_does_not_treat_offset_as_line_start` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.search_with_anchored_matches_only_at_start_offset` | `regexTest.search_with_anchored_matches_only_at_start_offset` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.create_rejects_invalid_pattern` | `regexTest.create_rejects_invalid_pattern` | 一致 (`utf8_mock_` 経由) | 正常:0 / 異常:4 → 正常:0 / 異常:4 | 正常:+0 / 異常:+0 |
| `regexTest.create_rejects_invalid_flags` | `regexTest.create_rejects_invalid_flags` | 一致 (`utf8_mock_` 経由) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexTest.rejects_invalid_utf8` | `regexTest.rejects_invalid_utf8` | 一致 (`utf8_mock_` 経由。実変換の拒否は `regexUtf8Test.decode_rejects_invalid_utf8` で確認) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexTest.rejects_null_arguments` | `regexTest.rejects_null_arguments` | 一致 (`utf8_mock_` 経由) | 正常:0 / 異常:7 → 正常:0 / 異常:7 | 正常:+0 / 異常:+0 |
| `regexTest.search_rejects_invalid_start_offset` | `regexTest.search_rejects_invalid_start_offset` | 一致 (`utf8_mock_` 経由。境界判定の実変換は `regexUtf8Test.index_of_offset_accepts_code_point_boundary_only` で確認) | 正常:0 / 異常:2 → 正常:0 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexTest.matches_accepts_empty_text` | `regexTest.matches_accepts_empty_text` | 一致 (`utf8_mock_` 経由。非 null 空文字列の実変換は `regexUtf8Test.decode_handles_non_null_empty_mixed_widths_and_latin` で補足) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.reports_error_detail` | `regexTest.reports_error_detail` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:1 → 正常:4 / 異常:1 | 正常:+0 / 異常:+0 |
| `regexTest.replace_substitutes_all_matches` | `regexTest.replace_substitutes_all_matches` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.replace_expands_back_references` | `regexTest.replace_expands_back_references` | 一致 (`utf8_mock_` 経由) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.replace_honors_replace_flags` | `regexTest.replace_honors_replace_flags` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.replace_reports_required_size` | `regexTest.replace_reports_required_size` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:2 → 正常:4 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexTest.iter_enumerates_all_matches` | `regexTest.iter_enumerates_all_matches` | 一致 (`utf8_mock_` 経由) | 正常:9 / 異常:0 → 正常:9 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.iter_terminates_on_empty_matches` | `regexTest.iter_terminates_on_empty_matches` | 一致 (`utf8_mock_` 経由) | 正常:9 / 異常:0 → 正常:9 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.iter_copies_input_text` | `regexTest.iter_copies_input_text` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.split_divides_text_by_matches` | `regexTest.split_divides_text_by_matches` | 一致 (`utf8_mock_` 経由) | 正常:6 / 異常:0 → 正常:6 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.split_keeps_empty_parts_at_boundaries` | `regexTest.split_keeps_empty_parts_at_boundaries` | 一致 (`utf8_mock_` 経由) | 正常:5 / 異常:0 → 正常:5 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.split_returns_whole_text_when_no_match` | `regexTest.split_returns_whole_text_when_no_match` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.split_honors_max_parts` | `regexTest.split_honors_max_parts` | 一致 (`utf8_mock_` 経由) | 正常:4 / 異常:0 → 正常:4 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.split_reports_required_count` | `regexTest.split_reports_required_count` | 一致 (`utf8_mock_` 経由) | 正常:2 / 異常:3 → 正常:2 / 異常:3 | 正常:+0 / 異常:+0 |
| `regexTest.replace_iter_split_reject_null_arguments` | `regexTest.replace_iter_split_reject_null_arguments` | 一致 (`utf8_mock_` 経由) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `regexTest.traits_cover_ascii_classes_and_conversions` | `regexTest.traits_cover_ascii_classes_and_conversions` | 一致 (`utf8_mock_` 経由) | 正常:38 / 異常:4 → 正常:38 / 異常:4 | 正常:+0 / 異常:+0 |
| `regexTest.translate_exception_maps_regex_and_runtime_errors` | `regexTest.translate_exception_maps_regex_and_runtime_errors` | 一致 (`utf8_mock_` 経由) | 正常:0 / 異常:6 → 正常:0 / 異常:6 | 正常:+0 / 異常:+0 |
| `regexTest.option_and_match_flags_cover_basic_optimize_and_boundaries` | `regexTest.option_and_match_flags_cover_basic_optimize_and_boundaries` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.replace_iter_split_reject_limits_and_invalid_encoding` | `regexTest.replace_iter_split_reject_limits_and_invalid_encoding` | 一致 (`utf8_mock_` 経由。不正 UTF-8 の実拒否は `regexUtf8Test.decode_rejects_invalid_utf8` で確認) | 正常:0 / 異常:14 → 正常:0 / 異常:14 | 正常:+0 / 異常:+0 |
| `regexTest.iter_advances_empty_match_over_astral_code_point` | `regexTest.iter_advances_empty_match_over_astral_code_point` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexTest.replace_checks_replacement_limit_and_sed_flag` | `regexTest.replace_checks_replacement_limit_and_sed_flag` | 一致 (`utf8_mock_` 経由) | 正常:2 / 異常:1 → 正常:2 / 異常:1 | 正常:+0 / 異常:+0 |
| `regexTest.split_advances_empty_match_over_astral_code_point` | `regexTest.split_advances_empty_match_over_astral_code_point` | 一致 (`utf8_mock_` 経由) | 正常:3 / 異常:0 → 正常:3 / 異常:0 | 正常:+0 / 異常:+0 |

##### regex/regexUtf8Test

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `regexUtf8Test.decode_ascii_maps_one_byte_to_one_unit` | `regexUtf8Test.decode_ascii_maps_one_byte_to_one_unit` | 一致 (変更なし) | 正常:8 / 異常:0 → 正常:8 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.decode_japanese_maps_three_bytes_to_one_unit` | `regexUtf8Test.decode_japanese_maps_three_bytes_to_one_unit` | 一致 (変更なし) | 正常:7 / 異常:0 → 正常:7 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.decode_astral_maps_one_code_point_to_surrogate_pair` | `regexUtf8Test.decode_astral_maps_one_code_point_to_surrogate_pair` | 一致 (変更なし) | 正常:8 / 異常:0 → 正常:8 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.decode_rejects_invalid_utf8` | `regexUtf8Test.decode_rejects_invalid_utf8` | 一致 (変更なし) | 正常:0 / 異常:5 → 正常:0 / 異常:5 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.encode_restores_original_text` | `regexUtf8Test.encode_restores_original_text` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.encode_rejects_lone_surrogate` | `regexUtf8Test.encode_rejects_lone_surrogate` | 一致 (変更なし) | 正常:0 / 異常:1 → 正常:0 / 異常:1 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.offset_conversion_rounds_inside_surrogate_pair` | `regexUtf8Test.offset_conversion_rounds_inside_surrogate_pair` | 一致 (変更なし) | 正常:2 / 異常:0 → 正常:2 / 異常:0 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.index_of_offset_accepts_code_point_boundary_only` | `regexUtf8Test.index_of_offset_accepts_code_point_boundary_only` | 一致 (変更なし) | 正常:4 / 異常:2 → 正常:4 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.decode_handles_empty_null_and_invalid_trail_inputs` | `regexUtf8Test.decode_handles_empty_null_and_invalid_trail_inputs` | 一致 (変更なし) | 正常:2 / 異常:4 → 正常:2 / 異常:4 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.encode_rejects_incomplete_surrogate_pairs` | `regexUtf8Test.encode_rejects_incomplete_surrogate_pairs` | 一致 (変更なし) | 正常:1 / 異常:2 → 正常:1 / 異常:2 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.offset_helpers_handle_empty_and_out_of_range_indices` | `regexUtf8Test.offset_helpers_handle_empty_and_out_of_range_indices` | 一致 (変更なし) | 正常:6 / 異常:1 → 正常:6 / 異常:1 | 正常:+0 / 異常:+0 |
| `regexUtf8Test.decode_encode_cover_two_byte_and_boundary_units` | `regexUtf8Test.decode_encode_cover_two_byte_and_boundary_units` | 一致 (変更なし) | 正常:6 / 異常:0 → 正常:6 / 異常:0 | 正常:+0 / 異常:+0 |
| (新規追加) | `regexUtf8Test.decode_handles_non_null_empty_mixed_widths_and_latin` | `regexTest.matches_accepts_empty_text`、`search_stores_capture_groups`、`search_supports_ascii_character_classes`、`icase_folds_ascii_only` で本物モード入力だった非 null 空文字列・複数バイト幅混在・`u8"Ää"` の直接確認を追加 | — → 正常:26 / 異常:0 | 正常:+26 / 異常:+0 |

##### prompt/promptLinuxTest (変更ケースのみ)

| 変更前のケース名 | 移動先 (スイート名・ケース名) | 確認内容の差 (概要・状態・手順・期待値) | 件数 (前→後) | 件数差 |
| --- | --- | --- | --- | --- |
| `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` | `promptLinuxTest.stop_input_unblocks_real_pipe_read_line_and_read_char_nb_without_closing_stdin` | `line_drained` を `Assert` の `[確認_正常系]` (`EXPECT_TRUE`) から `Act` の `[状態確認]` (`ASSERT_TRUE`) へ移動 | 正常:9 / 異常:0 → 正常:8 / 異常:0 | 正常:-1 / 異常:+0 |
