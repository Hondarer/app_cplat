<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-24 19:04:44 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-of-peer-and-owner-security-overview.md`、`261220-cplat-account-of-peer-and-owner-security-discussion.md`、`261220-cplat-account-of-peer-and-owner-security-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261220 他プロセス・接続相手アカウントと所有者属性 最終仕様

## 接続相手の識別と資源の保護を libcplat に集約

`libcplat` は、接続ハンドルから相手のアカウントを取得する関数 (BL-002) と、資源の作成時にアクセスを所有者に限定する指定 (BL-003) を提供します。  
所有者限定を指定できる資源は、ファイル、Windows の名前付きパイプ、プロセス間ロックです。  
Windows でトークンから識別子を取得する処理とアクセス制御の処理を 1 か所にまとめ、既存の 7 か所を移行します。

`libcplat_ipc` は独立した共有ライブラリのまま、`libcplat` の公開 API だけを使って接続の両側で相手を確認します。  
通信方式は Linux では抽象名前空間の Unix ドメイン ソケット、Windows では名前付きパイプに固定します。

> [!IMPORTANT]
> `cplat_ipc_endpoint` から `backend` を削除するため、公開型の互換性が変わります。
> 利用側でも通信方式の指定を削除し、変更後のヘッダーで再ビルドします。
> `cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` には引数 `flags` を加えるため、ソース互換もなくなります。
> 既存の呼び出し元はすべて `flags` に 0 を渡すよう変更します。

`app/` で始まるパスはリポジトリ ルートからの相対パスです。  
ほかのパスは、各節に起点を示した場合を除き、`app/cplat/` からの相対パスです。

## 変更するリポジトリとファイル

Table: リポジトリごとの変更対象

| リポジトリ (サブモジュール) | 変更するファイルとディレクトリ |
| --- | --- |
| `app/cplat` | 公開ヘッダー `prod/include/cplat.h`、新設の `prod/include/cplat/net/socket_linux.h` と `prod/include/cplat/net/named_pipe_windows.h`、`prod/include/cplat/sync/sync.h`、`prod/include/cplat/ipc/ipc.h` |
| `app/cplat` | 内部ヘッダー 新設の `prod/include_internal/cplat/account/security_windows.h`、`prod/include_internal/cplat/sync/sync_descriptor.h`、`prod/include_internal/cplat_ipc/ipc_transport.h`、`prod/include_internal/cplat_ipc_internal.h`、`prod/include_internal/cplat_ipc/ipc_win_security.h` (削除) |
| `app/cplat` | `libcplat` の実装 新設の `prod/libsrc/cplat/account/account_security_windows.c` と `prod/libsrc/cplat/net/named_pipe_windows.c`、`prod/libsrc/cplat/account/account_windows.c`、`account_token_windows.c`、`prod/libsrc/cplat/net/socket_linux.c`、`prod/libsrc/cplat/crt/file.c`、`prod/libsrc/cplat/runtime/elevated_process.c`、`process.c`、`prod/libsrc/cplat/sync/sync_descriptor.c`、`sync_linux.c`、`sync_windows.c`、`prod/libsrc/cplat/trace/backends/eventlog/trace_eventlog.c`、`prod/libsrc/cplat/trace/backends/file/trace_file.c` |
| `app/cplat` | `libcplat_ipc` の実装 `prod/libsrc/cplat_ipc/ipc_endpoint.c`、`ipc_client.c`、`ipc_server.c`、`ipc_transport_unix_linux.c`、`ipc_transport_pipe_windows.c`、`ipc_transport_unix_windows.c` (削除)、`ipc_win_security.c` (削除) |
| `app/cplat` | mock とテスト `test/include/mock_cplat.h`、`test/libsrc/mock_cplat/`、`test/libsrc/stub_cplat/stub_sync_descriptor.c`、`test/include/mock_cplat_ipc_api_table.h`、`test/src/libcplatTest/`、`test/src/libcplat_ipcTest/`、`test/src/integration/ipc/`、`test/src/integration/trace/` の各テスト (後述) |
| `app/cplat` | 文書 `docs/functional-spec/account.md`、`crt.md`、`net.md`、`sync.md`、`ipc.md`、`docs/functional-spec/README.md`、`docs/README.md`、`docs/api-cheatsheet.md`、`docs/ipc-manual-verification.md` |
| ルート (`app/string-catalog-sample`) | `prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.c`、`test/src/cmd/sampleFilterShareRegionTest/sampleFilterShareRegionClockTest.cc` |
| ルート (`app/process-orchestration-sample`) | 後述の製品ソース、テスト、`README.md`、`docs/verification-guide.md`、対策元 `docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` |
| `app/porter` | 変更なし (`test/src/integration/porterCancelFailureTest` で回帰を確認) |
| ルート (`app/general`) | 推進計画 `docs/prompts/current/261211-remaining-backlog-plan-design.md` の P08 から BL-020 を外した記録 |

共通の `prod/include/cplat/net/socket.h` と `prod/libsrc/cplat/net/socket_windows.c` は変更しません。  
`docs/proposals/interprocess-rwlock-shared-table.md` は将来の置き換えの提案で、現行の引数を `...` と省略して記載しているため変更しません。

新設するソースの名前は、配置先の既存の規則に従います。  
`prod/libsrc/cplat/account/` のソースはすべて `account_` で始まります。  
`prod/libsrc/cplat/net/` では、公開ヘッダーの名前に OS の接尾辞を付けたソースで実装します (`socket.h` に対する `socket_linux.c` と `socket_windows.c`)。  
Linux 専用の `socket_linux.h` の関数は既存の `socket_linux.c` に、Windows 専用の `named_pipe_windows.h` の関数は新設の `named_pipe_windows.c` に実装します。  
新設するテスト ディレクトリは、`account_token_windows.c` に対する `accountTokenWindowsTest` と同じ規則で、`account/accountSecurityWindowsTest`、`net/namedPipeWindowsTest` とします。  
`trace_eventlog.c` を `TEST_SRCS` に指定する既存のテストはないため、`traceEtwTest` と `traceSyslogTest` と同じ規則で `trace/traceEventlogTest` を新設します。  
Windows 専用の 3 ディレクトリの `makepart.mk` には、`accountTokenWindowsTest` と同じく `SKIP_BUILD = LINUX` を指定します。

## 作業の順序と先行案件の実装後の前提

`261220-cplat-test-placement-exceptions` の完了後、同じファイルを変更する案件を次の順に実装します。  
同じファイルを 2 つの案件で同時に変更しません。  
並行して進めるのは、着手直前に変更ファイルが重ならないと確認した部分に限ります。

Table: 同じファイルを変更する案件の実装の順序

| 順序 | 案件 | 本案件の前提となる変更 |
| --- | --- | --- |
| 1 | `261220-cplat-ipc-test-completion` (IPC のテストの補完) | `mock_cplat_ipc` と `exportTest` が公開 9 関数の API 表を共有する構成に移行します。以降はこの表と `mockCplatIpcTest` を使用します |
| 2 | `261220-cplat-fork-child-contract` (fork の子の契約) | `processTest.cc` の中継のシナリオを両 OS で共通にし、`docs/api-cheatsheet.md` に fork の子での振る舞いを追記します |
| 3 | `261220-cplat-account-pam-verification` (資格の API の公開面の整理) | Windows 専用の資格機能を `account_token_windows.h` などに分離します。起動ユーザーの指定から `kind` を削除し、`token` が NULL の場合は現在のユーザーとして扱う構成に移行します |
| 4 | 本案件 | 順序 1〜3 の反映後の内容に重ねて変更します |

本案件では、`account_windows.c`、`account_token_windows.c`、`runtime/process.c` でトークンを読み取る処理を共通化します。  
移行後の `cplat_account_token_windows_logon` と `cplat_process_windows_start_with_logon` の契約は維持します。  
先行案件で更新した `mock_cplat.h`、`test/libsrc/mock_cplat/`、両ライブラリの `exportTest`、`processTest`、そのほかの単体テスト、`account.md`、`api-cheatsheet.md` を読み直し、反映済みの内容を保ったまま今回の変更を加えます。

本案件の実装時には、機能仕様と公開 API に合わせて `libcplat` の内部処理と呼び出し元を変更します。  
その公開 API を使う IPC と利用側の変更には、対応する mock、テスト、文書の更新も含めます。  
`mock_cplat` の変更は `create-mock-cplat-mock` スキルの手順に従います。  
最後に両 OS の局所検証と CI の結果を照合します。

対策元 `app/process-orchestration-sample/docs/prompts/current/261205-process-orchestration-sample-backlog-phase3-backlog.md` の BL-002、BL-003、BL-020 の状態と、推進計画 `app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` の P08 から BL-020 を外した記録は、スキルの手順に従って設計時、実装と検証の完了時、第 3 ゲートの前に更新します。

## 接続ハンドルからアカウントを取得する公開 API

### ソケットと名前付きパイプの取得対象

接続相手の取得は、OS ごとに専用のヘッダーで公開します。  
どちらも、呼び出せば対象の OS で必ず働く関数で、片方の OS で常に非対応を返す関数は共通のヘッダーに置きません。

```c
/* cplat/net/socket_linux.h (新設。ヘッダー全体を #if defined(PLATFORM_LINUX) で囲う) */
CPLAT_EXPORT int CPLAT_API cplat_socket_linux_get_peer_account(cplat_socket sock, cplat_account_kind kind,
                                                               cplat_account_id *id_out, cplat_error *detail_out);

/* cplat/net/named_pipe_windows.h (新設。ヘッダー全体を #if defined(PLATFORM_WINDOWS) で囲う) */
CPLAT_EXPORT int CPLAT_API cplat_named_pipe_get_peer_account(HANDLE pipe, cplat_account_kind kind,
                                                             cplat_account_id *id_out, cplat_error *detail_out);
```

種別は `CPLAT_ACCOUNT_KIND_USER` と `CPLAT_ACCOUNT_KIND_GROUP` です。  
成功時には `id_out` に指定した種別の識別子を格納し、`CPLAT_OK` を返します。  
失敗時は原因を分類した結果コードを返し、OS 由来の詳細は `detail_out` に記録します。

Table: 接続相手の取得関数と OS ごとの処理

| 公開ヘッダーと関数 (`prod/include/cplat/` 以下) | 実装 (`prod/libsrc/cplat/net/` 以下) | 取得する情報 |
| --- | --- | --- |
| `net/socket_linux.h` の `cplat_socket_linux_get_peer_account` | `socket_linux.c` | 接続済みのローカル ソケットから `SO_PEERCRED` で得た、接続時の実効 uid または実効 gid。`cplat_ipc` が作る `AF_UNIX` のソケットの記述子を `cplat_socket` として渡せる |
| `net/named_pipe_windows.h` の `cplat_named_pipe_get_peer_account` | `named_pipe_windows.c` | ハンドルがサーバー側かを `GetNamedPipeInfo` で判定する。サーバー側は `ImpersonateNamedPipeClient` による偽装トークン、クライアント側は `GetNamedPipeServerProcessId` で特定したサーバーのプロセス トークンから、ユーザーまたはプライマリ グループの SID を取得 |

`socket_linux.h` と `named_pipe_windows.h` は、識別子の型を参照するために `cplat/account/account.h` を取り込みます。  
共通の `cplat/net/socket.h` は `cplat/account/account.h` を取り込まず、現行のインクルードのままにします。  
新設する 2 つのヘッダーの冒頭には、`process_priority_linux.h` と `process_priority_windows.h` と同じく片方の OS 専用の API であり、呼び出し元は同じ条件の中でのみ使うことを記載します。  
`prod/include/cplat.h` の「特定プラットフォーム専用の API のみを宣言するため、アンブレラ ヘッダーには含まない」ヘッダーの一覧に、2 つのヘッダーを加えます。

> [!NOTE]
> Windows の名前付きパイプのクライアントでは、サーバーの PID を取得してからプロセスを開くまでに、サーバーが終了して PID が再利用される可能性があります。
> この制約を取得関数の契約に明記します。
> PID を引数に取るアカウント取得関数は公開しません。

### IPC の両端で同一ユーザーかを判定

`prod/libsrc/cplat_ipc/ipc_client.c` と `ipc_server.c` が使う共通処理に、次の判定を 1 か所だけ実装します。  
`libcplat` に同一ユーザーかどうかを判定する公開関数は追加しません。

1. `cplat_account_get_current` に `CPLAT_ACCOUNT_KIND_USER` と `CPLAT_ACCOUNT_CURRENT_EFFECTIVE` を指定し、自身の識別子を取得します。
2. 接続ハンドルに対応する OS 専用の公開関数で相手のユーザー識別子を取得します。Linux は `cplat_socket_linux_get_peer_account`、Windows は `cplat_named_pipe_get_peer_account` です。
3. `cplat_account_id_equals` で両者を照合します。一致する場合だけ通信を許可し、不一致は `CPLAT_ERR_PERMISSION_DENIED` とします。

どちらかの識別子を取得できない場合も接続を拒否します。  
クライアントは確認に失敗した相手に要求を送信せず、サーバーはその相手の要求をハンドラーへ渡しません。

Table: サーバーが接続相手を確かめる時点

| OS | 時点 |
| --- | --- |
| Linux | 接続を受け付けた時点 |
| Windows | 接続の最初の 1 バイトを読んだ後、要求を解釈する前 |

Windows の時点は、`ImpersonateNamedPipeClient` が、パイプから最後に読んだデータの相手を対象とするためです (see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient)。  
確認に失敗した相手には、応答を返さずに切断します。  
別のユーザーが何も送らずにいる場合は、受信の期限まで、接続の枠を 1 つ使います。接続できるのは、パイプの権限により、実行ユーザー、LocalSystem、Administrators だけです。

### 偽装の解除

`cplat_named_pipe_get_peer_account` は、サーバー側で `ImpersonateNamedPipeClient` が成功した後、識別子の取得の成否にかかわらず、`RevertToSelf` で偽装を解除します。  
解除に失敗した場合は、相手のユーザーのまま処理が続くのを防ぐため、プロセスを異常終了させます (see: https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-reverttoself)。  
呼び出し元のスレッドが、呼び出しの前から別のユーザーを偽装していた場合は、控えておいたトークンで元の状態へ戻します。戻せない場合も、プロセスを異常終了させます。  
この場合に関数が戻らないことを、公開ヘッダーの説明に記載します。

## 所有者限定の指定と Windows の内部実装

### 資源を作成する関数で保護を指定

ファイル、名前付きパイプ、プロセス間ロックは、作成時に所有者限定を指定できるようにします。  
セキュリティ記述子と `SECURITY_ATTRIBUTES` の構築から解放までは `libcplat` が担当します。  
利用側にこれらのオブジェクトを返す API は公開しません。

Table: 資源別の作成時の指定と保護

| 対象 | 公開ヘッダー (`prod/include/cplat/` 以下) | 指定と動作 |
| --- | --- | --- |
| ファイル | `crt/file.h` | `CPLAT_FILE_OPEN_OWNER_ONLY` の既存契約を維持。Linux ではモード 0600、Windows では保護した DACL で作成し、権限を読み直す。設定または確認に失敗した場合は新規ファイルを削除して失敗を返す |
| Windows の名前付きパイプ | `net/named_pipe_windows.h` | `cplat_named_pipe_create` に `CPLAT_NAMED_PIPE_OWNER_ONLY` を指定して作成。リモートからの接続は `PIPE_REJECT_REMOTE_CLIENTS` で拒否し、ハンドルは子プロセスへ継承しない |
| プロセス間ロック | `sync/sync.h` | `cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` に `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を指定して開く。新規の作成と既存のファイルの両方で、開いた記述子またはハンドルで所有者限定を確かめる |

### 名前付きパイプの作成関数

`net/named_pipe_windows.h` に、名前付きパイプのサーバー側のインスタンスを作る関数とフラグを宣言します。

```c
/** @brief 実行ユーザー、LocalSystem、Administrators だけに接続を許す DACL で作成する。 */
#define CPLAT_NAMED_PIPE_OWNER_ONLY     0x00000001U
/** @brief 最初のインスタンスとして作成する。同じ名前のパイプがあれば CPLAT_ERR_BUSY を返す。 */
#define CPLAT_NAMED_PIPE_FIRST_INSTANCE 0x00000002U

CPLAT_EXPORT int CPLAT_API cplat_named_pipe_create(const char *name, uint32_t flags, HANDLE *pipe_out,
                                                   cplat_error *detail_out);
```

`name` は `\\.\pipe\` で始まる完全なパイプ名で、UTF-8 の文字列です。  
`name` が NULL または空文字列、`pipe_out` が NULL、`flags` に未定義のビットがある場合は、OS の関数を呼ぶ前に `CPLAT_ERR_INVALID_ARGUMENT` を返します。  
`CreateNamedPipeW` に渡すほかの値は、次のとおり内部で固定します。

Table: cplat_named_pipe_create が内部で固定する値

| 項目 | 値 |
| --- | --- |
| オープン モード | `PIPE_ACCESS_DUPLEX \| FILE_FLAG_OVERLAPPED`。`CPLAT_NAMED_PIPE_FIRST_INSTANCE` の場合だけ `FILE_FLAG_FIRST_PIPE_INSTANCE` を加える |
| パイプ モード | `PIPE_TYPE_BYTE \| PIPE_READMODE_BYTE \| PIPE_WAIT \| PIPE_REJECT_REMOTE_CLIENTS` |
| 最大インスタンス数 | `PIPE_UNLIMITED_INSTANCES` |
| 送信と受信のバッファー | それぞれ 65536 [byte] |
| 既定の待機時間 | 0 |
| ハンドルの継承 | 継承しない (`bInheritHandle` は FALSE) |

`CPLAT_NAMED_PIPE_FIRST_INSTANCE` を指定した作成が `ERROR_ACCESS_DENIED` で失敗した場合は、同じ名前のパイプがあるとみなして `CPLAT_ERR_BUSY` を返します。  
2 つ目以降のインスタンスは `CPLAT_NAMED_PIPE_FIRST_INSTANCE` を付けずに作成します。  
そのほかの OS の失敗は、Windows のエラーを結果コードに変換し、詳細を `detail_out` とスレッドの直前値に記録します。

### プロセス間ロックの所有者限定

`sync/sync.h` の 2 つの open に `unsigned int flags` を加え、フラグを定義します。

```c
/** @brief ロック ファイルを所有者限定で作成し、開いたファイルが所有者限定であることを確かめる。 */
#define CPLAT_INTERPROCESS_LOCK_OWNER_ONLY 0x00000001U

CPLAT_EXPORT int CPLAT_API cplat_interprocess_lock_open(const char *identity, unsigned int flags,
                                                        cplat_interprocess_lock **lock);
CPLAT_EXPORT int CPLAT_API cplat_interprocess_rwlock_open(const char *identity, unsigned int flags,
                                                          cplat_interprocess_rwlock **lock);
```

`flags` は 0 または `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` です。  
未定義のビットがある場合は、ファイルを開く前に `CPLAT_ERR_INVALID_ARGUMENT` を返します。  
`flags` が 0 の場合は、現行と同じく Linux では権限 0666 (umask の適用前)、Windows では親ディレクトリから継承する既定の ACL で作成し、権限を確かめません。

`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を指定した場合は、新規に作成するときに保護を設定し、作成した場合も既存のファイルを開いた場合も、開いた記述子またはハンドルで確かめます。  
パスではなく開いた記述子とハンドルで確かめるため、確かめた後にファイルを差し替えられる隙はありません。

Table: 所有者限定のロック ファイルの作成と確認

| OS | 新規に作成する場合 | 開いた後の確認 |
| --- | --- | --- |
| Linux | `O_CREAT \| O_EXCL` とモード 0600 で作成し、umask で狭まったモードを `fchmod` で 0600 にそろえる。`EEXIST` の場合は `O_CREAT` なしで既存のファイルを開き、`fchmod` を呼ばない | `fstat` で、通常のファイル、所有者が実効ユーザー、グループとその他の権限ビットがすべて 0 であること |
| Windows | 所有者に実行ユーザーの SID を設定し、継承しない DACL で実行ユーザー、`SY`、`BA` に `FILE_ALL_ACCESS` を許可した記述子で作成する。所有者を明示するため、昇格したプロセスが作成しても所有者は Administrators にならない | `GetSecurityInfo` で、所有者が実行ユーザーで、DACL が継承せず、許可の ACE が実行ユーザー、`SY`、`BA` だけであること |

確認を満たさない場合は、ファイルを閉じて `CPLAT_ERR_PERMISSION_DENIED` を返します。  
ほかのプロセスが同じロックに参加している可能性があるため、確認に失敗したファイルは、新規に作成したものも含めて削除せず、権限も直しません。  
ファイル システムが権限を保持できない場合は、`cplat_file_open` と同じく `CPLAT_ERR_UNSUPPORTED` を返します。  
Linux では作成と `fchmod` の後にモードが 0600 にならない場合、Windows では DACL がない場合が該当します。

Table: プロセス間ロックの関数の結果コード

| 関数 | 結果コード |
| --- | --- |
| `cplat_interprocess_lock_open`、`cplat_interprocess_rwlock_open` | `CPLAT_OK`、`CPLAT_ERR_INVALID_ARGUMENT`、`CPLAT_ERR_PERMISSION_DENIED`、`CPLAT_ERR_UNSUPPORTED`、`CPLAT_ERR_OUT_OF_MEMORY`、`CPLAT_ERR_UNKNOWN` |
| `cplat_interprocess_lock_import_descriptor`、`cplat_interprocess_rwlock_import_descriptor` | 上記に加えて `CPLAT_ERR_CORRUPT_DESCRIPTOR`、`CPLAT_ERR_VERSION_MISMATCH` |

2 つの open は `detail_out` を持たないため、OS のエラーの詳細は記録しません。

### ディスクリプターに flags を記録する形式

ロックのエクスポートは、開いたときの `flags` をディスクリプターに記録します。  
インポートは、記録した `flags` で open と同じ内部関数を呼び、所有者限定の作成と確認をそのまま行います。  
プロセス間ロックと読み書きロックは同じ形式を共有します。

Table: ディスクリプターの形式 (版 2、リトル エンディアン)

| offset | 内容 |
| --- | --- |
| 0〜3 | マジック `CULK` |
| 4 | 版 (2) |
| 5 | 種別 |
| 6 | バックエンド |
| 7 | `flags` (定義済みのビットは `CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` だけ) |
| 8〜11 | identity の長さ (uint32) |
| 12〜19 | 予約。書き出しは 0、読み込みは検査しない |
| 20〜 | identity (NUL 終端なし) |

版が 2 でないディスクリプター (版 1 を含む) は `CPLAT_ERR_VERSION_MISMATCH` です。  
offset 7 に定義していないビットがある場合は、種別とバックエンドの不一致と同じく `CPLAT_ERR_CORRUPT_DESCRIPTOR` です。  
エクスポートは open で検査済みの `flags` だけを書くため、正しく作ったディスクリプターではこの失敗は起こりません。

`prod/include_internal/cplat/sync/sync_descriptor.h` と `prod/libsrc/cplat/sync/sync_descriptor.c` の内部 API は、エクスポートが `flags` を受け取り、インポートが `flags` を返す形に変更します。  
`CPLAT_INTERPROCESS_SYNC_DESCRIPTOR_VERSION` は 2 にし、ヘッダーの形式の説明を上表に合わせます。  
`sync_linux.c` と `sync_windows.c` はロックの構造体に `flags` を保持し、エクスポートとインポートで内部 API に渡します。

### SID からバイナリの ACL を組み立てる手順

`prod/include_internal/cplat/account/security_windows.h` にライブラリ内の共有関数を宣言し、Windows 専用の実装 `prod/libsrc/cplat/account/account_security_windows.c` を新設します。  
`cplat_internal_` で始まる共有関数は `libcplat` 内部だけで使います。  
トークンからの識別子の取得、実行ユーザーの SID の取得、DACL の構築と確認をここにまとめます。

1. トークンの `TokenUser` または `TokenPrimaryGroup` から対象の SID を取得します。昇格時にはオブジェクトの所有者が Administrators になる場合があるため、実行ユーザーにはそのユーザーの SID を明示します。
2. `InitializeAcl` で ACL を初期化し、`AddAccessAllowedAce` で対象の SID と資源に応じた権限を登録します。SID の文字列化と SDDL からの変換は行いません。
3. `SetSecurityDescriptorDacl` で DACL を設定します。所有者限定では `SetSecurityDescriptorControl` で `SE_DACL_PROTECTED` を設定し、親からのアクセス許可の継承を防ぎます。プロセス間ロックでは `SetSecurityDescriptorOwner` で所有者に実行ユーザーの SID も設定します。
4. 所有者限定の確認では、DACL が保護され、許可の ACE が許可対象の SID だけであることを確かめます。ファイルとプロセス間ロックが同じ確認を使い、プロセス間ロックは所有者が実行ユーザーであることも確かめます。

所有者限定の DACL で許可するのは、実行ユーザー、LocalSystem (`SY`)、Administrators (`BA`) です。  
ファイルとプロセス間ロックのファイルでは `FILE_ALL_ACCESS` (SDDL の `FA`)、名前付きパイプでは `GENERIC_ALL` (SDDL の `GA`) を許可します。  
この許可と IPC の同一ユーザー判定は別の条件です。  
DACL がアクセスを許可しても、IPC は相手のユーザーが異なれば接続を拒否します。

昇格した子プロセスが出力を書き込むパイプには、同じ構築処理の別の設定を使います。  
実行ユーザーと `SY` には `GENERIC_ALL`、`BA` には `FILE_GENERIC_WRITE` だけを許可します。

### 既存の 7 か所の移行

Table: `prod/libsrc/` 以下の移行元と変更内容

| 移行元 | 変更内容 |
| --- | --- |
| `cplat/account/account_windows.c` | 現在のアカウントの取得で、選択したトークンからユーザーまたはプライマリ グループの識別子を取得する処理を共通化 |
| `cplat/account/account_token_windows.c` | 起動用トークンからユーザー識別子を取得する処理を共通化 |
| `cplat/crt/file.c` | `owner_only_read_user` と `owner_only_build_descriptor` の独自処理を置き換え、`owner_only_verify` による読み直しも共通の DACL の確認を使用。ファイルの所有者を設定しない現行の契約は変えない |
| `cplat/runtime/elevated_process.c` | 実行ユーザーの取得と ACL の構築に昇格用の設定を使用。接続した子の PID と起動した子の PID の照合は維持 |
| `cplat/runtime/process.c` | ユーザー プロファイルの読み込みに使う起動対象トークンの SID を共通処理で取得 |
| `cplat/trace/backends/eventlog/trace_eventlog.c` | イベント ログ用の SID を共通処理で取得。固定長の領域と `cplat_call_once` による初期化を維持 |
| `cplat_ipc/ipc_win_security.c` | パイプ作成と相手の取得を `libcplat` の公開 API に移行し、独自の SID 文字列取得、記述子作成、PID によるユーザー比較を実装ファイルごと削除 |

所有者限定のロック ファイルの作成と確認は、`sync_windows.c` から同じ共有関数を使います。

## IPC の通信方式の固定と二重起動の排他

### Windows の Unix ドメイン ソケットと backend 指定の削除

Table: IPC の公開型、内部ヘッダーと通信処理の変更

| ファイル (`prod/` 以下) | 変更内容 |
| --- | --- |
| `include/cplat/ipc/ipc.h` | `cplat_ipc_backend` とそのサイズ検査、`CPLAT_IPC_BACKEND_DEFAULT`、`CPLAT_IPC_BACKEND_AF_UNIX`、`CPLAT_IPC_BACKEND_NAMED_PIPE`、`cplat_ipc_endpoint.backend` を削除。`backend` の位置には、`scope` と次のポインターの間の暗黙のパディングを避けるため、同じヘッダーの `cplat_ipc_access_policy` と同じ `uint32_t pad; /**< 明示的アラインメント。 */` を置く (共通コーディング規範の「構造体のパディングと予約フィールド」と、`app/makepart.mk` の `-Wpadded`)。保護の表、アドレス長の制約、単発接続と持続接続の説明を更新 |
| `include_internal/cplat_ipc/ipc_transport.h` | `cplat_ipc_internal_resolved_endpoint.backend`、Windows のソケット専用の情報と操作テーブルの宣言、`cplat_ipc_internal_transport_get_ops` の方式指定を削除 |
| `include_internal/cplat_ipc/ipc_win_security.h`、`include_internal/cplat_ipc_internal.h` | `ipc_win_security.h` を削除し、`cplat_ipc_internal.h` からもそのインクルードを削除 |
| `libsrc/cplat_ipc/ipc_endpoint.c` | 方式の検査、既定値の変換、方式ごとの選択、`resolve_unix_socket_path` と `resolve_af_unix_user_dir` を削除。Linux は抽象名、Windows はパイプ名を解決し、各 OS の操作テーブルを使用 |
| `libsrc/cplat_ipc/ipc_client.c`、`ipc_server.c` | 単発接続、持続接続、サーバー作成時の操作テーブルの取得から `backend` 引数を削除。接続相手の共通判定を使用 |
| `libsrc/cplat_ipc/ipc_transport_unix_linux.c` | `verify_peer_uid` による独自の取得と比較を削除し、接続側と受け付け側の両方で `cplat_socket_linux_get_peer_account` を利用 |
| `libsrc/cplat_ipc/ipc_transport_pipe_windows.c` | `create_pipe_instance` の属性作成と解放を `cplat_named_pipe_create` に移行し、最初のインスタンスに `CPLAT_NAMED_PIPE_OWNER_ONLY \| CPLAT_NAMED_PIPE_FIRST_INSTANCE`、2 つ目以降に `CPLAT_NAMED_PIPE_OWNER_ONLY` を指定。クライアントによるサーバーの PID の直接照会を廃止し、両側で `cplat_named_pipe_get_peer_account` を利用 |
| `libsrc/cplat_ipc/ipc_transport_unix_windows.c` | ファイルを削除。`SIO_AF_UNIX_GETPEERPID`、残存ソケットの検査と削除、`acquire_instance_mutex`、`Global\` のミューテックス名に使う SID とアドレスのハッシュも廃止 |

### Windows の custom_dir の区切り文字

Windows では、`custom_dir` からパイプの名前を作る前に、`\` を `/` にそろえます。  
`C:\work` と `C:/work` は同じ宛先になります。  
大文字と小文字の違いと、末尾の区切り文字の有無は、別の宛先として扱います。

### 同じ宛先のサーバーを 1 つに制限

同じエンドポイントでサーバーが稼働中なら、後続の起動は `CPLAT_ERR_BUSY` で失敗します。  
同時に起動した場合も 1 つだけが成功し、サーバーの終了後は同じエンドポイントで再び起動できます。  
この結果は両 OS で同じです。

どちらの OS も、通信の名前そのものの作成で排他し、ミューテックスやロック ファイルは使いません。

Table: OS ごとの二重起動の排他

| OS | 排他の方法 |
| --- | --- |
| Linux | 抽象名前空間の `bind()` が `EADDRINUSE` で失敗した場合に `CPLAT_ERR_BUSY` を返す (現行のまま) |
| Windows | 最初のインスタンスを `CPLAT_NAMED_PIPE_FIRST_INSTANCE` で作成し、`cplat_named_pipe_create` が返す `CPLAT_ERR_BUSY` をそのまま返す |

> [!NOTE]
> パイプ名と抽象名はほかのユーザーも推測できるため、ほかのユーザーが先に同じ名前を作るとサーバーは `CPLAT_ERR_BUSY` で起動できません。
> この場合も、両側が相手のユーザーを確かめて異なれば接続を拒否するため、なりすましにはなりません。
> 起動の妨害 (サービスの拒否) は、この排他の方式では防げない制約として `ipc.md` に記載します。

## 公開 API の変更に合わせる利用側の変更

### process-orchestration-sample の設定、コマンドとテスト

Table: `app/process-orchestration-sample/` 以下で通信方式の指定を削除する箇所

| ファイル | 変更内容 |
| --- | --- |
| `prod/include/process_orchestration/orchestrator.h` | `pos_orch_config.backend` と `pos_orch_parse_backend` の宣言、対応するコメントを削除 |
| `prod/libsrc/process_orchestration/orchestrator_client.c` | `pos_orch_parse_backend` の定義と、`pos_orch_make_parent_endpoint` および `pos_orch_make_child_endpoint` での `backend` の転記を削除 |
| `prod/src/cmd/orchestrator-parent/main.c` | `--backend` の登録、解析、`backend_arg` への保存、長さの検査と診断、子の引数列への転送を削除 |
| `prod/src/cmd/orchestrator-child/main.c`、`prod/src/cmd/orchestrator-ctl/main.c` | `--backend` の登録、値の保持、解析と設定を削除 |
| `prod/src/cmd/orchestrator-bench/main.c` | `--backend` の登録、解析、宛先への設定と計測結果の `backend=` 表示を削除。単発接続と持続接続の計測は維持 |
| `test/src/libprocess_orchestrationTest/orchestratorClientTest/orchestratorClientTest.cc` | 設定と宛先の `backend` の初期化、親子の宛先に対する当該メンバーの検査、`ParseBackendAcceptsKnownNames` を削除 |
| `test/src/integration/orchestrationE2ETest/orchestrationE2ETest.cc` | 2 か所の `cfg.backend` の初期化を削除し、方式を指定せずに親子間の通信を検証 |
| `README.md`、`docs/verification-guide.md` | 通信方式の説明、Windows の前提環境、実行例、計測手順と参照先を更新。`--backend` と Windows での 2 方式の比較手順を削除 |

### プロセス間ロックの既存の呼び出し元

既存の製品の呼び出し元 2 か所は `flags` に 0 を渡し、現行の動作を変えません。  
どちらも、ロックで守る対象 (ログ ファイル、共有領域のファイル) を所有者限定で作成していないため、ロックだけを所有者限定にしません。

Table: プロセス間ロックの呼び出し元と mock の期待値の変更

| ファイル | 変更内容 |
| --- | --- |
| `app/cplat/prod/libsrc/cplat/trace/backends/file/trace_file.c` | ログのローテーションのロックの `cplat_interprocess_lock_open` に `flags` の 0 を渡す |
| `app/cplat/test/src/libcplatTest/trace/traceFileTest/traceFileTest.cc`、`traceFileCoverageTest.cc` | `cplat_interprocess_lock_open` の `ON_CALL` と `EXPECT_CALL` の照合を 3 引数にし、`flags` が 0 であることを確かめる |
| `app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample/sample_filter_share_region.c` | 共有領域のロックの `cplat_interprocess_lock_open` に `flags` の 0 を渡す |
| `app/string-catalog-sample/test/src/cmd/sampleFilterShareRegionTest/sampleFilterShareRegionClockTest.cc` | `cplat_interprocess_lock_open` の `EXPECT_CALL` の照合と、出力引数の位置を説明するコメントを 3 引数に合わせ、`flags` が 0 であることを確かめる |

`sampleFilterShareRegionTest` が `TEST_SRCS` で取り込む `sample_filter_share_region.c` のリンクは、ビルドが生成するため直接編集しません。

### porter とソケット実装を直接取り込むテスト

`app/porter/` には IPC の通信方式を指定する箇所とプロセス間ロックの呼び出しがないため、ソース変更はありません。  
`app/porter/test/src/integration/porterCancelFailureTest/makepart.mk` は `socket_linux.c` と `socket_windows.c` を直接取り込みます。  
`socket_linux.c` に接続相手の取得関数を追加した後も、変更後の `mock_cplat` を使ってリンクでき、待機解除の失敗を注入する既存テストが成功することを確かめます。

## mock とエクスポート検査の同期

### libcplat の公開関数と内部関数

`test/include/mock_cplat.h` に公開関数の委譲先の宣言、`MOCK_METHOD` と Windows の `MOCK_CPLAT_LINK_IMPL` を反映します。  
`test/libsrc/mock_cplat/` では、`mock_cplat.cc` の `ON_CALL` と、`net/` および `sync/` の `MOCK_WEAK_IMPL` を使うラッパーを更新します。  
`cplat_socket_linux_get_peer_account` は宣言、登録、実装のすべてに `PLATFORM_LINUX` の条件を、名前付きパイプの 2 関数は `PLATFORM_WINDOWS` の条件を適用します。  
`cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` は、`MOCK_METHOD`、委譲先の宣言、`sync/mock_cplat_sync.cc` の定義を 3 引数に変更します。  
これらの公開 API は、未登録時と個別の動作を指定しない場合に実関数へ委譲します。

`test/libsrc/stub_cplat/stub_sync_descriptor.c` は、ディスクリプターの内部 API の新しい引数に合わせ、`flags` の往復を加えます。  
ワイヤ形式の詳細は引き続き `syncDescriptorTest` だけで確かめます。

呼び出し元の単体テストで新しい内部関数を差し替える場合は、`test/libsrc/mock_cplat/account/` に内部関数の mock を追加します。  
内部関数は共有ライブラリの外から参照できないため、実関数への委譲を登録せず、テスト側で動作を指定します。  
Windows で mock の実装をリンクするテストの翻訳単位には `mock_cplat.h` を取り込みます。

`test/src/libcplatTest/exportTest/exportTest.cc` では、`CPLAT_EXPORT_TABLE_COMMON` の `cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` の関数ポインター型を 3 引数に変更します。  
Linux の `CPLAT_EXPORT_TABLE_PLATFORM` には `cplat_socket_linux_get_peer_account` を、Windows の `CPLAT_EXPORT_TABLE_PLATFORM` には `cplat_named_pipe_create` と `cplat_named_pipe_get_peer_account` を追加します。  
`prod/libsrc/cplat/exports.map` と照合し、新しい内部関数が公開名に含まれないことを確かめます。

### libcplat_ipc の API 表と構造体の利用箇所

`test/include/mock_cplat_ipc_api_table.h` では、`cplat_ipc_endpoint` を受け取る `cplat_ipc_call`、`cplat_ipc_client_open`、`cplat_ipc_server_create` の行を公開宣言と照合します。  
`backend` は構造体のメンバーで、公開関数の独立した引数でも API 表の関数行でもありません。  
公開 9 関数と `prod/libsrc/cplat_ipc/exports.map` の公開名を維持します。

変更後の型で `test/include/mock_cplat_ipc.h` と `test/libsrc/mock_cplat_ipc/mock_cplat_ipc.cc` の表の展開結果を再ビルドします。  
`test/src/libcplat_ipcTest/mockCplatIpcTest/` では方式指定のない宛先を使い、未登録時の実委譲、登録後の既定委譲、指定した動作への差し替えを確認します。  
同じ表を使う `test/src/libcplat_ipcTest/exportTest/exportTest.cc` で関数の型と公開名を照合します。  
構造体のメンバーの参照は、利用側の再コンパイルとソース検索で別に確認します。

## テストの追加と期待する結果

### libcplat の識別子、権限と失敗時の処理

単体テストでは本番ソース 1 本につき 1 ディレクトリだけで `TEST_SRCS` に指定します。  
本番ソースを新設する場合は対応するテスト ディレクトリに `makefile`、`makepart.mk` とテストを追加します。  
呼び出し元の単体テストでは、新しい内部実装を `ADD_SRCS` で取り込まず、依存関数の失敗を mock で注入します。

Table: `test/src/libcplatTest/` 以下の確認項目

| 対象 | 追加または更新するテストと期待値 |
| --- | --- |
| `account/accountSecurityWindowsTest` (新設)、`accountWindowsTest`、`accountTokenWindowsTest` | ユーザーとプライマリ グループの SID を取り違えない。トークンの照会失敗や ACL の構築失敗を検出し、取得済みの資源を解放する |
| `net/socketTest` | Linux の節で、`cplat_socket_linux_get_peer_account` により接続両端で実効 uid と gid を取得できる。不正な引数は `CPLAT_ERR_INVALID_ARGUMENT`、ローカル ソケットでないソケットは `CPLAT_ERR_UNSUPPORTED`。資格の取得失敗を成功として扱わない。Windows では既存のテストを維持する |
| `net/namedPipeWindowsTest` (新設) | 相手の取得: サーバー側の偽装とクライアント側のプロセス照会の両方で識別子が一致する。取得失敗時にも偽装を解除し、資源を解放する。偽装の解除の失敗と、元の偽装へ戻せない場合に、プロセスを異常終了する。作成: 所有者限定の DACL に許可対象外の主体や継承した許可がない。固定の値で `CreateNamedPipeW` を呼ぶ。`CPLAT_NAMED_PIPE_FIRST_INSTANCE` の場合だけ `FILE_FLAG_FIRST_PIPE_INSTANCE` を付け、その作成の `ERROR_ACCESS_DENIED` は `CPLAT_ERR_BUSY`。NULL、空の名前、未定義のビットは OS の関数を呼ばずに `CPLAT_ERR_INVALID_ARGUMENT` |
| `sync/syncTest` の `syncInterprocessLockTest.cc`、`syncInterprocessRwlockTest.cc` | 既存の open の呼び出しに `flags` の 0 を渡す。所有者限定で新規に作成したファイルが Linux で 0600、Windows で所有者と DACL が指定どおり。既存の所有者限定でないファイル (Linux の 0644 など、Windows の継承した ACL) と、ほかのユーザーが所有するファイル (所有者は mock で差し替える) は `CPLAT_ERR_PERMISSION_DENIED` で、ファイルの内容、モード、DACL が変わらない。未定義のビットはファイルを開かずに `CPLAT_ERR_INVALID_ARGUMENT`。所有者限定で開いたロックのディスクリプターから開くと同じ確認を行い、版 1 のディスクリプターは `CPLAT_ERR_VERSION_MISMATCH` |
| `sync/syncTest` の `syncAdditionalFailureTest.cc`、`syncClockFailureTest.cc`、`syncFailureInjectionTest.cc` | 既存の open の呼び出しに `flags` の 0 を渡し、既存の失敗の注入の期待値を維持する。所有者限定の `fchmod`、`fstat`、`GetSecurityInfo` の失敗と、権限を保持できない場合の `CPLAT_ERR_UNSUPPORTED` を注入で確かめ、失敗時にハンドルと確保した領域を解放する |
| `sync/syncDescriptorTest` | 版 2 の形式で offset 7 に `flags` を書き出し、往復で同じ `flags` を返す。版 1 は `CPLAT_ERR_VERSION_MISMATCH`、offset 7 の未定義のビットは `CPLAT_ERR_CORRUPT_DESCRIPTOR`。offset 12〜19 の予約は検査しない |
| `trace/traceFileTest` | ローテーションのロックを `flags` の 0 で開く。既存の期待値を維持する |
| `crt/fileTest` | 作成後のモードまたは DACL が指定どおりで、確認できない場合には新規ファイルが残らない |
| `runtime/elevatedProcessTest`、`runtime/processTest` | 昇格用の DACL で `BA` の許可は書き込みに限られる。プロファイル取得には起動対象の SID を使用し、取得失敗を検出する |
| `trace/traceEventlogTest` (新設) | 初期化時に実行ユーザーの SID を取得し、キャッシュを再利用する。SID の取得失敗時に不正な SID を使用しない |

`test/src/integration/trace/` では、`traceFileIntegrationTest/makepart.mk` が `process.c` と `file.c` を、`etwSessionIntegrationTest/makepart.mk` が `sync_windows.c` を直接取り込みます。  
新しい内部関数への参照を含めてリンクを確認し、既存の統合テストを維持します。

### BL-020 を Windows の恒久テストで確認

`test/src/libcplatTest/account/accountIdTest/accountIdTest.cc` の Windows の節に、識別子権限が `2^32` 以上の合成 SID を使うテストを追加します。  
境界値 `0x000100000000` に加え、大文字と小文字の違いを検出するために 16 進表記に英字を含む値も使います。  
同じ SID について `ConvertSidToStringSidW` の結果を基準に `cplat_account_id_to_string` の出力を比較します。  
文字コードをそろえ、文字列全体の一致を確認します。  
`accountIdTest/makepart.mk` では `advapi32` のリンク指定が必要かを確認します。

Windows が合成 SID の作成 (`AllocateAndInitializeSid`) と文字列化 (`ConvertSidToStringSidW`) に成功した場合は、OS の出力 (UTF-8 に変換) と `cplat_account_id_to_string` の出力の全体を比べます。  
出力に差があれば `prod/libsrc/cplat/account/account_id.c` の `account_id_format` を Windows の出力に合わせ、既存の往復テストの期待値も合わせます。  
一致していれば書式を変更しません。

Windows が作成または文字列化を拒否した場合は、MS-DTYP 2.4.2.1 の文法 (`"0x" 12HEXDIG`) による期待値 (例: `S-1-0x000100000000-5`) と比べます (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c92a27b1-c772-4fa7-a432-15df5f1b66a1)。  
cplat の書式はこの文法のまま保ち、2^32 以上の識別子権限を拒否しません。  
どちらの経路で比べたかは `RecordProperty("sid_reference", "os")` または `RecordProperty("sid_reference", "grammar")` で結果に出し、テスト自体はどちらの経路でも成否を判定します。

> [!NOTE]
> 非対応環境のテストをテストごと無視する規範とは異なり、このテストは OS の結果で比較の基準を選び、両方の経路で合否を判定します。

Windows 11 LTSC 24H2 では、2^32 以上の識別子権限が、先頭の 0 を付けない大文字の 16 進で出力されます (例: `S-1-0x100000000-5`)。  
`account_id_format` は、両方の OS でこの書式にします。  
`cplat_account_id_from_string` は、`0x` の後の 1 から 12 桁を、大文字と小文字を区別せずに読み取り、13 桁以上を拒否します。

このテストの対象は識別子の文字列表現です。  
DACL の構築はバイナリの SID だけで完結します。

### IPC の単体テストから廃止した経路を削除

`test/src/libcplat_ipcTest/` の `ipcWinSecurityTest/` と `ipcTransportUnixWindowsTest/` を削除します。  
識別子の取得失敗、資源の解放、保護と相手の照合に関する検査は移行先で実施します。

Table: `test/src/libcplat_ipcTest/` 以下で維持する単体テストの変更

| テスト | 変更内容と期待値 |
| --- | --- |
| `ipcEndpointTest/ipcEndpointTest.cc` | 既定値、未知の方式、Linux でのパイプ指定、Windows のソケット パスと方式選択の検査を削除。USER と CUSTOM の各スコープで Linux の抽象名または Windows のパイプ名を解決できる |
| `ipcClientTest/ipcClientTest.cc` | `backend` の初期化と旧分岐の説明を削除。単発接続、持続接続と再接続で相手を確認できない場合に送信しない |
| `ipcServerTest/` の `ipcServerTest.cc`、`ipcServerApiTest.cc`、`ipcServerEventTest.cc` | 宛先の初期化と操作テーブルの取得から方式指定を削除。別ユーザーまたは取得失敗を注入すると接続を閉じ、要求を処理しない |
| `ipcTransportUnixLinuxTest/` の `ipcTransportUnixLinuxTestSupport.h`、`ipcTransportUnixLinuxTest.cc` | `resolved.backend` を削除。`getsockopt` の失敗と資格の検査をソケットのテストに移し、IPC では公開関数の結果を差し替える |
| `ipcTransportPipeTest/` の `ipcTransportPipeTest.cc`、`ipcTransportPipeProtectionTest.cc` | `resolved_.backend` を削除。許可対象に `BA` を含め、全インスタンスのリモート拒否を検証。最初のインスタンスだけに `CPLAT_NAMED_PIPE_FIRST_INSTANCE` を指定し、その作成の `CPLAT_ERR_BUSY` をサーバーの作成の結果として返す。パイプの作成失敗と相手の取得失敗を公開 API で注入し、後続の受け付けと再接続を確認 |

`ipcClientTest`、`ipcEndpointTest`、`ipcServerTest` と `test/src/integration/ipc/ipcIntegrationTest` の `makepart.mk` から、`ipc_transport_unix_windows.c` と `ipc_win_security.c` の `ADD_SRCS` 指定を削除します。  
`ipcTransportPipeTest/makepart.mk` からも `ipc_win_security.c` を削除します。  
取り込み元を変更し、ビルドで生成するリンク、複製、`.gitignore` は直接編集しません。

### IPC の結合テストを OS ごとに 1 方式で実行

`test/src/integration/ipc/ipcIntegrationTest/` では実ライブラリをリンクし、`TEST_SRCS` を指定しません。

Table: 結合テストのパラメーターの削除と維持する検査

| ファイル | 変更内容と期待値 |
| --- | --- |
| `ipcIntegrationBackendTest.cc` | `TEST_P` を通常のフィクスチャを使うテストに変更し、`TestWithParam<cplat_ipc_backend>`、`GetParam()`、`Backends` のインスタンス化と失敗診断の `backend_name` を削除。単発、持続、並行接続、期限切れ、アイドル切断と再接続を各 OS の方式で検証 |
| `ipcIntegrationWindowsRawTest.cc` | 方式のパラメーターと Unix ドメイン ソケットでの送受信を削除。名前付きパイプで版不一致の応答を確認 |
| `ipcIntegrationLinuxRawTest.cc` | 方式の代入を削除。抽象名前空間でファイルを作成せず、受信途中の接続が処理を妨げないことと版不一致の応答を確認 |
| `ipcIntegrationTest.cc` | Linux でのパイプ指定と Windows のソケット パス長の検査を削除。未対応スコープの拒否と Linux の抽象名の 107 バイト境界を維持 |

`ConcurrentServerStartAllowsOnlyOne` では、同じ宛先で 4 つのサーバーを同時に起動します。  
`CPLAT_OK` が 1 件、`CPLAT_ERR_BUSY` が 3 件であれば合格です。

## 永続的な知見を反映する文書とコード コメント

### 機能仕様の許可対象を account.md に集約

`docs/functional-spec/` では、追加する機能ごとに要件 ID と UUID を付けた要件行と対応する節を追加します。  
同じ論理要件を改訂する場合は UUID を維持します。  
利用側から確認できる動作と制約を記載し、関数の引数や実装手段は公開ヘッダーとソースで説明します。

Table: 機能仕様の改訂内容

| 文書 | 反映する内容 |
| --- | --- |
| `account.md` | 所有者限定で許可する主体を OS ごとに定義。Windows では実行ユーザー、LocalSystem、Administrators に限定 |
| `crt.md` | 所有者限定のファイル作成から `account.md` の定義を参照し、作成時の保護と確認失敗時の扱いを記載 |
| `net.md` | IPv4 ソケットに限っていた範囲を広げ、ローカル接続の相手の識別 (Linux のローカル ソケットと Windows の名前付きパイプ。いずれも OS 専用)、Windows の名前付きパイプの所有者限定の作成、最初のインスタンスによる排他とリモート拒否を追加。許可対象は `account.md` を参照 |
| `sync.md` | プロセス横断ロックの所有者限定の作成と、開いたロック ファイルの確認 (満たさない場合は開かない) の要件を追加。`CPLAT-SYNC-COMP-001` の受け渡しの節に、受け渡したロックも同じ保護で開くことを追記。許可対象は `account.md` を参照 |
| `ipc.md` | `CPLAT-IPC-COMP-002` を「Linux では Unix ドメイン ソケット、Windows では名前付きパイプを使用し、利用側は通信方式を指定しない」という要件に改訂。接続相手の確認の表を 2 行に整理し、両側の確認と確認不能時の拒否を明記 |

`ipc.md` では `CPLAT-IPC-FUNC-004` の同一ユーザー制約と `CPLAT-IPC-FUNC-008` の二重起動の拒否を維持します。  
ほかのユーザーが先に同じ名前を作ると起動できないこと (なりすましにはならないこと) を、前提と制約に記載します。  
`CPLAT-IPC-CONS-002` の 107 バイト制限は Linux の抽象名だけに適用します。  
前提と制約、選択の指針から Windows のソケット ファイル、対応 OS の版、パイプへの切り替えに関する記載を削除します。

### API の逆引き、実機検証手順と実装上の注意

`docs/api-cheatsheet.md` の通信、同期、ファイル、アカウント、IPC の項目を更新します。  
接続相手の取得関数、対象 OS、公開ヘッダーと所有者限定の指定を掲載し、IPC の型と定数の一覧から方式指定を削除します。  
プロセス横断ミューテックスと読み書きロックの行には、`flags` 引数、`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY`、既存のファイルの確認と結果コードを記載します。  
`docs/README.md` と `docs/functional-spec/README.md` のネットワークの説明にも対象範囲の拡張を反映します。

`docs/ipc-manual-verification.md` は、Windows の前提環境、実行するテスト、許可対象、両端の照合と排他の確認手順を更新します。  
旧方式の実機調査や性能比較を現行の既定値や選択手順の根拠として扱いません。

公開ヘッダーには対象となる接続、ユーザーとグループの区別、失敗時の結果と PID 再利用の制約を記載します。  
`sync.h` には、`flags` の値、所有者限定の作成と確認の条件、結果コード、受け渡したロックも同じ `flags` で開くことを記載します。  
内部実装には実行ユーザーの SID を指定する理由、継承を止める設定、昇格時に管理者の権限を区別する理由を残します。  
OS 固有の処理には、資格情報の取得や偽装、DACL の保護などの根拠 URL を `see: <URL>` の形式で記載します。

## 受入条件と検証手順

1. Linux/GCC と Windows/MSVC で、変更した範囲の最も狭いディレクトリごとに `make` を実行します。`prod/libsrc/cplat/`、`prod/libsrc/cplat_ipc/`、両 mock、利用側のライブラリとコマンドの順にビルドし、各テスト ディレクトリでは `make` と `make test` を実行します。対象のディレクトリは下表のとおりです。
2. 両ライブラリの `exportTest` と `mockCplatIpcTest`、上記の単体テストと結合テストの結果を確認します。各 OS の対象ケースが成功し、公開名と型に過不足がなく、Windows で BL-020 のテストがどちらかの比較の経路で成功し、その経路が結果に記録されていれば合格です。
3. `app/process-orchestration-sample/` では 4 コマンドのヘルプから `--backend` がなくなったことを確認し、`orchestratorClientTest` と `orchestrationE2ETest` を実行します。方式指定なしで親子の宛先を構築でき、通信が成功することを確認します。ソケット実装を取り込む `porterCancelFailureTest` と、プロセス間ロックの呼び出し元の `sampleFilterShareRegionTest` も確認します。
4. `app/` の製品ソース、テスト、ビルド指定と現行の利用手順を grep で検索します。`cplat_ipc_backend`、`CPLAT_IPC_BACKEND_`、IPC の `.backend` と `->backend`、`pos_orch_parse_backend`、`--backend`、廃止した 2 本のソースへの依存、`cplat_socket_get_peer_account` が残っていないことを確認します。`cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` の呼び出しと mock の照合が、すべて 3 引数であることも確認します。
5. 対象範囲の空でない `.warn` を確認し、変更による警告がないことを確かめます。`python3 app/general/bin/check_c_blank_lines.py <対象パス>` で変更行への指摘がないことも確認します。
6. 変更した Markdown は各ファイルで `text_style_jp.py --dry-run` の結果を確認してから `--in-place` を適用し、公開宣言と説明の一致を確認します。
7. 変更を含む Linux と Windows の CI がともに成功したことを確認します。変更に起因する失敗は修正し、影響範囲を再検証します。

Table: OS ごとの局所ビルドとテストの対象 (`make` のみと記した行以外は `make` と `make test`)

| 順序 | ディレクトリ | Linux/GCC | Windows/MSVC |
| --- | --- | --- | --- |
| 1 | `app/cplat/prod/libsrc/cplat`、`app/cplat/prod/libsrc/cplat_ipc` (`make` のみ) | 対象 | 対象 |
| 2 | `app/cplat/test/libsrc/mock_cplat`、`app/cplat/test/libsrc/mock_cplat_ipc`、`app/cplat/test/libsrc/stub_cplat` (`make` のみ) | 対象 | 対象 |
| 3 | `app/cplat/test/src/libcplatTest/` の `account/accountIdTest`、`net/socketTest`、`crt/fileTest`、`runtime/elevatedProcessTest`、`runtime/processTest`、`exportTest` | 対象 | 対象 |
| 4 | `app/cplat/test/src/libcplatTest/` の `account/accountWindowsTest`、`account/accountTokenWindowsTest`、`account/accountSecurityWindowsTest`、`net/namedPipeWindowsTest`、`trace/traceEventlogTest` | 対象外 | 対象 |
| 5 | `app/cplat/test/src/libcplatTest/` の `sync/syncTest`、`sync/syncDescriptorTest`、`trace/traceFileTest` | 対象 | 対象 |
| 6 | `app/cplat/test/src/libcplat_ipcTest/` の `exportTest`、`mockCplatIpcTest`、`ipcEndpointTest`、`ipcClientTest`、`ipcServerTest` | 対象 | 対象 |
| 7 | `app/cplat/test/src/libcplat_ipcTest/ipcTransportUnixLinuxTest`、`ipcTransportPipeTest` | 対象 | 対象 |
| 8 | `app/cplat/test/src/integration/ipc/ipcIntegrationTest`、`app/cplat/test/src/integration/trace/traceFileIntegrationTest`、`etwSessionIntegrationTest` | 対象 | 対象 |
| 9 | `app/process-orchestration-sample/prod/libsrc/process_orchestration`、`prod/src/cmd/` の `orchestrator-parent`、`orchestrator-child`、`orchestrator-ctl`、`orchestrator-bench` (`make` のみ) | 対象 | 対象 |
| 10 | `app/process-orchestration-sample/test/src/libprocess_orchestrationTest/orchestratorClientTest`、`test/src/integration/orchestrationE2ETest` | 対象 | 対象 |
| 11 | `app/porter/test/src/integration/porterCancelFailureTest` | 対象 | 対象 |
| 12 | `app/string-catalog-sample/prod/src/cmd/string-catalog-filter-sample` (`make` のみ) | 対象 | 対象 |
| 13 | `app/string-catalog-sample/test/src/cmd/sampleFilterShareRegionTest` | 対象 | 対象 |

削除した `ipcWinSecurityTest` と `ipcTransportUnixWindowsTest` は、親ディレクトリの `makefile` の走査から外れ、ビルドと実行の対象に残らないことを確認します。  
OS 専用のソースを取り込むディレクトリも、`makepart.mk` の `SKIP_BUILD` で除かない限り両 OS でビルドし、OS 専用のケースは該当する OS だけで実行されます。

### 共通処理と Windows 専用処理の網羅の判定

状態遷移、再試行、期限の計算、引数検査などの判断は OS に依存しない共通処理にまとめます。  
Linux の `gcov` と `gcovr` で、各条件が真と偽の両方を取ることを確認します。

Windows 専用処理は OS API の呼び出しと結果コードの変換に絞ります。  
Windows では OpenCppCoverage の行網羅を確認し、mock で OS API の失敗を注入して、結果コード、接続の拒否と資源の解放を検証します。  
Windows の行網羅だけで条件網羅を満たしたとは判定しません。

両 OS で同じユーザーの接続成功を実機で確認し、別ユーザーの拒否は mock で検証します。  
別アカウントを用いた拒否の実機確認は共通サービス空間の案件 P11 (BL-016) で実施します。
