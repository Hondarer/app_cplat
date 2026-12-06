<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-06 11:50:00 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53R2XfgT46ezF35ydEq
稼働 OS: Linux (WSL)
上流文書: `261205-systemd-live-verification-overview.md` (全体管理文書)、`261205-systemd-live-verification-discussion.md` (検討用 Markdown)、`261205-systemd-live-verification-lightadr.md` (簡易 ADR)。いずれも削除されている場合があります。
再開手順: このファイルを開いたエージェントは、作業の前に agree-before-implement スキルを読み込んでください。上流文書の全体管理文書が存在する場合は、その再開手順に従って進行位置を確認し、決定事項を簡易 ADR で、判断の経緯を検討用 Markdown の Q&A で確認します。存在しない場合は、この文書を単体の最終仕様として扱います。最終更新エージェントのセッション情報や稼働 OS・最終更新日時が参照可能であれば再開時のコンテキストや環境差分の把握に利用し、別エージェントや別環境・別 OS からの引き継ぎ、担当変更によりセッションが見つからない場合も異常とせず、文書の記載から継続してください。
-->

# 261205 systemd の実機確認 最終仕様

ファイル名: `261205-systemd-live-verification-design.md`

## 目的

cplat のサービス基盤 (`cplat/service/service.h`) の Linux の実装は、systemd との連携を、モックの単体テストと systemd 239 のソースの読み取りで確認してきました。  
この案件は、その連携を実際の systemd で確認し、手順と結果を、後から同じ確認を再現できる形で残します。

利用者は、cplat のサービス基盤の保守者です。保守者は、手順書に従って、別の環境 (実機、ほかの版の systemd) でも同じ確認を行えます。

## 対象と範囲

### 対象

次の 8 項目の、Linux の systemd に関する確認です。

Table: 確認の対象と項目の対応

| 残課題一覧 | 項目 | 確認する内容 | この仕様の項目 |
| --- | --- | --- | --- |
| `app/cplat/docs/prompts/current/261130-cplat-service-backlog.md` | BL-001 の systemd の部分 | `install` が生成した unit の `start`、`reload`、`stop`、watchdog、`OOMScoreAdjust`、`uninstall` | S1 |
| `app/general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` | BL-006 | 起動回数の制限と `reset-failed` による復旧 | S2 |
| 同上 | BL-011 | 起動の失敗の記録、watchdog の途絶による `SIGABRT` と再起動、`ExecReload` なしのリロードの拒否 | S3 |
| 同上 | BL-005 | `STOPPING=1` の後に届いた通知の systemd での扱い | S4 |
| 同上 | BL-004 | インヒビター ロックの要求の期限切れ、取り消し、fd の複製、サスペンドとシャットダウンの取り消し | S5 |
| 同上 | BL-015 | `sd_notify()` がブロックする状態での停止とリロードの待ち時間 | S6 |
| 同上 | BL-012 | イベント監視スレッドの回収が 30 秒を超えた場合の異常終了と、90 秒の `SIGKILL` | S7 |
| 同上 | BL-009 の Linux 分 | 親の項目。BL-011 と BL-012 の結果を反映する | S3、S7 |

### 対象外

- Windows の SCM の確認 (`install`、`sc start`、`sc stop`、自動再起動、`PRESHUTDOWN`、`uninstall`)。`261130-cplat-service-backlog.md` の BL-001 の Windows の部分として残します。手順書にも Windows の手順は書きません。
- 棚卸しの BL-007、BL-010、BL-013、BL-014 (Windows の管理者権限が要る確認)。
- 実際のサスペンドを伴う確認と、GNOME のセッションが要る確認。
- cplat の製品のコード (`app/cplat/prod/`)、単体テスト (`app/cplat/test/`)、既存の仕様の文書 (`app/cplat/docs/service-events.md`、`app/cplat/docs/systemd-oomkiller-advisory.md`) の変更。

> [!IMPORTANT]
> 確認で期待と異なる動作 (サービス基盤の不具合、既存の文書の誤り) が見つかっても、この案件では修正しません。再現の手順と記録を付けて、この案件の残課題一覧 (`261205-systemd-live-verification-backlog.md`) へ追記し、確認を続けます。

### 確認の環境

Table: 確認の環境 (2026-12-05 に読み取りで確認)

| 項目 | 値 |
| --- | --- |
| OS | Oracle Linux Server 8.10 (WSL2) |
| systemd | 239 (239-82.0.13.el8_10.19)。PID 1 として動作 |
| sudo | パスワードなしで使用できる |
| logind | `systemd-logind` が動作中 |
| 停止の期限の既定 | `DefaultTimeoutStopUSec=1min 30s` |
| コア ダンプ | `core_pattern` は `systemd-coredump` へのパイプ。`DefaultLimitCORE=infinity` |
| 導入済みのツール | `systemd-run`、`systemd-notify`、`busctl`、`systemd-inhibit`、`coredumpctl`、`dbus-daemon`、`strace`、`gdb` |
| 開発用のヘッダー | `/usr/include/systemd/` に `sd-bus.h`、`sd-daemon.h`、`sd-event.h` がある |

## 仕様

### 操作の制約

- sudo を使う操作は、次の範囲に限ります。
    - 名前が `cplat-verify-` で始まるテスト用の unit の作成、起動、停止、リロード、`reset-failed`、削除。`systemd-run` による一時 unit も、同じ接頭辞の名前を付けます。
    - 確認用プログラムの `install` と `uninstall` の実行。
    - `journalctl` と `coredumpctl` による記録の読み取り。
    - 確認の間に `systemd-coredump` が保存した `svcverify` のコア ダンプのファイルの削除 (「後片付け」)。sudo でファイルを削除するのは、このファイルだけです。
- 実 logind の停止、パッケージの導入、`/etc/systemd/system.conf`、`/etc/systemd/coredump.conf`、`core_pattern` の変更、WSL の再起動、シャットダウンの予約は行いません。
- `install` は `systemctl enable` も実行します。1 つの条件の確認ごとに `uninstall` まで行い、次の条件へ進みます。
- 確認は、ビルド済みの `app/cplat/prod/lib/libcplat.so` を使います。確認の途中で cplat を作り直しません。
- 確認には、実時間の待ちを含みます (S2 で約 20 秒、S3 の watchdog で約 30 秒、S7 で約 30 秒と約 90 秒)。

### 成果物の構成

成果物は、手順書 1 本と、その入口のリンクです。

- 手順書: `app/cplat/docs/service-systemd-manual-verification.md` (新設)。H1 は「systemd のサービスの実機検証手順」とします。ファイル名と H1 は、先例の `account-session-manual-verification.md` (H1 は「アカウントとセッションの実機検証手順」) の形に、対象 (サービス基盤と systemd) を当てはめたものです。
- 入口: `app/cplat/docs/README.md` の「詳細仕様と測定結果」の一覧に、手順書へのリンクを追加します。追加する位置は、既存の「アカウントとセッションの実機検証手順」(141 行) の次の行です。

手順書の構成は、先例の `app/cplat/docs/account-session-manual-verification.md` に合わせます。

Table: 手順書の節の構成

| 節 | 内容 |
| --- | --- |
| 目的 | 確認する連携の範囲と、単体テストでは確認できない理由 |
| 必要な環境 | systemd が PID 1 で動く Linux、root の権限、必要なツールと開発用のヘッダー |
| 準備 | リポジトリの場所と一時ディレクトリ、確認用プログラムのビルド、専用のバスの起動 |
| 項目ごとの手順と期待する結果 | S1 から S7。項目ごとに、操作のコマンド、期待する表示、合否の基準 |
| 後始末 | テスト用の unit、プロセス、専用のバス、一時ディレクトリの削除と、残留の確認 |
| 結果の記録 | 確認済みの環境と、その環境で観察した値 |
| 付録 | 確認用プログラムのソース |

> [!NOTE]
> 手順書は正本文書のため、最終形だけを書きます。「結果の記録」の節には、確認済みの環境の条件 (OS の版、systemd の版、WSL か実機か) と、項目ごとの合否と観察した値を載せます。実施日の列は設けません。実施日と作業の経過は手順書に書かず、全体管理文書の「反映と検証の記録」と、対策元の残課題一覧の各項目に記録します。
>
> 「結果の記録」の表の列は、「項目、環境、合否、観察した値」です。

### 確認用プログラム

確認用プログラムのソースは、手順書の付録に載せます。利用者は、付録のソースを一時ディレクトリに保存してビルドします。リポジトリのビルドの対象と CI には加えません。  
プログラムは、合意した 3 種類の役割 (条件ごとのサービスの定義、偽の logind、通知を直接送るプログラム) ごとに 1 本にします。受信しないソケットの作成は、通知を扱う `notifytool` に含めます。

Table: 確認用プログラム

| プログラム | 役割 | 使う API | 使う項目 |
| --- | --- | --- | --- |
| `svcverify` | 条件ごとのサービスの定義を持ち、`install`、`uninstall`、`run` を実行する | cplat の公開ヘッダー (`cplat/service/service.h` など) だけ | S1、S2、S3、S5、S6、S7 |
| `fakelogind` | 専用のバスで `org.freedesktop.login1` の名前を取得する偽の logind。`Inhibit` に応答しないモードと、fd を返すモードを持つ。`PrepareForSleep` と `PrepareForShutdown` のシグナルを、指示に従って送る | sd-bus (`libsystemd`) | S5 |
| `notifytool` | サービス基盤を通さずに `sd_notify()` を直接呼ぶ。受信しない Unix データグラム ソケットを作り、受信の待ち行列を満たして保持する | `sd-daemon.h` と、ソケットの標準の API | S4、S6 |

`svcverify` の条件は、次の 4 つです。合意した 3 つの失敗の条件 (すぐ失敗する、`on_run` が止まる、`on_reload` なし) に、一連の操作の確認に使う正常の条件を加えたものです。サービス名は、合意した接頭辞 `cplat-verify-` に条件を表す語を付け、条件ごとに別の名前にします。

Table: `svcverify` の条件

| 条件 | サービス名 | 定義 |
| --- | --- | --- |
| 正常 | `cplat-verify-normal` | `on_run` が `cplat_service_wait_for_stop()` で停止を待つ。`on_reload` を持つ |
| すぐ失敗する | `cplat-verify-failstart` | `on_start` が失敗を返す |
| `on_run` が止まる | `cplat-verify-stall` | `on_run` が `cplat_service_wait_for_stop()` を呼ばずに待ち続ける |
| `on_reload` なし | `cplat-verify-noreload` | 正常の定義から `on_reload` を除く |

- `install` は、`cplat_service_install()` に既定の登録オプション (NULL) を渡します。生成される unit の値は、既定値 (起動回数の集計期間 60 秒、期間内の最大起動回数 5 回、再起動の遅延 5 秒、生存通知の期限 30 秒、OOM 保護あり) になります。
- `svcverify` は、コールバックの呼び出しとサービス基盤のトレースを、標準エラー出力へ ASCII で出力します。unit として動く場合は journal に記録されます。
- ビルドは、先例と同じ形にします。`gcc -std=gnu11 -Wall -Wextra` で、`app/cplat/prod/include` をインクルードのパスに、`app/cplat/prod/lib`、`app/cjson/prod/lib`、`app/zlib/prod/lib`、`app/openssl/prod/lib` を `-Wl,-rpath` に指定します。`fakelogind` と `notifytool` は `-lsystemd` でリンクします。

### 確認の項目

各項目の「期待する結果」は、手順書の合否の基準になります。期待と異なる結果は、観察した値とともに残課題一覧へ記録します。

#### S1 生成した unit の一連の操作

`cplat-verify-normal` を `install` し、次を確認します。

Table: S1 の操作と期待する結果

| 操作 | 期待する結果 |
| --- | --- |
| `install` | `/etc/systemd/system/cplat-verify-normal.service` が作られる。内容に、`StartLimitIntervalSec` と `StartLimitBurst` (60 秒と 5 回に相当する値)、`Type=notify`、`ExecStart=<実行ファイル> run`、`ExecReload=/bin/kill -HUP $MAINPID`、`Restart=on-failure`、`RestartSec` (5 秒に相当する値)、`WatchdogSec` (30 秒に相当する値)、`OOMScoreAdjust=-1000`、`WantedBy=multi-user.target` がある。`systemctl is-enabled` が `enabled` を返す |
| `systemctl start` | `active (running)` になる |
| `OOMScoreAdjust` の確認 | `/proc/<メイン PID>/oom_score_adj` が `-1000` である |
| watchdog の継続 | 起動から 60 秒を超えても `active (running)` のままで、再起動の回数が 0 である |
| `systemctl reload` | `on_reload` の呼び出しが journal に記録され、`active (running)` のままである |
| `systemctl stop` | `inactive (dead)` になり、失敗として記録されない |
| `uninstall` | unit のファイルが削除され、`systemctl list-unit-files` に `cplat-verify-normal` が出ない |

#### S2 起動回数の制限

`cplat-verify-failstart` を `install` して `systemctl start` を実行し、次を確認します。

- 再起動が繰り返され、最初の起動から約 20 秒 (再起動の遅延 5 秒の 4 回分) で止まること。
- 止まった状態で、`systemctl status` または `systemctl show -p Result` が `start-limit-hit` を示すこと。
- その状態での `systemctl start` が拒否されること。
- `systemctl reset-failed` の後は、`systemctl start` が再び受け付けられること (起動は同じ条件で失敗します)。

確認の後に、`reset-failed` と `uninstall` を実行します。

#### S3 起動の失敗、watchdog、リロードの拒否

- **起動の失敗の記録**: S2 の `cplat-verify-failstart` の journal に、起動の失敗と、失敗の終了コードが記録されること。
- **watchdog の途絶**: `cplat-verify-stall` を `install` して起動し、`READY=1` の後、生存通知の期限 (約 30 秒) で systemd が `SIGABRT` を送ること (journal の watchdog の期限切れの記録と、`Result=watchdog`)。その後、再起動の遅延の後に再起動されること。
- **`ExecReload` なしのリロードの拒否**: `cplat-verify-noreload` を `install` し、生成された unit に `ExecReload=` の行がないこと。起動した後の `systemctl reload` が拒否され、サービスが `active (running)` のままであること。

> [!NOTE]
> イベント監視スレッドの起動の失敗そのものは、公開 API から起こせません。起動の失敗を systemd がどう記録するかは、`on_start` が失敗を返す条件で確認します。systemd から見える事象は、どちらの失敗でも「`READY=1` の前に、失敗の終了コードでプロセスが終わる」ことです。
>
> 手順書には、この条件ではイベント監視スレッドの起動の失敗そのものは通らないことを明記します。対策元の棚卸しの BL-011 の「起動の失敗の記録」は、この確認をもって確認済みとします。スレッドの起動の失敗から失敗の終了コードまでの経路は、単体テストの対象です。

#### S4 STOPPING=1 の後の通知の扱い

サービス基盤は、停止中の通知を送りません (`service_linux.c` の 197 行から 209 行、246 行から 256 行の抑止)。このため、`notifytool` を `systemd-run` の一時 unit (`cplat-verify-notify`、`Type=notify`、`WatchdogSec=` あり) として動かし、`sd_notify()` を直接呼びます。

`READY=1`、`STOPPING=1` の順に送った後、次の 3 通りを別々に確認します。

- `READY=1` を送る。
- `RELOADING=1` を送る。
- `WATCHDOG=1` を送る場合と、送らない場合。

それぞれの送信の後に、`systemctl show -p ActiveState,SubState` と journal で、unit の状態と watchdog の扱い (`STOPPING=1` の後も watchdog の期限が働くか) を記録します。

この項目は、systemd の動作を観察して記録する項目で、事前に定めた期待する結果はありません。合否の基準は、3 通りのすべてで、状態と watchdog の扱いを記録できたことです。手順書には、観察した動作を「確かめられる振る舞い」として記載します。

#### S5 インヒビター ロック

次の 4 点を確認します。

Table: S5 の確認と方法

| 確認 | 方法 | 期待する結果 |
| --- | --- | --- |
| (1) 期限切れ | 専用のバスに、応答しないモードの `fakelogind` を置く。`svcverify` の正常の条件を、`DBUS_SYSTEM_BUS_ADDRESS` で専用のバスへ向けて、通常のプロセスとして `run` で動かす | 起動時の同期の呼び出し (期限 10 秒が 2 回) が約 20 秒以内に終わり、起動が続く。運転中の非同期の要求は、期限切れとしてトレースに記録される |
| (2) 取り消し | (1) と同じ構成で、`fakelogind` から `PrepareForSleep` の終了と開始を、期限の 10 秒より短い間隔で送る | 取り消した要求について、期限切れや応答のコールバックがその後に呼ばれない (トレースに記録されない) |
| (3) fd の複製 | `cplat-verify-normal` を unit として起動し、実 logind に対して確認する | `systemd-inhibit --list` に、このプロセスのサスペンドとシャットダウンのロックが表示される。`/proc/<メイン PID>/fd` に、複製した fd (番号 3 以上) が残る。停止すると、一覧から消える |
| (4) サスペンドとシャットダウンの取り消し | 専用のバスに、fd を返すモードの `fakelogind` を置く。`PrepareForSleep` と `PrepareForShutdown` の、開始と終了のシグナルを送る | 開始のシグナルで、`fakelogind` が渡した fd が閉じられる (ロックの解放)。終了のシグナルで、`Inhibit` が再び呼ばれる (ロックの再取得) |

- 専用のバスは、`dbus-daemon` を一般ユーザーの権限で起動して作ります。確認の後に終了させます。実 logind は止めません。
- (1)、(2)、(4) の結果には、「偽の logind による確認」と明記します。(4) の結果には、さらに「シグナルの模擬による確認」と明記します。
- 実際にサスペンドできる Linux での (4) の確認は、この案件の残課題一覧へ記録して残します。

#### S6 通知のソケットが詰まった状態での待ち時間

`notifytool` で、受信しない Unix データグラム ソケットを一時ディレクトリに作り、受信の待ち行列を満たします。そのソケットの場所を `NOTIFY_SOCKET` に指定して、`svcverify` の正常の条件を、systemd の外 (通常のプロセス) で `run` で動かします。

- リロードの要求 (`SIGHUP`) を送り、`RELOADING=1` の送信で止まることと、その間の待ち時間を測ります。
- 停止の要求 (`SIGTERM`) を送り、`STOPPING=1` の送信で止まることと、プロセスが終了するまでの待ち時間を測ります。
- 測定は、1 回の要求につき 120 秒を上限にします。上限まで終わらない場合は、「120 秒を超えて待ち続ける」と記録し、`notifytool` に受信を再開させて、処理が進むことを確認します。
- ブロックしている箇所は、`strace` または `gdb` で、通知の送信であることを確かめます。

systemd 本体の通知のソケットは詰まらせません。この方法では、`TimeoutStopSec=` と `WatchdogSec=` による終了は観測できません。それらは S3 と S7 で観測します。

合否の基準は、リロードと停止のそれぞれで、待ち時間 (または上限の超過) を記録できたことです。対策元の項目が求めているのは待ち時間の実測と記録で、事前に定める期待値がないためです。

> [!NOTE]
> 測定の上限の 120 秒は、systemd の停止の期限の既定 (90 秒) を明確に超える値です。実運用では 90 秒で systemd が `SIGKILL` を送るため、それより長い待ちは、利用者から見て同じ結果になります。待ちは、リロードと停止の 2 回で最大約 4 分です。

#### S7 イベント監視スレッドの回収の期限の超過

`cplat-verify-normal` を unit として起動し、`gdb` を接続して、次の 2 回を確認します。製品のコードは変えません。

Table: S7 の確認と期待する結果

| 確認 | 方法 | 期待する結果 |
| --- | --- | --- |
| 30 秒の経路 | イベント監視スレッドだけを止めた状態で、`systemctl stop` を実行する | 停止の要求から約 30 秒で、プロセスが `SIGABRT` で終了する (journal の `code=dumped` または `code=killed, status=6/ABRT`)。トレースに、イベント監視スレッドが期限内に終了しない旨が記録される |
| 90 秒の経路 | イベント監視スレッドに加えて、回収の待機も止めた状態で、`systemctl stop` を実行する | 停止の要求から約 90 秒で、systemd が `SIGKILL` を送る (journal の停止の期限切れの記録) |

- コア ダンプは、OS の設定を変えずに確認します。`coredumpctl list` に記録されれば、それを証跡にします。記録されない場合は、journal の `SIGABRT` による終了の記録を証跡にし、採取されなかった理由を記録します。
- `gdb` の接続中は、シグナルの扱いが通常と異なる場合があります。結果には、`gdb` で止めたスレッドと、`gdb` に指定したシグナルの扱いを明記します。
- S4 の結果 (`STOPPING=1` の後の watchdog の扱い) を、この項目の手順に反映します。このため、S4 を S7 より先に実施します。

### 後片付け

すべての項目の後に、次を確認します。

- `systemctl list-unit-files` と `systemctl list-units --all` に、`cplat-verify-` で始まる unit がないこと。
- `/etc/systemd/system` に、`cplat-verify-` で始まるファイルがないこと。
- `systemctl --failed` に、`cplat-verify-` で始まる unit が残っていないこと。
- `svcverify`、`fakelogind`、`notifytool`、専用のバスの `dbus-daemon`、`gdb` のプロセスが残っていないこと。
- 一時ディレクトリを削除したこと。
- 確認の間に `systemd-coredump` が保存した `svcverify` のコア ダンプのファイルが、`/var/lib/systemd/coredump/` に残っていないこと。

`systemd-coredump` が保存したコア ダンプのファイルは、次のとおり扱います。

- 削除の対象は、確認の間に保存された `svcverify` のコア ダンプのファイルだけです。対象は、`coredumpctl list` で実行ファイルが `svcverify` の記録を選び、`coredumpctl info` の `Storage:` に示されたファイルとして特定します。ほかのプログラムのコア ダンプのファイルは削除しません。
- 削除は、S7 の証跡 (`coredumpctl` の記録の有無と内容) を記録した後に、sudo で行います。
- journal に残る `coredumpctl` の記録は消しません。

### 結果の記録

- 手順書の「結果の記録」には、確認済みの環境と、項目 S1 から S7 の合否と観察した値を載せます。
- 対策元の残課題一覧の各項目は、対応する項目の確認が終わるごとに、状態と確認結果を更新します。
- `261203-past-backlog-inventory-backlog.md` の BL-009 は、Windows の個別の項目が残るため、閉じません。Linux 分 (BL-011 と BL-012) の結果だけを反映します。
- `261130-cplat-service-backlog.md` の BL-001 は、systemd の部分の結果を記録し、Windows の SCM の部分を残します。
- この案件で確認できずに残る事項 (実機でのサスペンドの確認、BL-001 の Windows の部分、期待と異なった事象) は、この案件の残課題一覧 `261205-systemd-live-verification-backlog.md` へ記録します。

## 書き込み先のファイル

Table: 書き込み先のファイル

| リポジトリ | ファイル | 操作 | 内容 |
| --- | --- | --- | --- |
| `app/cplat` (サブモジュール) | `docs/service-systemd-manual-verification.md` | 新設 | 手順書と、付録の確認用プログラムのソース |
| 同上 | `docs/README.md` | 変更 | 「詳細仕様と測定結果」の一覧へのリンクの追加 (1 行) |
| 同上 | `docs/prompts/current/261130-cplat-service-backlog.md` | 変更 | BL-001 の状態と、継続作業での経緯と対処 |
| 同上 | `docs/prompts/current/261205-systemd-live-verification-overview.md` | 変更 | 作業 WBS と、反映と検証の記録 |
| 同上 | `docs/prompts/current/261205-systemd-live-verification-lightadr.md` | 変更 | 方針が変わった場合だけ |
| 同上 | `docs/prompts/current/261205-systemd-live-verification-backlog.md` | 新設 | 残る事項と、期待と異なった事象 |
| ルート | `app/general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` | 変更 | BL-004、BL-005、BL-006、BL-009、BL-011、BL-012、BL-015 の状態と、継続作業での経緯と対処 |

リポジトリの外では、確認の間だけ、次を作成して削除します。

- `/etc/systemd/system/cplat-verify-*.service` (`install` が作成し、`uninstall` が削除する)。
- セッション用の一時ディレクトリの、確認用プログラムのソース、実行ファイル、専用のバスのソケット、通知用のソケット。
- `systemd-coredump` が `/var/lib/systemd/coredump/` に保存した `svcverify` のコア ダンプのファイル (S7 で保存された場合。後片付けで削除する)。

## 並行する案件との関係とコミットの順序

- **着手の前提**: いまのイテレーションの案件 (`261205-makefw-windows-long-path`、`261205-blank-line-migration`) の完了とコミットの後に着手します。
- **cplat への書き込みの順序**: `app/cplat` へ書き込む案件のコミットは、(1) `261204-managed-system`、(2) `261205-porter-test-diagnostics` の cplat のテストの改名、(3) `261205-test-tag-placement` の cplat への適用、(4) `261205-service-dispatcher-testfw-mock`、(5) `261205-process-orchestration-sample-backlog-phase3` の `cplat_ipc` の新設、(6) この案件の手順書、の順にします。この案件は最後です。
- **確認に使うライブラリ**: 確認は、(1) から (5) のコミットを含む cplat をビルドした `libcplat.so` で行います。確認の間は、同じ WSL で cplat の make を実行しません。ほかの案件が cplat をビルドまたはテストしている間は、確認を始めません。
- **重なるファイル**:
    - `app/cplat/docs/README.md` は、`261204-managed-system` も変更します (cplat の前提をまとめる文書の新設に伴う、文書一覧への追加)。この案件の変更は 1 行の追加で、`261204-managed-system` のコミットの後の `README.md` に対して行います。「アカウントとセッションの実機検証手順」の行の番号 (141 行) は、その時点の位置に読み替えます。
- **先行する案件による製品のコードの変更**: `261204-managed-system` は、`app/cplat/prod/libsrc/cplat/service/service_linux.c` の `systemctl` の実行 (`install` と `uninstall` の `daemon-reload`、`enable`、`stop`、`disable` と、版の取得) を、有限の期限を持つ実行 (`stop` は 200 秒、ほかのコマンドは 30 秒。期限切れの後の猶予は 5 秒) へ置き換える予定です。この案件は、その変更を含む `libcplat.so` で確認します。影響は次のとおりです。
    - この文書に記載した `service_linux.c` と `service_linux_events.c` の行番号は、cplat 55a19892 の時点の位置です。着手時に読み替えます。手順書には、行番号を書きません。
    - S1 の `install` と `uninstall` の期待する結果 (unit のファイルの作成と削除、`enable` の状態) は変わりません。`systemctl` の実行が期限で打ち切られた場合は、期待と異なる結果として、残課題一覧へ記録します。
    - `app/general/docs/prompts/current/261203-past-backlog-inventory-backlog.md` は、同じ残課題一覧のほかの項目を対策する案件 (`261205-test-tag-placement`、`261205-porter-test-diagnostics` など) も更新します。項目ごとに書き込む箇所は別ですが、先頭のメタ情報と一覧表が重なるため、同時に編集しません。
- **重ならないファイル**: この案件は、`app/cplat/prod/`、`app/cplat/test/`、`framework/testfw/`、各 app のテストのファイルへ書き込みません。testfw を変える案件の順序と、テストのファイルの改名とタグの移動の順序には関係しません。
- **OS への影響**: テスト用の unit の操作は、`cplat-verify-` で始まる unit に限るため、同じ WSL で動くほかの案件のビルドとテストへ影響しません。

## 知見の反映計画

Table: 知見の反映先

| 知見 | 反映先 | 内容 |
| --- | --- | --- |
| systemd の実機確認の手順と、確かめられる振る舞い | `app/cplat/docs/service-systemd-manual-verification.md` | この案件の成果物そのもの |
| `STOPPING=1` の後に届いた通知の、systemd 239 での扱い | 同上の S4 と「結果の記録」 | 観察した状態の遷移と watchdog の扱い。サービス基盤が停止中の通知を送らない仕様の、実測の根拠になる |
| 通知のソケットが詰まった場合の待ち時間 | 同上の S6 と「結果の記録」 | 測定した待ち時間と、測定の条件 |
| 偽の logind と専用のバスで確認した範囲と、実 logind で確認した範囲の区別 | 同上の S5 | 結果ごとに、確認の方法を明記する |

コードのコメントと、既存の仕様の文書 (`service-events.md` など) へは反映しません。それらの記載と実際の動作に相違が見つかった場合は、残課題一覧へ記録します。

## 受入条件

検証の手段は、すべて Linux (この WSL) での局所の確認です。Windows 側のセッションへの依頼はありません。CI は、文書だけの変更のため、追加の確認項目を持ちません。

Table: 受入条件と検証の手段

| ID | 受入条件 | 検証の手段 |
| --- | --- | --- |
| AC-01 | 手順書 `app/cplat/docs/service-systemd-manual-verification.md` が、この仕様の「手順書の節の構成」の節をすべて持ち、`app/cplat/docs/README.md` からリンクされている。`text_style_jp.py --dry-run` の指摘がない | Linux の局所の確認 (読み合わせと `text_style_jp.py`) |
| AC-02 | 付録の 3 本のソースが、手順書のコマンドで、一時ディレクトリで警告なしにビルドできる | Linux の局所の確認 (一時ディレクトリでの `gcc`) |
| AC-03 | S1 の「操作と期待する結果」の 7 行を、すべて確認して記録している | Linux の実機確認 (この WSL の systemd) |
| AC-04 | S2 の 4 点 (約 20 秒での停止、`start-limit-hit` の表示、起動の拒否、`reset-failed` の後の受け付け) を確認して記録している | 同上 |
| AC-05 | S3 の 3 点 (起動の失敗の記録、watchdog の途絶による `SIGABRT` と再起動、`ExecReload` なしのリロードの拒否) を確認して記録している | 同上 |
| AC-06 | S4 の 3 通りの通知のすべてで、unit の状態と watchdog の扱いを記録している | 同上 (`systemd-run` の一時 unit) |
| AC-07 | S5 の (1) と (2) を、専用のバスと偽の logind で確認して記録している | Linux の局所の確認 (専用のバス。実 logind は使わない) |
| AC-08 | S5 の (3) を、実 logind で確認して記録している | Linux の実機確認 (この WSL の logind) |
| AC-09 | S5 の (4) を、シグナルの模擬で確認して記録し、実機でのサスペンドの確認を残課題一覧に記録している | Linux の局所の確認 (専用のバス) |
| AC-10 | S6 の、リロードと停止の待ち時間 (または上限の超過) を記録している | Linux の局所の確認 (systemd の外のプロセス) |
| AC-11 | S7 の 2 つの経路を確認し、`coredumpctl` の記録の有無と、確認の方法を記録している | Linux の実機確認 (この WSL の systemd と `gdb`) |
| AC-12 | 「後片付け」の 6 点を確認し、`cplat-verify-` で始まる unit、ファイル、プロセスと、確認の間に保存された `svcverify` のコア ダンプのファイルが残っていない。削除したコア ダンプのファイルが `svcverify` のものに限られている | Linux の実機確認 (`systemctl` と `ls`、`ps`、`coredumpctl`) |
| AC-13 | 対策元の 8 項目の状態と確認結果を更新している。期待と異なった事象と、残る事項を、この案件の残課題一覧に記録している。`app/cplat` の `prod/` と `test/` に差分がない | Linux の局所の確認 (`git status` と `git diff --stat`)。CI は、コミットの後のサブモジュールの参照の更新で、既存のジョブが成功することだけを確かめる |

期待と異なる結果が出た項目は、観察した値と再現の手順を残課題一覧へ記録していれば、その項目の受入条件を満たしたものとします。

## 未確認の事項

次の事項は、読み取りの調査では確かめられていません。着手時に確かめます。成り立たない場合は、確かめた事実と理由を残課題一覧へ記録して、対象の項目を未確認として残し、ほかの項目の確認を続けます。代わりの方法へは、この案件の中では切り替えません。代わりの方法は、別の案件として合意を得てから扱います。

Table: 未確認の事項

| 事項 | 関係する項目 | 確かめる方法 |
| --- | --- | --- |
| sd-bus の `sd_bus_open_system()` が、環境変数 `DBUS_SYSTEM_BUS_ADDRESS` に従って専用のバスへ接続すること | S5 の (1)、(2)、(4) | 専用のバスを起動し、`busctl --address=` と `svcverify` の接続で確かめる |
| 一般ユーザーの権限で起動した `dbus-daemon` の専用のバスで、`fakelogind` が `org.freedesktop.login1` の名前を取得できること | 同上 | 専用のバスで名前の取得を試す |
| `cplat_service_run()` を、systemd の外 (通常のプロセス) で動かせること (`NOTIFY_SOCKET` がない場合と、専用のソケットを指す場合) | S5 の (1)、(2)、(4)、S6 | `svcverify` の `run` を、端末から直接実行して確かめる |
| 受信しない Unix データグラム ソケットへの `sd_notify()` が、待ち行列が満ちた後にブロックすること (エラーで戻らないこと) | S6 | `strace` で、送信の呼び出しが戻らないことを確かめる |
| unit として起動したプロセスの `SIGABRT` による終了が、設定の変更なしで `coredumpctl list` に記録されること | S7 | S7 の 30 秒の経路で確かめる。記録されない場合の扱いは、仕様に定めたとおり |
| `gdb` でイベント監視スレッドだけを止めた状態で、ほかのスレッドが動き続け、停止の要求と `SIGABRT` がプロセスへ届くこと | S7 | `gdb` のノンストップ モードとシグナルの扱いの指定で確かめる |
| イベント監視スレッドを止めている間に、watchdog の期限 (30 秒) が先に働くかどうか | S7 | S4 の結果と、`gdb` を接続してから停止を要求するまでの時間で確かめる |
| systemd 239 の `systemd-run` が、`Type=notify` と `WatchdogSec=` の一時 unit を作れること | S4 | `systemd-run -p Type=notify -p WatchdogSec=` で確かめる |
| 生成される unit の時間の値の表記 (`60` か `60s` かなど) | S1 | 生成された unit のファイルを読む |
| `Result=start-limit-hit` と `Result=watchdog` の、systemd 239 での表示の文言 | S2、S3 | `systemctl status` と `systemctl show -p Result` の出力を読む |
