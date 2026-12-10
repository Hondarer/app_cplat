<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-04 14:04:00 JST
最終更新エージェント: claude code (Opus 5.5。一括進行の統括 session_01KJc53RVYNGgfcitng7LYAm)
稼働 OS: Linux (WSL)
上流文書: なし (旧版の検討文書 `cplat-account-session-discussion.md` を作り直した案件です。旧版は削除済みで、cplat の Git 履歴 7ae79294 から 4fba2fb8 までに残っています)
下流文書: `261130-cplat-account-session-discussion.md` (検討用 Markdown)、`261130-cplat-account-session-lightadr.md` (簡易 ADR)、`261130-cplat-account-session-design.md` (最終仕様)、`261130-cplat-account-session-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS の `← **CURRENT**` の項目から再開します。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。`← **CURRENT**` の項目は処理が中止された項目である場合があり、どこまで進んでいたかは文書だけでは分かりません。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。`← **CURRENT**` がなく、作業 WBS がすべて完了 (✅) であれば、この案件の合意フローは完了しています。
-->

# 261130 cplat アカウントとセッション 全体管理

ファイル名: `261130-cplat-account-session-overview.md`

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261130-cplat-account-session-discussion.md`) に、決定事項は簡易 ADR (`261130-cplat-account-session-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: `261130-cplat-account-session`

検討用 Markdown の版: 2

状態: 完了 (2026-12-04、第 3 ゲート通過。ユーザーが対話で一括進行の 8 案件の成果物を承認)

この案件は、cplat でユーザーとグループの識別、別ユーザーとしてのプロセスの起動、ログイン セッションの列挙とセッション上の GUI の起動、セッション変化の通知を抽象化するものです。  
2026-11-09 に作成した旧版の検討文書 `cplat-account-session-discussion.md` は、日付の接頭辞、全体管理文書、簡易 ADR を持たない古い書式で、質問はすべて未回答でした。2026-11-30 に、現在のスキルの書式と現在のコードに合わせて作り直しました。旧版の作成後にサービス基盤の案件が完了し、前提の一部が変わったため、質問を調べ直しています。

## 作業 WBS と進捗管理

この案件の作業 WBS です。作業対象のパスは、特記がない限り cplat (`app/cplat`) のルートからの相対パスです。4 章は、最終仕様の作業の単位 (W0 から W15) に合わせています。  
小項目 (末端項目) 1 件ごとに、着手直前 (🔁️ への更新と `← **CURRENT**` の付け替え) と完了直後 (✅ への更新と親項目の状態の再判定) に、この文書を更新します。決定事項は簡易 ADR に、見送り事項と範囲外の気付きは残課題一覧 (`261130-cplat-account-session-backlog.md`) に記録します。

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (旧版の検討文書の全文、サービス基盤の案件の決定、cplat の公開 API と実装、testfw の mock、clock-time-types の案件の状況)
    - ✅ 1.2. 課題・論点の抽出と、明確化のための確認項目 ([Q-001](261130-cplat-account-session-discussion.md#q-001-機能カテゴリの構成) から [Q-021](261130-cplat-account-session-discussion.md#q-021-実装の段階分け)) の作成、初期の簡易 ADR の作成
    - ✅ 1.3. 旧版の内容の引き継ぎの確認と、旧版 `cplat-account-session-discussion.md` の削除
    - ✅ 1.4. 初期作成文書の機械整形 (`text_style_jp.py`) と相対リンクの確認
    - ✅ 1.5. 版 1 の回答の受付と記録 (2026-11-30 20:55:06 に保存。回答者 Tetsuo Honda。Q-011 は A (推奨は B)、Q-018 は C (補足あり)、ほかはすべて A。補足は Q-018 だけ)
    - ✅ 1.6. 版 1 の回答の検証 (各 Q の **Assessment**)、簡易 ADR の [LADR-004](261130-cplat-account-session-lightadr.md#ladr-004-linux-の-libsystemd-への依存方式) の補足と [LADR-005](261130-cplat-account-session-lightadr.md#ladr-005-機能カテゴリの構成) から [LADR-012](261130-cplat-account-session-lightadr.md#ladr-012-検証の方法と実装の段階分け) の作成、残課題一覧の作成 (BL-001)、作業 WBS の見直し (Q-011 の A による範囲の追加、Q-018 の C による条件付きの質問と V-002 の取り下げ)。版 2 の質問はなし
    - ✅ 1.7. 版 2 の質問の作成 (再開時の前提の読み直しで見つかった、決定に影響する 2 件。[Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方)、[Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得))
    - ✅ 1.8. 版 2 の回答の受付と記録 (2026-12-01 19:50:35 に保存。回答者 Tetsuo Honda。[Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) は A、[Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) は A (推奨は B)。補足なし)
    - ✅ 1.9. 版 2 の回答の検証 (各 Q の **Assessment**)、S4U ログオンの公開資料での確認 (「S4U ログオンの調査 (2026-12-01)」)、簡易 ADR の [LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式) と [LADR-010](261130-cplat-account-session-lightadr.md#ladr-010-セッション上の起動) の更新、技術的な未確認事項 V-011 と V-012 の追加
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認 (版 2 までの Q-001 から Q-023 はすべて解決済み。6 観点はすべて確認済み。実機での確認が要る V-001、V-003、V-004、V-005、V-009 から V-012 は、成り立たない場合に質問へ戻す条件を最終仕様の作業単位に置く)
    - ✅ 2.2. 方針・前提条件の合意確定 (簡易 ADR の LADR-001 から LADR-013 と、解決済み Q の回答・ユーザーの指示との一致を確認)
    - ✅ 2.3. 最終仕様の作成の再開の条件の成立の確認 (条件の 1: clock-time-types の案件の第 3 ゲート通過を 2026-12-01 19:28 に確認。条件の 2: Windows 側の変更の取り込みを cplat 8a6caad2 で確認。[LADR-013](261130-cplat-account-session-lightadr.md#ladr-013-最終仕様の作成の保留と再開の条件))
    - ✅ 2.4. 再開時の前提の読み直し (ルート d9201f97、cplat 8a6caad2 の公開 API とソースで、「調査で判明した事実」と「旧版の設計試案」の前提を確認し直した。結果は「再開時の前提の読み直し (2026-12-01)」)
    - ✅ 2.5. 机上で確認できる技術的な未確認事項 (V-007、V-008) の確認 (結果は「技術的な未確認事項」の表。V-001 は Microsoft Learn の記述まで確認)。Windows の実機または systemd が動く Linux が必要な V-001、V-003、V-004、V-005、V-009、V-010 は、確認の方法を最終仕様に示し、該当する実装段階の前に確認する
- ✅ 3. 最終決定事項 (最終仕様) の作成と承認の受付
    - ✅ 3.1. `261130-cplat-account-session-design.md` の作成 (公開 API、型、結果コードの対応、OS ごとの実装方式、testfw と `mock_cplat` の mock、作業の単位 W0 から W15、受入条件、知見の反映計画、並行案件との順序)
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認 (簡易 ADR の決定との一致、cplat の coding-guideline の結果コードと引数順序の規約、機能仕様の記載規範、testfw の mock の規則、並行案件 `261201-clock-time-types-followup` の排他の規則との一致、文書内リンク、`text_style_jp.py`)
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート: 作業着手の合意。2026-12-01 19:51 の対話で、ユーザーが一括進行の 7 案件の最終仕様をすべて承認 (「7 件の進行をすべて承認します」)。着手の条件とした clock-time-types の継続の案件のコミット (cplat 414f5713、ルート bdf3e0c7 で push 済み) を 2026-12-02 に確認)
- ✅ 4. 承認された最終仕様に従った作業の実施 (単位の内容、手順、受入条件、検証コマンドは最終仕様の「作業の単位」)
    - ⚠️ 4.1. W0 実機での事前の確認 (P1 から P9。V-001、V-003、V-004、V-005、V-008 から V-012 の確認と、結果の「反映と検証の記録」への記録)。利用できる環境 (Windows 側は管理者権限なし、ドメイン未参加、別の一般ユーザーなし。Linux は WSL で GNOME のセッションなし) では P1 から P9 のいずれも実施できない。自走の指示に従い、最終仕様の既定の指定 (各項目の「期待」が成り立つ前提) で実装し、実機の確認は残課題 [BL-002](261130-cplat-account-session-backlog.md#bl-002-実機での事前の確認-w0-と手動の検証-w14-の未実施) へ送った (「着手時の前提の確認 (2026-12-02)」)
    - ✅ 4.2. 段階 1 (アカウントの識別、起動用のトークン、起動ユーザーの指定。testfw b990ffd、cplat 9ae398c8、ルート 0a24e289 で push。CI は実行 46934704546)
        - ✅ 4.2.1. W1 testfw の mock (段階 1。`create-testfw-mock` スキルを使用。Linux の `make -C framework/testfw` と cplat の runtime と service のテストが合格。Windows は CI で確認)
        - ✅ 4.2.2. W2 アカウントの識別 (`prod/include/cplat/account/account.h`、`prod/libsrc/cplat/account/`、テスト、`mock_cplat`、`exportTest.cc`)
        - ✅ 4.2.3. W3 起動用のトークン (`account_token.h`、`account_internal.h`、Linux と Windows の実装、LSA によるログオン、テスト)
        - ✅ 4.2.4. W4 起動ユーザーの指定 (`prod/include/cplat/runtime/process.h`、`process_internal.h`、`prod/libsrc/cplat/runtime/process.c`、`processTest`。着手の直前に並行案件との排他を確認)
        - ✅ 4.2.5. W5 段階 1 の文書と確認 (`docs/functional-spec/account.md`、`runtime.md`、`README.md`、`docs/functional-spec-guideline.md`、`docs/api-cheatsheet.md`、`docs/link-policy.md`)
    - ✅ 4.3. 段階 2 (セッションの識別子、列挙、トークン、セッション上の起動)
        - ✅ 4.3.1. W6 testfw の mock (段階 2)
        - ✅ 4.3.2. W7 セッション識別子と列挙 (`prod/include/cplat/session/session_id.h`、`session.h`、`prod/libsrc/cplat/session/`、テスト、`mock_cplat`、`exportTest.cc`)
        - ✅ 4.3.3. W8 セッションのトークン (ログイン中のユーザー、昇格、パスワードによるログオン、S4U)
        - ✅ 4.3.4. W9 セッション上の起動
        - ✅ 4.3.5. W10 段階 2 の文書と確認 (`docs/functional-spec/session.md` ほか)
    - ✅ 4.4. 段階 3 (サービスの OS イベントの拡張と移行)
        - ✅ 4.4.1. W11 testfw の mock (段階 3)
        - ✅ 4.4.2. W12 サービスの OS イベントの拡張と移行 (`prod/include/cplat/service/service.h`、`service_session_users.c`、`service_windows.c`、`service_linux_events.c`、サービスのテスト、`app/service-sample`。着手の直前に並行案件との排他を確認)
        - ✅ 4.4.3. W13 段階 3 の文書と確認 (`docs/functional-spec/service.md`、`docs/service-events.md`、`docs/api-cheatsheet.md`)
    - ✅ 4.5. W14 実機での手動の検証 (`docs/account-session-manual-verification.md` の作成、M1 から M9 の実施と結果の記録。Linux で実施できない項目と Windows の項目は BL-002)
    - ✅ 4.6. W15 全体の確認 (Linux と Windows の `make` と `make test`、内容のある `.warn` の確認、`check_functional_spec.py`、`text_style_jp.py`)
    - ✅ 4.7. 正本ドキュメントおよびコード コメントへの永続的な知見の反映の確認 (最終仕様の「知見の反映計画」の表との照合)
    - ✅ 4.8. 受入条件への適合確認 (全作業の完了確認)
    - ✅ 4.9. 簡易 ADR の最終確認 (各決定が案件終了時点の決定を示し、経緯が時系列にそろっていることの確認)
    - ✅ 4.10. 残課題一覧 (`261130-cplat-account-session-backlog.md`) の再構築と整理
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 対話セッションにおける成果物の承認の受付 (「承認」または「完了」の受領によるスキル完了) (2026-12-04、ユーザーが対話で承認)

## 対象と参照資料

依頼の源泉: ユーザーの指示 (2026-11-30 の対話。主エージェントを経由)。「`app/cplat/docs/prompts/current/cplat-account-session-discussion.md` を、最新のスキルで再生成して」。この段階では検討段階 (第 1 ゲートのための文書) だけを作成し、実装はしません。

対象成果物: cplat (`app/cplat`) の機能仕様、公開ヘッダー、実装、`mock_cplat`、テスト、関連文書。あわせて、`framework/testfw` の mock と、サービスの OS イベントを使う `app/service-sample`。

今回の対象範囲: ユーザーとグループの識別子の抽象化、名前との相互変換、実ユーザーと実効ユーザーの取得、別ユーザーとしてのプロセスの起動に使う資格 (トークン)、ログイン セッションの列挙、セッション上での GUI プロセスの起動 (ログイン中のユーザーと任意のユーザー)、サービスへのセッション変化の通知。サインイン画面 (ログオン前) への表示は対象外です ([LADR-001](261130-cplat-account-session-lightadr.md#ladr-001-案件の目的と範囲))。

書き込み可能な検討文書 (フェーズ 1 の範囲):

- この文書
- 検討用 Markdown (`261130-cplat-account-session-discussion.md`)
- 簡易 ADR (`261130-cplat-account-session-lightadr.md`)
- 残課題一覧 (`261130-cplat-account-session-backlog.md`。最初の項目が生じた時点で作成)

参照資料と版 (いずれも 2026-11-30 の作業ツリー。親リポジトリ f3728a03、cplat 4fba2fb8、testfw 5778b41):

Table: 参照資料と確認した内容

| 資料 | 確認した内容 |
| --- | --- |
| 旧版 `cplat-account-session-discussion.md` (cplat 7ae79294 で追加、f173bdb5 が最終の変更。porter 855752f で最初に追加) | ユーザーの要求 R-001 から R-007、技術的な制約 T-001 から T-008、設計試案、未確認事項 V-001 から V-006、質問 Q-001 から Q-024 (すべて未回答、ユーザーの記入なし) |
| `../past/261127-service-commonization-*.md` | LADR-005 (libsystemd の直接リンクと `libmock_systemd.a`)、LADR-007 (サービス API は `cplat_error *detail_out` を持たない)、LADR-012 (account-session の案件に依存しない)、LADR-013 (検証範囲) |
| [261130-cplat-service-backlog.md](../past/261130-cplat-service-backlog.md) | BL-001 (サービス基盤 API の実機での動作確認。未着手) |
| `261129-clock-time-types-overview.md` | 最終仕様の版 1 を承認済みで実装中 (CURRENT は 4.2.4 のレビュー)。待機は `cplat_timespan` に統一済み (cplat 4fba2fb8) |
| `prod/include/cplat/service/service.h`、`prod/libsrc/cplat/service/` | セッションのイベントの型と配送経路 (「調査で判明した事実」を参照) |
| `prod/include/cplat/runtime/process.h`、`elevated_process.h` | `cplat_process_options` の構成、`cplat_process_start()`、`cplat_process_wait(cplat_timespan)`、昇格の判定 |
| `prod/include/cplat/base/result.h` | `CPLAT_ERR_UNSUPPORTED`、`CPLAT_ERR_PERMISSION_DENIED`、`CPLAT_ERR_NOT_FOUND`、`CPLAT_ERR_IDENTITY_MISMATCH` などの既存のコード |
| `docs/api-cheatsheet.md`、`prod/include/cplat/` | アカウントとセッションを扱う既存の API の有無 |
| `docs/functional-spec/runtime.md`、`service.md`、`docs/functional-spec-guideline.md` | CPLAT-RUNTIME-FUNC-004、005、適用範囲外の「Linux での権限昇格手段の提供」、CPLAT-SERVICE-FUNC-006 |
| `docs/link-policy.md`、`prod/libsrc/cplat/makepart.mk` | Linux のリンク先 (`systemd` を含む)、Windows のリンク ライブラリの指定方法 |
| `docs/coding-guideline.md` | 結果コードと `cplat_error`、`detail_out` を設ける条件 |
| `framework/testfw/include/mock_systemd.h`、`include_override/systemd/` | mock にしている libsystemd の関数の範囲 |
| `AGENTS.md` (リポジトリ ルートと cplat) | 公開 API と api-cheatsheet、exportTest、`mock_cplat`、機能仕様の同期の規則 |

## 調査で判明した事実

### サービス基盤の案件の完了による変化

- cplat にサービス基盤 API ([service.h](../../../prod/include/cplat/service/service.h)、`prod/libsrc/cplat/service/`) が入りました。`cplat_service_run()` は、Windows では cplat の中で制御ハンドラーを持ち、利用側が `on_event` を登録した場合に `SERVICE_ACCEPT_POWEREVENT`、`SERVICE_ACCEPT_SESSIONCHANGE`、`SERVICE_ACCEPT_PRESHUTDOWN` を指定しています。旧版の技術的な制約 T-006 の後半 (「cplat は制御ハンドラーを持たないため、利用側からの転送が必要」) は、cplat のサービス API を使う場合には成り立ちません。
- サービスの OS イベントは、`CPLAT_SERVICE_EVENT_SESSION_LOGON` と `CPLAT_SERVICE_EVENT_SESSION_LOGOFF` を含みます。付加情報 `cplat_service_event_info` はセッション ID を `const char *session_id` で持ち、コールバックから戻ると無効になります。ユーザーの識別は持ちません。
    - Windows: `WTS_SESSION_LOGON` と `WTS_SESSION_LOGOFF` だけを配送し、`dwSessionId` を 10 進の文字列にしています。接続、切断、ロック、ロック解除の通知は捨てています。
    - Linux: イベント監視スレッドが `sd_bus_open_system()` で接続し、logind の `SessionNew` と `SessionRemoved` を `sd_bus_match_signal()` で購読しています。シグナルの引数は `so` (セッション ID の文字列とオブジェクト パス) です。
    - 利用側は `app/service-sample/prod/src/cmd/service-sample/service-sample-impl.c` の 1 か所で、セッション ID をログへ出力しています。
- Linux の `libcplat.so` は libsystemd を直接リンクしています (`LIBS += systemd`、`pkg-config --exists libsystemd` の検査)。`docs/link-policy.md` に記載済みです。旧版の Q-017 の論点 (`dlopen()` かリンクか) は、この決定で解消しました。
- testfw に `libmock_systemd.a` があります。mock の対象は sd-event、`sd_notify`、`sd_watchdog_enabled`、sd-bus のメッセージ操作の一部 (`sd_bus_message_new_method_call`、`sd_bus_message_append_basic`、`sd_bus_message_read_basic`、`sd_bus_call`、`sd_bus_call_async` など) です。sd-login の関数、`sd_bus_open_system`、`sd_bus_match_signal`、`sd_bus_message_read` は対象外です。`include_override/systemd/` には `sd-bus.h`、`sd-daemon.h`、`sd-event.h` があり、`sd-login.h` はありません。
- サービス API は `cplat_error *detail_out` を持たず、戻り値、`cplat_error_get_last()`、トレーサーで詳細を伝えます (サービス基盤の案件の LADR-007)。cplat の規範は、分類済みの結果コードでは失われる詳細が必要な API に `detail_out` を設けるよう定めています。
- サービス基盤の案件は、account-session の案件に依存せず自己完結で進めると決めました (LADR-012)。その時点で懸念した libsystemd の動的ローダーの共有は、直接リンクへの変更で不要になりました。

### cplat の現在の API

- アカウント (uid、gid、SID、ユーザー名) とログイン セッションを扱う公開 API はありません。`api-cheatsheet.md` の該当は、管理者権限の判定 (`cplat_elevated_process_is_elevated()`) と、サービスの OS イベントだけです。`etw.h` の `cplat_etw_session_*` は ETW のトレース セッションで、ログイン セッションとは無関係です。
- `cplat_process_start(const cplat_process_options *options, cplat_process **process_out)` は `detail_out` を持ちません。`cplat_process_wait()` と `cplat_process_run_sync()` は、待機時間を `cplat_timespan` で受け取ります。
- `cplat_process_options` を使う箇所 (`bench-tracer.c`、`service_linux.c`、process-orchestration-sample の `orchestrator-parent/main.c`、各テスト) は、いずれもゼロ初期化しています。
- Windows のリンク ライブラリは、ソースの `#pragma comment(lib, ...)` で指定しています (`windows_sdk.h` の Advapi32.lib、`elevated_process.c` の Shell32.lib など)。旧版の未確認事項 V-006 は、この確認で解消しました。

### clock-time-types の案件との関係

- clock-time-types の案件は、実装と CI の確認を終え、第 3 ゲート (成果物の承認) を待っています (2026-12-01 時点)。型の導入と待機の `cplat_timespan` への統一は cplat 4fba2fb8 でコミット済みで、CI の修正は cplat 034b5858 までにコミット済みです。
- この案件の API は、待機時間を持つ場合に `cplat_timespan` を使います。旧版の試案の `int timeout_ms` は使いません。[Q-018](261130-cplat-account-session-discussion.md#q-018-サービス以外のプロセスへのセッション変化の通知) の回答 (C: 提供不要) により、独立した通知の取り出しの待機はなくなりました。既存の `cplat_process_wait()` と `cplat_service_wait_for_stop()` 以外に、この案件で待機を持つ API はありません。
- ログオンの時刻などの時刻の値は、今回の範囲に含めていません。含める場合は `cplat_utc_time` を使います。
- 最終仕様の作成 (3.1) の前に、clock-time-types の案件の完了を確認します (WBS 2.3。「最終仕様の作成の保留と再開の条件」)。

### Windows のマージ後の再確認 (2026-12-01)

Windows 側の変更を取り込んだ main (ルート d9201f97、cplat 8a6caad2、porter 672da04、cjson 02d5fab、testfw 5778b41) で、この文書の「調査で判明した事実」「技術的な制約」と、検討用 Markdown の各 Q の **Context** が前提にしている事実を確かめ直しました。

- Windows 側の cplat の変更 (20efdee1、9980715e、192376be と取り込みのマージ) は、Doxygen の誘導マーカーの統一、static 関数の説明の前方宣言への移動、clang-format による整形、関数の並べ替えでした。公開ヘッダーの関数、型、列挙子、シグネチャの変更はありません。
- `service.h` のセッションのイベントと `const char *session_id`、`service_windows.c` の `WTS_SESSION_LOGON` と `WTS_SESSION_LOGOFF` だけの配送と 10 進の文字列化、`service_linux_events.c` の `sd_bus_open_system()`、`sd_bus_match_signal()` と `"so"` の読み取りは、変わっていません。
- `cplat_process_start()` と `cplat_process_options` の形、ゼロ初期化している呼び出し元 3 か所 (`bench-tracer.c`、`service_linux.c`、`orchestrator-parent/main.c`)、`#pragma comment(lib, ...)` の指定、`result.h` の結果コード、Linux の libsystemd の直接リンク、testfw の `libmock_systemd.a` の対象範囲は、変わっていません。
- `service-sample-impl.c` のセッション ID の利用箇所も変わっていません (`app/service-sample` の変更は、`service-sample.c` の誘導マーカーの文言だけです)。
- 回答済みの判断を覆しうるずれはありません。検討用 Markdown への質問の追加は不要です。
- 精度の補足として、Windows の `SERVICE_ACCEPT_SESSIONCHANGE` などの指定は、利用側が `on_event` を登録した場合だけです。この条件は再確認の前のコード (cplat 4fba2fb8) でも同じで、[Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路) の判断 (サービスの OS イベントの拡張) に影響しないため、この文書の記載だけを改めました。

### 再開時の前提の読み直し (2026-12-01)

clock-time-types の案件の第 3 ゲート通過 (2026-12-01 19:28) を受けて、ルート d9201f97、cplat 8a6caad2、testfw 5778b41 の作業ツリーで前提を読み直しました (WBS 2.4)。行番号は、この時点のものです。

Table: 最終仕様が前提にするソースの位置

| ファイル (cplat のルートからの相対パス) | 位置 | 内容 |
| --- | --- | --- |
| `prod/include/cplat/runtime/process.h` | 130 行目から 138 行目 | `cplat_process_options` (末尾は `stderr_spec`) |
| 同上 | 170、188、275 行目 | `cplat_process_start()`、`cplat_process_wait(cplat_process *, cplat_timespan)`、`cplat_process_run_sync(const cplat_process_options *, cplat_timespan, int *)` |
| `prod/libsrc/cplat/runtime/process.c` (2402 行) | 96 行目から 107 行目 | `struct cplat_process` |
| 同上 | 585 行目から 765 行目 | `cplat_process_start()` (Linux の `fork()` は 619 行目、Windows の `CreateProcessW` は 738 行目。Windows は `STARTUPINFOEXW` と `PROC_THREAD_ATTRIBUTE_HANDLE_LIST` を使う) |
| 同上 | 864 行目から 878 行目、1484 行目から 1507 行目 | `cplat_process_dispose()`、Linux の子プロセス側の `run_child_process()` |
| `prod/include/cplat/service/service.h` | 137 行目から 149 行目、154 行目から 161 行目 | `cplat_service_event_type`、`cplat_service_event_info` (`type`、`pad`、`const char *session_id`) |
| 同上 | 223 行目から 234 行目 | `cplat_service_install_options` (この案件は変更しない) |
| `prod/libsrc/cplat/service/service_windows.c` | 49、663 行目から 678 行目、715 行目から 738 行目 | `SVC_SESSION_ID_TEXT_SIZE`、`accepted_controls()`、`handle_session_change()` |
| `prod/libsrc/cplat/service/service_linux_events.c` | 728 行目から 758 行目、929 行目から 995 行目 | `dispatch_session_signal()` と 2 つのハンドラー、`setup_bus_monitoring()` (`SessionNew` は 963 行目、`SessionRemoved` は 972 行目) |
| `../service-sample/prod/src/cmd/service-sample/service-sample-impl.c` | 116 行目から 122 行目 | セッション ID のログ出力 |

- **時刻型の移行との関係**: 待機は `cplat_timespan` に統一済みです。この案件が追加する API に、待機時間と時刻の値はありません。時刻型の移行に合わせる箇所はありません。
- **`cplat_process_options` の呼び出し元**: `bench-tracer.c` の 305 行目、`service_linux.c` の 655 行目、`orchestrator-parent/main.c` の 580 行目の 3 か所で、変わっていません。
- **テストの現状**: `service_linux_events.c` のセッションのシグナルのハンドラーは、`sd_bus_message_read()` が mock の対象外のため、単体テストがハンドラーを通していません (`serviceLinuxTest` は `test_svc_linux_events_dispatch_event()` で配送だけを確認)。`serviceWindowsTest` には、セッションの変化のテストがありません。段階 3 で、テストの入口 (`*.inject.c`) と mock を追加します。
- **testfw の mock の現状**: Windows は `mock_windows.h` に `GetTokenInformation`、`ProcessIdToSessionId`、`CreateProcessW`、`CloseHandle` などがあり、WTS、トークンの複製とログオン、アカウントの検索、ユーザー環境の関数はありません。override ヘッダーは `windows.h`、`shellapi.h`、`bcrypt.h` などで、`wtsapi32.h`、`userenv.h`、`sddl.h`、`ntsecapi.h` はありません。Linux は `mock_unistd.h` に `geteuid`、`fork`、`execve` があり、`getuid`、`setresuid`、`setresgid`、`setgroups` と、`pwd.h`、`grp.h` の関数はありません。
- **テスト ディレクトリの複製**: `test/src/libcplatTest/runtime/processTest/process.c` などは、ビルドがテスト ディレクトリへ引き込んだ製品ソースの複製 (または記号リンク) です。編集の対象は `prod/` の側だけです。
- **決定に影響するずれ**: Windows のサービス (セッション 0) は、対象のセッションのウィンドウ ステーションを開けません (`OpenWindowStationW` の説明)。[Q-012](261130-cplat-account-session-discussion.md#q-012-別ユーザーの-gui-へのデスクトップのアクセス権の付与) と [Q-013](261130-cplat-account-session-discussion.md#q-013-デスクトップのアクセス権の後始末) が前提にした方式をそのままでは実現できないため、[Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) を追加しました。あわせて、設計試案にあって版 1 で採否を確認していなかった Windows の S4U ログオンを、[Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) で確認します。
- **判断を要しないずれ (最終仕様に反映)**:
    - `CreateProcessWithTokenW` は、トークンのセッションではなく呼び出し元のセッションでプロセスを起動します。セッション上の起動は `CreateProcessAsUserW` だけを使い、[Q-008](261130-cplat-account-session-discussion.md#q-008-windows-でトークンを指定する起動-api-の順序) の順序はセッションを指定しない `cplat_process_start()` にだけ適用します。
    - `CreateProcessWithTokenW` と `CreateProcessWithLogonW` は、コマンド ラインが 1024 文字までです。該当する経路では、超える指定を起動の前に拒否します。

### 着手時の前提の確認 (2026-12-02)

clock-time-types の継続の案件のコミット (cplat 414f5713 と同じ内容の作業ツリーの e01805d2、466e7bb4) を含む作業ツリーで、最終仕様の前提を確かめました。

- `cplat_process_options` は 130 行目から 138 行目で末尾が `stderr_spec`、`cplat_process_start()` は 170 行目で、最終仕様のとおりです。`process.c` は 2402 行で、`struct cplat_process` は 100 行目、`run_child_process()` は 1484 行目 (前方宣言は 260 行目) です。行のずれだけで、読み替えで足ります。
- `service.h` の `cplat_service_event_type` (137 行目から 149 行目) と `cplat_service_event_info` (154 行目から 161 行目。`pad` と `const char *session_id`) は変わっていません。`cplat_service_install_options` は clock-time-types の継続の案件で時間の項目が `cplat_timespan_setting` に移りましたが、この案件はこの構造体を変更しません。
- `service_windows.c` の `SVC_SESSION_ID_TEXT_SIZE` は 50 行目、`static_assert` は 64 行目、`accepted_controls()` は 683 行目、`handle_session_change()` は 735 行目です。`service_linux_events.c` の `sd_bus_message_read()` は 703、719、734 行目、`dispatch_session_signal()` は 728 行目、`setup_bus_monitoring()` は 929 行目で、最終仕様のとおりです。
- 判断を要するずれはありません。
- W0 (実機での事前の確認) は、利用できる環境で実施できません。Windows 側の実機は、管理者権限がなく、ドメインに参加しておらず、別の一般ユーザーもいないため、LocalSystem での実行 (P1 から P5、P7)、昇格した管理者と別ユーザーのパスワード (P6) を用意できません。Linux は WSL で、GNOME のセッションがないため P8 と P9 を実施できません。自走の指示 (実現できない仕様は残課題へ送って先へ進む) に従い、各項目の「期待」が成り立つ前提で、最終仕様の既定の指定のとおりに実装し、単体テスト (mock) で検証します。実機の確認は、W14 とあわせて残課題 [BL-002](261130-cplat-account-session-backlog.md#bl-002-実機での事前の確認-w0-と手動の検証-w14-の未実施) に記録しました。期待と異なる結果が出た場合は、W0 の表の「許す変更」の範囲で直します。

### S4U ログオンの調査 (2026-12-01)

[Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) の回答 (A: 含める) を受けて、Microsoft Learn の記述を確かめました。

Table: S4U ログオンについて確認できた事実と出典

| 事実 | 出典 |
| --- | --- |
| `LsaLogonUser` は、認証に成功すると新しいログオン セッションを作り、ユーザーのトークンを返します。ログオンの種別が Interactive または Batch の場合は主トークン、Network の場合は偽装トークンを作ります | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsalogonuser |
| `LsaLogonUser` の呼び出し元に `SeTcbPrivilege` が要るのは、サブ認証パッケージを使う場合、`KERB_S4U_LOGON` で偽装トークンを求める場合、`LocalGroups` が NULL でない場合です。`SeTcbPrivilege` が要らない場合は `LsaConnectUntrusted` でハンドルを得ます | 同上 |
| `KERB_S4U_LOGON` (ドメインのアカウント向け) の条件: 呼び出し元がドメインのアカウントであること (ドメインに参加した PC の LocalSystem を含む)。サービスのアカウントが偽装トークンを得るには `SeTcbPrivilege` が要り、ない場合は識別用のトークンになること。呼び出し元が、対象のユーザーの所属グループを読めること | 同上 |
| `KERB_S4U_LOGON` の構造: `MessageType` (`KerbS4ULogon`)、`Flags` (`KERB_S4U_LOGON_FLAG_CHECK_LOGONHOURS` 0x2、`KERB_S4U_LOGON_FLAG_IDENTIFY` 0x8)、`ClientUpn` (NULL 不可)、`ClientRealm` (不明なら NULL 可)。文字列の領域は、構造体に続く連続したメモリに置きます。対応 OS の欄は「Minimum supported client: None supported」「Minimum supported server: Windows Server 2003」です | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/ns-ntsecapi-kerb_s4u_logon |
| MSV1_0 (ローカル アカウントを扱う認証パッケージ) のログオンの種別に `MsV1_0S4ULogon` (値 12) があります。Windows Vista と Windows Server 2003 SP2 以前では使えません (Windows 7 と Windows Server 2008 R2 以降で使えます) | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/ne-ntsecapi-msv1_0_logon_submit_type |
| `LsaRegisterLogonProcess` は `SeTcbPrivilege` を持つ呼び出し元だけが使えます (持たない場合は `STATUS_PORT_CONNECTION_REFUSED`)。ログオン プロセスの名前は 127 バイトまでです。NTSTATUS は `LsaNtStatusToWinError` で Windows のエラー コードへ変換します。ライブラリは Secur32.lib です | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsaregisterlogonprocess |
| `LsaLogonUser` の `LocalGroups` は、「認証したユーザーのトークンへ追加するグループの一覧」です。S4U のログオンで使えないという記述はありません | https://learn.microsoft.com/en-us/windows/win32/api/ntsecapi/nf-ntsecapi-lsalogonuser |

確認できなかった事項 (未確認として扱い、実機で確認します):

- ローカル アカウント向けの構造体 `MSV1_0_S4U_LOGON` のページ (`ns-ntsecapi-msv1_0_s4u_logon`) は、取得時に HTTP 404 でした。メンバーの構成は Windows SDK の `ntsecapi.h` の定義に従い、実機で確認します (V-011)。
- S4U で指定できるログオンの種別と、得たトークンを主トークンへ変えて起動に使えること (V-011)。
- S4U のトークンの制約 (ネットワーク資源、DPAPI、EFS) の範囲 (V-003)。記述で確認できたのは、S4U がパスワードを使わないログオンであることまでです。
- [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) の案 A と [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) の案 A の組み合わせ (S4U のログオンに `LocalGroups` を指定する) が成り立つこと (V-012)。記述は、`LocalGroups` を S4U と併用できないとはしていませんが、併用できるとも明記していません。

組み合わせの扱い: 記述の上では矛盾がなく、成否は実機でしか確かめられません。[Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) の V-009 と同じく、該当する実装の前に実機で確認し、成り立たない場合は実装せずに質問へ戻します。この条件を最終仕様の作業単位に置きます。現時点で、ユーザーの判断が要る未決事項はありません。

### 並行案件との重なり (2026-12-01)

同じファイルを変更する予定の案件が 2 つあります。どちらも変更する箇所は重なりません。

Table: 並行案件が変更する箇所と、この案件の変更する箇所

| 並行案件 | 状態 (2026-12-01) | 並行案件の変更 | この案件の変更 (段階) |
| --- | --- | --- | --- |
| `261201-clock-time-types-followup` (cplat。BL-101) | 最終仕様の承認待ち (第 2 ゲート。2026-12-01 19:47 に最終仕様を作成) | `service.h` の `cplat_service_install_options` (223 行目から 234 行目) の時間の項目の型、`service_internal.h`、`service_linux.c`、`service_windows.c` の既定値の解決、サービスの単体テスト、`docs/service-events.md`、`docs/api-cheatsheet.md`、`docs/functional-spec/service.md` | `service.h` の `cplat_service_event_type` と `cplat_service_event_info` (137 行目から 161 行目)、`service_windows.c` のセッションの変化の処理、`service_linux_events.c`、同じ単体テストと文書、`app/service-sample` (段階 3) |
| `261128-reorder-topdown-conditional-blocks` (`app/general`。作業単位 W7) | 最終仕様の承認待ち (第 2 ゲート) | `process.c` の `#define NAME_MAX 255` (1300 行目) を、998 行目から始まる分岐の外へ移す 4 行の移動 | `process.c` の `struct cplat_process`、`cplat_process_start()`、`cplat_process_dispose()`、`run_child_process()` (段階 1) |

- **順序の扱い**: 先後の決まりは設けず、同じファイルを同時に編集しない排他の規則にそろえます。
    - `261201-clock-time-types-followup` の最終仕様は、この案件との関係を「同じファイルを同時に編集しない。一方の案件の該当する作業が検証とコミットまで終わってから、他方が同じファイルの作業に着手する。先に着手した側を先に終える。後から着手する側は、関数名、型名、項目名で位置を特定する」と定めています。この案件の最終仕様も同じ規則を採ります。重なるファイルは `service.h`、`service_windows.c`、`api-cheatsheet.md`、`service-events.md`、`functional-spec/service.md`、サービスの単体テストです。
    - `261128-reorder-topdown-conditional-blocks` の最終仕様は、この案件の進行を着手の条件に含めず、対象のファイルに未コミットの変更がないことを着手の直前に確かめる、としています (同案件の Q-009 の回答)。この案件も、`process.c` を変更する作業単位の着手の直前に同じ確認をします。
    - この案件の最終仕様は、変更する箇所を行番号に加えて関数名と型名で示し、受入条件にファイル全体の差分の行数を使いません。
- **`process.c` での注意**: 並行案件は、前処理の分岐の中で関数定義とそれ以外の要素 (マクロ、変数) が混在する箇所を検査で検出するようにします。この案件は、分岐の中の関数定義の並びにマクロと変数を加えません。
- 先後を決める必要がある事情 (同じ箇所の変更、片方の受入条件がもう片方の変更で成り立たなくなること) は、見つかっていません。事情が変わった場合は、質問として確認します。

## 質問にしない前提

次の事項は、ユーザーの指示、確定済みの決定、または調査の結果から定まるため、質問にしていません。異なる場合はお知らせください。

- **成果物は cplat だけに実装します** (旧版の Q-001)。旧版の要求 R-007 は検討文書を porter に置くとしていましたが、文書は 2026-11-09 に cplat へ移されています (cplat 7ae79294)。porter はユーザー識別とセッションの機能を使っておらず、利用者とする要求も示されていません。
- **Linux の libsystemd は直接リンクします** (旧版の Q-017)。サービス基盤の案件の決定 (LADR-005) を引き継ぎます ([LADR-004](261130-cplat-account-session-lightadr.md#ladr-004-linux-の-libsystemd-への依存方式))。新しく使う sd-login と sd-bus の関数は、`libmock_systemd.a` に mock を追加します。
- **新しく使う OS の API には testfw の mock を用意します** ([LADR-003](261130-cplat-account-session-lightadr.md#ladr-003-推奨の方針と実装の条件))。Linux の ID の切り替え (`setresuid()`、`setresgid()`、`setgroups()`)、名前の解決 (`getpwnam_r()` など)、Windows の WTS、トークン、userenv、ACL の関数が対象です。
- **既存の箇所の移行を先送りしません** ([LADR-003](261130-cplat-account-session-lightadr.md#ladr-003-推奨の方針と実装の条件))。セッション識別子の型 ([Q-005](261130-cplat-account-session-discussion.md#q-005-セッション識別子の表現形式)) やサービスの OS イベントの拡張 ([Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路)) でサービスの公開ヘッダーが変わる場合は、`app/service-sample` も同じ案件で移行します。
- **待機時間は `cplat_timespan`、時刻は `cplat_utc_time` を使います**。clock-time-types の案件の決定に従います。
- **`cplat_error *detail_out` の有無は、cplat の規範に従って関数ごとに決めます**。OS の詳細 (Windows の `ERROR_NONE_MAPPED` と、ほかの失敗の区別など) が利用側に必要な関数には設け、そうでない関数には設けません。関数ごとの採否は最終仕様で示し、第 2 ゲートで確認します。
- **結果コードの細目は最終仕様で示し、第 2 ゲートで確認します** (旧版の Q-006、Q-022)。最終仕様では、次の対応を示す予定です。
    - 名前の検索で、指定した種別 (ユーザー) と異なる種別 (グループ) が見つかった場合は `CPLAT_ERR_NOT_FOUND` を返し、`cplat_error` に OS の詳細を残します。Linux はユーザーとグループの名前空間が別で、同じ状況が「見つからない」になるため、両 OS で同じコードにそろいます。
    - ログオン前のセッション (ユーザーがいないセッション) を起動先に指定した場合は `CPLAT_ERR_NOT_FOUND` を返します。ログオンの通知と起動の間にユーザーがログオフした場合と同じコードにそろいます。
- **管理者権限の判定は既存の API を使います**。UAC で昇格してもユーザーの SID は変わらないため (旧版の T-002)、アカウントの識別子から特権の有無は判定しません。判定には既存の `cplat_elevated_process_is_elevated()` を使い、同じ目的の API は追加しません。

## 技術的な制約

次の事項は、ユーザーの判断ではなく OS の仕様に由来する制約です。旧版の T-001 から T-008 を引き継ぎ、現在のコードに合わせて T-006 を改めています。

Table: 設計の前提となる技術的な制約

| ID | 技術的な制約 | 根拠 |
| --- | --- | --- |
| T-001 | SID は可変長で、最大長は `SECURITY_MAX_SID_SIZE` (68 [byte]) です。 | Windows SDK `winnt.h` |
| T-002 | UAC で昇格してもユーザーの SID は変わりません。特権の有無は SID からは判定できません。 | Windows のアクセス トークンの仕様 |
| T-003 | `CreateProcessWithLogonW` は LocalSystem から呼び出せません。呼び出し元のトークンにログオン SID が必要なためです。 | Microsoft Learn の `CreateProcessWithLogonW` の Remarks |
| T-004 | `WTSQueryUserToken` は、`SeTcbPrivilege` を持つ LocalSystem から呼び出す必要があります。 | Microsoft Learn の `WTSQueryUserToken` |
| T-005 | トークンの所属セッションを `SetTokenInformation(TokenSessionId)` で変更するには `SeTcbPrivilege` が必要です。 | Microsoft Learn の `SetTokenInformation` |
| T-006 | `SERVICE_CONTROL_SESSIONCHANGE` はサービスの制御ハンドラー (`HandlerEx`) にだけ届き、受け取るには `SERVICE_ACCEPT_SESSIONCHANGE` を指定する必要があります。cplat の `cplat_service_run()` は、cplat の中で制御ハンドラーを持ち、`on_event` が登録されている場合にこの指定をしています。 | Microsoft Learn の `HandlerEx`、cplat `service_windows.c` |
| T-007 | Linux の `fork()` 後の子プロセス (マルチスレッドのプロセス) では、非同期シグナル安全な関数だけを呼び出せます。`initgroups()` は NSS を読むため使えず、補助グループは親の側で解決しておく必要があります。 | POSIX `fork()`、cplat `process.c` の既存のコメント |
| T-008 | Linux で別ユーザーとして起動するには、呼び出し側が root、または `CAP_SETUID` と `CAP_SETGID` を持つ必要があります。 | Linux `setuid(2)`、`capabilities(7)` |
| T-009 | Linux の logind のセッション ID は文字列です (`"2"`、`"c1"` など)。`SessionNew` と `SessionRemoved` のシグナルは、ID を `s` 型で渡します。 | logind の D-Bus API (`org.freedesktop.login1`)、cplat `service_linux_events.c` |

## 技術的な未確認事項

AI が確証を持てない事実です。最終仕様の作成前、または該当する実装段階の前に確認します (WBS 2.5)。確認の結果で質問の推奨や選択肢の前提が変わる場合は、新しい Q-ID で確認し直します。旧版の V-001 から V-005 を引き継ぎ、V-006 は解消、V-007 と V-008 を追加しました。2026-12-01 の机上の確認で V-007 と V-008 を解消し、V-009 から V-012 を追加しました。

Table: 技術的な未確認事項

| ID | 未確認事項 | 影響する Q | 確認方法 |
| --- | --- | --- | --- |
| V-001 | `CreateProcessWithLogonW` と `CreateProcessWithTokenW` で、`STARTF_USESTDHANDLES` による標準入出力の指定 (`CPLAT_PROCESS_STDIO_NATIVE_HANDLE`) が `CreateProcessW` と同じように働くか。机上の確認 (2026-12-01): 両関数の説明は「the standard handle fields are copied unchanged to the child process without validation」とするだけで、ハンドルの継承は保証していません。`CreateProcessWithLogonW` は `STARTUPINFOEX` (継承するハンドルの一覧) を受け取りません。両関数ともコマンド ラインは 1024 文字までです。実機での確認が残ります | [Q-008](261130-cplat-account-session-discussion.md#q-008-windows-でトークンを指定する起動-api-の順序)、[Q-009](261130-cplat-account-session-discussion.md#q-009-資格情報を指定する起動の提供) | Windows 実機でパイプを渡す試験 |
| V-002 | (不要) セッション 0 で動くサービスから、メッセージ専用のウィンドウと `WTSRegisterSessionNotification(NOTIFY_FOR_ALL_SESSIONS)` で通知を受け取れるか | [Q-018](261130-cplat-account-session-discussion.md#q-018-サービス以外のプロセスへのセッション変化の通知) | Q-018 の C (提供不要) により確認しない |
| V-003 | S4U ログオンで得たトークンで起動したプロセスが、ネットワーク資源、DPAPI、EFS へアクセスできない範囲 (利用側へ示す制約の確認) | [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) | ドメイン参加と非参加の Windows 実機での試験 |
| V-004 | ログオフの通知の時点で、Windows の `WTSQuerySessionInformation` と Linux の `sd_session_get_uid()` でユーザーを取得できるか (監視側でログオン時の値を記録する必要があるか) | [Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路) | Windows 実機と、systemd が動く Linux での試験 |
| V-005 | logind の `LockedHint` を、主要なデスクトップ環境 (GNOME、KDE) が設定するか | [Q-019](261130-cplat-account-session-discussion.md#q-019-linux-での画面ロックの通知) | 各環境での `loginctl show-session` の確認 |
| V-006 | (解消) Windows で追加が必要なリンク ライブラリの指定方法 | なし | cplat は `#pragma comment(lib, ...)` で指定している (「調査で判明した事実」) |
| V-007 | (解消) logind のセッション ID の最大長。机上の確認 (2026-12-01): systemd の `session_id_valid()` (`src/basic/login-util.c`) は、空でない英数字だけの文字列を有効とし、長さの上限を設けていません。固定長の型の大きさは上限からは決まらないため、最終仕様で大きさと、収まらない ID を受け取った場合の扱いを示します | [Q-005](261130-cplat-account-session-discussion.md#q-005-セッション識別子の表現形式) | 確認済み |
| V-008 | (机上は解消) Windows の接続と切断に対応する Linux の logind の変化。机上の確認 (2026-12-01): logind の D-Bus API の文書では、セッションの `Active` (前面にあるか)、`State`、`LockedHint` は変化の通知 (`PropertiesChanged`) を出し、`Id` と `Remote` は一定で通知を出しません。接続は `Active` が真になる変化、切断は偽になる変化に対応付けます。実際の通知の順序は、該当する実装段階 (段階 3) の前に systemd が動く Linux で確認します | [Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路) | systemd が動く Linux での試験 (`busctl monitor org.freedesktop.login1`) |
| V-009 | `LsaLogonUser` の `LocalGroups` に対象のセッションのログオン SID を指定して作ったトークンで、そのセッションの `winsta0\default` に描画できるか | [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) | Windows 実機 (LocalSystem のサービスと、別ユーザーのログイン セッション) での試験 |
| V-010 | Linux で、ログイン中のユーザーとして GUI を起動するために必要な環境変数 (`DISPLAY`、`WAYLAND_DISPLAY`、`XAUTHORITY`、`XDG_RUNTIME_DIR`、`DBUS_SESSION_BUS_ADDRESS`) を、サービスから取得できる範囲。sd-login が返すのは X11 の表示先 (`sd_session_get_display()`) などに限られます | [Q-015](261130-cplat-account-session-discussion.md#q-015-linux-でのセッション上の起動範囲) | GNOME (Wayland と X11) のセッションでの試験 |
| V-011 | S4U ログオンの呼び出し方と結果。(1) ローカル アカウントでは MSV1_0 のパッケージと `MSV1_0_S4U_LOGON`、ドメインのアカウントでは Kerberos のパッケージと `KERB_S4U_LOGON` で成功するか。(2) ログオンの種別に Network を指定して得たトークンを、`DuplicateTokenEx` で主トークンへ変えて `CreateProcessAsUserW` に使えるか。(3) `KERB_S4U_LOGON` のページは「Minimum supported client: None supported」としているが、Windows 10 と 11 のクライアントで使えるか | [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) | LocalSystem のサービスからの試験 (ドメイン参加と非参加の Windows 実機) |
| V-012 | S4U ログオンに `LocalGroups` (対象のセッションのログオン SID) を指定でき、得たトークンでそのセッションのデスクトップに描画できるか | [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方)、[Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) | V-009 と同じ環境で、パスワードによるログオンの代わりに S4U で試験 |

## 旧版の設計試案

旧版で AI が示した設計試案を、現在のコードに合わせて改めたものです。未合意であり、各要素の採否は Q で確認します。名前は仮で、[Q-003](261130-cplat-account-session-discussion.md#q-003-型と関数の名前の接頭辞) で確定します。旧版からは次の点を改めています。

- セッション ID を `uint32_t` から、文字列を持つ `cplat_session_id` に改めました ([Q-005](261130-cplat-account-session-discussion.md#q-005-セッション識別子の表現形式))。
- 独立した通知の監視オブジェクトと、利用側からの転送関数 (`feed_service_control`) を外し、サービスの OS イベントの拡張に改めました ([Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路))。
- `cplat_error *detail_out` は、関数ごとに cplat の規範に従って決めます (最終仕様で示します)。下の試案では省いています。

Table: 設計試案の層と役割

| 層 | 役割 | 主な要素 |
| --- | --- | --- |
| 識別 | ユーザーとグループを識別し、比較・保存する | `cplat_account_id` (固定長の値型) |
| 資格 | 別ユーザーとして起動するための資格を表す | `cplat_account_token` (ハンドル型) |
| セッション | ログイン セッションの列挙と状態の取得 | `cplat_session_id`、`cplat_session_info`、`cplat_session_enumerate()` |
| 起動 | 指定のセッション上で、指定のユーザーとしてプロセスを起動する | `cplat_process_options.identity`、`cplat_session_process_start()` |
| 通知 | サービスへセッションの変化を配送する | `cplat_service_event_type` と `cplat_service_event_info` の拡張 |

```c
/* 識別 (prod/include/cplat/account/account.h の試案) */
#define CPLAT_ACCOUNT_ID_MAX_BYTES 68 /* SECURITY_MAX_SID_SIZE に合わせる */

typedef enum cplat_account_kind { CPLAT_ACCOUNT_KIND_USER = 1, CPLAT_ACCOUNT_KIND_GROUP = 2 } cplat_account_kind;
typedef enum cplat_account_which {
    CPLAT_ACCOUNT_REAL      = 1, /* Linux: getuid / Windows: プロセスのトークン */
    CPLAT_ACCOUNT_EFFECTIVE = 2  /* Linux: geteuid / Windows: 偽装中ならスレッドのトークン、それ以外はプロセスのトークン */
} cplat_account_which;

typedef struct cplat_account_id {
    uint32_t kind;
    uint32_t size;                              /* value の有効バイト数 */
    uint8_t  value[CPLAT_ACCOUNT_ID_MAX_BYTES]; /* uid / gid または SID */
} cplat_account_id;

int cplat_account_get_current(cplat_account_which which, cplat_account_id *id_out);
int cplat_account_lookup_name(const char *name_utf8, cplat_account_kind kind, cplat_account_id *id_out);
int cplat_account_get_name(const cplat_account_id *id, char *name_out, size_t name_size);
int cplat_account_id_to_string(const cplat_account_id *id, char *text_out, size_t text_size);
int cplat_account_id_from_string(const char *text, cplat_account_kind kind, cplat_account_id *id_out);
int cplat_account_id_equals(const cplat_account_id *left, const cplat_account_id *right);
```

```c
/* 資格 (prod/include/cplat/account/account_token.h の試案) */
typedef struct cplat_account_token cplat_account_token;
typedef enum cplat_logon_type { CPLAT_LOGON_INTERACTIVE = 1, CPLAT_LOGON_BATCH = 2, CPLAT_LOGON_SERVICE = 3 } cplat_logon_type;

int  cplat_account_token_open_current(cplat_account_token **token_out);
int  cplat_account_token_logon(const char *name_utf8, const char *password_utf8, cplat_logon_type type,
                               cplat_account_token **token_out);                       /* Linux は Q-006 */
int  cplat_account_token_from_id(const cplat_account_id *id, cplat_account_token **token_out);
                               /* Linux: passwd と group から解決 / Windows: S4U (SeTcbPrivilege) */
int  cplat_account_token_get_id(const cplat_account_token *token, cplat_account_id *id_out);
int  cplat_account_token_open_session_user(const cplat_session_id *session_id, cplat_account_token **token_out);
int  cplat_account_token_bind_session(const cplat_account_token *source, const cplat_session_id *session_id,
                                      cplat_account_token **token_out);
void cplat_account_token_dispose(cplat_account_token *token);
```

```c
/* 起動ユーザーの指定 (prod/include/cplat/runtime/process.h の試案。Q-007 の案 A の場合) */
typedef enum cplat_process_identity_mode {
    CPLAT_PROCESS_IDENTITY_CURRENT    = 0, /* 既定。現在のユーザー */
    CPLAT_PROCESS_IDENTITY_TOKEN      = 1, /* token で起動 */
    CPLAT_PROCESS_IDENTITY_CREDENTIAL = 2  /* name と password で起動 (Q-009) */
} cplat_process_identity_mode;

typedef struct cplat_process_identity {
    cplat_process_identity_mode mode;
    unsigned int flags;               /* LOAD_PROFILE / USER_ENVIRONMENT (Q-014) */
    const cplat_account_token *token; /* 所有権は移動しない */
    const char *name;
    const char *password;
} cplat_process_identity;
/* cplat_process_options の末尾に cplat_process_identity identity; を追加する (ゼロ初期化で従来どおり) */
```

```c
/* セッションとセッション上の起動 (prod/include/cplat/session/ の試案) */
typedef struct cplat_session_id { char text[CPLAT_SESSION_ID_TEXT_SIZE]; } cplat_session_id; /* 大きさは V-007 */

typedef enum cplat_session_state {
    CPLAT_SESSION_STATE_ACTIVE = 1, CPLAT_SESSION_STATE_DISCONNECTED = 2,
    CPLAT_SESSION_STATE_NO_USER = 3, CPLAT_SESSION_STATE_OTHER = 4
} cplat_session_state;

typedef struct cplat_session_info {
    cplat_session_id session_id;
    uint32_t state;
    uint32_t flags;        /* CONSOLE / REMOTE */
    cplat_account_id user; /* NO_USER のときは kind = 0 */
} cplat_session_info;

int cplat_session_enumerate(cplat_session_info *sessions_out, size_t capacity, size_t *count_out);
int cplat_session_get_active_console(cplat_session_id *session_id_out);

typedef enum cplat_session_run_as {
    CPLAT_SESSION_RUN_AS_SESSION_USER = 1, /* そのセッションのログイン ユーザー */
    CPLAT_SESSION_RUN_AS_TOKEN        = 2  /* 任意のユーザー */
} cplat_session_run_as;

typedef struct cplat_session_process_options {
    cplat_session_id session_id;
    uint32_t run_as;
    uint32_t flags;                   /* Q-012、Q-014 */
    const cplat_account_token *token;
    const char *desktop;              /* NULL なら "winsta0\\default" */
    cplat_process_options process;
} cplat_session_process_options;

int cplat_session_process_start(const cplat_session_process_options *options, cplat_process **process_out);
```

```c
/* 通知 (prod/include/cplat/service/service.h の拡張の試案。Q-017 の案 A の場合) */
typedef enum cplat_service_event_type {
    /* 既存: POWER_SUSPEND = 1, POWER_RESUME = 2, SESSION_LOGON = 3, SESSION_LOGOFF = 4, PRESHUTDOWN = 5 */
    CPLAT_SERVICE_EVENT_SESSION_CONNECT    = 6,
    CPLAT_SERVICE_EVENT_SESSION_DISCONNECT = 7,
    CPLAT_SERVICE_EVENT_SESSION_LOCK       = 8,
    CPLAT_SERVICE_EVENT_SESSION_UNLOCK     = 9
} cplat_service_event_type;

typedef struct cplat_service_event_info {
    cplat_service_event_type type;
    unsigned int flags;          /* CONSOLE / REMOTE */
    cplat_session_id session_id; /* セッションのイベントだけ有効 (Q-005) */
    cplat_account_id user;       /* ログオフは、ログオン時に記録した値 (V-004) */
} cplat_service_event_info;
```

Windows でのセッション上の起動 (`cplat_session_process_start()`) の処理の順序は、次のとおりです。

```mermaid
flowchart TD
    startNode((開始)) --> step1["対象セッションの状態を確認"]
    step1 --> cond1{"ログオン前のセッション?"}
    cond1 -- yes --> err1["CPLAT_ERR_NOT_FOUND を返す"] --> endNode((終了))
    cond1 -- no --> sw1{"run_as"}

    sw1 -- SESSION_USER --> act_user["WTSQueryUserToken"]
    sw1 -- TOKEN --> act_token1["DuplicateTokenEx"] --> act_token2["TokenSessionId を対象セッションへ設定"]

    act_user --> cond2{"別ユーザーかつ GRANT_DESKTOP_ACCESS?"}
    act_token2 --> cond2

    cond2 -- yes --> act_acl["winsta0 と desktop の ACL に<br>ログオン SID を追加 (参照カウント)"] --> cond3{"LOAD_PROFILE?"}
    cond2 -- no --> cond3

    cond3 -- yes --> act_prof["LoadUserProfileW"] --> step_env["CreateEnvironmentBlock"]
    cond3 -- no --> step_env

    step_env --> step_proc["CreateProcessAsUserW<br>(lpDesktop を指定)"]
    step_proc --> step_cleanup["プロセス ハンドルに<br>ACL とプロファイルの後始末を関連付け"] --> endNode
```

Figure: Windows でセッション上にプロセスを起動する処理の流れ (試案)

## 回答で範囲に加わったもの

[Q-011](261130-cplat-account-session-discussion.md#q-011-昇格したトークンの取得) の A (昇格したトークンの取得を含める) により、次の事項が範囲に加わりました。いずれも最終仕様で決められる設計の事項のため、質問にしていません。最終仕様では次の方針で示します。

- **API の形**: セッションのユーザーのトークンを得る関数 (試案の `cplat_account_token_open_session_user()`) に、制限付き (UAC で権限を絞ったトークン。既定) と昇格 (`TokenLinkedToken`) の選択肢を加えます。略語を避け、たとえば `cplat_account_token_elevation` (`CPLAT_ACCOUNT_TOKEN_ELEVATION_LIMITED`、`CPLAT_ACCOUNT_TOKEN_ELEVATION_ELEVATED`) のような列挙型にします。別の関数を増やさず、既存の起動経路 ([Q-008](261130-cplat-account-session-discussion.md#q-008-windows-でトークンを指定する起動-api-の順序)) とセッション上の起動にそのまま渡せる形にします。
- **権限の異なる場合**: 昇格を求めたが、ユーザーが管理者でないなどで昇格版がない場合 (`TokenElevationTypeDefault`) の結果コードを最終仕様で示します。黙って制限付きのトークンを返すことはしません。`SeTcbPrivilege` がない呼び出し元からは `CPLAT_ERR_PERMISSION_DENIED` を返します。
- **Linux での扱い**: Linux には UAC の分割されたトークンの仕組みがありません。昇格の選択肢を指定した場合は `CPLAT_ERR_UNSUPPORTED` を返し、制限付き (既定) の指定はセッションのユーザーそのものを返します。root として起動したい場合は、既存のトークンの取得 (`cplat_account_token_from_id()` に root のアカウント識別子を渡す) で足ります。
- **既存の `cplat_elevated_process_*` との関係**: 既存の API は、自プロセスの昇格状態の判定 (`cplat_elevated_process_is_elevated()`) と、UAC の確認画面を経た自プロセスの起動 (`cplat_elevated_process_run_if_needed()` など) を扱い、呼び出し元は対話中のユーザーです。新しい機能は、サービス (LocalSystem) がログイン中のユーザーの昇格版のトークンを確認画面なしで使うもので、目的と呼び出し元が異なります。統合や置き換えはせず、api-cheatsheet と機能仕様の「選択の指針」に使い分けを記載します。
- **安全性の明記**: UAC の確認画面を経ずに管理者権限の GUI を起動できるため、公開ヘッダーの Doxygen コメントと機能仕様の「前提と制約」に、必要な特権と悪用時の影響を明記します。
- **Windows の実機での検証**: UAC が有効な管理者ユーザーのセッションで、制限付きと昇格のそれぞれで GUI を起動し、整合性レベル (Medium と High) を確認します。管理者でないユーザーの場合の結果コードも確認します。手動の検証手順 ([Q-020](261130-cplat-account-session-discussion.md#q-020-windows-実機での検証の扱い)) に含めます。
- **testfw の mock**: `GetTokenInformation` は `mock_windows.h` に mock があります。新しく使う `WTSQueryUserToken`、`DuplicateTokenEx` などは、セッション上の起動と共通の mock の追加 (WBS 4.5.1) に含めます。
- **段階**: 段階 2 (セッションの識別子、列挙、セッション上の起動) に含めます ([Q-021](261130-cplat-account-session-discussion.md#q-021-実装の段階分け))。

[Q-018](261130-cplat-account-session-discussion.md#q-018-サービス以外のプロセスへのセッション変化の通知) の C (提供不要。残課題にもしない) により、旧版の Q-018 (取り出し型かコールバック型か) と Q-020 (取り出し待ちのイベントの上限) に相当する質問と、技術的な未確認事項 V-002 は不要になりました。

[Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) の A と [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) の A により、次の点が変わりました。

- デスクトップの ACL の付与と後始末 (参照カウント) は設計から外れ、対象のセッションを指定してトークンを得る関数が加わりました。旧版の設計試案の `cplat_account_token_bind_session()` と、`cplat_session_process_options` の ACL のフラグは使いません。
- Windows の `LsaLogonUser` を使うログオン (パスワードによるログオンへのログオン SID の追加、S4U ログオン) と、その testfw の mock、Secur32.lib のリンクが範囲に加わりました。
- Windows の実機での事前の確認 (V-009、V-011、V-012) が、該当する実装の前提になりました。

## 最終仕様の作成の保留と再開の条件

版 1 の回答ですべての質問が解決し、6 観点も確認済みになりました。ただし、最終仕様 (`261130-cplat-account-session-design.md`) は今は作らず、保留します ([LADR-013](261130-cplat-account-session-lightadr.md#ladr-013-最終仕様の作成の保留と再開の条件))。

- **止まっている理由**: cplat は、別の作業の途中で、公開 API とソースの形が変わる見込みです。
    - clock-time-types の案件 (`261129-clock-time-types-*`) の仕上げ (時刻と時間幅の型の変更)
    - Windows 側の大きな未 push の変更の取り込み (誘導の Doxygen コメントの統一、clang-format、関数の並べ替え、時刻と時間幅の型の変更)
- **再開の条件**: 次の 2 つがともに成り立つこと。
    1. clock-time-types の案件が完了している (全体管理文書の作業 WBS がすべて完了 (✅) で、成果物が cplat にコミットされている)。
    2. Windows 側の未 push の変更が cplat に取り込まれている (ユーザーまたは主エージェントから取り込みの完了の連絡がある)。
- **再開の手順**: WBS 2.3 を完了 (✅) にし、2.4 (前提の読み直し) と 2.5 (V-007、V-008 の確認) を行ってから、3.1 の最終仕様の作成に着手します。前提の読み直しで決定 (LADR) に影響する変化が見つかった場合は、検討用 Markdown の版 2 として質問を追加します。

2026-12-01 に再開の条件が 2 つとも成立し、WBS 2.3 から 2.5 を終えました。前提の読み直しで決定に影響するずれが見つかったため、再開の手順に従い、検討用 Markdown の版 2 として [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) と [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) を追加しました。最終仕様は、この 2 件の回答と検証の後に作成します。

## 観点別の確認

Table: 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 目的は [LADR-001](261130-cplat-account-session-lightadr.md#ladr-001-案件の目的と範囲) (旧版の R-001 から R-006)。実装先は cplat だけ (「質問にしない前提」) |
| 範囲・境界 | 確認済み | [LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式)、[LADR-009](261130-cplat-account-session-lightadr.md#ladr-009-昇格したトークンの取得)、[LADR-010](261130-cplat-account-session-lightadr.md#ladr-010-セッション上の起動)、[LADR-011](261130-cplat-account-session-lightadr.md#ladr-011-サービスへのセッション変化の通知)。サインイン画面は対象外 (LADR-001)。Linux の範囲は [Q-006](261130-cplat-account-session-discussion.md#q-006-linux-でのパスワードによるログオン)、[Q-015](261130-cplat-account-session-discussion.md#q-015-linux-でのセッション上の起動範囲)、[Q-019](261130-cplat-account-session-discussion.md#q-019-linux-での画面ロックの通知)。追加の範囲は [Q-009](261130-cplat-account-session-discussion.md#q-009-資格情報を指定する起動の提供)、[Q-010](261130-cplat-account-session-discussion.md#q-010-スレッド単位の偽装の提供)、[Q-011](261130-cplat-account-session-discussion.md#q-011-昇格したトークンの取得)、[Q-018](261130-cplat-account-session-discussion.md#q-018-サービス以外のプロセスへのセッション変化の通知)。Windows でパスワードを使わないトークンの取得は [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) の A (含める) |
| 入力・根拠 | 確認済み | 「対象と参照資料」の表。OS の仕様は「技術的な制約」の T-001 から T-009 |
| 整合性・依存関係 | 確認済み | [LADR-004](261130-cplat-account-session-lightadr.md#ladr-004-linux-の-libsystemd-への依存方式)、[LADR-005](261130-cplat-account-session-lightadr.md#ladr-005-機能カテゴリの構成) から [LADR-007](261130-cplat-account-session-lightadr.md#ladr-007-セッション識別子の型とサービスの-os-イベントの移行)、[LADR-011](261130-cplat-account-session-lightadr.md#ladr-011-サービスへのセッション変化の通知)。機能仕様のカテゴリ [Q-001](261130-cplat-account-session-discussion.md#q-001-機能カテゴリの構成)、既存 API の変更 [Q-005](261130-cplat-account-session-discussion.md#q-005-セッション識別子の表現形式)、[Q-007](261130-cplat-account-session-discussion.md#q-007-起動ユーザーの指定の追加方法)、[Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路)、libsystemd の API [Q-016](261130-cplat-account-session-discussion.md#q-016-linux-のセッション情報の取得経路)。clock-time-types の案件の完了と Windows 側の変更の取り込みは、2026-12-01 に WBS 2.3 で確認済み ([LADR-013](261130-cplat-account-session-lightadr.md#ladr-013-最終仕様の作成の保留と再開の条件))。並行案件との重なりは「並行案件との重なり (2026-12-01)」 |
| 実現性・例外 | 確認済み | 別セッションのデスクトップへのアクセス権の与え方は [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) の A。ほかの判断は [LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式) から [LADR-010](261130-cplat-account-session-lightadr.md#ladr-010-セッション上の起動) で確定。技術的な未確認事項 V-001、V-003 から V-005、V-009 から V-012 は、該当する実装段階の前に確認し、成り立たない場合は質問へ戻す (V-007 と V-008 は机上で確認済み)。起動 API の順序 [Q-008](261130-cplat-account-session-discussion.md#q-008-windows-でトークンを指定する起動-api-の順序)、ACL [Q-012](261130-cplat-account-session-discussion.md#q-012-別ユーザーの-gui-へのデスクトップのアクセス権の付与)、[Q-013](261130-cplat-account-session-discussion.md#q-013-デスクトップのアクセス権の後始末) |
| 受入条件・検証 | 確認済み | [LADR-012](261130-cplat-account-session-lightadr.md#ladr-012-検証の方法と実装の段階分け)。Windows 実機での検証 [Q-020](261130-cplat-account-session-discussion.md#q-020-windows-実機での検証の扱い)、段階分け [Q-021](261130-cplat-account-session-discussion.md#q-021-実装の段階分け) |

## 質問一覧

各 Q の本文は検討用 Markdown にあります。

Table: 質問一覧

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261130-cplat-account-session-discussion.md#q-001-機能カテゴリの構成) | 機能カテゴリの構成 | 解決済み | Q-017 | LADR-005 |
| [Q-002](261130-cplat-account-session-discussion.md#q-002-アカウント識別子の表現形式) | アカウント識別子の表現形式 | 解決済み | Q-004、Q-005 | LADR-006 |
| [Q-003](261130-cplat-account-session-discussion.md#q-003-型と関数の名前の接頭辞) | 型と関数の名前の接頭辞 | 解決済み | Q-001 | LADR-006 |
| [Q-004](261130-cplat-account-session-discussion.md#q-004-アカウント識別子の文字列表現) | アカウント識別子の文字列表現 | 解決済み | Q-002 | LADR-006 |
| [Q-005](261130-cplat-account-session-discussion.md#q-005-セッション識別子の表現形式) | セッション識別子の表現形式 | 解決済み | Q-017、V-007 | LADR-007 |
| [Q-006](261130-cplat-account-session-discussion.md#q-006-linux-でのパスワードによるログオン) | Linux でのパスワードによるログオン | 解決済み | Q-009 | LADR-008 |
| [Q-007](261130-cplat-account-session-discussion.md#q-007-起動ユーザーの指定の追加方法) | 起動ユーザーの指定の追加方法 | 解決済み | なし | LADR-008 |
| [Q-008](261130-cplat-account-session-discussion.md#q-008-windows-でトークンを指定する起動-api-の順序) | Windows でトークンを指定する起動 API の順序 | 解決済み | Q-009、V-001 | LADR-008 |
| [Q-009](261130-cplat-account-session-discussion.md#q-009-資格情報を指定する起動の提供) | 資格情報を指定する起動の提供 | 解決済み | Q-006、Q-008、V-001 | LADR-008 |
| [Q-010](261130-cplat-account-session-discussion.md#q-010-スレッド単位の偽装の提供) | スレッド単位の偽装の提供 | 解決済み | なし | LADR-008 |
| [Q-011](261130-cplat-account-session-discussion.md#q-011-昇格したトークンの取得) | 昇格したトークンの取得 | 解決済み | なし | LADR-009 |
| [Q-012](261130-cplat-account-session-discussion.md#q-012-別ユーザーの-gui-へのデスクトップのアクセス権の付与) | 別ユーザーの GUI へのデスクトップのアクセス権の付与 | 解決済み | Q-013、V-003 | LADR-010 |
| [Q-013](261130-cplat-account-session-discussion.md#q-013-デスクトップのアクセス権の後始末) | デスクトップのアクセス権の後始末 | 解決済み | Q-012 | LADR-010 |
| [Q-014](261130-cplat-account-session-discussion.md#q-014-ユーザー環境の作成の既定値) | ユーザー環境の作成の既定値 | 解決済み | Q-007 | LADR-010 |
| [Q-015](261130-cplat-account-session-discussion.md#q-015-linux-でのセッション上の起動範囲) | Linux でのセッション上の起動範囲 | 解決済み | Q-016 | LADR-010 |
| [Q-016](261130-cplat-account-session-discussion.md#q-016-linux-のセッション情報の取得経路) | Linux のセッション情報の取得経路 | 解決済み | Q-015、Q-017 | LADR-004 |
| [Q-017](261130-cplat-account-session-discussion.md#q-017-サービスへのセッション変化の通知経路) | サービスへのセッション変化の通知経路 | 解決済み | Q-005、Q-018、Q-019、V-004、V-008 | LADR-011 |
| [Q-018](261130-cplat-account-session-discussion.md#q-018-サービス以外のプロセスへのセッション変化の通知) | サービス以外のプロセスへのセッション変化の通知 | 解決済み | Q-017、V-002 | LADR-011 |
| [Q-019](261130-cplat-account-session-discussion.md#q-019-linux-での画面ロックの通知) | Linux での画面ロックの通知 | 解決済み | Q-017、V-005 | LADR-011 |
| [Q-020](261130-cplat-account-session-discussion.md#q-020-windows-実機での検証の扱い) | Windows 実機での検証の扱い | 解決済み | V-001 から V-004 | LADR-012 |
| [Q-021](261130-cplat-account-session-discussion.md#q-021-実装の段階分け) | 実装の段階分け | 解決済み | Q-005、Q-017 | LADR-012 |
| [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) | 別セッションのデスクトップへのアクセス権の与え方 | 解決済み | Q-008、Q-011、Q-012、Q-013、Q-023、V-009、V-012 | LADR-010 |
| [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) | Windows でパスワードを使わないトークンの取得 | 解決済み | Q-006、Q-009、Q-022、V-003、V-011、V-012 | LADR-008 |

## 旧版の質問の扱い

旧版の Q-001 から Q-024 は、すべて未回答で、ユーザーの記入 (チェック、補足) はありませんでした。各質問の扱いは次のとおりです。

Table: 旧版の質問と新しい質問の対応

| 旧版の Q | 論点 | 扱い | 新しい Q | 理由 |
| --- | --- | --- | --- | --- |
| Q-001 | 成果物の実装先 | 前提へ移動 | なし | 文書が cplat へ移され、porter の利用の要求もないため (「質問にしない前提」) |
| Q-002 | 機能仕様のカテゴリ構成 | 書き直し | Q-001 | サービスのカテゴリの追加を反映し、通知の置き場所を Q-017 へ分離 |
| Q-003 | 識別子の表現形式 | 引き継ぎ | Q-002 | 前提に変化なし |
| Q-004 | 型と関数の名前の接頭辞 | 引き継ぎ | Q-003 | 前提に変化なし |
| Q-005 | 識別子の文字列表現の互換性 | 引き継ぎ | Q-004 | 前提に変化なし |
| Q-006 | 名前検索で種別が一致しない場合の結果コード | 前提へ移動 | なし | 結果コードの細目は最終仕様で示し、第 2 ゲートで確認する |
| Q-007 | Linux でのパスワードによるログオン | 書き直し | Q-006 | 案 B に testfw の PAM の mock の追加を明記 |
| Q-008 | 起動ユーザー指定の追加方法 | 書き直し | Q-007 | 既存の呼び出し元がすべてゼロ初期化していることを確認し、前提の懸念を解消 |
| Q-009 | Windows でトークン指定時に使う起動 API の順序 | 引き継ぎ | Q-008 | 前提に変化なし |
| Q-010 | 資格情報指定での起動の提供 | 書き直し | Q-009 | 推奨なしから、要求の文言を根拠とする推奨 A へ変更 |
| Q-011 | スレッド単位の偽装 API | 引き継ぎ | Q-010 | 前提に変化なし |
| Q-012 | 昇格したトークンの取得 | 引き継ぎ | Q-011 | 前提に変化なし |
| Q-013 | ACL 付与 | 引き継ぎ | Q-012 | 前提に変化なし |
| Q-014 | デスクトップ ACL の後始末 | 引き継ぎ | Q-013 | 前提に変化なし |
| Q-015 | ユーザー環境の作成の既定値 | 引き継ぎ | Q-014 | 前提に変化なし |
| Q-016 | Linux でのセッション上の起動範囲 | 引き継ぎ | Q-015 | 前提に変化なし |
| Q-017 | Linux の logind への依存方式 | 前提へ移動し、残る論点を新しい質問に | Q-016 | 直接リンクはサービス基盤の案件で決定済み。sd-login と sd-bus の選択が残る |
| Q-018 | 通知の受け取り方式 (取り出しかコールバックか) | 削除 (新しい Q-018 の C により再質問も不要) | なし | 通知はサービスのコールバックへ一本化する案 (Q-017) になり、独立の監視オブジェクトは Q-018 が B の場合だけ必要 |
| Q-019 | Windows の非サービス プロセスでの通知の受信 | 書き直し | Q-018 | Linux を含むサービス以外のプロセス全般の問いに拡張 |
| Q-020 | 通知キューの上限の指定方法 | 削除 (新しい Q-018 の C により再質問も不要) | なし | 旧版の Q-018 と同じ理由 |
| Q-021 | Linux でのロック・解除通知の保証範囲 | 書き直し | Q-019 | Q-017 の案 A を前提に、`Lock` シグナルと `LockedHint` の違いを明記 |
| Q-022 | ログオン前のセッションを起動先に指定した場合の結果コード | 前提へ移動 | なし | 旧版の Q-006 と同じ理由 |
| Q-023 | Windows 実機検証の扱い | 書き直し | Q-020 | サービス基盤の案件の残課題 BL-001 との関係を追記 |
| Q-024 | 実装の段階分け | 書き直し | Q-021 | 段階 3 をサービスの OS イベントの拡張と移行に変更 |
| なし | (新規) セッション識別子の表現形式 | 新規 | Q-005 | Linux の logind のセッション ID が文字列で、旧版の `uint32_t` では表せないため |
| なし | (新規) サービスへのセッション変化の通知経路 | 新規 | Q-017 | cplat が制御ハンドラーを持つようになり、旧版の転送の前提が変わったため |

旧版のユーザーの要求 R-001 から R-007 は簡易 ADR の [LADR-001](261130-cplat-account-session-lightadr.md#ladr-001-案件の目的と範囲) と [LADR-002](261130-cplat-account-session-lightadr.md#ladr-002-検討文書の配置と作り直し) に、技術的な制約 T-001 から T-008 は「技術的な制約」に、未確認事項 V-001 から V-006 は「技術的な未確認事項」に、設計試案は「旧版の設計試案」に引き継ぎました。

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261130-cplat-account-session-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 2 (2026-12-01 の回答で Q-001 から Q-023 が解決済み)

最終仕様 (design.md) の合意版 (第 2 ゲート): 2026-12-01 20:05 の版 (2026-12-01 19:51 の対話で承認)

更新予定の成果物: 最終仕様の「作業対象 (更新予定の成果物)」の表

受入条件 (方針): 単体テストと CI に加えて、Windows 実機での手動の検証手順と実施結果の記録を含めます ([LADR-012](261130-cplat-account-session-lightadr.md#ladr-012-検証の方法と実装の段階分け))。具体的な条件は、最終仕様の「受入条件」と各作業の単位の受入条件です。

## 経緯

Table: 案件の経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-11-05 から 2026-11-07 | 対話セッションでの要求の提示 | ユーザーが要求 R-001 から R-007 を提示 ([LADR-001](261130-cplat-account-session-lightadr.md#ladr-001-案件の目的と範囲)) |
| 2026-11-07 18:45 | 旧版の検討文書の作成 | porter 855752f で `docs/prompts/current/cplat-account-session-discussion.md` を追加 |
| 2026-11-09 17:53 | 旧版の検討文書の cplat への移動 | cplat 7ae79294 で `docs/prompts/current/cplat-account-session-discussion.md` を追加。以後、図とキャプションの書式の変更だけ (2c54ecd9、8b0ac003、f173bdb5) |
| 2026-11-27 19:28 | サービス基盤の案件での独立の決定 | `../past/261127-service-commonization-lightadr.md` の LADR-012 |
| 2026-11-28 08:35 | libsystemd の直接リンクの決定 | `../past/261127-service-commonization-lightadr.md` の LADR-005 |
| 2026-11-30 20:30 | 案件の作り直し | 旧版を現在のスキルの書式で作り直し、全体管理文書、検討用 Markdown (版 1、Q-001 から Q-021)、簡易 ADR を作成。旧版の `cplat-account-session-discussion.md` を削除 ([LADR-002](261130-cplat-account-session-lightadr.md#ladr-002-検討文書の配置と作り直し)) |
| 2026-11-30 20:55 | 版 1 の回答 | ユーザーが Q-001 から Q-021 に回答 (Q-011 は A、Q-018 は C、ほかは推奨の A)。cplat 72a25afd の後に保存 |
| 2026-11-30 21:10 | 回答の検証と第 1 ゲートの質問の解消 | 簡易 ADR に LADR-005 から LADR-012 を追加し、LADR-004 を補足。残課題一覧 (BL-001) を作成。版 2 の質問はなし |
| 2026-11-30 21:10 | 最終仕様の作成の保留 | cplat の別の作業 (clock-time-types の仕上げ、Windows 側の未 push の変更の取り込み) の完了まで保留 ([LADR-013](261130-cplat-account-session-lightadr.md#ladr-013-最終仕様の作成の保留と再開の条件)) |
| 2026-12-01 15:18 | Windows のマージ後の前提の再確認 | ルート d9201f97 (cplat 8a6caad2) で前提を確認し、判断に影響するずれはなし (「Windows のマージ後の再確認 (2026-12-01)」)。再開の条件の 2 は成立、1 (clock-time-types の完了) は第 3 ゲート待ちのため、WBS 2.3 はブロック中のまま |
| 2026-12-01 19:30 | 最終仕様の作成の再開 | clock-time-types の案件 (`261129-clock-time-types-overview.md`) が 2026-12-01 19:28 に第 3 ゲートを通過し、再開の条件の 1 が成立。条件の 2 は cplat 8a6caad2 で成立済み。主エージェントを経由した指示で WBS 2.3 を完了にし、2.4 (前提の読み直し) に着手 ([LADR-013](261130-cplat-account-session-lightadr.md#ladr-013-最終仕様の作成の保留と再開の条件)) |
| 2026-12-01 19:40 | 前提の読み直しと版 2 の質問の追加 | WBS 2.4 (前提の読み直し) と 2.5 (V-007、V-008 の机上の確認) を完了。Windows のサービスは対象のセッションのウィンドウ ステーションを開けないこと (`OpenWindowStationW` の説明) が分かり、Q-012 と Q-013 の前提にずれが生じたため、検討用 Markdown の版 2 として [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) と [Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) を追加。並行案件 2 件との重なりを確認し、先後の決まりは不要と判断 (「並行案件との重なり (2026-12-01)」)。最終仕様は未作成で、WBS 1.8 (版 2 の回答の受付) で停止 |
| 2026-12-01 19:50 | 版 2 の回答 | ユーザーが [Q-022](261130-cplat-account-session-discussion.md#q-022-別セッションのデスクトップへのアクセス権の与え方) に A、[Q-023](261130-cplat-account-session-discussion.md#q-023-windows-でパスワードを使わないトークンの取得) に A (推奨は B) と回答。補足なし |
| 2026-12-01 20:00 | 回答の検証と第 1 ゲートの通過 | S4U ログオンを Microsoft Learn で確認し (「S4U ログオンの調査 (2026-12-01)」)、V-011 と V-012 を追加。[LADR-008](261130-cplat-account-session-lightadr.md#ladr-008-別ユーザーとしての起動の方式) と [LADR-010](261130-cplat-account-session-lightadr.md#ladr-010-セッション上の起動) を更新。未解決の質問がないことを確認し、最終仕様の作成 (WBS 3.1) に着手 |
| 2026-12-01 20:05 | 最終仕様の作成 | `261130-cplat-account-session-design.md` を作成 (作業の単位 W0 から W15)。作業 WBS の 4 章を作業の単位に合わせて再構成。第 2 ゲート (最終仕様の承認) で停止 |
| 2026-12-01 19:51 | 最終仕様の承認 (第 2 ゲート) | ユーザーが一括進行の 7 案件の最終仕様をすべて承認 (「7 件の進行をすべて承認します」)。着手は clock-time-types の継続の案件のコミットの後とした |
| 2026-12-02 09:30 | 作業の着手 | clock-time-types の継続の案件のコミット (cplat 414f5713、ルート bdf3e0c7) を確認し、前提を確かめ直して WBS 4 に着手 (「着手時の前提の確認 (2026-12-02)」)。W0 は環境がなく、残課題 BL-002 へ送った |

## 反映と検証の記録

作業後の対応箇所、検証結果、未完了項目を記録します。

最終仕様の作成時の確認 (2026-12-01): 最終仕様の文書内リンク 0 件の不整合、検討用 Markdown と簡易 ADR への個別参照なし、公開関数 18 個の数え上げ (account.h の 6、account_token.h の 4、session_id.h の 2、session.h の 6)、構造体の大きさ (`cplat_account_id` 76、`cplat_session_id` 64、`cplat_session_info` 148、`cplat_service_event_info` 148) を確認しました。4 つの文書に text_style_jp の `--dry-run` と `--in-place` を実行しました。

段階 1 の実装と確認 (2026-12-02 から 2026-12-03、Linux):

- W1 から W4 の Linux の確認: `make -C framework/testfw`、`make -C app/cplat` (prod と test/libsrc)、`app/cplat/test/src/libcplatTest/` の account、runtime、service、exportTest のテストが合格しました。内容のある新しい `.warn` はありません (途中で出た `account_linux.c` の `-Wpadded` と `-Wswitch-enum` は、構造体のメンバーの並べ替えと `case` の追加で直しました)。`check_c_topdown.py`、`check_c_doxygen_marker.py`、`check_c_blank_lines.py` の指摘は増えていません (`process.c` の空行の指摘 15 件は変更前と同数)。Windows のビルドとテストは CI で確認します。
- 最終仕様からの読み替え:
    - testfw の `LsaLogonUser` の mock は、呼び出し元の情報 (ファイル名、行番号、関数名) を構造体 `MockCallSite` にまとめて Mock の先頭引数にしました。呼び出し元の 3 個と実引数の 14 個で 17 引数になり、gmock の `MOCK_METHOD` の上限 (15 引数) を超えるためです。置換マクロと委譲の外向きの形は、ほかの mock と同じです。
    - `LsaNtStatusToWinError` の mock は、SDK の宣言に合わせて `Advapi32.lib` を指定しました (ほかの LSA の関数は `Secur32.lib`)。
    - Windows の名前の分解は、`account_token_windows.c`、`account_lsa_windows.c`、`process.c` の各 static 関数に同じ規則で置きました。各単位のテストが互いのソースを取り込まない構成のためです。
    - LSA のログオンでは、認証情報の組み立てを接続 (`LsaRegisterLogonProcess`) の前に行います。S4U の認証パッケージは `LookupAccountSidW` の結果で決まるためです。
    - `processTest` と `accountTokenWindowsTest` の `ADD_SRCS` に、`base/error.c` などの内部の実装を加えました (内部のエラー報告の関数が `libcplat.so` から公開されていないため)。
    - `cplat_account_get_name` と `cplat_account_id_to_string` は、出力先そのものが不正な場合を除き、失敗した場合は出力の先頭を空文字列にします (`account.h` の契約)。段階 1 の push の時点では、識別子が NULL の場合に空にする前に戻っていたため、Windows のテストで失敗しました。2026-12-03 に、出力先の検証の直後に空にしてから識別子を検証する形へ、Linux と Windows の両方を直しました (cplat ee5d8dec、ルート 59a0e0d7、CI の実行 46982849258)。
- 段階 1 の Windows の確認 (2026-12-03、統括経由で Windows 側のセッションが実施。ルート 59a0e0d7、cplat ee5d8dec): `make -C app/cplat` は C2872 が 0 件で成功しました。processTest は 37 件、accountIdTest は 58 件、accountWindowsTest は 38 件、accountTokenWindowsTest は 26 件、accountLsaWindowsTest は 19 件が、すべて合格しました。内容のある `.warn` はありません。C2872 は、`processTest.cc` が取り込む `mock_userenv.h` の COM 系のヘッダーが原因でした。Windows 専用のテストと同じように、Windows では `testfw.h` より前に `_HAS_STD_BYTE` を 0 にして解消しました。
- 共有ヘッダーの変更の手順: `process.h`、`cplat.h`、`mock_cplat.h`、`mock_cplat.cc` は、ほかの担当のビルドとの不整合を避けるため、cplat の排他ロックを取ってから変更を当て、同じロックの中で prod と `test/libsrc` (mock_cplat) を作り直しました。
- 段階 1 の push (2026-12-03): testfw b990ffd、cplat 9ae398c8、ルート 0a24e289 (CI の実行 46934704546)。ルートの 0458482f は cplat の参照に存在しないハッシュを記録していたため、0a24e289 で正し、0458482f の実行 46934672574 を取り消しました。push の前に、`app/process-orchestration-sample` のビルドとテスト (ソースの変更なし) が合格しました。

段階 2 と段階 3 の実装と確認 (2026-12-03、Linux):

- W6 と W11 の testfw の mock、W7 から W9 のセッション、W12 のサービスの OS イベントと `app/service-sample` を、共有ヘッダーの変更ごとにロックの中で当て、`make -C framework/testfw`、`app/cplat` の prod と `test/libsrc`、`app/cplat/test/src/libcplatTest/` の session、service、account、runtime/processTest、exportTest のテスト、`app/service-sample` のビルドとテストが合格しました。
- 途中で直した点: `sessionLinuxTest` で、特定のセッションだけ呼ばれないことを `Times(0)` で確かめる期待が、ほかのセッションの呼び出しを予期しない呼び出しにしていたため、同じ関数の `Times(AnyNumber())` の期待を先に置きました。`cplat_account_token` (`account_internal.h`)、`sessionLinuxTest` と `serviceLinuxTest` の補助の構造体の `-Wpadded` を、明示の境界合わせのメンバーと並べ替えで直しました。
- 検査: 追加と変更したテストは `check_test_comments.py` の指摘 0 件、C と C++ のファイルは clang-format の違反 0 件です。新しいソース (`session_id.c`、`session_linux.c`、`session_windows.c`、`service_session_users.c`) は `check_c_topdown.py`、`check_c_doxygen_marker.py`、`check_c_blank_lines.py` の指摘 0 件です (`service-sample-impl.c` の空行の指摘 3 件は変更前と同数)。`check_functional_spec.py` は指摘 0 件 (要件 488 件) です。内容のある `.warn` はありません。

W0 の Linux での部分的な確認 (2026-12-03、WSL の Oracle Linux 8.10、systemd 239。統括経由のユーザーの許可により、テスト用のユーザーの作成と後片付けに限って sudo を使用):

- 準備: `sudo useradd -m -U cplattest1`、`sudo groupadd cplatgrp1`、`sudo groupadd cplatgrp2`、`sudo usermod -aG cplatgrp1,cplatgrp2 cplattest1` (uid 1001、補助グループ 1002 と 1003)。後片付けは案件の作業の終わりに行い、結果をここに記録します。
- P8 (一部): `sudo busctl monitor org.freedesktop.login1` を動かし、`sudo` が作るセッション (クラス `background`、ID は `c30` のような英数字) で確認しました。セッションの作成と終了で、`org.freedesktop.login1.Manager` の `SessionNew` と `SessionRemoved` が出ました。`busctl call ... /org/freedesktop/login1/session/self org.freedesktop.login1.Session SetLockedHint b true` (と `false`) で、パス `/org/freedesktop/login1/session/c30`、インターフェイス名 `org.freedesktop.login1.Session` の `PropertiesChanged` に `LockedHint` の真と偽が出ました。最終仕様の購読と解釈 (パスの接頭辞、インターフェイス名、`LockedHint`) と一致します。`Active` の変化 (仮想端末の切り替え) と、デスクトップ環境が `LockedHint` を設定するかは、座席 (seat) と GNOME のセッションがないため確認できません。
- P9: GNOME のセッションがないため実施できません。

W14 の手順書と、Linux で実施できた項目 (2026-12-03、WSL の Oracle Linux 8.10、systemd 239。sudo はテスト用のユーザーと systemd のユニットの作成と後片付けに限って使用):

- 手順書: `docs/account-session-manual-verification.md` を新設し、`docs/README.md` の文書一覧に加えました。付録の検証用のプログラム `cplatverify.c` は、`gcc -Wall -Wextra` で警告なしにビルドできることを確かめました。手順書の Linux のビルド コマンドは、`libcplat.so` が依存する `app/cjson`、`app/zlib`、`app/openssl` の共有ライブラリの `-Wl,-rpath` が足りずにリンクできなかったため、加えました。
- M1 (Linux): 合格。一般ユーザー (uid 1000、`user`) と root で、現在のユーザーの識別子と名前が `id -u`、`id -un`、`id -g`、`id -gn` と一致し、`cplattest1` の名前からの検索 (uid 1001) と、往復の変換 4 種がすべて `PASS` でした。
- M4 (Linux): 合格。`sudo systemd-run --pipe --wait --collect` で起動した root のサービスから、識別子から得たトークンで `/usr/bin/id` を起動し、`uid=1001(cplattest1) gid=1001(cplattest1) groups=1001(cplattest1),1002(cplatgrp1),1003(cplatgrp2)` (`id cplattest1` と同じ) で、終了コードは 0 でした。一般ユーザーからの同じ起動では、子プロセスが `setgroups() が失敗しました: errno=1` を出して 127 で終了しました。
- M9 (Linux の一部): `service-sample install` で登録した systemd のサービスで、`sudo` が作るセッション (クラス `background`) の作成と終了、`SetLockedHint` の真と偽により、ログオン、ロック、ロック解除、ログオフのイベントが、セッション識別子 (例: `c52`) とユーザー (`0`) を伴ってログに出ました。ログオフのイベントにもユーザーが入っていました。接続と切断 (`Active` の変化) は、座席と GNOME のセッションがないため確認できません。
    - M9 の途中で、既存の不具合を見つけて直しました。`service_linux_events.c` の `build_inhibit_message()` は、`sd_bus_message_append_basic()` の文字列型 ('s') に、文字列ではなく文字列へのポインターのアドレスを渡していました。このため、systemd のサービスとして動かすと Inhibit の本文が壊れ、D-Bus のデーモンが接続を切り (`Connection reset by peer`)、inhibitor lock とセッションと電源のイベントの購読がすべて無効になっていました (変更前の origin/main にもある不具合)。文字列そのものを渡すように直し、`serviceLinuxTest` に、4 つの値 (`sleep`、サービス名、理由、`delay`) を確かめるテストを加えました。修正後は警告が消え、上のイベントが届きました。
    - `service-sample` のロック解除のログの文言を「セッションがロックが解除されました」から「セッションがロック解除されました」に直しました。
- M2、M3、M5、M6、M7、M8、M9 (Windows と Linux の接続と切断): 利用できる環境で実施できません (Windows 側は管理者権限と別のユーザーがない、Linux 側は GNOME のセッションがない)。残課題 BL-002 に記録しました。
- 後片付け: `sudo ./app/service-sample/prod/cbin/service-sample uninstall` でユニットを削除し (`/etc/systemd/system/service-sample.service` がないことを確認)、`sudo userdel -r cplattest1`、`sudo groupdel cplatgrp1`、`sudo groupdel cplatgrp2` で、テスト用のユーザーとグループを削除しました (`id cplattest1` と `getent group` で存在しないことを確認)。

段階 2 と段階 3 の Windows の確認 (2026-12-03、統括経由で Windows 側のセッションが実施。ルート 9332ff88、cplat d5b4e6cc):

- ビルドはすべて成功しました (sessionWindowsTest、serviceWindowsTest、serviceSessionUsersTest は初めてのビルド)。sessionIdTest は 18 件、serviceCommonTest は 21 件、serviceSessionUsersTest は 7 件、serviceWindowsTest は 27 件、service-sample は 19 件、account の 4 つのテストと processTest がすべて合格しました。
- sessionWindowsTest は 47 件のうち 4 件が失敗しました (enumerate_excludes_listen_session、token_open_user_default_type_returns_not_found_when_elevated、token_logon_closes_handle_when_set_session_id_fails、token_from_id_closes_handle_when_set_session_id_fails)。4 件とも実装の順序や引数の誤りではなく、テストの期待の誤りでした。特定の引数の呼び出しだけを `EXPECT_CALL` で確かめると、同じ関数のほかの引数の呼び出し (ほかのセッションの問い合わせ、`TokenElevationType` の問い合わせ、ログオン SID の取得で使ったトークンの `CloseHandle()`) が予期しない呼び出しになります。同じ関数の `Times(AnyNumber())` の期待を先に置いて直しました (Linux の sessionLinuxTest で直したものと同じ形)。
- 追加と変更したテスト 6 本 (serviceCommonTest、serviceSessionUsersTest、serviceWindowsTest、sessionIdTest、sessionWindowsTest、service-sampleTest) の `strcpy` と `strncpy` が、MSVC の C4996 の警告になっていました。`snprintf` に置き換えました。
- 知見の反映計画の照合で、`session_windows.c` に `see:` つきのコメントが足りなかったため、ログオン SID をトークンへ加える理由、`WTSQueryUserToken()` の権限、`TokenLogonSid` の参照先を加えました。
- 修正後の Windows の再確認 (2026-12-03、ルート 213eea4c、cplat 50041c6d): sessionWindowsTest は 47 件 (前回の 4 件を含む)、sessionIdTest は 18 件、serviceCommonTest は 21 件、serviceSessionUsersTest は 7 件、serviceWindowsTest は 27 件、service-sample は 19 件が、すべて合格しました。内容のある `.warn` はありません (C4996 も 0 件)。Linux では、`make -C app/service-sample` と `make -C app/service-sample test` が合格しました。ロック解除の文言は、テストと文書のどこからも参照されていません。

W15 全体の確認 (2026-12-03、Linux、-j4。+network のロックの中で実行):

- `make -C framework/testfw`、`make -C app/cplat`、`make -C app/cplat test` (2300 件がすべて合格。所要 36 分 41 秒、最大の常駐メモリ 約 2.6 GB)、`make -C app/service-sample` と `make -C app/service-sample test`、`make -C app/process-orchestration-sample` と `make -C app/process-orchestration-sample test` が、すべて成功しました。
- `check_functional_spec.py` は指摘 0 件 (要件 488 件) です。`app/cplat`、`app/service-sample`、`app/process-orchestration-sample`、`framework/testfw` に、内容のある `.warn` はありません。
- Windows の `app/cplat` の全体のテスト (約 2 時間) は、統括が CI の 1 本の実行と、Windows 側のセッションへの依頼で扱います。段階ごとの Windows の確認の結果は、上の各節に記録しました。
- CI (2026-12-04、run 47219446999、ルート 7f2932c0。中身は 90b12dec で、`account.h` の Doxygen の修正 cplat 918c321f を含む): ol8、ol9、ol10、Windows、docs、warnings-summary、verify-gen、deploy-pages のすべてのジョブが成功しました。warnings-summary の注釈は 0 件で、`*-warns` の成果物もありません (`docs-warns` の解消を含む)。Windows の Run tests (`make quicktest`) で、cplat を含む gtest の実行ファイル 239 本が実行され、すべて失敗 0 件でした (統括が確認)。これで、Windows の `app/cplat` の全体のテストも確認済みです。
- 途中の CI: run 47112585492 (ルート 8dcf52ed) は、Linux と docs が成功しました。Windows は、ビルドは成功しましたが、testfw の `bin_test` の失敗 (makefw の修正の不具合。別の案件で修正) で Run tests が止まり、cplat のテストは実行されていません。
