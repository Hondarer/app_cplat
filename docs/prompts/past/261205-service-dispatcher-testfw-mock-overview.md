<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-09 06:26:23 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53QX58Mr98Ysb42caFt
稼働 OS: Linux (WSL)
上流文書: 対策元の残課題一覧 `261201-clock-time-types-followup-backlog.md` (BL-003)。削除されている場合があります。
下流文書: `261205-service-dispatcher-testfw-mock-discussion.md` (検討用 Markdown)、`261205-service-dispatcher-testfw-mock-lightadr.md` (簡易 ADR)、`261205-service-dispatcher-testfw-mock-design.md` (最終仕様)、`261205-service-dispatcher-testfw-mock-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS の `← **CURRENT**` の項目から再開します。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。`← **CURRENT**` の項目は処理が中止された項目である場合があり、どこまで進んでいたかは文書だけでは分かりません。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。`← **CURRENT**` がなく、作業 WBS がすべて完了 (✅) であれば、この案件の合意フローは完了しています。
-->

# 261205 サービス ディスパッチャーの mock 統一 全体管理

ファイル名: `261205-service-dispatcher-testfw-mock-overview.md`

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261205-service-dispatcher-testfw-mock-discussion.md`) に、決定事項は簡易 ADR (`261205-service-dispatcher-testfw-mock-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: 261205-service-dispatcher-testfw-mock

検討用 Markdown の版: 2

状態: 完了 (第 3 ゲートで成果物を承認。今回対策しなかった項目は残課題一覧に記載)

## 作業 WBS と進捗管理

小項目 (末端項目) 1 件ごとに、着手直前と完了直後にこの文書を更新します。決定事項は簡易 ADR に、見送り事項や範囲外の気付きは残課題一覧 (`261205-service-dispatcher-testfw-mock-backlog.md`) に記録します。対策元の残課題一覧 (`261201-clock-time-types-followup-backlog.md` の BL-003) の状態と経緯も、進行に応じて随時更新します。

項目 4 の作業対象は、現時点の見込みです。Q&A の回答に応じて見直します。

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (`serviceApiTest` の自前の fake、`service_api.c` の呼び出し、testfw の `mock_windows` の既存の mock の構成、案件 261204-managed-system の作業対象。対策元の BL-003 を「検討中」へ更新し、継続案件の開始を記録)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) と [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当)) の作成
    - ✅ 1.3. Q&A ターンごとのユーザー回答の受付と記録 (2026-12-05 11:55 に保存された回答を記録。全 Q が解決済み)
    - ✅ 1.4. 回答に基づく前提・制約の検証、簡易 ADR への決定事項の反映、WBS の見直し、対策元の残課題一覧への合意方針の反映 (LADR-001 と LADR-002 を記録。WBS の 4.3 と 4.6 を回答に合わせて具体化。対策元の BL-003 に合意した方針を追記)
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認 (全 2 問が解決済み。観点別の確認は 6 観点とも確認済み)
    - ✅ 2.2. 方針・前提条件の合意確定 (LADR-001 と LADR-002 が Q-001 と Q-002 の回答と一致することを確認。検討用 Markdown の合意版は 1)
- ✅ 3. 最終決定事項 (最終仕様) の作成と承認の受付
    - ✅ 3.1. `261205-service-dispatcher-testfw-mock-design.md` の作成 (対策元の BL-003 の状態を「対応中」へ更新)
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認 (受入条件 AC-01 から AC-10 が、LADR-001 と LADR-002 の決定と検証の手段に対応することを確認)
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート) (2026-12-07 08:25 にユーザーが対話で承認)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. testfw への mock の追加 (create-testfw-mock スキルに従う。`framework/testfw/include/mock_windows.h` の宣言、置換マクロ、real delegate、`MOCK_METHOD`、`framework/testfw/libsrc/mock_libc/mock_windows.cc` の既定の動作、新規の `framework/testfw/libsrc/mock_libc/mock_StartServiceCtrlDispatcherW.cc`) (2026-12-07 c-mod-win が実装。testfw sdm-wip 58e1cf0。統括がレビュー)
    - ✅ 4.2. cplat のテストの置き換え (`app/cplat/test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc` の自前の fake を、`Mock_windows` への `ON_CALL` と記録用の関数へ置き換え。`service_api_fake.h` の削除と、`makepart.mk` の `/FIservice_api_fake.h` の除去) (cplat sdm-wip a34df529。win32.h に extern "C" のガードがないため、隣の fileApiTest.cc と同じ形でテスト側で囲んだ。ガードの追加は残課題へ)
    - ✅ 4.3. 確認の追加 (W 版が `FALSE` と LastError を返した場合の伝播を確かめるテストを 1 件追加。複数の要素のテーブルの確認は加えない) (PreservesDispatcherFailure)
    - ✅ 4.4. 正本ドキュメントおよびコード コメントへの永続的知見の反映 (testfw の mock の文書に対象の関数の一覧がある場合の更新) (該当の文書なし)
    - ✅ 4.5. Linux の局所確認 (testfw の `mock_libc` と cplat のテストのビルドに影響がないこと、`.warn` の確認、clang-format、`text_style_jp.py --mode cpp`) (停止理由: 最終仕様のコミットの順序 (cplat と testfw は porter-test-diagnostics と test-tag-placement の後) を待つ。順番が来たら sdm-wip を main へ取り込み、確認のタグを新しい規則へ合わせてから確認する) (18:32 順番が来た (testfw は THS 1970b10 の後、cplat は TTP d5aa2b03 の後)。sdm-wip を main へ cherry-pick して確認する) (18:34 sdm-wip を main へ取り込み (testfw fcc83cb、cplat 2660abaa)。serviceApiTest.cc は test-tag-placement の移行と衝突したため sdm-wip の内容を採り、ON_CALL の 2 か所の [状態] を文の直前へ移して新しい規則に合わせた (text_style_jp の指摘 0)。Linux で mock_libc の make 成功、.warn なし、clang-format 違反なし、cplat の timeTest で回帰なし)
    - ✅ 4.6. Windows の局所検証 (push の前に、この案件の実装の後に、この案件だけの依頼として Windows 側のセッションへ依頼する ([Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期))。testfw の mock のライブラリの再ビルド、`serviceApiTest` と `serviceWindowsTest` の実行、警告 C4005 と未解決シンボルがないこと) (2026-12-07 c-mod-win で serviceApiTest 11 件、serviceWindowsTest 29 件が合格、警告なし。未確認: porter-test-diagnostics の S-15 の分割の後の serviceWindowsTest (2 本) での回帰の確認。main への取り込みの後に c-mod-win へ依頼する) (18:34 main での再確認 (serviceApiTest と、分割後の serviceWindowsTest) を c-mod-win に依頼) (19:09 c-mod-win が main (testfw fcc83cb、cplat 2660abaa) で再確認。serviceApiTest 11 件、serviceWindowsTest 29 件がすべて合格、スキップ 0、C4005 と未解決シンボルなし、内容のある .warn なし)
    - ✅ 4.7. 受入条件への適合確認 (19:10 AC-01〜AC-08 と AC-10 は合格 (AC-01、02、06 は grep と clang-format、text_style_jp で確認。AC-03、04、07、08 は c-mod-win の main での再確認。AC-05 は mock_libc の make と cplat の回帰。AC-10 は対策元の BL-003 を対応済みに更新)。AC-09 (CI) は CI の枠が空き次第) (AC-09 (CI) の待ち) (12:06 AC-09 合格: SDM を含む CI 47837139636 (06cf8cc2) で Windows のジョブが成功し、CI 47911256388 (281657a5) で Linux の 3 環境のジョブが成功した。警告のまとめに SDM による警告はない (47837139636 の ol10 の警告は ipcClientTest で、5445de4a で解消済み))
    - ✅ 4.8. 簡易 ADR の最終確認 (19:10 LADR-001、002 を確認。LADR-002 の決定 (Linux 側が実装) と異なり、実装を Windows 側のセッションが行ったことを経緯に記録し、第 3 ゲートで報告する)
    - ✅ 4.9. 残課題一覧の再構築と整理、対策元の BL-003 の最終状態の確定 (19:10 残課題一覧を整理済みにした (BL-001 win32.h の extern "C" のガードの欠落が残る)。対策元の BL-003 は対応済み)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (12:06 第 3 ゲートの一括提示を待つ) (06:26 一括提示を実施)
    - ✅ 5.2. 対話セッションにおける成果物の承認の受付 (06:26 ユーザーが対話で「承認」と回答)

## 対象と参照資料

対象成果物: `framework/testfw` の `mock_windows` (`include/mock_windows.h`、`libsrc/mock_libc/mock_windows.cc`、新規の `libsrc/mock_libc/mock_StartServiceCtrlDispatcherW.cc`) と、`app/cplat/test/src/libcplatTest/win32/serviceApiTest/` (`serviceApiTest.cc`、`service_api_fake.h`、`makepart.mk`)。製品のコード (`app/cplat/prod/`) は変えません。

今回の対象範囲: `app/cplat/docs/prompts/current/261201-clock-time-types-followup-backlog.md` の BL-003 (`serviceApiTest` の `StartServiceCtrlDispatcherW` が、testfw の mock でなく自前の fake のまま)。同じ残課題一覧の BL-001 (システム休止の実機確認) と BL-002 (性能の再測定) は対象外です。

書き込み可能な検討文書: この文書、検討用 Markdown (`261205-service-dispatcher-testfw-mock-discussion.md`)、簡易 ADR (`261205-service-dispatcher-testfw-mock-lightadr.md`)

参照資料と版: 検討の開始時はルート 6284ce14、cplat 797d22a3、testfw 7d70776 (2026-12-05 の作業ツリー)。最終仕様の事実は、ルート 5b6312c5、cplat 55a19892、testfw ccd54c1 の作業ツリーで確かめ直しました。手順は create-testfw-mock スキルと `framework/testfw/docs/how-to-mock.md` です。

対策元の「着手前の調査 (2026-12-03)」の確認事項のうち、「実装の基準版」は、質問にしません。`ChangeServiceConfig2W` を testfw の mock へ置き換えた変更 (cplat 09eb0cf0) と、その後の clang-format の適用 (cplat 4b966274) が、現在の main (cplat 797d22a3) に含まれていることを確認したためです。この案件は、着手時の main を基準にした独立した追加の変更とします。

着手の時期: この文書は、次のイテレーションに向けて先行して作成しました。実装の着手は、いまのイテレーション (案件 261205-makefw-windows-long-path と 261205-blank-line-migration) の完了後です。

自走の前提: 管理者権限、別のユーザー、サービスの登録、外部への送信は要りません。ただし、変更するコードは Windows 専用 (`_WIN32` と `PLATFORM_WINDOWS` の条件の中) で、Linux (WSL) ではコンパイルも実行もされません。Linux で確かめられるのは、Linux のビルドに影響がないことだけです。Windows/MSVC の局所検証は、Windows 側のセッションへの依頼、または CI (1 回に 3〜4 時間) で行います。担当と方法は [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当) で確認します。

並行する案件との書き込み先の関係:

- 進行中の案件 261204-managed-system (Windows 側のセッションが担当) の作業 WBS の項目 4 の対象は、`docs/functional-spec/runtime.md`、`prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c`、`test/include/mock_cplat.h`、`test/libsrc/mock_cplat/runtime/`、`test/src/libcplatTest/exportTest/exportTest.cc`、`test/src/libcplatTest/runtime/processTest/`、`docs/api-cheatsheet.md` です。この案件が変えるファイルとは重なりません。
- 案件 261204-managed-system の全体管理文書と検討用 Markdown には、testfw の `mock_windows` を変える記載はありません (2026-12-05 時点)。ただし、子プロセスの起動に使う OS の API の mock を testfw へ加えることになった場合は、同じ `include/mock_windows.h` と `libsrc/mock_libc/mock_windows.cc` を変えます。その場合は、testfw への書き込みとコミットを直列にします。
- どちらの案件も、testfw の mock のヘッダーを変えた後は、testfw の mock のライブラリを作り直してから cplat のテストをビルドします。同じ Windows の作業ツリーで並行して make を実行しないよう、Windows の検証の時期を統括が調整します。
- 案件 261205-porter-test-diagnostics で testfw のプロセス制御を変えることになった場合も、testfw のコミットの順序を統括が調整します (ファイルは重なりません)。

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 外部関数 (OS の API) の mock を testfw に統一し、将来 testfw に同じ関数の mock が加わったときの置換マクロの重なり (警告 C4005) を防ぎます (対策元の BL-003) |
| 範囲・境界 | 確認済み | [Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) の回答 B。置き換えと既存の 3 件の確認の維持に、`FALSE` と LastError の伝播の確認 1 件を加えます。複数の要素のテーブルの確認と、製品のコードは対象外です |
| 入力・根拠 | 確認済み | 2026-12-05 の作業ツリーで、自前の fake、製品の呼び出し、testfw の既存の mock の構成を確認しました (検討用 Markdown の [Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) の Context) |
| 整合性・依存関係 | 確認済み | 既存の `ChangeServiceConfig2W` と `SetServiceStatus` の mock と同じ構成 (呼び出し元の情報を渡す置換マクロ、`Mock_windows` への委譲、既定は real delegate) にします。案件 261204-managed-system とのファイルの重なりはありません |
| 実現性・例外 | 確認済み | [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当) の回答 B。Linux 側のエージェントが実装し、push の前に Windows 側のセッションへ局所検証を依頼します。依頼は、この案件の実装の後に、この案件だけの依頼として行います ([Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期) の回答 A) |
| 受入条件・検証 | 確認済み | [Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) と [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当) の回答から、確認の範囲と検証の手段 (Linux の局所確認、Windows 側のセッションへの依頼、CI) が決まりました。受入条件は最終仕様に記載します |

## 質問一覧

各 Q の本文は検討用 Markdown にあります。

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261205-service-dispatcher-testfw-mock-discussion.md#q-001-確認を追加する範囲) | 確認を追加する範囲 | 解決済み | なし | LADR-001 |
| [Q-002](261205-service-dispatcher-testfw-mock-discussion.md#q-002-実装と-windows-の検証の担当) | 実装と Windows の検証の担当 | 解決済み | Q-003 | LADR-002 |
| [Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期) | Windows 側のセッションへ依頼する時期 | 解決済み | Q-002 | LADR-002 |

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261205-service-dispatcher-testfw-mock-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 1 (2026-12-05 12:37 に残懸念なしを確認)

最終仕様 (design.md) の合意版 (第 2 ゲート): 未承認

更新予定の成果物 (詳細は最終仕様の「書き込み先のファイル」):

- testfw (サブモジュール `framework/testfw`): `include/mock_windows.h` (変更)、`libsrc/mock_libc/mock_windows.cc` (変更)、`libsrc/mock_libc/mock_StartServiceCtrlDispatcherW.cc` (新規)
- cplat (サブモジュール `app/cplat`): `test/src/libcplatTest/win32/serviceApiTest/serviceApiTest.cc` (変更)、同 `makepart.mk` (変更)、同 `service_api_fake.h` (削除)

受入条件 (最終仕様の AC-01 から AC-10 の要約):

- testfw の `mock_windows` に `StartServiceCtrlDispatcherW` の mock があり、既定の動作が real delegate であること (AC-01)
- 自前の fake、`service_api_fake.h`、`/FIservice_api_fake.h` が残っていないこと (AC-02)
- 既存の 3 件の確認が保たれ、`FALSE` と LastError の伝播の確認が 1 件加わっていること (AC-03、AC-04)
- Linux のビルドとテストに影響がなく、内容のある `.warn` がないこと。整形と表記の検査に指摘がないこと (AC-05、AC-06)
- Windows 側のセッションの局所検証で、警告 C4005 と未解決シンボルがなく、`serviceApiTest` と `serviceWindowsTest` が成功すること (AC-07、AC-08)
- CI の Linux と Windows のジョブが成功し、警告のまとめに新しい警告がないこと (AC-09)
- 対策元の BL-003 に対処の内容と確認の結果が記録されていること (AC-10)

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-05 08:30 | 案件の開始 | 次のイテレーションに向けて、統括の指示で全体管理文書と検討用 Markdown を先行して作成。実装の着手は、いまのイテレーションの完了後 |
| 2026-12-05 11:57 | ユーザーの回答の記録 | 全 2 問とも推奨案 (B)。全 Q を解決済みとして記録 |
| 2026-12-05 12:36 | 決定事項の記録と作業 WBS の見直し | 簡易 ADR (`261205-service-dispatcher-testfw-mock-lightadr.md`) に LADR-001 と LADR-002 を記録。作業 WBS の 4.3 と 4.6 を回答に合わせて具体化。対策元の BL-003 に合意した方針を追記 |
| 2026-12-05 12:37 | 第 1 ゲートの通過 | 全 2 問が解決済みで、6 観点とも確認済み。簡易 ADR の決定と回答の一致を確認し、最終仕様の作成に着手 (検討用 Markdown の合意版 1) |
| 2026-12-05 12:38 | 最終仕様の作成 | `261205-service-dispatcher-testfw-mock-design.md` を作成し、受入条件と整合性を確認。対策元の BL-003 を「対応中」へ更新。第 2 ゲート (ユーザーの承認) の待ち |
| 2026-12-05 23:30 | 最終仕様の案の監査と確認項目の追加 | 統括の依頼で、最終仕様の案に回答で決まっていない判断が残っていないかを監査。Windows 側のセッションへ依頼する時期を [Q-003](261205-service-dispatcher-testfw-mock-discussion.md#q-003-windows-側のセッションへ依頼する時期) として追加 (検討用 Markdown の版を 2 に更新)。簡易 ADR の LADR-002 から時期の記載を外し、最終仕様の該当箇所を未決定と注記。あわせて、ほかの案件の最終仕様の案の内容 (testfw の順序の 6 番目、`mock_windows.h` への 9 関数の追加、`serviceWindowsTest` の分割、タグの規則) を最終仕様に反映 |
| 2026-12-06 11:31 | 追加の Q の回答の記録 | 追加の Q 1 件の回答を記録した。簡易 ADR と最終仕様へ反映する |
| 2026-12-06 11:55 | 追加の Q の回答の反映 | Q-003 A を簡易 ADR の LADR-002 に反映 (依頼の時期を確定)。最終仕様の「未決定」の注記を、決定した内容と理由の注記に置き換えた。順序、書き込み先、受入条件の変更はない。点検で、回答と規範から一意に導けない判断は残っていないことを確かめた (新しい Q なし)。第 2 ゲートの承認待ち |
| 2026-12-07 08:25 | 最終仕様の承認 (第 2 ゲート) | ユーザーが対話で、承認待ちの案件をすべて承認した (「承認待ちの案件をすべて承認します。Windows, wsl で分担して順次進めてください」)。統括 (WSL 側の c-mod-wsl) が作業順を立て、委譲先と Windows 側のセッション (c-mod-win) と連携して進める |
| 2026-12-09 06:26 | 第 3 ゲートの通過 | 全案件の一括提示に対し、ユーザーが対話で「承認」と回答した。未確認の事項と未達の項目は、提示した扱い (残課題一覧) のまま受け入れた |

## 反映と検証の記録

未着手。作業後の対応箇所、検証結果、未完了項目を記録します。
