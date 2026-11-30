<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-11-30 05:34:09 JST
最終更新エージェント: codex
稼働 OS: Linux (WSL)
上流文書: `261127-clock-time-types-backlog.md`
下流文書: `261129-clock-time-types-discussion.md`、`261129-clock-time-types-lightadr.md`、`261129-clock-time-types-design.md`、`261129-clock-time-types-backlog.md`。未作成の場合や削除されている場合があります。
再開手順: agree-before-implement スキルと、この文書、ユーザーが編集した最新版の discussion を読み直し、WBS の CURRENT の項目から再開してください。対象ファイルの差分で実施済みの範囲を確認し、推測で回答を補わないでください。
-->

# 261129 時計・時刻型 全体管理

## 案件の識別

検討 ID: `CPLAT-CLOCK-TIME-TYPES-261129`

検討用 Markdown の版: 16

状態: 最終仕様の版 1 を承認済み、実装中

ユーザーの要求は、11 月 27 日の残課題 BL-001 から BL-004 を、前提合意の手順で具体化することです。  
初回回答で 4 型の導入方針と破壊的変更、承認後の実装・局所検証までの実施を合意しました。既存実装を新 ABI の設計根拠にせず、理想の ABI を設計します。  
2026-11-30 の対話で最終仕様の版 1 への着手承認を受付しました。作業担当は luna xhigh / luna high、管理とレビューは root が担当します。

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔄 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。  
回答の内容に応じて対象と後続作業を見直し、各小項目の着手直前と完了直後に状態を保存します。

- ✅ 1. 前提調査と Q&A
    - ✅ 1.1. 初回質問の作成と元 backlog の継続状況更新
    - ✅ 1.2. 初期作成文書の文章・書式・相対リンクの確認
    - ✅ 1.3. 初回質問への回答の受付と記録: [Q-001](261129-clock-time-types-discussion.md#q-001-今回の到達点) から [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲) の保存済み回答を確認
    - ✅ 1.4. 回答の整合性検証、lightadr への決定記録、元 backlog の随時更新
    - ✅ 1.5. 型名・数値表現・秒尺度・タイム ゾーン・重複と不存在日時の追加 6 問の作成
    - ✅ 1.6. 回答記録と追加質問の文章・書式・リンクの確認
    - ✅ 1.7. 追加質問の回答受付と整合性検証、ADR・元 backlog への反映: [Q-005](261129-clock-time-types-discussion.md#q-005-型名の体系) から [Q-010](261129-clock-time-types-discussion.md#q-010-不存在ローカル日時の扱い) の保存済み回答を検証
    - ✅ 1.8. timespec 互換・うるう秒・先後属性の補足確認と、負値・丸め・オフセット単位の 6 問を作成
    - ✅ 1.9. Q-005 の命名比較の経緯を lightadr へ記録・確認
    - ✅ 1.10. 版 3 の文章・書式・リンクと回答記録の確認
    - ✅ 1.11. 版 3 の回答受付と整合性検証、未解決の元 Q と ADR・元 backlog への反映: [Q-011](261129-clock-time-types-discussion.md#q-011-timespec-互換と共通-abi-の優先関係) から [Q-016](261129-clock-time-types-discussion.md#q-016-utc-オフセットの単位) の保存済み回答を確認
    - ✅ 1.12. ローカル日時のメンバー・年代・夏時間状態、非正規化・範囲超過、待機・演算範囲の 7 問を作成
    - ✅ 1.13. 版 4 の書式・リンク・回答の保存内容と決定記録の確認
    - ✅ 1.14. 版 4 の回答受付と整合性検証、ADR・元 backlog への反映: [Q-017](261129-clock-time-types-discussion.md#q-017-ローカル日時型のレイアウト) から [Q-023](261129-clock-time-types-discussion.md#q-023-基本演算と暦計算の範囲) の保存済み回答を確認
    - ✅ 1.15. 両表現の 32 バイト配置・双方向の遅延計算・年の下限・月末・暦日・失敗時出力の 8 問を作成
    - ✅ 1.16. 版 5 の書式・リンク・回答記録・試案の配置確認結果の確認
    - ✅ 1.17. 版 5 の回答受付と整合性検証、未解決の元 Q と ADR・元 backlog への反映: [Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置) から [Q-031](261129-clock-time-types-discussion.md#q-031-失敗時の出力とキャッシュの保持) の保存済み回答と曜日保持要求を確認
    - ✅ 1.20. 版 6 の書式・リンク・曜日を含む配置試案の確認
    - ✅ 1.21. 版 6 の回答受付と決定記録の更新: [Q-032](261129-clock-time-types-discussion.md#q-032-曜日を含むローカル日時の配置) から [Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) の保存済み回答を確認
    - ✅ 1.22. 版 7 の質問と記録の検証
    - ✅ 1.23. 専用タイムアウト型の質問の失効を確認し、後続の timespan 方針へ統合
    - ✅ 1.24. timespan にゼロ・無期限を統合し、型・演算・公開 API・待機境界・移行の影響を再検討
    - ✅ 1.25. 版 8 の判断履歴・追加質問・書式・リンクの確認
    - ✅ 1.26. timespan 拡張の回答受付と決定記録の更新: [Q-040](261129-clock-time-types-discussion.md#q-040-無期限を持つ-timespan-の表現) から [Q-043](261129-clock-time-types-discussion.md#q-043-待機-api-への時間幅の渡し方) の保存済み回答を確認
    - ✅ 1.18. app 配下の第一者管理ソース コードの時間間隔の全棚卸し (各対象の AGENTS.md と管理区分を確認し、意味・単位・境界・移行方法を記録。読取調査として実施)
        - ✅ 1.18.1. 初期候補 258 ファイルの管理区分の一次分類
        - ✅ 1.18.2. 語句検索・識別子・API 参照を確認し、544 候補の意味と移行方法、46 件の外部・生成物を分類
    - ✅ 1.27. 回答記録と棚卸しの一次分類・書式・リンクの確認
    - ✅ 1.28. [Q-038](261129-clock-time-types-discussion.md#q-038-遅延解決とタイム-ゾーン設定)・[Q-039](261129-clock-time-types-discussion.md#q-039-暦計算の補助機能の範囲) の保存済み回答を確認
    - ✅ 1.29. 待機境界・共有・更新契約の質問と確認
    - ✅ 1.30. [Q-044](261129-clock-time-types-discussion.md#q-044-待機時の有限負値) から [Q-047](261129-clock-time-types-discussion.md#q-047-公開メンバーの更新方法) の保存済み回答と完全補完 API の要求を確認
    - ✅ 1.31. 完全補完・長時間待機・外部表現の確認事項と記録の検証
    - ✅ 1.32. [Q-048](261129-clock-time-types-discussion.md#q-048-完全補完-api-の成功条件) から [Q-050](261129-clock-time-types-discussion.md#q-050-移行時の設定通信の外部表現) の回答と porter 実用投入前の前提を記録
    - ✅ 1.33. 設定の時間幅と通信上の UTC の比較案を作成・確認
    - ✅ 1.34. Q-051 A・Q-052 B の回答を記録
    - ✅ 1.35. OS 境界と公開 API の比較案・受入条件の具体化
        - ✅ 1.35.1. Windows 逆変換と Linux の mktime の仕様を確認
        - ✅ 1.35.2. 移行境界と演算結果の比較案を作成・確認
        - ✅ 1.35.3. 公開 API の型別一覧と引数・結果コードの試案を Q-055 から Q-057 へ記載
        - ✅ 1.35.4. 受入条件と Windows の局所確認結果を記録
    - ✅ 1.37. Q-055 から Q-057 の A を記録
    - ✅ 1.38. 待機 API の統合・OS の規則取得・システム休止時間の比較案を作成
    - ✅ 1.39. Q-058 から Q-060 の A を記録
    - ✅ 1.40. porter の送出時刻と経過時間の通信表現を Q-061 に具体化
    - ✅ 1.41. Q-061 の A を記録し、未回答がないことを確認
    - ✅ 1.36. Q-053・Q-054 の A と移行範囲の補足を記録
    - ✅ 1.19. 型・API・OS 境界・移行・通信表現と受入条件を照合
- ✅ 2. 残懸念の解消 (第 1 ゲート)
    - ✅ 2.1. 全質問と 6 観点に未解決の前提がないことを確認
    - ✅ 2.2. 合意内容と lightadr の一致を確認し、版 16 で第 1 ゲート通過
- ✅ 3. 最終仕様の作成と承認 (第 2 ゲート)
    - ✅ 3.1. `261129-clock-time-types-design.md` の作成と元 backlog の更新
    - ✅ 3.2. API 案・移行計画・受入条件の整合性確認
    - ✅ 3.3. 最終仕様の版 1 に従った成果物作成・更新への承認の受付
- 🔄 4. 承認範囲に従った成果物への反映と検証
    - ✅ 4.1. 担当別の変更ファイルと局所検証手順の WBS への展開
    - 🔄 4.2. 承認された新しい型・API と利用側への反映
        - ✅ 4.2.1. clock_core: clock の公開・内部ヘッダーと実装、clockTest。型配置・整数境界・遅延解決・暦・整形の局所検証
        - ✅ 4.2.2. wait_migration: clock と umbrella を除く cplat/prod、対応する既存 test/src (exportTest を除く)。待機・期限・利用側の局所検証
        - 🔄 4.2.3. integration: mock_cplat と exportTest、porter の設定・通信・利用側、各サンプルと正本文書。通信・設定・各変更箇所の局所検証
        - 🔄 4.2.4. root: 担当変更の仕様照合、依存の統合、検証結果と警告のレビュー ← **CURRENT**
    - 🔄 4.3. 正本文書への恒久的な仕様・設計意図の反映
    - 🔄 4.4. 対象範囲の検証、受入条件との照合
    - ⏸️ 4.5. lightadr の最終確認、残課題の整理、元 backlog の最終更新
- ⏸️ 5. 成果物の承認 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. ユーザーからの「承認」または「完了」の受付

## 対象と参照資料

対象は、時間幅、単調時刻、UTC 時刻、ローカル日時の型体系、ローカル日時の暦計算、timespan によるタイムアウト指定と、app 配下の第一者管理ソース コードの時間間隔の全棚卸し・移行です。  
実装・局所検証までの実施、4 型分離、互換性を制約としない置換、ローカル日時の重複・不存在時刻の解決を初回回答で合意しました。  
第 1 ゲートを通過し、overview、discussion、lightadr、backlog に加えて design を作成します。対象成果物の変更は第 2 ゲートの承認後です。

初回調査で確認した資料は cplat の HEAD `81beff9b` と作業ツリーです。  
現行のヘッダー・実装は新 ABI の設計根拠に使いません。既存利用箇所の確認は、移行対象と検証範囲の特定に限って用います。  
開始時点の runtime/process 関連の未コミット変更は本件の変更に含めません。

- `261127-clock-time-types-backlog.md`: BL-001 から BL-004 の初期案
- `../../functional-spec/clock.md`: 時刻の意味、演算、整形、適用範囲
- `../../coding-guideline.md`: 「標準時刻型」の基本ルールと例外事項
- `../../../prod/include/cplat/clock/clock.h`: 現行の取得・整形・期限 API
- `../../../prod/include/cplat/clock/timespec.h`: 現行の共通型と演算 API (詳細確認は追加 Q&A 時)
- ルートおよび cplat の AGENTS.md: API と仕様・モック・エクスポート確認の同期条件

利用側には porter や string-catalog-sample も含まれるため、移行判断を cplat 内だけで完結させません。  
既存の待機 API の `int timeout_ms`、`struct timespec` を要求する OS 境界、`struct tm` を使う CRT ラッパーの扱いも追加確認します。

## 観点別の確認

Table: 時刻型具体化の確認状況

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 利用側での型の取り違え防止が初期目的。4 型導入を [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針) で合意 |
| 範囲・境界 | 確認済み | C/C++ と他言語・OS・外部 API の境界を合意し、管理対象 544 候補と外部・生成物等 46 候補を一覧化。追加の送出 UTC と経過時間の通信表現は Q-061 の A で確定 |
| 入力・根拠 | 確認済み | 元 backlog と現行 clock 機能仕様・公開ヘッダーを確認。未決定の案を既決事項として扱わない |
| 整合性・依存関係 | 確認済み | 4 型、32 バイトの遅延キャッシュ、公開 API、待機統合、OS 規則の取得、休止時間の除外は Q-060 まで合意。porter の追加メタデータは Q-061 の A と照合済み |
| 実現性・例外 | 確認済み | Linux/GCC の型配置と重複・不存在、Windows の Win32 変換・上限年の周辺・unbiased 時計の取得を局所試案で確認。OS 規則の未対応形式は Q-059 の明示エラー。実装と両 OS の局所テストは第 2 ゲート後に実施 |
| 受入条件・検証 | 確認済み | 型配置、数値境界、遅延キャッシュ、暦、失敗時不変、待機、API の取り違え、利用側の局所検証を表に記録。休止は模擬時計で期限を確認し、実機を休止する検証は通常の局所テストと区別。通信メタデータの形式は Q-061 の回答に対応 |

## 質問一覧

Table: 版 6 までの確認項目

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261129-clock-time-types-discussion.md#q-001-今回の到達点) | 設計までか実装を含めるか | 解決済み | なし | LADR-002 |
| [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針) | 4 型分離を採用するか | 解決済み | BL-001、BL-002、BL-003 | LADR-003 |
| [Q-003](261129-clock-time-types-discussion.md#q-003-既存公開-api-の互換性) | 既存 API の互換性維持 | 解決済み | [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針)、BL-004 | LADR-004 |
| [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲) | オフセットなし日時入力の解決を含めるか | 解決済み | [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針)、BL-003 | LADR-005 |
| [Q-005](261129-clock-time-types-discussion.md#q-005-型名の体系) | 型名の体系 | 解決済み | [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針)、[Q-003](261129-clock-time-types-discussion.md#q-003-既存公開-api-の互換性) | LADR-006 |
| [Q-006](261129-clock-time-types-discussion.md#q-006-時刻値と時間幅の数値表現) | 時刻値と時間幅の数値表現 | 解決済み | [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針)、[Q-003](261129-clock-time-types-discussion.md#q-003-既存公開-api-の互換性) | LADR-010 |
| [Q-007](261129-clock-time-types-discussion.md#q-007-utc-時刻の秒尺度) | UTC 時刻の秒尺度 | 解決済み | [Q-006](261129-clock-time-types-discussion.md#q-006-時刻値と時間幅の数値表現) | LADR-011 |
| [Q-008](261129-clock-time-types-discussion.md#q-008-タイム-ゾーンの対応範囲) | タイム ゾーンの対応範囲 | 解決済み | [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲) | LADR-007 |
| [Q-009](261129-clock-time-types-discussion.md#q-009-重複ローカル日時の選択) | 重複ローカル日時の選択 | 解決済み | [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲)、[Q-008](261129-clock-time-types-discussion.md#q-008-タイム-ゾーンの対応範囲) | LADR-009、LADR-012 |
| [Q-010](261129-clock-time-types-discussion.md#q-010-不存在ローカル日時の扱い) | 不存在ローカル日時の扱い | 解決済み | [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲)、[Q-008](261129-clock-time-types-discussion.md#q-008-タイム-ゾーンの対応範囲) | LADR-008 |
| [Q-011](261129-clock-time-types-discussion.md#q-011-timespec-互換と共通-abi-の優先関係) | timespec 互換と共通 ABI の優先関係 | 解決済み | [Q-003](261129-clock-time-types-discussion.md#q-003-既存公開-api-の互換性)、[Q-006](261129-clock-time-types-discussion.md#q-006-時刻値と時間幅の数値表現) | LADR-010 |
| [Q-012](261129-clock-time-types-discussion.md#q-012-うるう秒の停止時期を踏まえた秒尺度) | うるう秒の停止時期を踏まえた秒尺度 | 解決済み | [Q-007](261129-clock-time-types-discussion.md#q-007-utc-時刻の秒尺度) | LADR-011 |
| [Q-013](261129-clock-time-types-discussion.md#q-013-ローカル日時の先後属性) | ローカル日時の先後属性 | 解決済み | [Q-009](261129-clock-time-types-discussion.md#q-009-重複ローカル日時の選択) | LADR-012 |
| [Q-014](261129-clock-time-types-discussion.md#q-014-負の時間幅の正規化) | 負の時間幅の正規化 | 解決済み | [Q-006](261129-clock-time-types-discussion.md#q-006-時刻値と時間幅の数値表現)、[Q-011](261129-clock-time-types-discussion.md#q-011-timespec-互換と共通-abi-の優先関係) | LADR-013 |
| [Q-015](261129-clock-time-types-discussion.md#q-015-整数単位への変換の丸め) | 整数単位への変換の丸め | 解決済み | [Q-014](261129-clock-time-types-discussion.md#q-014-負の時間幅の正規化) | LADR-014 |
| [Q-016](261129-clock-time-types-discussion.md#q-016-utc-オフセットの単位) | UTC オフセットの単位 | 解決済み | [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲)、[Q-008](261129-clock-time-types-discussion.md#q-008-タイム-ゾーンの対応範囲) | LADR-015 |
| [Q-017](261129-clock-time-types-discussion.md#q-017-ローカル日時型のレイアウト) | ローカル日時型のレイアウト | 解決済み | [Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲)、[Q-013](261129-clock-time-types-discussion.md#q-013-ローカル日時の先後属性)、[Q-016](261129-clock-time-types-discussion.md#q-016-utc-オフセットの単位) | LADR-022 |
| [Q-018](261129-clock-time-types-discussion.md#q-018-ローカル日時の暦と年の範囲) | ローカル日時の暦と年の範囲 | 解決済み | [Q-007](261129-clock-time-types-discussion.md#q-007-utc-時刻の秒尺度)、[Q-012](261129-clock-time-types-discussion.md#q-012-うるう秒の停止時期を踏まえた秒尺度)、[Q-017](261129-clock-time-types-discussion.md#q-017-ローカル日時型のレイアウト) | LADR-023 |
| [Q-019](261129-clock-time-types-discussion.md#q-019-夏時間状態の不明値) | 夏時間状態の不明値 | 解決済み | [Q-009](261129-clock-time-types-discussion.md#q-009-重複ローカル日時の選択)、[Q-013](261129-clock-time-types-discussion.md#q-013-ローカル日時の先後属性)、[Q-017](261129-clock-time-types-discussion.md#q-017-ローカル日時型のレイアウト) | LADR-009 |
| [Q-020](261129-clock-time-types-discussion.md#q-020-非正規化値の受入方針) | 非正規化値の受入方針 | 解決済み | [Q-011](261129-clock-time-types-discussion.md#q-011-timespec-互換と共通-abi-の優先関係)、[Q-014](261129-clock-time-types-discussion.md#q-014-負の時間幅の正規化) | LADR-017 |
| [Q-021](261129-clock-time-types-discussion.md#q-021-範囲超過の通知方針) | 範囲超過の通知方針 | 解決済み | [Q-011](261129-clock-time-types-discussion.md#q-011-timespec-互換と共通-abi-の優先関係)、[Q-015](261129-clock-time-types-discussion.md#q-015-整数単位への変換の丸め) | LADR-018 |
| [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現) | 待機 API のタイムアウト表現 | 変更済み (旧方針) | [Q-001](261129-clock-time-types-discussion.md#q-001-今回の到達点)、[Q-003](261129-clock-time-types-discussion.md#q-003-既存公開-api-の互換性)、[Q-006](261129-clock-time-types-discussion.md#q-006-時刻値と時間幅の数値表現)、[Q-015](261129-clock-time-types-discussion.md#q-015-整数単位への変換の丸め) | LADR-019、LADR-021 |
| [Q-023](261129-clock-time-types-discussion.md#q-023-基本演算と暦計算の範囲) | 基本演算と暦計算の範囲 | 解決済み | [Q-002](261129-clock-time-types-discussion.md#q-002-型分離の採用方針)、[Q-004](261129-clock-time-types-discussion.md#q-004-ローカル日時の構築範囲)、[Q-007](261129-clock-time-types-discussion.md#q-007-utc-時刻の秒尺度)、[Q-012](261129-clock-time-types-discussion.md#q-012-うるう秒の停止時期を踏まえた秒尺度) | LADR-020 |
| [Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置) | 両表現を保持するローカル日時の配置 | 解決済み | [Q-017](261129-clock-time-types-discussion.md#q-017-ローカル日時型のレイアウト)、[Q-019](261129-clock-time-types-discussion.md#q-019-夏時間状態の不明値) | LADR-022 |
| [Q-025](261129-clock-time-types-discussion.md#q-025-ローカル日時の年の下限) | ローカル日時の年の下限 | 解決済み | [Q-018](261129-clock-time-types-discussion.md#q-018-ローカル日時の暦と年の範囲)、[Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置) | LADR-023 |
| [Q-026](261129-clock-time-types-discussion.md#q-026-既知不明状態の符号化) | 既知・不明状態の符号化 | 解決済み | [Q-013](261129-clock-time-types-discussion.md#q-013-ローカル日時の先後属性)、[Q-019](261129-clock-time-types-discussion.md#q-019-夏時間状態の不明値)、[Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置) | LADR-024 |
| [Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api) | 双方向の遅延計算 API | 解決済み | [Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置)、[Q-026](261129-clock-time-types-discussion.md#q-026-既知不明状態の符号化) | LADR-025 |
| [Q-028](261129-clock-time-types-discussion.md#q-028-不存在日時の検出タイミング) | 不存在日時の検出タイミング | 解決済み | [Q-010](261129-clock-time-types-discussion.md#q-010-不存在ローカル日時の扱い)、[Q-017](261129-clock-time-types-discussion.md#q-017-ローカル日時型のレイアウト)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api) | LADR-026 |
| [Q-029](261129-clock-time-types-discussion.md#q-029-月と年の加算での月末処理) | 月と年の加算での月末処理 | 解決済み | [Q-023](261129-clock-time-types-discussion.md#q-023-基本演算と暦計算の範囲)、[Q-025](261129-clock-time-types-discussion.md#q-025-ローカル日時の年の下限) | LADR-027 |
| [Q-030](261129-clock-time-types-discussion.md#q-030-暦日を加える演算の意味) | 暦日を加える演算の意味 | 解決済み | [Q-015](261129-clock-time-types-discussion.md#q-015-整数単位への変換の丸め)、[Q-023](261129-clock-time-types-discussion.md#q-023-基本演算と暦計算の範囲)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api)、[Q-028](261129-clock-time-types-discussion.md#q-028-不存在日時の検出タイミング) | LADR-028 |
| [Q-031](261129-clock-time-types-discussion.md#q-031-失敗時の出力とキャッシュの保持) | 失敗時の出力とキャッシュの保持 | 解決済み | [Q-020](261129-clock-time-types-discussion.md#q-020-非正規化値の受入方針)、[Q-021](261129-clock-time-types-discussion.md#q-021-範囲超過の通知方針)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api)、[Q-028](261129-clock-time-types-discussion.md#q-028-不存在日時の検出タイミング) | LADR-029 |
| [Q-032](261129-clock-time-types-discussion.md#q-032-曜日を含むローカル日時の配置) | 曜日を含むローカル日時の配置 | 解決済み | [Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置)、[Q-025](261129-clock-time-types-discussion.md#q-025-ローカル日時の年の下限) | LADR-022 |
| [Q-033](261129-clock-time-types-discussion.md#q-033-曜日の番号付け) | 曜日の番号付け | 解決済み | [Q-032](261129-clock-time-types-discussion.md#q-032-曜日を含むローカル日時の配置) | LADR-030 |
| [Q-034](261129-clock-time-types-discussion.md#q-034-曜日の既知不明状態) | 曜日の既知・不明状態 | 解決済み | [Q-026](261129-clock-time-types-discussion.md#q-026-既知不明状態の符号化)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api)、[Q-032](261129-clock-time-types-discussion.md#q-032-曜日を含むローカル日時の配置)、[Q-033](261129-clock-time-types-discussion.md#q-033-曜日の番号付け) | LADR-030 |
| [Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) | タイムアウト型の待機種別 | 変更済み (旧方針) | [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現) | LADR-019 |
| [Q-036](261129-clock-time-types-discussion.md#q-036-タイムアウト型の名前と配置) | タイムアウト型の名前と配置 | 失効 | [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現)、[Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) | 未反映 |
| [Q-037](261129-clock-time-types-discussion.md#q-037-有限タイムアウトのゼロと負値) | 有限タイムアウトのゼロと負値 | 失効 | [Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別)、[Q-036](261129-clock-time-types-discussion.md#q-036-タイムアウト型の名前と配置) | 未反映 |
| [Q-038](261129-clock-time-types-discussion.md#q-038-遅延解決とタイム-ゾーン設定) | 遅延解決とタイム ゾーン設定 | 解決済み | [Q-008](261129-clock-time-types-discussion.md#q-008-タイム-ゾーンの対応範囲)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api) | LADR-035 |
| [Q-039](261129-clock-time-types-discussion.md#q-039-暦計算の補助機能の範囲) | 暦計算の補助機能の範囲 | 解決済み | [Q-023](261129-clock-time-types-discussion.md#q-023-基本演算と暦計算の範囲)、[Q-029](261129-clock-time-types-discussion.md#q-029-月と年の加算での月末処理)、[Q-030](261129-clock-time-types-discussion.md#q-030-暦日を加える演算の意味)、[Q-033](261129-clock-time-types-discussion.md#q-033-曜日の番号付け) | LADR-036 |
| [Q-040](261129-clock-time-types-discussion.md#q-040-無期限を持つ-timespan-の表現) | 無期限を持つ timespan の表現 | 解決済み | [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現)、[Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) | LADR-031 |
| [Q-041](261129-clock-time-types-discussion.md#q-041-無期限値に対する演算の範囲) | 無期限値に対する演算の範囲 | 解決済み | [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現)、[Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) | LADR-032 |
| [Q-042](261129-clock-time-types-discussion.md#q-042-ゼロ無期限の公開-api-の形) | ゼロ・無期限の公開 API の形 | 解決済み | [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現)、[Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) | LADR-033 |
| [Q-043](261129-clock-time-types-discussion.md#q-043-待機-api-への時間幅の渡し方) | 待機 API への時間幅の渡し方 | 解決済み | [Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現)、[Q-035](261129-clock-time-types-discussion.md#q-035-タイムアウト型の待機種別) | LADR-034 |
| [Q-044](261129-clock-time-types-discussion.md#q-044-待機時の有限負値) | 待機時の有限負値 | 解決済み | [Q-040](261129-clock-time-types-discussion.md#q-040-無期限を持つ-timespan-の表現)、[Q-043](261129-clock-time-types-discussion.md#q-043-待機-api-への時間幅の渡し方) | LADR-037 |
| [Q-045](261129-clock-time-types-discussion.md#q-045-待機単位への端数の丸め) | 待機単位への端数の丸め | 解決済み | [Q-015](261129-clock-time-types-discussion.md#q-015-整数単位への変換の丸め)、[Q-043](261129-clock-time-types-discussion.md#q-043-待機-api-への時間幅の渡し方) | LADR-038 |
| [Q-046](261129-clock-time-types-discussion.md#q-046-自動キャッシュ更新の同期責務) | 自動キャッシュ更新の同期責務 | 解決済み | [Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api)、[Q-032](261129-clock-time-types-discussion.md#q-032-曜日を含むローカル日時の配置) | LADR-039、LADR-041 |
| [Q-047](261129-clock-time-types-discussion.md#q-047-公開メンバーの更新方法) | 公開メンバーの更新方法 | 解決済み | [Q-024](261129-clock-time-types-discussion.md#q-024-両表現を保持するローカル日時の配置)、[Q-026](261129-clock-time-types-discussion.md#q-026-既知不明状態の符号化)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api)、[Q-038](261129-clock-time-types-discussion.md#q-038-遅延解決とタイム-ゾーン設定) | LADR-040 |
| [Q-048](261129-clock-time-types-discussion.md#q-048-完全補完-api-の成功条件) | 完全補完 API の成功条件 | 解決済み | [Q-019](261129-clock-time-types-discussion.md#q-019-夏時間状態の不明値)、[Q-027](261129-clock-time-types-discussion.md#q-027-双方向の遅延計算-api)、[Q-031](261129-clock-time-types-discussion.md#q-031-失敗時の出力とキャッシュの保持)、[Q-046](261129-clock-time-types-discussion.md#q-046-自動キャッシュ更新の同期責務) | LADR-042 |
| [Q-049](261129-clock-time-types-discussion.md#q-049-長い有限待機の-os-境界) | 長い有限待機の OS 境界 | 解決済み | [Q-021](261129-clock-time-types-discussion.md#q-021-範囲超過の通知方針)、[Q-043](261129-clock-time-types-discussion.md#q-043-待機-api-への時間幅の渡し方)、[Q-045](261129-clock-time-types-discussion.md#q-045-待機単位への端数の丸め) | LADR-043 |
| [Q-050](261129-clock-time-types-discussion.md#q-050-移行時の設定通信の外部表現) | 移行時の設定・通信の外部表現 | 解決済み | [Q-003](261129-clock-time-types-discussion.md#q-003-既存公開-api-の互換性)、[Q-022](261129-clock-time-types-discussion.md#q-022-待機-api-のタイムアウト表現)、[Q-043](261129-clock-time-types-discussion.md#q-043-待機-api-への時間幅の渡し方) | LADR-044 |
| [Q-051](261129-clock-time-types-discussion.md#q-051-設定の時間幅と制御指定の分離) | 設定の時間幅と制御指定の分離 | 解決済み | Q-040、Q-050 | LADR-045 |
| [Q-052](261129-clock-time-types-discussion.md#q-052-通信上の-utc-とメモリ配置の関係) | 通信上の UTC とメモリ配置の関係 | 解決済み | Q-006、Q-050 | LADR-046 |
| [Q-053](261129-clock-time-types-discussion.md#q-053-新しい型へ移行する範囲と単位変換の境界) | 新しい型へ移行する範囲と単位変換の境界 | 解決済み | Q-022、Q-043、Q-051、Q-052 | LADR-047 |
| [Q-054](261129-clock-time-types-discussion.md#q-054-ローカル日時の演算結果とキャッシュ) | ローカル日時の演算結果とキャッシュ | 解決済み | Q-027、Q-030、Q-038、Q-048 | LADR-048 |
| [Q-055](261129-clock-time-types-discussion.md#q-055-時間幅と時刻点の公開-api) | 時間幅と時刻点の公開 API | 解決済み | Q-020、Q-031、Q-040 から Q-043 | LADR-049 |
| [Q-056](261129-clock-time-types-discussion.md#q-056-ローカル日時の公開-api-と先後指定) | ローカル日時の公開 API と先後指定 | 解決済み | Q-013、Q-026、Q-027、Q-039、Q-048、Q-054、Q-055 | LADR-050 |
| [Q-057](261129-clock-time-types-discussion.md#q-057-日時文字列の精度とオフセット) | 日時文字列の精度とオフセット | 解決済み | Q-015、Q-016、Q-031、Q-053 | LADR-051 |
| [Q-058](261129-clock-time-types-discussion.md#q-058-待機-api-の統合と関数名) | 待機 API の統合と関数名 | 解決済み | Q-003、Q-040、Q-043、Q-045、Q-049、Q-055 | LADR-052 |
| [Q-059](261129-clock-time-types-discussion.md#q-059-os-の規則を使ったローカル日時の解決方式) | OS の規則を使ったローカル日時の解決方式 | 解決済み | Q-008、Q-013、Q-025、Q-038、Q-056 | LADR-053 |
| [Q-060](261129-clock-time-types-discussion.md#q-060-単調時計と待機でのシステム休止時間) | 単調時計と待機でのシステム休止時間 | 解決済み | Q-002、Q-045、Q-049、Q-055、Q-058 | LADR-054 |
| [Q-061](261129-clock-time-types-discussion.md#q-061-porter-の追加時刻メタデータの通信表現) | porter の追加時刻メタデータの通信表現 | 解決済み | Q-040、Q-050、Q-052、Q-053、Q-060 | LADR-055 |

## 対象成果物と合意版

最終仕様: [版 1](261129-clock-time-types-design.md) (第 2 ゲートの承認待ち)

第 1 ゲートの合意版: 版 16

第 2 ゲートの承認版: 未承認

更新予定の成果物: 新しい時刻型・API と利用側、機能仕様、規範、API チート シート、モック、エクスポート確認、単体テスト。具体的な対象ファイルと受入条件は後続 Q&A で確定します。  
複数 app や framework の全体テストは、コストを説明して別途確認します。

## 経緯

Table: 案件の進行記録

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-11-29 13:35 | 継続案件の開始 | ユーザーから元 backlog の具体化と agree-before-implement の使用を指示 |
| 2026-11-29 13:43:45 | 初回回答 | Q-001 B、Q-002 A、Q-003 B と補足、Q-004 B を保存済み文書から受付。LADR-002 から LADR-005 に反映 |
| 2026-11-29 | 版 2 の追加質問 | 初回回答を解決済みとし、Q-005 から Q-010 を追加。Gemini 4 Neon の質問案を確認・編集して反映 |
| 2026-11-29 | Q-005 の判断材料の記録 | ユーザーの指示により、Utc と Universal の命名比較を LADR-006 に記録。型名は未決定 |
| 2026-11-29 14:05:09 | 版 2 の回答 | Q-005 B、Q-006 A と補足、Q-007 A と補足、Q-008 A、Q-009 B と補足、Q-010 A を受付。Q-006・Q-007・Q-009 の補足を追加確認 |
| 2026-11-29 | 版 3 の追加質問 | Q-011 から Q-016 を追加。新規 ABI の比較はネイティブ仕様と要求を根拠とし、既存 cplat 実装はひな型にしない |
| 2026-11-29 14:24:20 | 版 3 の回答 | Q-011 から Q-016 の A を受付。元の Q-006・Q-007・Q-009 も解決し、LADR-010 から LADR-015 へ記録 |
| 2026-11-29 (発言時刻未取得) | メンバー名の訂正指示 | 対話での「anbigous の typo は直して」に従って ambiguous に訂正。元の記載と訂正指示を Q-013 と LADR-012 の経緯へ記録 |
| 2026-11-29 | 版 4 の質問 | Q-017 から Q-023 を追加。綴りの再確認はユーザーの訂正指示で不要になったため作成しない |
| 2026-11-29 14:36:55 | 版 4 の回答 | Q-017 B と補足、Q-018 A と補足、Q-019 から Q-022 は A、Q-023 は B を受付。配置と下限は追加確認 |
| 2026-11-29 (発言時刻未取得) | 保持方式と性能の追加指示 | UTC と年月日時分秒の両保持、およびどちらから生成しても反対側を未知のまま保持できる双方向の遅延計算を要求として記録。LADR-016 へ反映 |
| 2026-11-29 | 版 5 の追加質問 | Q-024 から Q-031 を追加。app 全体の時間間隔の棚卸しと移行、暦計算を WBS と対象範囲へ追加 |

| 2026-11-29 14:56:15 JST | 版 5 の回答と曜日保持 | Q-024 から Q-031 を受付。Q-017・Q-018 も解決。公開取得 API は自動キャッシュとし、内部の解決関数は公開しない。曜日保持を追加 |

## 反映と検証の記録

初回の検討文書を作成しました。  
日本語技術文書スキルに従って Gemini 4 Neon に質問案の作成を依頼し、内容を確認したうえで、選択肢と変換責務の説明に反映しました。  
全 4 ファイルの text_style_jp の dry-run で、本文の強制改行と末尾空行だけの変更を確認しました。  
同じファイルへの in-place 整形を実施し、Markdown リンク 17 件の参照先と、全質問の未回答状態・選択肢形式を確認しました。  
コードと正本文書への反映は未着手です。

版 2 では保存済み回答 4 件の回答者・保存時刻・検証結果を記録し、LADR-002 から LADR-005 と元 backlog の BL-001 から BL-004 へ反映しました。  
既存コードの変更は行っていません。

版 2 の書式整形を実施し、ローカル参照リンク 56 件、初回の単一選択 4 件と検証結果、追加の未回答 6 問を確認しました。

版 3 では回答の保存時刻を記録し、Q-005・Q-008・Q-010 を解決済みにしました。  
Q-006・Q-007・Q-009 は選択と補足を原文で保持し、未解決の点を追加 Q へ引き継ぎました。  
LADR-006 を確定した型名へ更新し、LADR-007 から LADR-009 と元 backlog を更新しました。  
Gemini 4 Neon の質問案を確認し、OS の一次仕様と BIPM の決議を参照して質問本文を具体化しました。

版 3 の書式を整形し、ローカル参照リンク 119 件、質問 16 件の順序、保存済みの選択 10 件と回答状態、簡易 ADR の 9 項目を確認しました。

版 4 では Q-011 から Q-016 と元の Q-006・Q-007・Q-009 を解決済みにしました。  
ユーザーの追加指示で補足のメンバー名を ambiguous に訂正し、先後属性の意味は変更していません。  
Gemini 4 Neon の文案を参照し、異常系の通知方針と詳細契約、タイムアウトの表現方式と詳細契約を分離して質問を作成しました。

版 4 の書式を整形し、ローカル参照リンク 206 件、質問 23 件の順序、保存済みの選択 16 件、解決済み 16 問・未回答 7 問、訂正したメンバー名、簡易 ADR の 15 項目を確認しました。

版 5 では Q-019 から Q-023 を解決済みにし、Q-017 と Q-018 の選択・補足・後続の対話指示を保存しました。  
LADR-009 の夏時間 3 状態を確定し、LADR-016 から LADR-021 と元 backlog を更新しました。  
セッション用の独立した C 試案を /tmp で GCC により -std=c11 -Wall -Wextra -Werror でコンパイルし、両表現を持つ候補の sizeof 32・alignof 8・メンバー配置を確認しました。警告はありません。cplat のソースと生成物には反映していません。  
Windows/MSVC の配置は未確認です。採用後の両 OS の ABI 検証へ含める予定です。  
Gemini 4 Neon の質問案を確認し、後続のユーザー指示に合わせて双方向の遅延計算・状態管理を質問へ反映しました。

版 5 の書式を整形し、ローカル参照リンク 297 件、質問 31 件の順序、保存済みの選択 23 件、解決済み 21 問・元の未解決 2 問・追加の未回答 8 問、簡易 ADR の 21 項目を確認しました。

版 6: 回答 8 件と曜日保持要求を記録し、既存 31 問を解決済みにしました。曜日を含む配置・番号・既知状態、タイムアウト種別の 4 問を追加しました。

版 6 の確認: ローカル参照リンク 345 件、既存 31 問の選択と解決済み状態、未回答 4 問を確認しました。曜日追加の 32 バイト案はセッション用 C 試案の GCC 静的検査で sizeof 32、曜日オフセット 27、state オフセット 30 を確認しました。Windows/MSVC は未検証です。

版 7: Q-032 A、Q-033 B、Q-034 A、Q-035 A を受付し、既存 35 問を解決済みにしました。曜日込み配置を LADR-022、曜日番号と既知状態を LADR-030、待機種別を LADR-019 へ反映しました。棚卸しの準備として各 app の AGENTS.md を確認しました。

版 7 の確認: 参照リンク 375 件、解決済み 35 問、未回答 4 問を確認しました。日本語技術文書スキルによる Gemini の質問案を確認し、書式を整形しました。

## timespan を中心とする再検討

ユーザーの訂正に従い、有限・ゼロ・無期限をすべて cplat_timespan の値として公開します。Q-022 と Q-035 の専用型を前提にした判断は旧方針として保持し、Q-036 と Q-037 は失効としました。Q-038 と Q-039 は独立した未回答質問として残します。

Table: 統合による影響と確認事項

| 対象 | 再検討内容 |
| --- | --- |
| timespan の ABI | 16 バイトの予約表現か、型内タグでの拡張か。有限値の負の時間幅を失わないこと |
| 正規化と検証 | 無期限を数値として正規化しない。有限の構築、特殊値の生成、無効値を区別 |
| 演算・比較・変換 | 無期限を許す処理とエラーになる組み合わせを明記。ゼロは通常の有限値 |
| 待機関数 | 引数を timespan に統一し、OS 境界で有限・即時・無期限へ変換。丸めと負値を確認 |
| 時刻点とローカル日時 | 無期限を時刻点として保存しない候補。既決の UTC・単調時刻・曜日込みローカル日時の構成への影響を確認 |
| 移行と検証 | 全 app の時間間隔を分類して移行。モック・エクスポート・文書・境界テストを同期 |

初期棚卸しの検索で候補 258 ファイルを抽出しました (12 app)。生成・外部由来・単位・意味・移行要否の分類は未完了です。候補検索結果はセッション用の /tmp に保存し、既存実装を設計のひな型には使いません。

版 8 の確認: 参照リンク 398 件、旧回答の保持と専用型質問の失効、追加 4 問の未回答状態を確認しました。ゼロ・無期限を同一型で提供する要求と、ABI・演算などの未決定の候補を分けて記録しています。

版 8 の回答: Q-040 から Q-043 の A を記録し解決済みとしました。Q-042 の補足は Q-043 を優先して値返しを許可する明示的な条件として反映し、再質問しません。Q-038 と Q-039 は引き続き未回答です。

## 棚卸しの一次分類

Table: 初期候補 258 ファイルの一次分類

| 区分 | 件数 | 状態 |
| --- | --- | --- |
| 製品ソース・ヘッダー候補 | 105 | 意味・単位・移行要否は確認中 |
| テスト候補 | 135 | 製品と同期する変更、境界検証、意図した数値を区別する必要あり |
| 外部由来 | 9 | Lua 本体 5、SQLite 本体・公開ヘッダー・shell 4。手動変更対象外 |
| スクリプト候補 | 8 | ネイティブ API との境界かツール自体の時間管理かを確認する必要あり |
| 資料内の試案候補 | 1 | 稼働コードとの区別が必要 |

IPC の idle_timeout_ms と io_timeout_ms の設定は 0 が既定値選択です。一方、待機 API の 0 は即時を表すため、同じ整数だからといって一律に timespan のゼロ値へ置換しません。  
IPC の deadline の整数・特殊値、string-catalog-sample のロック待機時間も移行候補です。読み取りは移行範囲の特定に使い、既存の実装方式を新設計の規範にはしません。  
全棚卸しは未完了です。一次分類結果はセッション用 /tmp/cplat-time-audit-classification.json に保存し、再開時は再生成・内容確認を行います。

今回の確認: 参照リンク 412 件と追加 4 問の解決、独立した Q-038・Q-039 の未回答状態を確認しました。棚卸しの一次分類を記録し、全件の意味確認が未完了であることを明記しました。

版 9: Q-038・Q-039 の A を受付し、LADR-035・LADR-036 へ反映しました。既存の有効な質問は解決済みです。待機の負値・端数と、キャッシュの同期・更新責務を 4 問で確認します。OS 依存の変換範囲の調査も継続します。

## OS 境界の調査メモ

[Microsoft の gmtime64_s の仕様](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/gmtime-s-gmtime32-s-gmtime64-s) は変換の上限を西暦 3000 年末としています。型として合意した 9999 年までの値域を、CRT の変換範囲と同一視しません。  
[SystemTimeToTzSpecificLocalTimeEx](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-systemtimetotzspecificlocaltimeex) は動的な夏時間設定を使う変換の候補です。採用方式、ローカルからの逆解決、時差切り替えと対応年代の検証は未完了です。

版 9 の確認: 参照リンク 444 件、Q-038・Q-039 の回答記録と解決済み状態、追加 4 問の未回答状態を確認しました。日本語技術文書スキルの Gemini の質問案を確認し、書式を整形しました。

版 10: Q-044 から Q-047 の A と完全補完 API の追加要求を記録しました。公開 API の完全補完の成功条件と OS の単発上限を超える待機、移行での外部形式の境界を追加確認します。porter の設定の 0 には、即時・無効・上位値継承・OS 既定値の意味があり、通信のセッション時刻にも独自の外部表現があるため、一律に C の構造体へ置き換える移行にはしません。

版 10 の確認: 参照リンク 484 件、保存済み 4 回答の解決状態、追加 3 問の未回答状態と簡易 ADR の 41 項目を確認しました。Gemini の質問案を確認し、完全補完 API の追加自体は確定要求と区別して成功条件を質問しました。

追加回答: Q-048 A、Q-049 A、Q-050 B を保存済み文書から確認しました。LADR-042 から LADR-044 へ記録し、設定・通信形式の互換維持を前提としない移行案を具体化します。porter が実用投入前というユーザーの補足も前提として記録しました。

版 11 では、Q-051 に単位付き文字列と制御指定を分ける設定案、Q-052 にメモリ上の ABI と通信表現を分ける UTC 案を追加しました。どちらも未合意の提案です。

標準 API 名を使った追加検索は 84 ファイルに一致し、初期候補 258 ファイルに含まれない 19 ファイルが見つかりました。  
初期候補との和集合は 277 ファイルですが、これは移行件数ではありません。  
cplat の CRT ヘッダー・bench-io の計測補助、porter の受信ウィンドウ宣言・TCP サンプル、OS 固有テスト、外部 OSS の候補が含まれます。  
select の FD 集合ラッパーなど、検索語への一致だけでは時間引数の変更を必要としないものもあります。  
全棚卸しの完了は宣言せず、各候補の意味と変更要否の確認を継続します。

porter の相互接続試験は bin/interop_matrix.py が Windows と WSL の porter-test を組み合わせて実行する構成でした。設定を生成するスクリプトとそのテストも移行範囲に含めます。現行のセッション時刻は秒 64 ビットとナノ秒 32 ビット、プロトコル バージョンは 4 です。

Gemini による読み取り調査は CLI のコマンド権限で拒否されたため、調査済みの根拠には採用していません。設定・通信の文案レビューはツールを使わない依頼へ切り替えました。

版 11 の文案確認では、Gemini の指摘と照合し、UTC の秒尺度、整数の符号、バイト順、メモリ上の型との分離を質問本文で明示していることを確認しました。最初の文案レビューは時間切れでしたが、再試行では回答を取得しました。

版 12 では Q-051 A・Q-052 B を保存済み回答から確認しました。設定は単位付き文字列と制御指定の分離、通信の UTC は秒・ナノ秒を各 64 ビットへ変更し、プロトコル バージョン更新と旧版拒否を実施する方針です。LADR-045・LADR-046 に記録しました。

### OS の逆変換結果は正しさを検査して採用する

[Windows の TzSpecificLocalTimeToSystemTimeEx の仕様](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-tzspecificlocaltimetosystemtimeex) では、重複時刻は夏時間として、不存在時刻は標準時として変換します。  
したがって、API の成功だけでは不存在の拒否を保証できません。  
候補の UTC をローカルへ再変換し、元の年月日時分秒と一致することを検査する必要があります。  
[GetTimeZoneInformationForYear](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-gettimezoneinformationforyear) の対象年はローカル年であり、年境界で UTC 年をそのまま使わない点も確認しました。

[Linux の mktime の仕様](https://man7.org/linux/man-pages/man3/mktime.3.html) には、存在しない日時の正規化や、夏時間状態を切り替えない時差変更も記載されています。  
夏時間の 0・1 を試す方法だけで、あらゆる歴史上の重複を解決できるとは判断していません。  
OS の規則取得方法と候補の網羅性は、公開 API・受入条件とともに調査を継続します。

Linux の一時 C プログラムを /tmp に作り、GCC の -std=c11 -Wall -Wextra -Werror で警告なくコンパイルしました。  
プロセス内だけに TZ=EST5EDT,M3.2.0,M11.1.0 を設定し、2026-11-01 01:30 が 3600 秒離れた 2 候補へ往復変換できること、2026-03-08 02:30 は両候補とも元の日時へ戻らないことを確認しました。  
UTC0 の 9999-12-31 23:59 も往復変換できました。  
これは実行環境の Linux/glibc の確認であり、Windows や全タイム ゾーンの実証ではありません。  
リポジトリの実装・生成物は変更していません。

### 移行調査で確認した数値の用途

service-sample のサービス停止待機、process-orchestration-sample の公開待機引数と単調期限、string-catalog-sample の共有領域ロックと定期処理を確認しました。  
これらは待機時間と時刻点を区別して移す候補です。  
bench-io の最終測定結果には ns 単位の中央値・最小値・最大値があり、内部の時刻点と統計出力の扱いを区別する必要があります。  
Python の配布物展開・OpenSSL ビルドには time.sleep と time.monotonic、porter のスクリプトには subprocess や queue の秒単位の timeout がありました。  
この境界の扱いを Q-053 として確認します。全候補の意味確認は未完了です。

版 12 の追加質問は Q-053・Q-054 です。  
Q-054 は、生成済みのキャッシュを維持する既決事項に対して、演算で新しい日時を生成した場合の無効化範囲と入力の不変性を具体化する質問です。  
Gemini の質問案レビューを参照し、既決の月末・負値・不存在の検出時期への関係と、演算入力の const 性を補足しました。

版 12 の文書確認: 対象 4 ファイルの dry-run を確認して整形し、相対参照 522 件、質問 54 件の連番、Q-051・Q-052 の解決状態、Q-053・Q-054 の未回答状態、簡易 ADR 46 件、CURRENT が 1 件であることを確認しました。

版 13 では Q-053・Q-054 の A を受付しました。移行対象の中心は C/C++ のアプリであり、設定・通信・他言語は C の構造体へ形式をそろえることを目的にしません。各ツールの適性、解釈のしやすさ、正しい相互運用を優先する補足を LADR-047 に記録しました。LADR-048 に演算結果の遅延キャッシュと const 入力を記録しました。

### Windows の Win32 変換で上限年と時差切り替えを確認

Windows PowerShell から一時的な C# の P/Invoke を実行し、Windows の時刻変換 API を確認しました。  
テストで渡すタイム ゾーン情報だけを指定し、OS のタイム ゾーン設定は変更していません。  
[EnumDynamicTimeZoneInformation](https://learn.microsoft.com/en-us/windows/win32/api/timezoneapi/nf-timezoneapi-enumdynamictimezoneinformation) で取得した Eastern Standard Time の情報を使い、UTC の 9999-12-31 12:00 が同日 07:00 へ変換されることを確認しました。  
2026-11-01 05:30 UTC と 06:30 UTC は、どちらも同じローカルの 01:30 へ変換されました。  
逆変換は前の瞬間である 05:30 UTC を返しました。  
2026-03-08 02:30 の逆変換は 07:30 UTC を返しますが、ローカルへ戻すと 03:30 となるため、往復一致の検査で不存在を拒否する必要があります。  
UTC のゾーン情報で 1969-12-31 23:59 の変換も成功し、1970 年のローカル境界で UTC の秒が負になる設計との間に、この試行上の障害はありませんでした。

結果は /tmp/cplat-clock-win-probe-output.txt、試案は /tmp/cplat-clock-win-probe.ps1 に保存しました。  
この確認は Win32 の方式の実現性を調べるもので、C# の日時型を新しい C ABI の設計根拠にはしていません。  
C/MSVC での新型の配置、全タイム ゾーン・年代での候補の網羅、秒未満の保持、年境界を含む完全な解決手順の検証は未完了です。

### 既決契約から導く局所検証の確認項目

Table: 最終仕様に含める局所検証の試案

| 対象 | 確認する結果 |
| --- | --- |
| ABI | Linux/GCC と Windows/MSVC で 3 型が 16 バイト、ローカル日時が 32 バイト。既決のメンバー配置と既知ビットを静的検査 |
| 時間幅の特殊値 | ゼロ・無期限・有限の -1 ナノ秒を区別。from_parts の数値入力と normalize の特殊値判定を区別 |
| 数値の境界 | INT64_MIN/MAX の付近の桁上がり・借り・否定・単位変換。範囲超過、非正規化、無期限の不許可操作はエラー |
| 遅延キャッシュ | 分解日時からの構築と既知の年などの取得で OS 照会を行わない。UTC からの構築で分解を行わない。既知属性の再取得と完全補完後の取得で追加の解決を行わない |
| 暦と瞬間 | うるう年、月末、負の加算量、年の上下限、暦日加算と固定時間幅加算の差、重複の先後、不存在の拒否、OS 設定変更前後の既知値と未計算値 |
| 失敗時不変 | getter・演算・完全補完・文字列整形で、途中失敗でも全出力と対象の値・状態を維持。入力と出力が同じ場合も確認 |
| 待機 | ゼロ・無期限・有限負値、1 ナノ秒の切り上げ、OS の単発上限付近、長時間の分割、割り込み後も同じ単調期限を維持 |
| 型の取り違え | 異なる時刻型や時間幅を渡す誤用が C/C++ のコンパイル時に検出されることを一時的な不正呼び出し例で確認 |
| 利用側の移行 | cplat のモック・公開エクスポート、porter の設定生成・通信と版の照合、IPC・共有領域・サービス停止待機など影響する局所テストを同期 |

この表は既決の機能と提案中の API に対する確認計画です。  
Q-055 から Q-057 の未回答の提案を採用済みとは扱いません。  
実際のテスト配置・実行コマンドは、最終仕様と対象ファイルが確定した段階で該当スキルに従って展開します。  
全体テストは既存の許可条件に従い、コストの説明と確認を経て実行します。

版 13 の API 案では、Gemini の指摘を参照し、純粋な演算の const 入力と自動補完 getter の更新可能な入力を分けました。  
構築関数と同じ処理の設定関数は重複して追加せず、先後指定の変更だけに専用 API を設ける提案です。  
小数桁の表示精度と、秒単位オフセットの文字列表現は Q-057 に分けました。

版 13 のローカル API 案には、OS 設定変更でキャッシュ内の属性が食い違わないよう、UTC と分解日時を対応付ける際に OS 依存の属性を同じ設定で一括確定する提案を含めました。年月日時分秒の既知値の取得と純粋な暦計算では、この解決を行いません。Q-056 の回答前なので未合意です。

未解決の質問は Q-055・Q-056・Q-057 です。全棚卸しと OS の候補解決の網羅性の確認も残るため、第 1 ゲートは未通過です。

版 13 の確認: 相対参照 541 件、質問 57 件の連番、Q-053・Q-054 の回答記録、追加 3 問の未回答状態、簡易 ADR 48 件、CURRENT が 1 件であることを確認しました。Gemini の追加レビューでは、既決の解決時の設定利用・先後の 0/1・getter の同期責務と、新提案の一括確定時の失敗条件を照合しました。

版 14 では Q-055・Q-056・Q-057 の A を受付し、公開 API、OS に依存する属性の一括確定、先後の選択要求の保持、RFC 3339 の精度と時差の検査を LADR-049 から LADR-051 に記録しました。現在の有効な質問は回答済みです。移行対象の全棚卸しと OS の解決手順の確認を継続します。

### 移行候補を識別子の部分一致と大文字でも再検索

cplat_timespec のような識別子内の文字列と、大文字の単位定数を含む再検索を行いました。  
追加検索は 440 ファイルに一致し、従来の 2 検索と合わせた候補は 453 ファイルです。  
この件数は外部由来・生成物・時刻処理を変更しない箇所も含む候補数であり、移行件数ではありません。

cplat の公開トレース ヘッダー、ハッシュ表の変更時刻、フィルターの公開時刻、porter のパケット処理とピア テーブルなどを追加確認しました。  
トレース・ファイル日時・ハッシュ表の更新時刻は UTC、porter のフロー制御・再送・ヘルス チェックの時刻点は単調時刻、周期と残時間は時間幅へ移す対象です。  
未使用や未受理を数値の 0 で表す箇所は、時刻点の 0 と区別する内部の状態で扱う必要があります。  
CRT の time_t・tm や、OpenSSL のイベント タイムアウトの timeval は外部との境界として確認しました。  
Linux の SCHED_DEADLINE の構造体は、周期開始からの相対期限・実行枠・周期の OS 固有の設定であり、単調時刻の絶対期限と区別します。  
SQLite の namespace ヘッダーなどの生成物と、Lua・SQLite・zlib の外部由来コードを手動で移行する対象にはしません。  
struct-meta の一致には、埋め込み索引の ABI 検査として出力する time_t のサイズ確認もあり、文字列一致だけで稼働時の時間間隔と判断しません。

製品コードの候補は cplat 77、porter 60、process-orchestration-sample 16、string-catalog-sample 5 ファイルでした。  
これらの分類も、意味確認と対象ファイルごとの移行方法の記録を継続します。  
再検索結果は /tmp/cplat-clock-all-candidates-r14i.txt に保存しました。

### 夏時間状態の指定だけでは先後を列挙できない例を確認

一時 C プログラムで Europe/Kyiv の 1990-07-01 01:30 を mktime に渡しました。  
夏時間指定 0 と 1 は、どちらも UTC 秒 646785000 を返しました。  
実行環境の OS の TZif を読み、記載された異なるオフセット 3600・7200・7324・10800・14400 秒を使って UTC 候補を作り、元の分解日時への往復一致を検査しました。  
その結果、646781400 と 646785000 の 2 候補を確認し、どちらも夏時間属性は 1 でした。  
同じ OS の zoneinfo を使う Python の先後指定でも両候補を確認しました。  
C の試案は GCC の -std=c11 -Wall -Wextra -Werror で警告なくコンパイルしています。

この例を根拠に、Q-059 では OS に既存の規則を内部で取得して候補を検査する方式を提案しました。  
OS ごとの履歴データの違いは維持し、タイム ゾーン データの独自配布や任意ゾーンの公開選択 API は含めません。  
採用は未合意です。

### システム休止時間の意味を待機の時計とそろえる

現行の機能仕様と一次資料から、Linux の CLOCK_MONOTONIC と Windows の QPC ではシステム休止時間の扱いが異なることを確認しました。  
Q-060 では、単調時刻と有限待機の両方で意味をそろえる案を確認します。  
Windows の一時 P/Invoke で QueryUnbiasedInterruptTimePrecise を API set 経由で 1000 回取得し、値が逆行しないことを確認しました。  
実際の OS のスリープや休止は行っていないため、休止を挟む動作を実証した結果とは区別します。  
試案と結果は /tmp/cplat-clock-unbiased-probe.ps1 と /tmp/cplat-clock-unbiased-probe-output.txt に保存しました。  
Windows/MSVC のリンクと、対象となる待機の局所検証は実装承認後の確認に含めます。

版 14 の追加確認は Q-058・Q-059・Q-060 です。待機 API の整理、OS の規則による候補解決、単調時計と待機の休止時間の基準をそれぞれ独立に確認します。全棚卸しは未完了のため、検索候補数を実装対象の件数とは扱っていません。

版 14 の質問案は Gemini のレビューと照合し、待機のゼロと期限到達の結果コード、スリープの無期限、通常時刻への先後指定、OS ごとの履歴と TZ 環境変数の扱いを質問本文で区別しました。Q-060 の B には Windows の具体的な取得方式も追記しました。実休止を挟む試験は未実施です。

版 14 の確認: 相対参照 569 件、質問 60 件の連番、Q-055 から Q-057 の回答記録と解決状態、Q-058 から Q-060 の未回答状態、簡易 ADR 51 件、CURRENT が 1 件であることを確認しました。

版 15 では Q-058 から Q-060 の A を受付し、待機 API の統合、OS の規則スナップショットによる候補解決、システム休止時間を除く単調時計と待機を LADR-052 から LADR-054 に記録しました。現在の有効な質問はすべて回答済みです。

### 全検索候補の分類と移行方法

C/C++ の探索では 1930 ファイルを確認対象として識別子と変更 API の参照を検索しました。  
語句検索の 453 ファイルに、識別子の追加検索と統合対象 API の呼び出し元を加えた候補は 590 ファイルです。  
Git の管理対象と無視されていない作業ツリーのファイルを照合した候補は 544 ファイルで、残り 46 ファイルは外部展開物・生成されたテスト用コピーなどとして分離しました。  
以下は分類と移行方法の記録であり、全 544 ファイルを書き換える指定ではありません。  
時間値を持たず呼び出し回数や状態名だけが一致したもの、外部 API の鏡像、言語の境界も区別しています。  
実装時には変更した API と型の残存参照を再検索し、コンパイルによる呼び出し元の検査と局所テストを行います。

Table: 分類ごとの意味・単位・境界と移行方法

| 区分 | 件数 | 意味・単位・境界 | 移行方法 |
| --- | --- | --- | --- |
| 時計・4 型の実装と対応テスト | 26 | 秒とナノ秒。時間幅・単調時刻・UTC・ローカル日時 | 合意済みの型別 API へ置換し、旧汎用型と QPC 依存の検証を整理 |
| cplat の公開一覧とモック集約 | 4 | 型宣言・公開関数・実ライブラリへの委譲 | ヘッダー集約、mock_cplat、エクスポート確認を同じ変更で同期 |
| cplat の待機と内部呼び出し | 93 | ms/us/ns/s の待機幅・単調期限・待機 API 参照 | timespan と単調時刻へ移行。無期限と即時を値指定し、統合後の結果コード処理を確認 |
| トレースの時刻と再試行 | 39 | 記録の UTC、再接続の単調期限、バックオフの時間幅 | 時刻引数を UTC 化。syslog の再接続期限は単調時計へ移す。運用上のバックオフ上限は維持 |
| ファイル日時とそのモック | 9 | POSIX 秒・ナノ秒の UTC、OS のファイル日時との境界 | 公開日時を UTC 型へ置換し、timespec・FILETIME との値変換と範囲検査を境界へ集約 |
| ハッシュ表の変更時刻と設定 | 38 | 変更時刻は UTC。lifetime は時間ではなく世代数 | 日時型と取得 API を更新。世代数・サイズ・設定値を時間幅へ変換しない |
| 文字列フィルターの公開時刻 | 7 | 公開時刻は UTC。未公開は既存の published_revision=0 | 公開日時型を UTC 化し、共有領域の固定幅との対応を明示。版番号による未公開の意味を維持 |
| 計測・ETW 表示のツール | 13 | 開始終了は単調時刻、差分は時間幅、結果出力は ns/ms | 内部計測と待機を新型へ移す。CLI と統計出力は明示的な単位変換。ETW の 100 ns は OS 境界 |
| CRT・Win32・OS 固有設定の境界 | 20 | time_t・tm・stat、Win32 の ms、SCHED_DEADLINE の ns | 互換ラッパーの規約を維持。sys_stat の内部日時は UTC 化。Linux の実行枠・相対期限・周期を時刻点と混同しない |
| OpenSSL の API とモック | 4 | 外部 API の timeval・証明書の時刻 | 外部契約を維持。新しい cplat 型を OpenSSL の関数へ強制しない |
| porter の時間設定 | 11 | ns/us/ms/s と inherit・disabled・os-default の制御指定 | 単位付き文字列と制御種別を分離し、C 側は制御と timespan を保持。解決後の待機値を生成 |
| porter の通信時刻・セッション | 17 | 開始 UTC・送出 UTC・有限のセッション経過時間 | 開始 UTC の 64+64 化は合意済み。追加メタデータは Q-061。明示直列化・版更新・旧版拒否を同期 |
| porter の認証タイマー | 5 | OpenSSL からの相対 timeval、再送と期限の時間幅 | 外部 API 境界で timespan へ変換。内部の単調期限と区別し、単位上限への飽和を廃止 |
| porter の内部期限・待機・状態 | 116 | 単調時刻、時間幅、UTC セッション、待機 API 参照 | 意味ごとに型を分離。未受信・未使用・期限なしは状態で管理し、数値の 0 と区別 |
| porter のベンチマーク・試験ツール | 3 | 内部計測と待機、CLI・ログの明示単位 | C/C++ 側の時刻と待機を移行。出力・CLI は用途に応じた単位を維持して境界で変換 |
| プロセス間通信と親子制御 | 20 | 待機幅と単調期限、0 を既定値選択に使う設定 | 公開待機引数を timespan 化。内部の期限と期限なし状態を分離。設定の既定値選択を即時と混同しない |
| 共有領域・フィルター サンプル | 11 | 排他の待機幅、単調期限、ログの UTC | 待機と記録時刻を型別に移行。独自の整数無期限定数を値生成へ置換 |
| サービスの周期処理 | 2 | 停止要求を待つ周期の時間幅 | 統合後の待機 API に timespan を渡し、停止と時間切れを結果コードで扱う |
| porter の設定生成スクリプトとテスト | 5 | 設定の時間単位と、ツール自体の秒単位待機 | 生成する設定キーと値を同期。subprocess・queue などはその API の秒単位を維持 |
| 他言語のツールとテスト | 14 | Python などの標準 API の時間・待機・計測 | 各言語の表現を維持し、C の構造体を導入しない。単位と境界の整合を確認 |
| C++ 標準ライブラリのテスト補助 | 1 | condition_variable に渡す chrono::seconds | 標準 API の境界の強い型を維持。cjson へ不要な cplat 依存を追加しない |
| 外部 API の鏡像・型幅・世代数 | 8 | SQLite の元 API、time_t の ABI 検査、世代寿命 | 外部契約と C 型の内省を維持。世代数を時間へ変換しない |
| モックの呼び出し回数 | 59 | Google Mock の Times。経過時間ではない | 時刻型の変更対象外。依存するテスト補助が変わる場合は局所検証へ含める |
| エラー名・状態・待機方式の識別 | 13 | TIMEOUT や MSG_DONTWAIT の識別。時間値ではない | 識別子の一致だけでは変更しない。新しい時刻 API は既存の共通結果コードを利用 |
| キャンセル ハンドルの管理 | 5 | 作成・解除・破棄であり待機時間の引数はない | この API 自体の時刻型変更は不要。関連する待機側の移行を検証 |
| ファイル コピーのコード例 | 1 | ファイル更新日時の UTC | 公開型と比較 API の例示を同期。試案を稼働する製品コードと区別 |

Table: 管理対象候補と分類の対応

| ファイル | 区分 |
| --- | --- |
| [app/c-modernization-kit/.agents/skills/release-tag/scripts/release.py](../../../../c-modernization-kit/.agents/skills/release-tag/scripts/release.py) | 他言語のツールとテスト |
| [app/calc/test/src/cmd/addTest/addTest.cc](../../../../calc/test/src/cmd/addTest/addTest.cc) | モックの呼び出し回数 |
| [app/calc/test/src/cmd/calcTest/calcTest.cc](../../../../calc/test/src/cmd/calcTest/calcTest.cc) | モックの呼び出し回数 |
| [app/calc/test/src/cmd/shared-and-static-calcTest/shared-and-static-calcTest.cc](../../../../calc/test/src/cmd/shared-and-static-calcTest/shared-and-static-calcTest.cc) | モックの呼び出し回数 |
| [app/calc/test/src/libcalcbaseTest/subtractTest/subtractTest.cc](../../../../calc/test/src/libcalcbaseTest/subtractTest/subtractTest.cc) | モックの呼び出し回数 |
| [app/cjson/bin_internal/extract_package.py](../../../../cjson/bin_internal/extract_package.py) | 他言語のツールとテスト |
| [app/cjson/bin_test/test_extract_package.py](../../../../cjson/bin_test/test_extract_package.py) | 他言語のツールとテスト |
| [app/cjson/test/src/cmd/cjsonTest/cjsonJsoncTest.cc](../../../../cjson/test/src/cmd/cjsonTest/cjsonJsoncTest.cc) | C++ 標準ライブラリのテスト補助 |
| [app/cplat/docs/proposals/file_copy_sample.c](../../proposals/file_copy_sample.c) | ファイル コピーのコード例 |
| [app/cplat/prod/include/cplat.h](../../../prod/include/cplat.h) | cplat の公開一覧とモック集約 |
| [app/cplat/prod/include/cplat/base/error.h](../../../prod/include/cplat/base/error.h) | エラー名・状態・待機方式の識別 |
| [app/cplat/prod/include/cplat/base/result.h](../../../prod/include/cplat/base/result.h) | エラー名・状態・待機方式の識別 |
| [app/cplat/prod/include/cplat/base/shared_lib_lifecycle.h](../../../prod/include/cplat/base/shared_lib_lifecycle.h) | エラー名・状態・待機方式の識別 |
| [app/cplat/prod/include/cplat/base/wait.h](../../../prod/include/cplat/base/wait.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include/cplat/clock/clock.h](../../../prod/include/cplat/clock/clock.h) | 時計・4 型の実装と対応テスト |
| [app/cplat/prod/include/cplat/clock/timespec.h](../../../prod/include/cplat/clock/timespec.h) | 時計・4 型の実装と対応テスト |
| [app/cplat/prod/include/cplat/crt/crt.h](../../../prod/include/cplat/crt/crt.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include/cplat/crt/file.h](../../../prod/include/cplat/crt/file.h) | ファイル日時とそのモック |
| [app/cplat/prod/include/cplat/crt/select.h](../../../prod/include/cplat/crt/select.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include/cplat/crt/sys/stat.h](../../../prod/include/cplat/crt/sys/stat.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include/cplat/crt/time.h](../../../prod/include/cplat/crt/time.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include/cplat/hashtable/hashtable.h](../../../prod/include/cplat/hashtable/hashtable.h) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/include/cplat/net/socket.h](../../../prod/include/cplat/net/socket.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include/cplat/runtime/process.h](../../../prod/include/cplat/runtime/process.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include/cplat/runtime/process_priority_linux.h](../../../prod/include/cplat/runtime/process_priority_linux.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include/cplat/runtime/process_priority_windows.h](../../../prod/include/cplat/runtime/process_priority_windows.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include/cplat/service/service.h](../../../prod/include/cplat/service/service.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include/cplat/string_catalog/filter.h](../../../prod/include/cplat/string_catalog/filter.h) | 文字列フィルターの公開時刻 |
| [app/cplat/prod/include/cplat/sync/sync.h](../../../prod/include/cplat/sync/sync.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include/cplat/trace/etw.h](../../../prod/include/cplat/trace/etw.h) | トレースの時刻と再試行 |
| [app/cplat/prod/include/cplat/trace/syslog.h](../../../prod/include/cplat/trace/syslog.h) | トレースの時刻と再試行 |
| [app/cplat/prod/include/cplat/trace/trace_file.h](../../../prod/include/cplat/trace/trace_file.h) | トレースの時刻と再試行 |
| [app/cplat/prod/include/cplat/trace/tracer.h](../../../prod/include/cplat/trace/tracer.h) | トレースの時刻と再試行 |
| [app/cplat/prod/include/cplat/win32/win32.h](../../../prod/include/cplat/win32/win32.h) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/include_internal/cplat/clock/filetime_conv.h](../../../prod/include_internal/cplat/clock/filetime_conv.h) | 時計・4 型の実装と対応テスト |
| [app/cplat/prod/include_internal/cplat/console/console_internal.h](../../../prod/include_internal/cplat/console/console_internal.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include_internal/cplat/runtime/process_internal.h](../../../prod/include_internal/cplat/runtime/process_internal.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include_internal/cplat/service/service_internal.h](../../../prod/include_internal/cplat/service/service_internal.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/include_internal/cplat/trace/backends/file/trace_file_internal.h](../../../prod/include_internal/cplat/trace/backends/file/trace_file_internal.h) | トレースの時刻と再試行 |
| [app/cplat/prod/include_internal/cplat/trace/trace_common.h](../../../prod/include_internal/cplat/trace/trace_common.h) | トレースの時刻と再試行 |
| [app/cplat/prod/libsrc/cplat/argparser/argparser.c](../../../prod/libsrc/cplat/argparser/argparser.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/base/error.c](../../../prod/libsrc/cplat/base/error.c) | エラー名・状態・待機方式の識別 |
| [app/cplat/prod/libsrc/cplat/base/error_message.c](../../../prod/libsrc/cplat/base/error_message.c) | エラー名・状態・待機方式の識別 |
| [app/cplat/prod/libsrc/cplat/base/result.c](../../../prod/libsrc/cplat/base/result.c) | エラー名・状態・待機方式の識別 |
| [app/cplat/prod/libsrc/cplat/clock/clock.c](../../../prod/libsrc/cplat/clock/clock.c) | 時計・4 型の実装と対応テスト |
| [app/cplat/prod/libsrc/cplat/clock/clock_internal.h](../../../prod/libsrc/cplat/clock/clock_internal.h) | 時計・4 型の実装と対応テスト |
| [app/cplat/prod/libsrc/cplat/clock/timespec.c](../../../prod/libsrc/cplat/clock/timespec.c) | 時計・4 型の実装と対応テスト |
| [app/cplat/prod/libsrc/cplat/console/console.c](../../../prod/libsrc/cplat/console/console.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/crt/file_timestamp.c](../../../prod/libsrc/cplat/crt/file_timestamp.c) | ファイル日時とそのモック |
| [app/cplat/prod/libsrc/cplat/crt/sys_stat.c](../../../prod/libsrc/cplat/crt/sys_stat.c) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/libsrc/cplat/crt/time.c](../../../prod/libsrc/cplat/crt/time.c) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable.h](../../../prod/libsrc/cplat/hashtable/hashtable.h) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable_create.c](../../../prod/libsrc/cplat/hashtable/hashtable_create.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable_grow.c](../../../prod/libsrc/cplat/hashtable/hashtable_grow.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable_layout.c](../../../prod/libsrc/cplat/hashtable/hashtable_layout.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable_modify.c](../../../prod/libsrc/cplat/hashtable/hashtable_modify.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable_query.c](../../../prod/libsrc/cplat/hashtable/hashtable_query.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/hashtable/hashtable_validate.c](../../../prod/libsrc/cplat/hashtable/hashtable_validate.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/libsrc/cplat/net/socket_linux.c](../../../prod/libsrc/cplat/net/socket_linux.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/net/socket_watch_linux.c](../../../prod/libsrc/cplat/net/socket_watch_linux.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/net/socket_watch_windows.c](../../../prod/libsrc/cplat/net/socket_watch_windows.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/net/socket_windows.c](../../../prod/libsrc/cplat/net/socket_windows.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/prompt/pinned_prompt.c](../../../prod/libsrc/cplat/prompt/pinned_prompt.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/prompt/prompt.c](../../../prod/libsrc/cplat/prompt/prompt.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/prompt/prompt_linux.c](../../../prod/libsrc/cplat/prompt/prompt_linux.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/prompt/prompt_platform.h](../../../prod/libsrc/cplat/prompt/prompt_platform.h) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/prompt/prompt_windows.c](../../../prod/libsrc/cplat/prompt/prompt_windows.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/runtime/abort.c](../../../prod/libsrc/cplat/runtime/abort.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/runtime/elevated_process.c](../../../prod/libsrc/cplat/runtime/elevated_process.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/runtime/memory_lock.c](../../../prod/libsrc/cplat/runtime/memory_lock.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/runtime/process.c](../../../prod/libsrc/cplat/runtime/process.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/runtime/process_priority_linux.c](../../../prod/libsrc/cplat/runtime/process_priority_linux.c) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/libsrc/cplat/runtime/process_priority_windows.c](../../../prod/libsrc/cplat/runtime/process_priority_windows.c) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/libsrc/cplat/runtime/shutdown.c](../../../prod/libsrc/cplat/runtime/shutdown.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/runtime/sym_loader_resolve.c](../../../prod/libsrc/cplat/runtime/sym_loader_resolve.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/service/service.c](../../../prod/libsrc/cplat/service/service.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/service/service_linux.c](../../../prod/libsrc/cplat/service/service_linux.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/service/service_linux_events.c](../../../prod/libsrc/cplat/service/service_linux_events.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/service/service_windows.c](../../../prod/libsrc/cplat/service/service_windows.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/string_catalog/filter/filter.h](../../../prod/libsrc/cplat/string_catalog/filter/filter.h) | 文字列フィルターの公開時刻 |
| [app/cplat/prod/libsrc/cplat/string_catalog/filter/filter_describe.c](../../../prod/libsrc/cplat/string_catalog/filter/filter_describe.c) | 文字列フィルターの公開時刻 |
| [app/cplat/prod/libsrc/cplat/string_catalog/filter/filter_slot.c](../../../prod/libsrc/cplat/string_catalog/filter/filter_slot.c) | 文字列フィルターの公開時刻 |
| [app/cplat/prod/libsrc/cplat/string_catalog/filter/filter_source.c](../../../prod/libsrc/cplat/string_catalog/filter/filter_source.c) | 文字列フィルターの公開時刻 |
| [app/cplat/prod/libsrc/cplat/sync/sync_linux.c](../../../prod/libsrc/cplat/sync/sync_linux.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/sync/sync_windows.c](../../../prod/libsrc/cplat/sync/sync_windows.c) | cplat の待機と内部呼び出し |
| [app/cplat/prod/libsrc/cplat/trace/backends/etw/trace_etw_session.c](../../../prod/libsrc/cplat/trace/backends/etw/trace_etw_session.c) | トレースの時刻と再試行 |
| [app/cplat/prod/libsrc/cplat/trace/backends/file/trace_file.c](../../../prod/libsrc/cplat/trace/backends/file/trace_file.c) | トレースの時刻と再試行 |
| [app/cplat/prod/libsrc/cplat/trace/backends/syslog/trace_syslog.c](../../../prod/libsrc/cplat/trace/backends/syslog/trace_syslog.c) | トレースの時刻と再試行 |
| [app/cplat/prod/libsrc/cplat/trace/trace_common.c](../../../prod/libsrc/cplat/trace/trace_common.c) | トレースの時刻と再試行 |
| [app/cplat/prod/libsrc/cplat/trace/tracer.c](../../../prod/libsrc/cplat/trace/tracer.c) | トレースの時刻と再試行 |
| [app/cplat/prod/libsrc/cplat/win32/file_api.c](../../../prod/libsrc/cplat/win32/file_api.c) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/prod/src/cmd/bench-hashtable/bench-hashtable.c](../../../prod/src/cmd/bench-hashtable/bench-hashtable.c) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/bench-io/bench-io.c](../../../prod/src/cmd/bench-io/bench-io.c) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/bench-io/bench_report.c](../../../prod/src/cmd/bench-io/bench_report.c) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/bench-io/bench_timer.c](../../../prod/src/cmd/bench-io/bench_timer.c) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/bench-io/bench_timer.h](../../../prod/src/cmd/bench-io/bench_timer.h) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/bench-tracer/bench-tracer.c](../../../prod/src/cmd/bench-tracer/bench-tracer.c) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/etw-viewer/etw-viewer.c](../../../prod/src/cmd/etw-viewer/etw-viewer.c) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/etw-viewer/etw-viewer.h](../../../prod/src/cmd/etw-viewer/etw-viewer.h) | 計測・ETW 表示のツール |
| [app/cplat/prod/src/cmd/hashtable-required-size/hashtable-required-size.c](../../../prod/src/cmd/hashtable-required-size/hashtable-required-size.c) | ハッシュ表の変更時刻と設定 |
| [app/cplat/prod/src/cmd/pinned-prompt/pinned-prompt.c](../../../prod/src/cmd/pinned-prompt/pinned-prompt.c) | cplat の待機と内部呼び出し |
| [app/cplat/test/include/mock_cplat.h](../../../test/include/mock_cplat.h) | cplat の公開一覧とモック集約 |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_format_realtime_iso8601_local.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_format_realtime_iso8601_local.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_format_realtime_iso8601_utc.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_format_realtime_iso8601_utc.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_get_monotonic.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_get_monotonic.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_get_monotonic_ms.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_get_monotonic_ms.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_get_realtime.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_get_realtime.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_get_realtime_deadline_ms.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_get_realtime_deadline_ms.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_clock_get_realtime_utc.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_clock_get_realtime_utc.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_add.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_add.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_add_ms.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_add_ms.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_cmp.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_cmp.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_diff_ms.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_diff_ms.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_from_native.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_from_native.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_normalize.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_normalize.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_sub.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_sub.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/clock/mock_cplat_timespec_to_native.cc](../../../test/libsrc/mock_cplat/clock/mock_cplat_timespec_to_native.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_ctime.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_ctime.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_file_get_modified_timestamp.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_file_get_modified_timestamp.cc) | ファイル日時とそのモック |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_file_get_path_modified_timestamp.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_file_get_path_modified_timestamp.cc) | ファイル日時とそのモック |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_file_set_modified_timestamp.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_file_set_modified_timestamp.cc) | ファイル日時とそのモック |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_file_set_path_modified_timestamp.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_file_set_path_modified_timestamp.cc) | ファイル日時とそのモック |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_gmtime.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_gmtime.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/crt/mock_cplat_localtime.cc](../../../test/libsrc/mock_cplat/crt/mock_cplat_localtime.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_ref.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_ref.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_ref_with_key_length.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_ref_with_key_length.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_val.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_val.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_val_with_key_length.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_find_timestamp_val_with_key_length.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_table_timestamp_ref.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_table_timestamp_ref.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_table_timestamp_val.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_table_timestamp_val.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_timestamp_ref.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_timestamp_ref.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_timestamp_val.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_get_timestamp_val.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_insert_direct.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_insert_direct.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_insert_direct_with_key_length.cc](../../../test/libsrc/mock_cplat/hashtable/mock_cplat_hashtable_insert_direct_with_key_length.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/libsrc/mock_cplat/mock_cplat.cc](../../../test/libsrc/mock_cplat/mock_cplat.cc) | cplat の公開一覧とモック集約 |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_set_multicast_ttl.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_set_multicast_ttl.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_timed_wait_readable.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_timed_wait_readable.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_timed_wait_readable_multi.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_timed_wait_readable_multi.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_timed_wait_writable.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_timed_wait_writable.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_create.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_create.cc) | キャンセル ハンドルの管理 |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_dispose.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_dispose.cc) | キャンセル ハンドルの管理 |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_reset.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_reset.cc) | キャンセル ハンドルの管理 |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_signal.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_cancel_signal.cc) | キャンセル ハンドルの管理 |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_readable.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_readable.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_readable_multi.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_readable_multi.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_wait_writable.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_wait_writable.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_watch_connect.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_watch_connect.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_watch_recv_all.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_watch_recv_all.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_watch_send_all.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_watch_send_all.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_watch_wait_readable_multi.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_watch_wait_readable_multi.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/net/mock_cplat_socket_watch_wait_writable.cc](../../../test/libsrc/mock_cplat/net/mock_cplat_socket_watch_wait_writable.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_priority_linux_get_deadline.cc](../../../test/libsrc/mock_cplat/runtime/mock_cplat_process_priority_linux_get_deadline.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_priority_linux_set_deadline.cc](../../../test/libsrc/mock_cplat/runtime/mock_cplat_process_priority_linux_set_deadline.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_run_sync.cc](../../../test/libsrc/mock_cplat/runtime/mock_cplat_process_run_sync.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_timed_run_sync.cc](../../../test/libsrc/mock_cplat/runtime/mock_cplat_process_timed_run_sync.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_timed_wait.cc](../../../test/libsrc/mock_cplat/runtime/mock_cplat_process_timed_wait.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/runtime/mock_cplat_process_wait.cc](../../../test/libsrc/mock_cplat/runtime/mock_cplat_process_wait.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/service/mock_cplat_service_wait_for_stop.cc](../../../test/libsrc/mock_cplat/service/mock_cplat_service_wait_for_stop.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/sync/mock_cplat_sleep_ms.cc](../../../test/libsrc/mock_cplat/sync/mock_cplat_sleep_ms.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/sync/mock_cplat_sync.cc](../../../test/libsrc/mock_cplat/sync/mock_cplat_sync.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_syslog_sink_write.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_syslog_sink_write.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_trace_file_sink_write.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_trace_file_sink_write.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_call_next_hook.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_call_next_hook.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_vwrite_hexf_at.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_vwrite_hexf_at.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_vwritef_at.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_vwritef_at.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_write.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_write.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_hex.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_hex.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_hex_with_source.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_hex_with_source.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_hexf.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_hexf.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_with_source.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_write_with_source.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/trace/mock_cplat_tracer_writef.cc](../../../test/libsrc/mock_cplat/trace/mock_cplat_tracer_writef.cc) | トレースの時刻と再試行 |
| [app/cplat/test/libsrc/mock_cplat/win32/mock_CreateNamedPipeU.cc](../../../test/libsrc/mock_cplat/win32/mock_CreateNamedPipeU.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/libsrc/stub_cplat/stub_trace_common.c](../../../test/libsrc/stub_cplat/stub_trace_common.c) | トレースの時刻と再試行 |
| [app/cplat/test/src/benchTimerTest/benchTimerTest.cc](../../../test/src/benchTimerTest/benchTimerTest.cc) | 計測・ETW 表示のツール |
| [app/cplat/test/src/benchTimerTest/bench_timer.inject.c](../../../test/src/benchTimerTest/bench_timer.inject.c) | 計測・ETW 表示のツール |
| [app/cplat/test/src/benchTimerTest/bench_timer.inject.h](../../../test/src/benchTimerTest/bench_timer.inject.h) | 計測・ETW 表示のツール |
| [app/cplat/test/src/cmd/argparser-sampleTest/argparser-sampleTest.cc](../../../test/src/cmd/argparser-sampleTest/argparser-sampleTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/cmd/bench-hashtableTest/bench-hashtableTest.cc](../../../test/src/cmd/bench-hashtableTest/bench-hashtableTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/cmd/bench-ioTest/bench-ioTest.cc](../../../test/src/cmd/bench-ioTest/bench-ioTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/cmd/bench-tracerTest/bench-tracerTest.cc](../../../test/src/cmd/bench-tracerTest/bench-tracerTest.cc) | 計測・ETW 表示のツール |
| [app/cplat/test/src/cmd/compress-cliTest/compress-cliTest.cc](../../../test/src/cmd/compress-cliTest/compress-cliTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/cmd/etw-viewerTest/etw-viewerTest.cc](../../../test/src/cmd/etw-viewerTest/etw-viewerTest.cc) | 計測・ETW 表示のツール |
| [app/cplat/test/src/cmd/eventlog-registerTest/eventlog-registerTest.cc](../../../test/src/cmd/eventlog-registerTest/eventlog-registerTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/cmd/hashtable-required-sizeTest/hashtable-required-sizeTest.cc](../../../test/src/cmd/hashtable-required-sizeTest/hashtable-required-sizeTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/cmd/pinned-promptTest/pinned-promptTest.cc](../../../test/src/cmd/pinned-promptTest/pinned-promptTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/cmd/show-ui-languageTest/show-ui-languageTest.cc](../../../test/src/cmd/show-ui-languageTest/show-ui-languageTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/cmd/trace-cliTest/trace-cliTest.cc](../../../test/src/cmd/trace-cliTest/trace-cliTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/integration/hashtable/hashtableIntegrationTest/hashtableIntegrationTest.cc](../../../test/src/integration/hashtable/hashtableIntegrationTest/hashtableIntegrationTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/integration/trace/etwSessionIntegrationTest/etwSessionIntegrationTest.cc](../../../test/src/integration/trace/etwSessionIntegrationTest/etwSessionIntegrationTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/argparser/argparserTest/argparserAllocFailureTest.cc](../../../test/src/libcplatTest/argparser/argparserTest/argparserAllocFailureTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/argparser/argparserTest/argparserTest.cc](../../../test/src/libcplatTest/argparser/argparserTest/argparserTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/base/errorMessageTest/errorMessageTest.cc](../../../test/src/libcplatTest/base/errorMessageTest/errorMessageTest.cc) | エラー名・状態・待機方式の識別 |
| [app/cplat/test/src/libcplatTest/base/errorTest/errorTest.cc](../../../test/src/libcplatTest/base/errorTest/errorTest.cc) | エラー名・状態・待機方式の識別 |
| [app/cplat/test/src/libcplatTest/base/resultTest/resultTest.cc](../../../test/src/libcplatTest/base/resultTest/resultTest.cc) | エラー名・状態・待機方式の識別 |
| [app/cplat/test/src/libcplatTest/clock/clockTest/clockMonotonicQpcTest.cc](../../../test/src/libcplatTest/clock/clockTest/clockMonotonicQpcTest.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/src/libcplatTest/clock/clockTest/clockResidualTest.cc](../../../test/src/libcplatTest/clock/clockTest/clockResidualTest.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/src/libcplatTest/clock/clockTest/clockTest.cc](../../../test/src/libcplatTest/clock/clockTest/clockTest.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/src/libcplatTest/clock/timespecTest/timespecTest.cc](../../../test/src/libcplatTest/clock/timespecTest/timespecTest.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/src/libcplatTest/compress/compressTest/compressTest.cc](../../../test/src/libcplatTest/compress/compressTest/compressTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/console/consoleTest/consoleFailureTest.cc](../../../test/src/libcplatTest/console/consoleTest/consoleFailureTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/console/consoleTest/consoleWriteDiagTest.cc](../../../test/src/libcplatTest/console/consoleTest/consoleWriteDiagTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/console/consoleTest/consoleWriteTest.cc](../../../test/src/libcplatTest/console/consoleTest/consoleWriteTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/fcntlFormatTest/fcntlFormatTest.cc](../../../test/src/libcplatTest/crt/fcntlFormatTest/fcntlFormatTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/fileTest/fileTest.cc](../../../test/src/libcplatTest/crt/fileTest/fileTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/fileTimestampTest/fileTimestampFailureInjectionTest.cc](../../../test/src/libcplatTest/crt/fileTimestampTest/fileTimestampFailureInjectionTest.cc) | ファイル日時とそのモック |
| [app/cplat/test/src/libcplatTest/crt/fileTimestampTest/fileTimestampTest.cc](../../../test/src/libcplatTest/crt/fileTimestampTest/fileTimestampTest.cc) | ファイル日時とそのモック |
| [app/cplat/test/src/libcplatTest/crt/pathIdentityTest/pathIdentityTest.cc](../../../test/src/libcplatTest/crt/pathIdentityTest/pathIdentityTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/pathTest/pathConcatTest.cc](../../../test/src/libcplatTest/crt/pathTest/pathConcatTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/stdioFormatTest/stdioFormatTest.cc](../../../test/src/libcplatTest/crt/stdioFormatTest/stdioFormatTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/stdioTempTest/stdioTempTest.cc](../../../test/src/libcplatTest/crt/stdioTempTest/stdioTempTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/stdioTest/freopenTest.cc](../../../test/src/libcplatTest/crt/stdioTest/freopenTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/stdioTest/stdioFailureInjectionTest.cc](../../../test/src/libcplatTest/crt/stdioTest/stdioFailureInjectionTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/sysStatFormatTest/sysStatFormatTest.cc](../../../test/src/libcplatTest/crt/sysStatFormatTest/sysStatFormatTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/sysStatTest/pathConversionTest.cc](../../../test/src/libcplatTest/crt/sysStatTest/pathConversionTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/sysStatTest/statTimestampTest.cc](../../../test/src/libcplatTest/crt/sysStatTest/statTimestampTest.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/src/libcplatTest/crt/tempDirTest/tempDirTest.cc](../../../test/src/libcplatTest/crt/tempDirTest/tempDirTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/tempFileTest/tempFileTest.cc](../../../test/src/libcplatTest/crt/tempFileTest/tempFileTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/timeTest/timeTest.cc](../../../test/src/libcplatTest/crt/timeTest/timeTest.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/src/libcplatTest/crt/unistdFormatTest/unistdFormatTest.cc](../../../test/src/libcplatTest/crt/unistdFormatTest/unistdFormatTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/crt/unistdTest/fdTest.cc](../../../test/src/libcplatTest/crt/unistdTest/fdTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/crt/wcharConvTest/wcharConvTest.cc](../../../test/src/libcplatTest/crt/wcharConvTest/wcharConvTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/errorContractTest/errorContractTest.cc](../../../test/src/libcplatTest/errorContractTest/errorContractTest.cc) | ファイル日時とそのモック |
| [app/cplat/test/src/libcplatTest/exportTest/exportTest.cc](../../../test/src/libcplatTest/exportTest/exportTest.cc) | cplat の公開一覧とモック集約 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableAttachTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableAttachTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableConfigTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableConfigTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableGenerationTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableGenerationTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableGrowableTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableGrowableTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableGuardTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableGuardTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableInsertDirectTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableInsertDirectTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableKeyLengthTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableKeyLengthTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableLayoutTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableLayoutTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableLifetimeInfiniteTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableLifetimeInfiniteTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableMoreTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableMoreTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableResizeTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableResizeTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableScanTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableScanTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableTimestampTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableTimestampTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableUpsertTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableUpsertTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableValidateTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableValidateTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/hashtable/hashtableTest/hashtableVariableStringTest.cc](../../../test/src/libcplatTest/hashtable/hashtableTest/hashtableVariableStringTest.cc) | ハッシュ表の変更時刻と設定 |
| [app/cplat/test/src/libcplatTest/locale/uiLanguageTest/uiLanguageTest.cc](../../../test/src/libcplatTest/locale/uiLanguageTest/uiLanguageTest.cc) | エラー名・状態・待機方式の識別 |
| [app/cplat/test/src/libcplatTest/mmap/mmapTest/mmapFailureInjectionTest.cc](../../../test/src/libcplatTest/mmap/mmapTest/mmapFailureInjectionTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/mmap/mmapTest/mmapTest.cc](../../../test/src/libcplatTest/mmap/mmapTest/mmapTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/net/socketTest/socketTest.cc](../../../test/src/libcplatTest/net/socketTest/socketTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/pinnedPromptTest/pinnedFailureTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedFailureTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCoverageTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptCoverageTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinnedPromptTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c](../../../test/src/libcplatTest/prompt/pinnedPromptTest/promptPlatformFake.c) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptEditTest/promptEditTest.cc](../../../test/src/libcplatTest/prompt/promptEditTest/promptEditTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxFailureTest.cc](../../../test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxFailureTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxTest.cc](../../../test/src/libcplatTest/prompt/promptLinuxTest/promptLinuxTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptTest/promptAllocFailureTest.cc](../../../test/src/libcplatTest/prompt/promptTest/promptAllocFailureTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/prompt/promptTest/promptFailureTest.cc](../../../test/src/libcplatTest/prompt/promptTest/promptFailureTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptTest/promptTest.cc](../../../test/src/libcplatTest/prompt/promptTest/promptTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsFailureTest.cc](../../../test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsFailureTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsTest.cc](../../../test/src/libcplatTest/prompt/promptWindowsTest/promptWindowsTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/elevatedProcessTest/elevatedProcessTest.cc](../../../test/src/libcplatTest/runtime/elevatedProcessTest/elevatedProcessTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/memoryLockTest/memoryLockTest.cc](../../../test/src/libcplatTest/runtime/memoryLockTest/memoryLockTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/runtime/processPriorityTest/processPriorityLinuxTest.cc](../../../test/src/libcplatTest/runtime/processPriorityTest/processPriorityLinuxTest.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/src/libcplatTest/runtime/processPriorityTest/processPriorityWindowsTest.cc](../../../test/src/libcplatTest/runtime/processPriorityTest/processPriorityWindowsTest.cc) | CRT・Win32・OS 固有設定の境界 |
| [app/cplat/test/src/libcplatTest/runtime/processTest/process.inject.c](../../../test/src/libcplatTest/runtime/processTest/process.inject.c) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/processTest/process.inject.h](../../../test/src/libcplatTest/runtime/processTest/process.inject.h) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/processTest/processTest.cc](../../../test/src/libcplatTest/runtime/processTest/processTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc](../../../test/src/libcplatTest/runtime/shutdownTest/shutdownTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/runtime/stackLimitTest/stackLimitTest.cc](../../../test/src/libcplatTest/runtime/stackLimitTest/stackLimitTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/runtime/symLoaderDisposeTest/symLoaderDisposeTest.cc](../../../test/src/libcplatTest/runtime/symLoaderDisposeTest/symLoaderDisposeTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/runtime/symLoaderInitTest/symLoaderInitTest.cc](../../../test/src/libcplatTest/runtime/symLoaderInitTest/symLoaderInitTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/runtime/symLoaderResolveTest/symLoaderResolveTest.cc](../../../test/src/libcplatTest/runtime/symLoaderResolveTest/symLoaderResolveTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/symLoaderResolveTest/sym_loader_resolve.inject.c](../../../test/src/libcplatTest/runtime/symLoaderResolveTest/sym_loader_resolve.inject.c) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/runtime/symLoaderResolveTest/sym_loader_resolve.inject.h](../../../test/src/libcplatTest/runtime/symLoaderResolveTest/sym_loader_resolve.inject.h) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/service/serviceCommonTest/serviceCommonTest.cc](../../../test/src/libcplatTest/service/serviceCommonTest/serviceCommonTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/service/serviceLinuxTest/serviceLinuxTest.cc](../../../test/src/libcplatTest/service/serviceLinuxTest/serviceLinuxTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/service/serviceLinuxTest/service_linux_events.inject.c](../../../test/src/libcplatTest/service/serviceLinuxTest/service_linux_events.inject.c) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/service/serviceLinuxTest/service_linux_events.inject.h](../../../test/src/libcplatTest/service/serviceLinuxTest/service_linux_events.inject.h) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/service/serviceWindowsTest/serviceWindowsTest.cc](../../../test/src/libcplatTest/service/serviceWindowsTest/serviceWindowsTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/string_catalog/stringCatalogFilterSlotTest/stringCatalogFilterSlotConcurrencyTest.cc](../../../test/src/libcplatTest/string_catalog/stringCatalogFilterSlotTest/stringCatalogFilterSlotConcurrencyTest.cc) | 文字列フィルターの公開時刻 |
| [app/cplat/test/src/libcplatTest/string_catalog/stringCatalogFilterSlotTest/stringCatalogFilterSlotTest.cc](../../../test/src/libcplatTest/string_catalog/stringCatalogFilterSlotTest/stringCatalogFilterSlotTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/string_catalog/stringCatalogFilterSlotTest/stringCatalogFilterSourceTest.cc](../../../test/src/libcplatTest/string_catalog/stringCatalogFilterSlotTest/stringCatalogFilterSourceTest.cc) | 文字列フィルターの公開時刻 |
| [app/cplat/test/src/libcplatTest/string_catalog/stringCatalogLanguageTest/stringCatalogLanguageTest.cc](../../../test/src/libcplatTest/string_catalog/stringCatalogLanguageTest/stringCatalogLanguageTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/sync/atomicTest/atomicConcurrencyTest.cc](../../../test/src/libcplatTest/sync/atomicTest/atomicConcurrencyTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncAdditionalFailureTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncAdditionalFailureTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncBoundaryTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncBoundaryTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncClockFailureTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncClockFailureTest.cc) | 時計・4 型の実装と対応テスト |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncFailureInjectionTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncFailureInjectionTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncInterprocessLockTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncInterprocessLockTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncInterprocessRwlockTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncInterprocessRwlockTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncLocalLockTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncLocalLockTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncLocalRwlockTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncLocalRwlockTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc](../../../test/src/libcplatTest/sync/syncTest/syncSleepMsTest.cc) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/syncTestHelper.h](../../../test/src/libcplatTest/sync/syncTest/syncTestHelper.h) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/sync_linux.inject.c](../../../test/src/libcplatTest/sync/syncTest/sync_linux.inject.c) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/sync/syncTest/sync_linux.inject.h](../../../test/src/libcplatTest/sync/syncTest/sync_linux.inject.h) | cplat の待機と内部呼び出し |
| [app/cplat/test/src/libcplatTest/test/syslogFdTest/syslogFdTest.cc](../../../test/src/libcplatTest/test/syslogFdTest/syslogFdTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/trace/traceCommonTest/traceCommonTest.cc](../../../test/src/libcplatTest/trace/traceCommonTest/traceCommonTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/traceAllocFailureTest.cc](../../../test/src/libcplatTest/trace/traceTest/traceAllocFailureTest.cc) | モックの呼び出し回数 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/traceCoverageTest.cc](../../../test/src/libcplatTest/trace/traceTest/traceCoverageTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/traceHookTest.cc](../../../test/src/libcplatTest/trace/traceTest/traceHookTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/traceSyncMock.h](../../../test/src/libcplatTest/trace/traceTest/traceSyncMock.h) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/traceTest.cc](../../../test/src/libcplatTest/trace/traceTest/traceTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/trace_file_internal_stub.c](../../../test/src/libcplatTest/trace/traceTest/trace_file_internal_stub.c) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/tracer.inject.c](../../../test/src/libcplatTest/trace/traceTest/tracer.inject.c) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/tracer.inject.h](../../../test/src/libcplatTest/trace/traceTest/tracer.inject.h) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_session.inject.c](../../../test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_session.inject.c) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_session.inject.h](../../../test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_session.inject.h) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_sessionTest.cc](../../../test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_sessionTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_fileTest/traceFileCoverageTest.cc](../../../test/src/libcplatTest/trace/trace_fileTest/traceFileCoverageTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_fileTest/trace_fileTest.cc](../../../test/src/libcplatTest/trace/trace_fileTest/trace_fileTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_syslogTest/syslogFailureInjectionTest.cc](../../../test/src/libcplatTest/trace/trace_syslogTest/syslogFailureInjectionTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/trace/trace_syslogTest/trace_syslogTest.cc](../../../test/src/libcplatTest/trace/trace_syslogTest/trace_syslogTest.cc) | トレースの時刻と再試行 |
| [app/cplat/test/src/libcplatTest/win32/fileApiTest/fileApiTest.cc](../../../test/src/libcplatTest/win32/fileApiTest/fileApiTest.cc) | モックの呼び出し回数 |
| [app/general/bin_internal/run-bin-tests.py](../../../../general/bin_internal/run-bin-tests.py) | 他言語のツールとテスト |
| [app/general/bin_test/test_check_c_blank_lines.py](../../../../general/bin_test/test_check_c_blank_lines.py) | 他言語のツールとテスト |
| [app/general/bin_test/test_check_functional_spec.py](../../../../general/bin_test/test_check_functional_spec.py) | 他言語のツールとテスト |
| [app/lua/bin_internal/extract_package.py](../../../../lua/bin_internal/extract_package.py) | 他言語のツールとテスト |
| [app/lua/bin_test/test_extract_package.py](../../../../lua/bin_test/test_extract_package.py) | 他言語のツールとテスト |
| [app/openssl/bin_internal/build_openssl.py](../../../../openssl/bin_internal/build_openssl.py) | 他言語のツールとテスト |
| [app/openssl/test/include/mock_openssl.h](../../../../openssl/test/include/mock_openssl.h) | OpenSSL の API とモック |
| [app/openssl/test/include/mock_openssl_auth_api_table.h](../../../../openssl/test/include/mock_openssl_auth_api_table.h) | OpenSSL の API とモック |
| [app/openssl/test/libsrc/mock_openssl/mock_SSL_get_event_timeout.cc](../../../../openssl/test/libsrc/mock_openssl/mock_SSL_get_event_timeout.cc) | OpenSSL の API とモック |
| [app/openssl/test/libsrc/mock_openssl/mock_X509_cmp_current_time.cc](../../../../openssl/test/libsrc/mock_openssl/mock_X509_cmp_current_time.cc) | OpenSSL の API とモック |
| [app/override-sample/test/src/cmd/override-sampleIoTest/override-sampleIoTest.cc](../../../../override-sample/test/src/cmd/override-sampleIoTest/override-sampleIoTest.cc) | モックの呼び出し回数 |
| [app/override-sample/test/src/libbase/libbase_lifecycleTest/libbase_lifecycleTest.cc](../../../../override-sample/test/src/libbase/libbase_lifecycleTest/libbase_lifecycleTest.cc) | モックの呼び出し回数 |
| [app/porter/bin/interop_matrix.py](../../../../porter/bin/interop_matrix.py) | porter の設定生成スクリプトとテスト |
| [app/porter/bin/porter_bench_ab.py](../../../../porter/bin/porter_bench_ab.py) | porter の設定生成スクリプトとテスト |
| [app/porter/bin/porter_bench_common.py](../../../../porter/bin/porter_bench_common.py) | porter の設定生成スクリプトとテスト |
| [app/porter/bin_test/test_interop_matrix.py](../../../../porter/bin_test/test_interop_matrix.py) | porter の設定生成スクリプトとテスト |
| [app/porter/bin_test/test_porter_bench.py](../../../../porter/bin_test/test_porter_bench.py) | porter の設定生成スクリプトとテスト |
| [app/porter/prod/include/porter/porter_const.h](../../../../porter/prod/include/porter/porter_const.h) | porter の通信時刻・セッション |
| [app/porter/prod/include/porter/porter_result.h](../../../../porter/prod/include/porter/porter_result.h) | エラー名・状態・待機方式の識別 |
| [app/porter/prod/include/porter/porter_spec.h](../../../../porter/prod/include/porter/porter_spec.h) | porter の時間設定 |
| [app/porter/prod/include/porter/porter_type.h](../../../../porter/prod/include/porter/porter_type.h) | porter の通信時刻・セッション |
| [app/porter/prod/include_internal/porter/infra/potr_send_queue.h](../../../../porter/prod/include_internal/porter/infra/potr_send_queue.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/infra/potr_socket_io.h](../../../../porter/prod/include_internal/porter/infra/potr_socket_io.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/potr_context.h](../../../../porter/prod/include_internal/porter/potr_context.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/potr_flow_control.h](../../../../porter/prod/include_internal/porter/potr_flow_control.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/potr_peer_table.h](../../../../porter/prod/include_internal/porter/potr_peer_table.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/protocol/config_check.h](../../../../porter/prod/include_internal/porter/protocol/config_check.h) | porter の時間設定 |
| [app/porter/prod/include_internal/porter/protocol/config_schema.h](../../../../porter/prod/include_internal/porter/protocol/config_schema.h) | porter の時間設定 |
| [app/porter/prod/include_internal/porter/protocol/packet.h](../../../../porter/prod/include_internal/porter/protocol/packet.h) | porter の通信時刻・セッション |
| [app/porter/prod/include_internal/porter/protocol/packet_seal.h](../../../../porter/prod/include_internal/porter/protocol/packet_seal.h) | porter の通信時刻・セッション |
| [app/porter/prod/include_internal/porter/protocol/path_group.h](../../../../porter/prod/include_internal/porter/protocol/path_group.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/protocol/receiver_report.h](../../../../porter/prod/include_internal/porter/protocol/receiver_report.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/security/certificate.h](../../../../porter/prod/include_internal/porter/security/certificate.h) | porter の通信時刻・セッション |
| [app/porter/prod/include_internal/porter/security/potr_auth.h](../../../../porter/prod/include_internal/porter/security/potr_auth.h) | porter の認証タイマー |
| [app/porter/prod/include_internal/porter/thread/potr_connect_thread.h](../../../../porter/prod/include_internal/porter/thread/potr_connect_thread.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/include_internal/porter/thread/potr_health_thread.h](../../../../porter/prod/include_internal/porter/thread/potr_health_thread.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/api/api_context_cleanup.c](../../../../porter/prod/libsrc/porter/api/api_context_cleanup.c) | キャンセル ハンドルの管理 |
| [app/porter/prod/libsrc/porter/api/api_open_paths_udp.c](../../../../porter/prod/libsrc/porter/api/api_open_paths_udp.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/api/potr_peer_disconnect.c](../../../../porter/prod/libsrc/porter/api/potr_peer_disconnect.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/api/potr_service_close.c](../../../../porter/prod/libsrc/porter/api/potr_service_close.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/api/potr_service_open.c](../../../../porter/prod/libsrc/porter/api/potr_service_open.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/api/potr_service_send.c](../../../../porter/prod/libsrc/porter/api/potr_service_send.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/infra/potr_result.c](../../../../porter/prod/libsrc/porter/infra/potr_result.c) | エラー名・状態・待機方式の識別 |
| [app/porter/prod/libsrc/porter/infra/potr_send_queue.c](../../../../porter/prod/libsrc/porter/infra/potr_send_queue.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/infra/potr_send_queue_abort.c](../../../../porter/prod/libsrc/porter/infra/potr_send_queue_abort.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/infra/potr_socket_io.c](../../../../porter/prod/libsrc/porter/infra/potr_socket_io.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/infra/potr_tcp_control.c](../../../../porter/prod/libsrc/porter/infra/potr_tcp_control.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/potr_flow_control.c](../../../../porter/prod/libsrc/porter/potr_flow_control.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/potr_handle.c](../../../../porter/prod/libsrc/porter/potr_handle.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/potr_notify.c](../../../../porter/prod/libsrc/porter/potr_notify.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/potr_path_event.c](../../../../porter/prod/libsrc/porter/potr_path_event.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/potr_peer_table.c](../../../../porter/prod/libsrc/porter/potr_peer_table.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/protocol/config_check.c](../../../../porter/prod/libsrc/porter/protocol/config_check.c) | porter の時間設定 |
| [app/porter/prod/libsrc/porter/protocol/config_schema.c](../../../../porter/prod/libsrc/porter/protocol/config_schema.c) | porter の時間設定 |
| [app/porter/prod/libsrc/porter/protocol/packet.c](../../../../porter/prod/libsrc/porter/protocol/packet.c) | porter の通信時刻・セッション |
| [app/porter/prod/libsrc/porter/protocol/packet_seal.c](../../../../porter/prod/libsrc/porter/protocol/packet_seal.c) | porter の通信時刻・セッション |
| [app/porter/prod/libsrc/porter/protocol/path_group.c](../../../../porter/prod/libsrc/porter/protocol/path_group.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/protocol/path_group_context.c](../../../../porter/prod/libsrc/porter/protocol/path_group_context.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/protocol/receiver_report.c](../../../../porter/prod/libsrc/porter/protocol/receiver_report.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/security/certificate.c](../../../../porter/prod/libsrc/porter/security/certificate.c) | porter の通信時刻・セッション |
| [app/porter/prod/libsrc/porter/security/potr_auth.c](../../../../porter/prod/libsrc/porter/security/potr_auth.c) | porter の認証タイマー |
| [app/porter/prod/libsrc/porter/thread/potr_connect_thread.c](../../../../porter/prod/libsrc/porter/thread/potr_connect_thread.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/potr_health_thread.c](../../../../porter/prod/libsrc/porter/thread/potr_health_thread.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/potr_recv_thread.c](../../../../porter/prod/libsrc/porter/thread/potr_recv_thread.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/potr_send_thread.c](../../../../porter/prod/libsrc/porter/thread/potr_send_thread.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_connect_prepare.c](../../../../porter/prod/libsrc/porter/thread/thread_connect_prepare.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_connect_prepare.h](../../../../porter/prod/libsrc/porter/thread/thread_connect_prepare.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_dispatch.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_dispatch.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_fin.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_fin.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_health.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_health.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_health.h](../../../../porter/prod/libsrc/porter/thread/thread_recv_health.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_report.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_report.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_report.h](../../../../porter/prod/libsrc/porter/thread/thread_recv_report.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_session.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_session.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_slot.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_slot.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_slot.h](../../../../porter/prod/libsrc/porter/thread/thread_recv_slot.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_window.c](../../../../porter/prod/libsrc/porter/thread/thread_recv_window.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/libsrc/porter/thread/thread_recv_window.h](../../../../porter/prod/libsrc/porter/thread/thread_recv_window.h) | porter の内部期限・待機・状態 |
| [app/porter/prod/src/cmd/porter-bench/porter-bench.cc](../../../../porter/prod/src/cmd/porter-bench/porter-bench.cc) | porter のベンチマーク・試験ツール |
| [app/porter/prod/src/cmd/porter-config-check/porter-config-check.c](../../../../porter/prod/src/cmd/porter-config-check/porter-config-check.c) | porter の時間設定 |
| [app/porter/prod/src/cmd/porter-test/porter-test.c](../../../../porter/prod/src/cmd/porter-test/porter-test.c) | porter のベンチマーク・試験ツール |
| [app/porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c](../../../../porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_linux.c) | porter の内部期限・待機・状態 |
| [app/porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_windows.c](../../../../porter/prod/src/cmd/tech-sample/tcpServer/tcpServer_windows.c) | porter の内部期限・待機・状態 |
| [app/porter/test/include/mock_porter.h](../../../../porter/test/include/mock_porter.h) | porter の内部期限・待機・状態 |
| [app/porter/test/include/porter_test_helper.h](../../../../porter/test/include/porter_test_helper.h) | porter の通信時刻・セッション |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_admit.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_admit.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_collect_slow_peers_locked.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_collect_slow_peers_locked.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_monitor_tick.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_monitor_tick.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_note_queue_full.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_note_queue_full.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_on_received.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_on_received.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_peer_mark_blocking.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_peer_mark_blocking.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_peer_state.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_peer_state.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_refused.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_refused.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_resolve.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_resolve.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_slow_peer_record_locked.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_slow_peer_record_locked.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_slow_peer_rejected_locked.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_slow_peer_rejected_locked.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_suppressed.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_suppressed.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_tick.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_potr_internal_flow_control_tick.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/flow_control/mock_thread_recv_health_check_slow_peers.cc](../../../../porter/test/libsrc/mock_porter/flow_control/mock_thread_recv_health_check_slow_peers.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/infra/mock_potr_internal_tcp_close_deadline_publish.cc](../../../../porter/test/libsrc/mock_porter/infra/mock_potr_internal_tcp_close_deadline_publish.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/infra/mock_potr_internal_tcp_close_remaining_ms.cc](../../../../porter/test/libsrc/mock_porter/infra/mock_potr_internal_tcp_close_remaining_ms.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_porter.cc](../../../../porter/test/libsrc/mock_porter/mock_porter.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_auth_session_get_timeout_ms.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_auth_session_get_timeout_ms.cc) | porter の認証タイマー |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_auth_session_handle_timeout.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_auth_session_handle_timeout.cc) | porter の認証タイマー |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_certificate_connect.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_certificate_connect.cc) | porter の通信時刻・セッション |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_certificate_tick.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_certificate_tick.cc) | porter の通信時刻・セッション |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_peer_find_by_session.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_peer_find_by_session.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_receiver_flow_suppressed.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_receiver_flow_suppressed.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_receiver_monitor_list.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_receiver_monitor_list.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_peek_timed.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_peek_timed.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_drained.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_drained.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_drained_until.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_drained_until.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_flow.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_flow.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_ticket.cc](../../../../porter/test/libsrc/mock_porter/mock_potr_internal_send_queue_wait_ticket.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/thread/mock_thread_connect_read_first_packet.cc](../../../../porter/test/libsrc/mock_porter/thread/mock_thread_connect_read_first_packet.cc) | porter の通信時刻・セッション |
| [app/porter/test/libsrc/mock_porter/thread/mock_thread_connect_with_timeout.cc](../../../../porter/test/libsrc/mock_porter/thread/mock_thread_connect_with_timeout.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/thread/mock_thread_recv_report_tick.cc](../../../../porter/test/libsrc/mock_porter/thread/mock_thread_recv_report_tick.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/libsrc/mock_porter/thread/mock_thread_recv_window_check_reorder_timeout.cc](../../../../porter/test/libsrc/mock_porter/thread/mock_thread_recv_window_check_reorder_timeout.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/cmd/porterConfigCheckTest/porterConfigCheckTest.cc](../../../../porter/test/src/cmd/porterConfigCheckTest/porterConfigCheckTest.cc) | porter の時間設定 |
| [app/porter/test/src/cmd/porterTestOutputTest/porterTestOutputTest.cc](../../../../porter/test/src/cmd/porterTestOutputTest/porterTestOutputTest.cc) | porter のベンチマーク・試験ツール |
| [app/porter/test/src/cmd/windows/tcpServerWindowsTest/tcpServerWindowsTest.cc](../../../../porter/test/src/cmd/windows/tcpServerWindowsTest/tcpServerWindowsTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/cmd/windows/tcpServerWindowsTest/tcpServer_windows.inject.c](../../../../porter/test/src/cmd/windows/tcpServerWindowsTest/tcpServer_windows.inject.c) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/certificateTest/certificateTest.cc](../../../../porter/test/src/integration/certificateTest/certificateTest.cc) | porter の通信時刻・セッション |
| [app/porter/test/src/integration/configFileLoadTest/configFileLoadTest.cc](../../../../porter/test/src/integration/configFileLoadTest/configFileLoadTest.cc) | porter の時間設定 |
| [app/porter/test/src/integration/porterCancelFailureTest/porterCancelFailureTest.cc](../../../../porter/test/src/integration/porterCancelFailureTest/porterCancelFailureTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/porterSendRecvTest/handleConcurrencyTest.cc](../../../../porter/test/src/integration/porterSendRecvTest/handleConcurrencyTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/porterSendRecvTest/nonblockingStopIntegrationTest.cc](../../../../porter/test/src/integration/porterSendRecvTest/nonblockingStopIntegrationTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/porterSendRecvTest/pathGroupReportTest.cc](../../../../porter/test/src/integration/porterSendRecvTest/pathGroupReportTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/porterSendRecvTest/porterSendRecvTest.cc](../../../../porter/test/src/integration/porterSendRecvTest/porterSendRecvTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/porterSendRecvTest/tcpMultipathTest.cc](../../../../porter/test/src/integration/porterSendRecvTest/tcpMultipathTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/tcpServerPreforkTest/prefork_probe.cc](../../../../porter/test/src/integration/tcpServerPreforkTest/prefork_probe.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/tcpServerPreforkTest/prefork_probe.h](../../../../porter/test/src/integration/tcpServerPreforkTest/prefork_probe.h) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/tcpServerPreforkTest/tcpServerPreforkObservationTest.cc](../../../../porter/test/src/integration/tcpServerPreforkTest/tcpServerPreforkObservationTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/integration/tcpServerPreforkTest/tcpServerPreforkTest.cc](../../../../porter/test/src/integration/tcpServerPreforkTest/tcpServerPreforkTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/apiContextCleanupTest/apiContextCleanupTest.cc](../../../../porter/test/src/libporter/apiContextCleanupTest/apiContextCleanupTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/apiOpenPathsTcpTest/apiOpenPathsTcpTest.cc](../../../../porter/test/src/libporter/apiOpenPathsTcpTest/apiOpenPathsTcpTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/apiOpenPathsUdpTest/apiOpenPathsUdpTest.cc](../../../../porter/test/src/libporter/apiOpenPathsUdpTest/apiOpenPathsUdpTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/auth_test/auth_test.cc](../../../../porter/test/src/libporter/auth_test/auth_test.cc) | porter の認証タイマー |
| [app/porter/test/src/libporter/certificateOutputTest/certificateOutputTest.cc](../../../../porter/test/src/libporter/certificateOutputTest/certificateOutputTest.cc) | porter の通信時刻・セッション |
| [app/porter/test/src/libporter/configCheckTest/configCheckTest.cc](../../../../porter/test/src/libporter/configCheckTest/configCheckTest.cc) | porter の時間設定 |
| [app/porter/test/src/libporter/configDecodeTest/configDecodeTest.cc](../../../../porter/test/src/libporter/configDecodeTest/configDecodeTest.cc) | porter の時間設定 |
| [app/porter/test/src/libporter/configDocumentTest/configDocumentTest.cc](../../../../porter/test/src/libporter/configDocumentTest/configDocumentTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/configListServiceIdsTest/configListServiceIdsTest.cc](../../../../porter/test/src/libporter/configListServiceIdsTest/configListServiceIdsTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/configReportTest/configReportTest.cc](../../../../porter/test/src/libporter/configReportTest/configReportTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/configSchemaTest/configSchemaTest.cc](../../../../porter/test/src/libporter/configSchemaTest/configSchemaTest.cc) | porter の時間設定 |
| [app/porter/test/src/libporter/configValidateFileTest/configValidateFileTest.cc](../../../../porter/test/src/libporter/configValidateFileTest/configValidateFileTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/packetEmissionTest/packetEmissionTest.cc](../../../../porter/test/src/libporter/packetEmissionTest/packetEmissionTest.cc) | porter の通信時刻・セッション |
| [app/porter/test/src/libporter/packetSealTest/packetSealTest.cc](../../../../porter/test/src/libporter/packetSealTest/packetSealTest.cc) | porter の通信時刻・セッション |
| [app/porter/test/src/libporter/packetTest/packetTest.cc](../../../../porter/test/src/libporter/packetTest/packetTest.cc) | porter の通信時刻・セッション |
| [app/porter/test/src/libporter/pathGroupContextTest/pathGroupContextTest.cc](../../../../porter/test/src/libporter/pathGroupContextTest/pathGroupContextTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/pathGroupTest/pathGroupTest.cc](../../../../porter/test/src/libporter/pathGroupTest/pathGroupTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrConnectThreadTest/potrConnectThreadTest.cc](../../../../porter/test/src/libporter/potrConnectThreadTest/potrConnectThreadTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potrFlowControlBufferTest.cc](../../../../porter/test/src/libporter/potrFlowControlTest/potrFlowControlBufferTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potrFlowControlN1SlowPeerTest.cc](../../../../porter/test/src/libporter/potrFlowControlTest/potrFlowControlN1SlowPeerTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potrFlowControlN1WidthTest.cc](../../../../porter/test/src/libporter/potrFlowControlTest/potrFlowControlN1WidthTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potrFlowControlResolveTest.cc](../../../../porter/test/src/libporter/potrFlowControlTest/potrFlowControlResolveTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potrFlowControlTest.cc](../../../../porter/test/src/libporter/potrFlowControlTest/potrFlowControlTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potr_flow_control.inject.c](../../../../porter/test/src/libporter/potrFlowControlTest/potr_flow_control.inject.c) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrFlowControlTest/potr_flow_control.inject.h](../../../../porter/test/src/libporter/potrFlowControlTest/potr_flow_control.inject.h) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrHandleTest/potrHandleTest.cc](../../../../porter/test/src/libporter/potrHandleTest/potrHandleTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrHealthThreadTest/potrHealthThreadTest.cc](../../../../porter/test/src/libporter/potrHealthThreadTest/potrHealthThreadTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrNotifyTest/potrNotifyTest.cc](../../../../porter/test/src/libporter/potrNotifyTest/potrNotifyTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrPeerTableTest/potrPeerTableTest.cc](../../../../porter/test/src/libporter/potrPeerTableTest/potrPeerTableTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrRecvThreadTest/potrRecvThreadTest.cc](../../../../porter/test/src/libporter/potrRecvThreadTest/potrRecvThreadTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrSendQueueTest/potrSendQueueTest.cc](../../../../porter/test/src/libporter/potrSendQueueTest/potrSendQueueTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrSendThreadTest/potrSendThreadTest.cc](../../../../porter/test/src/libporter/potrSendThreadTest/potrSendThreadTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrServiceCloseTest/potrServiceCloseTest.cc](../../../../porter/test/src/libporter/potrServiceCloseTest/potrServiceCloseTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrServiceOpenTest/potrServiceOpenTest.cc](../../../../porter/test/src/libporter/potrServiceOpenTest/potrServiceOpenTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrSocketIoTest/potrSocketIoTest.cc](../../../../porter/test/src/libporter/potrSocketIoTest/potrSocketIoTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potrTraceTest/potrTraceTest.cc](../../../../porter/test/src/libporter/potrTraceTest/potrTraceTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/potr_peer_disconnect_test/potr_peer_disconnect_test.cc](../../../../porter/test/src/libporter/potr_peer_disconnect_test/potr_peer_disconnect_test.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/potr_service_send_test/potr_service_send_test.cc](../../../../porter/test/src/libporter/potr_service_send_test/potr_service_send_test.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/receiverReportTest/receiverReportTest.cc](../../../../porter/test/src/libporter/receiverReportTest/receiverReportTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/resultTest/resultTest.cc](../../../../porter/test/src/libporter/resultTest/resultTest.cc) | エラー名・状態・待機方式の識別 |
| [app/porter/test/src/libporter/threadConnectPrepareTest/threadConnectPrepareTest.cc](../../../../porter/test/src/libporter/threadConnectPrepareTest/threadConnectPrepareTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/threadRecvHealthTest/threadRecvHealthTest.cc](../../../../porter/test/src/libporter/threadRecvHealthTest/threadRecvHealthTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/threadRecvReportTest/threadRecvReportTest.cc](../../../../porter/test/src/libporter/threadRecvReportTest/threadRecvReportTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/threadRecvSlotTest/threadRecvSlotTest.cc](../../../../porter/test/src/libporter/threadRecvSlotTest/threadRecvSlotTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/threadRecvValidateTest/threadRecvValidateTest.cc](../../../../porter/test/src/libporter/threadRecvValidateTest/threadRecvValidateTest.cc) | モックの呼び出し回数 |
| [app/porter/test/src/libporter/threadRecvWindowTest/threadRecvWindowRejectTest.cc](../../../../porter/test/src/libporter/threadRecvWindowTest/threadRecvWindowRejectTest.cc) | porter の内部期限・待機・状態 |
| [app/porter/test/src/libporter/threadRecvWindowTest/threadRecvWindowTest.cc](../../../../porter/test/src/libporter/threadRecvWindowTest/threadRecvWindowTest.cc) | porter の内部期限・待機・状態 |
| [app/process-orchestration-sample/prod/include/process_orchestration/ipc.h](../../../../process-orchestration-sample/prod/include/process_orchestration/ipc.h) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/include/process_orchestration/orchestrator.h](../../../../process-orchestration-sample/prod/include/process_orchestration/orchestrator.h) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/include_internal/process_orchestration/ipc_protocol.h](../../../../process-orchestration-sample/prod/include_internal/process_orchestration/ipc_protocol.h) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/include_internal/process_orchestration/ipc_transport.h](../../../../process-orchestration-sample/prod/include_internal/process_orchestration/ipc_transport.h) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_client.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_client.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_deadline.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_deadline.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_protocol.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_protocol.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_server.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_server.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_transport_pipe_windows.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_transport_pipe_windows.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_transport_unix_linux.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_transport_unix_linux.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_transport_unix_windows.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/ipc/ipc_transport_unix_windows.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/libsrc/process_orchestration/orchestrator/orchestrator_client.c](../../../../process-orchestration-sample/prod/libsrc/process_orchestration/orchestrator/orchestrator_client.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/src/cmd/orchestrator-bench/main.c](../../../../process-orchestration-sample/prod/src/cmd/orchestrator-bench/main.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/src/cmd/orchestrator-child/main.c](../../../../process-orchestration-sample/prod/src/cmd/orchestrator-child/main.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/src/cmd/orchestrator-ctl/main.c](../../../../process-orchestration-sample/prod/src/cmd/orchestrator-ctl/main.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/prod/src/cmd/orchestrator-parent/main.c](../../../../process-orchestration-sample/prod/src/cmd/orchestrator-parent/main.c) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/test/src/integration/orchestrationE2ETest/orchestrationE2ETest.cc](../../../../process-orchestration-sample/test/src/integration/orchestrationE2ETest/orchestrationE2ETest.cc) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/test/src/libprocess_orchestrationTest/ipcTransportTest/ipcTransportLinuxTest.cc](../../../../process-orchestration-sample/test/src/libprocess_orchestrationTest/ipcTransportTest/ipcTransportLinuxTest.cc) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/test/src/libprocess_orchestrationTest/ipcTransportTest/ipcTransportPipeWindowsTest.cc](../../../../process-orchestration-sample/test/src/libprocess_orchestrationTest/ipcTransportTest/ipcTransportPipeWindowsTest.cc) | プロセス間通信と親子制御 |
| [app/process-orchestration-sample/test/src/libprocess_orchestrationTest/ipcUnitTest/ipcUnitTest.cc](../../../../process-orchestration-sample/test/src/libprocess_orchestrationTest/ipcUnitTest/ipcUnitTest.cc) | プロセス間通信と親子制御 |
| [app/service-sample/prod/src/cmd/service-sample/service-sample-impl.c](../../../../service-sample/prod/src/cmd/service-sample/service-sample-impl.c) | サービスの周期処理 |
| [app/service-sample/test/src/cmd/service-sampleTest/service-sampleTest.cc](../../../../service-sample/test/src/cmd/service-sampleTest/service-sampleTest.cc) | サービスの周期処理 |
| [app/sqlite/bin_internal/extract_package.py](../../../../sqlite/bin_internal/extract_package.py) | 他言語のツールとテスト |
| [app/sqlite/bin_test/test_extract_package.py](../../../../sqlite/bin_test/test_extract_package.py) | 他言語のツールとテスト |
| [app/sqlite/test/include/mock_sqlite3_api_table.h](../../../../sqlite/test/include/mock_sqlite3_api_table.h) | 外部 API の鏡像・型幅・世代数 |
| [app/sqlite/test/include/mock_sqlite3_overrides.h](../../../../sqlite/test/include/mock_sqlite3_overrides.h) | 外部 API の鏡像・型幅・世代数 |
| [app/sqlite/test/libsrc/mock_sqlite3/mock_sqlite3_variadic.cc](../../../../sqlite/test/libsrc/mock_sqlite3/mock_sqlite3_variadic.cc) | 外部 API の鏡像・型幅・世代数 |
| [app/sqlite/test/src/libsqlite3Test/exportTest/exportTest.cc](../../../../sqlite/test/src/libsqlite3Test/exportTest/exportTest.cc) | 外部 API の鏡像・型幅・世代数 |
| [app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share.c) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share.h](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share.h) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.c) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.h](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.h) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/string-catalog-filter-sample.c](../../../../string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/string-catalog-filter-sample.c) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/test/src/cmd/sampleFilterShareClockTest/sampleFilterShareClockTest.cc](../../../../string-catalog-sample/test/src/cmd/sampleFilterShareClockTest/sampleFilterShareClockTest.cc) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/test/src/cmd/sampleFilterTest/sampleFilterOutputTest.cc](../../../../string-catalog-sample/test/src/cmd/sampleFilterTest/sampleFilterOutputTest.cc) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/test/src/cmd/sampleFilterTest/sampleFilterShareTest.cc](../../../../string-catalog-sample/test/src/cmd/sampleFilterTest/sampleFilterShareTest.cc) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sample.inject.c](../../../../string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sample.inject.c) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sample.inject.h](../../../../string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sample.inject.h) | 共有領域・フィルター サンプル |
| [app/string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sampleTest.cc](../../../../string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sampleTest.cc) | 共有領域・フィルター サンプル |
| [app/struct-meta/bin_test/test_make_path_spaces.py](../../../../struct-meta/bin_test/test_make_path_spaces.py) | 他言語のツールとテスト |
| [app/struct-meta/prod/libsrc/struct_meta/catalog/catalog.c](../../../../struct-meta/prod/libsrc/struct_meta/catalog/catalog.c) | 外部 API の鏡像・型幅・世代数 |
| [app/struct-meta/prod/libsrc/struct_meta/meta/index.c](../../../../struct-meta/prod/libsrc/struct_meta/meta/index.c) | 外部 API の鏡像・型幅・世代数 |
| [app/struct-meta/prod/src/cmd/struct-meta-gen/struct_meta_gen_emit.c](../../../../struct-meta/prod/src/cmd/struct-meta-gen/struct_meta_gen_emit.c) | 外部 API の鏡像・型幅・世代数 |
| [app/struct-meta/test/src/structMetaCatalogIndexFailureTest/structMetaCatalogIndexFailureTest.cc](../../../../struct-meta/test/src/structMetaCatalogIndexFailureTest/structMetaCatalogIndexFailureTest.cc) | 外部 API の鏡像・型幅・世代数 |
| [app/struct-meta/test/src/structMetaIndexFailureTest/structMetaIndexFailureTest.cc](../../../../struct-meta/test/src/structMetaIndexFailureTest/structMetaIndexFailureTest.cc) | モックの呼び出し回数 |
| [app/struct-meta/test/src/structMetaPatchTest/structMetaPatchTest.cc](../../../../struct-meta/test/src/structMetaPatchTest/structMetaPatchTest.cc) | モックの呼び出し回数 |
| [app/struct-meta/test/src/structMetaSampleIoTest/structMetaSampleIoTest.cc](../../../../struct-meta/test/src/structMetaSampleIoTest/structMetaSampleIoTest.cc) | モックの呼び出し回数 |
| [app/tutorial/test/src/param-test/param-test1.cc](../../../../tutorial/test/src/param-test/param-test1.cc) | モックの呼び出し回数 |
| [app/tutorial/test/src/param-test/param-test2.cc](../../../../tutorial/test/src/param-test/param-test2.cc) | モックの呼び出し回数 |
| [app/tutorial/test/src/param-test/param-test3.cc](../../../../tutorial/test/src/param-test/param-test3.cc) | モックの呼び出し回数 |
| [app/zlib/bin_internal/extract_package.py](../../../../zlib/bin_internal/extract_package.py) | 他言語のツールとテスト |
| [app/zlib/bin_test/test_extract_package.py](../../../../zlib/bin_test/test_extract_package.py) | 他言語のツールとテスト |
| [app/zlib/test/src/cmd/sampleTest/sampleTest.cc](../../../../zlib/test/src/cmd/sampleTest/sampleTest.cc) | モックの呼び出し回数 |

Table: 外部展開物・生成コピーなど手動変更から除外する候補

| ファイル | 扱い |
| --- | --- |
| [app/cplat/test/src/benchTimerTest/bench_timer.c](../../../test/src/benchTimerTest/bench_timer.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/cmd/pinned-promptTest/pinned-prompt.c](../../../test/src/cmd/pinned-promptTest/pinned-prompt.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/argparser/argparserTest/argparser.c](../../../test/src/libcplatTest/argparser/argparserTest/argparser.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/console/consoleTest/console.c](../../../test/src/libcplatTest/console/consoleTest/console.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/prompt/pinnedPromptTest/pinned_prompt.c](../../../test/src/libcplatTest/prompt/pinnedPromptTest/pinned_prompt.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/prompt/promptLinuxTest/prompt_linux.c](../../../test/src/libcplatTest/prompt/promptLinuxTest/prompt_linux.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/prompt/promptTest/prompt.c](../../../test/src/libcplatTest/prompt/promptTest/prompt.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/prompt/promptWindowsTest/prompt_windows.c](../../../test/src/libcplatTest/prompt/promptWindowsTest/prompt_windows.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/runtime/memoryLockTest/memory_lock.c](../../../test/src/libcplatTest/runtime/memoryLockTest/memory_lock.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/runtime/processTest/process.c](../../../test/src/libcplatTest/runtime/processTest/process.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/runtime/shutdownTest/shutdown.c](../../../test/src/libcplatTest/runtime/shutdownTest/shutdown.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/runtime/symLoaderResolveTest/sym_loader_resolve.c](../../../test/src/libcplatTest/runtime/symLoaderResolveTest/sym_loader_resolve.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/service/serviceLinuxTest/service_linux_events.c](../../../test/src/libcplatTest/service/serviceLinuxTest/service_linux_events.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/sync/syncTest/sync_linux.c](../../../test/src/libcplatTest/sync/syncTest/sync_linux.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/trace/traceTest/tracer.c](../../../test/src/libcplatTest/trace/traceTest/tracer.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_session.c](../../../test/src/libcplatTest/trace/trace_etw_sessionTest/trace_etw_session.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/cplat/test/src/libcplatTest/trace/trace_fileTest/trace_file.c](../../../test/src/libcplatTest/trace/trace_fileTest/trace_file.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/lua/prod/libsrc/lua/lauxlib.c](../../../../lua/prod/libsrc/lua/lauxlib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/lbaselib.c](../../../../lua/prod/libsrc/lua/lbaselib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/ldebug.c](../../../../lua/prod/libsrc/lua/ldebug.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/lmathlib.c](../../../../lua/prod/libsrc/lua/lmathlib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/loslib.c](../../../../lua/prod/libsrc/lua/loslib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/lstrlib.c](../../../../lua/prod/libsrc/lua/lstrlib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/ltablib.c](../../../../lua/prod/libsrc/lua/ltablib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/lutf8lib.c](../../../../lua/prod/libsrc/lua/lutf8lib.c) | 外部配布物。手動変更しない |
| [app/lua/prod/libsrc/lua/lvm.c](../../../../lua/prod/libsrc/lua/lvm.c) | 外部配布物。手動変更しない |
| [app/porter/test/src/cmd/linux/tcpServerLinuxTest/tcpServer_linux.c](../../../../porter/test/src/cmd/linux/tcpServerLinuxTest/tcpServer_linux.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/cmd/porterTestOutputTest/porter-test.c](../../../../porter/test/src/cmd/porterTestOutputTest/porter-test.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/cmd/porterTestOutputTracerTest/porter-test.c](../../../../porter/test/src/cmd/porterTestOutputTracerTest/porter-test.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/libporter/packetEmissionTest/potr_health_thread.c](../../../../porter/test/src/libporter/packetEmissionTest/potr_health_thread.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/libporter/packetEmissionTest/potr_recv_thread.c](../../../../porter/test/src/libporter/packetEmissionTest/potr_recv_thread.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/libporter/packetEmissionTest/potr_send_thread.c](../../../../porter/test/src/libporter/packetEmissionTest/potr_send_thread.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/libporter/packetEmissionTest/thread_recv_window.c](../../../../porter/test/src/libporter/packetEmissionTest/thread_recv_window.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/libporter/potrFlowControlTest/potr_flow_control.c](../../../../porter/test/src/libporter/potrFlowControlTest/potr_flow_control.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/porter/test/src/libporter/threadRecvWindowTest/thread_recv_window.c](../../../../porter/test/src/libporter/threadRecvWindowTest/thread_recv_window.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/sqlite/prod/include/sqlite3.h](../../../../sqlite/prod/include/sqlite3.h) | 外部配布物。手動変更しない |
| [app/sqlite/prod/include/sqlite3ext.h](../../../../sqlite/prod/include/sqlite3ext.h) | 外部配布物。手動変更しない |
| [app/sqlite/prod/include_internal/sqlite3_app_namespace.h](../../../../sqlite/prod/include_internal/sqlite3_app_namespace.h) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/sqlite/prod/include_internal/sqlite3_app_undef.h](../../../../sqlite/prod/include_internal/sqlite3_app_undef.h) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/sqlite/prod/libsrc/sqlite3/sqlite3.c](../../../../sqlite/prod/libsrc/sqlite3/sqlite3.c) | 外部配布物。手動変更しない |
| [app/sqlite/prod/src/cmd/sqlite3/shell.c](../../../../sqlite/prod/src/cmd/sqlite3/shell.c) | 外部配布物。手動変更しない |
| [app/string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sample.c](../../../../string-catalog-sample/test/src/cmd/string-catalog-filter-sampleTest/string-catalog-filter-sample.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/struct-meta/test/src/structMetaIndexFailureTest/index.c](../../../../struct-meta/test/src/structMetaIndexFailureTest/index.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/struct-meta/test/src/structMetaIndexTest/index.c](../../../../struct-meta/test/src/structMetaIndexTest/index.c) | 生成・展開されたファイル。正本や生成元を変更して再生成 |
| [app/zlib/prod/include/zlib.h](../../../../zlib/prod/include/zlib.h) | 外部配布物。手動変更しない |
| [app/zlib/prod/libsrc/zlib/deflate.c](../../../../zlib/prod/libsrc/zlib/deflate.c) | 外部配布物。手動変更しない |

版 15 の棚卸しは、各候補の意味・単位・境界・移行方法と正本の区別を記録する段階を完了しました。時刻値以外の Times・世代寿命・ホップ数、C++ 標準待機 API と外部 API の境界を区別しています。移行が完了したことや全件の動作検証を終えたことは意味しません。残る判断は Q-061 の通信メタデータです。

Windows の境界確認を追加し、UTC の 10000-01-01 00:00 が Eastern Standard Time の 9999-12-31 19:00 に変換できることを確認しました。ローカル年の上限と UTC の秒値の範囲を同じにせず、ローカルが 9999 年に収まる上限付近の逆変換も受入条件へ含めます。

分類表は各ファイルの主用途を示します。同じファイルに複数の時刻値がある場合も、UTC・単調時刻・時間幅・境界の区別を個々の値へ適用します。候補数を修正件数として扱わず、変更 API の参照と型・単位の残存確認を実装時にも行います。

Q-061 のレビューではヘッダー長の増分、既存の予約欄の再利用、全数値のネットワーク バイト順、正規形、欠測時の通知を補足しました。版を表す欄を旧版と同じ位置に維持し、短い旧版フレームでも共通の先頭部分で版を拒否できる配置を提案しています。

簡易 ADR の現在の決定も照合し、初期の「型名未確定」「24 バイト案から追加確認」「整形の丸めは後続」といった記載を、保存済みの合意内容へ更新しました。以前の回答と判断の経緯は保持しています。

版 15 の確認: 相対参照 1190 件、質問 61 件の連番、回答 3 件の解決状態、追加 Q-061 の未回答状態、簡易 ADR 54 件、CURRENT が 1 件であることを確認しました。通信ヘッダーの幅の合計も A の 88 バイト・B の 80 バイトと一致しました。

版 16: Q-061 の A を保存済み文書から受付しました。設計の有効な質問はすべて解決済みで、失効・変更済みの旧質問を除いて 57 問、簡易 ADR は 55 件です。6 観点に未解決の前提がないことを確認し、第 1 ゲートを通過しました。最終仕様の作成へ進みます。

最終仕様の版 1 を作成しました。87 関数の宣言と型の配置を一時 C ファイルに抽出し、Linux の GCC (C11) と g++ (C++17) で警告をエラー扱いにして構文とサイズ・アラインメント・メンバー位置を確認しました。実装本体・Windows/MSVC の ABI・実際の動作の検証は含みません。

Gemini に仕様本文の整合性と日本語の確認を依頼しました。既決のゼロ加減算の例外、set_ambiguous 後の分解日時の保持、API の所属ヘッダーと結果コードの表記を明確にしました。年の範囲と整形可能な時差は既存の範囲・形式の規定と照合しました。公開フィールドの直接書き換えを受理する新しい契約や、NULL を省略指定として使う契約は追加していません。

最終仕様提示前の確認: 相対参照 1199 件、質問 61 件の連番 (解決済み 57 件、変更済み 2 件、失効 2 件)、簡易 ADR 55 件、公開関数 87 件の重複なし、各文書のタイトル 1 件と CURRENT 1 件を確認しました。最終仕様の本文は Q&A と判断記録を参照せずに読める構成です。第 2 ゲートは承認待ちで、対象のソース・設定・正本文書は変更していません。

対象 5 文書の書式は dry-run の差分を確認してから整形します。最終仕様の見出しの先頭にある型の数を節番号と誤認する変換は、見出しを具体的な型名へ書き換えて回避しました。ほかの変換は空白・改行で、仕様の変更を含みません。

2026-11-30: ユーザーの「着手してください」を最終仕様版 1 の第 2 ゲート承認として記録しました。clock_core (luna xhigh) に時計・4 型・ローカル解決、wait_migration (luna xhigh) に待機と cplat 内利用側、integration (luna high) にモック・エクスポート・他 app・正本文書を割り当てました。root は担当間の依存調整と仕様照合、検証結果のレビューを行います。Git 書き込み操作と全体テストはこの承認に含めません。

実装中間記録 (2026-11-30): clock_core から Linux の数値コア局所テスト 24 件成功 (時間幅 7、単調時刻 6、UTC 7、暦 4)、警告 0 件の報告を受付しました。単調時刻への非負制約をレビューで検出し、符号付き全域へ修正済みです。porter の製品ライブラリは局所ビルド成功、今回のパディング警告 3 件を修正して対象警告 0 件を確認したとの報告を受付しました。待機の Linux オブジェクトはコンパイルを進めていますが、暦 API の二重定義によるリンク失敗を時計担当と調整中です。ローカル日時の OS 規則解決、待機の Windows 確認、モック・エクスポートの検証、利用側・設定と各テストは未完了です。

実装時の追加確認: porter の設定別制御指定の適用範囲に未確定の 2 点を検出し、Q-062・Q-063 を追記しました。対話の非同期質問にも同じ確認を提示しています。回答に依存する設定動作の確定を保留し、承認済み仕様の他の範囲と数値解析は継続します。旧 0 の意味を保持する対応表は clock_core の調査に記録しています。

回答受付: Q-062 A、Q-063 B を保存済み文書から確認し、LADR-056・LADR-057 へ記録しました。対象 3 項目の 0s は拒否し、service health の disabled は許可します。新しい設定許可範囲は最終仕様の次版へ反映する必要があります。

実行制約: luna xhigh/high の全担当が利用上限エラーで停止しました。指定モデルでの実装継続は現在できません。未完了は porter 内部時刻と設定の接続・テスト、旧時計 API 削除、IPC 公開待機引数の型移行、各テスト実行、モックの重複 delegate のリンク不整合解消です。configDecodeTest はコンパイル成功・リンク未成功であり、成功テストとして数えません。ユーザー指定に従い root は実装担当を代替せず、管理とレビューに限定します。

再開記録: ユーザーの利用可能との連絡を受け、luna xhigh/high の既存担当 3 件へ再開を指示しました。integration と clock_core から利用可能との応答を確認し、保存済み Q-062 A・Q-063 B と残作業を引き継ぎました。前項の利用上限による停止は過去の経緯であり、現在は作業を再開しています。旧 API の削除、porter の設定・内部時刻と各テスト、IPC 公開待機引数の移行は未完了です。

検証記録の追補: 時計の Linux 数値コア 24 件とローカル日時 16 件が成功し、時計の Windows 関連ファイルの MSVC コンパイル・Doxygen 生成も警告なしとの報告を受けました。待機・利用側の Windows 関連 25 ファイルは警告なしでコンパイル済みです。これらは担当報告の局所検証であり、全対象のテスト実行完了を意味しません。

5 時間制限復旧後の再開記録: ユーザーの明示指示で既存 luna xhigh/high 3 担当を再開し、全担当から利用可能と確認しました。root は管理とレビューを継続します。IPC 移行は Linux unit 16・transport 8・E2E 4 件成功、Windows 関連コンパイル警告なしで完了報告を受けています。porter 設定関連テストと設定生成 68 件も成功報告済みです。待機の主要局所テスト 120 件と時計の局所テストは既存結果を再利用します。最新の porter health 17・auth 80・受信 health 32・handle 4 件の成功を担当ログから確認しました。

現在の残作業: porter の flow-control・送受信・socket・security/health の数値ミリ秒保持と暫定変換を廃止し、対応テストと警告を確認します。packetEmissionTest は typed mock wrapper 未追随によるリンク失敗を修正中です。型付き高速キャッシュは性能確認が未完了です。旧 API の宣言・実装・モック・エクスポート・旧テストは live 利用ゼロ確認後に削除し、関連の局所検証まで行います。前段落以前の停止・未検証の記録は当時の経緯であり、ここに記した最新状態と区別します。

性能測定の担当変更: ユーザーの明示指示により、型付きキャッシュ等の性能測定は grok に依頼する計画とします。luna は追加の性能測定を実行せず、比較対象コード、旧版と新版の条件、1024 slot、実 helper の直接呼び出し、writer 競合・fallback を含む条件、実行手順と評価項目を準備します。既存の単一スレッド合成値は制約付き参考記録にとどめ、性能の受入結果とは扱いません。grok への実依頼と測定結果のレビューは未実施です。通常の実装・正しさの局所検証は継続します。

自走範囲の追加指示: ユーザーが残対策・grok への性能測定依頼・結果収集までの実行を明示承認しました。grok CLI の存在と headless 起動手順を確認し、integration に実依頼・追跡・生ログと結果収集を割り当てました。clock_core は残る POTR_WAIT_MS_MAX の各用途を分類し、OS 単発上限に由来する設定上限を解消して境界検証します。性能測定の実行は grok が担当し、luna は実装対策と通常の局所検証を担当します。

最終局所確認の集計: cplat 時計 53 件・export 2 件、porter flow-control 163 件・socket 16 件・受信 18 件・packet emission 10 件が成功しました。送信 49 件のうち初回失敗 2 件は修正後の再実行で成功しています。同時リンクによる Permission denied と古い mock ABI の不一致は、再ビルドと競合なしの再実行で解消しました。これらは担当報告であり、root は上限残件と測定結果を含む最終照合を継続中です。

CI 実行準備: ユーザーがコンパイル可能な変更を main へ push して CI を実行する方針を指示しました。root が担当編集を停止して差分を固定し、cplat・porter の最新製品ビルド成功を確認しました。cplat、porter、親 workspace の順にコミット・push し、親 main の push workflow で CI を起動します。grok 測定・最終監査・成果物受入は未完了であり、この push を作業完了とは扱いません。
