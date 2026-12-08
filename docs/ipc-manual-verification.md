# プロセス間通信の実機検証手順

本書は、Linux (WSL) 環境では直接実行できない Windows/MSVC での `libcplat_ipc` のビルド・自動テスト・接続相手の確認・トランスポート性能比較結果 (`AF_UNIX` 対 名前付きパイプ)、および将来フェーズで共通サービス空間 (`CPLAT_IPC_SCOPE_SYSTEM`) を実装・検証する際の確認観点をまとめます。

## Windows/MSVC でのビルドと自動テスト

### 前提環境

- Windows 10 (1803 以降) または Windows 11 (`afunix.h` によるネイティブ `AF_UNIX` ソケット対応)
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

### 自動テスト実行 (AF_UNIX および NAMED_PIPE)

`app/cplat` 配下の `cplat_ipc` の単体テストと結合テストのディレクトリで `make test` を実行します。

```powershell
cd app/cplat/test/src/libcplat_ipcTest
make test
cd ../integration/ipc/ipcIntegrationTest
make test
```

- `ipcIntegrationTest` (`test/src/integration/ipc/ipcIntegrationTest`) は Windows 環境でパラメーター化テストとして `CPLAT_IPC_BACKEND_AF_UNIX` と `CPLAT_IPC_BACKEND_NAMED_PIPE` の双方に対して同一のテスト ケース群を実行します。アイドル切断の繰り返し (`RepeatedIdleDisconnectsAreSafe`) は、名前付きパイプで取り消した入出力の完了を待ってから接続を解放することを確かめます。
- `ipcEndpointTest` (`test/src/libcplat_ipcTest/ipcEndpointTest`) は、`ipc_endpoint.c` を対象に、論理エンドポイントの引数検査と物理アドレス解決 (Linux の抽象名、Windows のソケット パスと名前付きパイプ名)、名前の長さの境界、`mock_cplat` による `cplat_snprintf` と `cplat_account_*` の失敗注入、およびバックエンドごとのトランスポート操作の取得を確かめます。
- `ipcTransportUnixLinuxTest` (Linux) と `ipcTransportPipeTest` (Windows) は、トランスポートのソースを testfw の OS API の mock と合わせてビルドし、失敗と遅延を注入します。Windows では、期限を過ぎた受信が入出力を取り消し、完了を待ってから戻ること (`TimedOutReadWaitsForCancelledIoBeforeReturning`) を確かめます。
- `ipcTransportPipeTest` の `ipcTransportPipeProtectionTest` は、名前付きパイプの保護を直接確かめます。DACL が作成ユーザーと LocalSystem だけを許可すること、すべてのインスタンスを `PIPE_REJECT_REMOTE_CLIENTS` 付きで作ること、クライアントが別のユーザーのサーバーへの接続を拒否することです。`ipcTransportPipeTest` は、リアクターの破棄の前に、取り消した入出力の完了通知を受け取ってから領域を解放すること (`reactor_drain`) も確かめます。
- `ipcServerTest`、`ipcClientTest`、`ipcTransportUnixLinuxTest`、`ipcTransportUnixWindowsTest`、`ipcTransportPipeTest`、`ipcWinSecurityTest` は、`mock_cplat` で IPC 層のメモリ確保を 1 か所ずつ失敗させ、`CPLAT_ERR_OUT_OF_MEMORY` を返すことと、確保済みの資源を解放することを確かめます (`ipcWinSecurityTest` では現在のユーザー取得の失敗も `mock_cplat` で注入します)。`ipcServerTest` は、取り消した入出力の完了を期限までに確認できない停止が `CPLAT_ERR_TIMEOUT` を返し、再度の停止で完了することも確かめます。
- `exportTest` (`test/src/libcplat_ipcTest/exportTest`) は、`libcplat_ipc` が公開する 9 つの関数のシンボルと呼び出し規約を含むシグネチャを検証します。

Windows でだけ確認できる項目は、次のとおりです。

- 名前付きパイプのアクセス制御 (作成ユーザーと LocalSystem だけに接続を許可し、リモートからの接続を拒否する) と、クライアントによるサーバーのユーザーの確認
- `AF_UNIX` の二重起動の防止 (名前付きミューテックス) と、残ったソケット ファイルを種類を確かめてから削除すること
- 受け付けたソケットが子プロセスへ継承されないこと
- `AF_UNIX` のクライアントとサーバーの両方で、接続相手のプロセスのユーザーの SID を確かめること (`ipcTransportUnixWindowsTest` の `ClientRejectsServerOfDifferentUser` と `ServerRejectsClientOfDifferentUser`)

## Windows の AF_UNIX の接続相手の確認

Windows の `AF_UNIX` では、クライアントとサーバーの両方で、接続したソケットに `WSAIoctl` の `SIO_AF_UNIX_GETPEERPID` を呼んで相手のプロセス ID を得て、そのプロセスのユーザーの SID が自身と同じであることを確かめます。  
`SIO_AF_UNIX_GETPEERPID` は Windows SDK の `afunix.h` に定義がありますが、Microsoft の公式文書には記載がありません。このため、実機で次のとおり使えることを確かめました。

調査の環境は、次のとおりです。

- Windows: 10.0.26300 (DisplayVersion 26H2)
- Visual Studio: 18.3.0 (cl 19.50.35724、x64)
- Windows SDK: 10.0.26100.0
- 調査日: 2026-12-02

調査の手順と結果は、次のとおりです。

1. Windows SDK の `afunix.h` (`C:\Program Files (x86)\Windows Kits\10\Include\10.0.26100.0\shared\afunix.h` の 28 行目) に、`#define SIO_AF_UNIX_GETPEERPID _WSAIOR(IOC_VENDOR, 256)` の定義があることを確かめました。実行時の値は `0x58000100` です。
2. サーバーとクライアントを別のプロセスで動かす調査のプログラムで、接続したソケットに両側から `WSAIoctl(sock, SIO_AF_UNIX_GETPEERPID, NULL, 0, &peer_pid, sizeof(peer_pid), &bytes, NULL, NULL)` を呼び、接続を 100 回繰り返しました。
3. ブロッキングと非ブロッキング (`ioctlsocket` の `FIONBIO`) のソケットのそれぞれで、両側の 100 回すべてが成功 (戻り値 0) し、得たプロセス ID が相手のプロセスの `GetCurrentProcessId()` と一致しました。
4. 戻りの長さ (`bytes`) は、成功した場合も常に 0 でした。このため、戻りの長さは使いません ([WSL の課題 #4676](https://github.com/microsoft/WSL/issues/4676) の報告と同じです)。

`WSAIoctl` が失敗して相手のプロセス ID を得られない場合は、接続を拒否します。クライアントは `CPLAT_ERR_UNSUPPORTED` を受け取り、詳細エラーには WSA のエラー番号が残ります。サーバーは、その接続を閉じて次の受け付けへ進みます。  
相手のプロセス ID を得た結果、別のユーザーのプロセスだった場合は、`CPLAT_ERR_PERMISSION_DENIED` を返します。  
資源の不足などの一時的な失敗も `CPLAT_ERR_UNSUPPORTED` になります。エラー番号では区別しません。

確認が使えない Windows の版が実在するかと、その版が返すエラー番号は、未確認です。1903、1909、2004 は公開の報告による確認で、1803 と 1809 は実機で確かめていません。確認が使えない版では、名前付きパイプを明示的に指定してください。

## Windows でのトランスポート性能比較結果

計測コマンドの手順は、[オーケストレーターの Windows 実機検証手順の「Windows でのトランスポート性能比較ベンチマーク」](../../process-orchestration-sample/docs/verification-guide.md#windows-でのトランスポート性能比較ベンチマーク) を参照してください。

計測の環境は、次のとおりです。各コマンドを 3 回実行し、モードごとに、スループットが中央値の回の値を記録しました。

- Windows: 10.0.26300.10075 (DisplayVersion 26H2)
- CPU: Intel(R) Xeon(R) Gold 6254 CPU @ 3.10GHz (論理プロセッサ 72)
- メモリ: 127.7 [GiB]
- ビルド構成: `Release`
- 計測日: 2026-12-02

Table: Windows トランスポート性能比較結果

| バックエンド | モード | ペイロード [byte] | 並列接続数 | 反復回数 | avg [us] | p50 [us] | p95 [us] | p99 [us] | スループット [req/s] |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| `af_unix` | `oneshot` | 256 | 1 | 2000 | 360.67 | 299.80 | 384.70 | 504.20 | 2728.0 |
| `af_unix` | `persistent` | 256 | 1 | 2000 | 80.80 | 74.30 | 113.20 | 158.60 | 11572.6 |
| `named_pipe` | `oneshot` | 256 | 1 | 2000 | 154.41 | 145.30 | 195.70 | 261.60 | 6213.5 |
| `named_pipe` | `persistent` | 256 | 1 | 2000 | 87.27 | 82.80 | 107.80 | 128.00 | 10724.7 |
| `af_unix` | `oneshot` | 256 | 4 | 4000 | 444.91 | 427.20 | 497.00 | 767.50 | 8427.8 |
| `af_unix` | `persistent` | 256 | 4 | 4000 | 194.05 | 193.70 | 240.90 | 287.20 | 19734.0 |
| `named_pipe` | `oneshot` | 256 | 4 | 4000 | 541.89 | 146.10 | 227.90 | 343.60 | 6039.7 |
| `named_pipe` | `persistent` | 256 | 4 | 4000 | 180.88 | 179.30 | 235.00 | 308.10 | 20026.7 |
| `af_unix` | `oneshot` | 65536 | 1 | 1000 | 875.19 | 349.20 | 632.00 | 17648.50 | 1133.4 |
| `af_unix` | `persistent` | 65536 | 1 | 1000 | 114.67 | 98.60 | 183.90 | 216.10 | 8193.5 |
| `named_pipe` | `oneshot` | 65536 | 1 | 1000 | 206.45 | 193.40 | 277.50 | 343.30 | 4692.7 |
| `named_pipe` | `persistent` | 65536 | 1 | 1000 | 138.62 | 136.30 | 178.30 | 201.20 | 6877.0 |

計測結果は、Windows の既定のトランスポートを決める根拠です (要件 `CPLAT-IPC-COMP-002` <!-- cplat-req: uuid=29ed0a8c-a46b-4931-8ee0-91d829df239f -->)。Windows の既定は `AF_UNIX` です。2 つのトランスポートは、どちらも接続相手のユーザーを確かめるため保護の水準が同じで、持続接続では、3 つの条件のうち単一接続の 2 つの条件で `AF_UNIX` の p50 が小さく、スループットが大きいためです (4 並列の条件では名前付きパイプが上回りますが、差は小さい値です)。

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
    - `AF_UNIX`: `%ProgramData%\<namespace>\run\<instance>\<target>.sock`
    - `NAMED_PIPE`: `\\.\pipe\<namespace>\system\<instance>\<target>`
- **権限検証**:
    - サーバー生成時に `SECURITY_ATTRIBUTES` (SDDL DACL) を明示設定し、`LocalSystem` / `Administrators` にフル制御、許可対象 (`Authenticated Users` または指定グループ SID) に必要最小限の読み書き権限を付与すること。
    - 権限のないアカウント (例: 制限付きアカウント / 非所属グループ) からの接続が `CPLAT_ERR_PERMISSION_DENIED` で拒否されること。
    - 必要に応じて `GetNamedPipeClientProcessId` / `SIO_AF_UNIX_GETPEERPID` によりクライアント PID を識別できること。
