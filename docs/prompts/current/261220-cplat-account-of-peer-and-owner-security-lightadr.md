<!--
生成元: agree-before-implement スキル
文書種別: 簡易 ADR (lightadr)
最終更新日時: 2026-12-24 19:04:44 JST
最終更新エージェント: claude code / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-of-peer-and-owner-security-overview.md`、`261220-cplat-account-of-peer-and-owner-security-discussion.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の決定事項の記録として扱います。
-->

# 261220 他プロセス・接続相手アカウントと所有者属性 簡易 ADR

## 決定事項一覧

| 決定 ID | 題名 | 最終更新日 | 源泉 |
| --- | --- | --- | --- |
| [LADR-001](#ladr-001-セキュリティの契約を所有する層) | セキュリティの契約を所有する層 | 2026-12-20 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層)、[Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲) |
| [LADR-002](#ladr-002-windows-の-ipc-の経路) | Windows の IPC の経路 | 2026-12-24 | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成)、[Q-027](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-027-custom_dir-の区切り文字の違いの扱い) |
| [LADR-003](#ladr-003-接続相手の公開関数) | 接続相手の公開関数 | 2026-12-24 | [Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準)、[Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置)、[Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-同一ユーザー確認の便利関数の要否)、[Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し)、[Q-025](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-025-windows-のサーバーが接続相手を確かめる時点)、[Q-026](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-026-相手のユーザーとしての振る舞いを解除できない場合) |
| [LADR-004](#ladr-004-所有者限定の指定とセキュリティ記述子) | 所有者限定の指定とセキュリティ記述子 | 2026-12-20 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形)、[Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象)、[Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式)、[Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式)、[Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他)、[Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数)、[Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定)、[Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) |
| [LADR-005](#ladr-005-bl-020-の-sid-の書式) | BL-020 の SID の書式 | 2026-12-24 | [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形)、[Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い)、[Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い)、[Q-028](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-028-16-進で書かれた識別子権限の読み取りの範囲) |
| [LADR-006](#ladr-006-機能仕様受入確認実施の順序) | 機能仕様、受入確認、実施の順序 | 2026-12-20 | [Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-機能仕様の記載先)、[Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-受入確認の-os-範囲)、[Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) |
| [LADR-007](#ladr-007-重なるファイルを変える-3-案件の実装の順序) | 重なるファイルを変える 3 案件の実装の順序 | 2026-12-20 | [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序)、[PAM の案件の Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) |

## LADR-001 セキュリティの契約を所有する層

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

所有者だけに許す資源の作成と、接続相手の確認の契約を受け持つ層がなく、同じ処理が 7 か所にあります。

### 得られた事実

- BL-002 と BL-003 は「公開関数がない」という症状です。 ([Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) の Context)
- [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) の表の 7 か所です。 ([Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲) の Context)

### 決定

- セキュリティ契約を所有する層: `libcplat` が契約を所有し、内部の単一の実装へ重複を寄せ、接続相手の関数と所有者限定の生成だけを公開する。`cplat_ipc` は公開 API の組み合わせだけにし、`ipc_win_security.c` を削除する。
- libcplat の内部の重複の移行範囲: 7 か所をすべてこの案件で移す。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-009](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-009-libcplat-の内部の重複の移行範囲) | A | なし | 新規に決定 |

## LADR-002 Windows の IPC の経路

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

Windows には Unix ドメイン ソケットと名前付きパイプの 2 つの経路があり、相手の確認の方式が非対称です。

### 得られた事実

- Windows は Unix ドメイン ソケット (既定) と名前付きパイプの 2 つを持ち、`cplat_ipc_endpoint` の `backend` で選びます (`prod/include/cplat/ipc/ipc.h` 92〜97 行。 ([Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成) の Context)
- Windows の Unix ドメイン ソケットの経路は、`custom_dir` の `\` を `/` にそろえてから使っていました。名前付きパイプの経路は、そろえずに名前を作っていました。 ([Q-027](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-027-custom_dir-の区切り文字の違いの扱い) の Context)

### 決定

- Windows のトランスポートの構成: 各 OS は固有の 1 つだけにする (Linux は Unix ドメイン ソケット、Windows は名前付きパイプ)。Windows の Unix ドメイン ソケットと `backend` を削除し、要件 `CPLAT-IPC-COMP-002` を改める。
- `custom_dir` の区切り文字の違い: Windows では、パイプの名前を作る前に、`\` を `/` にそろえる。大文字と小文字の違いと、末尾の区切り文字の有無は、別の場所として扱う。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-002](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-002-windows-のトランスポートの構成) | B | なし | 新規に決定 |
| 2026-12-24 19:03 | [Q-027](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-027-custom_dir-の区切り文字の違いの扱い) | A | なし | `custom_dir` の区切り文字の扱いを追加 |

## LADR-003 接続相手の公開関数

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

接続相手のアカウントを得る公開関数の基準と配置、便利関数の要否を決める必要があります。

### 得られた事実

- 対策元の BL-002 は「PID を指定した取得」と「ソケットの接続相手の取得」の 2 つを挙げています。 ([Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準) の Context)
- `cplat/account/account.h` は `base/` だけに依存し、`cplat/net/socket.h` は `base/` と `clock/` だけに依存します。 ([Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置) の Context)
- [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) の A では、`cplat_ipc` の相手の確認は「現在のユーザーの取得、相手の取得、`cplat_account_id_equals` の比較」の 3 呼び出しで、トランスポートに依存しない共有のコード (`ipc_server.c`、`ipc_client.c` の側) に 1 か所だけ置けます。 ([Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-同一ユーザー確認の便利関数の要否) の Context)
- cplat の `net` は IPv4 のソケットだけを作り、Windows ではこの関数に渡せるローカル ソケットが cplat の中にありません (`prod/include/cplat/net/socket.h` の 4 行目と 114 行目)。`app/cplat/docs/platform-abstraction-guideline.md` の 292〜296 行目は、公開面そのものが片側専用の場合はヘッダー全体を `PLATFORM_*` で囲うと定めています。 ([Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し) の Context)
- `ImpersonateNamedPipeClient` は、パイプから最後に読んだデータの相手を対象とし、読む前に呼ぶとエラー 1368 になる場合があります (see: https://learn.microsoft.com/en-us/windows/win32/api/namedpipeapi/nf-namedpipeapi-impersonatenamedpipeclient)。 ([Q-025](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-025-windows-のサーバーが接続相手を確かめる時点) の Context)
- cmk-lab3 (Windows 11 LTSC 24H2) では、読む前の呼び出しは、いまの cplat のクライアントの接続の指定なら成功し、ほかの一般的な指定ではエラー 1368 になりました。読んだ後は、どちらも成功しました。
- `RevertToSelf` が失敗した場合は、プロセスを終了すべきとされています (see: https://learn.microsoft.com/en-us/windows/win32/api/securitybaseapi/nf-securitybaseapi-reverttoself)。 ([Q-026](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-026-相手のユーザーとしての振る舞いを解除できない場合) の Context)

### 決定

- 接続相手のアカウントを得る公開関数の基準: 接続のハンドルを基準にする関数だけを公開し、PID を引数に取る公開関数は作らない。
- 接続相手の関数と所有者限定の生成の配置: 操作の対象のカテゴリ (`net`、`sync`) に置く。ソケットの接続相手の関数は Linux 専用の `net/socket_linux.h` に `cplat_socket_linux_get_peer_account` として置き (ヘッダー全体を `PLATFORM_LINUX` で囲う)、名前付きパイプの関数は Windows 専用の `net/named_pipe_windows.h` に置く。共通の `net/socket.h` には接続相手の関数を置かない。
- 同一ユーザー確認の便利関数の要否: 加えない。`cplat_ipc` の共有のコードで取得と比較を組み合わせる。
- サーバーが接続相手を確かめる時点: Linux は、接続を受け付けた時点とする。Windows は、最初の 1 バイトを読んだ後、要求を解釈する前とする。
- 相手のユーザーとしての振る舞い (偽装) を解除できない場合: プロセスを異常終了させる。呼び出し元が先に偽装していた場合は、終わりに元の状態へ戻し、戻せなければ同じく異常終了させる。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-003](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-003-接続相手のアカウントを得る公開関数の基準) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-004](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-004-接続相手の関数と所有者限定の生成の配置) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-012](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-012-同一ユーザー確認の便利関数の要否) | A | なし | 新規に決定 |
| 2026-12-20 18:04 | [Q-021](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-021-ソケットの接続相手の関数の配置の見直し) | B | なし | Q-004 の決定のうち、ソケットの接続相手の関数の配置を共通の `net/socket.h` から Linux 専用の `net/socket_linux.h` (`cplat_socket_linux_get_peer_account`) へ改めた |
| 2026-12-24 19:03 | [Q-025](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-025-windows-のサーバーが接続相手を確かめる時点) | A | なし | 接続相手を確かめる時点を追加 |
| 2026-12-24 19:03 | [Q-026](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-026-相手のユーザーとしての振る舞いを解除できない場合) | A | なし | 偽装を解除できない場合の扱いを追加 |

## LADR-004 所有者限定の指定とセキュリティ記述子

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

所有者限定の公開の形、許可対象、二重起動の排他、セキュリティ記述子の組み立て方を決める必要があります。

### 得られた事実

- `cplat_ipc_internal_win_make_owner_security` (`ipc_win_security.c` 71〜132 行) は `SECURITY_ATTRIBUTES` と記述子を返し、呼び出し側が `LocalFree` で解放します (`ipc_transport_pipe_windows.c` 1120 行、`ipc_transport_unix_windows.c` 1408 行)。 ([Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形) の Context)
- [Q-001](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-001-セキュリティ契約を所有する層) の表のとおり、`crt/file.c` は実行ユーザー、`SY`、`BA`、`cplat_ipc` のパイプは実行ユーザーと `SY`、ミューテックスは実行ユーザーだけです。 ([Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象) の Context)
- `acquire_instance_mutex` (`ipc_transport_unix_windows.c` 1364〜1425 行) は `Global\cplat-ipc-<SID とアドレスのハッシュ>` のミューテックスで排他します。 ([Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式) の Context)
- `crt/file.c` と `ipc_win_security.c` は SID を文字列にして SDDL (`D:P(A;;GA;;;%s)` など) を作り、`ConvertStringSecurityDescriptorToSecurityDescriptorW` で変換します。 ([Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式) の Context)
- 名前付きパイプの経路は最初のインスタンスにだけ `FILE_FLAG_FIRST_PIPE_INSTANCE` を付け、その作成が `ERROR_ACCESS_DENIED` で失敗すると `CPLAT_ERR_BUSY` を返します (`ipc_transport_pipe_windows.c` の 624〜628 行目と 1098〜1106 行目)。名前付きパイプには親ディレクトリがなく、Q-007 の方式はそのままでは適用できません。 ([Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他) の Context)
- 現行の内部の作成は `PIPE_ACCESS_DUPLEX | FILE_FLAG_OVERLAPPED`、`PIPE_TYPE_BYTE | PIPE_READMODE_BYTE | PIPE_WAIT | PIPE_REJECT_REMOTE_CLIENTS`、`PIPE_UNLIMITED_INSTANCES`、送受信のバッファー 65536 [byte]、既定の待機時間 0、継承しない属性で `CreateNamedPipeU` を呼びます (`ipc_transport_pipe_windows.c` の 1091〜1125 行目)。 ([Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数) の Context)
- `cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` は `identity` と `lock` だけを受け取り、Linux はロック ファイルを権限 0666 (umask の適用前) で、Windows は既定の ACL で作ります。製品の利用者は `trace_file.c` と `sample_filter_share_region.c` の 2 か所です。 ([Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) の Context)
- Linux は `open(identity, O_RDWR | O_CREAT | O_CLOEXEC, 0666)`、Windows は `CreateFileU(..., OPEN_ALWAYS, ...)` で、作成と既存のファイルを区別せずに開きます。`cplat_file_open` の所有者限定は、作成した後に Linux では `fstat` で、Windows では DACL を読み直して確かめ、権限を保持できないファイル システムでは `CPLAT_ERR_UNSUPPORTED` を返します。 ([Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い) の Context、`prod/libsrc/cplat/crt/file.c` の 163〜193 行目と 908〜929 行目)
- インポートは、ディスクリプターから identity だけを取り出し、open と同じ内部関数でパスを開き直します。ディスクリプターの形式は版 1 で、offset 7 と offset 12〜19 は予約 (書き出しは 0、読み込みは検査しない) です。現行のインポートは、種別とバックエンドの値の不一致を `CPLAT_ERR_CORRUPT_DESCRIPTOR` とします。 ([Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い) の Context、`prod/libsrc/cplat/sync/sync_descriptor.c` の 116〜118 行目)
- cplat の `flags` の前例には、未定義のビットを `CPLAT_ERR_INVALID_ARGUMENT` とするもの (`cplat_regex` の作成、起動ユーザーの指定、`cplat_named_pipe_create`) と、検査しないもの (`cplat_file_open`) があります。 ([Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) の Context)

### 決定

- 所有者限定の公開の形: 生成する関数の「所有者限定」の指定にする (`CPLAT_FILE_OPEN_OWNER_ONLY` と同じ形)。
- 所有者限定の DACL の許可対象: 実行ユーザー、`SY`、`BA` に統一し、昇格の経路は別の設定として残す。
- Windows の二重起動の排他の方式: 名前付きパイプの最初のインスタンスの `FILE_FLAG_FIRST_PIPE_INSTANCE` だけで排他し、作成が `ERROR_ACCESS_DENIED` なら `CPLAT_ERR_BUSY` を返す。ミューテックスやロック ファイルは使わない。
- 名前付きパイプの作成関数の引数: `cplat_named_pipe_create(const char *name, uint32_t flags, HANDLE *pipe_out, cplat_error *detail_out)` とし、`flags` は `CPLAT_NAMED_PIPE_OWNER_ONLY` と `CPLAT_NAMED_PIPE_FIRST_INSTANCE`。ほかの値は現行の内部の作成と同じ値に固定する。未定義のビットは `CPLAT_ERR_INVALID_ARGUMENT`。
- プロセス間ロックへの所有者限定の指定: `cplat_interprocess_lock_open` と `cplat_interprocess_rwlock_open` に `unsigned int flags` を加え (破壊的な変更)、`CPLAT_INTERPROCESS_LOCK_OWNER_ONLY` を定義する。既存の 2 か所は 0 を渡す。
- 所有者限定で開くロック ファイルの確認: 新規の作成と既存のファイルの両方で、開いた記述子またはハンドルで確かめる (Linux は通常のファイル、所有者が実効ユーザー、グループとその他の権限ビットがすべて 0。Windows は所有者が実行ユーザーで、DACL が継承せず実行ユーザー、`SY`、`BA` の許可だけ)。満たさなければファイルを閉じて `CPLAT_ERR_PERMISSION_DENIED` を返し、ファイルは削除も変更もしない。権限を保持できないファイル システムでは `CPLAT_ERR_UNSUPPORTED` を返す。
- ディスクリプターから開くロックの所有者限定: ディスクリプターの版を 2 に上げ、offset 7 に `flags` を記録し、インポートでも同じ `flags` で開く。版 1 のディスクリプターは `CPLAT_ERR_VERSION_MISMATCH`、版 2 の `flags` の未定義のビットは `CPLAT_ERR_CORRUPT_DESCRIPTOR`。
- ロックの `flags` の未定義のビット: `CPLAT_ERR_INVALID_ARGUMENT` を返し、ファイルを開かない。
- セキュリティ記述子の構築方式: バイナリの ACL で組み立て、SID の文字列化を経ない。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-005](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-005-所有者限定の公開の形) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-006](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-006-所有者限定の-dacl-の許可対象) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-007](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-007-windows-の二重起動の排他の方式) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-008](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-008-セキュリティ記述子の構築方式) | A | なし | 新規に決定 |
| 2026-12-20 18:04 | [Q-017](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-017-名前付きパイプへ固定した後の二重起動の排他) | A | なし | Windows の二重起動の排他の方式を置き換えた。Q-007 は Q-002 で A または C を選んだ場合の質問で、Q-002 の B により前提が成り立たないため、Q-007 の A (親ディレクトリのロック ファイル) の決定を取り消した |
| 2026-12-20 18:04 | [Q-018](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-018-名前付きパイプの作成関数の引数) | A | なし | 名前付きパイプの作成関数の引数を追加 |
| 2026-12-20 18:04 | [Q-019](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-019-プロセス間ロックへの所有者限定の指定) | A (推奨は C) | なし | プロセス間ロックへの所有者限定の指定を追加。未確定の細部は [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い)、[Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い)、[Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) で確認 |
| 2026-12-20 18:31 | [Q-022](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-022-所有者限定で開く既存のロック-ファイルが所有者限定でない場合の扱い) | A | なし | 所有者限定で開くロック ファイルの確認を追加 |
| 2026-12-20 18:31 | [Q-023](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-023-ディスクリプターから開くロックの所有者限定の扱い) | A | なし | ディスクリプターから開くロックの所有者限定を追加 (未定義のビットの結果コードは、現行のインポートの形式不正の扱いに合わせた) |
| 2026-12-20 18:31 | [Q-024](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-024-ロックの-flags-の未定義のビットの扱い) | A | なし | ロックの `flags` の未定義のビットの扱いを追加 |

## LADR-005 BL-020 の SID の書式

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

権限が 2^32 以上の SID の文字列化が、Windows と一致するか確かめられていません。

### 得られた事実

- 推進計画 (`app/general/docs/prompts/current/261211-remaining-backlog-plan-design.md` 180 行) は BL-020 を BL-013、BL-017 と同じ P08 (案件 `261220-cplat-ipc-test-completion`) に割り当てました。 ([Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) の Context)
- MS-DTYP 2.4.2.1 は権限が 2^32 以上の場合を `"0x" 12HEXDIG` と定め、大文字と小文字を指定していません (see: https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-dtyp/c92a27b1-c772-4fa7-a432-15df5f1b66a1)。 ([Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い) の Context)
- cmk-lab3 (Windows 11 LTSC 24H2) の `ConvertSidToStringSidW` は、2^32 以上の識別子権限を、先頭の 0 を付けない大文字の 16 進で出力しました (例: `S-1-0x100000000-5`)。`ConvertStringSidToSidW` は、1 から 12 桁の 16 進を受け付けました。 ([Q-028](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-028-16-進で書かれた識別子権限の読み取りの範囲) の Context)

### 決定

- BL-020 を扱う案件と確認の形: この案件で、`accountIdTest` の Windows の節に `ConvertSidToStringSidW` を基準値とする恒久テストを追加する。
- SID の書式が Windows と異なる場合の扱い: `account_id_format` を `ConvertSidToStringSidW` の出力に合わせ、恒久テストで一致を保つ。
- 識別子権限が 2^32 以上の SID を Windows が拒否した場合の扱い: cplat の書式は MS-DTYP 2.4.2.1 の文法のまま保つ。恒久テストは、OS が合成 SID を作成して文字列化できれば OS の出力と、拒否すれば文法による期待値と比べ、どちらの経路かを結果に出す。
- 16 進で書かれた識別子権限の読み取り: `0x` の後の 1 から 12 桁を、大文字と小文字を区別せずに読み取る。13 桁以上は拒否する。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-010](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-010-bl-020-を扱う案件と確認の形) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-011](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-011-sid-の書式が-windows-と異なる場合の扱い) | A | なし | 新規に決定 |
| 2026-12-20 18:04 | [Q-020](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-020-識別子権限が-2-の-32-乗以上の-sid-を-windows-が拒否した場合の扱い) | A | なし | Windows が拒否した場合の扱いを追加 |
| 2026-12-24 19:03 | [Q-028](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-028-16-進で書かれた識別子権限の読み取りの範囲) | A | なし | 16 進の読み取りの範囲を追加。Q-011 の決定により、出力は先頭の 0 を付けない大文字にする |

## LADR-006 機能仕様、受入確認、実施の順序

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

機能仕様の記載先、受入確認の範囲、先行案件との順序を決める必要があります。

### 得られた事実

- `app/cplat/AGENTS.md` の「機能の増減と機能仕様の同期」は、機能の追加と同じ変更で要件 ID と UUID 付きの行と節を加えることを求めます。 ([Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-機能仕様の記載先) の Context)
- この案件は両 OS の `libcplat` と `libcplat_ipc` を変えます。 ([Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-受入確認の-os-範囲) の Context)
- 先行案件は 2026-12-20 11:47 に第 2 ゲートが承認され、`test/include/mock_cplat.h`、`test/libsrc/mock_cplat/`、`test/src/libcplatTest/` を変更しています。 ([Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) の Context)

### 決定

- 機能仕様の記載先: 機能の対象の文書に置き、許可対象の定義は `account.md` の 1 か所にまとめる。
- 受入確認の OS 範囲: 変更したディレクトリの局所の `make` と `make test` を両 OS で行い、Windows 専用ソースは `261220-cplat-ipc-test-completion-discussion.md` の Q-001 の判定に従う。別のユーザーの拒否の実機確認は P11 (BL-016) に委ね、両 OS の CI の結果を確かめる。
- 先行案件との実施順序: 検討と最終仕様は先行案件と並行して進め、実装は先行案件の完了後に始める。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:21 | [Q-013](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-013-機能仕様の記載先) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-014](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-014-受入確認の-os-範囲) | A | なし | 新規に決定 |
| 2026-12-20 14:21 | [Q-015](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-015-先行案件との実施順序) | A | なし | 新規に決定 |

## LADR-007 重なるファイルを変える 3 案件の実装の順序

決定者: Tetsuo Honda  
最終更新日: 2026-12-20

### 背景と課題

この案件、PAM の案件、IPC の案件が、実装で同じファイルを変えます。

### 得られた事実

- 3 案件とも回答がそろい、最終仕様へ進めます。 ([Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序) の Context)
- fork の契約の案件 (`261220-cplat-fork-child-contract`) は、PAM の案件と `process.h`、`processTest.cc` など 5 ファイルを共通に変更し、最終仕様は 2026-12-20 17:37 に承認済みです。 ([PAM の案件の Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) の Context)

### 決定

- 重なるファイルを変える案件の実装の順序: IPC の案件、fork の契約の案件 (`261220-cplat-fork-child-contract`)、PAM の案件、この案件の順に実装する。重ならない部分の並行は、着手の直前に重なりを確かめたうえで行う。

### 経緯

| 日時 (JST) | 源泉 | ユーザーの選択 | ユーザーのコメント | 決定への反映 |
| --- | --- | --- | --- | --- |
| 2026-12-20 14:27 | [Q-016](261220-cplat-account-of-peer-and-owner-security-discussion.md#q-016-重なるファイルを変える-3-案件の実装の順序) | A | なし | 新規に決定 |
| 2026-12-20 18:00 | [PAM の案件の Q-011](261220-cplat-account-pam-verification-discussion.md#q-011-fork-の契約の案件との実装の順序) | A | なし | PAM の案件の前に fork の契約の案件を実装すると決まったため、順序に加えた (この案件の着手は fork の契約の案件の完了も待つ) |
