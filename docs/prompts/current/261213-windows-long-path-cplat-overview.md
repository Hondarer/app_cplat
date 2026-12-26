<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 15:31:30 JST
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

検討用 Markdown の版: 9

状態: 完了

## 作業 WBS と進捗管理

この案件の作業 WBS です。小項目 (末端項目) 1 件ごとに、着手直前 (🔁 への更新と `← **CURRENT**` の付け替え) と完了直後 (✅ への更新と親項目の状態の再判定) に、この文書を更新します。決定事項は、Q を解決済みにした時点、またはユーザーが決定を明示した時点で `261213-windows-long-path-cplat-lightadr.md` へ反映します。見送りの決定や範囲外の気付きは、どの段階でも生じた時点で `261213-windows-long-path-cplat-backlog.md` に追記します。対策元の残課題一覧の状態と経緯は、案件の開始時から進行の各段階で、まとめ役が随時更新します。

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (kiro-cli、`claude-opus-5.5`、読み取りだけ。対策元 8 件の前提、依存、利用箇所、検証の方法、段階の案を報告)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261213-windows-long-path-cplat-discussion.md#q-001-ファイル識別子の構造体の大きさの変更) から [Q-019](261213-windows-long-path-cplat-discussion.md#q-019-unc-のパスの確認)) の作成
    - ✅ 1.3. Q&A ターンごとのユーザー回答の受付と記録 (JST 日時、Git ユーザー名または発言者)。版 1 の回答 (2026-12-13 07:57:37 JST 保存) を受け付けました
    - ✅ 1.4. 回答に基づく前提・制約の検証、簡易 ADR (`261213-windows-long-path-cplat-lightadr.md`) への決定事項の反映、作業 WBS の見直し (対策元の残課題一覧へ合意方針と見送りの決定を随時反映)。Fable の検証で、18 件を解決済み、Q-007 を未解決とし、簡易 ADR に LADR-001 から LADR-010 を記録
    - ✅ 1.5. 回答から派生した追加の質問 ([Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) から [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い)) の作成
    - ✅ 1.6. 版 2 の回答の受付と検証 ([Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) から [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い)。2026-12-13 08:34:16 JST 保存の回答ですべて解決済み。Q-007 も Q-026 で解決)
    - ✅ 1.7. 版 3 の回答の受付と検証 ([Q-034](261213-windows-long-path-cplat-discussion.md#q-034-マニフェストの既定の指定の名前)、[Q-035](261213-windows-long-path-cplat-discussion.md#q-035-従来の指定の値-utf8-の扱い)。2026-12-13 08:52:16 JST 保存の回答で解決済み)
    - ✅ 1.8. 最終仕様の作成で回答から一意に決まらなかった点から、版 4 の質問 ([Q-036](261213-windows-long-path-cplat-discussion.md#q-036-拡張パスの上限のマクロの名前) から [Q-038](261213-windows-long-path-cplat-discussion.md#q-038-検証機の-vm-の用意)) の作成
    - ✅ 1.9. 版 4 の回答の受付と検証 ([Q-036](261213-windows-long-path-cplat-discussion.md#q-036-拡張パスの上限のマクロの名前) から [Q-038](261213-windows-long-path-cplat-discussion.md#q-038-検証機の-vm-の用意)。2026-12-13 09:06:47 JST 保存の回答で解決済み)
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手) (版 3 での通過を版 4 の質問の追加で取り消し、版 4 で再び通過)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認
    - ✅ 2.2. 方針・前提条件の合意確定 (簡易 ADR の決定事項と、根拠となった解決済み Q の回答またはユーザーの明示的な指示との一致を確認し、懸念がないことをもってフェーズ 2 へ着手)
- ✅ 3. 最終決定事項 (最終仕様) の作成と承認の受付
    - ✅ 3.1. `261213-windows-long-path-cplat-design.md` の作成 (対策元の残課題一覧へ確定方針と状態を反映。対策元の記録の訂正もここで扱う) (Fable が作成し、版 4 の回答を反映済み。作業 WBS の 4 を最終仕様の段階に合わせて見直し済み)
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認 (対象の 8 件がすべて段階に割り当てられていること、未確定の事項が実機の結果待ちの 2 件だけであることを確認。対策元の残課題一覧の 8 件を「対応中」にし、最終仕様のパスを記録)
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート: 前提合意版 4 の最終仕様を 2026-12-13 09:29:12 JST に承認)
- ✅ 4. 承認された最終仕様に従った作業の実施 (段階の番号と順序は最終仕様の「作業の段階と順序」に従う。各段階の完了時に対策元の残課題一覧の該当課題を更新)
    - ✅ 4.0. 段階 0: 実装の最初に実機で確かめる事項 (V-1 から V-6) の確認 (c-mod-sub-win)。あわせて、test-bed マシンの条件の確認を c-mod-sub-win に依頼 (結果は「反映と検証の記録」。V-3 は検証機で確認)
    - ✅ 4.1. 段階 1: パスの長さの上限の検査 (F16 BL-001: `framework/makefw/bin/check_windows_path_budget.py`、`bin_test/test_windows_long_path.py`、`docs/path-restrictions.md`)、既定のマニフェスト (BL-025: `standard.manifest`、`_flags.mk`、`docs/windows-utf8-console.md`、`docs/build-configurations.md`、`bin_test/test_build_signature.py`)、ルートの `app/makepart.mk` の書き換え (kiro-cli が実装。Linux と Windows (c-mod-sub-win) の確認を完了。mt.exe の長いパスの記載を実機の結果に合わせて修正)
    - ✅ 4.2. 段階 2: testfw の mock の追加 (`framework/testfw`。最終仕様の「testfw の mock の追加」の一覧)。testfw を変更している間は、テストを実行するほかの案件と並行させない (kiro-cli が実装し、Linux の testfw の make test が成功して push 済み。Windows でも testfw の make test (PASSED 16 個)、cplat の crt (472 件)、win32 (29 件)、trace (180 件) がすべて成功し、内容のある .warn なし)
    - ✅ 4.3. 段階 3: `PLATFORM_LONG_PATH_MAX` と `PLATFORM_LONG_PATH_UTF8_MAX`、共通の変換 (`prod/include_internal/cplat/crt/`、`prod/libsrc/cplat/crt/`)、crt の全体の対応、返すパスの形の変更 (BL-018、BL-022) (Windows で crt のテストがすべて成功。cplat_makedirs() の事前の検査を戻した修正を含む)
    - ✅ 4.4. 段階 4: ファイルの識別子 (BL-021: `cplat_file_id`、`cplat_file_id_equals()`、照会の共通化と切り替え、トレースのファイル出力、mock、exportTest、api-cheatsheet) (Windows で crt (fileIdTest、pathIdentityTest を含む)、trace、exportTest、traceFileIntegrationTest がすべて成功)
    - ✅ 4.5. 段階 5: 昇格プロセスの報告先のパス (BL-019: `runtime/elevated_process.c`、`elevated_process.h`、`elevatedProcessTest`) (動的な確保とテストは Windows で成功。前提合意版 6 の承認を受け、内部の後始末の段と資源の移行、Winsock の後始末の削除を段階 6 の確認の後に実装する) (内部の後始末の段と資源の移行、Winsock の後始末の削除を実装し、Linux と Windows の make と make test が成功 (app/cplat e12e8798))
    - ✅ 4.6. 段階 6: crt の外の cplat の製品コード (win32、runtime、trace、console、コマンド) (Linux と Windows の make と make test が成功 (app/cplat c0db0cf7)。Windows で見つかった eventlog-register のコンパイル エラーとトレースの作成時の上限の直し漏れを修正) (追記: 確認から `test/src/cmd` が漏れており、CI で compress-cliTest の 1 件が失敗。テストを直し、Linux で `test/src/cmd` の全件が成功。ルート 002f8e46)
    - ✅ 4.7. 段階 7: ほかの app (`app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample`) (3 つの app の固定長のパスの領域をヒープの確保に改め、Linux と Windows の make と make test が成功 (ルート a7d73ec7))
    - ✅ 4.8. 段階 8: porter-test、テストの補助、結合テスト (BL-020: `app/porter`)。porter の送受信トレースの案件の後 (両 OS で成功)
    - ✅ 4.9. 段階 9: DLL に依存する実行ファイルの起動の制約の調査と文書化 (BL-024。c-mod-sub-win。対策は framework/makefw f2d9b2f0 で、マニフェストを EXE だけに埋め込み、文書は `framework/makefw/docs/path-restrictions.md`)
    - ✅ 4.10. 段階 10: Windows の一般ユーザーの環境での確認 (c-mod-sub-win) と CI。成功した時点で、後続の案件の開始を推進計画に記録 (CI 49163919144 は全ジョブが成功。実機の確認は porter の行を除く 10 行のうち 9 行が問題なし。「一時ファイル」の行で、長いパスを宣言したプロセスでは TMP が 261 文字以上だと OS の一時ディレクトリの取得が戻らないことが分かり、対策を [Q-044](261213-windows-long-path-cplat-discussion.md#q-044-長い-tmp-で一時ディレクトリの取得が戻らない問題への対策) で A (cplat で長い TMP を扱う) に決定。porter の行は段階 8 の後)
        - ✅ 4.10.1. 長い TMP の対策 (LADR-015) の最終仕様の改訂 (「一時ディレクトリの取得」の節、契約の表、確認の表。前提合意版 9) と改訂部分の承認 (2026-12-14 12:14:33 JST に承認)
        - ✅ 4.10.2. 長い TMP の対策の実装 (`crt/temp_dir_windows.c`、`cplat_path_get_temp_dir()` と `cplat_fopen_temp()` の説明、テスト) と Linux の局所テスト (Linux は空の翻訳単位のため、既存の動作の確認として tempDirTest、tempFileTest、stdioTempTest、pathTest、elevatedProcessTest、consoleTest が成功。Windows のコンパイルとテストは 4.10.3)
        - ✅ 4.10.3. 長い TMP の対策の Windows での確認 (c-mod-sub-win。TMP が 261 文字以上で戻ること) と CI (Windows の確認は成功。CI 49206141673 は全ジョブが成功し、注釈と警告のアーティファクトはなし)
        - ✅ 4.10.4. porter の行の確認 (段階 8 の後) (長い `TMP` での操作は合格。`cplat_rename()` の修正の後、`porterSendRecvTest` の 85 件がすべて成功)
    - ✅ 4.11. 段階 11: 検証機 (test-bed マシン) での確認 (エージェントが実施)。成功するまで案件を完了にしない
    - ✅ 4.12. 正本の文書とコードのコメントへの知見の反映の確認 (最終仕様の「知見の反映の計画」)
    - ✅ 4.13. 簡易 ADR の最終確認と、残課題一覧 (`261213-windows-long-path-cplat-backlog.md`) の再構築と整理 (範囲外とした API の記録、対策元の残課題一覧の最終状態の確定)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート。推進計画の方針で、全案件の完了時にまとめて提示)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 対話セッションにおける成果物の承認の受付 (「承認」または「完了」の受領によるスキル完了)

## 対象と参照資料

対象成果物: 対策元の 8 件の残課題 (下表) の対策。変更するリポジトリは、`app/cplat`、`app/porter`、`framework/makefw`、`framework/testfw`、ルート (`app/makepart.mk`、`app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample`) です。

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
| 範囲・境界 | 確認済み | cplat の製品コード全体とほかの app の固定長の領域を対象にしました (LADR-003)。testfw の mock の範囲 (LADR-009) と、後続の案件の扱い (LADR-011) も決まりました |
| 入力・根拠 | 確認済み | 着手前の調査の報告で、8 件の前提がいずれも現在のコードで成り立つことを、ファイルと行で確かめた。Windows の実際の動作は未確認 (段階 7 で確認) |
| 整合性・依存関係 | 確認済み | 短いパスの扱い、返すパスの形、領域の大きさの契約が決まりました (LADR-003)。回答どうしの矛盾はありません |
| 実現性・例外 | 確認済み | 識別子の切り替え (LADR-002)、上限のマクロ (LADR-003)、ローダーの原因の特定 (LADR-006)、マニフェスト (LADR-007)、検証機 (LADR-010) が決まりました |
| 受入条件・検証 | 確認済み | 実ボリューム、レジストリの両方の値、UNC の共有を、検証機 (Hyper-V の VM) で確かめます (LADR-002、LADR-010) |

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
| [Q-007](261213-windows-long-path-cplat-discussion.md#q-007-短いパスの扱い) | 短いパスの扱い | 解決済み (Q-026 で解決) | Q-006、Q-008 | LADR-003 |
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
| [Q-020](261213-windows-long-path-cplat-discussion.md#q-020-fileidinfo-から従来の照会へ切り替える条件) | FileIdInfo から従来の照会へ切り替える条件 | 解決済み | | LADR-002 |
| [Q-021](261213-windows-long-path-cplat-discussion.md#q-021-切り替えて得た識別子であることの通知) | 切り替えて得た識別子であることの通知 | 解決済み | | LADR-002 |
| [Q-022](261213-windows-long-path-cplat-discussion.md#q-022-fat-系と-refs-の実ボリュームでの確認) | FAT 系と ReFS の実ボリュームでの確認 | 解決済み | | LADR-002、LADR-010 |
| [Q-023](261213-windows-long-path-cplat-discussion.md#q-023-crt-以外にある固定長のパスの扱い) | crt 以外にある固定長のパスの扱い | 解決済み | | LADR-003 |
| [Q-024](261213-windows-long-path-cplat-discussion.md#q-024-長いパスを受け取る領域の大きさの契約) | 長いパスを受け取る領域の大きさの契約 | 解決済み | | LADR-003 |
| [Q-025](261213-windows-long-path-cplat-discussion.md#q-025-cplat-が返す長いパスの形) | cplat が返す長いパスの形 | 解決済み | | LADR-003 |
| [Q-026](261213-windows-long-path-cplat-discussion.md#q-026-拡張パスの接頭辞を付ける条件) | 拡張パスの接頭辞を付ける条件 | 解決済み | | LADR-003 |
| [Q-027](261213-windows-long-path-cplat-discussion.md#q-027-ローダーの原因を特定する手段) | ローダーの原因を特定する手段 | 解決済み | | LADR-006 |
| [Q-028](261213-windows-long-path-cplat-discussion.md#q-028-ローダーの原因の特定の到達点) | ローダーの原因の特定の到達点 | 解決済み | | LADR-006 |
| [Q-029](261213-windows-long-path-cplat-discussion.md#q-029-longpathaware-を既定にする方法) | longPathAware を既定にする方法 | 解決済み | | LADR-007 |
| [Q-030](261213-windows-long-path-cplat-discussion.md#q-030-longpathsenabled-の両方の値での確認) | LongPathsEnabled の両方の値での確認 | 解決済み | | LADR-010 |
| [Q-031](261213-windows-long-path-cplat-discussion.md#q-031-testfw-に-mock-を加える-api-の範囲) | testfw に mock を加える API の範囲 | 解決済み | | LADR-009 |
| [Q-032](261213-windows-long-path-cplat-discussion.md#q-032-unc-の共有を用意する方法) | UNC の共有を用意する方法 | 解決済み | | LADR-010 |
| [Q-033](261213-windows-long-path-cplat-discussion.md#q-033-検証機を待つ間の依存する案件の扱い) | 検証機を待つ間の依存する案件の扱い | 解決済み | | LADR-011 |
| [Q-034](261213-windows-long-path-cplat-discussion.md#q-034-マニフェストの既定の指定の名前) | マニフェストの既定の指定の名前 | 解決済み | Q-029 | LADR-007 |
| [Q-035](261213-windows-long-path-cplat-discussion.md#q-035-従来の指定の値-utf8-の扱い) | 従来の指定の値 utf8 の扱い | 解決済み | Q-029、Q-034 | LADR-007 |
| [Q-036](261213-windows-long-path-cplat-discussion.md#q-036-拡張パスの上限のマクロの名前) | 拡張パスの上限のマクロの名前 | 解決済み | Q-024 | LADR-003 |
| [Q-037](261213-windows-long-path-cplat-discussion.md#q-037-utf-8-のバイト数のマクロの追加) | UTF-8 のバイト数のマクロの追加 | 解決済み | Q-024、Q-036 | LADR-003 |
| [Q-038](261213-windows-long-path-cplat-discussion.md#q-038-検証機の-vm-の用意) | 検証機の VM の用意 | 解決済み | Q-022、Q-033 | LADR-010 |
| [Q-039](261213-windows-long-path-cplat-discussion.md#q-039-昇格プロセスの報告先の領域を解放する時点) | 昇格プロセスの報告先の領域を解放する時点 | 取り下げ | | |
| [Q-040](261213-windows-long-path-cplat-discussion.md#q-040-内部の後始末を行う仕組み) | 内部の後始末を行う仕組み | 解決済み | Q-039 | LADR-012 |
| [Q-041](261213-windows-long-path-cplat-discussion.md#q-041-winsock-の後始末の扱い) | Winsock の後始末の扱い | 解決済み | Q-040 | LADR-013 |
| [Q-042](261213-windows-long-path-cplat-discussion.md#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策) | マニフェストを埋め込んだ DLL の起動の制約への対策 (U-3) | 解決済み | [Q-043](261213-windows-long-path-cplat-discussion.md#q-043-マニフェストを埋め込んだ-dll-の制約の記載先) | LADR-014 |
| [Q-043](261213-windows-long-path-cplat-discussion.md#q-043-マニフェストを埋め込んだ-dll-の制約の記載先) | マニフェストを埋め込んだ DLL の制約の記載先 | 解決済み | [Q-042](261213-windows-long-path-cplat-discussion.md#q-042-マニフェストを埋め込んだ-dll-の起動の制約への対策) | LADR-014 |
| [Q-044](261213-windows-long-path-cplat-discussion.md#q-044-長い-tmp-で一時ディレクトリの取得が戻らない問題への対策) | 長い TMP で一時ディレクトリの取得が戻らない問題への対策 | 解決済み | なし | LADR-015 |

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261213-windows-long-path-cplat-design.md` (未作成)

検討用 Markdown の合意版 (第 1 ゲート): 版 4

最終仕様 (design.md) の合意版 (第 2 ゲート): 前提合意版 7 で承認済み (2026-12-13 20:55:37 JST。前提合意版 6 の承認に、調査の結果と対策の節を加えたもの)。前提合意版 9 (一時ディレクトリの取得の節を追加) を 2026-12-14 12:14:33 JST に承認

更新予定の成果物: 未確定

受入条件: 未確定

## 経緯

案件の進行上の出来事 (案件の開始、ゲートの通過、最終仕様の否決と差し戻し、方針の変更、作業 WBS の見直し、作業の中断と再開など) を、発生順に末尾へ追記します。個々の決定の内容は簡易 ADR に記載し、ここには出来事と参照先だけを記載します。

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-13 00:12 | 案件の開始 | 全体管理文書と検討用 Markdown (版 1、Q-001 から Q-019) を作成。対策元の記録の訂正は最終仕様で扱う |
| 2026-12-13 08:25 | 版 1 の回答の検証と版 2 の質問の作成 | 版 1 の回答 (2026-12-13 07:57:37 JST 保存) を Fable で検証し、18 件を解決済み、Q-007 (再考の依頼) を未解決にしました。簡易 ADR を作成し、追加の質問 Q-020 から Q-033 を作成しました。Q-017 の回答により、推進計画の P04 の変更するリポジトリに `framework/testfw` が加わります |
| 2026-12-13 08:37 | 版 2 の回答の検証と版 3 の質問の作成 | Q-020 から Q-033 の回答 (2026-12-13 08:34:16 JST 保存) を検証し、すべて解決済みにしました。Q-007 も Q-026 の回答で解決しました。Q-029 の補足 (マニフェスト名の変更) から Q-034 と Q-035 を作成しました。Q-023 の回答で、変更するリポジトリに `app/override-sample`、`app/process-orchestration-sample`、`app/string-catalog-sample` が加わります |
| 2026-12-13 08:53 | 版 3 の回答の検証と第 1 ゲートの通過 | Q-034 (B: `standard`) と Q-035 (A: 従来の `utf8` を受け付けない) の回答 (2026-12-13 08:52:16 JST 保存) を検証し、解決済みにしました。未解決の Q と観点がなくなったため第 1 ゲートを通過とし、版 3 を合意版として最終仕様の作成に着手しました |
| 2026-12-13 08:58 | 最終仕様の作成と版 4 の質問 | Fable が最終仕様を作成しました。回答から一意に決まらない点のうち、拡張パスの上限のマクロの名前と UTF-8 用のマクロ、検証機の用意を Q-036 から Q-038 にし、第 1 ゲートの通過を取り消しました。BL-024 の原因が分かった後の対策と、接頭辞でも制限を外せない操作の扱いは、実機の結果が出た時点で質問します |
| 2026-12-13 09:12 | 版 4 の回答の検証と第 1 ゲートの通過 | Q-036 (A)、Q-037 (A)、Q-038 (B、補足: test-bed マシンが利用できる。c-mod-sub-win に確認を依頼) の回答 (2026-12-13 09:06:47 JST 保存) を検証し、解決済みにしました。第 1 ゲートを通過とし、最終仕様の改訂に入りました |
| 2026-12-13 09:15 | 最終仕様の改訂と作業 WBS の見直し | 版 4 の回答 (マクロの名前、UTF-8 用のマクロ、検証機を test-bed マシンにしてエージェントが確認) を最終仕様に反映しました。作業 WBS の 4 を、最終仕様の段階 0 から 11 に合わせて組み直しました |
| 2026-12-13 09:16 | 検証機の条件の確認の依頼 | Q-038 の補足に従い、test-bed マシンの条件 (エディションと ReFS、管理者権限、FAT 系、UNC の共有、`LongPathsEnabled`、Process Monitor、作業環境) の確認を c-mod-sub-win に依頼しました (確認だけ) |
| 2026-12-13 09:17 | 検証機の条件の確認の結果 | c-mod-sub-win から、test-bed マシンへの接続手段がなく、7 項目とも分からないとの回答を受けました。セッションの一覧には test-bed-admin (Remote Control、offline) があります。c-mod-sub-win の作業用の機械は Windows 11 Pro for Workstations (ビルド 10.0.26300) で、ReFS を作れるエディションです。確認の相手をユーザーに確認します |
| 2026-12-13 09:29 | 第 2 ゲートの通過と段階 0 の着手 | ユーザーの指示 (「P04 の最終仕様を承認する。test-bed-admin は起動しておいた。」、2026-12-13 09:29:12 JST に受領) で、前提合意版 4 の最終仕様が承認されました。段階 0 として、V-1 から V-6 の実機の確認を c-mod-sub-win に、test-bed マシンの条件の確認を test-bed-admin に依頼しました |
| 2026-12-13 09:30 | test-bed マシンの条件の確認の結果 | test-bed-admin から回答を受けました (読み取りだけ)。満たす: Windows 11 Enterprise (ビルド 26300、開発ドライブ (ReFS) が有効。通常の ReFS の作成は未確認)、管理者権限 (昇格済み)、FAT 系の VHD (diskpart で作成の見込み)、SMB の共有 (作成の見込み)、`LongPathsEnabled` の切り替え (現在 0)。満たさない: Process Monitor (未導入。winget で導入可)、作業環境 (MSVC、Python、Git、リポジトリがない)。同じマシンで別リポジトリの案件が Hyper-V のチェックポイントを使う予定があり、構成を変える時期の調整が要ります。Process Monitor と作業環境の導入、時期の調整は、段階 11 の前にユーザーに確認します |
| 2026-12-13 09:32 | 段階 0 の完了 | c-mod-sub-win から V-1 から V-6 の結果を受けました。最終仕様の変更は不要で、未確定の事項 U-4 (接頭辞でも制限を外せない操作) は、作業ディレクトリの指定と変更が該当すると分かったため、最終仕様の規則どおり制約として文書に記載します。ユーザーの指示 (kiro-cli の積極利用をサブエージェントにも伝える。test-bed-admin のマシンには kiro-cli がない) により、c-mod-sub-win に kiro-cli の積極利用を伝えました |
| 2026-12-13 10:30 | 段階 3 の実装 | kiro-cli (auto) が共通の変換 (`crt/native_path.c`) と crt の全体を実装しました。最終仕様にない細部として、次の 4 点を実装で決めました。空文字列は絶対化せず OS に渡します。`cplat_path_get_full()` に拡張パスを渡すと、絶対化せずに接頭辞を除いた形で返します (`\\.\` のデバイスのパスは接頭辞を保ちます)。`cplat_makedirs()` は `//?/C:/` と `//?/UNC/server/share` をルートとして扱います。`cplat_makedirs()` の上限は `PLATFORM_LONG_PATH_UTF8_MAX` です。作業ディレクトリの指定の制約は `process.h` と機能仕様に記載しました。固定長の領域の残りは、段階 4 から 6 に振り分けました |
| 2026-12-13 11:29 | 段階 2 の Windows での確認 | c-mod-sub-win がルート 90169fca で確かめました。testfw は make (2938 秒) と make test (1045 秒) が成功し、MSVC のエラーと警告は 0 件です。cplat の crt は 472 件、win32 は 29 件、trace は 180 件がすべて成功しました。未解決の mock のシンボルはなく、内容のある .warn もありません。段階 2 を完了にしました |
| 2026-12-13 14:30 | 段階 3 の修正と段階 4 の実装 | Windows の再確認で失敗した sysStatPathConversionTest.makedirs_intermediate_invalid_encoding_skips_os_calls は、段階 3 で crt_check_wpath_length() を廃止した際に cplat_makedirs() のパス全体の事前の検査が消えた退行でした。Windows で全体を native_path の変換で先に検査する形に戻しました。段階 4 は kiro-cli (sonnet) が製品コードを書き、テストと文書が未完了のため opus に仕上げを依頼しました。opus が fstat の差し替えが効かないとして既存のテスト 3 件を削除していたため、file_id.c を TEST_SRCS に移してテストを戻しました。traceFileTest の識別子の代入、mock のライブラリの作り直しの漏れも直しました |
| 2026-12-13 15:22 | 段階 5 の実装と版 5 の質問 | kiro-cli (opus) が報告先と実行ファイルのパスの動的な確保と、検証の表のテストを実装しました。最終仕様の「cplat の内部の終了処理で解放」は、ライブラリ全体の終了処理がないため一意に決まらず、Q-039 にしました。Windows の再確認で失敗した 4 件 (pathIdentityTest の差し替えの対象、fileIdTest の期待) を直し、段階 5 と合わせて push しました |
| 2026-12-13 15:56 | 段階 4 と 5 の Windows での確認 | 段階 4 の修正は fileIdTest が成功し、pathIdentityTest の 1 件は、切り替えの対象のエラー (ERROR_INVALID_PARAMETER) を失敗として注入していたテストの誤りでした。段階 5 の 2 件は、報告の書き込みが CreateFileU (libcplat の関数) を通るのに CreateFileW の mock で確かめていたテストの誤りでした。3 件を直して push しました。ADD_SRCS から TEST_SRCS へ移したソースのオブジェクトが作り直されない makefw の問題は、残課題一覧の BL-001 に記録しました |
| 2026-12-13 16:00 | 段階 3 と 4 の完了 | ルート 433db215 で、Windows の pathIdentityTest (20 件) と elevatedProcessTest (29 件) が成功し、段階 3 と 4 で失敗していたテストはすべて成功しました。4.3 と 4.4 を完了にしました。段階 5 は、動的な確保とテストが Windows で成功し、解放の時点 (Q-039 と、その扱い) の判断を待っています |
| 2026-12-13 16:28 | 版 6 の質問 | ユーザーの指摘で、アンロード時の後始末の基盤と atexit の側の汎用化を Fable に比べさせ、Q-039 を取り下げて Q-040 (内部の後始末の仕組み) と Q-041 (Winsock の後始末) を追加しました (「40,41 を追加して」の指示による) |
| 2026-12-13 17:09 | 版 6 の回答と最終仕様の改訂 | 対話で Q-040 は A (補足: 関連機能も最終形に移行すること)、Q-041 は B の回答を受けました。LADR-012 と LADR-013 を加え、最終仕様に「内部の後始末の段」の章を加えて前提合意版 6 にしました。承認済みの最終仕様を変えたため、追加部分の承認を求めます |
| 2026-12-13 17:35 | 前提合意版 6 の承認 | ユーザーの指示 (「P04 の着手を承認」、2026-12-13 17:35:41 JST に受領) で、内部の後始末の段の章を加えた前提合意版 6 の最終仕様が承認されました |
| 2026-12-13 19:01 | 段階 6 の完了 | Windows の確認で eventlog-register のコンパイル エラーとトレースのテスト 2 件の失敗が見つかり、修正して Linux と Windows で成功を確かめました (app/cplat c0db0cf7) |
| 2026-12-13 19:58 | 段階 5 の完了と段階 7 の着手 | 内部の後始末の段を加えた段階 5 が Linux と Windows で成功しました (app/cplat e12e8798)。段階 7 を kiro-cli (opus) に依頼しました |
| 2026-12-13 20:28 | 段階 7 の完了 | 3 つの app の変更が Linux と Windows で成功しました (ルート a7d73ec7) |
| 2026-12-13 20:38 | 段階 9 の原因の特定と版 7 の質問 | c-mod-sub-win の調査で、マニフェストを埋め込んだ DLL の SxS の処理が DLL の完全なパス 251 文字以上で 0xC0000106 になることを特定しました。cplat に固有ではなく、マニフェストを除くと起動できます。対策 (U-3) と記載先を Q-042、Q-043 にしました (版 7) |
| 2026-12-13 20:43 | 版 7 の回答と最終仕様の改訂 | Q-042 と Q-043 の回答 (20:42:49 保存、どちらも A) を記録し、LADR-014 を加えました。最終仕様の「調査の結果の扱い」を「調査の結果と対策」に改め、未確定の事項 U-3 を確定して前提合意版 7 にしました。追加部分の承認を求めます |
| 2026-12-13 20:55 | 前提合意版 7 の承認 | ユーザーの指示 (「承認します。」、2026-12-13 20:55:37 JST に受領) で、調査の結果と対策の節を加えた前提合意版 7 の最終仕様が承認されました。makefw の変更を kiro-cli (opus) に依頼しました |
| 2026-12-13 21:25 | 段階 9 の完了と段階 10 の着手 | makefw がマニフェストを EXE だけに埋め込むよう改め (framework/makefw f2d9b2f0)、Windows で DLL にマニフェストがなく、長いパスに置いた DLL で起動できることを確かめました。ユーザーの指示 (「Windows の直しができたら前の CI 完了を待たずに push しましょう」) で CI を起動しました |
| 2026-12-13 22:25 | 段階 6 のテストの漏れの修正 | CI (49096501122) の ol9 と ol10 で compress_cliTest の 1 件が失敗しました。段階 6 で加えたパスの領域の確保に、テストが追従していませんでした。テストを直し、Linux で `test/src/cmd` の全件の成功を確かめて CI を起動し直しました (ルート 002f8e46)。古い CI (49109304573) は取り消しました |
| 2026-12-14 05:11 | CI の Windows の失敗と調査の依頼 | CI (49121069743、ルート 011bc345) は、Linux の 3 つのジョブと docs が成功し、警告の成果物はありません。Windows は socketTest の 3 件 (WSAStartup の失敗を伝えるテスト) が失敗しました。Doxygen の警告 (process.h、file_id_internal.h、native_path.h) は app/cplat で直しました。再現と原因の調査を c-mod-sub-win に依頼しました |
| 2026-12-14 06:06 | socketTest の失敗の修正と CI の起動 | c-mod-sub-win の調査で、CI の Windows の quicktest が全テストを 1 プロセスで実行し、段階 5 で後始末を除いた Winsock の初期化の成功が後のテストに残ることが原因と分かりました。テストに inject のアクセサーを加え、各テストの後に初期化の状態を戻すようにしました (app/cplat 907750ab)。Linux の make test と Windows の make が成功した時点で、ユーザーの指示 (「コンパイル出来た時点で push して ci 並列」) で CI を起動しました |
| 2026-12-14 11:21 | 段階 10 の CI の成功と実機の確認の依頼 | socketTest の修正を含む CI (49163919144、ルート a2fc9766) は全ジョブが成功し、警告の成果物と注釈はありません。最終仕様の「Windows の一般ユーザーの環境での実機の確認」の表のうち、porter の行を除く項目を c-mod-sub-win に依頼しました。porter の行は段階 8 の後に確かめます |
| 2026-12-14 11:42 | 段階 10 の実機の確認の結果と版 8 の質問 | c-mod-sub-win が、porter の行を除く 10 行を cplat の 20 ディレクトリの単体テストと実機の操作で確かめ、9 行は問題ありませんでした。「一時ファイル」の行で、長いパスを宣言したプロセスでは TMP が 261 文字以上だと `GetTempPath2W()` と `GetTempPathW()` が戻らないことが分かりました。対策を Q-044 にしました (版 8)。4.10 を止めています |
| 2026-12-14 11:44 | Q-044 の回答と最終仕様の改訂 | Q-044 の回答 (11:43:52 保存、A、補足なし) を記録し、LADR-015 を加えました。最終仕様に「一時ディレクトリの取得」の節を加え、契約の表と確認の表を改めて前提合意版 9 にしました。改訂部分の承認を求めます |
| 2026-12-14 12:14 | 前提合意版 9 の承認 | ユーザーの「承認」で、一時ディレクトリの取得の節を加えた前提合意版 9 の最終仕様が承認されました。4.10.2 に着手します |
| 2026-12-14 12:33 | 長い TMP の対策の実装 | `crt/temp_dir_windows.c` で、TMP (なければ TEMP) の完全なパスが末尾の区切りを含めて 262 文字以上なら OS の関数を呼ばずにその値を返すようにしました。短い場合はヒープを確保しません。`path.h`、`stdio.h`、`api-cheatsheet.md` の説明と、tempDirTest の Windows のテスト 5 件を加えました。Windows での確認を c-mod-sub-win に依頼します |
| 2026-12-14 12:40 | 長い TMP の対策の Windows での確認 | c-mod-sub-win で、cplat の make と、tempDirTest (追加の 5 件を含む 14 件)、tempFileTest、stdioTempTest、pathTest、elevatedProcessTest、consoleTest が成功しました。実機で、TMP が 260、261、262、300 文字、TEMP だけが 300 文字、末尾に区切りのある 262 文字の 6 つの条件で、`cplat_path_get_temp_dir()` と `cplat_fopen_temp()` が戻り、期待どおりのパスを返しました。CI 49206141673 を待ちます |
| 2026-12-14 17:03 | CI 49206141673 の成功 | 長い TMP の対策を含む CI 49206141673 は全ジョブが成功し、注釈と警告のアーティファクトはありませんでした。4.10.3 を完了にしました。段階 10 は porter の行 (4.10.4) が残るため、段階 8 (porter の送受信トレースの案件の後) を待ちます |
| 2026-12-21 19:07 | 段階 11 の不具合の検出と修正の着手 | 継続案件 261220-lab-vm-verification の G2 で、検証機 (LongPathsEnabled=0) の `cplat_file_get_path_id()` と `cplat_path_is_same_file()` が約 250 文字以上の絶対パスで ERROR_PATH_NOT_FOUND になった (LongPathsEnabled=1 では成功)。2 関数が拡張パスの接頭辞を付けない `cplat_internal_full_path_from_utf8()` を使っていたため。最終仕様の「長いパスの扱い」に反するため、この案件として `cplat_internal_native_path_from_utf8()` に直し、Windows の単体テストの追加を agy に依頼した。FAT 系、ReFS、昇格、LongPathsEnabled=0 の単体テストと BL-024 の比較は成功 (詳細は G2 の完了後に「反映と検証の記録」へ記録する) |
| 2026-12-21 19:44 | 段階 11 の確認と修正の確認 | 検証機での確認の表の 6 行を確かめた (Process Monitor は不要)。識別子の 2 関数の修正は、ホストの単体テストと検証機の再確認で成功した。結果は「反映と検証の記録」の段階 11 に記録した。修正を含む CI が残る |
| 2026-12-22 10:53 | 段階 11 の完了 | 識別子の 2 関数の修正を含む CI (実行 50904315865) が成功し、段階 11 を完了とした |
| 2026-12-24 19:08 | 段階 8 の着手の時期の変更 | porter の通信記録の案件の Q-148 の回答 (A) により、その案件の完了を待たずに段階 8 を始める。テストの共通のヘッダーを変えると porter のテストの多くが作り直しになるため、通信記録の担当の、いまの確認が終わった時点で着手する |
| 2026-12-24 19:17 | 段階 8 の着手 | porter の通信記録の案件の、理由の 1 バイトの実装が `main` に入ったため、段階 8 (porter-test、テストの補助、結合テスト) を Opus 5.6 medium に依頼した |
| 2026-12-24 22:06 | 段階 8 の実装 | porter-test の受信データの保存と、設定ファイルを作るテストの補助を、長いパスを扱える処理に変えた (porter 7f34683)。保存に失敗した場合は、原因を表示する。長い一時ディレクトリでの保存、表示、削除と、一時ディレクトリがない場合の結合テストを加えた。Linux の 4 ディレクトリの 165 件が成功し、処理を外す 8 通りの確認で、すべて対応するテストが失敗した。同じ種類の直し漏れ (`porterSendRecvTest.cc` の一時ファイル) と、テストが残すファイルの後始末を続けて直す。`libporter` の、通信記録の専用ファイルのパスの長さの上限は、通信記録の案件で直す。Windows は CI で確かめる |
| 2026-12-24 22:18 | 段階 8 の直し漏れの修正 | `porterSendRecvTest.cc` と `porterTestOutputTracerTest.cc` などの一時ファイルを、長いパスを扱える処理に変え、受信したデータの保存先のファイルを試験の終わりに消すようにした (porter 1c9021f)。Linux の 2 ディレクトリの 156 件が成功し、一時ディレクトリに porter の試験のファイルが残らないことを確かめた。`app/porter/test` から、`GetTempPathA`、`GetTempFileNameA`、`mkstemp`、`/tmp` の固定はなくなった。名前や拡張子を決めている 4 か所は、標準ライブラリの一時ディレクトリの関数のまま残した |
| 2026-12-25 03:38 | porter の行の確認 | cmk-lab3 (`LongPathsEnabled` は 0) で、`TMP` が 246、260、261、262、400、1,000 文字のときの porter-test の受信と保存、保存先の表示、書き込みに失敗した後の削除、原因の表示を確かめ、すべて合格した。`TMP` に一時ファイルは増えなかった。`porterSendRecvTest` は 85 件のうち 1 件が失敗した。原因は長いパスではなく、`cplat_rename()` が、開かれているファイルを置き換えられないことで、短いパスでも起きる。通信記録の案件 (`app/porter` の `261212-porter-packet-trace`) で直す |
| 2026-12-25 04:37 | 段階 8 の Windows での確認 | CI 51611405989 (ルート 3fe492a9、porter 798b2f8、cplat a16d4ae3) が成功した。porter は Linux 3 種で各 2,332 件、Windows で 2,190 件、cplat は Linux で各 3,233 件、Windows で 3,195 件で、失敗は 0 件。警告のまとめはなく、注釈は既知の 1 件 (文書の発行物の大きさ) だけだった。 |
| 2026-12-25 04:43 | 知見の反映と決定の照合 | 最終仕様の反映の計画、簡易 ADR の 15 件の決定、受入条件、残課題を、ソースと文書に照合した (Sonnet 5.6 Medium に委譲)。決定とソースの食い違いはなかった。反映漏れのうち、`trace.md` の FAT 系での世代の更新、`prerequisites.md` の長いパスの設定、`path.h` の返すパスの形を加えた。`crt.md` のファイルの識別子と SYSTEM の一時ディレクトリ、`api-cheatsheet.md` の識別子の比較は、`cplat_rename()` の修正の後に加える。最終仕様の、改名した公開マクロの名前と、確定済みの U-4 の記載を直した。前回の porter の行の失敗が CI 51611405989 に出なかったのは、失敗したテストを加えたコミット (porter b046547) が、その CI の版に含まれないためである |
| 2026-12-25 04:56 | 知見の反映の完了と、残課題の整理 | 残っていた `crt.md` (ファイルの識別子の制約、長い `TMP` の扱い) と `api-cheatsheet.md` (`cplat_file_id`) を加えた (cplat 4730cb70)。cmk-lab3 で、`cplat_rename()` の修正の後に `porterSendRecvTest` の 85 件が成功し、porter の行の確認を終えた。簡易 ADR の決定はソースと一致していた。残課題は 1 件。対策元の 8 件の状態を「対応済み」にした。残りは、成果物の承認だけ |
| 2026-12-26 15:31 | 成果物の承認 (第 3 ゲート) | ユーザーが対話で「成果を承認します。」と回答し、24 件をまとめて承認した。案件を完了とした |

## 反映と検証の記録

### 段階 0: 実機の確認 (c-mod-sub-win、2026-12-13)

環境: Windows 11 Pro for Workstations 26H2 (ビルド 10.0.26300.10253)、`LongPathsEnabled` は 1、MSVC 14.50、`longPathAware` を宣言しないプロセス。

Table: 段階 0 の結果

| 番号 | 結果 | 実装と文書への扱い |
| --- | --- | --- |
| V-1 | CRT のワイド文字の 7 関数は、`\\?\` 付きのパス (短いものと 323 から 329 文字) をすべて受け付けました | Win32 の API への置き換えは不要です |
| V-2 | `GetFullPathNameW()` は、長いパスを宣言していないプロセスでも 260 文字以上の結果を返しました。末尾のドットと空白を削り、`..` を畳み (ルートと共有名より上には出ない)、`/` を `\` に置き換えます。`\\?\` と `//?/` で始まる入力も正規化し、`//?/` は `\\?\` に変えます | 共通の変換の手順 2 (拡張パスは `GetFullPathNameW()` に渡さない) と手順 3 は、最終仕様のまま実装します |
| V-3 | この機械には FAT 系のボリュームがありません | 検証機での確認に含めます |
| V-4 | 248 から 259 文字のディレクトリの作成は、接頭辞なしで失敗し (エラー 206)、接頭辞付きで成功しました。247 文字以下は接頭辞なしで成功しました。260 文字以上ではエラーが 3 に変わります。`_wmkdir` はどちらの失敗も `ENOENT` に写します | しきい値 248 文字の根拠として、コードのコメントに残します |
| V-5 | 313 文字のディレクトリで、`CreateProcessW` の作業ディレクトリの指定 (エラー 267) と `SetCurrentDirectoryW` (エラー 206) は、接頭辞を付けても失敗しました。`LoadLibraryExW` は接頭辞なしでも成功しました (データ ファイルとしての読み込みだけ、接頭辞なしで失敗) | 最終仕様の規則どおり、作業ディレクトリの指定と変更を、長いパスで使えない制約として文書に記載します。`LoadLibraryExW` の結果は段階 9 の調査の材料にします |
| V-6 | `ShellExecuteExW` の引数は、実行ファイルのパスを含めて 32767 文字 (終端を含む) まで渡せました。`ShellExecuteExW` に独自の上限はありませんでした | 昇格プロセスの報告先のパスの実際の上限として、文書に記載します |

### 段階 1: マニフェストとパスの長さの上限の検査 (2026-12-13)

- Linux: `bin_test` の 27 件が成功。`check_windows_path_budget.py` は最大長 143 文字で、通るルートの長さの上限は 115 文字 (保証は 100 文字)。`app/calc` の make が成功し、内容のある `.warn` はなし。
- Windows (c-mod-sub-win): `bin_test` の 27 件が成功 (1 件は Linux 専用でスキップ。pytest がないため unittest で実行)。`app/calc` の make と make test (50 件) が成功し、`.warn` はなし。`calc.exe` から取り出したマニフェストに `activeCodePage` と `longPathAware` の両方があることを確認。`WIN32_MANIFEST=utf8` は意図したエラーで止まることを確認。
- `mt.exe`: `-outputresource` の単独の指定で既存のマニフェストが置き換わり、`-manifest` に元と追加分を合わせると結合できることを確認。321 文字のパスの実行ファイルへの埋め込みは、`\\?\` を付けてもエラー `c101008d` で失敗し、取り出しと長いパスのマニフェストの読み込みは成功。文書の記載をこの結果に合わせて改めました。

### 段階 9: マニフェストを埋め込んだ DLL の起動の制約 (2026-12-13)

- 原因 (c-mod-sub-win): マニフェストを埋め込んだ DLL の完全なパスが 251 文字以上で、実行ファイルを接頭辞 (`\\?\`) なしのパスで起動すると、SxS のアクティベーション コンテキストの作成で 0xC0000106 になります。マニフェストを埋め込んだ DLL が 1 つでもあれば失敗し、cplat に固有ではありません。
- Linux: framework/makefw の `bin_test` の 109 件が成功 (2 件は環境の条件で省略)。実際のリンクの引数で、EXE にだけ `/MANIFEST:EMBED` が付くことを確かめるテストを加え、修正の前に失敗することを確認。
- Windows (c-mod-sub-win): makefw のテスト 111 件が成功 (13 件は Linux 専用で省略)。作り直した libcplat、libcplat_ipc、libcplat_eventlog_messages、libcjson_app、libzlib_app の DLL に RT_MANIFEST がなく、EXE には `longPathAware` と `activeCodePage` を含む RT_MANIFEST があることを確認。新しい DLL の組を 306 文字以上のパスに置き、接頭辞なしと `\\?\` 付きの両方で子が exit=0 になることを確認。runtime のテスト 232 件が成功し、内容のある `.warn` はなし。

### 段階 10: Windows の一般ユーザーの環境での確認 (c-mod-sub-win、2026-12-14)

- 環境: Windows 10.0.26300、`LongPathsEnabled=1`、一般ユーザー。ルート 533e8030、app/cplat b231d0d4。
- CI: 49163919144 (ルート a2fc9766) は全ジョブが成功し、警告の成果物と注釈はありません。
- 単体テスト: cplat の 20 ディレクトリ (crt の nativePathTest、pathTest、fileTest、sysStatTest、unistdTest、fcntlTest、fileTimestampTest、stdioTest、stdioTempTest、tempFileTest、tempDirTest、pathIdentityTest、fileIdTest、win32 の fileApiTest、runtime の elevatedProcessTest、shutdownTest、trace の traceFileTest、tracerTest、cmd の compress-cliTest、integration の traceFileIntegrationTest) の make と make test が成功しました。内容のある `.warn` はありません。
- 共通の変換、長いパスの操作、同一ファイルの判定、ファイルの識別子、cplat の製品コードの全体: 単体テストと、247 文字から 330 文字のパスでの実機の操作で確かめました。
- 昇格プロセスの報告先、内部の後始末の段: 単体テストで確かめました。実際の昇格は検証機の項目です。
- マニフェスト: 実行ファイルに `longPathAware` と `activeCodePage` が残り、`libcplat.dll` にマニフェストがないこと、`WIN32_MANIFEST = utf8` で make が止まることを確かめました。
- パスの長さの上限の検査: `obj/` の配下の最長の相対パスは 142 文字で、`check_windows_path_budget.py` の見積もりの最大 150 文字以下です。
- 一時ファイル: TMP が 200 文字から 260 文字では、`cplat_fopen_temp()` と `cplat_path_get_temp_dir()` が成功し、返したパスを `cplat_fopen()`、`cplat_rename()`、`cplat_remove()` に渡せました。TMP が 261 文字以上では、長いパスを宣言したプロセスで `GetTempPath2W()` と `GetTempPathW()` が戻りません ([Q-044](261213-windows-long-path-cplat-discussion.md#q-044-長い-tmp-で一時ディレクトリの取得が戻らない問題への対策))。
- そのほかの気付き: `app/cplat/prod/cbin` の `libcplat.dll` が古いまま (2026-12-10) 残り、その場で起動した `compress-cli.exe` が古い DLL を読みました。makefw に `cbin` へ DLL を置く規則はなく、c-mod-sub-win の作業ツリーに残った古い生成物です。
- 一時ファイル (対策の後、2026-12-14): TMP が 261 文字以上でも、`cplat_path_get_temp_dir()` と `cplat_fopen_temp()` が戻り、TMP (または TEMP) の値を返すことを確かめました (app/cplat a86b2f7e、LADR-015)。

### 段階 11: 検証機での確認 (継続案件 261220-lab-vm-verification の G2、2026-12-21)

- **検証機と条件**: Windows 11 Enterprise LTSC の評価版の検証機 2 台 (UNC の共有は、検証機自身と、もう 1 台)。Windows 側のセッションが管理者として行いました。`LongPathsEnabled` は既定の 0 で、確認の項目ごとに 1 へ切り替え (再起動なし)、終了時に 0 へ戻しました。
- **FAT 系と ReFS**: FAT32、exFAT、FAT の VHD のボリュームでは、`FileIdInfo` の照会がファイルとディレクトリの両方で GLE=87 (ERROR_INVALID_PARAMETER) を返しました。切り替えの経路 (`GetFileInformationByHandle`) で、3 つの関数が識別子 (上位 8 バイトは 0) を返し、同一と別の実体を正しく判定しました。ReFS (5 GB) では、`FileIdInfo` が上位のバイトも 0 でない 128 ビットの識別子を返し、同一と別の実体を正しく判定しました。NTFS も同じく成功しました。
- **不具合と修正**: `LongPathsEnabled` が 0 のとき、`cplat_file_get_path_id()` と `cplat_path_is_same_file()` が、約 250 文字以上の絶対パス (ローカル、検証機自身の共有、もう 1 台の共有) で ERROR_PATH_NOT_FOUND になりました。1 では成功しました。2 関数だけが、接頭辞を付けない `cplat_internal_full_path_from_utf8()` で変換していたためです。`cplat_internal_native_path_from_utf8()` に替え、しきい値の前後と UNC で `CreateFileW()` が受け取るパスを確かめる Windows の単体テスト 6 件を加えました (app/cplat 4629d375)。Windows のホストで fileTest 13 件と pathIdentityTest 23 件が成功し、内容のある `.warn` はありません。検証機で、修正前に失敗したローカル (296 と 390 文字)、検証機自身の共有 (300 と 441 文字)、もう 1 台の共有 (306 と 400 文字) の照会が成功し、改名の前後で識別子が一致しました。`cplat_path_is_same_file()` の長いパスは、ホストの単体テストで確かめました (検証機の探査は短いパスだけ)。
- **`LongPathsEnabled` の 0 と 1**: 長いパスの単体テストの 20 ディレクトリ (505 件) が、どちらの値でもすべて成功しました。修正後の識別子の 2 関数の結果は、値によらず同じでした。
- **BL-024 の比較の実験**: 短い場所では、どちらの値でもすべての起動が成功しました。300 文字の場所では、`\\?\` を付けた起動はどちらの値でも成功しました。接頭辞なしの起動は、0 では失敗 (CreateProcessW の GLE=2 または 3) し、1 では成功しました。ただし、マニフェストを埋め込んだ試験用の DLL を実行ファイルと同じ長い場所に置いた 2 件は、1 でも 0xC0000106 で終わりました。段階 9 で確かめた制約 (マニフェストを埋め込んだ DLL の完全なパスが 251 文字以上) のとおりで、cplat の DLL にはマニフェストを埋め込んでいません。アプリ名を NULL にした起動は、1 では GLE=206 で失敗しました。
- **昇格**: `LongPathsEnabled` が 0 で、短い TMP (15 文字) と長い TMP (323 文字、日本語を含む) のどちらでも、管理者へ昇格した子との結果の往復が成功しました (戻り値 0、終了コード 7、子の昇格を確認)。一時ファイルは残りませんでした。往復の間だけ UAC の確認の設定を 0 にし、5 に戻しました。
- **Process Monitor**: BL-024 の調査が一般ユーザーの手段で到達点に届いたため、使っていません。
- **後片付け**: 共有、一時的な受信の許可、試験用のボリュームを消し、2 台を基準のチェックポイントへ戻しました。
- **CI**: 修正を含む CI (実行 50904315865) が、Windows と Linux のすべてのジョブで成功し、警告のまとめに指摘はありませんでした。
