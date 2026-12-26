<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53T1R1GDcwNHSVt5a4a
稼働 OS: Linux (WSL)
上流文書: `261214-cplat-line-buffer-backlog.md` (対策元の残課題一覧の BL-001)、`261214-cplat-line-buffer-advisory.md` (調査結果)
下流文書: `261215-cplat-line-buffer-discussion.md`、`261215-cplat-line-buffer-lightadr.md`、`261215-cplat-line-buffer-design.md`、`261215-cplat-line-buffer-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261215 cplat 行バッファー管理 全体管理

## 案件の識別

検討 ID: 261215-cplat-line-buffer

検討用 Markdown の版: 5

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (調査結果のアドバイザリと対策元の残課題一覧の確認、Fable による読み取りだけのレビュー、主な指摘 2 件のコードでの確認)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261215-cplat-line-buffer-discussion.md#q-001-方式の主軸) から [Q-021](261215-cplat-line-buffer-discussion.md#q-021-porter-test-の入力上限)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録
    - ✅ 1.4. 回答検証、簡易 ADR (`261215-cplat-line-buffer-lightadr.md`) 反映、WBS 見直し (Q-010 の選択肢と補足の食い違いを Q-022 で確認)
    - ✅ 1.5. 版 2 の質問 ([Q-022](261215-cplat-line-buffer-discussion.md#q-022-bom-を取り除く方式)) の回答の受付と記録
    - ✅ 1.6. 版 2 の回答検証、簡易 ADR 反映 (Q-010 と Q-022 を解決済みにし、LADR-003 を補足)
    - ✅ 1.7. 4.1 の実装で見つかった `cplat_fgets` の契約の、版 4 の質問 ([Q-023](261215-cplat-line-buffer-discussion.md#q-023-cplat_fgets-の収まらない行の残り)) の回答の受付と記録
    - ✅ 1.8. 4.4 の実装で見つかった porter-test の入力の上限の、版 5 の質問 ([Q-024](261215-cplat-line-buffer-discussion.md#q-024-porter-test-の入力の上限)) の回答の受付と記録
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 方針確定・簡易 ADR 一致確認・合意版記録
- ✅ 3. 最終仕様 (`261215-cplat-line-buffer-design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様の作成 (対策元の残課題一覧へ下流文書と確定方針を追記し、状態を「対応中」へ)
    - ✅ 3.2. 受入条件と整合性の確認
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
    - ✅ 3.4. [Q-023](261215-cplat-line-buffer-discussion.md#q-023-cplat_fgets-の収まらない行の残り) の回答による最終仕様の改訂 (「cplat_fgets の欠陥の修正」の節と受入条件の 2) と、改訂部分の承認の受付 (2026-12-15 07:54 に承認)
    - ✅ 3.5. [Q-024](261215-cplat-line-buffer-discussion.md#q-024-porter-test-の入力の上限) の回答による最終仕様の改訂 (「既存のコードの移行」の porter-test の行と受入条件の 4) と、改訂部分の承認の受付 (2026-12-15 12:33 に承認)
- ✅ 4. 承認された最終仕様に従った作業の実施 (実装の一部は codex の GPT-6.3-Astra (推論の強さ low) へ委譲し、まとめ役が確認して取り込む)
    - ✅ 4.1. cplat の行の領域 (`cplat_line_buffer` と 3 つの関数) の追加と `cplat_fgets` の欠陥の修正 (`stdio.h`、`stdio.c`、stdioTest、mock_cplat、exportTest) (codex が実装し、レビューの指摘を反映。Q-023 の改訂のとおり `cplat_fgets` を直した。Linux の stdioTest と exportTest が成功し、3 つの検査は 0 件。cplat 1a5a0734。Windows の確認は 4.6)
    - ✅ 4.2. 対話の入力の受け取り口の変更 (`prompt.h`、`pinned_prompt.h`、実装、`prompt_windows.c`、prompt のテスト、mock_cplat) (codex が実装。Linux の prompt 配下のテスト 269 件と exportTest が成功し、5 ファイルの 3 つの検査は 0 件。Windows の確認は 4.6。コミットは 4.3 と 4.4 の完了後にまとめて行う)
    - ✅ 4.3. cplat の利用箇所の移行 (trace-cli、pinned-prompt、bench-io) とテスト (codex が移行し、レビューの指摘で pinned-prompt の作業用の配列 2 つを行の複製に置き換えた。trace-cliTest、pinned-promptTest (8 件)、bench-ioTest が成功し、3 つの検査は 0 件。cplat 5a111ced)
    - ✅ 4.4. ほかの app の利用箇所の移行 (string-catalog-sample、struct-meta、porter) とテスト (codex が移行し、porter-bench.cc の読み込みはレビューで既定の上限と読み捨てに直した。string-catalog-filter-sampleTest、sampleFilterTest、patchTest、structMetaSampleTest (8 件)、porterTestOutputTest (24 件)、porterTestOutputTracerTest が成功し、変更した .c の 3 つの検査は 0 件。porter 77d2be4、ルート 943fa991)
    - ✅ 4.5. 正本ドキュメントへの反映 (コーディング規範、api-cheatsheet、機能仕様の crt.md と prompt.md) (codex がコーディング規範、api-cheatsheet、crt.md (CPLAT-CRT-FUNC-011 の具体化と 012 の追加)、prompt.md (CPLAT-PROMPT-FUNC-012、013 の追加) を更新し、prompt の TESTING.md の古い記載をまとめ役が直した。check_functional_spec が成功 (596 件))
    - ✅ 4.6. 局所テストと機械的検証 (Linux、Windows 側のセッション、CI) (Windows 側のセッションでの確認は成功。CI 49459199303 は Linux の 3 ジョブが失敗し、テストを直して再実行。CI 49497729181 は ol8 だけが ipcClientTest の異常終了で失敗し、失敗したジョブを再実行中。再実行 (attempt 2) で ol8 が成功し、build と test の全ジョブと警告のまとめが成功、`*-warns` なし)
    - ✅ 4.7. 受入条件への適合確認 (条件 1 から 6 を充足)
    - ✅ 4.8. 簡易 ADR の最終確認 (LADR-001 から 006 の決定が、公開ヘッダー、実装、規範、porter-test の上限 (メッセージの上限に 1024 バイトを加える) と一致。覆った決定が「決定」に残っていないことも確認)
    - ✅ 4.9. 残課題一覧 (`261215-cplat-line-buffer-backlog.md`) の再構築と整理、対策元の残課題一覧の最終状態の記録
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (全案件の完了時に一覧で提示する)
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物: cplat の行の読み込みの API (`prod/include/cplat/crt/stdio.h`、`prod/include/cplat/prompt/` と実装) と、範囲を回答で確定する既存の利用箇所

今回の対象範囲: 対策元の残課題一覧 (`261214-cplat-line-buffer-backlog.md`) の BL-001 と、調査結果のレビューで見つかった 2 つの欠陥 (対話の入力の無通知の切り詰め、`cplat_fgets` の容量ちょうどの最終行の誤判定)。範囲の確定は [Q-015](261215-cplat-line-buffer-discussion.md#q-015-既存コードの移行範囲)、[Q-018](261215-cplat-line-buffer-discussion.md#q-018-対象外の範囲)、[Q-019](261215-cplat-line-buffer-discussion.md#q-019-欠陥の扱いの単位) の回答による

書き込み可能な検討文書: この文書、検討用 Markdown (`261215-cplat-line-buffer-discussion.md`)、簡易 ADR (`261215-cplat-line-buffer-lightadr.md`)、残課題一覧 (`261215-cplat-line-buffer-backlog.md`、必要時)、対策元の残課題一覧 (`261214-cplat-line-buffer-backlog.md`)

参照資料と版:

- [調査結果のアドバイザリ](261214-cplat-line-buffer-advisory.md) (2026-12-14 19:30:28 JST 版、agy 作成)
- [対策元の残課題一覧](261214-cplat-line-buffer-backlog.md) (2026-12-14 19:30:28 JST 版)
- [空白区切りの行解析のアドバイザリ](261214-cplat-scan-fields-advisory.md) と [残課題一覧](261214-cplat-scan-fields-backlog.md) (関連案件)
- Fable による読み取りだけのレビュー (2026-12-15、このセッションの対話内。事実の誤り、調査の漏れ、論点の抜けの指摘。主な指摘のうち `prompt.c:926-936` と `stdio.c:683-690` はコードで確認済み)

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | [Q-001](261215-cplat-line-buffer-discussion.md#q-001-方式の主軸)、[Q-002](261215-cplat-line-buffer-discussion.md#q-002-対話プロンプトの受け渡し) |
| 範囲・境界 | 確認済み | [Q-015](261215-cplat-line-buffer-discussion.md#q-015-既存コードの移行範囲)、[Q-016](261215-cplat-line-buffer-discussion.md#q-016-テスト-コードの生の-fgets)、[Q-018](261215-cplat-line-buffer-discussion.md#q-018-対象外の範囲)、[Q-019](261215-cplat-line-buffer-discussion.md#q-019-欠陥の扱いの単位)、[Q-020](261215-cplat-line-buffer-discussion.md#q-020-空白区切りの行解析の案件との順序) |
| 入力・根拠 | 確認済み | 参照資料と版のとおり |
| 整合性・依存関係 | 確認済み | [Q-003](261215-cplat-line-buffer-discussion.md#q-003-既存の-cplat_fgets-の扱い)、[Q-017](261215-cplat-line-buffer-discussion.md#q-017-規範の改定と再発防止)、[Q-020](261215-cplat-line-buffer-discussion.md#q-020-空白区切りの行解析の案件との順序) |
| 実現性・例外 | 確認済み | [Q-004](261215-cplat-line-buffer-discussion.md#q-004-動的に読む-api-の形) から [Q-014](261215-cplat-line-buffer-discussion.md#q-014-失敗時の出力の扱い)、[Q-022](261215-cplat-line-buffer-discussion.md#q-022-bom-を取り除く方式) |
| 受入条件・検証 | 確認済み | 決定した契約 (LADR-002、LADR-003) を単体テストで確かめ、Linux、Windows 側のセッション、CI で検証する。受入条件は「対象成果物と合意版」に記録 |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261215-cplat-line-buffer-discussion.md#q-001-方式の主軸) | 方式の主軸 | 解決済み | Q-002、Q-003、Q-004、Q-015 | [LADR-001](261215-cplat-line-buffer-lightadr.md#ladr-001-動的に読む方式を主軸にする) |
| [Q-002](261215-cplat-line-buffer-discussion.md#q-002-対話プロンプトの受け渡し) | 対話プロンプトの受け渡し | 解決済み | Q-001、Q-004、Q-021 | [LADR-001](261215-cplat-line-buffer-lightadr.md#ladr-001-動的に読む方式を主軸にする) |
| [Q-003](261215-cplat-line-buffer-discussion.md#q-003-既存の-cplat_fgets-の扱い) | 既存の cplat_fgets の扱い | 解決済み | Q-001、Q-008、Q-017 | [LADR-002](261215-cplat-line-buffer-lightadr.md#ladr-002-固定長の-cplat_fgets-を残して直す) |
| [Q-004](261215-cplat-line-buffer-discussion.md#q-004-動的に読む-api-の形) | 動的に読む API の形 | 解決済み | Q-001、Q-002、Q-005、Q-014 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-005](261215-cplat-line-buffer-discussion.md#q-005-安全上限の指定方法) | 安全上限の指定方法 | 解決済み | Q-004、Q-006 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-006](261215-cplat-line-buffer-discussion.md#q-006-安全上限の既定値) | 安全上限の既定値 | 解決済み | Q-005 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-007](261215-cplat-line-buffer-discussion.md#q-007-上限を超えた行のストリームの位置) | 上限を超えた行のストリームの位置 | 解決済み | Q-003、Q-005 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-008](261215-cplat-line-buffer-discussion.md#q-008-行の途中の-nul) | 行の途中の NUL | 解決済み | Q-003、Q-011、Q-020 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-009](261215-cplat-line-buffer-discussion.md#q-009-改行の扱い) | 改行の扱い | 解決済み | Q-003、Q-013 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-010](261215-cplat-line-buffer-discussion.md#q-010-先頭の-bom) | 先頭の BOM | 解決済み | Q-011、Q-012、Q-022 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-011](261215-cplat-line-buffer-discussion.md#q-011-文字コードの検証) | 文字コードの検証 | 解決済み | Q-008、Q-010 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-012](261215-cplat-line-buffer-discussion.md#q-012-対象とするストリームの種類) | 対象とするストリームの種類 | 解決済み | Q-004、Q-018 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-013](261215-cplat-line-buffer-discussion.md#q-013-windows-のテキスト-モード) | Windows のテキスト モード | 解決済み | Q-009 | [LADR-004](261215-cplat-line-buffer-lightadr.md#ladr-004-行を読むファイルはバイナリ-モードで開く) |
| [Q-014](261215-cplat-line-buffer-discussion.md#q-014-失敗時の出力の扱い) | 失敗時の出力の扱い | 解決済み | Q-004 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-015](261215-cplat-line-buffer-discussion.md#q-015-既存コードの移行範囲) | 既存コードの移行範囲 | 解決済み | Q-001、Q-002、Q-016、Q-017 | [LADR-005](261215-cplat-line-buffer-lightadr.md#ladr-005-移行の範囲と規範の改定) |
| [Q-016](261215-cplat-line-buffer-discussion.md#q-016-テスト-コードの生の-fgets) | テスト コードの生の fgets | 解決済み | Q-015 | [LADR-005](261215-cplat-line-buffer-lightadr.md#ladr-005-移行の範囲と規範の改定) |
| [Q-017](261215-cplat-line-buffer-discussion.md#q-017-規範の改定と再発防止) | 規範の改定と再発防止 | 解決済み | Q-003、Q-015 | [LADR-005](261215-cplat-line-buffer-lightadr.md#ladr-005-移行の範囲と規範の改定) |
| [Q-018](261215-cplat-line-buffer-discussion.md#q-018-対象外の範囲) | 対象外の範囲 | 解決済み | Q-012、Q-015 | [LADR-005](261215-cplat-line-buffer-lightadr.md#ladr-005-移行の範囲と規範の改定) |
| [Q-019](261215-cplat-line-buffer-discussion.md#q-019-欠陥の扱いの単位) | 欠陥の扱いの単位 | 解決済み | Q-002、Q-003 | [LADR-001](261215-cplat-line-buffer-lightadr.md#ladr-001-動的に読む方式を主軸にする)、[LADR-002](261215-cplat-line-buffer-lightadr.md#ladr-002-固定長の-cplat_fgets-を残して直す) |
| [Q-020](261215-cplat-line-buffer-discussion.md#q-020-空白区切りの行解析の案件との順序) | 空白区切りの行解析の案件との順序 | 解決済み | Q-008 | [LADR-006](261215-cplat-line-buffer-lightadr.md#ladr-006-空白区切りの行解析の案件より先に進める) |
| [Q-021](261215-cplat-line-buffer-discussion.md#q-021-porter-test-の入力上限) | porter-test の入力上限 | 解決済み | Q-002、Q-005 | [LADR-001](261215-cplat-line-buffer-lightadr.md#ladr-001-動的に読む方式を主軸にする) |
| [Q-022](261215-cplat-line-buffer-discussion.md#q-022-bom-を取り除く方式) | BOM を取り除く方式 | 解決済み | Q-010、Q-004、Q-012 | [LADR-003](261215-cplat-line-buffer-lightadr.md#ladr-003-動的に行を読む-api-の契約) |
| [Q-023](261215-cplat-line-buffer-discussion.md#q-023-cplat_fgets-の収まらない行の残り) | cplat_fgets の収まらない行の残り | 解決済み | Q-003、Q-007、Q-019 | [LADR-002](261215-cplat-line-buffer-lightadr.md#ladr-002-固定長の-cplat_fgets-を残して直す) |
| [Q-024](261215-cplat-line-buffer-discussion.md#q-024-porter-test-の入力の上限) | porter-test の入力の上限 | 解決済み | Q-021 | [LADR-001](261215-cplat-line-buffer-lightadr.md#ladr-001-動的に読む方式を主軸にする) |

## 対象成果物と合意版

最終仕様の設計書: `261215-cplat-line-buffer-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 3

最終仕様の合意版 (第 2 ゲート): 2026-12-15 06:34 版 (検討用 Markdown 版 3 に基づく)

更新予定の成果物: 最終仕様の「対象と変更点」の節のとおり (cplat の行の読み込みの API、対話の入力の API、mock_cplat、exportTest、機能仕様、コーディング規範、api-cheatsheet、移行する各 app のコード)

受入条件:

- 最終仕様の「受入条件」の節の各項目を満たすこと
- Linux の局所テスト、Windows 側のセッションでの局所テスト、CI が成功し、内容のある `.warn` と CI の警告のまとめがないこと

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-15 05:59 | 案件の開始 | ユーザーの指示 (対策元の残課題一覧を空いた時間に推進し、Fable に確認させ、決める事項を検討用 Markdown に起こす) を受けました。Fable の読み取りだけのレビューで、対話の入力の無通知の切り詰めと `cplat_fgets` の容量ちょうどの最終行の誤判定 (コードで確認済み)、調査の漏れ、論点の抜けが分かりました。全体管理文書と、版 1 の質問 (Q-001 から Q-021) の検討用 Markdown を作成し、対策元の残課題一覧の BL-001 を「検討中」にしました |
| 2026-12-15 06:20 | 版 1 の回答の受領と版 2 の質問 | ユーザーが Q-001 から Q-021 に回答しました。Q-010 以外の 20 件を解決済みにし、簡易 ADR (LADR-001 から LADR-006) を作成しました。Q-010 は選択肢 (オプションで選べる) と補足 (常に取り除いてよい) が食い違うため未解決とし、補足で求められた懸念の説明を添えて Q-022 を追加しました |
| 2026-12-15 06:28 | 版 2 の回答の受領と第 1 ゲートの通過 | ユーザーが Q-022 に回答しました (A: 常に取り除く)。Q-010 と Q-022 を解決済みにし、LADR-003 を補足しました。未解決の質問と観点がなく、簡易 ADR が回答と一致することを確かめ、第 1 ゲートを通過しました (合意版: 版 3) |
| 2026-12-15 06:29 | 最終仕様の作成と承認の依頼 | 最終仕様 (`261215-cplat-line-buffer-design.md`) を作成し、受入条件と簡易 ADR との整合を確かめて、第 2 ゲートの承認を依頼しました。cplat の作業で codex の GPT-6.3-Astra (推論の強さ low) を使うユーザーの指示を受け、実装の一部を委譲する予定です |
| 2026-12-15 06:34 | 第 2 ゲートの通過 | ユーザーが最終仕様を承認しました。作業 WBS のフェーズ 4 を具体化し、4.1 に着手しました。4.1 は codex の GPT-6.3-Astra (推論の強さ low) へ委譲します |
| 2026-12-15 07:16 | 4.1 のレビューと版 4 の質問 | codex の 4.1 の実装をレビューし、規範の違反と 2 つの不備を見つけました。`cplat_fgets` は境界の CR で 2 バイトの押し戻しが要り、最終仕様の「収まらない行の残りは次の呼び出しで読む」を移植性のある形で実現できないため、4.1 を 🚫 にし、Q-023 で確認します。`cplat_fgets` 以外の修正は先に進めます |
| 2026-12-15 07:41 | 版 4 の回答の受領 | ユーザーが対話セッションで Q-023 に回答しました (A: 収まらない行は行末まで読み捨てる。補足: CR のときは次が LF かどうかを確かめる)。解決済みにし、LADR-002 を変更しました。最終仕様の「cplat_fgets の欠陥の修正」の節を改訂し、改訂部分の承認を依頼します |
| 2026-12-15 07:54 | 改訂部分の承認と 4.1 の再開 | ユーザーが、Q-023 による最終仕様の改訂部分を承認しました。4.1 を再開し、`cplat_fgets` の修正とテストを codex の GPT-6.3-Astra (推論の強さ low) に依頼します |
| 2026-12-15 08:03 | 4.1 の完了と 4.2 の着手 | codex の `cplat_fgets` の修正を検査とレビューで確かめ、4.1 を cplat 1a5a0734 でコミットしました。4.2 (対話の入力の受け取り口の変更) を codex の GPT-6.3-Astra (推論の強さ low) に依頼しました。mock_cplat のヘッダーを変えるため、完了まで cplat に依存するほかの app の局所のビルドを行いません |
| 2026-12-15 10:15 | 4.2 の完了と 4.3、4.4 の着手 | codex の 4.2 を検査とレビューで確かめました (コメントの余分な空白 1 か所を修正)。4.2 の後は cplat のコマンドとほかの app のビルドが通らないため、コミットは 4.3 と 4.4 の完了後にまとめて行います。4.3 と 4.4 は変更するファイルが重ならないため、codex に並行して依頼しました |
| 2026-12-15 10:28 | 4.4 の停止と版 5 の質問 | codex が、porter-test の入力行が `send [-c\|--compress] <message>` の形のため、最終仕様の上限 65536 では 65535 バイトの本文を受け取れず、受入条件の 4 と両立しないことを見つけて停止しました。4.4 を 🚫 にし、Q-024 で確認します。4.3 は codex が完了しました |
| 2026-12-15 12:27 | 版 5 の回答の受領 | ユーザーが対話セッションで Q-024 に回答しました (B: 1024 バイトの余裕を加え、本文の長さは解析の後に確かめる)。解決済みにし、LADR-001 を補足しました。最終仕様の porter-test の行と受入条件の 4 を改訂し、改訂部分の承認を依頼します |
| 2026-12-15 12:33 | 改訂部分の承認と 4.4 の再開 | ユーザーが、Q-024 による最終仕様の改訂部分を承認しました。4.4 の再開と、4.3 のレビューで見つけた pinned-prompt の固定長の作業配列 (`arg_copy`、`original_line`) の行の複製への置き換えを、codex に並行して依頼します |
| 2026-12-15 12:53 | 4.3、4.4 の完了と 4.5、4.6 の着手 | codex の 4.3 の追加と 4.4 を検査とレビューで確かめ、porter-bench.cc の読み込み (上限 `SIZE_MAX` と 511 バイトずつの解析) を、既定の上限と上限超過の行の読み捨てに直しました。codex の環境でソケットを作れずに失敗した porterTestOutputTest は、手元で 24 件が成功しました。4.2 から 4.4 をコミットしました (cplat 5a111ced、porter 77d2be4、ルート 943fa991)。4.5 を codex に、コードの Windows での確認を Windows 側のセッションに、並行して依頼します |
| 2026-12-15 12:57 | 4.5 の完了と CI の起動 | codex の 4.5 をレビューし、prompt の TESTING.md に残っていた古い記載 (非 TTY の `cplat_fgets`) を直しました。4.5 をコミットし、CI を起動します |
| 2026-12-15 13:35 | Windows での確認の完了 | Windows 側のセッションで、ルート 51a28f0c (cplat 150aa88d、porter 77d2be49) の局所確認がすべて成功しました。stdio.h の Doxygen の `fgets` の推奨を直しました (cplat 44219c54。空白区切り行解析の案件の調査で判明) |
| 2026-12-15 17:28 | CI の失敗と修正 | CI 49459199303 は Linux の 3 ジョブ (ol8、ol9、ol10) で benchReportTest の 3 件が失敗しました。bench_report.c の `cplat_fopen` を `"rb"` にした変更にテストの期待値 (`"r"`) が追随していませんでした。ol10 では stdioFailureInjectionTest の `decltype(&fclose)` が `-Wignored-attributes` の警告になりました。テストを直し、CI を再実行します |
| 2026-12-15 21:46 | CI の再実行 | CI 49497729181 (root 4e315e39) は、ol9、ol10、Windows、docs、警告のまとめが成功し、`*-warns` はありませんでした。ol8 だけが、この案件と関係のない ipcClientTest の異常終了で失敗しました。過去の実行では同じテストが ol8 で成功しているため一過性と判断し、失敗したジョブを再実行しました。事象は残課題一覧の BL-001 に記録しました |
| 2026-12-15 22:41 | 受入条件の照合 | 受入条件 1 から 5 を、テストとの対応づけで確かめました。結果は「反映と検証の記録」に記録しました。条件 6 は CI 49497729181 の再実行の結果で確かめます |
| 2026-12-15 22:41 | 簡易 ADR の最終確認 | LADR-001 から LADR-006 の決定と、成果物 (公開ヘッダーの 3 関数、`cplat_fgets` の修正、`"rb"` の規範、移行の範囲、porter-test の上限) が一致することを確かめました |
| 2026-12-16 02:19 | 4.6 から 4.9 の完了 | CI 49497729181 の再実行で ol8 が成功し、build と test の全ジョブ、警告のまとめが成功しました (`*-warns` なし)。deploy-pages だけが GitHub Pages のデプロイの待ち時間切れで失敗しましたが、成果物の検証には関係しません。受入条件 6 を充足とし、残課題一覧を整理しました。第 3 ゲートは全案件の完了時に一覧で提示します |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。

4.6 の Windows の局所確認 (2026-12-15 13:35、Windows 側のセッション): cplat の prod/libsrc と mock_cplat を作り直し、stdioTest (63 件)、promptWindowsTest (24 件)、promptTest (80 件)、promptEditTest (63 件)、pinnedPromptTest (63 件)、promptPlatformTest (4 件)、exportTest (2 件)、trace-cliTest (18 件)、pinned-promptTest (8 件)、bench-ioTest (8 件)、porterTestOutputTest (24 件)、porterTestOutputTracerTest (2 件)、string-catalog-filter-sampleTest (3 件)、sampleFilterTest (29 件)、patchTest (18 件)、structMetaSampleTest (7 件) が成功しました。コマンドのビルド (trace-cli、pinned-prompt、bench-io、porter-test、porter-bench、string-catalog-filter-sample、struct-meta) も成功し、4 つの app に内容のある `.warn` はありません。

4.6 の CI 49459199303 (ルート 20a99b68): Windows、docs は成功しました。Linux の 3 ジョブは benchReportTest の 3 件 (`cplat_fopen` のモードの期待値が `"r"` のまま) で失敗しました。警告のアーティファクトは linux-ol10-warns の 1 件で、stdioFailureInjectionTest.cc の `decltype(&fclose)` に対する `-Wignored-attributes` (3 か所) です。porter の Doxygen の警告は出ていません。期待値を `"rb"` に直し、削除子を関数オブジェクト `FileCloser` に替えました。Linux の局所テスト (benchReportTest 3 件、stdioTest) は成功し、`.warn` はありません。

CI 49497729181 の結果 (2026-12-15 21:46): ol9、ol10、Windows、docs、警告のまとめは成功し、`*-warns` のアーティファクトはありませんでした。ol8 は Run tests で失敗しました。原因は `ipcClientTest.ClientOpenLockCreateFailure` の異常終了 (`CPLAT_ABORT: local lock を破棄できません`、`sync_linux.c` 255 行、終了コード 134) で、同じバッチの残り 24 件が未実行になりました。この案件の変更 (行の領域、対話の入力、benchReport、stdioTest) とは関係がありません。CI 49459199303 では同じテストが ol8 で成功しているため一過性と判断し、失敗したジョブを再実行しています (attempt 2)。

受入条件の照合 (2026-12-15 22:41、テストの読み取りによる対応づけ。テストの実行結果は 4.6 の記録のとおり):

Table: 受入条件と確かめたテスト

| 条件 | 判定 | 確かめたテスト |
| --- | --- | --- |
| 1 `cplat_line_buffer_read` | 充足 | stdioFgetsTest.cc の stdioLineBufferTest (LF、CRLF、単独の CR、改行のない最後の行、空の行、上限ちょうどと 1 バイト超過、超過の後の次の行、上限 0 で 4096、BOM、行の途中の NUL、EOF、ストリームの失敗、領域を広げられない場合、引数の誤り) |
| 2 `cplat_fgets` | 充足 | stdioFgetsTest (容量ちょうどの最後の行、NUL を含む収まらない行、判定の表の各行、読み捨ての後の次の行、BOM と単独の CR と NUL を変えない契約) |
| 3 対話の入力 | 充足 | promptTest、pinnedPromptCoverageTest (切り詰めない)、promptLinuxTest と pinnedPromptTest (上限超過と読み捨て)、promptTest (BOM)、promptAllocFailureTest と pinnedPromptFailureTest (領域を広げられない場合) |
| 4 移行した app と porter-test | 充足 | 4.3、4.4 の局所テストの成功。porterTestOutputTracerTest.send_checks_payload_size_after_parsing (65535 バイトを受け付け、65536 バイトをエラーにする) |
| 5 公開と機能仕様 | 充足 | exportTest.symbol_names_match (3 関数)。`check_functional_spec` は 4.5 で成功 |
| 6 局所テストと CI | 充足 | Linux と Windows 側のセッションの局所テスト (4.6)。CI 49497729181 の再実行で build と test の全ジョブと警告のまとめが成功し、`*-warns` なし |

条件 3 の補足: Windows の端末でない入力の経路 (`prompt_windows.c` の同期の読み込み) は、`cplat_internal_line_buffer_read` の戻り値をそのまま返します。上限超過と読み捨ての動作は、Windows でも実行した stdioTest の stdioLineBufferTest で確かめています。promptWindowsTest は、この経路が行の読み込みへ委ねることを確かめています。Windows の経路で `CPLAT_ERR_LIMIT_EXCEEDED` が返ることを直接確かめるテストはありませんが、戻り値を変えない 1 行の受け渡しのため、充足と判断しました。

CI 49497729181 の再実行 (2026-12-16 02:19): ol8 の再実行が成功し、ol8、ol9、ol10、Windows、docs、verify-gen、警告のまとめがすべて成功しました。`*-warns` のアーティファクトと注釈の警告はありません。deploy-pages は、GitHub Pages へのデプロイが 2 回とも待ち時間切れ (`Timeout reached, aborting!`) で失敗しました。ビルドとテストの結果には関係しないため、次の CI のデプロイで確かめます。ipcClientTest の異常終了は再発しませんでした。
