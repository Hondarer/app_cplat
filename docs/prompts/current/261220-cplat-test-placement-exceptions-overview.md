<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-20 11:47:00 JST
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

状態: 検討中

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
- 🔁️ 4. 承認された最終仕様に従った作業の実施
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
    - 🔁️ 4.13. `results.md` と `*.c.gcov.md` の比較、`makepart.mk` の重複と本番ソースの取り込みの走査、受入条件との照合 (Q-019 と Q-020 は A で解決。5 つの正規表現の内部関数を extern "C" にして Windows でも mock に差し替わるようにし、対応表の作成と確認の復元を進める) ← **CURRENT**
    - ⏸️ 4.14. 簡易 ADR (`lightadr.md`) の最終確認
    - ⏸️ 4.15. 残課題一覧 (`backlog.md`) の再構築と整理、BL-001 と BL-002 の最終状態の確認

- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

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

更新予定の成果物: 未確定

受入条件: 未確定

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

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
