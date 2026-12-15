<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-15 16:49:21 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: 261214-cplat-scan-fields-backlog.md、261214-cplat-scan-fields-advisory.md
下流文書: 261215-cplat-scan-fields-discussion.md、261215-cplat-scan-fields-lightadr.md、261215-cplat-scan-fields-design.md、261215-cplat-scan-fields-backlog.md (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (SKILL.md) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261215 cplat 空白区切り行解析 全体管理

## 案件の識別

検討 ID: 261215-cplat-scan-fields

検討用 Markdown の版: 2

状態: 検討中 (版 2 の質問 Q-029 から Q-039 と、未解決の Q-001、Q-004 の回答待ち)

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- 🔁️ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (cplat の scanf 系の API、規範、第一者の app の利用箇所。codex の GPT-6.3-Astra (推論の強さ medium) に委譲。製品コードで scanf 系により文字列を取り出す箇所は 0 件、テストに 9 件)
    - ✅ 1.2. 課題・論点の抽出と確認項目 (版 1 の質問 [Q-001](261215-cplat-scan-fields-discussion.md#q-001-主な利用者) から [Q-028](261215-cplat-scan-fields-discussion.md#q-028-互換性の検証範囲)) の作成 (codex が作成し、まとめ役がレビューして Q-010 と Q-020 の推奨を改訂)
    - ✅ 1.3. ユーザー回答の受付と記録 (版 1。Q-001 から Q-005 に回答。ユーザーが質問の質を指摘し、作り直しを指示)
    - ✅ 1.4. 版 1 の回答 (Q-001 から Q-005) の検証と、理想の ABI の提案に基づく版 2 の質問 (Q-029 から Q-039) の作成 (Fable に委譲。Q-006 から Q-028 は取り下げ。Q-002 と Q-003 を簡易 ADR に反映)
    - 🔁️ 1.5. ユーザー回答の受付と記録 (版 2)
    - ⏸️ 1.6. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
- ⏸️ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ⏸️ 2.1. 全論点の未解決事項・質問の解消確認
    - ⏸️ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ⏸️ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ⏸️ 3.1. 最終仕様 (`261215-cplat-scan-fields-design.md`) の作成
    - ⏸️ 3.2. 受入条件と整合性の確認
    - ⏸️ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ⏸️ 4. 承認された最終仕様に従った作業の実施 (項目は最終仕様の作成時に具体化する)
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: 未確認 (cplat の scanf 系で文字列を取り出す API と、その利用箇所、規範。範囲は質問で確認する)

今回の対象範囲: 未確認

書き込み可能な検討文書: この文書、検討用 Markdown (`261215-cplat-scan-fields-discussion.md`)、簡易 ADR (`261215-cplat-scan-fields-lightadr.md`)、残課題一覧 (`261215-cplat-scan-fields-backlog.md`、必要時)、対策元の残課題一覧 (`261214-cplat-scan-fields-backlog.md`)

参照資料と版:

- [対策元の残課題一覧](261214-cplat-scan-fields-backlog.md) の BL-001 (2026-12-14 18:39:34 JST 版)
- [調査結果のアドバイザリ](261214-cplat-scan-fields-advisory.md) (2026-12-14 20:53:30 JST 版、agy 作成)
- 現状把握 (2026-12-15 13:06 時点、codex): cplat の scanf 系の公開関数は 6 個で、Linux と Windows とも標準の `vscanf`、`vfscanf`、`vsscanf` に委譲し、格納先の容量や項目の境界を検査する処理はない。GCC では `format(scanf, ...)` 属性で書式と引数の型を検査する。第一者の app の製品コードで scanf 系により文字列を取り出す箇所は 0 件 (製品の 1 件は ETW の GUID の 16 進数の解析)、テストに 9 件 (いずれも幅指定付き)
- 先行案件の最終仕様 [261215-cplat-line-buffer-design.md](261215-cplat-line-buffer-design.md) (行の読み込みは `cplat_line_buffer_read`。この案件は読み込んだ行の解析を扱う)

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 未解決 | [Q-001](261215-cplat-scan-fields-discussion.md#q-001-主な利用者)、[Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案) (Q-002 は解決済み) |
| 範囲・境界 | 未解決 | [Q-004](261215-cplat-scan-fields-discussion.md#q-004-対象アプリケーション)、[Q-036](261215-cplat-scan-fields-discussion.md#q-036-ストリーム版の-scanf-系の扱い)、[Q-039](261215-cplat-scan-fields-discussion.md#q-039-既存コードの移行範囲) (Q-003 は解決済み) |
| 入力・根拠 | 未解決 | 版 2 の調査 (Q-029 の Context に利用箇所と世間の事例を記載)。世間の事例は記憶に基づく記載で原典は未照合。[Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案) |
| 整合性・依存関係 | 未解決 | [Q-031](261215-cplat-scan-fields-discussion.md#q-031-項目分割と-scanf-系の使い分け)、[Q-032](261215-cplat-scan-fields-discussion.md#q-032-scanf-系に残す変換指定)、[Q-033](261215-cplat-scan-fields-discussion.md#q-033-scanf-系を使う箇所の注記)、[Q-037](261215-cplat-scan-fields-discussion.md#q-037-項目を取り出す-api-の形) |
| 実現性・例外 | 未解決 | [Q-030](261215-cplat-scan-fields-discussion.md#q-030-空白の定義)、[Q-034](261215-cplat-scan-fields-discussion.md#q-034-危険な書式の実行時の拒否)、[Q-035](261215-cplat-scan-fields-discussion.md#q-035-guid-解析の厳密化)、[Q-038](261215-cplat-scan-fields-discussion.md#q-038-範囲を指定する数値変換) |
| 受入条件・検証 | 未解決 | 最終仕様の作成時に、版 2 の回答から受入条件を定めます。[Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案)、[Q-039](261215-cplat-scan-fields-discussion.md#q-039-既存コードの移行範囲) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261215-cplat-scan-fields-discussion.md#q-001-主な利用者) | 主な利用者 | 未解決 | 補足の確認を Q-030、Q-031 で実施 | 未反映 |
| [Q-002](261215-cplat-scan-fields-discussion.md#q-002-解決する問題) | 解決する問題 | 解決済み | Q-001 | LADR-001 |
| [Q-003](261215-cplat-scan-fields-discussion.md#q-003-対象とする入力元) | 対象とする入力元 | 解決済み | Q-002 | LADR-002 |
| [Q-004](261215-cplat-scan-fields-discussion.md#q-004-対象アプリケーション) | 対象アプリケーション | 未解決 | Q-001、補足の範囲を Q-039 で確認 | 未反映 |
| [Q-005](261215-cplat-scan-fields-discussion.md#q-005-既存コードの移行) | 既存コードの移行 | 回答済み | Q-003、Q-004、意図不明。Q-032、Q-033、Q-035、Q-039 で再生成 | 未反映 |
| [Q-006](261215-cplat-scan-fields-discussion.md#q-006-既存関数の互換性) | 既存関数の互換性 | 取り下げ | Q-003 | なし (版 2 で取り下げ) |
| [Q-007](261215-cplat-scan-fields-discussion.md#q-007-幅指定の利用規則) | 幅指定の利用規則 | 取り下げ | Q-002、Q-006 | なし (版 2 で取り下げ) |
| [Q-008](261215-cplat-scan-fields-discussion.md#q-008-規範の改定範囲) | 規範の改定範囲 | 取り下げ | Q-004、Q-007 | なし (版 2 で取り下げ) |
| [Q-009](261215-cplat-scan-fields-discussion.md#q-009-基準にする入力例) | 基準にする入力例 | 取り下げ | Q-001、Q-002 | なし (版 2 で取り下げ) |
| [Q-010](261215-cplat-scan-fields-discussion.md#q-010-解析方式) | 解析方式 | 取り下げ | Q-002、Q-003、Q-009 | なし (版 2 で取り下げ) |
| [Q-011](261215-cplat-scan-fields-discussion.md#q-011-両環境での解析結果) | 両環境での解析結果 | 取り下げ | Q-006、Q-010 | なし (版 2 で取り下げ) |
| [Q-012](261215-cplat-scan-fields-discussion.md#q-012-解析に渡す入力) | 解析に渡す入力 | 取り下げ | Q-003、Q-010 | なし (版 2 で取り下げ) |
| [Q-013](261215-cplat-scan-fields-discussion.md#q-013-途中の-nul) | 途中の NUL | 取り下げ | Q-012 | なし (版 2 で取り下げ) |
| [Q-014](261215-cplat-scan-fields-discussion.md#q-014-区切りの定義) | 区切りの定義 | 取り下げ | Q-009、Q-011 | なし (版 2 で取り下げ) |
| [Q-015](261215-cplat-scan-fields-discussion.md#q-015-項目数の過不足) | 項目数の過不足 | 取り下げ | Q-009、Q-014 | なし (版 2 で取り下げ) |
| [Q-016](261215-cplat-scan-fields-discussion.md#q-016-文字列の容量指定) | 文字列の容量指定 | 取り下げ | Q-010 | なし (版 2 で取り下げ) |
| [Q-017](261215-cplat-scan-fields-discussion.md#q-017-変換する型) | 変換する型 | 取り下げ | Q-009、Q-010 | なし (版 2 で取り下げ) |
| [Q-018](261215-cplat-scan-fields-discussion.md#q-018-数値の許容範囲) | 数値の許容範囲 | 取り下げ | Q-017 | なし (版 2 で取り下げ) |
| [Q-019](261215-cplat-scan-fields-discussion.md#q-019-入力の保持) | 入力の保持 | 取り下げ | Q-010、Q-012 | なし (版 2 で取り下げ) |
| [Q-020](261215-cplat-scan-fields-discussion.md#q-020-作業領域の確保) | 作業領域の確保 | 取り下げ | Q-019 | なし (版 2 で取り下げ) |
| [Q-021](261215-cplat-scan-fields-discussion.md#q-021-失敗時の出力) | 失敗時の出力 | 取り下げ | Q-010、Q-015、Q-017 | なし (版 2 で取り下げ) |
| [Q-022](261215-cplat-scan-fields-discussion.md#q-022-格納先の重なり) | 格納先の重なり | 取り下げ | Q-016、Q-019、Q-021 | なし (版 2 で取り下げ) |
| [Q-023](261215-cplat-scan-fields-discussion.md#q-023-失敗理由の通知) | 失敗理由の通知 | 取り下げ | Q-013、Q-015、Q-018、Q-020、Q-021 | なし (版 2 で取り下げ) |
| [Q-024](261215-cplat-scan-fields-discussion.md#q-024-複数の異常の優先順) | 複数の異常の優先順 | 取り下げ | Q-023 | なし (版 2 で取り下げ) |
| [Q-025](261215-cplat-scan-fields-discussion.md#q-025-静的検査の受入条件) | 静的検査の受入条件 | 取り下げ | Q-010、Q-011、Q-016、Q-017 | なし (版 2 で取り下げ) |
| [Q-026](261215-cplat-scan-fields-discussion.md#q-026-行解析の受入条件) | 行解析の受入条件 | 取り下げ | Q-013〜Q-016、Q-018、Q-020、Q-021、Q-024 | なし (版 2 で取り下げ) |
| [Q-027](261215-cplat-scan-fields-discussion.md#q-027-行入力との結合試験) | 行入力との結合試験 | 取り下げ | Q-012、Q-026 | なし (版 2 で取り下げ) |
| [Q-028](261215-cplat-scan-fields-discussion.md#q-028-互換性の検証範囲) | 互換性の検証範囲 | 取り下げ | Q-005、Q-006、Q-008、Q-011、Q-025、Q-027 | なし (版 2 で取り下げ) |
| [Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案) | 理想の ABI の全体案 | 未回答 | Q-001〜Q-005 | 未反映 |
| [Q-030](261215-cplat-scan-fields-discussion.md#q-030-空白の定義) | 空白の定義 | 未回答 | Q-001、Q-029 | 未反映 |
| [Q-031](261215-cplat-scan-fields-discussion.md#q-031-項目分割と-scanf-系の使い分け) | 項目分割と scanf 系の使い分け | 未回答 | Q-001、Q-029 | 未反映 |
| [Q-032](261215-cplat-scan-fields-discussion.md#q-032-scanf-系に残す変換指定) | scanf 系に残す変換指定 | 未回答 | Q-005、Q-029 | 未反映 |
| [Q-033](261215-cplat-scan-fields-discussion.md#q-033-scanf-系を使う箇所の注記) | scanf 系を使う箇所の注記 | 未回答 | Q-005、Q-032 | 未反映 |
| [Q-034](261215-cplat-scan-fields-discussion.md#q-034-危険な書式の実行時の拒否) | 危険な書式の実行時の拒否 | 未回答 | Q-032 | 未反映 |
| [Q-035](261215-cplat-scan-fields-discussion.md#q-035-guid-解析の厳密化) | GUID 解析の厳密化 | 未回答 | Q-005、Q-032 | 未反映 |
| [Q-036](261215-cplat-scan-fields-discussion.md#q-036-ストリーム版の-scanf-系の扱い) | ストリーム版の scanf 系の扱い | 未回答 | Q-003、Q-029 | 未反映 |
| [Q-037](261215-cplat-scan-fields-discussion.md#q-037-項目を取り出す-api-の形) | 項目を取り出す API の形 | 未回答 | Q-029、Q-031 | 未反映 |
| [Q-038](261215-cplat-scan-fields-discussion.md#q-038-範囲を指定する数値変換) | 範囲を指定する数値変換 | 未回答 | Q-029 | 未反映 |
| [Q-039](261215-cplat-scan-fields-discussion.md#q-039-既存コードの移行範囲) | 既存コードの移行範囲 | 未回答 | Q-004、Q-005、Q-029 | 未反映 |

## 対象成果物と合意版

最終仕様の設計書: `261215-cplat-scan-fields-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 未確定

最終仕様の合意版 (第 2 ゲート): 未承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-15 13:00 | 案件の開始 | ユーザーの指示で、対策元の残課題一覧の BL-001 を起点に案件を開始しました。現状把握と検討用 Markdown の版 1 の作成を codex の GPT-6.3-Astra (推論の強さ medium) に委譲しました (指示のモデル名「GOT-5.3-Astra」は、利用できる gpt-6.3-astra と解釈)。全体管理文書はまとめ役が作成・更新します |
| 2026-12-15 13:08 | 版 1 の質問 | codex が現状把握と検討用 Markdown の版 1 (Q-001 から Q-028) を作成しました。まとめ役がレビューし、既存機能の範囲を優先していた Q-010 (解析方式) と Q-020 (作業領域の確保) の推奨を、cplat の正しい最終形を優先する案 (型付きの公開 API、範囲での切り出し) に改めました。回答を依頼します |
| 2026-12-15 16:33 | 版 1 への指摘 | ユーザーが Q-001 から Q-005 に回答したうえで、「全体的に質問の質が悪い。何を維持しようとしているのか文面から読みとけない」と指摘しました。安全性、C 標準 API と同じ使い勝手、世間の事例に近い Linux と Windows の共通基盤の順に重視し、cplat の破壊的変更も許容する方針です。現在の利用例と今後のユース ケースから理想の ABI を検討して提案するよう指示があり、作り直しを Fable に委譲しました。Q-006 から Q-028 は取り下げます |
| 2026-12-15 16:49 | 版 2 の質問 | Fable が利用箇所と世間の事例を調べ、理想の ABI の全体案を [Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案) に示し、Q-030 から Q-039 で判断の要る点を問う版 2 を作成しました。Q-002 と Q-003 を解決済みとし、簡易 ADR (LADR-001、LADR-002) を作成しました。Q-001 と Q-004 は補足の確認のため未解決、Q-005 は意図不明として回答済みです。回答を依頼します |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
