# プロセス間通信の実機検証手順

本書は、Linux (WSL) 環境では直接実行できない Windows/MSVC での `libcplat_ipc` のビルド・自動テスト・接続相手の確認・性能の計測結果、および将来フェーズで共通サービス空間 (`CPLAT_IPC_SCOPE_SYSTEM`) を実装・検証する際の確認観点をまとめます。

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

- `ipcIntegrationTest` (`test/src/integration/ipc/ipcIntegrationTest`) は、単発接続、持続接続、並行接続、期限切れ、アイドル切断と再接続、二重起動の排他を、各 OS の通信方式で実行します。Windows では、`custom_dir` の区切り文字だけが異なるサーバーとクライアントが、同じ宛先で通信できること (`CustomDirSeparatorsReachSameServer`) も確かめます。アイドル切断の繰り返し (`RepeatedIdleDisconnectsAreSafe`) は、名前付きパイプで取り消した入出力の完了を待ってから接続を解放することを確かめます。
- `ipcEndpointTest` (`test/src/libcplat_ipcTest/ipcEndpointTest`) は、`ipc_endpoint.c` を対象に、論理エンドポイントの引数検査と物理アドレス解決 (Linux の抽象名、Windows のパイプ名)、名前の長さの境界、`mock_cplat` による `cplat_snprintf` と `cplat_account_*` の失敗注入、OS ごとのトランスポート操作の取得、および接続相手の共通の判定 (同じユーザーだけを許可し、自身と相手のどちらかを取得できない場合は拒否すること) を確かめます。
- `ipcTransportUnixLinuxTest` (Linux) と `ipcTransportPipeTest` (Windows) は、トランスポートのソースを testfw の OS API の mock と合わせてビルドし、失敗と遅延を注入します。Windows では、期限を過ぎた受信が入出力を取り消し、完了を待ってから戻ること (`TimedOutReadWaitsForCancelledIoBeforeReturning`) を確かめます。
- `ipcTransportPipeTest` の `ipcTransportPipeProtectionTest` は、名前付きパイプの保護を直接確かめます。DACL が作成ユーザー、LocalSystem、Administrators の 3 つだけを許可することと、すべてのインスタンスを、リモートからの接続を拒否する `cplat_named_pipe_create` だけで作ることです。`ipcTransportPipeTest` は、最初のインスタンスの作成が返す `CPLAT_ERR_BUSY` を、二重起動の結果としてそのまま返すこと、受け付けた側が最初の 1 バイトを受け取るまで相手を問い合わせないこと、リアクターの破棄の前に、取り消した入出力の完了通知を受け取ってから領域を解放すること (`reactor_drain`) も確かめます。
- `ipcServerTest`、`ipcClientTest`、`ipcTransportUnixLinuxTest`、`ipcTransportPipeTest` は、`mock_cplat` で IPC 層のメモリ確保を 1 か所ずつ失敗させ、`CPLAT_ERR_OUT_OF_MEMORY` を返すことと、確保済みの資源を解放することを確かめます。`ipcServerTest` は、取り消した入出力の完了を期限までに確認できない停止が `CPLAT_ERR_TIMEOUT` を返し、再度の停止で完了することも確かめます。
- `ipcClientTest` と `ipcServerTest` は、`mock_cplat` で接続相手のユーザーの取得結果を差し替え、別のユーザーと、取得できない相手を拒否することを確かめます。クライアントは要求を送らず、サーバーは、版不一致を含めて応答を返さずに切断し、処理側の関数を呼びません。
- `exportTest` (`test/src/libcplat_ipcTest/exportTest`) は、`libcplat_ipc` が公開する 9 つの関数のシンボルと呼び出し規約を含むシグネチャを検証します。

Windows でだけ確認できる項目は、次のとおりです。

- 名前付きパイプのアクセス制御 (作成ユーザー、LocalSystem、Administrators だけに接続を許可し、リモートからの接続を拒否する)
- 接続の両側による相手のユーザーの確認 (サーバーは `ImpersonateNamedPipeClient`、クライアントは `GetNamedPipeServerProcessId` で相手を調べる。`namedPipeWindowsTest` と `ipcTransportPipeTest`)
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

## 将来フェーズ向け: 共通サービス空間 (CPLAT_IPC_SCOPE_SYSTEM) の検証観点

現時点では `CPLAT_IPC_SCOPE_SYSTEM` を公開型として予約し、`CPLAT_ERR_UNSUPPORTED` を返却しています (要件 `CPLAT-IPC-FUNC-005` <!-- cplat-req: uuid=4f07dbd8-c67d-4468-9dde-802d4bfb9e1f -->)。将来フェーズで daemon / Windows Service 等の異ユーザー間通信を実装する際は、以下の観点を実機で検証します。

### Linux (systemd daemon + 一般ユーザー クライアント)

- **アドレス方式**: 同一ユーザー空間と隔離ディレクトリ空間は抽象名前空間の `AF_UNIX` ですが、共通サービス空間は、一般ユーザーによる名前の先取り (起動の妨害) に耐える必要があります。`/run/<namespace>/<instance>/<target>.sock` (`RuntimeDirectory` で事前作成) のファイルのソケットと、抽象名前空間の `SO_PEERCRED` による判定を比較して決めます。
- **受信領域の上限**: 異なるユーザーが接続できるため、受信領域の合計の上限を設けるかを決めます。
- **権限検証**:
    - `CPLAT_IPC_ACCESS_GROUP` 指定時に親ディレクトリが `0750`、ソケット ファイルが `0660` + 指定グループ所有となり、所属グループ ユーザーから接続可能、非所属ユーザーから `CPLAT_ERR_PERMISSION_DENIED` で拒否されること。
    - `CPLAT_IPC_ACCESS_AUTHENTICATED_USERS` 指定時に一般ローカル ユーザーから接続可能であり、`SO_PEERCRED` でクライアントの UID / GID / PID をサーバー側で取得できること。

### Windows (Windows Service LocalSystem / 仮想サービス アカウント + 一般ユーザー クライアント)

- **配置パス**:
    - `\\.\pipe\<namespace>\system\<instance>\<target>`
- **権限検証**:
    - サーバー生成時に `SECURITY_ATTRIBUTES` (SDDL DACL) を明示設定し、`LocalSystem` / `Administrators` にフル制御、許可対象 (`Authenticated Users` または指定グループ SID) に必要最小限の読み書き権限を付与すること。
    - 権限のないアカウント (例: 制限付きアカウント / 非所属グループ) からの接続が `CPLAT_ERR_PERMISSION_DENIED` で拒否されること。
    - 必要に応じて `GetNamedPipeClientProcessId` によりクライアント PID を識別できること。
