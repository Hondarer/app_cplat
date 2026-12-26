# systemd のサービスの実機検証手順

この手順書は、`cplat` のサービス基盤 (`cplat/service/service.h`) と systemd の連携を、systemd が動く Linux の実機で確かめる手順をまとめます。  
単体テストでは `sd_notify()`、sd-bus、`systemctl` を mock に置き換えるため、systemd が通知をどう扱うか、生成した unit がどう動くかは実機でしか確かめられません。  
各項目 (S1 から S9) は、操作するコマンドと期待する表示を示します。手順どおりに操作すれば、合否を判定できます。

## 目的

Table: 検証項目と確かめること

| 項目 | 確かめること |
|---|---|
| S1 | `install` が生成した unit の内容と、`start`、watchdog の継続、`OOMScoreAdjust`、`reload`、`stop`、`uninstall` の一連の操作 |
| S2 | 起動に失敗し続けるサービスが、起動回数の制限で止まり、`reset-failed` で再び起動できること |
| S3 | 起動の失敗の記録、watchdog の途絶による `SIGABRT` と再起動、`ExecReload=` のない unit のリロードの拒否 |
| S4 | `STOPPING=1` の後に届いた通知 (`READY=1`、`RELOADING=1`、`WATCHDOG=1`) を systemd がどう扱うか |
| S5 | インヒビター ロックの要求の期限切れ、取り消し、fd の複製、サスペンドとシャットダウンの開始と終了での解放と再取得 |
| S6 | 通知のソケットが詰まり、`sd_notify()` がブロックした状態での、リロードと停止の待ち時間 |
| S7 | イベント監視スレッドの回収が 30 秒の期限を超えた場合の異常終了と、停止処理が戻らない場合の 90 秒の `SIGKILL` |
| S8 | 休止の間は watchdog の期限が延び、復帰の後は元の期限で監視されること (偽の logind とプロセスの一時停止による模擬) |
| S9 | 実際の休止で、期限より長く休止しても、復帰の後にサービスが終了されないこと |

S4 は、systemd の動作を観察して記録する項目です。事前に定めた期待する結果はなく、3 通りの通知のすべてで状態と watchdog の扱いを記録できれば合格とします。  
S6 も、待ち時間を実測して記録する項目です。リロードと停止のそれぞれで、待ち時間 (または測定の上限の超過) を記録できれば合格とします。  
S9 は、実際に OS を休止させます。休止させてよい機器で、復帰の操作ができる場合に実施します。  
Windows の SCM の確認は、[Windows のサービスの実機検証手順](service-windows-manual-verification.md) で扱います。

## 必要な環境

- systemd が PID 1 として動く Linux。`systemctl is-system-running` が `running` を返すこと。
- `sudo` を使えること。sudo を使う操作は、次の範囲に限ります。
    - 名前が `cplat-verify-` で始まるテスト用の unit の作成、起動、停止、リロード、`reset-failed`、削除。`systemd-run` による一時 unit も、同じ接頭辞の名前を付けます。
    - 確認用プログラムの `install` と `uninstall` の実行。
    - `journalctl` と `coredumpctl` による記録の読み取り。
    - S7 での、`systemctl kill` による `cplat-verify-hangreload` への `SIGHUP` の送信。
    - S8 での、確認用プログラムのプロセスへの `SIGSTOP` と `SIGCONT` の送信。
    - S9 での `systemctl suspend`。
    - 確認の間に `systemd-coredump` が保存した確認用プログラムのコア ダンプのファイルの削除 (後始末)。
- `gcc`、`systemd-run`、`busctl`、`systemd-inhibit`、`journalctl`、`coredumpctl`、`dbus-daemon`、`gdb`。
- 開発用のヘッダー `/usr/include/systemd/sd-bus.h`、`sd-daemon.h`、`sd-event.h` と、`libsystemd` の開発用のリンク (`-lsystemd`)。
- 検証の対象とする `libcplat` を、リポジトリ ルートで `make -C app/cplat` によりビルドしてあること。確認の途中で `cplat` を作り直さないでください。確認用プログラムが参照するライブラリが変わるためです。

実 logind の停止、OS の設定 (`/etc/systemd/system.conf`、`/etc/systemd/coredump.conf`、`core_pattern`) の変更、再起動は行いません。  
確認には実時間の待ちを含みます。S1 で約 70 秒、S2 で約 30 秒、S3 で約 50 秒、S4 で約 4 分、S6 で約 5 分、S7 で約 2 分 30 秒、S8 で約 5 分、S9 で約 2 分です。

## 準備

### リポジトリの場所と一時ディレクトリ

リポジトリの場所と、確認用のファイルを置く一時ディレクトリを決めます。  
一時ディレクトリは、確認が終わったら「後始末」で削除します。リポジトリ内には作りません。  
以降の手順は、同じシェルで、この 2 つの変数を設定したまま実行します。

```bash
export REPO=/home/user/c-modernization-kit    # リポジトリのルート
export WORK=$(mktemp -d /var/tmp/cplatverify.XXXXXX)
echo "$WORK"
```

### 確認用プログラムのビルド

確認用プログラムは、この手順書の付録のソースをそのままファイルに保存して、一時ディレクトリでビルドして使います。  
リポジトリのビルドの対象と CI には加えません。

Table: 確認用プログラムの役割

| プログラム | 役割 | 使う API | 使う項目 |
|---|---|---|---|
| `svcverify` | 条件ごとのサービスの定義を持ち、`install`、`uninstall`、`run` を実行する | `cplat` の公開ヘッダー | S1、S2、S3、S5、S6、S7、S8、S9 |
| `fakelogind` | 専用のバスで `org.freedesktop.login1` の名前を取得する偽の logind。`Inhibit` に応答しないモード (`noreply`) と、fd を返すモード (`fd`) を持つ。シグナルの指示で `PrepareForSleep` と `PrepareForShutdown` を送る | sd-bus (`libsystemd`) | S5、S8 |
| `notifytool` | サービス基盤を通さずに `sd_notify()` を直接呼ぶ (`notify`)。受信しない Unix データグラム ソケットを作り、受信の待ち行列を満たして保持する (`clog`) | `sd-daemon.h` とソケットの標準の API | S4、S6 |

`svcverify` は、実行ファイルの名前で条件を選びます。  
`install` が生成する unit の `ExecStart=` は `<実行ファイル> run` で、引数で条件を渡せないためです。  
ビルドした `svcverify` を、条件ごとの名前で複製して使います。

Table: `svcverify` の条件と実行ファイルの名前

| 条件 | 実行ファイル | サービス名 | 定義 |
|---|---|---|---|
| 正常 | `svcverify-normal` | `cplat-verify-normal` | `on_run` が `cplat_service_wait_for_stop()` で停止を待つ。`on_reload` を持つ |
| すぐ失敗する | `svcverify-failstart` | `cplat-verify-failstart` | `on_start` が失敗 (10) を返す |
| `on_run` が止まる | `svcverify-stall` | `cplat-verify-stall` | `on_run` が `cplat_service_wait_for_stop()` を呼ばずに、1 秒ごとに停止の要求を確かめて待ち続ける |
| `on_reload` なし | `svcverify-noreload` | `cplat-verify-noreload` | 正常の定義から `on_reload` を除く |
| `on_event` なし | `svcverify-noevent` | `cplat-verify-noevent` | 正常の定義から `on_event` を除く |
| `on_reload` が戻らない | `svcverify-hangreload` | `cplat-verify-hangreload` | 正常の定義の `on_reload` が、100 秒戻らない |
| `on_stop` が戻らない | `svcverify-hangstop` | `cplat-verify-hangstop` | 正常の定義の `on_stop` が、戻らない |

`svcverify` は、`install` で `cplat_service_install()` に既定の登録オプション (NULL) を渡します。  
`noevent` のほかの条件は、`on_event` を持ちます。サービス基盤は、`on_event` がある場合に、休止、シャットダウン、セッションの通知を購読し、休止とシャットダウンのインヒビター ロックを取得します。  
`on_event` がない場合は、watchdog が有効なときに限り、休止の通知の購読と、休止のロックの取得だけを行います。  
`on_reload` は、呼び出しの記録に続けて、自身の `/proc/self/fd` の一覧を表示します。S5 の fd の複製の確認に使います。  
コールバックの呼び出しは、行頭に UNIX 時刻 (秒、ミリ秒まで) を付けて、標準エラー出力へ ASCII で出力します。サービス基盤のトレースも、標準エラー出力へ出します。unit として動く場合は journal に記録されます。

付録のソースを `$WORK/svcverify.c`、`$WORK/fakelogind.c`、`$WORK/notifytool.c` に保存し、次のとおりビルドします。  
`libcplat.so` は、`app/cjson`、`app/zlib`、`app/openssl` の共有ライブラリに依存します。リンク時と実行時に、これらも同じ場所から読み込むよう、`-Wl,-rpath` を指定します。

```bash
cd "$WORK"
gcc -std=gnu11 -Wall -Wextra -O1 \
    -I"$REPO/app/cplat/prod/include" \
    svcverify.c -o svcverify \
    -L"$REPO/app/cplat/prod/lib" -lcplat \
    -Wl,-rpath,"$REPO/app/cplat/prod/lib" \
    -Wl,-rpath,"$REPO/app/cjson/prod/lib" \
    -Wl,-rpath,"$REPO/app/zlib/prod/lib" \
    -Wl,-rpath,"$REPO/app/openssl/prod/lib"
gcc -std=gnu11 -Wall -Wextra -O1 fakelogind.c -o fakelogind -lsystemd
gcc -std=gnu11 -Wall -Wextra -O1 notifytool.c -o notifytool -lsystemd
for c in normal failstart stall noreload noevent hangreload hangstop; do cp svcverify "svcverify-$c"; done
./svcverify-normal
```

警告なしでビルドでき、最後のコマンドが `usage: svcverify-<normal|failstart|stall|noreload|noevent|hangreload|hangstop> <install|uninstall|run>` を表示すれば成功です。

### SELinux の確認とラベルの変更

`getenforce` で、SELinux の状態を確かめます。  
`Enforcing` の場合は、systemd から起動する実行ファイルのラベルを変えます。一時ディレクトリに作った実行ファイルは、そのままでは systemd から起動できないためです。

```bash
if [ "$(getenforce 2>/dev/null)" = "Enforcing" ]; then
    chcon -t bin_t "$WORK"/svcverify-* "$WORK/notifytool"
    ls -Z "$WORK"/svcverify-* "$WORK/notifytool"
fi
```

`Enforcing` の場合は、一覧のすべてのファイルのラベルが `bin_t` であれば成功です。`Permissive`、`Disabled`、または `getenforce` がない場合は、変更は不要です。

### 専用のバスの起動

S5 の (1)、(2)、(4) と S8 は、実 logind の代わりに、一般ユーザーの権限で起動した `dbus-daemon` の専用のバスと `fakelogind` を使います。実 logind は止めません。  
サービス基盤は `sd_bus_open_system()` でバスへ接続し、sd-bus はこの関数で環境変数 `DBUS_SYSTEM_BUS_ADDRESS` が指すバスへ接続します。  
`DBUS_SYSTEM_BUS_ADDRESS` は、`svcverify` と `fakelogind` を起動するコマンドだけに付けます。シェルで `export` すると、`systemctl` などのコマンドも専用のバスへ接続してしまうためです。

```bash
cat > "$WORK/bus.conf" <<EOF
<!DOCTYPE busconfig PUBLIC "-//freedesktop//DTD D-Bus Bus Configuration 1.0//EN"
 "http://www.freedesktop.org/standards/dbus/1.0/busconfig.dtd">
<busconfig>
  <type>cplat-verify</type>
  <listen>unix:path=$WORK/bus.sock</listen>
  <auth>EXTERNAL</auth>
  <policy context="default">
    <allow user="*"/>
    <allow own="*"/>
    <allow send_destination="*"/>
    <allow receive_sender="*"/>
  </policy>
</busconfig>
EOF
dbus-daemon --config-file="$WORK/bus.conf" --fork --print-pid > "$WORK/bus.pid"
export BUS="unix:path=$WORK/bus.sock"
busctl --address="$BUS" list --no-pager
```

`bus.pid` に番号が書かれ、`busctl` の一覧に `org.freedesktop.DBus` が表示されれば成功です。

## 項目ごとの手順と期待する結果

各項目の表示は、プロセス番号、時刻、fd の番号を実機の値に読み替えて比較します。  
合否は、各項目の「合否の判定」の条件を、すべて満たした場合に合格とします。  
1 つの条件の確認ごとに `uninstall` まで行い、次の条件へ進みます。`install` は `systemctl enable` も実行するためです。  
journal は、各項目の開始の前に `since=$(date '+%F %T')` で時刻を控え、`sudo journalctl -u <unit> --since "$since" --no-pager -o short-precise` で読みます。

S4 の結果 (`STOPPING=1` の後の watchdog の扱い) は S7 の手順の前提になるため、S4 を S7 より先に実施します。

### S1 生成した unit の一連の操作

1. 登録し、生成された unit と有効化の状態を確かめます。

    ```bash
    since=$(date '+%F %T')
    sudo "$WORK/svcverify-normal" install
    cat /etc/systemd/system/cplat-verify-normal.service
    systemctl is-enabled cplat-verify-normal
    ```

2. 起動し、状態と OOM の補正値を確かめます。

    ```bash
    sudo systemctl start cplat-verify-normal
    systemctl status cplat-verify-normal --no-pager
    PID=$(systemctl show -p MainPID --value cplat-verify-normal)
    cat "/proc/$PID/oom_score_adj"
    ```

3. 起動から 60 秒を超えて待ち、watchdog で止められていないことを確かめます。

    ```bash
    sleep 65
    systemctl show -p ActiveState,SubState,NRestarts,MainPID cplat-verify-normal
    ```

4. リロードし、`on_reload` の記録と状態を確かめます。

    ```bash
    sudo systemctl reload cplat-verify-normal
    sudo journalctl -u cplat-verify-normal --since "$since" --no-pager -o short-precise | grep -E 'on_reload|Reload'
    systemctl show -p ActiveState,SubState,MainPID cplat-verify-normal
    ```

5. 停止し、登録を解除します。

    ```bash
    sudo systemctl stop cplat-verify-normal
    systemctl show -p ActiveState,SubState,Result cplat-verify-normal
    sudo "$WORK/svcverify-normal" uninstall
    ls /etc/systemd/system/cplat-verify-normal.service
    systemctl list-unit-files 'cplat-verify-*' --no-pager
    ```

Table: S1 の操作と期待する結果

| 操作 | 期待する結果 |
|---|---|
| `install` | `/etc/systemd/system/cplat-verify-normal.service` が作られる。内容に、`StartLimitIntervalSec` と `StartLimitBurst` (60 秒と 5 回に相当する値)、`Type=notify`、`ExecStart=<実行ファイル> run`、`ExecReload=/bin/kill -HUP $MAINPID`、`Restart=on-failure`、`RestartSec` (5 秒に相当する値)、`WatchdogSec` (30 秒に相当する値)、`OOMScoreAdjust=-1000`、`WantedBy=multi-user.target` がある。`systemctl is-enabled` が `enabled` を返す |
| `systemctl start` | `active (running)` になる |
| `OOMScoreAdjust` の確認 | `/proc/<メイン PID>/oom_score_adj` が `-1000` である |
| watchdog の継続 | 起動から 60 秒を超えても `active (running)` のままで、`NRestarts=0` である |
| `systemctl reload` | `on_reload` の呼び出しが journal に記録され、`active (running)` のままで、メイン PID が変わらない |
| `systemctl stop` | `inactive (dead)` になり、`Result=success` である |
| `uninstall` | unit のファイルが削除され、`systemctl list-unit-files` に `cplat-verify-normal` が出ない |

合否の判定は、表の 7 行をすべて満たすことです。

### S2 起動回数の制限

1. 登録して起動します。`on_start` が失敗するため、`systemctl start` は失敗を返します。

    ```bash
    since=$(date '+%F %T')
    sudo "$WORK/svcverify-failstart" install
    date '+%T.%N'; sudo systemctl start cplat-verify-failstart; echo "rc=$?"
    ```

2. 30 秒待ち、止まった状態を確かめます。

    ```bash
    sleep 30
    systemctl show -p ActiveState,SubState,Result,NRestarts cplat-verify-failstart
    systemctl status cplat-verify-failstart --no-pager
    sudo journalctl -u cplat-verify-failstart --since "$since" --no-pager -o short-precise | grep -E 'Starting|repeated'
    ```

3. 止まった状態での起動が拒否されることと、`reset-failed` の後に受け付けられることを確かめます。

    ```bash
    sudo systemctl start cplat-verify-failstart; echo "rc=$?"
    sudo systemctl reset-failed cplat-verify-failstart
    sudo systemctl start cplat-verify-failstart; echo "rc=$?"
    sudo journalctl -u cplat-verify-failstart --since "$since" --no-pager -o short-precise | tail -n 5
    ```

4. 再起動の繰り返しを止め、登録を解除します。

    ```bash
    sudo systemctl stop cplat-verify-failstart
    sudo systemctl reset-failed cplat-verify-failstart
    sudo "$WORK/svcverify-failstart" uninstall
    ```

合否の判定は、次のとおりです。

- 再起動が繰り返され、最初の起動から約 26 秒 (再起動の遅延 5 秒の 5 回分と、起動にかかる時間) で止まる。journal の起動の記録が 5 回である。
- 止まった状態で、`systemctl show` が `ActiveState=failed` と `Result=exit-code` を示す。
- journal に `Start request repeated too quickly.` が記録される。
- その状態での `systemctl start` が拒否される (0 以外の終了コード)。
- `systemctl reset-failed` の後は、`systemctl start` が再び受け付けられ、起動の記録が journal に増える (起動は同じ条件で失敗する)。

systemd は、直前の起動の失敗の結果 (`exit-code`) を、起動回数の制限の結果で上書きしません。このため、`Result` ではなく journal の記録で、制限による停止を確かめます。

### S3 起動の失敗、watchdog、リロードの拒否

#### 起動の失敗の記録

S2 の `cplat-verify-failstart` の journal を読みます。

```bash
sudo journalctl -u cplat-verify-failstart --since "$since" --no-pager -o short-precise | grep -E 'on_start|Main process exited|Failed with result'
```

合否の判定は、`READY=1` の前に、`Main process exited, code=exited, status=10` と、`Failed with result 'exit-code'` が記録されることです。

この条件は、`on_start` が失敗を返す場合の確認です。イベント監視スレッドの起動の失敗そのものは公開 API から起こせないため、この条件では通りません。  
systemd から見える事象は、どちらの失敗でも「`READY=1` の前に、失敗の終了コードでプロセスが終わる」ことです。スレッドの起動の失敗から失敗の終了コードまでの経路は、単体テストで確かめます。

#### watchdog の途絶

1. 登録して起動し、1 秒ごとに状態を記録します。

    ```bash
    since=$(date '+%F %T')
    sudo "$WORK/svcverify-stall" install
    sudo systemctl start cplat-verify-stall
    for i in $(seq 1 45); do
        echo "$(date +%T) $(systemctl show -p ActiveState,SubState,Result,NRestarts,MainPID --value cplat-verify-stall | tr '\n' ' ')"
        sleep 1
    done
    ```

2. journal を読み、停止して登録を解除します。

    ```bash
    sudo journalctl -u cplat-verify-stall --since "$since" --no-pager -o short-precise
    sudo systemctl stop cplat-verify-stall
    sudo systemctl reset-failed cplat-verify-stall 2>/dev/null
    sudo "$WORK/svcverify-stall" uninstall
    ```

合否の判定は、次のとおりです。

- `READY=1` の後、約 30 秒で journal に `Watchdog timeout` の記録と、`SIGABRT` による終了 (`code=dumped, status=6/ABRT` または `code=killed, status=6/ABRT`) が記録される。
- その間の状態の記録に `Result=watchdog` が現れる。
- 再起動の遅延 (5 秒) の後に再起動され、`NRestarts` が 1 になり、メイン PID が変わる。

#### ExecReload= なしのリロードの拒否

```bash
sudo "$WORK/svcverify-noreload" install
grep -c '^ExecReload=' /etc/systemd/system/cplat-verify-noreload.service
sudo systemctl start cplat-verify-noreload
sudo systemctl reload cplat-verify-noreload; echo "rc=$?"
systemctl show -p ActiveState,SubState,MainPID cplat-verify-noreload
sudo systemctl stop cplat-verify-noreload
sudo "$WORK/svcverify-noreload" uninstall
```

合否の判定は、`grep -c` が `0` を表示し、`systemctl reload` が拒否され (0 以外の終了コード)、その後も `ActiveState=active`、`SubState=running` であることです。

### S4 STOPPING=1 の後の通知の扱い

サービス基盤は、停止中の通知を送りません。このため、`notifytool` を `systemd-run` の一時 unit (`cplat-verify-notify`) として動かし、`sd_notify()` を直接呼びます。  
一時 unit は `Type=notify` と `WatchdogSec=10s` で作ります。watchdog の期限を短くしたのは、停止の期限の既定 (90 秒) より十分前に、watchdog の期限が働くかを観察するためです。  
`notifytool notify` の引数は順に処理され、`+秒` はその秒数だけ待ち、それ以外は `sd_notify()` で送ります。

1. 確認用の関数を定義します。一時 unit を起動し、50 秒の間、1 秒ごとに状態を記録して、journal を表示します。

    ```bash
    s4_case() {
        local label=$1 since
        shift
        since=$(date '+%F %T')
        sudo systemd-run --unit=cplat-verify-notify -p Type=notify -p WatchdogSec=10s "$WORK/notifytool" notify "$@"
        for i in $(seq 1 50); do
            echo "$label $(date +%T) $(systemctl show -p ActiveState,SubState,Result --value cplat-verify-notify | tr '\n' ' ')"
            sleep 1
        done
        sudo journalctl -u cplat-verify-notify --since "$since" --no-pager -o short-precise
        sudo systemctl stop cplat-verify-notify 2>/dev/null
        sudo systemctl reset-failed cplat-verify-notify 2>/dev/null
    }
    ```

2. `READY=1`、`STOPPING=1` の順に送った後に、次の 4 通りを別々に確かめます。

    ```bash
    s4_case ready READY=1 +2 STOPPING=1 +2 READY=1 +40
    s4_case reloading READY=1 +2 STOPPING=1 +2 RELOADING=1 +40
    s4_case watchdog READY=1 +2 STOPPING=1 $(for i in $(seq 1 14); do printf '+3 WATCHDOG=1 '; done)
    s4_case nowatchdog READY=1 +2 STOPPING=1 +44
    ```

記録する内容は、次のとおりです。

- 各通知の送信の後の `ActiveState` と `SubState` の変化と、その時刻。
- `STOPPING=1` の後も watchdog の期限 (10 秒) が働くか。働く場合は、journal の `Watchdog timeout` の記録と `Result=watchdog`。
- `WATCHDOG=1` を送り続けた場合と、送らない場合の違い。
- プロセスが自分で終了した場合の、最終の状態と `Result`。

合否の判定は、4 通りのすべてで、状態の変化と watchdog の扱いを記録できたことです。

### S5 インヒビター ロック

(1)、(2)、(4) は、偽の logind による確認です。(4) は、さらにシグナルの模擬による確認です。(3) は、実 logind で確かめます。  
サービス基盤は、起動時にサスペンド (`sleep`) とシャットダウン (`shutdown`) の遅延のロックを、期限 10 秒の同期の呼び出しで 1 回ずつ要求します。  
運転中は、サスペンドとシャットダウンの終了 (`PrepareForSleep(false)`、`PrepareForShutdown(false)`) の後に、期限 10 秒の非同期の呼び出しで再び要求します。

`fakelogind` へのシグナルと、送る D-Bus のシグナルの対応は、次のとおりです。

Table: `fakelogind` へのシグナルと送る D-Bus のシグナル

| `fakelogind` へのシグナル | 送る D-Bus のシグナル |
|---|---|
| `SIGUSR1` | `PrepareForSleep(true)` (サスペンドの開始) |
| `SIGUSR2` | `PrepareForSleep(false)` (サスペンドの終了) |
| `SIGRTMIN` | `PrepareForShutdown(true)` (シャットダウンの開始) |
| `SIGRTMIN+1` | `PrepareForShutdown(false)` (シャットダウンの取り消し) |

#### 要求の期限切れと取り消し: (1)、(2)

1. 応答しないモードの `fakelogind` を置き、`svcverify-normal` を通常のプロセスとして起動します。

    ```bash
    DBUS_SYSTEM_BUS_ADDRESS="$BUS" "$WORK/fakelogind" noreply 2> "$WORK/s5a-fake.log" & FAKE=$!
    sleep 1
    date '+%s.%N'; DBUS_SYSTEM_BUS_ADDRESS="$BUS" "$WORK/svcverify-normal" run 2> "$WORK/s5a-svc.log" & SVC=$!
    sleep 25
    cat "$WORK/s5a-fake.log" "$WORK/s5a-svc.log"
    ```

2. (1) サスペンドの終了を送り、非同期の要求の期限切れを待ちます。

    ```bash
    kill -USR2 "$FAKE"; sleep 12
    cat "$WORK/s5a-fake.log" "$WORK/s5a-svc.log"
    ```

3. (2) サスペンドの終了を送り、期限の 10 秒より前の 3 秒後に、サスペンドの開始を送ります。期限を過ぎるまで待ちます。

    ```bash
    kill -USR2 "$FAKE"; sleep 3; kill -USR1 "$FAKE"; sleep 12
    cat "$WORK/s5a-fake.log" "$WORK/s5a-svc.log"
    kill -TERM "$SVC"; wait "$SVC"
    kill -TERM "$FAKE"; wait "$FAKE"
    ```

合否の判定は、次のとおりです。

- (1) 起動時の 2 回の `Inhibit` (`fakelogind` の `Inhibit #1` と `#2`) が約 10 秒の間隔で届き、`svcverify` の `on_start` が起動から約 20 秒以内に記録される。サスペンドの終了の後の `Inhibit #3` から約 10 秒後に、`inhibitor lock (sleep)` の応答のエラー (期限切れ) がトレースに記録される。
- (2) サスペンドの終了の後の `Inhibit #4` について、サスペンドの開始で取り消した後、期限 (10 秒) を過ぎても、`inhibitor lock (sleep)` の応答のエラーや fd の保存の記録がトレースに増えない。

#### 実 logind での fd の複製: (3)

```bash
since=$(date '+%F %T')
sudo "$WORK/svcverify-normal" install
sudo systemctl start cplat-verify-normal
systemctl show -p MainPID cplat-verify-normal
systemd-inhibit --list --no-pager
sudo systemctl reload cplat-verify-normal
sudo journalctl -u cplat-verify-normal --since "$since" --no-pager -o short-precise | grep -E 'svcverify: fd '
sudo systemctl stop cplat-verify-normal
systemd-inhibit --list --no-pager
sudo "$WORK/svcverify-normal" uninstall
```

合否の判定は、次のとおりです。

- `systemd-inhibit --list` に、`cplat-verify-normal` のメイン PID の `sleep` と `shutdown` の `delay` のロックが表示される。
- リロードで表示した `/proc/self/fd` の一覧に、logind が渡したロックの fd (`/run/systemd/inhibit/<番号>.ref`) が 2 つ、番号 3 以上で残っている。
- 停止の後の `systemd-inhibit --list` から、そのロックが消える。

#### サスペンドとシャットダウンの開始と終了: (4)

```bash
DBUS_SYSTEM_BUS_ADDRESS="$BUS" "$WORK/fakelogind" fd 2> "$WORK/s5b-fake.log" & FAKE=$!
sleep 1
DBUS_SYSTEM_BUS_ADDRESS="$BUS" "$WORK/svcverify-normal" run 2> "$WORK/s5b-svc.log" & SVC=$!
sleep 2
kill -USR1 "$FAKE"; sleep 1
kill -USR2 "$FAKE"; sleep 1
kill -s RTMIN "$FAKE"; sleep 1
kill -s RTMIN+1 "$FAKE"; sleep 1
cat "$WORK/s5b-fake.log" "$WORK/s5b-svc.log"
kill -TERM "$SVC"; wait "$SVC"
kill -TERM "$FAKE"; wait "$FAKE"
```

合否の判定は、次のとおりです。

- 起動時に `Inhibit #1` (`sleep`) と `#2` (`shutdown`) に fd が返される。
- サスペンドの開始で `lock #1 (sleep) released` が記録され、サスペンドの終了で `Inhibit #3 what=sleep` が記録される。
- シャットダウンの開始で `lock #2 (shutdown) released` が記録され、シャットダウンの取り消しで `Inhibit #4 what=shutdown` が記録される。

実際の休止は、S9 で確かめます。

### S6 通知のソケットが詰まった状態での待ち時間

`notifytool clog` で、一時ディレクトリに Unix データグラム ソケットを作ります。`notifytool` は、`SIGUSR1` で受信を止めて受信の待ち行列を満たし、`SIGUSR2` で受信を再開します。  
そのソケットを `NOTIFY_SOCKET` に指定して、`svcverify-normal` を systemd の外 (通常のプロセス) で動かします。systemd 本体の通知のソケットは詰まらせません。  
この方法では、`TimeoutStopSec=` と `WatchdogSec=` による終了は観測できません。それらは S3 と S7 で観測します。  
測定は、1 回の要求につき 120 秒を上限にします。上限まで終わらない場合は、「120 秒を超えて待ち続ける」と記録し、受信を再開させて、処理が進むことを確かめます。

1. 受信するソケットを作り、`svcverify-normal` を起動します。`READY=1` が受信されます。

    ```bash
    "$WORK/notifytool" clog "$WORK/notify.sock" 2> "$WORK/s6-notify.log" & NT=$!
    sleep 1
    NOTIFY_SOCKET="$WORK/notify.sock" "$WORK/svcverify-normal" run 2> "$WORK/s6-svc.log" & SVC=$!
    sleep 2
    cat "$WORK/s6-notify.log"
    ```

2. リロード: 待ち行列を満たしてから `SIGHUP` を送り、ブロックしている箇所を確かめて、120 秒まで待ちます。

    ```bash
    kill -USR1 "$NT"; sleep 1
    date '+%s.%N'; kill -HUP "$SVC"
    sleep 5
    grep . /proc/"$SVC"/task/*/syscall
    gdb -nx -batch -p "$SVC" -ex 'thread apply all bt' 2>/dev/null | grep -E '^Thread|^#'
    sleep 115
    grep -E 'on_reload' "$WORK/s6-svc.log"
    date '+%s.%N'; kill -USR2 "$NT"; sleep 2
    cat "$WORK/s6-notify.log" "$WORK/s6-svc.log"
    ```

3. 停止: 待ち行列を再び満たしてから `SIGTERM` を送り、同じく確かめて、120 秒まで待ちます。

    ```bash
    kill -USR1 "$NT"; sleep 1
    date '+%s.%N'; kill -TERM "$SVC"
    sleep 5
    grep . /proc/"$SVC"/task/*/syscall
    gdb -nx -batch -p "$SVC" -ex 'thread apply all bt' 2>/dev/null | grep -E '^Thread|^#'
    sleep 115
    kill -0 "$SVC" && echo "svcverify is still running"
    date '+%s.%N'; kill -USR2 "$NT"; wait "$SVC"; date '+%s.%N'
    cat "$WORK/s6-notify.log" "$WORK/s6-svc.log"
    kill -TERM "$NT"; wait "$NT"
    ```

`/proc/<PID>/task/<TID>/syscall` の先頭の数値は、実行中のシステム コールの番号です。x86_64 では、`46` が `sendmsg` です。  
`gdb` のバック トレースで、`sendmsg` の呼び出し元が `sd_pid_notify_with_fds` で、その呼び出し元が通知の送信 (`RELOADING=1` は `cplat_internal_service_os_notify_reloading`、`STOPPING=1` は `cplat_internal_service_os_notify_stopping`) であることを確かめます。

記録する内容は、次のとおりです。

- リロードと停止のそれぞれで、ブロックしたスレッドと、ブロックしている呼び出し。
- 要求から 120 秒の時点で処理が進んでいたか。進んでいなければ「120 秒を超えて待ち続ける」。
- 受信の再開から、`RELOADING=1` の受信と `on_reload` の呼び出し (リロード)、またはプロセスの終了 (停止) までの時間。

合否の判定は、リロードと停止のそれぞれで、待ち時間 (または上限の超過) を記録できたことです。

### S7 イベント監視スレッドの回収の期限の超過

コールバックが戻らないサービスを停止し、停止の処理が期限で打ち切られることを、2 つの条件で確かめます。

- `hangreload`: `on_reload` が 100 秒戻りません。`on_reload` を実行しているイベント監視スレッドを回収できないため、サービス基盤が 30 秒でプロセスを異常終了させます。
- `hangstop`: `on_stop` が戻りません。systemd が、停止の期限 (`TimeoutStopSec=`、既定 90 秒) で `SIGKILL` を送ります。

S4 で確かめたとおり、`STOPPING=1` の後は watchdog の期限が働きません。そのため、どちらの条件でも、停止を始めた後に watchdog の期限切れは起きません。

1. `hangreload`: 登録して起動します。`SIGHUP` を送った直後に停止し、journal と状態を確かめます。

    ```bash
    since=$(date '+%F %T')
    sudo "$WORK/svcverify-hangreload" install
    sudo systemctl start cplat-verify-hangreload
    sudo systemctl kill --signal=HUP cplat-verify-hangreload
    sleep 1
    date '+%T.%N'; sudo systemctl stop cplat-verify-hangreload; date '+%T.%N'
    systemctl show -p ActiveState,SubState,Result cplat-verify-hangreload
    sudo journalctl -u cplat-verify-hangreload --since "$since" --no-pager -o short-precise | tail -n 20
    sudo coredumpctl list --no-pager | grep svcverify
    sudo systemctl reset-failed cplat-verify-hangreload 2>/dev/null
    sudo "$WORK/svcverify-hangreload" uninstall
    ```

2. `hangstop`: 登録して起動し、停止します。journal と状態を確かめます。

    ```bash
    since=$(date '+%F %T')
    sudo "$WORK/svcverify-hangstop" install
    sudo systemctl start cplat-verify-hangstop
    date '+%T.%N'; sudo systemctl stop cplat-verify-hangstop; date '+%T.%N'
    systemctl show -p ActiveState,SubState,Result cplat-verify-hangstop
    sudo journalctl -u cplat-verify-hangstop --since "$since" --no-pager -o short-precise | tail -n 20
    sudo systemctl reset-failed cplat-verify-hangstop 2>/dev/null
    sudo "$WORK/svcverify-hangstop" uninstall
    ```

Table: S7 の確認と期待する結果

| 条件 | 期待する結果 |
|---|---|
| `hangreload` | journal に `on_reload` の呼び出しが記録される。停止の要求から約 30 秒で、プロセスが `SIGABRT` で終了する (journal の `code=dumped, status=6/ABRT` または `code=killed, status=6/ABRT`)。トレースに、イベント監視スレッドが期限内に終了しない旨 (`イベント監視スレッドが 30000 [ms] 以内に終了しないため`) が記録される |
| `hangstop` | journal に `on_stop` の呼び出しが記録される。停止の要求から約 90 秒で、systemd が `SIGKILL` を送り (journal の `State 'stop-sigterm' timed out. Killing.` などの停止の期限切れの記録)、プロセスが `SIGKILL` で終了する (`code=killed, status=9/KILL`) |

コア ダンプは、OS の設定を変えずに確かめます。`coredumpctl list` に記録されれば、それを証跡にします。記録されない場合は、journal の `SIGABRT` による終了の記録を証跡にし、採取されなかった理由を記録します。

### S8 休止の間の期限の延長

偽の logind (`fakelogind`) で休止の開始と終了を通知し、休止の間にプロセスが止まることを `SIGSTOP` で模擬します。OS は休止させません。  
`svcverify` は、`systemd-run` の一時 unit (`cplat-verify-suspend`) として起動します。専用のバスのアドレスを、`--setenv` でサービスだけに渡すためです。  
`on_event` のあるサービス (`normal`) と、ないサービス (`noevent`) の両方で行います。

1. 確認用の関数を定義します。

    ```bash
    s8_show() {
        echo "$(date +%T) $1: $(systemctl show -p ActiveState,SubState,NRestarts,MainPID cplat-verify-suspend | tr '\n' ' ')"
    }
    s8_case() {
        local condition=$1 since fake pid
        since=$(date '+%F %T')
        DBUS_SYSTEM_BUS_ADDRESS="$BUS" "$WORK/fakelogind" fd 2> "$WORK/s8-$condition-fake.log" & fake=$!
        sleep 1
        sudo systemd-run --unit=cplat-verify-suspend -p Type=notify -p WatchdogSec=30s \
            -p Restart=on-failure -p RestartSec=5 --setenv=DBUS_SYSTEM_BUS_ADDRESS="$BUS" \
            "$WORK/svcverify-$condition" run
        s8_show "started"
        pid=$(systemctl show -p MainPID --value cplat-verify-suspend)

        kill -USR1 "$fake"; sleep 1          # 休止の開始を通知する
        sudo kill -STOP "$pid"; sleep 40     # 期限より長く止める
        sudo kill -CONT "$pid"
        kill -USR2 "$fake"; sleep 2          # 休止の終了を通知する
        s8_show "resumed"
        sleep 40                             # 復帰の後も、期限より長く動き続ける
        s8_show "running"

        sudo kill -STOP "$pid"; sleep 45     # 通知をせずに止める
        s8_show "stalled"

        sudo journalctl -u cplat-verify-suspend --since "$since" --no-pager -o short-precise
        sudo systemctl stop cplat-verify-suspend
        sudo systemctl reset-failed cplat-verify-suspend 2>/dev/null
        kill -TERM "$fake"; wait "$fake"
        cat "$WORK/s8-$condition-fake.log"
    }
    ```

2. 2 つの条件で実行します。

    ```bash
    s8_case normal
    s8_case noevent
    ```

合否の判定は、2 つの条件のそれぞれで、次のすべてを満たすことです。

- `resumed` と `running` の表示が、`ActiveState=active`、`NRestarts=0` で、メイン PID が `started` の表示から変わらない。
- `stalled` の表示が `NRestarts=1` で、メイン PID が変わる。journal に `Watchdog timeout` が 1 回だけ記録される。
- `fakelogind` の記録で、`Inhibit` の要求が、`normal` では起動時に `sleep` と `shutdown` の 2 つ、`noevent` では `sleep` だけである。どちらも、休止の開始で `sleep` のロックが解放され、休止の終了で再び要求される。
- `normal` の journal に、休止の開始 (`on_event type=1`) と終了 (`on_event type=2`) が記録される。

### S9 実際の休止

実 logind と `systemctl suspend` を使い、期限より長く休止させます。`on_event` のあるサービス (`normal`) と、ないサービス (`noevent`) を同時に動かします。

> [!WARNING]
> この手順は OS を休止させます。ほかの作業に使っている機器では実施しないでください。リモートの接続は切れます。復帰は、画面のキー入力などで行います。

1. 登録して起動し、メイン PID と、取得したロックを記録します。

    ```bash
    since=$(date '+%F %T')
    for c in normal noevent; do
        sudo "$WORK/svcverify-$c" install
        sudo systemctl start "cplat-verify-$c"
        systemctl show -p Id,ActiveState,NRestarts,MainPID "cplat-verify-$c" | tee "$WORK/s9-$c-before.txt"
    done
    systemd-inhibit --list --no-pager
    ```

2. 休止させます。40 秒より長く待ってから、復帰させます。

    ```bash
    date '+%F %T'; sudo systemctl suspend
    ```

3. 復帰の後、40 秒待ってから、状態と休止の長さを確かめます。

    ```bash
    sleep 40
    for c in normal noevent; do
        cat "$WORK/s9-$c-before.txt"
        systemctl show -p Id,ActiveState,NRestarts,MainPID "cplat-verify-$c"
        sudo journalctl -u "cplat-verify-$c" --since "$since" --no-pager -o short-precise
    done
    sudo journalctl -k --since "$since" --no-pager -o short-precise | grep -E 'PM: suspend (entry|exit)'
    ```

4. 停止して、登録を解除します。

    ```bash
    for c in normal noevent; do
        sudo systemctl stop "cplat-verify-$c"
        sudo "$WORK/svcverify-$c" uninstall
    done
    ```

合否の判定は、次のとおりです。

- カーネルの記録または手元の時計で、休止が 40 秒より長い。
- 2 つのサービスの両方が `ActiveState=active`、`NRestarts=0` で、メイン PID が休止の前から変わらない。
- `normal` の journal に、休止の開始 (`on_event type=1`) と終了 (`on_event type=2`) が記録される。

## 後始末

確認が終わったら、作成したものを次の順に削除し、残留がないことを確かめます。ほかの項目の結果を再確認する場合は、削除の前に済ませます。

1. 専用のバスを終了し、テスト用の unit、ファイル、プロセスの残留を確かめます。

    ```bash
    kill -TERM "$(cat "$WORK/bus.pid")"
    systemctl list-unit-files 'cplat-verify-*' --no-pager
    systemctl list-units --all 'cplat-verify-*' --no-pager
    ls /etc/systemd/system | grep '^cplat-verify-'
    systemctl --failed --no-pager | grep 'cplat-verify-'
    ps -eo pid,user,args | grep -E 'svcverify|fakelogind|notifytool|dbus-daemon --config-file=|gdb ' | grep -v grep
    ```

    残った unit があれば `sudo systemctl stop <unit>` と `sudo systemctl reset-failed <unit>` で、登録が残っていれば該当する `svcverify-<条件> uninstall` で削除します。

2. 確認の間に `systemd-coredump` が保存した、確認用プログラムのコア ダンプのファイルを削除します。  
   `coredumpctl list` で実行ファイルが `$WORK/svcverify-<条件>` の記録を選び、`coredumpctl info` の `Storage:` に示されたファイルだけを削除します。ほかのプログラムのコア ダンプのファイルは削除しません。journal に残る `coredumpctl` の記録は消しません。  
   削除は、S7 の証跡 (`coredumpctl` の記録の有無と内容) を記録した後に行います。

    ```bash
    sudo coredumpctl list --no-pager | grep "$WORK/svcverify"
    sudo coredumpctl info <PID> --no-pager | grep -E 'Executable|Storage'
    sudo rm <Storage に示されたファイル>
    sudo ls /var/lib/systemd/coredump/ | grep 'svcverify'
    ```

3. 一時ディレクトリを削除します。

    ```bash
    cd /
    rm -rf "$WORK"
    ```

前の手順の一覧と `ps` が何も表示せず、`/var/lib/systemd/coredump/` に `svcverify` のコア ダンプのファイルがなく、`ls "$WORK"` が失敗すれば完了です。

## 結果の記録

確認済みの環境と、項目ごとの合否と観察した値を記録します。不合格の項目は、観察した値、原因、扱いを加えます。  
この環境は `DefaultLimitCORESoft=0` (soft の上限が 0) のため、S3 および S7 の `SIGABRT` ではコア ダンプが採取されず、`coredumpctl list` は `No coredumps found.` となります。このため、journal の `SIGABRT` による終了の記録を証跡とします。

Table: 確認済みの環境

| 項目 | 値 |
|---|---|
| OS | Oracle Linux Server 8.10 (カーネル `6.18.58.1-microsoft-standard-WSL2`) |
| systemd | 239 (`239-82.0.13.el8_10.19`)。PID 1 として動作。`DefaultTimeoutStopUSec=1min 30s`、`DefaultLimitCORE=infinity`、`DefaultLimitCORESoft=0` |
| WSL か実機か | WSL2 |
| OS (systemd 252) | Oracle Linux Server 9.9 (カーネル `5.14.0-741.37.1.el9_9.x86_64`)。SELinux は `Enforcing` |
| systemd (systemd 252) | 252 (`252-79.0.1.el9_9.1`)。PID 1 として動作。`DefaultTimeoutStopUSec=1min 30s`、`DefaultLimitCORE=infinity`、`DefaultLimitCORESoft=infinity` |
| WSL か実機か (systemd 252) | Hyper-V の仮想マシン |

Table: 確認の結果

| 項目 | 環境 | 合否 | 観察した値 |
|---|---|---|---|
| S1 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | 7 操作すべて期待どおり。`install` は `/etc/systemd/system/cplat-verify-normal.service` (`StartLimitIntervalSec=60`、`StartLimitBurst=5`、`Type=notify`、`ExecReload=/bin/kill -HUP $MAINPID`、`Restart=on-failure`、`RestartSec=5`、`WatchdogSec=30`、`OOMScoreAdjust=-1000`、`WantedBy=multi-user.target`、時間の値は単位なしの秒表記) を作成し、`is-enabled` は `enabled`。`start` で `active (running)`、`/proc/<PID>/oom_score_adj` は `-1000`。起動から 65 秒後も `active (running)`、`NRestarts=0`、メイン PID 不変。`reload` で `on_reload` が journal に記録されメイン PID 不変。`stop` で `inactive (dead)`、`Result=success`。`uninstall` で unit のファイルと symlink を削除し `list-unit-files` は 0 件 |
| S1 | Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252) | 合格 | 7 操作すべて期待どおり。unit の内容は、OL8 の値に `ManagedOOMPreference=omit` が加わる。`is-enabled` は `enabled`、`/proc/<PID>/oom_score_adj` は `-1000`。起動から 65 秒後も `active (running)`、`NRestarts=0`、メイン PID 不変。`reload` で `on_reload` が記録されメイン PID 不変。`stop` で `inactive (dead)`、`Result=success`。`uninstall` で unit のファイルと symlink を削除し `list-unit-files` は 0 件。SELinux は `Enforcing` で、`/var/tmp` の実行ファイルのラベルを `bin_t` に変えて起動できた |
| S2 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | 起動 (`Starting`) は約 5.2 秒間隔で 5 回。最初の起動から約 26.1 秒で journal に `Start request repeated too quickly.` が記録されて停止し、`ActiveState=failed`、`Result=exit-code`、`NRestarts=5`。止まった状態での `systemctl start` は終了コード 1 で拒否され、起動の記録は増えない (journal に `Start request repeated too quickly.` が再び記録される)。`reset-failed` の後の `systemctl start` は受け付けられ、起動の記録が 6 回に増える (同じ条件で失敗) |
| S2 | Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252) | 合格 | 起動 (`Starting`) は約 5.2 秒間隔で 5 回。最初の起動から約 26.0 秒で journal に `Start request repeated too quickly.` が記録されて停止し、`ActiveState=failed`、`Result=exit-code`、`NRestarts=5`。止まった状態での `systemctl start` は終了コード 1 で拒否された。`reset-failed` の後の `systemctl start` は受け付けられ、起動の記録が増える (同じ条件で失敗) |
| S3 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | 起動の失敗: `READY=1` の前に `Main process exited, code=exited, status=10/n/a` と `Failed with result 'exit-code'.` を記録。watchdog の途絶: `READY=1` から 30.01 秒で `Watchdog timeout (limit 30s)!`、`SIGABRT` (`code=killed, status=6/ABRT`)、`Result=watchdog`。5 秒後に再起動し `NRestarts=1`、メイン PID が変化。`DefaultLimitCORESoft=0` のためコア ダンプは採取されず (`coredumpctl list` は `No coredumps found.`)、journal の `SIGABRT` の終了の記録を証跡にした。`ExecReload=` なしのリロード: `grep -c '^ExecReload='` は `0`、`systemctl reload` は終了コード 3 で拒否され、`active (running)`、メイン PID 不変 |
| S4 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | 一時 unit の条件は `Type=notify`、`WatchdogSec=10s`。4 通り (`READY=1`、`RELOADING=1`、`WATCHDOG=1` 14 回、通知なし) のすべてで、`STOPPING=1` の後に `deactivating (stop-sigterm)` へ移り、後続の通知で状態は変わらず journal にも通知の記録は出ない。`WATCHDOG=1` なしで 44 秒経過しても watchdog の期限切れは起きず、プロセス終了で `inactive (dead)`、`Result=success` |
| S5 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | (1) 偽の logind (`noreply`): 起動時の同期 `Inhibit` 2 回が各約 10.0 秒で期限切れとなり約 20.1 秒で `on_start` へ進行。運転中の `PrepareForSleep(false)` 後の非同期 `Inhibit` は 10.20 秒後に `org.freedesktop.DBus.Error.NoReply` をトレースに記録。(2) 偽の logind (`noreply`): `PrepareForSleep(false)` の 3.0 秒後に `PrepareForSleep(true)` で取り消し、10 秒経過後も応答エラーや fd 保存の記録は増えない。(3) 実 logind: `systemd-inhibit --list` に `sleep` と `shutdown` の `delay` ロック 2 件が表示され、リロード時の `/proc/self/fd` に `/run/systemd/inhibit/<番号>.ref` が番号 3 以上 (fd 10、11) で 2 つ残存。停止後に一覧から消滅。(4) 偽の logind (`fd`)、シグナルの模擬: `PrepareForSleep(true)` と `PrepareForShutdown(true)` で各 fd が解放され、`PrepareForSleep(false)` と `PrepareForShutdown(false)` で各 `Inhibit` が再実行された |
| S6 | Oracle Linux 8.10 (WSL2、systemd 239、systemd 外のプロセス) | 合格 | 受信の待ち行列を 513 件で満たした状態で確認。リロード (`SIGHUP`): イベント監視スレッドが `sendmsg` (`RELOADING=1` の送信) でブロックし、120 秒を超えて待ち続ける (`on_reload` 未呼び出し)。受信再開から約 0.001 秒後に `on_reload` と `RELOADING=1`・`READY=1` の受信を確認。停止 (`SIGTERM`): メイン スレッドが `sendmsg` (`STOPPING=1` の送信) でブロックし、120 秒を超えて待ち続ける。受信再開から約 0.004 秒後に `STOPPING=1` の受信、`on_stop`、プロセス終了を確認 |
| S7 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | `hangreload`: `on_reload` の呼び出しの後、停止の要求から 30.08 秒で `systemctl stop` が戻った。`イベント監視スレッドが 30000 [ms] 以内に終了しないため` のトレースと、`SIGABRT` による終了 (`code=killed, status=6/ABRT`) を記録し、`Result=signal`。`hangstop`: `on_stop` の呼び出しの後、停止の要求から 90.07 秒で `systemctl stop` が戻った。`State 'stop-sigterm' timed out. Killing.` と、`SIGKILL` による終了 (`code=killed, status=9/KILL`) を記録し、`Result=timeout`。どちらも watchdog の期限切れは起きない。`DefaultLimitCORESoft=0` のためコア ダンプは採取されず (`coredumpctl list` は `No coredumps found.`)、journal の終了の記録を証跡にした |
| S8 | Oracle Linux 8.10 (WSL2、systemd 239) | 合格 | `normal` と `noevent` の両方で、休止の開始の通知の後にプロセスを 40 秒止めても終了されず、復帰の後の 40 秒も `active (running)`、`NRestarts=0`、メイン PID 不変。通知をせずに止めると、`Watchdog timeout (limit 30s)!` が 1 回記録され、`SIGABRT` で終了し、約 5 秒後に再起動して `NRestarts=1`。起動時の `Inhibit` は、`normal` が `sleep` と `shutdown` の 2 つ、`noevent` が `sleep` だけ。休止の開始で `sleep` のロックが解放され、終了で再び要求された。`normal` の journal に `on_event type=1` と `type=2` を記録 |
| S9 | Oracle Linux 9.9 (Hyper-V の仮想マシン、systemd 252) | 合格 | 休止の方式は `s2idle` (この環境で使える唯一の方式)。カーネルの記録で、20:36:41.4 の `PM: suspend entry (s2idle)` から 20:38:20.7 の `PM: suspend exit` まで 99.2 秒休止した (watchdog の期限は 30 秒)。画面のキー入力で復帰し、復帰から約 44 秒の時点で、`normal` と `noevent` の両方が `ActiveState=active`、`NRestarts=0`、メイン PID 不変。`normal` の journal に `on_event type=1` と `type=2` を記録。復帰の後に、休止のロックが再び取得されていることを `systemd-inhibit --list` で確認 |

## 付録 確認用プログラムのソース

次のソースを、それぞれのファイル名で保存します。`svcverify` の出力は ASCII だけで、`cplat` の公開 API と、`/proc/self/fd` の一覧と時刻の取得に使う POSIX の関数だけを使います。

### svcverify.c

```c
/*
 * svcverify.c: cplat のサービス基盤を systemd で確認するためのサービス。
 * 実行ファイルの名前 (svcverify-<条件>) で条件を選び、install、uninstall、run を実行する。
 * 自身の出力は、文字コードの差を避けるため ASCII だけにし、行頭に UNIX 時刻 (秒、ミリ秒まで) を付ける。
 */
#include <dirent.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <cplat/base/result.h>
#include <cplat/clock/timespan.h>
#include <cplat/service/service.h>
#include <cplat/sync/sync.h>
#include <cplat/trace/tracer.h>

#define FAILSTART_EXIT_CODE 10
#define STALL_SLEEP_SECONDS 1
#define HANG_RELOAD_SECONDS 100
#define FD_TARGET_SIZE      256
#define LOG_LINE_SIZE       1024

typedef enum condition
{
    CONDITION_NORMAL,
    CONDITION_FAILSTART,
    CONDITION_STALL,
    CONDITION_NORELOAD,
    CONDITION_NOEVENT,
    CONDITION_HANGRELOAD,
    CONDITION_HANGSTOP
} condition;

static int select_condition(const char *argv0, condition *cond_out, const char **name_out);
static int run_command(const char *command, cplat_service_definition *def);
static int on_start(void *user_data);
static int on_run(void *user_data);
static int on_stop(void *user_data);
static void on_event(const cplat_service_event_info *info, void *user_data);
static void on_reload(void *user_data);
static void list_own_fds(void);
static cplat_tracer *open_tracer(const char *name);
static void close_tracer(cplat_tracer **tracer);
static void log_line(const char *format, ...);

static condition s_condition = CONDITION_NORMAL;

int main(int argc, char *argv[])
{
    cplat_service_definition def;
    cplat_tracer *tracer;
    const char *name = NULL;
    int rc;

    if ((argc != 2) || (select_condition(argv[0], &s_condition, &name) != 0))
    {
        (void)fprintf(stderr, "usage: svcverify-<normal|failstart|stall|noreload|noevent|hangreload|hangstop> "
                              "<install|uninstall|run>\n");
        return EXIT_FAILURE;
    }

    if (strcmp(argv[1], "run") == 0)
    {
        /* スレッドとトレースを作る前の、単一スレッドの段階で呼ぶ。 */
        if (cplat_service_prepare_run() != CPLAT_OK)
        {
            log_line("cplat_service_prepare_run failed");
            return EXIT_FAILURE;
        }
    }

    tracer = open_tracer(name);

    memset(&def, 0, sizeof(def));
    def.name = name;
    def.display_name = name;
    def.description = "cplat systemd live verification";
    def.on_start = on_start;
    def.on_run = on_run;
    def.on_stop = on_stop;
    def.on_event = (s_condition == CONDITION_NOEVENT) ? NULL : on_event;
    def.on_reload = (s_condition == CONDITION_NORELOAD) ? NULL : on_reload;
    def.tracer = tracer;

    rc = run_command(argv[1], &def);

    close_tracer(&tracer);

    return rc;
}

static int select_condition(const char *argv0, condition *cond_out, const char **name_out)
{
    const char *base = strrchr(argv0, '/');

    base = (base != NULL) ? (base + 1) : argv0;

    if (strcmp(base, "svcverify-normal") == 0)
    {
        *cond_out = CONDITION_NORMAL;
        *name_out = "cplat-verify-normal";
    }
    else if (strcmp(base, "svcverify-failstart") == 0)
    {
        *cond_out = CONDITION_FAILSTART;
        *name_out = "cplat-verify-failstart";
    }
    else if (strcmp(base, "svcverify-stall") == 0)
    {
        *cond_out = CONDITION_STALL;
        *name_out = "cplat-verify-stall";
    }
    else if (strcmp(base, "svcverify-noreload") == 0)
    {
        *cond_out = CONDITION_NORELOAD;
        *name_out = "cplat-verify-noreload";
    }
    else if (strcmp(base, "svcverify-noevent") == 0)
    {
        *cond_out = CONDITION_NOEVENT;
        *name_out = "cplat-verify-noevent";
    }
    else if (strcmp(base, "svcverify-hangreload") == 0)
    {
        *cond_out = CONDITION_HANGRELOAD;
        *name_out = "cplat-verify-hangreload";
    }
    else if (strcmp(base, "svcverify-hangstop") == 0)
    {
        *cond_out = CONDITION_HANGSTOP;
        *name_out = "cplat-verify-hangstop";
    }
    else
    {
        return -1;
    }

    return 0;
}

static int run_command(const char *command, cplat_service_definition *def)
{
    int exit_code = EXIT_FAILURE;
    int result;

    if (strcmp(command, "install") == 0)
    {
        result = cplat_service_install(def, NULL);
        log_line("install %s: result=%d", def->name, result);
        return (result == CPLAT_OK) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(command, "uninstall") == 0)
    {
        result = cplat_service_uninstall(def);
        log_line("uninstall %s: result=%d", def->name, result);
        return (result == CPLAT_OK) ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    if (strcmp(command, "run") == 0)
    {
        result = cplat_service_run(def, &exit_code);
        log_line("run %s: result=%d exit_code=%d", def->name, result, exit_code);
        return (result == CPLAT_OK) ? exit_code : EXIT_FAILURE;
    }

    log_line("unknown command '%s'", command);

    return EXIT_FAILURE;
}

static int on_start(void *user_data)
{
    (void)user_data;

    log_line("on_start pid=%ld", (long)getpid());

    if (s_condition == CONDITION_FAILSTART)
    {
        log_line("on_start returns %d (failure)", FAILSTART_EXIT_CODE);
        return FAILSTART_EXIT_CODE;
    }

    return 0;
}

static int on_run(void *user_data)
{
    cplat_timespan interval;
    int result;

    (void)user_data;

    if (s_condition == CONDITION_STALL)
    {
        log_line("on_run stalls without cplat_service_wait_for_stop()");

        if (cplat_timespan_from_seconds(STALL_SLEEP_SECONDS, &interval) != CPLAT_OK)
        {
            return EXIT_FAILURE;
        }

        while (cplat_service_stop_requested() == 0)
        {
            (void)cplat_sleep(interval);
        }

        log_line("on_run returns (stall)");
        return 0;
    }

    log_line("on_run waits for stop");
    result = cplat_service_wait_for_stop(cplat_timespan_infinity());
    log_line("on_run returns (wait_for_stop result=%d)", result);

    return 0;
}

static int on_stop(void *user_data)
{
    (void)user_data;

    log_line("on_stop");

    if (s_condition == CONDITION_HANGSTOP)
    {
        log_line("on_stop hangs");

        for (;;)
        {
            (void)sleep(1);
        }
    }

    return 0;
}

static void on_event(const cplat_service_event_info *info, void *user_data)
{
    (void)user_data;

    log_line("on_event type=%d session=%s", (int)info->type, info->session_id.text);
}

static void on_reload(void *user_data)
{
    (void)user_data;

    log_line("on_reload");
    list_own_fds();

    if (s_condition == CONDITION_HANGRELOAD)
    {
        cplat_timespan hang_time;

        log_line("on_reload hangs for %d s", HANG_RELOAD_SECONDS);

        if (cplat_timespan_from_seconds(HANG_RELOAD_SECONDS, &hang_time) == CPLAT_OK)
        {
            (void)cplat_sleep(hang_time);
        }

        log_line("on_reload returns");
    }
}

static void list_own_fds(void)
{
    char target[FD_TARGET_SIZE];
    struct dirent *entry;
    ssize_t length;
    DIR *dir;

    dir = opendir("/proc/self/fd");
    if (dir == NULL)
    {
        log_line("cannot open /proc/self/fd");
        return;
    }

    while ((entry = readdir(dir)) != NULL)
    {
        if (entry->d_name[0] == '.')
        {
            continue;
        }

        length = readlinkat(dirfd(dir), entry->d_name, target, sizeof(target) - 1U);
        if (length < 0)
        {
            continue;
        }

        target[length] = '\0';
        log_line("fd %s -> %s", entry->d_name, target);
    }

    (void)closedir(dir);
}

static cplat_tracer *open_tracer(const char *name)
{
    cplat_tracer *tracer;

    tracer = cplat_tracer_create(CPLAT_TRACER_CONCURRENCY_TRACER_MANAGED);
    if (tracer == NULL)
    {
        return NULL;
    }

    (void)cplat_tracer_set_name(tracer, name, 0);
    (void)cplat_tracer_set_stderr_level(tracer, CPLAT_TRACE_LEVEL_VERBOSE);

    if (cplat_tracer_start(tracer) != CPLAT_OK)
    {
        cplat_tracer_dispose(&tracer);
        return NULL;
    }

    return tracer;
}

static void close_tracer(cplat_tracer **tracer)
{
    if (*tracer != NULL)
    {
        (void)cplat_tracer_stop(*tracer);
        cplat_tracer_dispose(tracer);
    }
}

static void log_line(const char *format, ...)
{
    char line[LOG_LINE_SIZE];
    struct timespec ts;
    va_list args;
    int prefix;

    (void)clock_gettime(CLOCK_REALTIME, &ts);
    prefix = snprintf(line, sizeof(line), "[%ld.%03ld] svcverify: ", (long)ts.tv_sec, (long)(ts.tv_nsec / 1000000L));
    if ((prefix < 0) || ((size_t)prefix >= sizeof(line)))
    {
        return;
    }

    va_start(args, format);
    (void)vsnprintf(&line[prefix], sizeof(line) - (size_t)prefix, format, args);
    va_end(args);

    /* 1 行を 1 回の書き込みで出し、ほかのスレッドのトレースと混ざらないようにする。 */
    (void)fprintf(stderr, "%s\n", line);
}
```

### fakelogind.c

```c
/*
 * fakelogind.c: 専用のバスで org.freedesktop.login1 の名前を取得する、偽の logind。
 *
 *   fakelogind <noreply|fd>
 *       DBUS_SYSTEM_BUS_ADDRESS が指すバスへ接続する。
 *       noreply: Inhibit に応答しない (要求を保持したまま返さない)。
 *       fd:      Inhibit に、パイプの書き込み側の fd を返す。読み込み側で解放 (EOF) を検出する。
 *
 * シグナルで、Manager のシグナルを送る。
 *   SIGUSR1: PrepareForSleep(true)       SIGUSR2:    PrepareForSleep(false)
 *   SIGRTMIN: PrepareForShutdown(true)   SIGRTMIN+1: PrepareForShutdown(false)
 *   SIGTERM、SIGINT: 終了
 *
 * 出力は ASCII だけにし、行頭に UNIX 時刻 (秒、ミリ秒まで) を付ける。
 */
#define _GNU_SOURCE /* pipe2 */

#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <time.h>
#include <unistd.h>

#include <systemd/sd-bus.h>
#include <systemd/sd-event.h>

#define LOGIND_NAME      "org.freedesktop.login1"
#define LOGIND_PATH      "/org/freedesktop/login1"
#define LOGIND_INTERFACE "org.freedesktop.login1.Manager"
#define MAX_HELD         64

typedef struct lock_watch
{
    int number;
    char what[32];
} lock_watch;

static int setup(sd_event *event, sd_bus *bus);
static int on_inhibit(sd_bus_message *m, void *userdata, sd_bus_error *ret_error);
static int on_lock_released(sd_event_source *source, int fd, uint32_t revents, void *userdata);
static int on_signal(sd_event_source *source, const struct signalfd_siginfo *info, void *userdata);
static void emit(const char *member, int value);
static double now_seconds(void);

static const sd_bus_vtable s_vtable[] = {
    SD_BUS_VTABLE_START(0), SD_BUS_METHOD("Inhibit", "ssss", "h", on_inhibit, SD_BUS_VTABLE_UNPRIVILEGED),
    SD_BUS_SIGNAL("PrepareForSleep", "b", 0), SD_BUS_SIGNAL("PrepareForShutdown", "b", 0), SD_BUS_VTABLE_END};

static sd_bus *s_bus = NULL;
static int s_reply_fd = 0;
static int s_inhibit_count = 0;
static sd_bus_message *s_held[MAX_HELD];
static int s_held_count = 0;

int main(int argc, char *argv[])
{
    sd_event *event = NULL;
    int rc;
    int index;

    if ((argc != 2) || ((strcmp(argv[1], "noreply") != 0) && (strcmp(argv[1], "fd") != 0)))
    {
        (void)fprintf(stderr, "usage: fakelogind <noreply|fd>\n");
        return EXIT_FAILURE;
    }

    s_reply_fd = (strcmp(argv[1], "fd") == 0) ? 1 : 0;

    rc = sd_event_default(&event);
    if (rc >= 0)
    {
        rc = sd_bus_open_system(&s_bus);
    }

    if (rc >= 0)
    {
        rc = setup(event, s_bus);
    }

    if (rc < 0)
    {
        (void)fprintf(stderr, "fakelogind: setup failed: %s\n", strerror(-rc));
        return EXIT_FAILURE;
    }

    (void)fprintf(stderr, "[%.3f] fakelogind: owns %s (mode=%s)\n", now_seconds(), LOGIND_NAME, argv[1]);

    rc = sd_event_loop(event);

    for (index = 0; index < s_held_count; index++)
    {
        (void)sd_bus_message_unref(s_held[index]);
    }

    (void)fprintf(stderr, "[%.3f] fakelogind: exit (%d)\n", now_seconds(), rc);
    sd_bus_flush_close_unref(s_bus);
    (void)sd_event_unref(event);

    return (rc < 0) ? EXIT_FAILURE : EXIT_SUCCESS;
}

static int setup(sd_event *event, sd_bus *bus)
{
    static const int signals[] = {SIGUSR1, SIGUSR2, 0, 0, SIGTERM, SIGINT};
    sigset_t set;
    int sigs[6];
    size_t index;
    int rc;

    memcpy(sigs, signals, sizeof(sigs));
    sigs[2] = SIGRTMIN;
    sigs[3] = SIGRTMIN + 1;

    (void)sigemptyset(&set);

    for (index = 0; index < (sizeof(sigs) / sizeof(sigs[0])); index++)
    {
        (void)sigaddset(&set, sigs[index]);
    }

    if (sigprocmask(SIG_BLOCK, &set, NULL) != 0)
    {
        return -1;
    }

    for (index = 0; index < (sizeof(sigs) / sizeof(sigs[0])); index++)
    {
        rc = sd_event_add_signal(event, NULL, sigs[index], on_signal, NULL);
        if (rc < 0)
        {
            return rc;
        }
    }

    rc = sd_bus_add_object_vtable(bus, NULL, LOGIND_PATH, LOGIND_INTERFACE, s_vtable, NULL);
    if (rc >= 0)
    {
        rc = sd_bus_request_name(bus, LOGIND_NAME, 0);
    }

    if (rc >= 0)
    {
        rc = sd_bus_attach_event(bus, event, SD_EVENT_PRIORITY_NORMAL);
    }

    return rc;
}

static int on_inhibit(sd_bus_message *m, void *userdata, sd_bus_error *ret_error)
{
    const char *what = "";
    const char *who = "";
    const char *why = "";
    const char *mode = "";
    lock_watch *watch;
    int pipe_fds[2];
    int number;
    int rc;

    (void)userdata;
    (void)ret_error;

    rc = sd_bus_message_read(m, "ssss", &what, &who, &why, &mode);
    if (rc < 0)
    {
        return rc;
    }

    number = ++s_inhibit_count;
    (void)fprintf(stderr, "[%.3f] fakelogind: Inhibit #%d what=%s who=%s mode=%s sender=%s\n", now_seconds(), number,
                  what, who, mode, sd_bus_message_get_sender(m));

    if (s_reply_fd == 0)
    {
        if (s_held_count < MAX_HELD)
        {
            s_held[s_held_count++] = sd_bus_message_ref(m);
        }

        (void)fprintf(stderr, "[%.3f] fakelogind: Inhibit #%d is held without reply\n", now_seconds(), number);
        return 1;
    }

    if (pipe2(pipe_fds, O_CLOEXEC) != 0)
    {
        return -1;
    }

    watch = calloc(1, sizeof(*watch));
    if (watch == NULL)
    {
        (void)close(pipe_fds[0]);
        (void)close(pipe_fds[1]);
        return -1;
    }

    watch->number = number;
    (void)snprintf(watch->what, sizeof(watch->what), "%s", what);

    rc = sd_bus_reply_method_return(m, "h", pipe_fds[1]);
    (void)close(pipe_fds[1]);

    if (rc >= 0)
    {
        rc = sd_event_add_io(sd_bus_get_event(s_bus), NULL, pipe_fds[0], EPOLLIN, on_lock_released, watch);
    }

    if (rc < 0)
    {
        (void)close(pipe_fds[0]);
        free(watch);
        return rc;
    }

    (void)fprintf(stderr, "[%.3f] fakelogind: Inhibit #%d replied with a pipe fd\n", now_seconds(), number);

    return 1;
}

static int on_lock_released(sd_event_source *source, int fd, uint32_t revents, void *userdata)
{
    lock_watch *watch = (lock_watch *)userdata;

    (void)revents;

    (void)fprintf(stderr, "[%.3f] fakelogind: lock #%d (%s) released by the client\n", now_seconds(), watch->number,
                  watch->what);
    (void)sd_event_source_set_enabled(source, SD_EVENT_OFF);
    (void)sd_event_source_unref(source);
    (void)close(fd);
    free(watch);

    return 0;
}

static int on_signal(sd_event_source *source, const struct signalfd_siginfo *info, void *userdata)
{
    int signo = (int)info->ssi_signo;

    (void)userdata;

    if (signo == SIGUSR1)
    {
        emit("PrepareForSleep", 1);
    }
    else if (signo == SIGUSR2)
    {
        emit("PrepareForSleep", 0);
    }
    else if (signo == SIGRTMIN)
    {
        emit("PrepareForShutdown", 1);
    }
    else if (signo == (SIGRTMIN + 1))
    {
        emit("PrepareForShutdown", 0);
    }
    else
    {
        (void)sd_event_exit(sd_event_source_get_event(source), 0);
    }

    return 0;
}

static void emit(const char *member, int value)
{
    int rc;

    rc = sd_bus_emit_signal(s_bus, LOGIND_PATH, LOGIND_INTERFACE, member, "b", value);
    (void)fprintf(stderr, "[%.3f] fakelogind: emit %s(%s) rc=%d\n", now_seconds(), member,
                  (value != 0) ? "true" : "false", rc);
}

static double now_seconds(void)
{
    struct timespec ts;

    (void)clock_gettime(CLOCK_REALTIME, &ts);

    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}
```

### notifytool.c

```c
/*
 * notifytool.c: サービス基盤を通さずに sd_notify() を呼ぶ、確認用のプログラム。
 *
 *   notifytool notify <項目>...
 *       項目を順に処理する。"+秒" はその秒数だけ待ち、それ以外は sd_notify() で送る。
 *   notifytool clog <ソケットのパス>
 *       Unix データグラム ソケットを作り、受信して表示する。
 *       SIGUSR1 で受信を止めて受信の待ち行列を満たし、SIGUSR2 で受信を再開する。
 *       SIGTERM または SIGINT で終了する。
 *
 * 出力は ASCII だけにし、行頭に UNIX 時刻 (秒、ミリ秒まで) を付ける。
 */
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/signalfd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#include <systemd/sd-daemon.h>

#define RECV_BUFFER_SIZE 4096
#define FILL_PAYLOAD     "X-NOTIFYTOOL-FILL=1"

static int run_notify(int count, char *items[]);
static int run_clog(const char *path);
static int open_bound_socket(const char *path, struct sockaddr_un *addr_out);
static int open_signal_fd(void);
static long fill_queue(const struct sockaddr_un *addr);
static void drain_queue(int sock);
static void log_line(const char *format, const char *text, long value);
static double now_seconds(void);

int main(int argc, char *argv[])
{
    if ((argc >= 3) && (strcmp(argv[1], "notify") == 0))
    {
        return run_notify(argc - 2, &argv[2]);
    }

    if ((argc == 3) && (strcmp(argv[1], "clog") == 0))
    {
        return run_clog(argv[2]);
    }

    (void)fprintf(stderr, "usage: notifytool notify <MESSAGE|+SECONDS>...\n"
                          "       notifytool clog <SOCKET_PATH>\n");

    return EXIT_FAILURE;
}

static int run_notify(int count, char *items[])
{
    int index;
    int result;

    for (index = 0; index < count; index++)
    {
        if (items[index][0] == '+')
        {
            log_line("sleep %s", &items[index][1], 0);
            (void)sleep((unsigned int)strtoul(&items[index][1], NULL, 10));
            continue;
        }

        result = sd_notify(0, items[index]);
        log_line("sd_notify(%s) = %ld", items[index], (long)result);
    }

    log_line("%s", "done", 0);

    return EXIT_SUCCESS;
}

static int run_clog(const char *path)
{
    struct sockaddr_un addr;
    struct signalfd_siginfo info;
    struct pollfd fds[2];
    int receiving = 1;
    int sock;
    int sfd;
    int finished = 0;

    sfd = open_signal_fd();
    sock = open_bound_socket(path, &addr);
    if ((sfd < 0) || (sock < 0))
    {
        return EXIT_FAILURE;
    }

    log_line("listening on %s (receiving)", path, 0);

    while (finished == 0)
    {
        fds[0].fd = sfd;
        fds[0].events = POLLIN;
        fds[1].fd = sock;
        fds[1].events = (receiving != 0) ? POLLIN : 0;

        if (poll(fds, 2, -1) < 0)
        {
            if (errno == EINTR)
            {
                continue;
            }

            break;
        }

        if ((fds[0].revents & POLLIN) != 0)
        {
            if (read(sfd, &info, sizeof(info)) != (ssize_t)sizeof(info))
            {
                continue;
            }

            if (info.ssi_signo == (uint32_t)SIGUSR1)
            {
                receiving = 0;
                log_line("%s: stop receiving and fill the queue", "SIGUSR1", 0);
                log_line("%s: queued %ld datagrams until EAGAIN", "fill", fill_queue(&addr));
            }
            else if (info.ssi_signo == (uint32_t)SIGUSR2)
            {
                receiving = 1;
                log_line("%s: resume receiving", "SIGUSR2", 0);
            }
            else
            {
                finished = 1;
            }
        }

        if ((receiving != 0) && ((fds[1].revents & POLLIN) != 0))
        {
            drain_queue(sock);
        }
    }

    (void)close(sock);
    (void)unlink(path);
    log_line("%s", "exit", 0);

    return EXIT_SUCCESS;
}

static int open_bound_socket(const char *path, struct sockaddr_un *addr_out)
{
    int sock;

    memset(addr_out, 0, sizeof(*addr_out));
    addr_out->sun_family = AF_UNIX;

    if (strlen(path) >= sizeof(addr_out->sun_path))
    {
        (void)fprintf(stderr, "notifytool: socket path too long\n");
        return -1;
    }

    (void)strcpy(addr_out->sun_path, path);
    (void)unlink(path);

    sock = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (sock < 0)
    {
        perror("notifytool: socket");
        return -1;
    }

    if (bind(sock, (const struct sockaddr *)addr_out, sizeof(*addr_out)) != 0)
    {
        perror("notifytool: bind");
        (void)close(sock);
        return -1;
    }

    return sock;
}

static int open_signal_fd(void)
{
    sigset_t set;
    int sfd;

    (void)sigemptyset(&set);
    (void)sigaddset(&set, SIGUSR1);
    (void)sigaddset(&set, SIGUSR2);
    (void)sigaddset(&set, SIGTERM);
    (void)sigaddset(&set, SIGINT);

    if (sigprocmask(SIG_BLOCK, &set, NULL) != 0)
    {
        perror("notifytool: sigprocmask");
        return -1;
    }

    sfd = signalfd(-1, &set, SFD_CLOEXEC);
    if (sfd < 0)
    {
        perror("notifytool: signalfd");
    }

    return sfd;
}

static long fill_queue(const struct sockaddr_un *addr)
{
    long total = 0;
    long count;
    int sender;

    /*
     * 1 つの送信側のソケットは、自身の送信バッファーが尽きた時点で EAGAIN になる。
     * 受信の待ち行列 (net.unix.max_dgram_qlen) を満たすため、新しい送信側のソケットで
     * 1 件も送れなくなるまで、送信側のソケットを替えて送り続ける。
     */
    do
    {
        sender = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
        if (sender < 0)
        {
            perror("notifytool: socket (sender)");
            return -1;
        }

        count = 0;

        while (sendto(sender, FILL_PAYLOAD, strlen(FILL_PAYLOAD), MSG_NOSIGNAL, (const struct sockaddr *)addr,
                      sizeof(*addr)) >= 0)
        {
            count++;
        }

        if ((errno != EAGAIN) && (errno != EWOULDBLOCK))
        {
            perror("notifytool: sendto");
            count = 0;
        }

        (void)close(sender);
        total += count;
    } while (count > 0);

    return total;
}

static void drain_queue(int sock)
{
    char buffer[RECV_BUFFER_SIZE];
    long fill_count = 0;
    ssize_t length;

    while ((length = recv(sock, buffer, sizeof(buffer) - 1U, 0)) >= 0)
    {
        buffer[length] = '\0';

        if (strcmp(buffer, FILL_PAYLOAD) == 0)
        {
            fill_count++;
            continue;
        }

        log_line("received: %s", buffer, 0);
    }

    if (fill_count > 0)
    {
        log_line("%s: discarded %ld fill datagrams", "drain", fill_count);
    }
}

static void log_line(const char *format, const char *text, long value)
{
    char message[RECV_BUFFER_SIZE + 64];

    if (strstr(format, "%ld") != NULL)
    {
        (void)snprintf(message, sizeof(message), format, text, value);
    }
    else
    {
        (void)snprintf(message, sizeof(message), format, text);
    }

    (void)fprintf(stderr, "[%.3f] notifytool: %s\n", now_seconds(), message);
}

static double now_seconds(void)
{
    struct timespec ts;

    (void)clock_gettime(CLOCK_REALTIME, &ts);

    return (double)ts.tv_sec + ((double)ts.tv_nsec / 1e9);
}
```
