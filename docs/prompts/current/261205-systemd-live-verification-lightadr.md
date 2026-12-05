<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-05 12:40:00 JST
最終更新エージェント: claude code (Fable 5.2) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261205-systemd-live-verification-overview.md` (全体管理文書)、`261205-systemd-live-verification-discussion.md` (検討用 Markdown)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認します。存在しない場合は、この文書を単体の決定事項の記録として扱います。この文書は正式な ADR ではありません。正式な ADR への転記はユーザーが必要時に行うため、エージェントは依頼なしに転記や正式な ADR の作成・更新を行わないでください。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261205 systemd の実機確認 簡易 ADR

ファイル名: `261205-systemd-live-verification-lightadr.md`

この文書は、検討で得られた事実、ユーザーの選択とコメント、およびそれらに基づく決定事項を、決定 1 件ごとにまとめた簡易 ADR (Architecture Decision Record: 設計判断の記録) です。正式な ADR ではなく、対案の比較や決定の影響の評価は記載していません。  
各決定の「決定」は、方針が変わるたびに書き換え、常に最新の決定だけを示します。変更の推移は「経緯」に時系列で記録します。

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-sudo-で行う操作の範囲) | sudo で行う操作の範囲 | 2026-12-05 | [Q-001](261205-systemd-live-verification-discussion.md#q-001-sudo-で行う操作の範囲) |
| [LADR-002](#ladr-002-生成した-unit-の確認に使う登録の方法) | 生成した unit の確認に使う登録の方法 | 2026-12-05 | [Q-002](261205-systemd-live-verification-discussion.md#q-002-生成した-unit-の確認に使う登録の方法) |
| [LADR-003](#ladr-003-logind-が応答しない状態の作り方) | logind が応答しない状態の作り方 | 2026-12-05 | [Q-003](261205-systemd-live-verification-discussion.md#q-003-logind-が応答しない状態の作り方) |
| [LADR-004](#ladr-004-サスペンドとシャットダウンの取り消しの確認) | サスペンドとシャットダウンの取り消しの確認 | 2026-12-05 | [Q-004](261205-systemd-live-verification-discussion.md#q-004-サスペンドとシャットダウンの取り消しの確認) |
| [LADR-005](#ladr-005-通知のソケットが詰まった状態の作り方) | 通知のソケットが詰まった状態の作り方 | 2026-12-05 | [Q-005](261205-systemd-live-verification-discussion.md#q-005-通知のソケットが詰まった状態の作り方) |
| [LADR-006](#ladr-006-イベント監視スレッドの回収が期限を超える状態の作り方) | イベント監視スレッドの回収が期限を超える状態の作り方 | 2026-12-05 | [Q-006](261205-systemd-live-verification-discussion.md#q-006-イベント監視スレッドの回収が期限を超える状態の作り方) |
| [LADR-007](#ladr-007-コア-ダンプの設定の変更) | コア ダンプの設定の変更 | 2026-12-05 | [Q-007](261205-systemd-live-verification-discussion.md#q-007-コア-ダンプの設定の変更) |
| [LADR-008](#ladr-008-確認で不具合が見つかった場合の扱い) | 確認で不具合が見つかった場合の扱い | 2026-12-05 | [Q-008](261205-systemd-live-verification-discussion.md#q-008-確認で不具合が見つかった場合の扱い) |
| [LADR-009](#ladr-009-手順と結果の記録の置き場所) | 手順と結果の記録の置き場所 | 2026-12-05 | [Q-009](261205-systemd-live-verification-discussion.md#q-009-手順と結果の記録の置き場所) |
| [LADR-010](#ladr-010-確認用プログラムの置き場所) | 確認用プログラムの置き場所 | 2026-12-05 | [Q-010](261205-systemd-live-verification-discussion.md#q-010-確認用プログラムの置き場所) |
| [LADR-011](#ladr-011-windows-の-scm-の確認の扱い) | Windows の SCM の確認の扱い | 2026-12-05 | [Q-011](261205-systemd-live-verification-discussion.md#q-011-windows-の-scm-の確認の扱い) |

## LADR-001 sudo で行う操作の範囲

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

systemd の実機確認には、root の権限が要る操作 (確認用プログラムの `install` と `uninstall`、`systemctl` による起動と停止など) があります。これまでにユーザーが sudo の利用を許可した範囲は「テスト用のユーザーと systemd のユニットの作成と後片付け」で、この案件で sudo を使う操作の範囲を決める必要がありました。

### 得られた事実

- この WSL (Oracle Linux 8.10) では systemd 239 が PID 1 で動き、パスワードなしの sudo が使えます (2026-12-05 に `systemctl is-system-running` と `sudo -n true` で確認)。
- `cplat_service_install()` は root の権限を検査し、`/etc/systemd/system/<名前>.service` を書いて `systemctl daemon-reload` と `systemctl enable` を実行します (`app/cplat/prod/libsrc/cplat/service/service_linux.c` の 41 行、344 行、345 行、407 行)。

### 決定

sudo を使う操作は、テスト用の unit (名前に `cplat-verify-` を付ける) の作成、起動、停止、リロード、削除と、確認用プログラムの `install` と `uninstall` の実行、`journalctl` と `coredumpctl` による記録の読み取りに限ります。実 logind の停止、パッケージの導入、OS の設定の変更、WSL の再起動など、OS 全体へ影響する操作は行いません。確認の最後に、unit の残留がないことを確かめます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-001](261205-systemd-live-verification-discussion.md#q-001-sudo-で行う操作の範囲) | A: テスト用の unit の作成、起動、停止、リロード、削除と、確認用プログラムの `install` と `uninstall` の実行、記録の読み取りに限る。OS 全体へ影響する操作は行わない | なし | 新規に決定 |

## LADR-002 生成した unit の確認に使う登録の方法

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

`install` が生成する unit の動作 (起動、リロード、停止、watchdog、起動回数の制限) を、どの登録の方法で確認するかを決める必要がありました。`service-sample` は正常に動くサンプルで、サービス名も固定のため、失敗の条件を作れません。

### 得られた事実

- `cplat_service_install()` は、`StartLimitIntervalSec`、`StartLimitBurst`、`Type=notify`、`ExecStart`、`ExecReload` (`on_reload` がある場合だけ)、`Restart=on-failure`、`RestartSec`、`WatchdogSec`、`OOMScoreAdjust=-1000` を含む unit を書きます (`service_linux.c` の 448 行から 514 行)。
- `service-sample` のサービス名は `service-sample` で固定です (`app/service-sample/prod/src/cmd/service-sample/service-sample-impl.c` の 40 行)。

### 決定

`cplat/service/service.h` の公開 API を呼ぶ確認用プログラムを用意し、条件ごとの定義 (正常、すぐ失敗する、`on_run` が止まる、`on_reload` なし) を、テスト用の名前 (`cplat-verify-*`) で `install` して確認します。1 つの条件の確認ごとに `uninstall` まで行い、`enable` による自動起動を残しません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-002](261205-systemd-live-verification-discussion.md#q-002-生成した-unit-の確認に使う登録の方法) | A: 確認用プログラムをテスト用の名前で `install` し、確認の後に `uninstall` で戻す | なし | 新規に決定 |

## LADR-003 logind が応答しない状態の作り方

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

インヒビター ロックの要求の期限切れと取り消しを確認するには、logind が応答しない状態が要ります。実 logind を止めると OS 全体のログインとセッションの管理が止まるため、状態の作り方を決める必要がありました。

### 得られた事実

- 起動時の同期の呼び出しは `sd_bus_call` で、期限は 10 秒です (`app/cplat/prod/libsrc/cplat/service/service_linux_events.c` の 52 行と 541 行)。運転中は `request_inhibit_lock_async` (607 行)、取り消しは `cancel_inhibit_request` (599 行) です。
- バスへの接続は `sd_bus_open_system()` です (同 1259 行)。
- この WSL には `dbus-daemon`、`busctl`、`systemd-inhibit`、`strace`、`gdb` が導入済みです (2026-12-05 に確認)。

### 決定

`dbus-daemon` で専用のバスを起動し、`org.freedesktop.login1` の名前を持つが `Inhibit` に応答しない偽の logind を置いて確認します。確認用プログラムの接続先は、環境変数 `DBUS_SYSTEM_BUS_ADDRESS` で専用のバスへ向けます。実 logind は止めません。実 logind が応答する場合の取得と fd の複製は、実 logind に対して確認します。sd-bus がこの環境変数に従うことは、着手時に確かめます。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-003](261205-systemd-live-verification-discussion.md#q-003-logind-が応答しない状態の作り方) | A: 専用のバスと、応答しない偽の logind で確認する。実 logind は止めない | なし | 新規に決定 |

## LADR-004 サスペンドとシャットダウンの取り消しの確認

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

サスペンドと復帰、シャットダウンの取り消しの流れでのロックの解放と再取得を、実機で確認することが求められていました。WSL では実際のサスペンドが起きず、シャットダウンの予約と取り消しは WSL 全体へ影響するため、扱いを決める必要がありました。

### 得られた事実

- サービス基盤は、logind の `PrepareForSleep` と `PrepareForShutdown` のシグナルを受けてロックを解放し、復帰や取り消しの後に取得し直します (`service_linux_events.c` の 691 行から 729 行)。

### 決定

専用のバスの上で、偽の logind から `PrepareForSleep` と `PrepareForShutdown` のシグナル (開始と終了) を送り、ロックの解放と再取得を確認します。結果には「シグナルの模擬による確認」と明記します。実際にサスペンドできる Linux での確認は、残課題に残します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-004](261205-systemd-live-verification-discussion.md#q-004-サスペンドとシャットダウンの取り消しの確認) | A: 専用のバスの上でシグナルを模擬して確認し、実機での確認は残課題に残す | なし | 新規に決定 ([Q-003](261205-systemd-live-verification-discussion.md#q-003-logind-が応答しない状態の作り方) が A のため、前提どおり) |

## LADR-005 通知のソケットが詰まった状態の作り方

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

サービス基盤は、通知のロックを持ったまま `sd_notify()` を呼びます。通知のソケットが詰まった場合の停止とリロードの待ち時間を実測するために、`sd_notify()` がブロックする状態の作り方を決める必要がありました。

### 得られた事実

- 通知の送信は、`READY=1` が `service_linux.c` の 206 行、`STOPPING=1` が 232 行、`RELOADING=1` が 253 行で、いずれも通知のロックの取得と解放の間にあります。
- `sd_notify()` は、環境変数 `NOTIFY_SOCKET` が指す Unix データグラム ソケットへ送ります。systemd が unit に渡すソケットは、PID 1 が受信します。

### 決定

受信しない専用の Unix データグラム ソケットを作り、その場所を `NOTIFY_SOCKET` に指定して、確認用プログラムを systemd の外 (通常のプロセス) で動かし、停止とリロードの待ち時間を測ります。systemd 本体の通知のソケットは詰まらせません。`TimeoutStopSec=` と `WatchdogSec=` による終了は、この方法では観測せず、ほかの項目の確認で観測します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-005](261205-systemd-live-verification-discussion.md#q-005-通知のソケットが詰まった状態の作り方) | A: 専用のソケットを `NOTIFY_SOCKET` に指定し、systemd の外で待ち時間を測る | なし | 新規に決定 |

## LADR-006 イベント監視スレッドの回収が期限を超える状態の作り方

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

イベント監視スレッドの回収が 30 秒を超えた場合の異常終了と、停止が 90 秒を超えた場合の `SIGKILL` を確認するには、スレッドの終了を遅らせる必要があります。公開 API にはその手段がないため、状態の作り方を決める必要がありました。

### 得られた事実

- 回収の期限は `SVC_EVENTS_JOIN_TIMEOUT_MAX_MS` (30000、`service_linux_events.c` の 70 行) で、超えた場合は `CPLAT_ABORT` で異常終了します (同 387 行から 403 行)。
- この WSL の systemd の既定は `DefaultTimeoutStopUSec=1min 30s` です (2026-12-05 に確認)。

### 決定

`gdb` を確認用プログラムへ接続し、イベント監視スレッドだけを止めた状態で停止を要求して確認します。製品のコードは変えません。30 秒の経路 (異常終了) と、90 秒の経路 (回収の待機も止めて `SIGKILL` を待つ) の 2 回を確認し、結果に確認の方法を明記します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-006](261205-systemd-live-verification-discussion.md#q-006-イベント監視スレッドの回収が期限を超える状態の作り方) | A: `gdb` でイベント監視スレッドを止めて確認する。製品のコードは変えない | なし | 新規に決定 |

## LADR-007 コア ダンプの設定の変更

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

異常終了のコア ダンプを確認するために、OS のコア ダンプの設定を変更してよいかを決める必要がありました。

### 得られた事実

- `/proc/sys/kernel/core_pattern` は `systemd-coredump` へのパイプで、`systemd-coredump.socket` は動作中、`coredumpctl` は導入済みです (2026-12-05 に読み取りで確認)。
- systemd の既定は `DefaultLimitCORE=infinity` で、対話のシェルの `ulimit -c` は 0 です (同上)。
- unit として起動したプロセスの異常終了が `coredumpctl list` に実際に記録されるかは、確認していません。

### 決定

OS のコア ダンプの設定は変更しません。`coredumpctl` に記録されればそれを証跡にします。記録されない場合は、journal の `SIGABRT` による終了の記録を証跡にし、コア ダンプが採取されなかった理由を記録します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-007](261205-systemd-live-verification-discussion.md#q-007-コア-ダンプの設定の変更) | A: 設定を変更しない。記録されない場合は、journal の終了の記録を証跡にする | なし | 新規に決定 |

## LADR-008 確認で不具合が見つかった場合の扱い

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

実機の確認で、期待と異なる動作 (サービス基盤の不具合や、文書の誤り) が見つかった場合に、この案件の中で修正するかを決める必要がありました。

### 得られた事実

- `app/cplat` では、並行する案件 `261204-managed-system` が、`prod/include/cplat/runtime/process.h`、`prod/libsrc/cplat/runtime/process.c` などを変更する予定です。サービス基盤のソース (`prod/libsrc/cplat/service/`) は、その案件の作業対象に含まれていません (同案件の全体管理文書)。

### 決定

見つかった事象は、この案件の残課題一覧へ、再現の手順と記録を付けて追記し、確認を続けます。修正は、別の案件として、合意を得てから行います。この案件は、cplat の製品のコード、単体テスト、既存の仕様の文書を変更しません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-008](261205-systemd-live-verification-discussion.md#q-008-確認で不具合が見つかった場合の扱い) | A: 残課題一覧へ記録して確認を続ける。修正は別の案件にする | なし | 新規に決定 |

## LADR-009 手順と結果の記録の置き場所

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

確認の手順と結果を、どこに記録するかを決める必要がありました。対策元の残課題は、確認の手順を cplat の docs か service-sample の README に書き、結果を記録することを求めています。

### 得られた事実

- `app/cplat/docs/account-session-manual-verification.md` は、実機検証の手順書の先例です。項目ごとの操作と期待する結果、後始末、結果の記録の様式、付録の検証用プログラムのソースを持ちます。
- `app/cplat/docs/README.md` の「詳細仕様と測定結果」が、この先例へのリンクを持ちます (141 行)。

### 決定

`app/cplat/docs/` に、systemd の実機確認の手順書を新設し、今回の確認の結果も手順書に載せます。構成は先例の手順書に合わせ、Linux の節だけを書きます。手順書には、確認の手順、期待する結果、確認済みの環境の条件、その環境で観察した値を、最終形として記載します。実施日と作業の経過は手順書に書かず、この案件の全体管理文書と対策元の残課題一覧に記録します。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-009](261205-systemd-live-verification-discussion.md#q-009-手順と結果の記録の置き場所) | A: `app/cplat/docs/` に手順書を新設し、今回の結果も手順書に載せる | なし | 新規に決定。回答の検証で、正本文書に経緯を残さない方針に合わせ、手順書には日付や作業の経過ではなく、確認の手順と、その手順で確かめられる振る舞い (期待する結果と、確認済みの環境の条件) を最終形として記載すると整理した |

## LADR-010 確認用プログラムの置き場所

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

`service-sample` では作れない条件を作る確認用プログラム (条件ごとのサービスの定義、偽の logind、通知を直接送るプログラム) のソースを、どこに置くかを決める必要がありました。

### 得られた事実

- 先例の `app/cplat/docs/account-session-manual-verification.md` は、検証用プログラム `cplatverify` のソースを付録に載せ、利用者が一時ディレクトリでビルドする手順にしています。リポジトリのビルドの対象には含めていません。

### 決定

確認用プログラムのソースは、手順書の付録に載せ、一時ディレクトリでビルドします。リポジトリのビルドの対象と CI には加えません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-010](261205-systemd-live-verification-discussion.md#q-010-確認用プログラムの置き場所) | A: 手順書の付録にソースを載せ、一時ディレクトリでビルドする | なし | 新規に決定 ([Q-009](261205-systemd-live-verification-discussion.md#q-009-手順と結果の記録の置き場所) が A のため、前提どおり) |

## LADR-011 Windows の SCM の確認の扱い

決定者: Tetsuo Honda  
最終更新日: 2026-12-05

### 背景と課題

対策元の `261130-cplat-service-backlog.md` の BL-001 は、Windows の SCM と Linux の systemd の両方の実機確認を求めています。Windows の部分をこの案件でどう扱うかを決める必要がありました。

### 得られた事実

- 利用できる Windows は、管理者権限なし、ドメイン未参加、別の一般ユーザーなしの 10.0.26300 だけです (`261130-cplat-service-backlog.md` の BL-001 の「着手前の調査」)。サービスの登録には SCM の権限が要ります。

### 決定

この案件は Linux の systemd だけを対象にします。`261130-cplat-service-backlog.md` の BL-001 は、Linux の部分の結果を記録したうえで、Windows の部分を残します。`app/general` の棚卸しの BL-009 (親の項目) も、Windows の個別の項目が残るため、閉じません。Windows の手順は、手順書に書きません。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-05 09:20 | [Q-011](261205-systemd-live-verification-discussion.md#q-011-windows-の-scm-の確認の扱い) | A: Linux の systemd だけを対象にし、Windows の部分は対策元に残す | なし | 新規に決定 |
