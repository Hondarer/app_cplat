<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-02 16:00:00 JST
最終更新エージェント: claude code (Opus 5.5。主セッション session_01KJc53RXB6vnzTceeSeQ6NU から起動したサブエージェント。WSL の異常終了の後に前の担当から引き継ぎ)
稼働 OS: Linux (WSL)
上流文書: `261129-clock-time-types-backlog.md` (対策元の残課題一覧)、`261129-clock-time-types-overview.md`、`261129-clock-time-types-design.md` (元案件の最終仕様)。削除されている場合があります。
下流文書: `261201-clock-time-types-followup-discussion.md` (検討用 Markdown)、`261201-clock-time-types-followup-lightadr.md` (簡易 ADR)、`261201-clock-time-types-followup-design.md` (最終仕様)、`261201-clock-time-types-followup-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS の `← **CURRENT**` の項目から再開します。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。`← **CURRENT**` の項目は処理が中止された項目である場合があり、どこまで進んでいたかは文書だけでは分かりません。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。`← **CURRENT**` がなく、作業 WBS がすべて完了 (✅) であれば、この案件の合意フローは完了しています。
-->

# 261201 時計・時刻型の継続 全体管理

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261201-clock-time-types-followup-discussion.md`) に、決定事項は簡易 ADR (`261201-clock-time-types-followup-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: `CPLAT-CLOCK-TIME-TYPES-FOLLOWUP-261201`

検討用 Markdown の版: 3

状態: 成果物の承認待ち (第 3 ゲートの前。backlog は整理済み)

ユーザーの要求は、元案件 `261129-clock-time-types` の残課題のうち判断待ちの BL-101 と BL-102 について、前提合意の手順で検討を始めることです (2026-12-01 の対話での指示「app/cplat/docs/prompts/current/261129-clock-time-types-backlog.md は、discussion を開始しましょう」)。  
版 1 の回答で、BL-103、BL-104、BL-106、BL-107 と、process-orchestration-sample の IPC サーバー設定を同じ案件で扱うことが決まりました ([LADR-001](261201-clock-time-types-followup-lightadr.md#ladr-001-継続案件の開始と対象))。  
版 2 では、回答の検証で残った 2 件 (並行案件との実施順、性能測定の対象の版) を [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) と [Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) で確認しました。  
版 3 で 2 件の回答を記録し、未解決の Q はありません。

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔄 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。  
小項目 (末端項目) 1 件ごとに、着手直前と完了直後にこの文書を更新します。決定事項は簡易 ADR に記録し、見送り事項や範囲外の気付きは残課題一覧 (`261201-clock-time-types-followup-backlog.md`) に追記します。あわせて、対策元 `261129-clock-time-types-backlog.md` の状態と経緯も進行に応じて随時更新します。  
4 章の作業の単位 (U1 から U11) と順序は、最終仕様の「作業の単位」に従います。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (cplat の service.h・service_linux.c・service_windows.c・service_internal.h、porter の内部状態、process-orchestration-sample の IPC 設定、BL-103 から BL-107 の現状の確認)。対策元 `261129-clock-time-types-backlog.md` の BL-101・BL-102 を「検討中」へ更新し、元案件の overview の経緯に継続案件の開始を記録
    - ✅ 1.2. 課題・論点の抽出と、明確化のための確認項目 [Q-001](261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) から [Q-013](261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) の作成と、text_style_jp による整形
    - ✅ 1.3. 版 1 のユーザー回答の受付と記録。[Q-001](261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) から [Q-013](261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) の回答 (2026-12-01 19:19:42 JST 保存、回答者 Tetsuo Honda) を受領
    - ✅ 1.4. 版 1 の回答に基づく前提・制約の検証 (回答同士、元案件の最終仕様、現在のソース、並行案件との照合)、簡易 ADR への決定事項の反映 ([LADR-001](261201-clock-time-types-followup-lightadr.md#ladr-001-継続案件の開始と対象) から [LADR-006](261201-clock-time-types-followup-lightadr.md#ladr-006-porter-の既定値定数の扱い))、WBS の見直し、この案件の残課題一覧の作成 (BL-105 の転記)
    - ✅ 1.5. 検証で残った論点の追加質問 [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) と [Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) の作成 (版 2) と、text_style_jp による整形
    - ✅ 1.6. 版 2 のユーザー回答の受付と記録。[Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) と [Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) の回答 (2026-12-01 19:37:48 JST 保存、回答者 Tetsuo Honda) を受領
    - ✅ 1.7. 版 2 の回答に基づく検証と、簡易 ADR ([LADR-001](261201-clock-time-types-followup-lightadr.md#ladr-001-継続案件の開始と対象)、[LADR-004](261201-clock-time-types-followup-lightadr.md#ladr-004-ipc-サーバー設定の時間項目の表し方)) への反映
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認
    - ✅ 2.2. 方針・前提条件の合意確定 (簡易 ADR の決定事項と、根拠となった解決済み Q の回答またはユーザーの明示的な指示との一致を確認)
- ✅ 3. 最終決定事項 (最終仕様) の作成と承認の受付
    - ✅ 3.1. `261201-clock-time-types-followup-design.md` の作成 (作業の単位ごとの対象ファイルと行、手順、受入条件、検証コマンド、依存。並行案件との順序。知見の反映計画)
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート)。2026-12-02 に対話で承認 (最終仕様の版 1)
- ✅ 4. 承認された最終仕様に従った作業の実施 (単位は最終仕様の「作業の単位」の U1 から U11)
    - ✅ 4.1. U1 共通の型の追加 (`timespan.h` の `cplat_timespan_control` と `cplat_timespan_setting`、`timespanTest`、`api-cheatsheet.md`、`coding-guideline.md`)。Linux で検証済み (timespanTest 15 件合格)。Windows で検証済み (timespanTest 15 件合格)
    - ✅ 4.2. U2 サービス登録設定の移行 (`service.h`、`service_internal.h`、`service.c`、`service_linux.c`、`service_windows.c`、service のテスト、`service-events.md`、`functional-spec/service.md`)。完了時に対策元 BL-101 を更新。Linux で検証済み (serviceLinuxTest 48 件、serviceCommonTest 21 件、exportTest、service-sample のテストが合格。check_functional_spec の指摘なし)。Windows で検証済み (serviceWindowsTest 16 件、serviceCommonTest 21 件、exportTest 2 件が合格)。Q-016 の回答 B により、testfw に `ChangeServiceConfig2W` の mock を加え、serviceWindowsTest の追加のテストと serviceApiTest の fake の置き換えを Windows で検証済み (C3、C4)
    - ✅ 4.3. U3 `bench_timer.c` の説明の修正。完了時に対策元 BL-107 を更新 (cplat の make でコンパイルを確認)
    - ✅ 4.4. U4 性能測定 (旧版と現在の版。一時ディレクトリで実施。porter と cplat の HEAD を git archive で取り出した版を現在の版として測定。結果は「反映と検証の記録」の「性能測定 (U4)」)
    - ✅ 4.5. U5 porter の型、補助関数、seqlock、送出可能キャッシュ (potrFlowControlTest の 3 件を含め、porter の全体テストで合格)
    - ✅ 4.6. U6 porter の内部状態と関数の移行 (`mock_porter` と単体テストを含む)。完了時に対策元 BL-102 を更新。`tcp_last_ping_recv_at` は Q-017 の回答 A (2026-12-02 07:43) で移行済み。Linux で検証済み (porter の make と全体テストが合格、.warn なし、手順 1 の一覧は受入条件のとおり)。Windows で検証済み (C2。C4576 と C4701 の修正を含む)。修正の後、cplat の mock_cplat の作り直しを待って Linux で作り直し、porter の全体テスト 994 件が合格
    - ✅ 4.7. U7 porter の内部列挙子の改名。完了時に対策元 BL-103 を更新 (`_MS` 付きの列挙子の参照なし。config のテストを含む porter の全体テストで合格)
    - ✅ 4.8. U8 porter の既定値定数の説明の修正。完了時に対策元 BL-106 を更新 (123 行目から 137 行目の定数に「0 =」の記載なし)
    - ✅ 4.9. U9 性能測定 (移行の後の版) と記録。完了時に対策元 BL-104 を更新 (2026-12-02 07:47 に測定。その後の製品コードの変更は空行の挿入だけで、測り直しは不要)
    - ✅ 4.10. U10 IPC サーバー設定の移行 (process-orchestration-sample の並行案件の U0、U3a、U5、U10、U11 の完了とコミットの後に着手)。2026-12-02 に統括から着手の合図 (並行案件の U10 はルート `ea552751`)。編集は kiro-cli に委譲し、差分を確認。Linux で検証済み (process-orchestration-sample の make が成功、ipcUnitTest 16 件と orchestrationE2ETest 4 件を含む全体テスト 45 件が合格)。Windows で検証済み (C5。ipcUnitTest 25 件、orchestrationE2ETest 4 件が合格)
    - ✅ 4.11. U11 全体の確認 (3 つの app の `make` と `make test`、Windows 側での検証、`.warn`、clang-format などの機械的検証)。Linux: cplat は topdown の担当の全体テスト (08:21、変更した service のソースの MD5 一致) と単位ごとのテスト、porter は全体テスト 994 件、process-orchestration-sample は全体テスト 45 件が合格。Windows: C1 から C5 で各単位のテストが合格。内容のある `.warn` なし。変更行の clang-format、トップ ダウンの順、Doxygen の誘導マーカー、空行の規則の指摘は増えていない
    - ✅ 4.12. 正本ドキュメントおよびコード コメントへの永続的知見の反映の確認 (最終仕様の「知見の反映計画」)。`timespan.h` と `service.h` の Doxygen、cplat の coding-guideline と api-cheatsheet、service-events と機能仕様、`service_linux.c` と `service_windows.c` の `see:` 付きのコメント、porter の `infra/time.h` と `potr_context.h` の型のコメントに反映済み
    - ✅ 4.13. 受入条件への適合確認 (全作業の完了確認) と CI の確認。各単位の受入条件を満たすことを確認。CI はルート `b60643c5` の 46826883799 で全ジョブが成功 (「反映と検証の記録」の「CI」)
    - ✅ 4.14. 簡易 ADR の最終確認 (LADR-001 から LADR-006。Q-016 と Q-017 の回答を LADR-003 と LADR-005 に反映済み)
    - ✅ 4.15. 残課題一覧の再構築と整理 (BL-001 から BL-003)、および対策元 `261129-clock-time-types-backlog.md` の最終状態 (BL-101 から BL-104、BL-106、BL-107 は対策済み、BL-105 はこの案件の BL-001 へ転記) の確定
- 🔄 5. 成果物の承認の受付 (第 3 ゲート)
    - 🔄 5.1. 成果物・検証結果・残課題の提示 (第 3 ゲートの承認は全案件の完了時にまとめて行う。統括の指示、2026-12-02) ← **CURRENT**
    - ⏸️ 5.2. 対話セッションにおける成果物の承認の受付 (「承認」または「完了」の受領によるスキル完了)

## 対象と参照資料

対象成果物: cplat の clock の公開ヘッダーとサービス登録設定 (BL-101)、`bench_timer.c` の説明 (BL-107)、porter の内部状態 (BL-102)、内部列挙子 (BL-103)、既定値定数の説明 (BL-106)、性能測定の記録 (BL-104)、process-orchestration-sample の IPC サーバー設定。

今回の対象範囲: BL-101、BL-102、BL-103、BL-104、BL-106、BL-107、IPC サーバー設定の `idle_timeout` と `io_timeout` ([LADR-001](261201-clock-time-types-followup-lightadr.md#ladr-001-継続案件の開始と対象))。BL-105 は対象外で、この案件の残課題一覧の BL-001 へ転記済みです。

書き込み可能な検討文書: この文書、検討用 Markdown (`261201-clock-time-types-followup-discussion.md`)、簡易 ADR (`261201-clock-time-types-followup-lightadr.md`)、残課題一覧 (この案件の `261201-clock-time-types-followup-backlog.md`)。対策元 `261129-clock-time-types-backlog.md` と元案件の `261129-clock-time-types-overview.md` は、2026-12-01 の版 1 の回答の反映では別の担当が更新します。

参照資料と版: ルート `d9201f97`、`app/cplat` `8a6caad2`、`app/porter` `672da04` の作業ツリー。

- `261129-clock-time-types-backlog.md`: BL-101 から BL-107 の記載
- `261129-clock-time-types-design.md`: 「設定の時間幅と制御指定を分離する」と「互換層を残さず利用側と検証を同期する」の節
- `../../../prod/include/cplat/service/service.h`: `cplat_service_install_options` (223 行目から 234 行目)
- `../../../prod/libsrc/cplat/service/service_linux.c`、`../../../prod/libsrc/cplat/service/service_windows.c`、`../../../prod/include_internal/cplat/service/service_internal.h`: 既定値の解決と OS への反映
- `../../../../porter/prod/include/porter/porter_type.h`: `potr_time_control` と `potr_time_setting` (porter の制御種別の先例)
- `../../../../porter/prod/include_internal/porter/potr_context.h`、`../../../../porter/prod/include_internal/porter/protocol/receiver_report.h`、`../../../../porter/prod/include_internal/porter/potr_flow_control.h`: ゼロ値を状態に使う内部の項目
- `../../../../process-orchestration-sample/prod/include/process_orchestration/ipc.h`: `pos_ipc_server_options` の `idle_timeout`・`io_timeout`
- `../../../../process-orchestration-sample/docs/prompts/current/261130-process-orchestration-sample-remaining-backlog-design.md`: 並行案件の最終仕様 (承認待ち) の作業の単位
- `261130-cplat-account-session-overview.md`: cplat の並行案件 (保留中) の対象
- ルート、`app/cplat`、`app/porter`、`app/process-orchestration-sample` の AGENTS.md: 公開 API と文書・モック・エクスポート確認の同期条件

### 版 1 の回答の検証で確認した事実

最終仕様の作成で使う事実を記録します。行番号は上記の版のものです。

- **cplat のサービス登録設定**: 既定値は `service_internal.h` の 30 行目から 42 行目 (再起動遅延 5 秒、集計期間 60 秒、上限 5 回、watchdog 30 秒、PRESHUTDOWN 猶予 30000 ミリ秒) です。`service_linux.c` は 330 行目から 341 行目で値を解決し、346 行目で `validate_start_limit()` (宣言は 77 行目、定義は 608 行目) を呼び、400 行目から 410 行目でユニット ファイルの行を作ります。`service_windows.c` は 250 行目から 255 行目で値を解決し、258 行目で範囲を検査し、353 行目と 367 行目で OS の構造体へ設定します。`service_linux_events.c` の 73 行目の `static_assert` は `CPLAT_SERVICE_DEFAULT_WATCHDOG_SEC` を参照します。
- **cplat のテストと文書**: 項目へ値を設定しているのは `serviceLinuxTest.cc` の 549 行目から 556 行目と 679 行目から 681 行目、`serviceWindowsTest.cc` の 192 行目です。既定値の出力を確認するテストは `StartLimitIntervalSec=60` などの文字列を期待します (`serviceLinuxTest.cc` の 781 行目以降)。項目名を記載している文書は `docs/service-events.md` の 63、71、81、82 行目です。`docs/api-cheatsheet.md` の 1019 行目は型の名前だけを記載しています。`docs/functional-spec/service.md` の 36、37、43 行目は、登録オプションの内容と既定値の適用を記載しています。
- **cplat のモックとエクスポート確認**: `cplat_service_install()` のシグネチャは変わりません (`mock_cplat.h` の 1496 行目と 2420 行目、`exportTest.cc` の 805 行目)。公開ヘッダーの構造体が変わるため、`mock_cplat` と、それをリンクする利用側の再ビルドが要ります。公開関数は追加しない前提では、mock とエクスポート表への追加はありません。
- **並行案件との関係 (cplat)**: `261130-cplat-account-session` (保留中。最終仕様は未作成) は、`service.h` のセッションのイベントの型と `service_windows.c`、`service_linux_events.c`、`mock_cplat`、`exportTest.cc`、`docs/api-cheatsheet.md` を変更する予定です (同案件の WBS 4.2.5、4.5、4.6)。登録オプションとは別の箇所で、最終仕様は再開時点のソースを読み直して作るとしています。同じファイルを同時に編集しないことを、最終仕様に記載します。
- **porter の内部状態**: 簡易 ADR の [LADR-005](261201-clock-time-types-followup-lightadr.md#ladr-005-porter-の未設定状態の表し方) の「得られた事実」を参照してください。seqlock の単調時刻を読み書きする箇所は、`potr_flow_control.c` に 21 行、`potr_send_thread.c` に 1 行、`thread_recv_session.c` に 2 行、`potr_connect_thread.c` に 4 行あります。
- **porter の BL-103 と BL-106**: `_MS` 付きの内部列挙子は 18 種類で、`config_schema.c` に 36 行、`config_check.c` に 11 行の参照があります。テストのソースからの参照はありません。`POTR_DEFAULT_*_MS` の説明は `porter_const.h` の 123 行目から 137 行目です。
- **process-orchestration-sample の IPC**: `ipc_server.c` の 306 行目から 324 行目が既定値の解決、326 行目から 334 行目が検査です。項目を使う箇所は 970、1074、1078 行目です。テストで項目を設定しているのは `ipcUnitTest.cc` の 292、336、496、500、501、505、639 行目です。並行案件が変更する箇所は [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) の Context の表に記載しています。
- **OS の文書**: systemd の時間指定、`SC_ACTION.Delay`、`SERVICE_PRESHUTDOWN_INFO.dwPreshutdownTimeout` の記載は、簡易 ADR の [LADR-003](261201-clock-time-types-followup-lightadr.md#ladr-003-サービス登録設定の時間項目の表し方) の「得られた事実」を参照してください。

## 観点別の確認

Table: 継続案件の確認状況

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 元案件の最終仕様「設定の時間幅と制御指定を分離する」「互換層を残さず利用側と検証を同期する」との不一致の解消。利用者は cplat の service API、process-orchestration-sample の IPC、porter の保守者 |
| 範囲・境界 | 確認済み | 対象は [Q-001](261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) から [Q-004](261201-clock-time-types-followup-discussion.md#q-004-ipc-サーバー設定のゼロ既定値の扱い) と [Q-012](261201-clock-time-types-followup-discussion.md#q-012-porter-の移行範囲) で確定 ([LADR-001](261201-clock-time-types-followup-lightadr.md#ladr-001-継続案件の開始と対象)、[LADR-002](261201-clock-time-types-followup-lightadr.md#ladr-002-元案件の第-3-ゲートへの進め方))。IPC の作業の実施の時期は [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) で確定 |
| 入力・根拠 | 確認済み | 参照資料と版、および「版 1 の回答の検証で確認した事実」に記載。Windows の再起動遅延 0 は、文書の記載と矛盾しないことを確認済みで、実機での振る舞いは未確認 ([Q-007](261201-clock-time-types-followup-discussion.md#q-007-時間幅ゼロの受理) の Assessment) |
| 整合性・依存関係 | 確認済み | 回答同士、元案件の最終仕様、現在のソースとの食い違いはなし ([Q-005](261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型)、[Q-006](261201-clock-time-types-followup-discussion.md#q-006-無効化フラグと制御種別の関係)、[Q-009](261201-clock-time-types-followup-discussion.md#q-009-サービス登録設定の時間項目の名前)、[Q-010](261201-clock-time-types-followup-discussion.md#q-010-porter-の未設定状態の表し方)、[Q-013](261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) は解決済み)。並行案件 `261130-process-orchestration-sample-remaining-backlog` との実施順は [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) で確定。`261130-cplat-account-session` (最終仕様を作成中) とは変更箇所が別で、同じファイルを同時に編集しない排他の規則を最終仕様に定める |
| 実現性・例外 | 確認済み | [Q-007](261201-clock-time-types-followup-discussion.md#q-007-時間幅ゼロの受理)、[Q-008](261201-clock-time-types-followup-discussion.md#q-008-os-の単位への変換規則)、[Q-011](261201-clock-time-types-followup-discussion.md#q-011-seqlock-で保持する時刻の有効状態) は解決済み。時間幅 0、無効、範囲超過、端数の扱いは [LADR-003](261201-clock-time-types-followup-lightadr.md#ladr-003-サービス登録設定の時間項目の表し方) と [LADR-004](261201-clock-time-types-followup-lightadr.md#ladr-004-ipc-サーバー設定の時間項目の表し方) に記録 |
| 受入条件・検証 | 確認済み | BL-104 の測定の対象の版は [Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) で確定。受入条件は最終仕様に記載。BL-105 は対象外 ([Q-003](261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲)) |

## 質問一覧

各 Q の本文は検討用 Markdown にあります。

Table: 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261201-clock-time-types-followup-discussion.md#q-001-元案件の第-3-ゲートへの進め方) | 元案件の第 3 ゲートへの進め方 | 解決済み | なし | LADR-002 |
| [Q-002](261201-clock-time-types-followup-discussion.md#q-002-作業中摘出の小修正の範囲) | BL-103・BL-106・BL-107 の範囲 | 解決済み | Q-013 | LADR-001 |
| [Q-003](261201-clock-time-types-followup-discussion.md#q-003-検証の残りの範囲) | BL-104・BL-105 の範囲 | 解決済み | Q-015 | LADR-001 |
| [Q-004](261201-clock-time-types-followup-discussion.md#q-004-ipc-サーバー設定のゼロ既定値の扱い) | IPC サーバー設定のゼロ既定値の扱い | 解決済み | Q-005、Q-014 | LADR-001、LADR-004 |
| [Q-005](261201-clock-time-types-followup-discussion.md#q-005-サービス登録設定の時間項目の型) | サービス登録設定の時間項目の型 | 解決済み | Q-006 から Q-009 | LADR-003、LADR-004 |
| [Q-006](261201-clock-time-types-followup-discussion.md#q-006-無効化フラグと制御種別の関係) | 無効化フラグと制御種別の関係 | 解決済み | Q-005 | LADR-003 |
| [Q-007](261201-clock-time-types-followup-discussion.md#q-007-時間幅ゼロの受理) | 時間幅ゼロの受理 | 解決済み | Q-005、Q-006 | LADR-003 |
| [Q-008](261201-clock-time-types-followup-discussion.md#q-008-os-の単位への変換規則) | OS の単位への変換規則 | 解決済み | Q-005 | LADR-003 |
| [Q-009](261201-clock-time-types-followup-discussion.md#q-009-サービス登録設定の時間項目の名前) | サービス登録設定の時間項目の名前 | 解決済み | Q-005 | LADR-003 |
| [Q-010](261201-clock-time-types-followup-discussion.md#q-010-porter-の未設定状態の表し方) | porter の未設定状態の表し方 | 解決済み | Q-011、Q-012 | LADR-005 |
| [Q-011](261201-clock-time-types-followup-discussion.md#q-011-seqlock-で保持する時刻の有効状態) | seqlock で保持する時刻の有効状態 | 解決済み | Q-010、Q-015 | LADR-005 |
| [Q-012](261201-clock-time-types-followup-discussion.md#q-012-porter-の移行範囲) | porter の移行範囲 | 解決済み | Q-010 | LADR-005 |
| [Q-013](261201-clock-time-types-followup-discussion.md#q-013-porter-の既定値定数の扱い) | porter の既定値定数の扱い | 解決済み | Q-002 | LADR-006 |
| [Q-014](261201-clock-time-types-followup-discussion.md#q-014-ipc-の作業と並行案件の実施順) | IPC の作業と並行案件の実施順 | 解決済み | Q-004 | LADR-004 |
| [Q-015](261201-clock-time-types-followup-discussion.md#q-015-性能測定の対象の版) | 性能測定の対象の版 | 解決済み | Q-003、Q-011、Q-012 | LADR-001 |
| [Q-016](261201-clock-time-types-followup-discussion.md#q-016-windows-の時間項目の切り上げの確かめ方) | Windows の時間項目の切り上げの確かめ方 | 解決済み (2026-12-02 12:11、B) | Q-005、Q-008 | LADR-003 |
| [Q-017](261201-clock-time-types-followup-discussion.md#q-017-tcp-の-ping-最終受信時刻のゼロ値の判定) | TCP の PING 最終受信時刻のゼロ値の判定 | 解決済み (2026-12-02 07:43、A) | Q-010、Q-012 | LADR-005 |

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261201-clock-time-types-followup-design.md` (版 1。2026-12-01 作成)

検討用 Markdown の合意版 (第 1 ゲート): 3 (2026-12-01。Q-001 から Q-015 がすべて解決済み)

最終仕様の合意版 (第 2 ゲート): 1 (2026-12-02、対話で承認)

更新予定の成果物: 作業 WBS の 4 章を参照

受入条件: 最終仕様の「受入条件」と各作業の単位の受入条件

## 経緯

Table: 案件の進行記録

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-01 19:06 | 案件の開始 | 対話での指示「app/cplat/docs/prompts/current/261129-clock-time-types-backlog.md は、discussion を開始しましょう」により、BL-101・BL-102 の継続案件として全体管理文書、検討用 Markdown (版 1、Q-001 から Q-013)、簡易 ADR (LADR-001) を作成。対策元 `261129-clock-time-types-backlog.md` の BL-101・BL-102 を「検討中」に更新し、元案件の overview の経緯に記録 |
| 2026-12-01 19:19 | 版 1 の回答の受領 | Q-001 から Q-013 の回答 (すべて推奨案。補足なし) を受領し、回答者と回答日時を記録 |
| 2026-12-01 19:32 | 版 1 の回答の検証と追加質問 | 回答同士、元案件の最終仕様、現在のソース、並行案件と照合し、Q-001 から Q-013 を解決済みに更新。決定を [LADR-001](261201-clock-time-types-followup-lightadr.md#ladr-001-継続案件の開始と対象) から [LADR-006](261201-clock-time-types-followup-lightadr.md#ladr-006-porter-の既定値定数の扱い) に記録。BL-105 をこの案件の残課題一覧の BL-001 へ転記。検証で残った 2 件を Q-014 (並行案件との実施順) と Q-015 (性能測定の対象の版) として追加 (版 2)。第 1 ゲートは未通過 |
| 2026-12-01 19:40 | 版 2 の回答の受領と第 1 ゲートの通過 | Q-014 (A) と Q-015 (A) の回答 (2026-12-01 19:37:48 JST 保存。補足なし) を記録し、解決済みに更新 (版 3)。LADR-001 と LADR-004 に反映。未解決の Q と観点がないことを確認し、第 1 ゲートを通過。元案件は 2026-12-01 に第 3 ゲートで承認済み (主エージェントからの連絡) |
| 2026-12-01 19:46 | 最終仕様の作成 | `261201-clock-time-types-followup-design.md` (版 1) を作成。作業の単位は U1 から U11。process-orchestration-sample の並行案件とは U10 を後に置く順序、cplat の `261130-cplat-account-session` とは同じファイルを同時に編集しない排他の規則を記載。第 2 ゲートの承認待ち |
| 2026-12-02 04:55 | 最終仕様の承認 (第 2 ゲートの通過) | ユーザーが 2026-12-02 に対話で最終仕様の版 1 を承認 (統括の主セッション経由で受領)。作業 WBS の 4 章を最終仕様の U1 から U11 に組み直し、対策元 `261129-clock-time-types-backlog.md` の BL-101 から BL-104、BL-106、BL-107 を「対応中」に更新 |
| 2026-12-02 05:35 | WSL の異常終了の後の引き継ぎと U4 の測定 | 05:29 頃の WSL の異常終了で前の担当が止まり、新しい担当が作業ツリーと WBS を突き合わせて再開。U1 から U3、U5、U7、U8 は実装済みで未コミット、U6 は製品コードの移行済みでテストの書き換えの途中と判定。U4 の性能測定を実施し、2 倍を超えた条件を残課題一覧の BL-002 に記録 |
| 2026-12-02 07:43 | Q-017 の回答の受領 | 回答 A (「A でよい」)。`tcp_last_ping_recv_at` を有効状態付きの型へ移し、LADR-005 と最終仕様の「porter の内部状態」の表に反映 |
| 2026-12-02 12:11 | Q-016 の回答の受領 | 回答 B (「B であるべき。外部関数のモックは、testfw で用意したいので」)。testfw の `mock_windows` に `ChangeServiceConfig2W` の mock を加え、serviceWindowsTest で OS の構造体へ渡す値を確かめる。LADR-003 と最終仕様に反映し、U2 を再開 |
| 2026-12-02 15:30 | 作業の完了と第 3 ゲートの前の整理 | U1 から U11 を完了 (Windows の C1 から C5 を含む)。残課題一覧を整理 (BL-001 から BL-003)。第 3 ゲートの承認は、全案件の完了時にまとめて行う |
| 2026-12-02 16:00 | CI の成功の確認 | ルート `b60643c5` の CI 46826883799 で、ビルドとテストの全ジョブが成功 (統括が確認)。古い実行の失敗の原因は解消済み |

## 反映と検証の記録

初回の検討文書を作成しました。対象成果物 (ソース、正本文書、スキル) は変更していません。make は実行していません。  
各文書に text_style_jp の `--dry-run` と `--in-place` を実行しました。

版 1 の回答の検証 (2026-12-01) では、検討用 Markdown、簡易 ADR、この文書を更新し、この案件の残課題一覧を作成しました。対象成果物は変更していません。make と Git の書き込み操作は実行していません。  
Microsoft と systemd の公開文書を参照しました (参照先は簡易 ADR の [LADR-003](261201-clock-time-types-followup-lightadr.md#ladr-003-サービス登録設定の時間項目の表し方))。  
4 つの文書に text_style_jp の `--dry-run` と `--in-place` を実行しました。  
元案件の `261129-clock-time-types-overview.md` と `261129-clock-time-types-backlog.md` への反映 (WBS 4.4 の完了、BL-103・BL-104・BL-106・BL-107 の状態の更新、BL-105 の転記先の記録) は、別の担当が行います。

最終仕様の作成 (2026-12-01) では、最終仕様を新規に作成し、検討用 Markdown、簡易 ADR、この文書を更新しました。対象成果物は変更していません。make と Git の書き込み操作は実行していません。  
5 つの文書に text_style_jp の `--dry-run` と `--in-place` を実行しました。  
対策元 `261129-clock-time-types-backlog.md` への最終仕様のパスと確定方針の反映は、元案件の文書を担当する側が行います。

### 性能測定 (U4)

2026-12-02 05:35 に、旧版と現在の版を測定しました。測定プログラムは `/tmp/claude-1000/-home-user-c-modernization-kit/ebb2ab62-ab06-4ab2-985c-dff72f7e8cfa/scratchpad/perf/bench/bench.c` (版の取り出し先は同じディレクトリの `perf/old` と `perf/cur`) です。U9 で同じプログラムを使います。

- 測定環境: Intel(R) Xeon(R) Gold 6254 CPU @ 3.10GHz、論理コア 72、WSL2 (カーネル 6.6.87.2-microsoft-standard-WSL2) 上の Oracle Linux Server 8.10、GCC 8.5.0、`gcc -O2 -pthread`。測定中にほかの担当のビルドが並行していた可能性があります。
- 旧版: porter `470496e` (`cd5a172^`)、cplat `2ab78614` (`4fba2fb8^`)。旧版の送出可能キャッシュは 64 slot で、64 ビットの原子変数 1 個に期限 [ms] を保持します。旧版には単独のキャッシュ関数がないため、C1 から C3 は外側の関数 (`peer_sync` で格納、`peer_state` で判定) の経路 (via) だけを測りました。
- 現在の版: porter `06072e3`、cplat `7cf372cf` の HEAD を `git archive` で取り出したもの (共通の型と内部状態の移行を含みません)。キャッシュは 1024 slot です。
- 値は 1 操作あたりの時間 [ns] の中央値 (最小値〜最大値)。7 回の繰り返し、1 回あたり 1,000 万回 (C4 は 100 万回) の操作です。

Table: 性能測定の結果 (旧版と現在の版)

| 条件 | 経路 | 旧版 | 現在の版 | 旧版に対する比 |
| --- | --- | --- | --- | --- |
| C1 キャッシュの一致 | via | 5.001 (4.983〜5.019) | 9.917 (9.885〜9.939) | 1.98 |
| C1 キャッシュの一致 | direct | なし | 5.893 (5.789〜5.934) | - |
| C2 キャッシュの格納 | via | 4.466 (4.450〜4.472) | 73.571 (73.056〜74.078) | 16.5 |
| C2 キャッシュの格納 | direct | なし | 46.873 (46.806〜46.904) | - |
| C3 writer の競合 | via | 10.282 (9.081〜11.066)、不一致 0 | 11.331 (11.272〜11.539)、不一致の中央値 0.148% | 1.10 |
| C3 writer の競合 | direct | なし | 5.638 (5.586〜5.841)、不一致の中央値 0.072% | - |
| C4 fallback (記録なしの slot) | - | 23.703 (23.605〜23.785) | 88.652 (87.957〜89.129) | 3.74 |
| C4 fallback (別のピア ID の slot) | - | 23.717 (23.686〜23.746) | 92.210 (92.121〜92.395) | 3.89 |
| C5 単調時刻の読み取り | - | 0.260 (0.259〜0.262) | 0.782 (0.780〜0.787) | 3.01 |
| C6 単調時刻の競合 | - | 対象外 | 250.099 (189.066〜291.234) | - |

現在の版の中央値が旧版の 2 倍を超えた条件 (C2、C4、C5) は、残課題一覧の BL-002 に記録しました。

### 性能測定 (U9)

2026-12-02 07:47 に、U4 と同じ測定プログラムで 3 つの版を続けて測定しました (負荷の平均 2.6〜5.5。ほかの担当の cplat のテストが並行)。移行の後の版は、U6 の製品コードの移行 (Q-017 の反映を含む) を終えた作業ツリーの porter です。測定プログラムには、移行の後の版の初期化 (`potr_internal_optional_monotonic_time_set`) を版の層に加えただけで、測定のループは変えていません。U6 の検証で製品コードを直した場合は、測定し直します。

Table: 性能測定の結果 (3 つの版)

| 条件 | 経路 | 旧版 | 現在の版 | 移行の後の版 | 移行の後の版の旧版に対する比 |
| --- | --- | --- | --- | --- | --- |
| C1 キャッシュの一致 | via | 5.035 (4.973〜7.182) | 9.934 (9.916〜10.024) | 8.419 (8.377〜9.098) | 1.67 |
| C1 キャッシュの一致 | direct | なし | 5.903 (5.866〜5.975) | 5.198 (5.187〜5.219) | - |
| C2 キャッシュの格納 | via | 4.455 (4.424〜7.921) | 73.239 (72.805〜74.162) | 74.736 (73.435〜75.960) | 16.8 |
| C2 キャッシュの格納 | direct | なし | 47.852 (47.734〜48.246) | 47.913 (47.793〜51.733) | - |
| C3 writer の競合 | via | 10.511 (9.795〜10.760)、不一致 0 | 11.328 (11.287〜11.358)、不一致の中央値 0.146% | 7.975 (7.911〜7.991)、不一致の中央値 0.286% | 0.76 |
| C3 writer の競合 | direct | なし | 5.634 (5.592〜6.916)、不一致の中央値 0.072% | 5.362 (5.341〜5.391)、不一致の中央値 0.072% | - |
| C4 fallback (記録なしの slot) | - | 23.675 (23.650〜23.721) | 87.768 (87.664〜87.915) | 96.407 (96.337〜96.603) | 4.07 |
| C4 fallback (別のピア ID の slot) | - | 23.731 (23.671〜23.918) | 91.153 (91.009〜91.557) | 96.385 (96.311〜96.510) | 4.06 |
| C5 単調時刻の読み取り | - | 0.260 (0.259〜0.270) | 0.783 (0.778〜0.785) | 2.344 (2.341〜2.361) | 9.02 |
| C6 単調時刻の競合 | - | 対象外 | 215.904 (111.927〜266.892) | 59.738 (51.935〜70.108) | - |

- 移行の後の版では、C5 (seqlock の単調時刻の読み取り) が現在の版の約 3 倍になりました。有効状態の読み取りが 1 つ増え、`potr_internal_optional_monotonic_time_get` で値を取り出すためと見込まれます。1 回あたり約 2.3 ns です。
- C2、C4、C5 は、旧版の 2 倍を超えたままです。残課題一覧の BL-002 に追記しました。

### Windows での検証

Table: Windows 側のセッションでの検証

| 依頼 | 対象の単位 | 版 | 結果 |
| --- | --- | --- | --- |
| C1 | U1、U2 | ルート `bdf3e0c7`、cplat `414f5713` | `make -C app/cplat` が成功。timespanTest 15 件、serviceWindowsTest 16 件、serviceCommonTest 21 件、exportTest 2 件が合格 (失敗 0)。app/cplat に内容のある `.warn` なし。app/cplat の `git status` は変更なし |
| C2 | U6 | ルート `563e9504`、porter `ba38e02` | `make -C app/porter` が C4576 (C++ から取り込む `potr_context.h` の複合リテラル) で失敗。Windows 側の作業ツリーで、複合リテラルを局所変数に変え、`potr_internal_flow_control_peer_sync` の `deadline` に初期値を置いた (C4701 の解消) 版で、10 のテストのディレクトリが合格 (receiverReportTest 61 件、potrFlowControlTest 168 件、threadRecvHealthTest 33 件、threadRecvReportTest 10 件、threadRecvWindowTest 18 件、potrSendThreadTest 49 件、potrConnectThreadTest 13 件、potrRecvThreadTest 18 件、packetEmissionTest 10 件、potr_service_send_test 30 件)。修正後の `.warn` は 0 件。同じ修正を WSL で入れ、porter のコミットに含める |
| C3 | U2 (Q-016) | ルート `3dacd4f4`、testfw `1cfbb62`、cplat `cc5f06b0` | serviceWindowsTest 17 件が合格 (`install_rounds_up_time_settings_to_milliseconds` を含む)。win32/serviceApiTest の自前の fake の置換マクロと testfw の `ChangeServiceConfig2W` の置換マクロが重なり、警告 C4005 が出た |
| C4 | U2 (C4005 の修正) | ルート `72851588`、cplat `09eb0cf0` | serviceApiTest の自前の fake を testfw の mock へ置き換えた版で、win32/serviceApiTest 10 件、serviceWindowsTest 17 件が合格。app/cplat と framework/testfw に内容のある `.warn` なし |
| C5 | U10、porter の修正 | ルート `da4ec85a`、porter `fbed70e`、cplat `e4a92314` | Windows 側の作業ツリーの修正を破棄して pull。cplat、porter、process-orchestration-sample の make が成功。ipcUnitTest 25 件、orchestrationE2ETest 4 件が合格。3 つの app に内容のある `.warn` なし |

### CI

Table: CI の結果

| 実行 | 版 | 結果 |
| --- | --- | --- |
| 46826883799 | ルート `b60643c5` (この案件の `da4ec85a`、porter `fbed70e` を含む) | build-and-test-linux (ol8、ol9、ol10)、build-and-test-windows、docs、verify-gen、warnings-summary が成功。warnings-summary の注釈と `*-warns` の成果物なし。deploy-pages だけが GitHub Pages の公開の時間切れで失敗し、統括が再実行 (コードとは無関係) |
| 46786011300 ほか | ルート `563e9504`、`3dacd4f4`、`72851588`、`da4ec85a` | 失敗は porter の C4576 (porter `fbed70e` で解消) と、process-orchestration-sample の ipcServerTest (`b60643c5` で解消) によるもの。`da4ec85a` の Windows のジョブは成功 |
