<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: 261214-cplat-scan-fields-backlog.md、261214-cplat-scan-fields-advisory.md
下流文書: 261215-cplat-scan-fields-discussion.md、261215-cplat-scan-fields-lightadr.md、261215-cplat-scan-fields-design.md、261215-cplat-scan-fields-backlog.md (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (SKILL.md) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261215 cplat 空白区切り行解析 全体管理

## 案件の識別

検討 ID: 261215-cplat-scan-fields

検討用 Markdown の版: 10

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (cplat の scanf 系の API、規範、第一者の app の利用箇所。codex の GPT-6.3-Astra (推論の強さ medium) に委譲。製品コードで scanf 系により文字列を取り出す箇所は 0 件、テストに 9 件)
    - ✅ 1.2. 課題・論点の抽出と確認項目 (版 1 の質問 [Q-001](261215-cplat-scan-fields-discussion.md#q-001-主な利用者) から [Q-028](261215-cplat-scan-fields-discussion.md#q-028-互換性の検証範囲)) の作成 (codex が作成し、まとめ役がレビューして Q-010 と Q-020 の推奨を改訂)
    - ✅ 1.3. ユーザー回答の受付と記録 (版 1。Q-001 から Q-005 に回答。ユーザーが質問の質を指摘し、作り直しを指示)
    - ✅ 1.4. 版 1 の回答 (Q-001 から Q-005) の検証と、理想の ABI の提案に基づく版 2 の質問 (Q-029 から Q-039) の作成 (Fable に委譲。Q-006 から Q-028 は取り下げ。Q-002 と Q-003 を簡易 ADR に反映)
    - ✅ 1.5. ユーザー回答の受付と記録 (版 2)
    - ✅ 1.6. 版 2 の回答検証、簡易 ADR (LADR-003 から LADR-007) 反映、残課題一覧 (BL-001) の作成、版 3 の質問 (Q-040) の作成
    - ✅ 1.7. ユーザー回答の受付と記録 (版 3)
    - ✅ 1.8. 版 3 の回答検証、簡易 ADR 反映、WBS 見直し (Q-040 で Q-001 と Q-030 も解決)
    - ✅ 1.9. ユーザー回答の受付と記録 (版 5。最終仕様の下書きで判明した Q-041 から Q-045)
    - ✅ 1.10. 版 5 の回答検証、簡易 ADR 反映 (LADR-003、LADR-006)、第 1 ゲートの再確認
    - ✅ 1.11. 範囲に加えた BL-001 (行のコメントと空行の読み飛ばし) と BL-002 (argparser の整数の値の範囲指定) の調査と、版 7 の質問 (Q-046 から Q-054) の作成 (Fable に委譲)
    - ✅ 1.12. ユーザー回答の受付と記録 (版 7)
    - ✅ 1.13. 版 7 の回答検証、簡易 ADR (LADR-008、LADR-009) 反映、第 1 ゲートの再確認
    - ✅ 1.14. ユーザー回答の受付と記録 (版 9。最終仕様の追加で判明した Q-055)
    - ✅ 1.15. 版 9 の回答検証、簡易 ADR (LADR-009) 反映、第 1 ゲートの再確認
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261215-cplat-scan-fields-design.md`) の作成 (Fable が下書きと 2 回の改訂を行い、まとめ役が確認して規範の残存確認に MSVC 固有の変換関数を追加)
    - ✅ 3.2. 受入条件と整合性の確認
    - ✅ 3.3. 最終仕様への BL-001 と BL-002 の追加 (Fable が追加と 2 回の改訂を行い、まとめ役が確認して条件付きの検査の結果コードを補記)
    - ✅ 3.4. 最終仕様の承認の受付 (第 2 ゲート。BL-001 と BL-002 を加えた最終仕様で改めて依頼)
- ✅ 4. 承認された最終仕様に従った作業の実施 (段階に分けて進める。ユーザーの了承済み)
    - ✅ 4.1. cplat の基盤 (行の解析と数値変換): 機能仕様、`CPLAT_ERR_MULTIPLE_LINES`、項目分割の 2 関数、範囲付きの整数変換の 17 関数、`cplat_sscanf` の拒否、4 関数の廃止、mock_cplat、テスト、規範と逆引き
    - ✅ 4.2. コメントと空行の読み飛ばし: `cplat_line_strip_comment`、`cplat_line_is_blank`、機能仕様、mock_cplat、テスト、規範と逆引き
    - ✅ 4.3. 引数解析: 範囲付きと 64 bit の登録の 40 関数、既存の 8 関数の実装の変更、`cplat_argparser_is_specified` の 2 関数、文言、機能仕様、mock_cplat、テスト、規範と逆引き
    - ✅ 4.4. 各 app の移行 (行の解析と数値変換): cplat、porter、string-catalog-sample、struct-meta、process-orchestration-sample (Linux で確認。Windows 専用の変更は 4.6)
    - ✅ 4.5. 各 app の移行 (引数解析): cplat、porter、process-orchestration-sample (Linux で確認。Windows 専用の変更は 4.6)
    - ✅ 4.6. Windows での確認 (Windows 側のセッションに依頼) (Windows 側のセッションで全項目が成功。stringTest は修正後の再確認で 78 件成功)
    - ✅ 4.7. 全体の確認 (注記と残存確認の grep、機能仕様の検証、サブモジュールの参照の更新、CI) (CI 49596443621 の全ジョブが成功、`*-warns` なし)
    - ✅ 4.8. 受入条件との照合と、簡易 ADR の最終確認 (138 行を照合。テストを加えた M-15 は CI 49710175544 の Windows で orchestrationE2ETest の 7 件が成功)
    - ✅ 4.9. 残課題一覧の再構築と整理、起点の残課題一覧の最終状態の記録 (案件の残課題一覧の BL-001 と BL-002 は 4.2 と 4.3 で対応済みのため、残課題一覧を削除。対策元の BL-001 を対応済み)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (ユーザーの指示により、全案件の完了時にまとめて提示する)
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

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
| 目的・利用者 | 確認済み | LADR-001、LADR-003 (Q-001、Q-002、Q-029、Q-040 は解決済み) |
| 範囲・境界 | 確認済み | LADR-002 (入力元と 4 関数の廃止)、LADR-007 (移行範囲)、BL-001 (コメントと空行の読み飛ばしは範囲外) |
| 入力・根拠 | 確認済み | 版 2 の調査 (Q-029 の Context)。世間の事例は記憶に基づく記載で原典は未照合のため、最終仕様では事例を根拠に用いない |
| 整合性・依存関係 | 確認済み | LADR-004 (使い分け)、LADR-005 (安全な変換指定と注記)、LADR-003 (API の形) |
| 実現性・例外 | 確認済み | LADR-003 (空白は改行を除く 5 文字、改行を含む入力は失敗)、LADR-005 (危険な書式は EOF で拒否、GUID の検査)、LADR-006 (範囲付きの数値変換) |
| 受入条件・検証 | 確認済み | LADR-001 から LADR-007 から、最終仕様で受入条件を定めます。可変個数の項目の定義ファイルの例を含めます (LADR-003) |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261215-cplat-scan-fields-discussion.md#q-001-主な利用者) | 主な利用者 | 解決済み | 補足の確認を Q-030、Q-031 で実施 (Q-031 で確認済み。空白の定義は Q-040 待ち) | LADR-003 |
| [Q-002](261215-cplat-scan-fields-discussion.md#q-002-解決する問題) | 解決する問題 | 解決済み | Q-001 | LADR-001 |
| [Q-003](261215-cplat-scan-fields-discussion.md#q-003-対象とする入力元) | 対象とする入力元 | 解決済み | Q-002 | LADR-002 |
| [Q-004](261215-cplat-scan-fields-discussion.md#q-004-対象アプリケーション) | 対象アプリケーション | 解決済み | Q-001、補足の範囲を Q-039 で確認 | LADR-007 |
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
| [Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案) | 理想の ABI の全体案 | 解決済み | Q-001〜Q-005 | LADR-003 |
| [Q-030](261215-cplat-scan-fields-discussion.md#q-030-空白の定義) | 空白の定義 | 解決済み | Q-001、Q-029、Q-040 | LADR-003 |
| [Q-031](261215-cplat-scan-fields-discussion.md#q-031-項目分割と-scanf-系の使い分け) | 項目分割と scanf 系の使い分け | 解決済み | Q-001、Q-029 | LADR-004 |
| [Q-032](261215-cplat-scan-fields-discussion.md#q-032-scanf-系に残す変換指定) | scanf 系に残す変換指定 | 解決済み | Q-005、Q-029 | LADR-005 |
| [Q-033](261215-cplat-scan-fields-discussion.md#q-033-scanf-系を使う箇所の注記) | scanf 系を使う箇所の注記 | 解決済み | Q-005、Q-032 | LADR-005 |
| [Q-034](261215-cplat-scan-fields-discussion.md#q-034-危険な書式の実行時の拒否) | 危険な書式の実行時の拒否 | 解決済み | Q-032 | LADR-005 |
| [Q-035](261215-cplat-scan-fields-discussion.md#q-035-guid-解析の厳密化) | GUID 解析の厳密化 | 解決済み | Q-005、Q-032 | LADR-005 |
| [Q-036](261215-cplat-scan-fields-discussion.md#q-036-ストリーム版の-scanf-系の扱い) | ストリーム版の scanf 系の扱い | 解決済み | Q-003、Q-029 | LADR-002 |
| [Q-037](261215-cplat-scan-fields-discussion.md#q-037-項目を取り出す-api-の形) | 項目を取り出す API の形 | 解決済み | Q-029、Q-031 | LADR-003 |
| [Q-038](261215-cplat-scan-fields-discussion.md#q-038-範囲を指定する数値変換) | 範囲を指定する数値変換 | 解決済み | Q-029 | LADR-006 |
| [Q-039](261215-cplat-scan-fields-discussion.md#q-039-既存コードの移行範囲) | 既存コードの移行範囲 | 解決済み | Q-004、Q-005、Q-029 | LADR-007 |
| [Q-040](261215-cplat-scan-fields-discussion.md#q-040-改行を含む入力の扱い) | 改行を含む入力の扱い | 解決済み | Q-001、Q-030、Q-037 | LADR-003 |
| [Q-041](261215-cplat-scan-fields-discussion.md#q-041-項目分割の関数の名前) | 項目分割の関数の名前 | 解決済み | Q-037、Q-040 | LADR-003 |
| [Q-042](261215-cplat-scan-fields-discussion.md#q-042-項目を-1-個ずつ取り出す関数の形) | 項目を 1 個ずつ取り出す関数の形 | 解決済み | Q-037、Q-040 | LADR-003 |
| [Q-043](261215-cplat-scan-fields-discussion.md#q-043-取り出す項目がない場合の結果) | 取り出す項目がない場合の結果 | 解決済み | Q-042 | LADR-003 |
| [Q-044](261215-cplat-scan-fields-discussion.md#q-044-改行を含む入力の結果コード) | 改行を含む入力の結果コード | 解決済み | Q-040 | LADR-003 |
| [Q-045](261215-cplat-scan-fields-discussion.md#q-045-項目が多すぎる場合の結果コード) | 項目が多すぎる場合の結果コード | 解決済み | Q-044 | LADR-003 |
| [Q-046](261215-cplat-scan-fields-discussion.md#q-046-コメントと空行の読み飛ばしの全体案) | コメントと空行の読み飛ばしの全体案 | 解決済み | BL-001 | LADR-008 |
| [Q-047](261215-cplat-scan-fields-discussion.md#q-047-コメントが始まる位置) | コメントが始まる位置 | 解決済み | Q-046 | LADR-008 |
| [Q-048](261215-cplat-scan-fields-discussion.md#q-048-引用符とエスケープの扱い) | 引用符とエスケープの扱い | 解決済み | Q-046、Q-047 | LADR-008 |
| [Q-049](261215-cplat-scan-fields-discussion.md#q-049-コメントの開始文字) | コメントの開始文字 | 解決済み | Q-046 | LADR-008 |
| [Q-050](261215-cplat-scan-fields-discussion.md#q-050-空行を判定する手段) | 空行を判定する手段 | 解決済み | Q-046 | LADR-008 |
| [Q-051](261215-cplat-scan-fields-discussion.md#q-051-引数解析の範囲指定の全体案) | 引数解析の範囲指定の全体案 | 解決済み | BL-002、Q-038 | LADR-009 |
| [Q-052](261215-cplat-scan-fields-discussion.md#q-052-範囲を指定する登録関数の形) | 範囲を指定する登録関数の形 | 解決済み | Q-038、Q-051 | LADR-009 |
| [Q-053](261215-cplat-scan-fields-discussion.md#q-053-範囲を指定できる型) | 範囲を指定できる型 | 解決済み | Q-051 | LADR-009 |
| [Q-054](261215-cplat-scan-fields-discussion.md#q-054-範囲外の値のエラー表示) | 範囲外の値のエラー表示 | 解決済み | Q-051 | LADR-009 |
| [Q-055](261215-cplat-scan-fields-discussion.md#q-055-項目が指定されたかを知る手段) | 項目が指定されたかを知る手段 | 解決済み | Q-052、Q-053 | LADR-009 |

## 対象成果物と合意版

最終仕様の設計書: `261215-cplat-scan-fields-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 10 (Q-001 から Q-005 と Q-029 から Q-055 が解決済み、Q-006 から Q-028 は取り下げ)

最終仕様の合意版 (第 2 ゲート): 2026-12-15 に承認された版 (cplat df0655d1)

更新予定の成果物: cplat (公開ヘッダー、実装、結果コード、行のコメントと空行の関数、argparser の範囲付きと 64 bit の登録と指定の有無の問い合わせ、mock_cplat、テスト、コーディング規範、公開 API の逆引き、機能仕様、コマンドの移行)、porter (porter-test、config_decode.c、tcpServer_windows.c)、string-catalog-sample、struct-meta、process-orchestration-sample の移行。詳細は最終仕様の「既存コードの移行」と「作業 WBS の案」

受入条件: 最終仕様の「受入条件」の節 (S、N、V、R、F、D、G、M、C、K、B、L、A、P の各表)

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-15 13:00 | 案件の開始 | ユーザーの指示で、対策元の残課題一覧の BL-001 を起点に案件を開始しました。現状把握と検討用 Markdown の版 1 の作成を codex の GPT-6.3-Astra (推論の強さ medium) に委譲しました (指示のモデル名「GOT-5.3-Astra」は、利用できる gpt-6.3-astra と解釈)。全体管理文書はまとめ役が作成・更新します |
| 2026-12-15 13:08 | 版 1 の質問 | codex が現状把握と検討用 Markdown の版 1 (Q-001 から Q-028) を作成しました。まとめ役がレビューし、既存機能の範囲を優先していた Q-010 (解析方式) と Q-020 (作業領域の確保) の推奨を、cplat の正しい最終形を優先する案 (型付きの公開 API、範囲での切り出し) に改めました。回答を依頼します |
| 2026-12-15 16:33 | 版 1 への指摘 | ユーザーが Q-001 から Q-005 に回答したうえで、「全体的に質問の質が悪い。何を維持しようとしているのか文面から読みとけない」と指摘しました。安全性、C 標準 API と同じ使い勝手、世間の事例に近い Linux と Windows の共通基盤の順に重視し、cplat の破壊的変更も許容する方針です。現在の利用例と今後のユース ケースから理想の ABI を検討して提案するよう指示があり、作り直しを Fable に委譲しました。Q-006 から Q-028 は取り下げます |
| 2026-12-15 16:49 | 版 2 の質問 | Fable が利用箇所と世間の事例を調べ、理想の ABI の全体案を [Q-029](261215-cplat-scan-fields-discussion.md#q-029-理想の-abi-の全体案) に示し、Q-030 から Q-039 で判断の要る点を問う版 2 を作成しました。Q-002 と Q-003 を解決済みとし、簡易 ADR (LADR-001、LADR-002) を作成しました。Q-001 と Q-004 は補足の確認のため未解決、Q-005 は意図不明として回答済みです。回答を依頼します |
| 2026-12-15 17:37 | 版 2 の回答の検証 | ユーザーが Q-029 から Q-039 に回答しました (17:34 保存)。Q-029 は全体案の採用に、コメントと空行の読み飛ばしを残課題とする指示と、末尾に任意の個数の項目が続く形式の考慮を加える回答でした。Q-038 は推奨と異なり、17 関数すべてに範囲付きの関数を追加する C でした。10 問と Q-004 を解決済みとし、簡易 ADR (LADR-003 から LADR-007) と残課題一覧 (BL-001) に反映しました。Q-030 は条件付きの回答で、条件が一部しか成り立たないため、版 3 の [Q-040](261215-cplat-scan-fields-discussion.md#q-040-改行を含む入力の扱い) で改行を含む入力の扱いを確認します |
| 2026-12-15 17:43 | 第 1 ゲートの通過 | ユーザーが [Q-040](261215-cplat-scan-fields-discussion.md#q-040-改行を含む入力の扱い) に B (区切りは改行を除く 5 文字、改行を含む入力は失敗) と回答しました (17:42 保存)。Q-001 と Q-030 も解決し、全 6 観点に根拠がそろい、簡易 ADR の各決定が回答と一致することを確かめました。版 4 を合意版とし、最終仕様の作成に進みます。下書きは Fable に委譲します |
| 2026-12-15 17:54 | 最終仕様の下書きと版 5 の質問 | Fable が最終仕様の下書きを作成し、決定から一意に決まらず選んだ点を 11 件報告しました。名前、`cplat_line_next_field` の形、項目がない場合の結果、改行を含む入力の結果コード、項目が多すぎる場合の結果コードの 5 件を [Q-041](261215-cplat-scan-fields-discussion.md#q-041-項目分割の関数の名前) から Q-045 にしました。残り 6 件は決定と規範から導けるため質問にしません。このうち「`cplat_parse_*` の後に利用側で範囲を検査している既存の箇所」は、cplat は新しい機構の導入時に既存箇所を同じ変更で移行するという既存の指示に従い、範囲付きの関数へ移行する対象に加えます。Q-039 の Context のサブモジュールに関する誤記を History で訂正しました |
| 2026-12-15 18:45 | 第 1 ゲートの再通過 | ユーザーが Q-041 から Q-045 にすべて推奨で回答しました (18:44 保存)。簡易 ADR の LADR-003 (名前、形、`CPLAT_ERR_EOF`、`CPLAT_ERR_MULTIPLE_LINES` の新設、`CPLAT_ERR_TOO_MANY_ARGUMENTS`) と LADR-006 (既存の範囲検査の移行) に反映し、版 6 を合意版として第 1 ゲートを再通過しました。最終仕様の改訂を Fable に委譲しました |
| 2026-12-15 18:52 | 最終仕様の提示 | Fable が改訂を 2 回行いました。決定から一意に決まらない点として報告された 15 件は、既存の決定と方針から導けるため、まとめ役が決めて反映しました (argparser の値の範囲指定は範囲外として残課題 BL-002 に記録)。受入条件と整合性を確認し、第 2 ゲートの承認を依頼します |
| 2026-12-15 19:01 | 範囲の追加 | 最終仕様の承認の依頼に対し、ユーザーが「BL-001、BL-002 もあわせて案件の承認対象にしたい。実際の作業はブロックや段階別に行ってよい」と指示しました。案件の残課題一覧の BL-001 と BL-002 を範囲に加え、フェーズ 1 へ戻って調査と質問の作成を Fable に委譲しました。実装は承認後に段階に分けて進めます |
| 2026-12-15 19:03 | Windows での事前確認 | ユーザーの提案で、Windows 側のセッションに MSVC の標準関数の動作の事前確認を依頼し、結果を受け取りました。最終仕様の前提と一致し、仕様の変更は要りません。詳細は「反映と検証の記録」に記載しました |
| 2026-12-15 19:08 | 版 7 の質問 | Fable が BL-001 と BL-002 を調べ、全体案と判断が要る点を [Q-046](261215-cplat-scan-fields-discussion.md#q-046-コメントと空行の読み飛ばしの全体案) から Q-054 として作成しました。回答を依頼します |
| 2026-12-15 19:19 | 第 1 ゲートの再通過 | ユーザーが Q-046 から Q-054 に回答しました (19:17 保存)。Q-053 は推奨と異なり、`int64_t` と `uint64_t` の登録も追加する B でした。Q-052 の補足 (既存の関数は型の全範囲を範囲とする薄いラッパー) は A と一致するため解決済みにしました。追加する 64 bit の登録関数は、Q-052 と Q-038 と同じく範囲のない版と範囲付きの版の組とし、文字列で受け取っている 2 か所も移行の対象にしました。簡易 ADR に LADR-008 と LADR-009 を加え、版 8 で第 1 ゲートを再通過しました。最終仕様への追加を Fable に委譲しました |
| 2026-12-15 19:25 | 最終仕様の追加と版 9 の質問 | Fable が最終仕様に BL-001 と BL-002 を追加し、決定から一意に決まらない点を 9 件報告しました。文字列で受け取っている 2 か所 (porter-test の `service_id`、etw-viewer の `--pid`) を整数の登録へ移すと指定の有無を判定できない点を、[Q-055](261215-cplat-scan-fields-discussion.md#q-055-項目が指定されたかを知る手段) にしました。残り 8 件は既存の決定と方針から導けるため、まとめ役が決めました (`service_id` の誤りは起動時の解析の誤りにする、各コマンドの解析の失敗の終了コードを使う、条件付きの検査の誤りは `cplat_argparser_set_validation_error` で表示する、ほかは下書きのとおり) |
| 2026-12-15 19:28 | 第 1 ゲートの再通過 | ユーザーが [Q-055](261215-cplat-scan-fields-discussion.md#q-055-項目が指定されたかを知る手段) に A (名前で問い合わせる関数を追加) と回答しました (19:28 保存)。LADR-009 に反映し、版 10 で第 1 ゲートを再通過しました。最終仕様への反映を Fable に委譲しました |
| 2026-12-15 19:31 | 最終仕様の提示 (BL-001 と BL-002 を含む) | Fable が Q-055 と 8 件の決定を最終仕様に反映しました。報告された 5 件のうち、`--pid 0` は既存の別のフラグで指定の有無を持つため問題なく、hashtable-required-size の条件付きの検査の結果コード (省略は `CPLAT_ERR_MISSING_REQUIRED`、0 以下は `CPLAT_ERR_OUT_OF_RANGE`) をまとめ役が補記しました。残り 3 件 (空の名前は `CPLAT_ERR_NOT_FOUND`、変換に失敗した項目も指定ありとする、終了コードは実装時に全件確認) は下書きのとおりとし、第 2 ゲートの承認を依頼します |
| 2026-12-15 19:33 | 第 2 ゲートの通過 | ユーザーが「cplat scanf の最終仕様を承認します。」と回答しました。BL-001 と BL-002 を含む最終仕様 (cplat df0655d1) に従い、4.1 から段階ごとに着手します |
| 2026-12-15 21:02 | 4.1 の完了 | Fable が cplat の基盤を実装し、局所テストが成功しました。仕様にない細部の扱いを「反映と検証の記録」に記録しました。4.2 と 4.3 を同じ Fable に順に依頼しました |
| 2026-12-15 22:57 | 4.2 と 4.3 の完了 | Fable がコメントと空行の読み飛ばし (2 関数) と引数解析 (登録の 40 関数の追加、既存の 8 関数のラッパー化、指定の有無の 2 関数) を実装し、局所テストが成功しました。4.4 と 4.5 (各 app の移行) を同じ Fable に順に依頼しました |
| 2026-12-16 00:57 | 4.4 と 4.5 の完了と 4.6 の依頼 | Fable が各 app の移行を終え、Linux の局所テストが成功しました。cplat f8155cd7、porter 71e8aed、root a0c0c315 にコミットし、Windows 側のセッションに 4.6 の確認を依頼しました |
| 2026-12-16 01:52 | 4.6 の Windows の確認と修正 | Windows 側のセッションの確認で、crt/stringTest だけがリンクに失敗しました。使用例のテストの翻訳単位が mock_cplat.h をインクルードしておらず、Windows で実装オブジェクトが取り込まれなかったためです。インクルードを加え (cplat b84bd895)、stringTest だけの再確認を依頼しました |
| 2026-12-16 01:59 | 4.6 の完了と 4.7 の着手 | Windows 側のセッションの再確認で stringTest が 78 件成功し (末尾の `%` のテストも成功)、4.6 を完了にしました。4.7 で、注記のない `cplat_sscanf` の確認 (0 件)、ストリーム版の 4 関数の残存確認 (0 件)、機能仕様の検証 (要件 604 件) を行い、CI を起動しました |
| 2026-12-16 07:23 | 4.7 の完了と 4.8 の着手 | CI 49596443621 (root 633c3f11) の全ジョブが成功し、`*-warns` のアーティファクトはありませんでした。4.7 を完了にし、4.8 の受入条件とテストの照合表の作成を、実装の委譲先に依頼しました |
| 2026-12-16 07:40 | 4.8 の照合 | 受入条件 138 行のうち 133 行がテストで確認済み、5 行が一部確認でした。M-9、M-14、M-15、M-17 はテストを加え (porter fd4e4e9、process-orchestration-sample の orchestrationE2ETest)、Linux で成功しました。C-2 は、`cplat_error` が結果コードを持てず、結果コードから文言を得る関数が `cplat_result_to_string` だけのため、4.1 の記録のとおり `errorMessageTest` の `multiple_lines_has_specific_text` で充足としました。簡易 ADR は LADR-003 の文面の 2 か所を現在の決定に合わせました。M-15 の Windows での確認のため CI を起動しました |
| 2026-12-16 16:47 | 4.8 と 4.9 の完了 | CI 49710175544 の Windows で orchestrationE2ETest (M-15) の 7 件が成功し、4.8 を完了にしました。案件の残課題一覧の 2 件は 4.2 と 4.3 で対応済みのため、残課題一覧を削除しました。対策元の残課題一覧の BL-001 を対応済みにしました。第 3 ゲートは全案件の完了時にまとめて提示します |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

事前確認 (2026-12-15、Windows 側のセッション、MSVC 19.50.35724 x64、`/MD`、一時ディレクトリの小さなプログラム。リポジトリは変更なし):

- 桁あふれ: `%hu` に `70000` は 4464、`%d` に `99999999999` は 1215752191 で、どちらも戻り値 1、errno 0。`%2x%2x` に `-1ff` は 0xFFFFFFFF と 0xFF。Linux の glibc と同じく、桁あふれを検出できません。
- GUID の書式: 末尾の余分な文字、先頭の空白、符号、`0x`、区切りの後の空白のいずれも、戻り値 11 で受け付けました。戻り値と `%n` だけでは書式違反を検出できず、長さと文字の種類を先に検査する方針が両 OS で必要です。
- `strtoul`: `unsigned long` は 4 バイト。`-4294967295` は 1、`-1` は 0xFFFFFFFF で、どちらも errno 0。orchestrator-ctl の負の数が通る見込みを確認しました。
- `%ms`: 戻り値 0 で、格納先を書き換えず、不正パラメーター ハンドラーも呼ばれません (コンパイル時に C4476 と C4474)。glibc とは動作が異なるため、cplat で拒否して両 OS の結果をそろえる方針と一致します。
- `%S` と `%ls`: どちらもワイド文字の文字列として格納しました。
- `isspace`: 既定の C ロケールと、`setlocale(LC_ALL, "")` の後 (`Japanese_Japan.932`、マニフェスト付きで `Japanese_Japan.utf8`) のどれでも、真になるのは 0x09 から 0x0D と 0x20 だけでした。

作業後の対応箇所、検証結果、未完了項目は、実装の後に記録します。

### cplat の基盤の実装 (2026-12-15 21:02)

対応箇所: 結果コード `CPLAT_ERR_MULTIPLE_LINES` (-32) と文言、`cplat_line_split_fields`、`cplat_line_next_field`、範囲付きの整数変換の 17 関数、`cplat_sscanf` と `cplat_vsscanf` の書式の拒否、ストリーム版の scanf 系 4 関数の廃止、mock_cplat (追加 19、削除 4)、機能仕様の要件 CPLAT-CRT-FUNC-013 から 015、コーディング規範、公開 API の逆引き。

検証結果: `prod/libsrc/cplat` と `test/libsrc/mock_cplat` の `make` が成功しました。局所テストは stringTest 64 件、stdlibTest 176 件、stdioTest 60 件、exportTest 2 件、resultTest 4 件、errorMessageTest 16 件がすべて成功しました。`string.c` は行 100%、分岐 94%、`stdlib.c` は行と分岐が 100% です。内容のある `.warn` はありません。C の 3 検査、機能仕様の検証 (要件 599 件)、text_style_jp も指摘なしです。

最終仕様に書かれていない細部は、次のとおり扱いました。いずれも最終仕様の決定から一意に導けるため、新しい Q にしていません。

- 受入条件 C-2 の確認先: 最終仕様は `cplat_error_message` と書いていますが、結果コードから文言を得る関数は `cplat_result_to_string` です。こちらで確認しました。
- `%*ms` のように `*` と `m` を両方持つ変換指定も拒否します (`m` 修飾子を拒否するという決定どおり)。
- `format` が NULL の場合と、末尾に変換指定子のない `%` がある場合は、従来どおり標準関数に渡します (最終仕様は動作を変えていません)。末尾の `%` のテストの戻り値は glibc の動作に依存するため、4.6 で MSVC の結果を確かめます。
- コーディング規範の scanf 系の節にあった、Coverity と ASan で幅のない `%s` を検出する確認の NOTE を削除しました。改定後の規範は `%s` を幅の有無によらず使わないため、前提がなくなりました。
- 汎用規範 (app/general) は変更していません (最終仕様の反映先は cplat の規範)。

未完了: Windows/MSVC での確認 (4.6)。`trace_etw_session.c` の GUID の解析への注記 (受入条件 D-3) は 4.4 で移行します。

### コメントと空行、引数解析の実装 (2026-12-15 22:57)

対応箇所: `cplat_line_strip_comment`、`cplat_line_is_blank` (要件 CPLAT-CRT-FUNC-016、017)。引数解析の整数の登録 48 関数 (追加 40、既存 8 は範囲付き版のラッパー)、`cplat_argparser_is_specified` と `cplat_argparser_handle_is_specified` (要件 CPLAT-ARGPARSER-FUNC-012 から 014)。mock_cplat (追加 44)、exportTest、コーディング規範、公開 API の逆引き。

検証結果: `prod/libsrc/cplat` と `test/libsrc/mock_cplat` の `make` が成功しました (mock_cplat は 4.2 と 4.3 の追加をまとめて 1 回で検証)。stringTest 78 件、exportTest 2 件、argparserTest 126 件 (既存 101 件は変更なし) がすべて成功しました。`argparser.c` は行と分岐が 100%、`string.c` は行 100%、分岐 95% です。内容のある `.warn` はなく、C の 3 検査、機能仕様の検証 (要件 604 件)、text_style_jp も指摘なしです。

最終仕様から一意に導いた細部: 変換に失敗した項目も指定ありと報告するため、項目の出現の記録を値の変換の前に移しました。範囲入りの文言のため、直前の誤りの型と範囲をパーサーに固定長で持たせました (メモリの確保は増えない)。範囲超過の文言の説明を `cplat_argparser_handle_get_error_message` の Doxygen に書きました。

未完了: Windows/MSVC での確認 (4.6)。

### 各 app の移行 (2026-12-16 00:57)

対応箇所: 移行のア (GUID の解析の事前検査と注記)、イ (手書きの分割 5 か所を項目分割へ)、ウ (標準の変換関数の直接呼び出しを `cplat_parse_*` へ)、エ (変換の後の範囲の検査を範囲付きの変換へ)、オ (引数解析の後の範囲の検査を範囲付きの登録へ。etw-viewer の `--pid` と porter-test の `service_id` を 64 bit の登録と指定の有無の取得へ)。対象は cplat 23 ファイル、porter 8 ファイル、ルートの string-catalog-sample、struct-meta、process-orchestration-sample の 14 ファイルです。

検証結果: 変更を含む各ディレクトリで `make` と `make test` を直列に実行し、すべて成功しました (trace-cliTest 20 件、pinned-promptTest 10 件、bench-tracerTest 6 件、traceSyslogTest 35 件、configDecodeTest 8 件、porterTestOutputTest 25 件、porterTestOutputTracerTest 3 件、tcpServerTest 11 件、string-catalog-filter-sampleTest 6 件、patchTest 18 件、structMetaSampleTest 9 件、orchestrationE2ETest 6 件、bench-hashtableTest 10 件、hashtable-required-sizeTest 8 件、string-catalog-filter-required-sizeTest 4 件、bench-ioTest 10 件など)。内容のある `.warn` はなく、C の 3 検査は 0 件です。規範の残存確認の `grep` で、移行対象の残りはありません。

終了コードが変わるのは 2 つの動作です。porter-test は整数でない `service_id` で対話コンソールへ進まず 1 で終了し、tcpServer は `--workers` と `--conns-per-worker` の 0 以下の値を 1 で拒否します。ほかのコマンドの範囲の外の値の終了コードは変わりません。

最終仕様から一意に導いた細部: LF を含む行の通知文 (既存の文の言語に合わせた)、console.c の値の複製先の大きさ (32 byte)、hashtable-required-size の条件付きの検査は既定の文を使い使用方法を表示しないこと (従来どおり)、範囲の外の値を期待していた既存のテストの文言の見直し。

未完了: Windows 専用の変更 (GUID の解析、console.c、tcpServer_windows.c、etw-viewer.c、orchestrator-ctl の Windows での負の数) は Linux では未コンパイルで、4.6 で確かめます。

### Windows での確認 (2026-12-16 01:52、Windows 側のセッション、MSVC 19.50.35724 x64)

対象: root 210a1c29、cplat 95e9f049、porter 71e8aed。cplat の prod/libsrc、mock_cplat、porter の prod/libsrc と、テストの対象のコマンドのビルドが成功しました。

成功したテスト: stdlibTest 174 件、stdioTest 59 件、exportTest 2 件、resultTest 8 件、errorMessageTest 10 件、argparserTest 126 件、traceEtwSessionTest 16 件 (GUID の事前検査)、consoleTest 36 件 (`extract_handover_args`)、etw-viewerTest 19 件 (`--pid`)、trace-cliTest 20 件、pinned-promptTest 10 件、bench-hashtableTest 10 件、hashtable-required-sizeTest 8 件、string-catalog-filter-required-sizeTest 4 件、bench-ioTest 9 件、bench-tracerTest 6 件、tcpServerWindowsTest 17 件 (`--child`、`--conns-per-worker`)、tcpServerTest 11 件、porterTestOutputTest 25 件、porterTestOutputTracerTest 3 件、orchestrationE2ETest 6 件 (orchestrator-ctl の負の数の拒否)。内容のある `.warn` はありません。

失敗: crt/stringTest のリンク (LNK2019 が 6 件)。原因と修正は経緯のとおりです。末尾の `%` を標準関数に渡すテストの期待値 (戻り値 1、値 12) は、MSVC の CRT の `vsscanf` を直接呼んで一致を確かめました。stringTest の再確認を待っています。

stringTest の再確認 (Windows 側のセッション、cplat b84bd895): 78 件すべて成功し、`vsscanf_does_not_reject_incomplete_conversion_at_end` も成功しました。内容のある `.warn` はありません。

CI 49596443621 (2026-12-16 07:23、root 633c3f11): ol8、ol9、ol10、Windows、docs、verify-gen、警告のまとめ、deploy-pages がすべて成功しました。`*-warns` のアーティファクトはありません。注釈は、Pages の成果物が 1 GB を超えた (1093370297 バイト) という警告 1 件だけで、この案件の変更とは関係しません。

### 受入条件との照合 (2026-12-16 07:40)

| 系列 | 行数 | 確かめた手段 |
| --- | ---: | --- |
| S、N、V、K、B、L | 53 | cplat の stringTest (stringLineFieldsTest.cc ほか) |
| C | 4 | resultTest、errorMessageTest、規範の表。C-2 は `cplat_result_to_string` の専用の文言で確認 (`cplat_error` は結果コードを持たないため) |
| A、P | 29 | argparserTest |
| R | 9 | stdlibTest (stdlibRangeParseTest.cc) |
| F、G | 15 | stringTest、traceEtwSessionTest |
| D | 4 | grep (D-1、D-3 は 0 件)、exportTest、Doxygen の `@warning` |
| M | 20 | 各 app のテストと grep。M-9 は configDecodeTest、M-14 は tcpServerTest、M-15 は orchestrationE2ETest、M-17 は porterTestOutputTest にテストを加えた |
| 文書 (番号なし) | 4 | 規範、逆引き、機能仕様の検証 |

簡易 ADR: LADR-001 から LADR-009 の「決定」は、公開ヘッダー、実装、規範、機能仕様と一致しました。LADR-003 の「決定」の文面に残っていた、改名の前の関数名と、LADR-008 で覆ったコメントの扱いを直しました。
