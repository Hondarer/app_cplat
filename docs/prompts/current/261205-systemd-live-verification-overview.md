<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-09 06:26:23 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53QX58Mr98Ysb42caFt
稼働 OS: Linux (WSL)
上流文書: 対策元の残課題一覧 `../../../../general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` (BL-004、BL-005、BL-006、BL-009 の Linux 分、BL-011、BL-012、BL-015)、`261130-cplat-service-backlog.md` (BL-001 の systemd の部分)。削除されている場合があります。
下流文書: `261205-systemd-live-verification-discussion.md` (検討用 Markdown)、`261205-systemd-live-verification-lightadr.md` (簡易 ADR)、`261205-systemd-live-verification-design.md` (最終仕様)、`261205-systemd-live-verification-backlog.md` (残課題一覧)。未作成の場合や、削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。この文書と、ユーザーが編集した最新の検討用 Markdown を読み直し、作業 WBS の `← **CURRENT**` の項目から再開します。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。`← **CURRENT**` の項目は処理が中止された項目である場合があり、どこまで進んでいたかは文書だけでは分かりません。対象成果物の内容を確認して実施済みの範囲を特定してから、作業を再開してください。`← **CURRENT**` がなく、作業 WBS がすべて完了 (✅) であれば、この案件の合意フローは完了しています。
-->

# 261205 systemd の実機確認 全体管理

ファイル名: `261205-systemd-live-verification-overview.md`

この文書は、案件の識別、作業 WBS、対象範囲、確認状況、経緯を管理します。質問と回答の本文は検討用 Markdown (`261205-systemd-live-verification-discussion.md`) に、決定事項は簡易 ADR (`261205-systemd-live-verification-lightadr.md`) に記載し、この文書には重複して記載しません。

## 案件の識別

検討 ID: 261205-systemd-live-verification

検討用 Markdown の版: 2

状態: 完了 (第 3 ゲートで成果物を承認。今回対策しなかった項目は残課題一覧に記載)

## 作業 WBS と進捗管理

小項目 (末端項目) 1 件ごとに、着手直前と完了直後にこの文書を更新します。決定事項は簡易 ADR に、見送り事項や範囲外の気付きは残課題一覧 (`261205-systemd-live-verification-backlog.md`) に記録します。対策元の残課題一覧 (`app/general` の棚卸しと `261130-cplat-service-backlog.md`) の状態と経緯も、進行に応じて随時更新します。

項目 4 の作業対象は、Q&A の回答に基づいて 2026-12-05 に見直しました。最終仕様の承認の後に着手します。

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 前提条件と要求事項の調査 (対策元の 8 項目の読解、`prod/libsrc/cplat/service/service_linux.c` と `service_linux_events.c` の現行の関数名と行の確認、`service-sample` の `install` の経路の確認、この WSL の systemd の状態の読み取り。対策元の状態の「検討中」への更新と継続案件の開始の記録は、統括が行う)
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261205-systemd-live-verification-discussion.md#q-001-sudo-で行う操作の範囲) から [Q-011](261205-systemd-live-verification-discussion.md#q-011-windows-の-scm-の確認の扱い)) の作成
    - ✅ 1.3. Q&A ターンごとのユーザー回答の受付と記録 (2026-12-05 09:20 に保存された回答を記録。全 Q が解決済み)
    - ✅ 1.4. 回答に基づく前提・制約の検証、簡易 ADR (`261205-systemd-live-verification-lightadr.md`) への決定事項の反映、WBS の見直し、対策元の残課題一覧への合意方針の反映 (LADR-001 から LADR-011 を記録。WBS の項目 4 を、手順書の新設と付録のソースに合わせて見直し)
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 最終仕様作成への着手)
    - ✅ 2.1. 全論点に対する未解決事項および質問の解消確認 (Q-001 から Q-011 が解決済み。観点別の確認はすべて確認済み)
    - ✅ 2.2. 方針・前提条件の合意確定 (簡易 ADR の各決定と、解決済みの Q の回答の一致を確認)
- ✅ 3. 最終決定事項 (最終仕様) の作成と承認の受付
    - ✅ 3.1. `261205-systemd-live-verification-design.md` の作成 (確認の項目、手順、期待する結果、後片付け、記録の形。対策元の状態を「対応中」へ更新)
    - ✅ 3.2. 最終仕様における受入条件と整合性の確認 (受入条件 AC-01 から AC-13 が、対策元の 8 項目と簡易 ADR の 11 件の決定をすべて覆うことを確認)
    - ✅ 3.3. 対話セッションにおける最終仕様の承認の受付 (第 2 ゲート) (2026-12-07 08:25 にユーザーが対話で承認)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. 手順書 `app/cplat/docs/service-systemd-manual-verification.md` の骨格 (目的、必要な環境、準備、項目 S1 から S7 の手順と期待する結果、後始末、結果の記録) と、付録の確認用プログラム (`svcverify.c`、`fakelogind.c`、`notifytool.c`) のソースの作成。一時ディレクトリでのビルドの確認 (08:47 委譲先 (kiro opus) が完了。付録の 3 本を警告なしでビルド)
    - ✅ 4.2. S1 生成した unit の一連の操作の確認 (`install`、`start`、`reload`、`stop`、`OOMScoreAdjust`、`uninstall`。`261130-cplat-service-backlog.md` の BL-001 の systemd の部分) (08:49 S1 合格)
    - ✅ 4.3. S2 起動回数の制限の確認 (棚卸しの BL-006) (08:50 拒否と reset-failed 後の受け付けは合格。Result は exit-code で start-limit-hit は出ない (期待と相違。手順書への反映で扱う))
    - ✅ 4.4. S3 起動の失敗、watchdog、`ExecReload` なしのリロードの拒否の確認 (棚卸しの BL-011) (08:52 S3 合格。コアは DefaultLimitCORESoft=0 のため採取されない)
    - ✅ 4.5. S4 `STOPPING=1` の後の通知の扱いの確認 (棚卸しの BL-005) (08:58 S4 の観察を記録 (STOPPING=1 の後は deactivating、READY と RELOADING で変化なし、watchdog は働かない))
    - ✅ 4.6. S5 インヒビター ロックの期限切れ、取り消し、fd の複製、サスペンドとシャットダウンの取り消しの確認 (棚卸しの BL-004) (09:00 S5 合格)
    - ✅ 4.7. S6 通知のソケットが詰まった状態での待ち時間の測定 (棚卸しの BL-015) (09:08 S6 の測定を記録 (詰まった間は sendmsg でブロックし 120 秒を超えて待ち続け、受信の再開で 0.1 秒以内に進む))
    - ✅ 4.8. S7 イベント監視スレッドの回収の期限の超過の確認 (棚卸しの BL-012) (09:18 合意した gdb のノンストップ モードは成立せず、LADR-013 により S7 は未確認として残課題 BL-001 へ記録。委譲先が切り替えたオール ストップ モードの結果は参考の観察)
    - ✅ 4.9. 後片付けの確認 (テスト用の unit、プロセス、専用のバス、一時ファイルの残留がないこと) (09:19 残留なし。libcplat.so は開始時と同じ)
    - ✅ 4.10. 手順書への結果の反映 (確認済みの環境と観察した値) と、`app/cplat/docs/README.md` へのリンクの追加。対策元の各項目の状態と確認結果は、項目の確認が終わるごとに更新 (統括が実施) (09:30 agy が手順書へ反映し、統括がレビューして S2 の推測の原因の記述を削除。README にリンクを追加。対策元の 8 項目の状態と経緯を更新)
    - ✅ 4.11. 機械的検証 (`text_style_jp.py`) の実施 (09:35 変更した 6 つの Markdown で指摘 0 件 (残課題一覧の 2 件を --in-place で修正))
    - ✅ 4.12. 受入条件への適合確認 (09:40 AC-11 は LADR-013 により未確認 (BL-001)。AC-13 の CI はコミットの後に確認。結果は「反映と検証の記録」) (06:26 第 3 ゲートでユーザーが承認。未確認の事項と未達の項目は、提示した扱い (残課題一覧) のまま受け入れ)
    - ✅ 4.13. 簡易 ADR の最終確認 (09:42 LADR-001 から LADR-013 が案件終了時点の決定であることを確認。変更なし)
    - ✅ 4.14. 残課題一覧 (`261205-systemd-live-verification-backlog.md`) の再構築と整理、対策元の各項目の最終状態の確定 (棚卸しの BL-009 は、Windows の個別の項目が残るため閉じない。BL-004 の実機でのサスペンドの確認と、`261130-cplat-service-backlog.md` の BL-001 の Windows の部分を転記) (09:48 BL-001 から BL-004 に整理 (BL-003 と BL-004 は対策元から転記)。対策元の 8 項目の最終状態を確定)
    - ✅ 4.15. 最終仕様の「確認に使うライブラリ」の前提を満たす再確認 (cplat への書き込みの順序の (1) から (5) のコミットを含む cplat をビルドした `libcplat.so` で S1 から S6 をやり直し、結果が変わる場合は手順書の「結果の記録」を改める。cplat のコミットは順序の最後) (停止理由: cplat への書き込みの順序の (5) (process-orchestration-sample-backlog-phase3 の cplat_ipc の新設) のコミット待ち。成果物 (手順書と README) は cplat の slv-wip ブランチに保存) ((5) の cplat_ipc のコミット (cplat 821a0cef) を含む cplat で再確認を kiro opus (slv415) へ委譲) (cplat 821a0cef ((1)〜(5) を含む) の libcplat.so で S1〜S6 をやり直し、合否と振る舞いは前回と同じ。手順書の観察した値を今回の測定値へ更新し、手順にない対照の確認の記述を削除。後片付け 6 点合格 (kiro slv415))
    - ✅ 4.16. cplat へのコミットとサブモジュールの参照の更新、CI の確認 (AC-13) (cplat へコミット (手順書、README の 2 件のリンク)、CI) (cplat 83baf04d、ルート 5a1eef60。CI 48080277647 で全ジョブ成功 (docs を含む)、*-warns なし、注釈なし)
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示 (第 3 ゲートの一括提示を待つ) (06:26 一括提示を実施)
    - ✅ 5.2. 対話セッションにおける成果物の承認の受付 (06:26 ユーザーが対話で「承認」と回答)

## 対象と参照資料

対象成果物: systemd の実機確認の手順書 `app/cplat/docs/service-systemd-manual-verification.md` (新設。付録に確認用プログラムのソースを載せる)、`app/cplat/docs/README.md` (手順書へのリンクの追加)、対策元の残課題一覧の各項目の確認結果です。cplat の製品のコード、単体テスト、既存の仕様の文書は変更しません。

今回の対象範囲: Linux の systemd の実機確認です。対策元の項目は次のとおりです。

Table: 対策元の項目と確認する内容

| 対策元 | 項目 | 確認する内容 |
| --- | --- | --- |
| `app/general` の棚卸し | BL-004 | インヒビター ロックの要求の期限切れ、取り消し、fd の複製、サスペンドとシャットダウンの取り消し |
| 同上 | BL-005 | `STOPPING=1` の後に届いた通知の systemd での扱い |
| 同上 | BL-006 | 起動回数の制限 (`start-limit-hit`) と `reset-failed` による復旧 |
| 同上 | BL-009 の Linux 分 | 親の項目。BL-011 と BL-012 の完了を反映する |
| 同上 | BL-011 | 起動の失敗の記録、watchdog の途絶による `SIGABRT` と再起動、`ExecReload` なしのリロードの拒否 |
| 同上 | BL-012 | イベント監視スレッドの回収が 30 秒を超えた場合の異常終了と、90 秒の `SIGKILL` |
| 同上 | BL-015 | `sd_notify()` がブロックする状態での停止とリロードの待ち時間 |
| `261130-cplat-service-backlog.md` | BL-001 の systemd の部分 | `install` が生成した unit の `start`、`reload`、`stop`、watchdog、`StartLimit`、`OOMScoreAdjust`、`uninstall` |

対象外: Windows の SCM の確認 (対策元に残す)、棚卸しの BL-007、BL-010、BL-013、BL-014 (Windows の管理者権限が要る)、GNOME のセッションが要る確認 (セッションのイベントの配送)、実際のサスペンドを伴う確認。

書き込み可能な検討文書: この文書、検討用 Markdown (`261205-systemd-live-verification-discussion.md`)、簡易 ADR (`261205-systemd-live-verification-lightadr.md`)

参照資料と版: ルート 6284ce14、`app/cplat` 797d22a3 (2026-12-05)。対象のコードは `app/cplat/prod/libsrc/cplat/service/service_linux.c`、`service_linux_events.c`、`app/cplat/prod/include/cplat/service/service.h`、`app/service-sample/prod/src/cmd/service-sample/` です。仕様は `app/cplat/docs/service-events.md` と `app/cplat/docs/systemd-oomkiller-advisory.md`、手順書の先例は `app/cplat/docs/account-session-manual-verification.md` です。

確認の環境 (2026-12-05 に読み取りで確認):

Table: 確認の環境の現状

| 項目 | 値 |
| --- | --- |
| OS | Oracle Linux Server 8.10 (WSL2) |
| systemd | 239 (239-82.0.13.el8_10.19)。PID 1 として動作し、`systemctl is-system-running` は `running` |
| sudo | パスワードなしで使用できる (`sudo -n true` が成功) |
| logind | `systemd-logind` が動作中 |
| 停止の期限の既定 | `DefaultTimeoutStopUSec=1min 30s` |
| コア ダンプ | `core_pattern` は `systemd-coredump` へのパイプ、`systemd-coredump.socket` が動作中、`DefaultLimitCORE=infinity`。対話のシェルの `ulimit -c` は 0 |
| 導入済みのツール | `systemd-run`、`systemd-notify`、`busctl`、`systemd-inhibit`、`coredumpctl`、`dbus-daemon`、`strace`、`gdb` |
| 既存の unit | `/etc/systemd/system` に、この案件に関係する `.service` はない |

対策元の記載と現行のコードの対応 (2026-12-05 に確認):

Table: 対策元の記載と現行のコードの対応

| 対策元の記載 | 現行のコード |
| --- | --- |
| `request_inhibit_lock_async()` 144 行と 569 行 | `service_linux_events.c` の 159 行 (宣言) と 607 行 (定義) |
| `cancel_inhibit_request()` 143 行と 561 行 | 同 158 行 (宣言) と 599 行 (定義) |
| `store_inhibit_fd()` 140 行と 457 行 | 同 155 行 (宣言) と 492 行 (定義) |
| `SVC_EVENTS_JOIN_TIMEOUT_MAX_MS` 64 行から 73 行、異常終了 335 行 | 同 70 行 (定義)、387 行から 403 行 (回収の待機と `CPLAT_ABORT`) |
| `service_linux.c` の通知 197 行、228 行、243 行 | `service_linux.c` の 197 行 (`READY=1` の前のロックの取得。送信は 206 行)、232 行 (`STOPPING=1` の送信)、253 行 (`RELOADING=1` の送信) |
| `service_linux.c` の起動回数の制限 76 行と 443 行 | 同 76 行 (到達可能性の検査)、448 行 (`StartLimitIntervalSec` と `StartLimitBurst` の出力) |
| `svc_wait_for_stop` | 公開 API の `cplat_service_wait_for_stop()` (`service.h` の 404 行) |

自走の前提: 回答の後は、この WSL だけで、確認、記録、後片付けまで進められます。特別な実機、Windows、GNOME は要りません。sudo の範囲は Q-001 の回答に従います。確認には実時間の待ち (起動回数の制限で約 20 秒、停止の期限で約 90 秒、watchdog で約 30 秒) を含みます。

並行する案件との関係:

- `261204-managed-system` (Windows 側のセッションが担当) は、`app/cplat` の `prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c`、`docs/functional-spec/runtime.md`、`docs/api-cheatsheet.md`、`test/include/mock_cplat.h`、`test/libsrc/mock_cplat/runtime/`、`test/src/libcplatTest/` を変更する見込みです。この案件の書き込み先の見込み (`app/cplat/docs/` の新しい手順書と `docs/prompts/current/`) とは重なりません。同じサブモジュールのため、コミットと push の順序は統括が調整します。
- 確認は、ビルド済みの `libcplat.so` を使います。確認の途中で cplat を作り直すと、確認用プログラムが参照するライブラリが変わるため、cplat の make と確認は直列に行います。
- OS 全体へ影響する操作 (実 logind の停止など) は、同じ WSL のほかの案件のビルドとテストを巻き込むため、Q-001、Q-003、Q-005、Q-007 で行わない案を推奨しています。

## 観点別の確認

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 対策元の 8 項目が、実 systemd での確認と記録を求めている。利用者は cplat のサービス基盤の保守者 |
| 範囲・境界 | 確認済み | 起動の失敗の記録は `on_start` が失敗を返す条件で確認し、BL-011 のこの部分は確認済みとする ([Q-013](261205-systemd-live-verification-discussion.md#q-013-イベント監視スレッドの起動の失敗の確認の方法))。修正は含めず残課題へ記録する ([Q-008](261205-systemd-live-verification-discussion.md#q-008-確認で不具合が見つかった場合の扱い))。Windows は対象外で対策元に残す ([Q-011](261205-systemd-live-verification-discussion.md#q-011-windows-の-scm-の確認の扱い))。サスペンドとシャットダウンの取り消しは模擬で確認し、実機は残課題に残す ([Q-004](261205-systemd-live-verification-discussion.md#q-004-サスペンドとシャットダウンの取り消しの確認)) |
| 入力・根拠 | 確認済み | 対策元の残課題一覧、現行のコード (上の対応表。cplat 55a19892 でも行の位置が同じことを 2026-12-05 に再確認)、環境の読み取りの結果 |
| 整合性・依存関係 | 確認済み | sudo はこれまでの許可の範囲に収め ([Q-001](261205-systemd-live-verification-discussion.md#q-001-sudo-で行う操作の範囲))、加えるのは `svcverify` のコア ダンプのファイルの削除だけ ([Q-015](261205-systemd-live-verification-discussion.md#q-015-確認で保存されたコア-ダンプの扱い))。手順書には経緯を書かず、最終形だけを載せる。実施日は載せない ([Q-009](261205-systemd-live-verification-discussion.md#q-009-手順と結果の記録の置き場所)、[Q-012](261205-systemd-live-verification-discussion.md#q-012-手順書の結果の記録に実施日を載せるか))。並行する案件との書き込み先とコミットの順序は、最終仕様に記載 |
| 実現性・例外 | 確認済み | 測定の上限は 120 秒 ([Q-014](261205-systemd-live-verification-discussion.md#q-014-通知のソケットが詰まった状態での測定の上限))。前提が成り立たない項目は残課題へ記録して未確認として残す ([Q-016](261205-systemd-live-verification-discussion.md#q-016-確認の方法の前提が成り立たなかった場合の扱い))。ほかに [Q-002](261205-systemd-live-verification-discussion.md#q-002-生成した-unit-の確認に使う登録の方法)、[Q-003](261205-systemd-live-verification-discussion.md#q-003-logind-が応答しない状態の作り方)、[Q-005](261205-systemd-live-verification-discussion.md#q-005-通知のソケットが詰まった状態の作り方)、[Q-006](261205-systemd-live-verification-discussion.md#q-006-イベント監視スレッドの回収が期限を超える状態の作り方)、[Q-007](261205-systemd-live-verification-discussion.md#q-007-コア-ダンプの設定の変更)。着手時に確かめる事項と、成り立たない場合の扱いは、最終仕様の「未確認の事項」に記載 |
| 受入条件・検証 | 確認済み | [Q-009](261205-systemd-live-verification-discussion.md#q-009-手順と結果の記録の置き場所)、[Q-010](261205-systemd-live-verification-discussion.md#q-010-確認用プログラムの置き場所)。受入条件は最終仕様の AC-01 から AC-13 |

## 質問一覧

各 Q の本文は検討用 Markdown にあります。

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261205-systemd-live-verification-discussion.md#q-001-sudo-で行う操作の範囲) | sudo で行う操作の範囲 | 解決済み | Q-002、Q-003、Q-007 | [LADR-001](261205-systemd-live-verification-lightadr.md) |
| [Q-002](261205-systemd-live-verification-discussion.md#q-002-生成した-unit-の確認に使う登録の方法) | 生成した unit の確認に使う登録の方法 | 解決済み | Q-001、Q-010 | [LADR-002](261205-systemd-live-verification-lightadr.md) |
| [Q-003](261205-systemd-live-verification-discussion.md#q-003-logind-が応答しない状態の作り方) | logind が応答しない状態の作り方 | 解決済み | Q-001、Q-004 | [LADR-003](261205-systemd-live-verification-lightadr.md) |
| [Q-004](261205-systemd-live-verification-discussion.md#q-004-サスペンドとシャットダウンの取り消しの確認) | サスペンドとシャットダウンの取り消しの確認 | 解決済み | Q-003 | [LADR-004](261205-systemd-live-verification-lightadr.md) |
| [Q-005](261205-systemd-live-verification-discussion.md#q-005-通知のソケットが詰まった状態の作り方) | 通知のソケットが詰まった状態の作り方 | 解決済み | Q-001 | [LADR-005](261205-systemd-live-verification-lightadr.md) |
| [Q-006](261205-systemd-live-verification-discussion.md#q-006-イベント監視スレッドの回収が期限を超える状態の作り方) | イベント監視スレッドの回収が期限を超える状態の作り方 | 解決済み | Q-007 | [LADR-006](261205-systemd-live-verification-lightadr.md) |
| [Q-007](261205-systemd-live-verification-discussion.md#q-007-コア-ダンプの設定の変更) | コア ダンプの設定の変更 | 解決済み | Q-001、Q-006 | [LADR-007](261205-systemd-live-verification-lightadr.md) |
| [Q-008](261205-systemd-live-verification-discussion.md#q-008-確認で不具合が見つかった場合の扱い) | 確認で不具合が見つかった場合の扱い | 解決済み | なし | [LADR-008](261205-systemd-live-verification-lightadr.md) |
| [Q-009](261205-systemd-live-verification-discussion.md#q-009-手順と結果の記録の置き場所) | 手順と結果の記録の置き場所 | 解決済み | Q-010、Q-011 | [LADR-009](261205-systemd-live-verification-lightadr.md) |
| [Q-010](261205-systemd-live-verification-discussion.md#q-010-確認用プログラムの置き場所) | 確認用プログラムの置き場所 | 解決済み | Q-002、Q-009 | [LADR-010](261205-systemd-live-verification-lightadr.md) |
| [Q-011](261205-systemd-live-verification-discussion.md#q-011-windows-の-scm-の確認の扱い) | Windows の SCM の確認の扱い | 解決済み | Q-009 | [LADR-011](261205-systemd-live-verification-lightadr.md) |
| [Q-012](261205-systemd-live-verification-discussion.md#q-012-手順書の結果の記録に実施日を載せるか) | 手順書の結果の記録に実施日を載せるか | 解決済み | Q-009 | [LADR-009](261205-systemd-live-verification-lightadr.md) |
| [Q-013](261205-systemd-live-verification-discussion.md#q-013-イベント監視スレッドの起動の失敗の確認の方法) | イベント監視スレッドの起動の失敗の確認の方法 | 解決済み | Q-002 | [LADR-012](261205-systemd-live-verification-lightadr.md) |
| [Q-014](261205-systemd-live-verification-discussion.md#q-014-通知のソケットが詰まった状態での測定の上限) | 通知のソケットが詰まった状態での測定の上限 | 解決済み | Q-005 | [LADR-005](261205-systemd-live-verification-lightadr.md) |
| [Q-015](261205-systemd-live-verification-discussion.md#q-015-確認で保存されたコア-ダンプの扱い) | 確認で保存されたコア ダンプの扱い | 解決済み | Q-001、Q-007 | [LADR-001](261205-systemd-live-verification-lightadr.md)、[LADR-007](261205-systemd-live-verification-lightadr.md) |
| [Q-016](261205-systemd-live-verification-discussion.md#q-016-確認の方法の前提が成り立たなかった場合の扱い) | 確認の方法の前提が成り立たなかった場合の扱い | 解決済み | Q-003、Q-004、Q-005、Q-006、Q-008 | [LADR-013](261205-systemd-live-verification-lightadr.md) |

## 対象成果物と合意版

最終決定事項 (最終仕様) の設計書: `261205-systemd-live-verification-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 1 (2026-12-05 12:45 に残懸念なしを確認)

最終仕様 (design.md) の合意版 (第 2 ゲート): 未承認 (2026-12-05 12:40 に作成した版の承認待ち)

更新予定の成果物: `app/cplat/docs/service-systemd-manual-verification.md` (新設)、`app/cplat/docs/README.md` (リンクの追加)、対策元の残課題一覧 (`261130-cplat-service-backlog.md` の BL-001、`../../../../general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` の BL-004、BL-005、BL-006、BL-009、BL-011、BL-012、BL-015)、この案件の残課題一覧 (`261205-systemd-live-verification-backlog.md`、新設)。cplat の製品のコードと単体テストは変更しない

受入条件: 最終仕様の AC-01 から AC-13。要約は、手順書の新設とリンク (AC-01)、付録のソースのビルド (AC-02)、項目 S1 から S7 の確認と記録 (AC-03 から AC-11)、後片付け (AC-12)、対策元の 8 項目の更新と製品のコードに差分がないこと (AC-13)。検証はすべて Linux (この WSL) で行い、Windows 側のセッションへの依頼はない

## 経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-05 08:40 | 案件の開始 | 次のイテレーションに向けて、統括の指示で全体管理文書と検討用 Markdown を先行して作成。実装 (確認の実施) の着手は、いまのイテレーションの完了後 |
| 2026-12-05 10:55 | ユーザーの回答の記録 | 全 11 問とも推奨案。Q-009 (手順書に結果も載せる) は、正本に経緯を残さない方針に合わせ、確認の手順と確かめられる振る舞いを最終形として記載する |
| 2026-12-05 12:40 | 簡易 ADR の作成と作業 WBS の見直し | 簡易 ADR に LADR-001 から LADR-011 を記録。作業 WBS の項目 4 を、手順書の新設と付録のソースに合わせて見直し |
| 2026-12-05 12:45 | 第 1 ゲートの通過 | 全 11 問が解決済みで、観点別の確認がすべて確認済み。簡易 ADR の各決定と回答の一致を確認し、最終仕様の作成に着手 |
| 2026-12-05 12:40 | 最終仕様の作成 | `261205-systemd-live-verification-design.md` を作成。対策元の 8 項目の状態を「対応中」へ更新。第 2 ゲート (ユーザーの承認) の待ち |
| 2026-12-05 23:40 | 確認項目の追加 (版 2) | 最終仕様の案を監査し、回答で決まっていない判断 5 件を Q-012 から Q-016 として検討用 Markdown へ追記。最終仕様の該当箇所に「未決定」の注記を追加。先行する案件 `261204-managed-system` による `service_linux.c` と `docs/README.md` の変更との整合を、最終仕様に追記。回答を反映してから第 2 ゲートの承認を依頼する |
| 2026-12-06 11:31 | 追加の Q の回答の記録 | 追加の Q 5 件の回答を記録した。簡易 ADR と最終仕様へ反映する |
| 2026-12-06 11:50 | 追加の Q の回答の反映 | Q-012 A、Q-013 A、Q-014 A、Q-015 B (推奨は A)、Q-016 A を簡易 ADR に反映 (LADR-001、LADR-005、LADR-007、LADR-009 を補足し、LADR-012 と LADR-013 を追加)。最終仕様の「未決定」の注記を決定した内容に置き換え、Q-015 B に合わせて sudo の範囲、後片付け、書き込み先、受入条件 AC-12 を改めた。点検で、回答と規範から一意に導けない判断は残っていないことを確かめた (新しい Q なし)。観点別の確認をすべて確認済みにした。第 2 ゲートの承認待ち |
| 2026-12-07 08:25 | 最終仕様の承認 (第 2 ゲート) | ユーザーが対話で、承認待ちの案件をすべて承認した (「承認待ちの案件をすべて承認します。Windows, wsl で分担して順次進めてください」)。統括 (WSL 側の c-mod-wsl) が作業順を立て、委譲先と Windows 側のセッション (c-mod-win) と連携して進める |
| 2026-12-07 09:50 | 確認の実施と、前提の未達の判明 | 作業 4.1 から 4.9 を委譲先 (kiro-cli の claude-opus-5.5) が実施し、統括がレビューして 4.10 から 4.14 を行った。S7 は合意した gdb のノンストップ モードが成立せず、LADR-013 により未確認 (BL-001)。S2 は start-limit-hit が出ない (BL-002)。整理の段階で、最終仕様の「確認に使うライブラリ」(cplat への書き込みの順序の (1) から (5) のコミットを含む cplat で確認する) を満たさずに、managed-system のコミットだけを含む cplat (32235099 の時点) で確認していたことが分かった (統括の段取りの誤り)。確認の間に libcplat.so は変わっていない (開始時と終了時の sha256 が同じ)。(2) から (4) はテストだけの変更で libcplat.so を変えないが、(5) は cplat_ipc を新設するため、作業 WBS に 4.15 (再確認) と 4.16 (コミットと CI) を加えた |
| 2026-12-09 06:26 | 第 3 ゲートの通過 | 全案件の一括提示に対し、ユーザーが対話で「承認」と回答した。未確認の事項と未達の項目は、提示した扱い (残課題一覧) のまま受け入れた |

## 反映と検証の記録

対応箇所: `app/cplat/docs/service-systemd-manual-verification.md` (新設。付録に `svcverify.c`、`fakelogind.c`、`notifytool.c`)、`app/cplat/docs/README.md` (リンクの追加)、対策元の `app/general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` の 7 項目と `261130-cplat-service-backlog.md` の BL-001 の状態と経緯。

確認の環境: Oracle Linux 8.10 (WSL2)、systemd 239、2026-12-07。確認は委譲先 (kiro-cli の claude-opus-5.5) が実施し、観察の記録を統括がレビューしました。

Table: 受入条件の確認結果

| ID | 結果 | 根拠 |
| --- | --- | --- |
| AC-01 | 合格 | 節の構成を読み合わせで確認。README からのリンクを追加。`text_style_jp.py --dry-run` の指摘 0 件 |
| AC-02 | 合格 | 3 本を一時ディレクトリで警告なしにビルド (作業 4.1) |
| AC-03 | 合格 | S1 の 7 操作をすべて記録 |
| AC-04 | 合格 (記録) | 4 点を確認して記録。起動の拒否と `reset-failed` の後の受け付けは期待どおり。停止は約 26 秒、`Result` は `exit-code` のままで期待と異なり、手順書の合否は「一部不合格」。残課題 BL-002 |
| AC-05 | 合格 | S3 の 3 点を記録。コア ダンプは `DefaultLimitCORESoft=0` のため採取されず、journal の `SIGABRT` の記録を証跡にした (最終仕様の S7 の扱いと同じ) |
| AC-06 | 合格 | 通知の 3 通りに加え、通知なしと、対照 (`STOPPING=1` なし) を記録 |
| AC-07 | 合格 | 専用のバスと偽の logind で (1) と (2) を記録 |
| AC-08 | 合格 | 実 logind で delay ロック 2 件と fd の保持を記録 |
| AC-09 | 合格 | シグナルの模擬で (4) を記録。実機でのサスペンドの確認は残課題一覧へ記録 (作業 4.14) |
| AC-10 | 合格 | リロードと停止の両方で 120 秒を超えて待ち続け、受信の再開から 0.1 秒以内に進むことを記録 |
| AC-11 | 不合格 (未確認) | 合意した gdb のノンストップ モードでは、`continue` が停止の通知で戻り終了まで待てなかった。LADR-013 により方法を切り替えず、手順書の S7 を「未確認」とし、残課題 BL-001 に記録 |
| AC-12 | 合格 | 6 点の残留なし。コア ダンプは保存されず、削除したファイルなし |
| AC-13 | 合格 (CI は未確認) | 対策元の 8 項目を更新。期待と異なった事象は BL-001 と BL-002 に記録。この案件による `prod/` と `test/` の差分なし (`prod/libsrc/cplat/console/README.md` の差分は案件 261204-managed-system の修正)。CI はコミットの後に確認 |
