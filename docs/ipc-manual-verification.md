# プロセス間通信の実機検証手順

本書は、Linux (WSL) 環境では直接実行できない Windows/MSVC での `libcplat_ipc` のビルド・自動テスト・接続相手の確認・性能の計測結果、および異なるユーザーの間の通信 (`CPLAT_IPC_SCOPE_SYSTEM`) を実機で確認する手順をまとめます。

## Windows/MSVC でのビルドと自動テスト

### 前提環境

- Windows 10 (1803 以降) または Windows 11
- Visual Studio 2022 (MSVC ツールセット) および `nmake` / GNU `make` (ワークスペース標準のビルド環境)
- リポジトリ ルートの `.vscode/.env.windows` に定義された環境変数 (`MAKEFW_HOME`、`TESTFW_HOME`、`DOXYFW_HOME`、`DOCSFW_HOME`、`PATH` 等) が読み込まれていること

### ビルド手順

1. リポジトリ ルートでワークスペース環境変数の同期状態を確認します。

```powershell
bash framework/makefw/bin/sync_c_cpp_properties.sh --check
```

2. `app/cplat` へ移動してビルドします。

```powershell
cd app/cplat
make
```

3. ビルド後、`app/cplat/prod/lib/libcplat_ipc.dll` が生成され、対象範囲に内容のある `.warn` ファイルが存在しないことを確認します。

```powershell
Get-ChildItem -Recurse -Filter *.warn | Where-Object { $_.Length -gt 0 }
```

### 自動テスト実行

`app/cplat` 配下の `cplat_ipc` の単体テストと結合テストのディレクトリで `make test` を実行します。

```powershell
cd app/cplat/test/src/libcplat_ipcTest
make test
cd ../integration/ipc/ipcIntegrationTest
make test
```

- `ipcIntegrationTest` (`test/src/integration/ipc/ipcIntegrationTest`) は、単発接続、持続接続、並行接続、期限切れ、アイドル切断と再接続、二重起動の排他を、各 OS の通信方式で実行します。Windows では、`custom_dir` の区切り文字だけが異なるサーバーとクライアントが、同じ宛先で通信できること (`CustomDirSeparatorsReachSameServer`) も確かめます。アイドル切断の繰り返し (`RepeatedIdleDisconnectsAreSafe`) は、名前付きパイプで取り消した入出力の完了を待ってから接続を解放することを確かめます。要求の途中でアイドル切断と重なると、要求は `CPLAT_ERR_EOF` で失敗することがあります。このテストは、同じハンドルで送る新しい要求が 1 回で成功すれば合格とし、新しい要求の失敗と、`CPLAT_ERR_EOF` 以外の失敗は不合格とします。
- `ipcEndpointTest` (`test/src/libcplat_ipcTest/ipcEndpointTest`) は、`ipc_endpoint.c` を対象に、論理エンドポイントの引数検査と物理アドレス解決 (Linux の抽象名とソケット ファイルのパス、Windows のパイプ名)、名前の長さの境界、`mock_cplat` による `cplat_snprintf` と `cplat_account_*` の失敗注入、OS ごとのトランスポート操作の取得、および接続相手の共通の判定 (同一ユーザー空間では同じユーザーだけを許可し、共通サービス空間ではサーバーのユーザーを期待するユーザーと比べ、ユーザーを取得できない場合は拒否すること) を確かめます。
- `ipcTransportUnixLinuxTest` (Linux) と `ipcTransportPipeTest` (Windows) は、トランスポートのソースを testfw の OS API の mock と合わせてビルドし、失敗と遅延を注入します。Windows では、期限を過ぎた受信が入出力を取り消し、完了を待ってから戻ること (`TimedOutReadWaitsForCancelledIoBeforeReturning`) と、受け付けに失敗したパイプを、次のパイプを作った後に閉じて、宛先の名前を保つこと (`AcceptFailureKeepsNameUntilNextPipeIsCreated`) を確かめます。Linux の `ipcTransportUnixLinuxSystemTest` は、共通サービス空間のディレクトリの所有者と権限の確認、ロック、ソケット ファイルの権限の設定と、それぞれの失敗のときに資源を残さないことを確かめます。
- `ipcTransportPipeTest` の `ipcTransportPipeProtectionTest` は、名前付きパイプの保護を直接確かめます。DACL が作成ユーザー、LocalSystem、Administrators の 3 つと、共通サービス空間で許可したグループまたは全ユーザーだけを許可することと、すべてのインスタンスを、リモートからの接続を拒否する `cplat_named_pipe_create` だけで作ることです。`ipcTransportPipeTest` は、最初のインスタンスの作成が返す `CPLAT_ERR_BUSY` を、二重起動の結果としてそのまま返すこと、受け付けた側が最初の 1 バイトを受け取るまで相手を問い合わせないこと、リアクターの破棄の前に、取り消した入出力の完了通知を受け取ってから領域を解放すること (`reactor_drain`) も確かめます。
- `ipcServerTest`、`ipcClientTest`、`ipcTransportUnixLinuxTest`、`ipcTransportPipeTest` は、`mock_cplat` で IPC 層のメモリ確保を 1 か所ずつ失敗させ、`CPLAT_ERR_OUT_OF_MEMORY` を返すことと、確保済みの資源を解放することを確かめます。`ipcServerTest` は、取り消した入出力の完了を期限までに確認できない停止が `CPLAT_ERR_TIMEOUT` を返し、再度の停止で完了することも確かめます。
- `ipcClientTest` と `ipcServerTest` は、`mock_cplat` で接続相手のユーザーの取得結果を差し替え、別のユーザーと、取得できない相手を拒否することを確かめます。クライアントは要求を送らず、サーバーは、版不一致を含めて応答を返さずに切断し、処理側の関数を呼びません。
- `exportTest` (`test/src/libcplat_ipcTest/exportTest`) は、`libcplat_ipc` が公開する 9 つの関数のシンボルと呼び出し規約を含むシグネチャを検証します。

Windows でだけ確認できる項目は、次のとおりです。

- 名前付きパイプのアクセス制御 (作成ユーザー、LocalSystem、Administrators と、追加で許可した相手だけに接続を許可し、リモートからの接続を拒否する)
- 接続の両側による相手のユーザーの確認 (サーバーは `ImpersonateNamedPipeClient`、クライアントはパイプの所有者で相手を調べる。`namedPipeWindowsTest` と `ipcTransportPipeTest`)
- 最初のパイプのインスタンスの指定 (`FILE_FLAG_FIRST_PIPE_INSTANCE`) による二重起動の排他

これらのテストは、管理者として昇格したプロセスと、昇格していないプロセスの両方で実行します。昇格の有無で、トークンの既定の所有者と整合性レベルが異なるためです。

## Windows での性能の計測結果

計測の条件は、モード (`oneshot`、`persistent`)、ペイロード [byte]、並列接続数、反復回数の組み合わせです。条件ごとの値は、後の表に示します。

計測の環境は、次のとおりです。各コマンドを 3 回実行し、モードごとに、スループットが中央値の回の値を記録しました。

- Windows: 10.0.26300.10075 (DisplayVersion 26H2)
- CPU: Intel(R) Xeon(R) Gold 6254 CPU @ 3.10GHz (論理プロセッサ 72)
- メモリ: 127.7 [GiB]
- ビルド構成: `Release`
- 計測日: 2026-12-02 (サーバーがクライアントのユーザーを確かめる処理を含まない版)

Table: Windows の性能の計測結果 (名前付きパイプ)

| モード | ペイロード [byte] | 並列接続数 | 反復回数 | avg [us] | p50 [us] | p95 [us] | p99 [us] | スループット [req/s] |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `oneshot` | 256 | 1 | 2000 | 154.41 | 145.30 | 195.70 | 261.60 | 6213.5 |
| `persistent` | 256 | 1 | 2000 | 87.27 | 82.80 | 107.80 | 128.00 | 10724.7 |
| `oneshot` | 256 | 4 | 4000 | 541.89 | 146.10 | 227.90 | 343.60 | 6039.7 |
| `persistent` | 256 | 4 | 4000 | 180.88 | 179.30 | 235.00 | 308.10 | 20026.7 |
| `oneshot` | 65536 | 1 | 1000 | 206.45 | 193.40 | 277.50 | 343.30 | 4692.7 |
| `persistent` | 65536 | 1 | 1000 | 138.62 | 136.30 | 178.30 | 201.20 | 6877.0 |

## 異なるユーザーの間の通信の実機での確認

`CPLAT_IPC_SCOPE_SYSTEM` の宛先では、サービスと、一般ユーザーのプロセスが通信します。  
自動テストは 1 人のユーザーで実行するため、異なるユーザーの間の実際の通信は、`service-sample` を使って実機で確かめます。

### 準備

1. `app/service-sample` をビルドし、`prod/cbin` の内容を、確認する PC の、一般ユーザーも実行できるディレクトリへ配置します。Windows では `C:\Program Files\service-sample`、Linux では `/opt/service-sample` などです。
2. サービスを登録して起動します。

Linux:

```bash
sudo /opt/service-sample/service-sample install
sudo systemctl start service-sample
```

Windows (管理者として昇格した PowerShell):

```powershell
& "C:\Program Files\service-sample\service-sample.exe" install
sc.exe start service-sample
```

### 両 OS での確認

次の操作を、一般ユーザーで行います。

Table: 両 OS で確かめること

| 操作 | 期待する結果 |
|---|---|
| `service-sample status` を実行する | 終了コードが 0 で、「要求したユーザー」に実行したユーザーの名前が表示される |
| サービスを停止してから `status` を実行する | 終了コードが 1 で、`サービスは動いていません。` と表示される |
| サービスをもう一度起動してから `status` を実行する | 成功し、「起動からの時間」が短い値に戻る |
| サービスのプロセスを管理者が強制終了し、自動の再起動を待ってから `status` を実行する | 成功する |

### Linux での確認

- `getenforce` が `Enforcing` を返す状態で、上の表の結果になること。`sudo ausearch -m avc -ts recent` に、`service-sample` の拒否の記録がないこと。
- `ls -ld /run/service-sample /run/service-sample/default /run/service-sample/default/status` の所有者が root で、ほかのユーザーに書き込みの権限がないこと。
- 一般ユーザーが、`/run/service-sample` の下にファイルを作れないこと。このため、一般ユーザーは偽のサーバーを用意できません。

### Windows での確認

サービスを停止した状態で、一般ユーザーが、宛先と同じ名前のパイプを作ります。

```powershell
$pipe = New-Object System.IO.Pipes.NamedPipeServerStream("service-sample.s.default.status", "InOut", 1)
$pipe.WaitForConnection()
$pipe.ReadByte()
```

Table: 偽のサーバーについて確かめること

| 操作 | 期待する結果 |
|---|---|
| 別の画面で `service-sample status` を実行する | 終了コードが 1 で、`サービスに接続できませんでした。` で始まる文面が表示される。`ReadByte()` は -1 を返し、要求が届いていない |
| 偽のサーバーを残したまま、サービスを起動する | サービスの起動に失敗する |
| 偽のサーバーを終了してから、サービスを起動する | サービスが起動し、`status` が成功する |

昇格したサーバーは、`process-orchestration-sample` で確かめます。同じユーザーで、`orchestrator-parent` を次の 2 つの方法で起動し、それぞれ、昇格していない画面から `orchestrator-ctl` で接続できることを確かめます。

- 昇格の確認画面を経て、管理者として起動した PowerShell から起動する。
- SSH でログオンした画面から起動する。

### 後片付け

サービスを停止して、登録を解除します。

```bash
sudo systemctl stop service-sample
sudo /opt/service-sample/service-sample uninstall
```

```powershell
sc.exe stop service-sample
& "C:\Program Files\service-sample\service-sample.exe" uninstall
```
