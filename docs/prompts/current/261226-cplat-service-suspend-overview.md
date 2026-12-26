<!--
生成元: agree-before-implement スキル
文書種別: 全体管理文書 (overview)
最終更新日時: 2026-12-26 23:11:35 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53UCcynRuFpvpHwADCx
稼働 OS: Linux (WSL)
上流文書: `261205-systemd-live-verification-backlog.md`、`261201-clock-time-types-followup-backlog.md`、`261130-cplat-account-session-backlog.md`、`261220-cplat-fork-child-contract-backlog.md`、`../../../../general/docs/prompts/current/261220-lab-vm-verification-backlog.md` (削除あり)
下流文書: `261226-cplat-service-suspend-discussion.md`、`261226-cplat-service-suspend-lightadr.md`、`261226-cplat-service-suspend-design.md`、`261226-cplat-service-suspend-backlog.md` (未作成・削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。この文書と最新の検討用 Markdown、対象成果物の実態を照合し、作業 WBS の `← **CURRENT**` (並行待機時は `🔁️`) から再開します。
-->

# 261226 休止からの復帰とサービスの実機検証 全体管理

## 案件の識別

検討 ID: 261226-cplat-service-suspend

検討用 Markdown の版: 2

状態: 完了

## 作業 WBS と進捗管理

凡例: ⏸️ 未着手、🔁️ 実施中、🚫 ブロック中、⚠️ 要注意、✅ 完了。現在取り組んでいる末端項目の末尾に `← **CURRENT**` を付けます。

- ✅ 1. 検討用 Markdown のための情報収集と質問の実施
    - ✅ 1.1. 残課題 8 件の現状、cplat の実装と文書、OS の資料の調査
    - ✅ 1.2. 課題・論点の抽出と確認項目 ([Q-001](261226-cplat-service-suspend-discussion.md#q-001-休止から復帰したサービスの監視の扱い)、[Q-002](261226-cplat-service-suspend-discussion.md#q-002-休止の時間を単調時刻に含めるか)、[Q-003](261226-cplat-service-suspend-discussion.md#q-003-windows-で止まったサービスの検出)、[Q-004](261226-cplat-service-suspend-discussion.md#q-004-停止が終わらないサービスの確認方法)、[Q-005](261226-cplat-service-suspend-discussion.md#q-005-管理者が別のユーザーとして起動する経路の扱い)) の作成
    - ✅ 1.3. ユーザー回答の受付と記録
    - ✅ 1.4. 回答検証、簡易 ADR (`lightadr.md`) 反映、WBS 見直し
- ✅ 2. 前提合意と残懸念の解消 (第 1 ゲート: 自動通過)
    - ✅ 2.1. 全論点の未解決事項・質問の解消確認
    - ✅ 2.2. 対策元への合意内容の記録・簡易 ADR 一致確認・合意版記録
- ✅ 3. 最終仕様 (`design.md`) の作成と承認の受付 (第 2 ゲート)
    - ✅ 3.1. 最終仕様 (`261226-cplat-service-suspend-design.md`) の作成と対策元の状態更新
    - ✅ 3.2. 受入条件と整合性の確認
    - ✅ 3.3. 最終仕様の承認の受付 (第 2 ゲート)
- ✅ 4. 承認された最終仕様に従った作業の実施
    - ✅ 4.1. サービスの監視の変更とテスト (`service_linux_events.c`、`service_linux.c`、`service_windows.c`、新規の `service_windows_watchdog.c`、`service.h`、testfw の mock)
    - ✅ 4.2. 単調時刻の契約の変更 (`monotonic_time.h`、`clock.md`、`sync.md`、`api-cheatsheet.md`)
    - ✅ 4.3. トークンでの起動の変更とテスト (`process.c`、`process.h`)
    - ✅ 4.4. アカウント、セッション、サービスの文書への制約の反映
    - ✅ 4.5. 2 つの実機検証手順と付録のプログラムの修正、Windows のサービスの手順書の作成
    - ✅ 4.6. 局所テストおよび機械的検証の実施
    - ✅ 4.7. WSL の systemd 239 での確認
    - ✅ 4.8. 検証機での確認 (cmk-lab2 と cmk-lab3 で実施)
    - ✅ 4.9. 受入条件への適合確認と対策元への結果記録
    - ✅ 4.10. 簡易 ADR (`lightadr.md`) の最終確認
    - ✅ 4.11. 残課題一覧 (`backlog.md`) の再構築と対策元の最終確認
- ✅ 5. 成果物の承認の受付 (第 3 ゲート)
    - ✅ 5.1. 成果物・検証結果・残課題の提示
    - ✅ 5.2. 成果物の承認の受付 (第 3 ゲート・終了処理)

## 対象と参照資料

対象成果物 (候補): [サービスの公開ヘッダー](../../../prod/include/cplat/service/service.h)、[Linux のイベント監視](../../../prod/libsrc/cplat/service/service_linux_events.c)、[Windows のサービス](../../../prod/libsrc/cplat/service/service_windows.c)、[単調時刻の公開ヘッダー](../../../prod/include/cplat/clock/monotonic_time.h)、[プロセスの起動](../../../prod/libsrc/cplat/runtime/process.c)、[機能仕様](../../functional-spec/README.md)、[サービス イベントのタイミング](../../service-events.md)、[systemd の実機検証手順](../../service-systemd-manual-verification.md)、[アカウントとセッションの実機検証手順](../../account-session-manual-verification.md)

今回の対象範囲: 次の表の残課題 8 件の調査と対策

Table: 対象の残課題と、調査した時点の状況

| 残課題 | 内容 | 状況 | 扱い |
| --- | --- | --- | --- |
| [systemd の BL-005](261205-systemd-live-verification-backlog.md) | 休止から復帰した直後の強制終了 | 残っている | [Q-001](261226-cplat-service-suspend-discussion.md#q-001-休止から復帰したサービスの監視の扱い)、[Q-003](261226-cplat-service-suspend-discussion.md#q-003-windows-で止まったサービスの検出) |
| [systemd の BL-001](261205-systemd-live-verification-backlog.md) | S7 の `gdb` による確認の不成立 | 残っている | [Q-004](261226-cplat-service-suspend-discussion.md#q-004-停止が終わらないサービスの確認方法) |
| [systemd の BL-002](261205-systemd-live-verification-backlog.md) | S2 で `start-limit-hit` が示されない | 残っている。原因は手順書の期待の誤り | 前提とした事項 |
| [時計の BL-004](261201-clock-time-types-followup-backlog.md) | 休止の間も進む単調時計 | 残っている | [Q-002](261226-cplat-service-suspend-discussion.md#q-002-休止の時間を単調時刻に含めるか) |
| [アカウントの BL-005](261130-cplat-account-session-backlog.md) | 実機で分かった制約の未反映 | 4 項目とも残っている | P6 は [Q-005](261226-cplat-service-suspend-discussion.md#q-005-管理者が別のユーザーとして起動する経路の扱い)。P5、P7、P9 は前提とした事項 |
| [fork の子の BL-001](261220-cplat-fork-child-contract-backlog.md) | 付録の `service-events` と M9 の未確認 | 実機での確認は済み。修正だけが残る | 下の「解消していた項目」 |
| [検証機の BL-003](../../../../general/docs/prompts/current/261220-lab-vm-verification-backlog.md) | SELinux で手順の一時ディレクトリが使えない | 残っている | 前提とした事項 |
| [検証機の BL-004](../../../../general/docs/prompts/current/261220-lab-vm-verification-backlog.md) | 付録のプログラムが Linux でサービスを開始できない | 残っている | 前提とした事項 |

書き込み可能な検討文書: この文書、検討用 Markdown (`discussion.md`)、簡易 ADR (`lightadr.md`)、残課題一覧 (`backlog.md`、必要時・対策元過去分を含む)

参照資料と版:

- cplat ef0493f3
- [検証機での確認の記録](../../../../general/docs/prompts/current/261220-lab-vm-verification-overview.md) の「反映と検証の記録」(G3 から G5)
- systemd v239、v252、v258 のソース: [service.c](https://github.com/systemd/systemd/blob/v252/src/core/service.c)、[manager.c](https://github.com/systemd/systemd/blob/v252/src/core/manager.c)、[logind-dbus.c](https://github.com/systemd/systemd/blob/v252/src/login/logind-dbus.c)、[NEWS](https://github.com/systemd/systemd/blob/v258/NEWS)
- Linux v5.14: [idle.c](https://github.com/torvalds/linux/blob/v5.14/kernel/sched/idle.c)、[休止の処理の説明](https://github.com/torvalds/linux/blob/v5.14/Documentation/admin-guide/pm/suspend-flows.rst)
- Microsoft Learn: [サービスの制御ハンドラー](https://learn.microsoft.com/en-us/windows/win32/api/winsvc/nc-winsvc-lphandler_function_ex)、[モダン スタンバイ](https://learn.microsoft.com/en-us/windows-hardware/design/device-experiences/prepare-software-for-modern-standby)、[Desktop Activity Moderator](https://learn.microsoft.com/en-us/windows/compatibility/desktop-activity-moderator)

### 休止と監視の期限の関係

- **期限の時計**: systemd は、ウォッチドッグの期限を `CLOCK_MONOTONIC` で数えます (`service.c` の `service_start_watchdog`)。
- **時計が進む理由**: Linux は、CPU を休ませるためのドライバー (cpuidle) がない場合、時計を止める処理を通らずに CPU を待機させます (`idle.c` の `cpuidle_idle_call`)。検証機の Linux には、このドライバーがありませんでした。
- **cplat の通知の受け取り**: 休止の開始と終了の通知 (`PrepareForSleep`) は、`on_event` を登録したサービスだけが購読します (`service_linux_events.c` の `events_thread_func`)。
- **Windows**: SCM には、サービスの生存を監視する機能がありません。制御ハンドラーが 30 秒以内に戻らない場合に、SCM がエラーを返すだけです。

### 期限を延ばす通知の調査

systemd は 231 以降、サービスが `WATCHDOG_USEC=` で期限を変えられます。この通知は、期限の変更と同時に、数え直しも行います。

期限を 0 にする方法は使えません。v239 の `service_start_watchdog` は、0 を受け取ると、動いているタイマーを止めずに戻るためです。v240 以降は止めます。  
手元の systemd 239 で、利用者の権限の一時的なサービスを使って試した結果も、ソースと一致しました。

Table: `WatchdogSec=5` のサービスで 12 秒間通知を止めた結果 (systemd 239)

| 止める前に送った通知 | 起動から強制終了までの時間 |
| --- | --- |
| なし | 5.22 秒 |
| `WATCHDOG_USEC=0` | 5.21 秒 |
| `WATCHDOG_USEC=3153600000000000` | 18.19 秒 (約 13 秒の時点で期限を 5 秒に戻し、その後は通知しない) |

休止が始まる前に、systemd が通知を処理することも確かめました。systemd は、`sd_notify` の通知を、休止の開始を頼む D-Bus の要求より高い優先度で処理します (v239、v252、v258 の `manager.c` と `dbus.c`)。cplat が通知を送ってから休止の遅延のロックを解放すれば、順序が入れ替わりません。

### 質問にせず前提とした事項

サービスの監視 (Q-001 で A を選んだ場合):

- **延ばす期限の値**: 0 や無限ではなく、大きな有限の値にする。systemd 239 でも働くようにするため。
- **送る順序**: 休止の開始では、利用側の `on_event` を呼ぶ前に期限を延ばす。`on_event` が長くかかっても、延長が遅れないようにするため。
- **戻す期限の値**: unit の `WatchdogSec=` の値 (`sd_watchdog_enabled()` が返す値) に戻す。休止に失敗した場合も、logind は終了の通知を送るため、期限は元に戻る。
- **`on_event` のないサービス**: `PrepareForSleep` だけを購読し、休止の遅延のロックだけを取得する。セッションとシャットダウンの通知は、これまでどおり `on_event` がある場合に限る。

systemd の実機検証手順の S2 (起動回数の制限):

- **合否の指標**: `Result` が `start-limit-hit` になることを条件から除く。代わりに、`ActiveState=failed`、`Result=exit-code`、journal の `Start request repeated too quickly.`、起動の拒否、`reset-failed` の後の受け付けで判定する。
- **理由**: systemd は、直前の起動の失敗が `Result` に残っている場合、`start-limit-hit` で上書きしない (`service_enter_dead`)。v239、v252、v258 で同じ処理のため、版ごとの条件は不要。
- **止まるまでの時間**: 約 20 秒を約 26 秒に直す。5 秒の遅延が 4 回ではなく 5 回あり、6 回目の起動の要求で止まるため。

2 つの実機検証手順の一時ディレクトリ:

- **場所**: 両方の手順書で、`/tmp` を `/var/tmp` に変える。
- **SELinux**: 準備の節に `getenforce` での確認を加え、`Enforcing` の場合は、systemd から起動する実行ファイルに `chcon -t bin_t` を実行する手順を示す。検証機では、この方法で S2、M8、M9 を実施できた。

アカウントとセッションの実機検証手順:

- **サービスの開始**: 付録の `main` で、`service` と `service-events` の分岐の先頭に `cplat_service_prepare_run()` を加える。
- **結果コードの名前**: 付録の `result_name` に `CPLAT_ERR_TIMEOUT` を加える。
- **M6 の手順 4 の表示の例**: `detail.domain=2 detail.code=...` を、実際の値の `detail.domain=0 detail.code=0` に直す。

実機で分かった制約の文書への反映:

- **P5 (Windows のパスワードなしのトークン)**: 別の機器のネットワーク共有は使えない。DPAPI と EFS は、同じユーザーが先にパスワードでログオンしていれば使える場合があり、再起動の直後は失敗する。「制約があります」とだけ書いている `account_token.h`、`session_windows.h`、`account.md`、`session.md`、`api-cheatsheet.md` に、この内容を加える。
- **P7 (Windows のログオフ)**: ログオフの通知の時点では、ユーザー名が空になる。`service-events.md` の「実機で未確認です」を、この結果に直す。
- **P9 (Linux の GUI の起動)**: GNOME の Xorg のセッションでは、logind が画面の名前を持たないため、利用側が `DISPLAY` を指定する必要がある。`XAUTHORITY` は不要だった。GNOME の Wayland では、追加の指定なしで表示できた。確認した環境を添えて、`session.h`、`session.md`、`api-cheatsheet.md` に書く。
- **Linux のセッションのイベント**: `service-events.md` が未確認としている `Active` の変化の通知は、届くことを確認済み。`SessionRemoved` の時点では、ユーザーを取得できない。どちらも記載を直す。

### 解消していた項目

fork の子の BL-001 が求めていた実機での確認は、2026-12-22 に両方の OS で済んでいます ([手順書の結果の記録](../../account-session-manual-verification.md#結果の記録) の M9)。  
Linux では、`cplat_service_prepare_run()` を加えた複製で合格しました。手順書の付録そのものは直っていないため、修正は検証機の BL-004 として扱います。

### 実機での確認の方法

いま検証機は、[開発環境の部品の最新化](../../../../general/docs/prompts/current/261226-toolchain-refresh-overview.md) の評価に使われています。2026-12-26 18:39 の記録では、cmk-lab3 と cmk-lab4 (Windows) で評価が続いており、cmk-lab1 と cmk-lab2 (Oracle Linux 9) も、同じ案件の評価に使う計画です。  
この案件の検証機での確認は、その評価が終わってから始めます。この調査では、検証機に接続していません。

検証機がなくても確かめられる項目は、WSL の systemd 239 で先に行います。

Table: 確認の項目と環境

| 確認すること | 環境 | 方法 |
| --- | --- | --- |
| 休止の間の期限の延長 (Q-001 の A) | WSL | 手順書の偽の logind で休止の開始を通知し、サービスを `SIGSTOP` で 30 秒より長く止める。`SIGCONT` と終了の通知の後も動き続け、その後に `on_run` を止めると期限切れになることを確かめる |
| 実際の休止からの復帰 (Q-001 の A) | cmk-lab1 | `systemctl suspend` で 30 秒より長く休止させ、画面のキー入力で復帰させる。`NRestarts=0` とメイン PID が変わらないことを確かめる。`on_event` のないサービスでも行う |
| S2 と S7 | WSL | 改めた手順書のとおりに実施する |
| SELinux での手順 | cmk-lab1 | 改めた準備の手順で、S1、S2、M9 の起動と停止を行う |
| M9 の付録のプログラム | WSL と cmk-lab1 | WSL では起動と停止、cmk-lab1 ではログオンのイベントまで確かめる |
| 止まったサービスの検出 (Q-003 の A) | cmk-lab3 | `on_run` が止まるサービスを登録し、期限での異常終了と、5 秒後の再起動を確かめる。休止状態 (S4) からの復帰では終了しないことも確かめる |
| 管理者からの起動 (Q-005) | cmk-lab3 | A の場合は、トークンでの起動が権限不足になり、`cplat_process_windows_start_with_logon()` で起動した子の出力を読めることを確かめる。B と C の場合は、いまの cplat で子が止まるかを先に確かめる |

cmk-lab3 の休止状態からの復帰は、前回 7 回のうち 3 回が Windows の異常終了で失敗しました。同じ失敗が起きた場合は、cplat の不具合と区別して記録します。  
モダン スタンバイは、4 台の検証機では試せません。

## 観点別の確認

Table: 前提条件の確認状況

| 観点 | 状態 | 根拠・関連 Q |
| --- | --- | --- |
| 目的・利用者 | 確認済み | 残課題 8 件。休止する機器で cplat のサービスと待機を使う利用者と、実機検証の手順を実施する人が対象 |
| 範囲・境界 | 確認済み | Windows での検出を加える ([Q-003](261226-cplat-service-suspend-discussion.md#q-003-windows-で止まったサービスの検出)) |
| 入力・根拠 | 確認済み | cplat の実装、検証機の記録、systemd と Linux のソース、Microsoft の資料、手元での試行 |
| 整合性・依存関係 | 確認済み | 前の案件の 2 つの決定を置き換える ([Q-002](261226-cplat-service-suspend-discussion.md#q-002-休止の時間を単調時刻に含めるか)、[Q-005](261226-cplat-service-suspend-discussion.md#q-005-管理者が別のユーザーとして起動する経路の扱い))。回答どうしの矛盾はない |
| 実現性・例外 | 確認済み | 休止の間だけ期限を延ばす ([Q-001](261226-cplat-service-suspend-discussion.md#q-001-休止から復帰したサービスの監視の扱い))。小さなプログラムと systemd 239 で動作を確かめた。モダン スタンバイでの動作は確かめられないため、制限として文書に書く |
| 受入条件・検証 | 確認済み | S7 は確認用のサービスで確かめる ([Q-004](261226-cplat-service-suspend-discussion.md#q-004-停止が終わらないサービスの確認方法))。受入条件は最終仕様に 14 件を定めた |

## 質問一覧

Table: 質問の状態

| Q-ID | 論点 | 状態 | 依存・関連 | 反映先の決定 |
| --- | --- | --- | --- | --- |
| [Q-001](261226-cplat-service-suspend-discussion.md#q-001-休止から復帰したサービスの監視の扱い) | 休止から復帰したサービスの監視の扱い | 解決済み | [Q-002](261226-cplat-service-suspend-discussion.md#q-002-休止の時間を単調時刻に含めるか)、[Q-003](261226-cplat-service-suspend-discussion.md#q-003-windows-で止まったサービスの検出) | [LADR-002](261226-cplat-service-suspend-lightadr.md#ladr-002-休止から復帰したサービスの監視) |
| [Q-002](261226-cplat-service-suspend-discussion.md#q-002-休止の時間を単調時刻に含めるか) | 休止の時間を単調時刻に含めるか | 解決済み | [Q-001](261226-cplat-service-suspend-discussion.md#q-001-休止から復帰したサービスの監視の扱い) | [LADR-003](261226-cplat-service-suspend-lightadr.md#ladr-003-単調時刻と休止の時間) |
| [Q-003](261226-cplat-service-suspend-discussion.md#q-003-windows-で止まったサービスの検出) | Windows で止まったサービスの検出 | 解決済み | [Q-001](261226-cplat-service-suspend-discussion.md#q-001-休止から復帰したサービスの監視の扱い) | [LADR-004](261226-cplat-service-suspend-lightadr.md#ladr-004-windows-で止まったサービスの検出) |
| [Q-004](261226-cplat-service-suspend-discussion.md#q-004-停止が終わらないサービスの確認方法) | 停止が終わらないサービスの確認方法 | 解決済み | なし | [LADR-005](261226-cplat-service-suspend-lightadr.md#ladr-005-停止が終わらないサービスの確認方法) |
| [Q-005](261226-cplat-service-suspend-discussion.md#q-005-管理者が別のユーザーとして起動する経路の扱い) | 管理者が別のユーザーとして起動する経路の扱い | 解決済み | なし | [LADR-006](261226-cplat-service-suspend-lightadr.md#ladr-006-トークンでの起動と必要な特権) |

## 対象成果物と合意版

最終仕様の設計書: `261226-cplat-service-suspend-design.md`

検討用 Markdown の合意版 (第 1 ゲート): 版 2

最終仕様の合意版 (第 2 ゲート): 2026-12-26 の承認版 (検討用 Markdown の版 2 に対応)

更新予定の成果物: 最終仕様の「実装の方式」「文書とコメントへの反映」「実機検証の手順書」「テスト」に記載 (`app/cplat`、`framework/testfw`)

受入条件: 最終仕様の「受入条件」に記載 (14 件)

## 経緯

Table: 検討の経緯

| 日時 (JST) | 出来事 | 内容・参照先 |
| --- | --- | --- |
| 2026-12-26 18:35 | 案件の開始と調査 | 残課題 8 件の現状を調べ、systemd、Linux、Windows の資料を確認した |
| 2026-12-26 18:41 から 18:46 まで | 手元での試行 | 停止が終わらないサービスの異常終了と、ウォッチドッグの期限の変更を、小さなプログラムで試した |
| 2026-12-26 18:46 | 質問の作成 | 検討用 Markdown の版 1 に質問 5 件を記録し、回答を待つ状態にした |
| 2026-12-26 19:00 | 回答の受付 | [Q-001](261226-cplat-service-suspend-discussion.md) から Q-005 は、すべて A。補足はない。追加の質問はない |
| 2026-12-26 19:12 | 第 1 ゲートの通過と最終仕様の作成 | すべての質問が解決済みで、回答どうしの矛盾がないことを確かめ、合意版を版 2 とした。[最終仕様](261226-cplat-service-suspend-design.md) を作成し、第 2 ゲートの承認待ちとした |
| 2026-12-26 19:17 | 第 2 ゲートの通過 | ユーザーが対話で「最終仕様を承認します」と回答。コードと文書の変更を始める。検証機での確認は、部品の最新化の評価が終わった後に行う |
| 2026-12-26 20:20 | 実装の完了と実機の確認の開始 | 作業の順序の 1 から 7 のうち、Linux で行える分が終わった。Linux の対象のテスト (`serviceTest` 22 件、`serviceLinuxTest` 24 件、`serviceLinuxEventsTest` 60 件、`sessionLinuxTest` 30 件、`processTest` 77 件) はすべて合格し、内容のある `.warn` はない。Windows のコードは、MSVC の構文の検査だけを終えた。WSL での確認を始め、cmk-lab2 と cmk-lab4 の起動を依頼した |
| 2026-12-26 20:22 | 検証機の割り当ての変更 | cmk-lab1 と cmk-lab3 は、異なるユーザーの間の通信の確認で使用中のため、同じ OS の cmk-lab2 (Oracle Linux 9) と cmk-lab4 (Windows 11) で行うことにした。WSL からの接続を確かめ、確認を依頼した。cmk-lab4 は休止状態に対応しない設定 (`EnableHibernation` が False) で、`powercfg /a` でも使えない。W4 と W5 に必要な設定の変更は `hyperv-tweezers-mcp` ではできないため、方法をユーザーに確認する |
| 2026-12-26 20:27 | WSL での確認の合格と、検証機の割り当ての見直し | S2、S7、S8 と、M9 の起動と停止が合格した。cmk-lab4 には開発ツールがなく、空いた cmk-lab3 で Windows の確認を行うことにした。休止状態の有効化と動的メモリの無効化に、ホストの PowerShell を使うことをユーザーが許可した。cmk-lab3 に限って変更を依頼した |
| 2026-12-26 20:29 | cmk-lab2 での確認の合格 | SELinux が Enforcing の Oracle Linux 9.9 で、改めた準備の手順により S1、S2、M9 が合格した (M9 は SSH のログオンとログオフまで。画面のロックと仮想端末の切り替えは行っていない)。S9 は、復帰に要るキー入力を Windows 側のセッションに依頼した |
| 2026-12-26 20:35 | cmk-lab3 での確認の開始 | cmk-lab3 の休止状態を有効にし、メモリを固定の 8 GiB にした。VM の中で `powercfg /a` に Hibernate が表示されることを確かめ、Windows のテストと W1、W2、W3、M3 の確認を始めた |
| 2026-12-26 20:39 | S9 の合格 | cmk-lab2 を 99.2 秒休止させ、期限 (30 秒) より長い休止の後も、`on_event` のあるサービスとないサービスの両方が終了されず、プロセス ID も変わらないことを確かめた。Linux の実機での確認はすべて終わった。cmk-lab2 の復元を依頼した |
| 2026-12-26 20:58 | Windows の実機での確認の途中結果 | cmk-lab3 で、W1、W2、W3 と、M3 の管理者からの起動が合格した。MSVC のビルドで `service_windows_watchdog.c` に警告 C4701 が 2 件出たため、2 つの変数に初期値を付けた (動作は変わらない)。W4 と W5 は、直した版で行う。テスト 6 つに必要なライブラリをビルドしている |
| 2026-12-26 22:55 | Windows のテストの合格 | cmk-lab3 (MSVC 14.52) で、`serviceWindowsWatchdogTest` 8 件、`serviceWindowsTest` 36 件、`serviceTest` 22 件、`sessionWindowsTest` 49 件、`processTest` 65 件の計 180 件が成功し、警告は 0 件だった。MSVC の警告 C4701 を消すため、`service_windows_watchdog.c` の変数に初期値を付けた。W1、W2、W3、M3 (管理者から) は、この修正の前の版で合格している。W4 と W5 は、修正後の版で行う |
| 2026-12-26 23:04 | W4 と W5 の合格と、受入条件の照合の開始 | cmk-lab3 を約 99 秒休止させ、期限 (30 秒) より長い休止の後も、2 つのサービスが終了されず、その後の監視も働くことを確かめた。受入条件を証拠と照合し、条件 8 だけ、親が子の標準出力を直接受け取る確認を追加した |
| 2026-12-26 23:06 | 受入条件の照合の完了 | 受入条件 14 件を証拠と照合し、すべて満たすことを確かめた。簡易 ADR の決定と実装は一致している。残課題 1 件を記録し、第 3 ゲートの承認待ちとした |
| 2026-12-26 23:11 | 第 3 ゲートの通過 | ユーザーが対話で「成果物を承認します」と回答。案件を完了とした。変更は未コミットで、コミット、プッシュ、`main` への取り込みの指示は、別に確認する |

## 反映と検証の記録

実装、テスト、正本の文書の変更は終わりました (未コミット)。

Table: 検証の結果

| 対象 | 結果 |
| --- | --- |
| Linux の単体テスト | `serviceTest` 22 件、`serviceLinuxTest` 24 件、`serviceLinuxEventsTest` 60 件、`sessionLinuxTest` 30 件、`processTest` 77 件が成功 |
| Windows の単体テスト (cmk-lab3、MSVC 14.52) | `serviceWindowsWatchdogTest` 8 件、`serviceWindowsTest` 36 件、`serviceTest` 22 件、`sessionWindowsTest` 49 件、`processTest` 65 件が成功。警告は 0 件 |
| Linux の実機 | WSL (systemd 239) で S1、S2、S7、S8、M9 (起動と停止)、cmk-lab2 (systemd 252) で S1、S2、S9、M9 が合格 |
| Windows の実機 (cmk-lab3) | W1 から W5 と、M3 の管理者からの起動が合格。W1、W2、W3、M3 は、警告を消す修正の前の版で確認 |
| 機能仕様の検査 | `check_functional_spec.py` が成功 |

受入条件 14 件は、すべて満たしています。条件 8 は、昇格した親が、子の標準出力と標準エラー出力をパイプで受け取れることを、画面のログオンのセッションで確かめました。

未確認の事項は、次のとおりです。

- モダン スタンバイでの動作 (制約として文書に記載)
- SSH のセッションからの、名前とパスワードによる起動。子は出力の前に `0xC0000142` で終わる。cplat を使わない .NET の起動でも同じ結果だった
- CI での全体のビルドとテスト (コミットの後に行う)
