<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-13 08:25:49 JST
最終更新エージェント: claude code (session_01KJc53T1R1GDcwNHSVt5a4a)
稼働 OS: Linux (WSL)
上流文書: 推進計画 `../../../../general/docs/prompts/current/261211-remaining-backlog-plan-overview.md` (全体管理文書、案件 P04)、`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md` (最終仕様)。対策元の残課題一覧 `../../../../general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` の BL-018、BL-019、BL-020、BL-021、BL-022、BL-024、BL-025、`../../../../../framework/makefw/docs/prompts/current/261205-makefw-windows-long-path-remaining-backlog.md` の BL-001。削除されている場合があります。
下流文書: `261213-windows-long-path-cplat-discussion.md` (検討用 Markdown)、`261213-windows-long-path-cplat-lightadr.md` (簡易 ADR)、`261213-windows-long-path-cplat-design.md` (最終仕様、未作成)、`261213-windows-long-path-cplat-backlog.md` (残課題一覧、未作成)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。同一セッション内で会話の文脈が要約 (コンパクション) された後や、長い中断の後に作業を続ける場合も再開として扱います。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS と実態 (対象成果物の内容や差分、生成物、検証結果など) を照合したうえで、`← **CURRENT**` の項目 (並行作業中の待ち状態で `← **CURRENT**` がない場合は実施中 (🔁) の項目) から再開します。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。`← **CURRENT**` の項目は処理が中止された項目である場合があり、どこまで進んでいたかは文書だけでは分かりません。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。`← **CURRENT**` がなく、作業 WBS がすべて完了 (✅) であれば、この案件の合意フローは完了しています。
-->

# 261213 Windows の長いパス 全体管理

ファイル名: `261213-windows-long-path-cplat-overview.md`

推進計画 (261211-remaining-backlog-plan) の案件 P04 です。  
調査と実装は委譲先 (kiro-cli) が行い、この文書、検討用 Markdown、簡易 ADR、最終仕様、残課題一覧などの記録の文書と、対策元の残課題一覧は、まとめ役 (WSL の Claude Code) だけが更新します。Windows での確認は c-mod-sub-win に依頼します。

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261213-windows-long-path-cplat-discussion.md`) に、決定事項は簡易 ADR (`261213-windows-long-path-cplat-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: 261213-windows-long-path-cplat

検討用 Markdown の版: 2

状態: 検討中

## 作業 WBS と進捗管理

この案件の作業 WBS です。小項目 (末端項目) 1 件ごとに、着手直前 (🔁 への更新と `← **CURRENT**` の付け替え) と完了直後 (✅ への更新と親項目の状態の再判定) に、この文書を更新します。決定事項は、Q を解決済みにした時点、またはユーザーが決定を明示した時点で `261213-windows-long-path-cplat-lightadr.md` へ反映します。見送りの決定や範囲外の気付きは、どの段階でも生じた時点で `261213-windows-long-path-cplat-backlog.md` に追記します。対策元の残課題一覧の状態と経緯は、案件の開始時から進行の各段階で、まとめ役が随時更新します。

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

- 🚫 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (kiro-cli、`claude-opus-5.5`、読み取りだけ。対策元 8 件の前提、依存、利用箇所、検証の方法、段階の案を報告)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261213-windows-long-path-cplat-discussion.md#q-001-ファイル識別子の構造体の大きさの変更) から [Q-019](261213-windows-long-path-cplat-discussion.md#q-019-unc-のパスの確認)) の作成
    - ✅ 1.3. Q&A ターンごとのユーザー回答の受付と記録 (JST 日時、Git ユーザー名または発言者)。版 1 の回答 (2026-12-13 07:57:37 JST 保存) を受け付けました
    - ✅ 1.4. 回答に基づく前提・制約の検証、簡易 ADR (`261213-windows-long-path-cplat-lightadr.md`) への決定事項の反映、作業 WBS の見直し (対策元の残課題一覧へ合意方針と見送りの決定を随時反映)。Fable の検証で、18 件を解決済み、Q-007 を未解決とし、簡易 ADR に LADR-001 から LADR-010 を記録
    - ✅ 1.5. 回答から派生した追加の質問 ([Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) から [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い)) の作成
    - 🚫 1.6. 版 2 の回答の受付と検証 (ユーザーの回答待ち: [Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) から [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い)) ← **CURRENT**
- ⏸️ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ⏸️ 2.1. 全論点に対する未解決事項および質問の解消確認
    - ⏸️ 2.2. 方針・前提条件の合意確定 (簡易 ADR の決定事項と、根拠となった解決済み Q の回答またはユーザーの明示的な指示との一致を確認し、懸念がないことをもってフェーズ 2 へ着手)
- ⏸️ 3. 最終決定事項 (最終仕様) の作成と承認の受付
    - ⏸️ 3.1. `261213-windows-long-path-cplat-design.md` の作成 (対策元の残課題一覧へ確定方針と状態を反映。対策元の記録の訂正もここで扱う)
    - ⏸️ 3.2. 最終仕様における受入条件と整合性の確認
    - ⏸️ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート: 作業着手の合意)
- ⏸️ 4. 承認された最終仕様に従った作業の実施 (段階の順は最終仕様で確定する。各段階の完了時に対策元の残課題一覧の該当課題を更新)
    - ⏸️ 4.1. 段階 1: F16 BL-001 (`framework/makefw/bin/check_windows_path_budget.py`、`bin_test/test_windows_long_path.py`、`docs/path-restrictions.md`) と BL-025 (`framework/makefw/docs/windows-utf8-console.md`)。cplat の段階と並行できる
    - ⏸️ 4.2. 段階 2: 長いパスの共通関数 (`app/cplat/prod/include_internal/cplat/crt/` の新しい内部ヘッダーとソース) と、BL-018 (`crt/stdio.c`、`stdio.h`、`docs/api-cheatsheet.md`、`docs/functional-spec/crt.md`)、BL-022 (`crt/path_identity.c`)
    - ⏸️ 4.3. 段階 3: BL-021 (`prod/include/cplat/crt/file.h`、`crt/file.c`、`trace/backends/file/trace_file.c`、関係するテスト。`FileIdInfo` の照会の共通化を含む)
    - ⏸️ 4.4. 段階 4: BL-019 (`runtime/elevated_process.c`、`elevated_process.h`、`elevatedProcessTest`)
    - ⏸️ 4.5. 段階 5: BL-020 (`app/porter/prod/src/cmd/porter-test/porter-test.c`、回答によっては `app/porter/test/include/porter_test_helper.h` と `porterSendRecvTest`)。porter の送受信トレースの案件 (app/porter/docs/prompts/current/261212-porter-packet-trace-*) の後に行う
    - ⏸️ 4.6. 段階 6: BL-024 の Windows の実機の観測と文書化 (`app/cplat/docs/prerequisites.md`。c-mod-sub-win)
    - ⏸️ 4.7. 段階 7: Windows/MSVC での make と make test、実機の確認の一括 (c-mod-sub-win) と CI
    - ⏸️ 4.8. 簡易 ADR の最終確認と、残課題一覧 (`261213-windows-long-path-cplat-backlog.md`) の再構築と整理 (ReFS の実ボリュームでの確認など機材待ちの項目、範囲外とした API の記録、対策元の残課題一覧の最終状態の確定)
- ⏸️ 5. 成果物の承認の受付 (第 3 ゲート。推進計画の方針で、全案件の完了時にまとめて提示)
    - ⏸️ 5.1. 成果物・検証結果・残課題の提示
    - ⏸️ 5.2. 対話セッションにおける成果物の承認の受付 (「承認」または「完了」の受領によるスキル完了)

## 対象と参照資料

対象成果物: 対策元の 8 件の残課題 (下表) の対策。変更するリポジトリは、推進計画のとおり `app/cplat`、`app/porter`、`framework/makefw` です。

Table: 対象の残課題

| 対策元 | 課題 | 題名 |
| --- | --- | --- |
| F07 (`app/general/docs/prompts/current/261203-past-backlog-inventory-backlog.md`) | BL-018 | `cplat_remove()` が Windows で `MAX_PATH` 以上の長いパスを削除できない |
| F07 | BL-019 | 昇格プロセス側の結果のファイルのパスが 780 バイト以上だと受け取れない |
| F07 | BL-020 | porter-test の一時ファイルのパスの配列が固定長で、一時ディレクトリが長いと保存に失敗する |
| F07 | BL-021 | `cplat_file_get_path_id()` と `cplat_file_get_id()` が、Windows で 64 ビットのファイル識別子を使い、ReFS で一意とは限らない |
| F07 | BL-022 | `cplat_path_is_same_file()` が、絶対化すると `MAX_PATH` を超える相対パスを「存在しない」と判定する |
| F07 | BL-024 | cplat の DLL に依存する実行ファイルを、`MAX_PATH` を超えるディレクトリから `\\?\` なしで起動できない |
| F07 | BL-025 | `mt -outputresource` の単独指定が、既存のマニフェストの `activeCodePage` を消す |
| F16 (`framework/makefw/docs/prompts/current/261205-makefw-windows-long-path-remaining-backlog.md`) | BL-001 | 上限の検査が、Windows だけにある obj の成果物を短く数える |

今回の対象範囲: 上表の 8 件。依存は P03 (完了済み) で、P06 と P16 がこの案件に依存します。並行してよい相手は P05 です。ReFS の実ボリュームでの確認は、推進計画のとおり受入条件に含めず、この案件の残課題として機材待ちで記録します。長いパスに対応させる API の範囲、受入条件に含める実機の確認は、確認項目で確かめます。

書き込み可能な検討文書: この文書、`261213-windows-long-path-cplat-discussion.md`、`261213-windows-long-path-cplat-lightadr.md`、`261213-windows-long-path-cplat-backlog.md`

参照資料と版:

- 推進計画の最終仕様 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md`) の P04 の行、「委譲の指示に必ず入れる制約」
- 着手前の調査の報告 (kiro-cli、`claude-opus-5.5`、2026-12-12。セッションの一時ファイル `/tmp/claude-1000/s/658234947632/scratchpad/kiro/p04-survey.report.md` で、削除されている場合があります)。調査の時点の HEAD は、`app/cplat` が `a48dd98a`、`app/porter` が `42480d5` (その後 `768dcfd`。差分は porter-packet-trace の記録だけ)、`framework/makefw` が `f3fe9a3` です。
- 共通のコーディング規範 (`app/general/docs/coding-guideline.md`)、cplat のコーディング規範 (`app/cplat/docs/coding-guideline.md`)、cplat の機能仕様 (`app/cplat/docs/functional-spec/crt.md`)

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 外部の利用者は想定しない ([Q-005](261213-windows-long-path-cplat-discussion.md#q-005-再コンパイルせずに使う利用者の想定)、LADR-001) |
| 範囲・境界 | 未解決 | 版 1 の回答で crt 全体を対象にしました (LADR-003)。crt の外の固定長の領域 ([Q-023](261213-windows-long-path-cplat-discussion.md#q-023-crt-以外にある固定長のパスの扱い))、testfw の mock の範囲 ([Q-031](261213-windows-long-path-cplat-discussion.md#q-031-testfw-に-mock-を加える-api-の範囲))、検証機を待つ間の後続の案件 ([Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い)) が未解決です。版 1 の記録: API の範囲 ([Q-006](261213-windows-long-path-cplat-discussion.md#q-006-長いパスに対応させる-api-の範囲))、ディレクトリの識別子 ([Q-003](261213-windows-long-path-cplat-discussion.md#q-003-ディレクトリの識別子の取得))、BL-024 の扱い ([Q-013](261213-windows-long-path-cplat-discussion.md#q-013-dll-に依存する実行ファイルの配置の制約の扱い))、BL-025 の範囲 ([Q-015](261213-windows-long-path-cplat-discussion.md#q-015-マニフェストの手順の範囲))、testfw の変更 ([Q-017](261213-windows-long-path-cplat-discussion.md#q-017-testfw-の-windows-api-の-mock-の追加)) |
| 入力・根拠 | 確認済み | 着手前の調査の報告で、8 件の前提がいずれも現在のコードで成り立つことを、ファイルと行で確かめた。Windows の実際の動作は未確認 (段階 7 で確認) |
| 整合性・依存関係 | 未解決 | 版 1 の回答どうしに矛盾はありません。短いパスの扱い ([Q-007](261213-windows-long-path-cplat-discussion.md#q-007-短いパスの扱い)、[Q-026](261213-windows-long-path-cplat-discussion.md#q-026-拡張パスの接頭辞を付ける条件)) と、返すパスの形 ([Q-025](261213-windows-long-path-cplat-discussion.md#q-025-cplat-が返す長いパスの形))、領域の大きさの契約 ([Q-024](261213-windows-long-path-cplat-discussion.md#q-024-長いパスを受け取る領域の大きさの契約)) が未解決です。版 1 の記録: 構造体の変更と規範の整合 ([Q-001](261213-windows-long-path-cplat-discussion.md#q-001-ファイル識別子の構造体の大きさの変更)、[Q-002](261213-windows-long-path-cplat-discussion.md#q-002-ファイル識別子の表現))、既存の実装との一貫性 ([Q-004](261213-windows-long-path-cplat-discussion.md#q-004-fileidinfo-が失敗するファイル-システムでの扱い)、[Q-007](261213-windows-long-path-cplat-discussion.md#q-007-短いパスの扱い))、公開 API と mock の変更 ([Q-010](261213-windows-long-path-cplat-discussion.md#q-010-昇格プロセスの報告先のパスの保持)、[Q-011](261213-windows-long-path-cplat-discussion.md#q-011-porter-test-の一時ファイルのパスの扱い))。porter-packet-trace との順序は作業 WBS の段階 5 で扱う |
| 実現性・例外 | 未解決 | 識別子の切り替えの条件と通知 ([Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件)、[Q-021](261213-windows-long-path-cplat-discussion.md#q-021-切り替えて得た識別子であることの通知))、ローダーの原因の特定の手段と到達点 ([Q-027](261213-windows-long-path-cplat-discussion.md#q-027-ローダーの原因を特定する手段)、[Q-028](261213-windows-long-path-cplat-discussion.md#q-028-ローダーの原因の特定の到達点))、longPathAware の方法 ([Q-029](261213-windows-long-path-cplat-discussion.md#q-029-longpathaware-を既定にする方法)) が未解決です。版 1 の記録: 入力の形 ([Q-008](261213-windows-long-path-cplat-discussion.md#q-008-拡張パスの形の入力の受け付け))、失敗の分類 ([Q-009](261213-windows-long-path-cplat-discussion.md#q-009-同一ファイルの判定の失敗の分類))、検査の数え方 ([Q-016](261213-windows-long-path-cplat-discussion.md#q-016-windows-だけの成果物の長さの数え方)) |
| 受入条件・検証 | 未解決 | 実ボリューム ([Q-022](261213-windows-long-path-cplat-discussion.md#q-022-fat-系と-refs-の実ボリュームでの確認))、レジストリの両方の値 ([Q-030](261213-windows-long-path-cplat-discussion.md#q-030-longpathsenabled-の両方の値での確認))、UNC の共有 ([Q-032](261213-windows-long-path-cplat-discussion.md#q-032-unc-の共有を用意する方法)) での確認が未解決です。版 1 の記録: 結合テスト ([Q-012](261213-windows-long-path-cplat-discussion.md#q-012-長い一時ディレクトリでの-porter-の結合テスト))、DLL の比較 ([Q-014](261213-windows-long-path-cplat-discussion.md#q-014-cplat-に依存しない-dll-との比較))、昇格の往復 ([Q-018](261213-windows-long-path-cplat-discussion.md#q-018-実際の昇格を含む往復の確認))、UNC ([Q-019](261213-windows-long-path-cplat-discussion.md#q-019-unc-のパスの確認)) |

## 質問一覧

各 Q の本文は検討用 Markdown にあります。Q-ID には検討用 Markdown の該当見出しへのリンクを設けます。

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261213-windows-long-path-cplat-discussion.md#q-001-ファイル識別子の構造体の大きさの変更) | ファイル識別子の構造体の大きさの変更 | 解決済み | BL-021、Q-002 から Q-005、Q-017 | LADR-001 |
| [Q-002](261213-windows-long-path-cplat-discussion.md#q-002-ファイル識別子の表現) | ファイル識別子の表現 | 解決済み | BL-021、Q-001 | LADR-001 |
| [Q-003](261213-windows-long-path-cplat-discussion.md#q-003-ディレクトリの識別子の取得) | ディレクトリの識別子の取得 | 解決済み | BL-021、Q-001 | LADR-002 |
| [Q-004](261213-windows-long-path-cplat-discussion.md#q-004-fileidinfo-が失敗するファイル-システムでの扱い) | FileIdInfo が失敗するファイル システムでの扱い | 解決済み | BL-021、Q-001 | LADR-002 |
| [Q-005](261213-windows-long-path-cplat-discussion.md#q-005-再コンパイルせずに使う利用者の想定) | 再コンパイルせずに使う利用者の想定 | 解決済み | BL-021、Q-001 | LADR-001 |
| [Q-006](261213-windows-long-path-cplat-discussion.md#q-006-長いパスに対応させる-api-の範囲) | 長いパスに対応させる API の範囲 | 解決済み | BL-018、BL-021、BL-022、Q-007 から Q-009 | LADR-003 |
| [Q-007](261213-windows-long-path-cplat-discussion.md#q-007-短いパスの扱い) | 短いパスの扱い | 未解決 (再考の依頼。[Q-026](261213-windows-long-path-cplat-discussion.md#q-026-拡張パスの接頭辞を付ける条件) で確認) | Q-006、Q-008 | 未定 |
| [Q-008](261213-windows-long-path-cplat-discussion.md#q-008-拡張パスの形の入力の受け付け) | 拡張パスの形の入力の受け付け | 解決済み | BL-018、Q-006、Q-007 | LADR-003 |
| [Q-009](261213-windows-long-path-cplat-discussion.md#q-009-同一ファイルの判定の失敗の分類) | 同一ファイルの判定の失敗の分類 | 解決済み | BL-022、Q-006 | LADR-003 |
| [Q-010](261213-windows-long-path-cplat-discussion.md#q-010-昇格プロセスの報告先のパスの保持) | 昇格プロセスの報告先のパスの保持 | 解決済み | BL-019、Q-018 | LADR-004 |
| [Q-011](261213-windows-long-path-cplat-discussion.md#q-011-porter-test-の一時ファイルのパスの扱い) | porter-test の一時ファイルのパスの扱い | 解決済み | BL-020、Q-006、Q-012 | LADR-005 |
| [Q-012](261213-windows-long-path-cplat-discussion.md#q-012-長い一時ディレクトリでの-porter-の結合テスト) | 長い一時ディレクトリでの porter の結合テスト | 解決済み | BL-020、Q-011 | LADR-005 |
| [Q-013](261213-windows-long-path-cplat-discussion.md#q-013-dll-に依存する実行ファイルの配置の制約の扱い) | DLL に依存する実行ファイルの配置の制約の扱い | 解決済み | BL-024、Q-014 | LADR-006 |
| [Q-014](261213-windows-long-path-cplat-discussion.md#q-014-cplat-に依存しない-dll-との比較) | cplat に依存しない DLL との比較 | 解決済み | BL-024、Q-013 | LADR-006 |
| [Q-015](261213-windows-long-path-cplat-discussion.md#q-015-マニフェストの手順の範囲) | マニフェストの手順の範囲 | 解決済み | BL-025 | LADR-007 |
| [Q-016](261213-windows-long-path-cplat-discussion.md#q-016-windows-だけの成果物の長さの数え方) | Windows だけの成果物の長さの数え方 | 解決済み | F16 BL-001 | LADR-008 |
| [Q-017](261213-windows-long-path-cplat-discussion.md#q-017-testfw-の-windows-api-の-mock-の追加) | testfw の Windows API の mock の追加 | 解決済み | Q-001、Q-010、Q-011 | LADR-009 |
| [Q-018](261213-windows-long-path-cplat-discussion.md#q-018-実際の昇格を含む往復の確認) | 実際の昇格を含む往復の確認 | 解決済み | BL-019、Q-010 | LADR-010 |
| [Q-019](261213-windows-long-path-cplat-discussion.md#q-019-unc-のパスの確認) | UNC のパスの確認 | 解決済み | BL-022、Q-006、Q-018 | LADR-010 |
| [Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) | FileIdInfo から従来の照会へ切り替える条件 | 未回答 | | |
| [Q-021](261213-windows-long-path-cplat-discussion.md#q-021-切り替えて得た識別子であることの通知) | 切り替えて得た識別子であることの通知 | 未回答 | | |
| [Q-022](261213-windows-long-path-cplat-discussion.md#q-022-fat-系と-refs-の実ボリュームでの確認) | FAT 系と ReFS の実ボリュームでの確認 | 未回答 | | |
| [Q-023](261213-windows-long-path-cplat-discussion.md#q-023-crt-以外にある固定長のパスの扱い) | crt 以外にある固定長のパスの扱い | 未回答 | | |
| [Q-024](261213-windows-long-path-cplat-discussion.md#q-024-長いパスを受け取る領域の大きさの契約) | 長いパスを受け取る領域の大きさの契約 | 未回答 | | |
| [Q-025](261213-windows-long-path-cplat-discussion.md#q-025-cplat-が返す長いパスの形) | cplat が返す長いパスの形 | 未回答 | | |
| [Q-026](261213-windows-long-path-cplat-discussion.md#q-026-拡張パスの接頭辞を付ける条件) | 拡張パスの接頭辞を付ける条件 | 未回答 | | |
| [Q-027](261213-windows-long-path-cplat-discussion.md#q-027-ローダーの原因を特定する手段) | ローダーの原因を特定する手段 | 未回答 | | |
| [Q-028](261213-windows-long-path-cplat-discussion.md#q-028-ローダーの原因の特定の到達点) | ローダーの原因の特定の到達点 | 未回答 | | |
| [Q-029](261213-windows-long-path-cplat-discussion.md#q-029-longpathaware-を既定にする方法) | longPathAware を既定にする方法 | 未回答 | | |
| [Q-030](261213-windows-long-path-cplat-discussion.md#q-030-longpathsenabled-の両方の値での確認) | LongPathsEnabled の両方の値での確認 | 未回答 | | |
| [Q-031](261213-windows-long-path-cplat-discussion.md#q-031-testfw-に-mock-を加える-api-の範囲) | testfw に mock を加える API の範囲 | 未回答 | | |
| [Q-032](261213-windows-long-path-cplat-discussion.md#q-032-unc-の共有を用意する方法) | UNC の共有を用意する方法 | 未回答 | | |
| [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い) | 検証機を待つ間の依存する案件の扱い | 未回答 | | |

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261213-windows-long-path-cplat-design.md` (未作成)

検討用 Markdown の合意版 (第 1 ゲート): 未確定 (残懸念なし確認時に確定)

最終仕様 (design.md) の合意版 (第 2 ゲート): 未承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

案件の進行上の出来事 (案件の開始、ゲートの通過、最終仕様の否決と差し戻し、方針の変更、作業 WBS の見直し、作業の中断と再開など) を、発生順に末尾へ追記します。個々の決定の内容は簡易 ADR に記載し、ここには出来事と参照先だけを記載します。

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-13 00:12 | 案件の開始 | 全体管理文書と検討用 Markdown (版 1、Q-001 から Q-019) を作成。対策元の記録の訂正は最終仕様で扱う |
| 2026-12-13 08:25 | 版 1 の回答の検証と版 2 の質問の作成 | 版 1 の回答 (2026-12-13 07:57:37 JST 保存) を Fable で検証し、18 件を解決済み、Q-007 (再考の依頼) を未解決にしました。簡易 ADR を作成し、追加の質問 Q-020 から Q-033 を作成しました。Q-017 の回答により、推進計画の P04 の変更するリポジトリに `framework/testfw` が加わります |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
