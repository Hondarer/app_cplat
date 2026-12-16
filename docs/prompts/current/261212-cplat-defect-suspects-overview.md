<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-13 23:26:26 JST
最終更新エージェント: claude code (Opus 5.5、セッション c-mod-main-wsl)
稼働 OS: Linux (WSL)
上流文書: 推進計画 `../../../../general/docs/prompts/current/261211-remaining-backlog-plan-overview.md` (案件 P03)。対策元の残課題一覧 `261204-managed-system-backlog.md` の BL-001 と BL-002、`261205-service-dispatcher-testfw-mock-backlog.md` の BL-001、`../../../../process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` の BL-012、BL-019、BL-021。削除されている場合があります。
下流文書: `261212-cplat-defect-suspects-discussion.md` (検討用 Markdown)、`261212-cplat-defect-suspects-lightadr.md` (簡易 ADR)、`261212-cplat-defect-suspects-design.md` (最終仕様)、`261212-cplat-defect-suspects-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。同一セッション内で会話の文脈が要約 (コンパクション) された後や、長い中断の後に作業を続ける場合も再開として扱います。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS と実態を照合したうえで、`← **CURRENT**` の項目から再開します。`← **CURRENT**` の項目は処理が中止された項目である場合があります。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。
-->

# 261212 cplat の欠陥の疑いと小さな修正 全体管理

ファイル名: `261212-cplat-defect-suspects-overview.md`

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261212-cplat-defect-suspects-discussion.md`) に、決定事項は簡易 ADR (`261212-cplat-defect-suspects-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: 261212-cplat-defect-suspects

検討用 Markdown の版: 5

状態: 完了 (2026-12-13 23:26 に成果物の承認を受領)

## 作業 WBS と進捗管理

推進計画 (261211-remaining-backlog-plan) の案件 P03 です。小項目 (末端項目) 1 件ごとに、着手直前 (🔁️ への更新と `← **CURRENT**` の付け替え) と完了直後 (✅ への更新と親項目の状態の再判定) に、この文書を更新します。調査と実装は codex (`gpt-6.3-astra`) に委ね、この文書、検討用 Markdown、簡易 ADR、最終仕様、対策元の残課題一覧は、まとめ役 (WSL の Claude Code) だけが更新します。Windows での確認は c-mod-sub-win に依頼します。

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (agy の Claude Sonnet の `high` による読み取りだけの調査。対策元 6 件の状態を「検討中」へ更新)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261212-cplat-defect-suspects-discussion.md#q-001-windows-の引数の引用の直し方) から [Q-012](261212-cplat-defect-suspects-discussion.md#q-012-ipc-の実機検証手順の個別-app-への参照)) の作成
    - ✅ 1.3. Q&A ターンごとのユーザー回答の受付と記録 (版 1 の 12 件を記録)
    - ✅ 1.4. 回答に基づく前提・制約の検証、簡易 ADR への決定事項の反映、作業 WBS の見直し (Q-001 から Q-022 を解決済み。`extern "C"` の統一は新しい案件へ、LADR-003)
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認 (Q-001 から Q-022 はすべて解決済み、観点はすべて確認済み)
    - ✅ 2.2. 方針・前提条件の合意確定 (検討用 Markdown の版 4 を合意版とする)
- ✅ 3. 最終仕様の作成と承認の受付
    - ✅ 3.1. `261212-cplat-defect-suspects-design.md` の作成 (対策元の残課題一覧に確定方針を反映)
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート)。2026-12-12 にユーザーが承認
- ✅ 4. 承認された最終仕様に従った作業の実施 (対象ファイルは最終仕様で確定)
    - ✅ 4.1. 実装とテストの追加: 引数の引用、シグナル ハンドラー、IPC の条件、`win32.h` (kiro-cli の `claude-opus-5.5`)。シグナル ハンドラーは専用スレッド、eventfd、`pthread_atfork` の子での印と eventfd の閉鎖、登録し直した時点の作り直しで実装。shutdownTest は 27 件 (3 件追加) が 3 回の繰り返しで毎回成功
    - ✅ 4.2. process-orchestration-sample の `ws2_32` の削除と、`ipc-manual-verification.md` の参照の削除 (kiro-cli。Linux の make と make test は成功、68 件)
    - ✅ 4.3. WSL での確認 (cplat の make、shutdownTest 27 件、processTest 78 件、serviceTest、tracerTest、consoleTest、argparserTest、exportTest、shutdown を使う cmd のテストがすべて成功。内容のある `.warn` なし)
    - ✅ 4.7. mock_cplat の登録の順序の修正 (ユーザーの指示で追加。`test/libsrc/mock_cplat/mock_cplat.cc` のコンストラクターの登録を ON_CALL の後へ移した。mock_cplat の make が成功し、ipcClientTest 26 件、ipcServerTest 50 件が成功。Windows でも取り込み後に mock_cplat の make と ipcClientTest 23 件が成功)
    - ✅ 4.4. Windows での確認 (c-mod-sub-win)。5 節は MSVC で成功 (processTest 63 件、serviceApiTest 11 件、fileApiTest 18 件、exportTest 2 件、ipcServerTest 50 件、Windows のトランスポートのテスト 26 件、process-orchestration-sample 34 件)。シグナル ハンドラーの分も成功 (shutdownTest 21 件、processTest 63 件、serviceTest 21 件)。内容のある `.warn` なし。4.7 の mock_cplat の 1 行の移動は、コミット後の取り込みの確認で Windows のビルドを確かめる
    - ✅ 4.5. 正本文書への反映の確認 (`shutdown.h`、`prerequisites.md`) と、対策元の残課題一覧の状態の更新。`shutdown.h`、`prerequisites.md`、ソースの `see:` を確認。対策元の 6 件を対策済みに更新
    - ✅ 4.6. 簡易 ADR の最終確認と、残課題一覧の再構築と整理。LADR-001 から LADR-008 を確認。残課題一覧 (BL-001 から BL-004) を雛形の形式にそろえて整理済みにした
    - ✅ 4.8. CI (48951989050 の ol9 と ol10) で失敗した processTest の `managed_run_sync_returns_canceled_while_parent_termination_is_pending` の原因の調査と修正 (全件を 1 プロセスで流すと手元でも必ず失敗し、単独では成功する。原因は、fork した子で終了処理を登録せずに中継の対象の同期の実行を呼んだとき、`cplat_internal_shutdown_relay_begin()` が専用のスレッドを作り直さないこと。`relay_begin` で専用のスレッドを作り直すよう修正し、shutdownTest に fork した子のテストを追加。Linux で processTest 78 件 (1 プロセス)、shutdownTest 56 件 x3、serviceTest 21 件が成功。Windows は変更が Linux の節だけのため CI で確認)
    - ✅ 4.9. CI 48973838464 (ol9) で失敗した processTest の `managed_run_sync_relays_shutdown_request_and_parent_continues` の修正 (終了要求コールバックは専用のスレッドで呼ばれ、中継で子が終わって同期の実行が戻る時点との順序が決まらない。テストの子で、コールバックが呼ばれるまで最大 5 秒待ってから結果を書くよう直した。Linux で processTest 78 件を 1 プロセスで 3 回、対象の 2 件を 30 回流してすべて成功)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート。推進計画の方針で、全案件の完了時にまとめて提示)

## 対象と参照資料

対象成果物: 対策元の 6 件の残課題 (下表) の対策。変更するリポジトリは、推進計画のとおり `app/cplat` とルート (`app/process-orchestration-sample`) です。

Table: 対象の残課題

| 対策元 | 課題 | 題名 |
| --- | --- | --- |
| `261204-managed-system-backlog.md` | BL-001 | Windows の引数の引用でバックスラッシュが不足する疑い |
| `261204-managed-system-backlog.md` | BL-002 | Linux の終了処理のシグナル ハンドラーが排他ロックを取る |
| `261205-service-dispatcher-testfw-mock-backlog.md` | BL-001 | `win32.h` の `extern "C"` のガードの欠落 |
| process-orchestration-sample の `261205-process-orchestration-sample-backlog-phase3-backlog.md` | BL-012 | 事前の条件で値が常に決まる製品のソースの条件 |
| 同上 | BL-019 | makepart.mk に残る Windows の `LIBS += ws2_32` |
| 同上 | BL-021 | cplat の IPC の実機検証手順から個別 app への参照の解消 |

参照資料: 推進計画の最終仕様 (`../../../../general/docs/prompts/current/261211-remaining-backlog-plan-design.md`) の P03 の行、コーディング規範 (`app/general/docs/coding-guideline.md`)。

書き込み可能な検討文書: この文書、`261212-cplat-defect-suspects-discussion.md`、`261212-cplat-defect-suspects-lightadr.md`、`261212-cplat-defect-suspects-backlog.md`。

## 観点別の確認

| 観点 | 状態 | 根拠 |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 6 件の直し方を Q-001 から Q-013 で確定 (LADR-002 から LADR-007) |
| 範囲・境界 | 確認済み | BL-002 は通常の終了の経路と errno を含める (Q-003)。`extern "C"` の全体の統一は新しい案件へ分離し、この案件は `win32.h` だけ (Q-014)。test/makepart.mk は削除 (Q-011) |
| 入力・根拠 | 確認済み | 着手前の調査 (agy の Sonnet) と、`extern "C"` の範囲の調査 (kiro-cli) で、ファイルと行を確かめた |
| 整合性・依存関係 | 確認済み | 表明は `static_assert` に限り規範の assert の禁止と整合 (Q-006)。cplat の文書は他の app を参照しない (Q-012)。引数の引用は Windows の標準的な手順に合わせる (Q-013) |
| 実現性・例外 | 確認済み | コールバックの実行の時期とスレッドの変更を受け入れる (Q-004)。ws2_32 の削除でリンクが失敗した場合はファイル単位で戻す (Q-010 の Context) |
| 受入条件・検証 | 確認済み | 局所の make と make test。Windows の確認は c-mod-sub-win (Q-005、Q-010、Q-013 の Context)。最終仕様の「確認の方法」に集約 |

## 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261212-cplat-defect-suspects-discussion.md#q-001-windows-の引数の引用の直し方) | Windows の引数の引用の直し方 | 回答済み (意図不明、Q-013 で解決) | managed-system BL-001 | - |
| [Q-002](261212-cplat-defect-suspects-discussion.md#q-002-linux-の終了のシグナル-ハンドラーの直し方) | Linux の終了のシグナル ハンドラーの直し方 | 解決済み | managed-system BL-002 | LADR-002 |
| [Q-003](261212-cplat-defect-suspects-discussion.md#q-003-シグナル-ハンドラーの修正の範囲) | シグナル ハンドラーの修正の範囲 | 解決済み | Q-002 | LADR-002 |
| [Q-004](261212-cplat-defect-suspects-discussion.md#q-004-終了のコールバックの実行の時期の変更) | 終了のコールバックの実行の時期の変更 | 解決済み | Q-002 | LADR-002 |
| [Q-005](261212-cplat-defect-suspects-discussion.md#q-005-win32h-の-extern-c-の範囲) | win32.h の extern "C" の範囲 | 解決済み | service-dispatcher BL-001 | LADR-003 |
| [Q-006](261212-cplat-defect-suspects-discussion.md#q-006-値が常に決まる条件の表明の手段) | 値が常に決まる条件の表明の手段 | 解決済み | phase3 BL-012 | LADR-004 |
| [Q-007](261212-cplat-defect-suspects-discussion.md#q-007-値が常に決まる条件の削除) | 値が常に決まる条件の削除 | 解決済み | Q-006 | LADR-004 |
| [Q-008](261212-cplat-defect-suspects-discussion.md#q-008-ewouldblock-の比較の扱い) | EWOULDBLOCK の比較の扱い | 解決済み | Q-006 | LADR-004 |
| [Q-009](261212-cplat-defect-suspects-discussion.md#q-009-値が常に決まる条件の維持と理由のコメント) | 値が常に決まる条件の維持と理由のコメント | 解決済み | Q-006 | LADR-004 |
| [Q-010](261212-cplat-defect-suspects-discussion.md#q-010-ws2_32-の指定の削除) | ws2_32 の指定の削除 | 解決済み | phase3 BL-019 | LADR-005 |
| [Q-011](261212-cplat-defect-suspects-discussion.md#q-011-ws2_32-を除いた後の-testmakepartmk-の扱い) | ws2_32 を除いた後の test/makepart.mk の扱い | 解決済み | Q-010 | LADR-005 |
| [Q-012](261212-cplat-defect-suspects-discussion.md#q-012-ipc-の実機検証手順の個別-app-への参照) | IPC の実機検証手順の個別 app への参照 | 解決済み | phase3 BL-021 | LADR-006 |
| [Q-013](261212-cplat-defect-suspects-discussion.md#q-013-windows-の引数の引用の直し方-再質問) | Windows の引数の引用の直し方 (再質問) | 解決済み | Q-001 | LADR-007 |
| [Q-014](261212-cplat-defect-suspects-discussion.md#q-014-extern-c-の統一を行う場所) | `extern "C"` の統一を行う場所 | 解決済み | Q-005 | LADR-003 |
| [Q-015](261212-cplat-defect-suspects-discussion.md#q-015-extern-c-で囲む宣言の種類) | `extern "C"` で囲む宣言の種類 | 解決済み | Q-005、Q-016、Q-017 | LADR-003 |
| [Q-016](261212-cplat-defect-suspects-discussion.md#q-016-関数ポインターの型の定義の置き場所) | 関数ポインターの型の定義の置き場所 | 解決済み | Q-015 | LADR-003 |
| [Q-017](261212-cplat-defect-suspects-discussion.md#q-017-static-inline-の関数の定義の置き場所) | `static inline` の関数の定義の置き場所 | 解決済み | Q-015 | LADR-003 |
| [Q-018](261212-cplat-defect-suspects-discussion.md#q-018-1-つのヘッダーの-extern-c-のブロックの数) | 1 つのヘッダーの `extern "C"` のブロックの数 | 解決済み | Q-015 | LADR-003 |
| [Q-019](261212-cplat-defect-suspects-discussion.md#q-019-extern-c-がないヘッダーの扱い) | `extern "C"` がないヘッダーの扱い | 解決済み | Q-005、Q-014 | LADR-003 |
| [Q-020](261212-cplat-defect-suspects-discussion.md#q-020-規範の対象外とするヘッダー) | 規範の対象外とするヘッダー | 解決済み | Q-015 | LADR-003 |
| [Q-021](261212-cplat-defect-suspects-discussion.md#q-021-生成器が作るヘッダーの扱い) | 生成器が作るヘッダーの扱い | 解決済み | Q-014 | LADR-003 |
| [Q-022](261212-cplat-defect-suspects-discussion.md#q-022-extern-c-の規則の機械的な検査) | `extern "C"` の規則の機械的な検査 | 解決済み | Q-014 | LADR-003 |
| [Q-023](261212-cplat-defect-suspects-discussion.md#q-023-fork-した子での専用スレッドの扱い) | fork した子での専用スレッドの扱い | 解決済み | Q-002、Q-004、Q-024 | LADR-002 |
| [Q-024](261212-cplat-defect-suspects-discussion.md#q-024-専用スレッドの方式のテストの同期の方法) | 専用スレッドの方式のテストの同期の方法 | 解決済み | Q-004、Q-023 | LADR-002 |

## 対象成果物と合意版

最終仕様: `261212-cplat-defect-suspects-design.md` (未作成)

## 経緯

- 2026-12-12 08:39: ユーザーの指示「P03 の開始と Windows の make doxy の確認を進めて」を受け、推進計画の案件 P03 を開始しました。この文書と検討用 Markdown を作成し、着手前の調査を codex (`gpt-6.3-astra`、`high`、読み取りだけ) に依頼しました。
- 2026-12-13 23:26: ユーザーの指示 (「P01,03,05,公開ヘッダーの Doxygen の棚卸し は承認。past に移せる案件は past に移動して。」、2026-12-13 23:26:26 JST に受領) で成果物が承認され、第 3 ゲートを通過しました。

## 反映と検証の記録

(作業の実施後に記入)

- 2026-12-12 08:43: codex が 5 時間の利用上限に達し、調査は報告なしで終わりました。ユーザーの指示 (修正量が少なければ agy の Sonnet) に従い、同じ指示を agy の `claude-sonnet-5-5-high` に依頼し直しました。
- 2026-12-12 08:56: 着手前の調査の報告 (agy) を受け取り、まとめ役が BL-001 と BL-002 の該当のコードを確かめました。検討用 Markdown に Q-001 から Q-012 を書きました (版 1)。
- 2026-12-12 09:37: Q-001 から Q-012 の回答 (09:35:42 保存) を検証しました。Q-002 から Q-012 は推奨の案で解決済み (LADR-002 から LADR-006)、Q-001 は意図不明のため再質問 (Q-013) にします。ユーザーの指示「処理の検討なので kiro-cli を使うと良い」に従い、Q-013 の下書き (変更前後のコードと入出力の例) を kiro-cli (`claude-opus-5.5`) に依頼しました。
- 2026-12-12 09:43: まとめ役が、回答の補足が選択肢と同じ行に書かれた場合を読み落としていたことに気付き、Q-001、Q-005、Q-010、Q-011、Q-012 の Assessment と LADR-003 を訂正しました。Q-005 の補足により、`extern "C"` の規則の規範への明記と、第一者管理のすべての公開ヘッダーの統一が範囲に加わりました。kiro-cli の下書きに、Q-001 の補足 (対称性と標準性の観点での A と B の比較) への答えを加え、Q-013 として追記しました (推奨は B、版 3)。
- 2026-12-12 09:52: Q-013 の回答 (09:47:59 保存、B) を検証し、解決済みにしました (LADR-007)。Q-005 の補足で広がった範囲の調査 (第一者管理のヘッダーの `extern "C"`) を kiro-cli (`claude-sonnet-5.5`) に依頼しました。
- 2026-12-12 10:05: kiro-cli (`claude-sonnet-5.5`) の調査 (第一者管理のヘッダー 342 本のうち `extern "C"` を持つ 226 本、関数以外も囲む 87 本、ガードのない 36 本、試算の差分約 4,000 行) を受領し、まとめ役が `testing-tutorial.md` と `threadRecvSlotTest.cc` の記述を確かめました。Q-005 の補足に応える追加の Q として Q-014 から Q-022 を追記しました (検討用 Markdown の版 4)。
- 2026-12-12 10:12: Q-014 から Q-022 の回答 (10:11:30 保存) を検証し、すべて解決済みにしました (LADR-003)。`extern "C"` の統一は、新しい案件として推進計画に加えます。第 1 ゲートの確認に着手しました。
- 2026-12-12 10:13: 第 1 ゲートを通過しました (未解決の Q なし、観点はすべて確認済み、合意版は検討用 Markdown の版 4)。最終仕様の作成に着手しました。
- 2026-12-12 10:13: 最終仕様を作成し、対策元の残課題一覧 3 本の 6 件を「対応中」にしました。第 2 ゲートの承認を求めます。
- 2026-12-12 10:16: ユーザーから「2 件とも承認。作業は kiro-cli に」との指示を受け、第 2 ゲートを通過しました。作業は kiro-cli に委ねます (LADR-001)。作業 WBS の 4 を詳細化し、4.1 を kiro-cli に依頼しました。
- 2026-12-12 11:02: kiro-cli の実装の結果を受領しました。6 節のうち 5 節を実装し、Linux のビルドとテストはすべて成功しました。シグナル ハンドラーは、fork の後の扱いが Q-004 の Context (`pthread_atfork` で作り直す) と既存の子プロセスの起動の経路で食い違うため、kiro-cli が着手前に止めました。まとめ役が `append_windows_quoted_arg` の差分を確かめ、Q-023 と Q-024 を追記しました (検討用 Markdown の版 5)。5 節の Windows での確認を c-mod-sub-win に依頼しました。範囲外の気付き 1 件を残課題一覧 (BL-001) に記録しました。
- 2026-12-12 11:04: Q-023 と Q-024 の回答 (11:03:52 保存、いずれも A) を検証し、解決済みにしました (LADR-002)。最終仕様のシグナル ハンドラーの節に、fork の後の扱いとテストの同期の方法を追記しました。承認済みの方針 (Q-002 から Q-004) の範囲を、ユーザーの回答に沿って具体化したもので、追加の承認は求めません。実装は、Doxygen の案件の cplat の修正の後に kiro-cli へ依頼します。
- 2026-12-12 11:54: c-mod-sub-win から、シグナル ハンドラー以外の 5 節の Windows での確認の結果 (すべて成功) を受領しました。
- 2026-12-12 14:00: Doxygen の案件の cplat の修正が終わったため、シグナル ハンドラーの実装を kiro-cli (`claude-opus-5.5`) に依頼しました。Windows での確認は、Doxygen の案件の修正と合わせたパッチ (`C:\Users\Public\c-mod-p03-dox-cplat.patch`) で c-mod-sub-win に依頼し直しました。
- 2026-12-12 15:07: kiro-cli からシグナル ハンドラーの実装の結果を受領しました (Linux の確認はすべて成功)。範囲外の気付き 2 件を残課題一覧 (BL-002、BL-003) に記録しました。シグナル ハンドラーは Linux だけの変更のため、Windows では shutdownTest のビルドとテストを、次の確認の依頼に含めます。
- 2026-12-12 15:37: c-mod-sub-win から、Doxygen の案件の修正と合わせたパッチでの Windows での確認の結果 (すべて成功。processTest 63 件、serviceApiTest 11 件、fileApiTest 18 件、process-orchestration-sample 34 件など) を受領しました。シグナル ハンドラーの分は、次の確認の依頼に含めます。
- 2026-12-12 15:43: シグナル ハンドラーの分の Windows での確認 (shutdownTest のビルドとテスト) を、`C:\Users\Public\c-mod-p03-dox-cplat-2.patch` で c-mod-sub-win に依頼しました。
- 2026-12-12 16:31: ユーザーの指示 (ipcClientTest の異常終了は原因が分かったならこの回次で修正) を受け、この案件に mock_cplat の登録の順序の修正を加えました (LADR-008、作業 WBS 4.7)。ほかの mock の順序はまとめ役が全数を確かめ、逆の順は mock_cplat だけでした。破棄側の同種の競合は残課題一覧の BL-004 に記録しました。推進計画の新しい案件の候補からは外します。
- 2026-12-12 16:38: c-mod-sub-win から最後の Windows での確認の結果 (すべて成功) を受領し、4.4 を完了にしました。
- 2026-12-12 17:22: 4.7 を完了にしました (WSL の確認は成功)。コミットと push に進みます。
- 2026-12-12 17:24: cplat b51dbc46 とルート debab1ca をコミットして push しました (CI 48951989050)。c-mod-sub-win に取り込み前の状態の報告を依頼しました。
- 2026-12-12 17:54: c-mod-sub-win が、パッチを外して push 済みのコミットを fast-forward で取り込みました (ルート debab1ca、cplat b51dbc46)。mock_cplat の make と ipcClientTest 23 件が成功し、内容のある `.warn` はありません。
- 2026-12-12 19:55: 正本文書への反映を確認し、対策元の残課題一覧の 6 件 (`261204-managed-system-backlog.md` の BL-001 と BL-002、`261205-service-dispatcher-testfw-mock-backlog.md` の BL-001、process-orchestration-sample の BL-012、BL-019、BL-021) を対策済みにしました。残課題一覧を整理済みにし、4.5、4.6、4 を完了にしました。第 3 ゲートは、ほかの案件と合わせて最後にまとめて提示します。
- 2026-12-12 20:56: PC の再起動の後に CI を確認しました。48951989050 (debab1ca、P03 を含む) の ol9 と ol10 で、processTest の `managed_run_sync_returns_canceled_while_parent_termination_is_pending` が約 30 秒で失敗しました (子の出力が空)。手元でも processTest の全件を流すと必ず再現し、単独では成功します。P03 の終了のシグナル ハンドラーの変更 (fork した子の扱い) との関係が疑わしいため、作業 WBS に 4.8 を加え、原因の調査を Fable に依頼しました。
- 2026-12-12 21:02: Fable の調査の結果を受領しました。製品側の不具合です。fork した子で、登録せずに中継の対象の同期の実行を呼ぶと、通知の資源だけが作り直され、専用のスレッドが作り直されません。SIGTERM を受けた子は保留せずに終わり、子孫が孤児として残ります (30 秒は孤児の `sleep 30` がパイプを持ち続けたため)。`prerequisites.md` の表の「中継の対象の同期の実行が待機中なら保留」が fork した子で守られていませんでした。`relay_begin` で専用のスレッドを作り直す修正 (Fable の写しで processTest 全 78 件が成功) と、文書、shutdownTest のテストの追加を kiro-cli に依頼しました (LADR-002)。
- 2026-12-12 21:23: kiro-cli の修正を受領し、差分を確認しました。手元で processTest の全 78 件を 1 プロセスで流して成功を確かめ、作業 WBS 4.8 を完了にしました。
- 2026-12-12 21:24: 修正を push しました (cplat、ルート e6ecfa34)。CI 48973838464 で確認します。同じ不具合を含む 48962345697 (f1afc0ba) は、48973838464 が上位の内容を含むため取り消しました。
- 2026-12-13 01:26: CI 48973838464 は、ol8、ol10、Windows が成功し、ol9 だけが processTest の別の 1 件で失敗しました。前回の修正 (4.8) は CI でも確かめられました。失敗した 1 件は、P03 でコールバックを専用のスレッドで呼ぶようにしたことで生じたテストの前提の誤りで、テスト側を直しました (作業 WBS 4.9)。製品の契約 (コールバックは専用のスレッドで呼ぶ) は変えていません。
