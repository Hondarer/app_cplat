<!--
生成元: agree-before-implement スキル
文書種別: 最終仕様 (design)
最終更新日時: 2026-12-20 18:28:36 JST
最終更新エージェント: claude code (Opus 5.5) / セッション ID: session_01KJc53TUGH5Ji1XgS4Kgsn6
稼働 OS: Linux (WSL)
上流文書: `261220-cplat-account-pam-verification-overview.md`、`261220-cplat-account-pam-verification-discussion.md`、`261220-cplat-account-pam-verification-lightadr.md` (削除あり)
再開手順: 作業前に agree-before-implement スキル (`SKILL.md`) を読み込んでください (正規のスキル配置先に見つからない場合は、ワークスペースや環境内のパスから探索してください)。上流の `overview.md` がある場合はそこから進行位置を確認し、なければ単体の最終仕様として扱います。
-->

# 261220 cplat の資格の API の公開面の整理 最終仕様

## 両 OS に共通する起動ユーザーの指定をトークンに統一する

Linux と Windows の共通 API では、別ユーザーとして子プロセスを起動するときにトークンを渡します。  
名前とパスワードによるログオンと起動は Windows 専用です。  
対象のセッション向けに別ユーザーの資格を取得する機能と、昇格したトークンの取得も Windows だけで提供します。  
Linux に PAM は導入せず、リンク先、配布設定、CI 環境、testfw のモックに PAM 関連の変更を加えません。  
Linux での PAM によるパスワード検証の課題 BL-001 は対策不要として閉じます。

> [!NOTE]
> Linux のトークンは uid、gid、補助グループを保持します。
> パスワードを検証しても、子プロセスが ID を切り替える権限は得られません。
> Windows のトークンは OS のアクセス トークンで、取得と起動では必要な権限が異なります。

## 変更するリポジトリとファイル

変更は `app/cplat` だけで完結します。  
ルートのリポジトリでは案件の文書のほかに変更するファイルはなく、ほかの app はソースを変更せず、新しい公開ヘッダーで再コンパイルします。

Table: リポジトリごとの変更対象

| リポジトリ (サブモジュール) | 変更するファイルとディレクトリ (`app/cplat/` 以下) |
|---|---|
| `app/cplat` | 公開ヘッダー `prod/include/cplat.h`、`prod/include/cplat/account/account_token.h`、`prod/include/cplat/session/session.h`、`prod/include/cplat/runtime/process.h`、新設の `prod/include/cplat/account/account_token_windows.h`、`prod/include/cplat/session/session_windows.h`、`prod/include/cplat/runtime/process_windows.h` |
| `app/cplat` | 内部ヘッダーと実装 `prod/include_internal/cplat/account/account_internal.h`、`prod/libsrc/cplat/account/account_token_linux.c`、`account_token_windows.c`、`account_lsa_windows.c`、`prod/libsrc/cplat/session/session_linux.c`、`session_windows.c`、`prod/libsrc/cplat/runtime/process.c` |
| `app/cplat` | mock とテスト `test/include/mock_cplat.h`、`test/libsrc/mock_cplat/` の `mock_cplat.cc`、`account/`、`session/`、`runtime/`、`test/src/libcplatTest/` の `exportTest`、`account/accountTokenLinuxTest`、`account/accountTokenWindowsTest`、`session/sessionLinuxTest`、`session/sessionWindowsTest`、`runtime/processTest` |
| `app/cplat` | 文書 `docs/functional-spec/account.md`、`session.md`、`runtime.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md`、対策元の `docs/prompts/current/261130-cplat-account-session-backlog.md` |
| `app/process-orchestration-sample` | 変更なし (ゼロ初期化のまま新しい公開ヘッダーで再コンパイル) |

## 公開ヘッダーと関数の対応

以下のファイル パスは、特記のない限り `app/cplat/` を基準とします。  
公開ヘッダーは `prod/include/` 配下に配置します。

### 共通ヘッダーに残す関数

Table: 資格の取得と起動に使う共通関数

| ヘッダー | 関数 | 両 OS での役割 |
|---|---|---|
| `cplat/account/account_token.h` | `cplat_account_token_from_id` | ユーザーの識別子からパスワードなしでトークンを取得 |
| `cplat/account/account_token.h` | `cplat_account_token_get_id`、`cplat_account_token_dispose` | ユーザーの識別子の取得、トークンの破棄 |
| `cplat/session/session.h` | `cplat_session_enumerate`、`cplat_session_get_active_console` | セッションの列挙、アクティブなコンソールのセッションの取得 |
| `cplat/session/session.h` | `cplat_session_token_open_user` | ログイン中のユーザーの通常のトークンを取得 |
| `cplat/session/session.h` | `cplat_session_process_start` | 対象のセッション向けに取得したトークンで起動 |
| `cplat/runtime/process.h` | `cplat_process_start`、`cplat_process_run_sync`、`cplat_process_run_shell_sync` | 共通の起動オプションで現在のユーザーまたはトークンのユーザーを指定 |

共通関数のうち、引数を変更するのは `cplat_session_token_open_user` です。  
`elevation` を外し、`cplat_session_token_elevation` とそのサイズ検査、`CPLAT_SESSION_TOKEN_ELEVATION_LIMITED`、`CPLAT_SESSION_TOKEN_ELEVATION_ELEVATED` を削除します。

```c
CPLAT_EXPORT int CPLAT_API cplat_session_token_open_user(
    const cplat_session_id *session_id, cplat_account_token **token_out, cplat_error *detail_out);
```

### Windows 専用の 5 関数をモジュールごとに公開する

[プラットフォーム抽象化ガイドライン](../../platform-abstraction-guideline.md) と `cplat/runtime/process_priority_windows.h` に従います。  
新設する各ヘッダーでは `cplat/base/platform.h` を読み込み、型、定数、関数の宣言全体を `#if defined(PLATFORM_WINDOWS)` で囲みます。  
関数名には `cplat_` に続けてヘッダーの拡張子を除いた名前を付けます。  
利用側もインクルードと呼び出しを同じ条件で囲みます。

Table: Windows の既存の機能と移設先

| 変更前の関数または指定 | 新設するヘッダー | 変更後の関数 |
|---|---|---|
| `cplat_account_token_logon` | `cplat/account/account_token_windows.h` | `cplat_account_token_windows_logon` |
| `cplat_session_token_logon` | `cplat/session/session_windows.h` | `cplat_session_windows_token_logon` |
| `cplat_session_token_from_id` | `cplat/session/session_windows.h` | `cplat_session_windows_token_from_id` |
| `cplat_session_token_open_user` の昇格指定 | `cplat/session/session_windows.h` | `cplat_session_windows_token_open_elevated` |
| `cplat_process_start` の `CPLAT_PROCESS_IDENTITY_CREDENTIAL` | `cplat/runtime/process_windows.h` | `cplat_process_windows_start_with_logon` |

先頭の 3 関数は引数を維持し、旧名の宣言とエクスポートを削除します。  
昇格したトークンの取得は通常の取得と同じ引数で、関数名で区別します。

```c
CPLAT_EXPORT int CPLAT_API cplat_account_token_windows_logon(
    const char *name, const char *password, cplat_account_token **token_out, cplat_error *detail_out);

CPLAT_EXPORT int CPLAT_API cplat_session_windows_token_logon(
    const cplat_session_id *session_id, const char *name, const char *password,
    cplat_account_token **token_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_windows_token_from_id(
    const cplat_session_id *session_id, const cplat_account_id *id,
    cplat_account_token **token_out, cplat_error *detail_out);
CPLAT_EXPORT int CPLAT_API cplat_session_windows_token_open_elevated(
    const cplat_session_id *session_id, cplat_account_token **token_out, cplat_error *detail_out);
```

## 起動方法ごとの指定と制約

### 共通の起動では identity.token でユーザーを指定する

`process.h` の `cplat_process_options.identity` は構造体のまま残します。  
`kind`、`name`、`password` を外し、`cplat_process_identity_kind` とそのサイズ検査、列挙値 `CPLAT_PROCESS_IDENTITY_CURRENT`、`CPLAT_PROCESS_IDENTITY_TOKEN`、`CPLAT_PROCESS_IDENTITY_CREDENTIAL` を削除します。

```c
typedef struct cplat_process_identity
{
    const cplat_account_token *token;
    unsigned int flags;
    unsigned int pad;
} cplat_process_identity;
```

`token` が NULL なら現在のユーザーで起動します。  
この場合、`flags` は 0 とし、構造体のゼロ初期化だけで指定できます。  
`token` が NULL 以外なら、そのトークンのユーザーで起動します。  
`CPLAT_PROCESS_IDENTITY_FLAG_LOAD_USER_ENVIRONMENT` を指定すると、起動先のユーザーの環境を用意します。  
`pad` は明示的なパディングで、常に 0 を指定します。

トークンの所有権は呼び出し側にあり、複数回の起動に使用できます。  
不要になったトークンは `cplat_account_token_dispose` で破棄します。

### セッション上の起動には対象のセッション向けのトークンを渡す

`cplat_session_process_options.token` に対象のセッション向けのトークンを渡し、埋め込んだ `process.identity` は全体をゼロにします。  
両 OS で `cplat_session_token_open_user` のトークンを使えます。  
Windows では `session_windows.h` の 3 関数で得たトークンも使えます。  
アカウントの関数で得たトークンや、別のセッション向けのトークンは受け付けません。

### Windows で名前とパスワードを指定して起動する

`process_windows.h` に専用の構造体、フラグ `CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE` と起動関数を宣言します。  
一般ユーザーのプロセスから、トークンを事前に取得せずに起動できます。

```c
/** @brief 起動先のユーザーのプロファイルを読み込み、そのユーザーの環境変数で起動する。 */
#define CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE 0x00000001U

typedef struct cplat_process_windows_logon_options
{
    const char *name;
    const char *password;
    unsigned int flags;
    unsigned int pad;
    cplat_process_options process;
} cplat_process_windows_logon_options;

CPLAT_EXPORT int CPLAT_API cplat_process_windows_start_with_logon(
    const cplat_process_windows_logon_options *options, cplat_process **process_out,
    cplat_error *detail_out);
```

`name` と `password` は UTF-8 の文字列で、どちらも NULL は指定できません。  
`name` は `ドメイン\名前`、`名前@ドメイン`、`名前` のいずれかで、空文字列は指定できません。  
`password` には空文字列も指定できます。  
`flags` は 0 または `CPLAT_PROCESS_WINDOWS_LOGON_FLAG_WITH_PROFILE` とし、後者では `CreateProcessWithLogonW` に `LOGON_WITH_PROFILE` を渡します。  
`pad` は 0 とします。

フラグの値は、cplat の既存のフラグ群がいずれも最初のフラグを `0x00000001U` から割り当てる規則に従います (`prod/include/cplat/runtime/process.h` の 183 行目、`prod/include/cplat/session/session.h` の 70 行目と 91 行目、`prod/include/cplat/service/service.h` の 164 行目)。  
`flags` に未定義のビットがある場合は、OS の関数を呼ぶ前に `CPLAT_ERR_INVALID_ARGUMENT` を返します。

引数や作業ディレクトリ、環境変数の上書き、標準入出力、シェルへの回送は `process` で指定します。  
`process.identity` 全体をゼロにし、`process.termination_scope` に `CPLAT_PROCESS_TERMINATION_SCOPE_CHILD` を指定します。  
子孫までの終了を指定した場合は、起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。  
`process` のほかの項目は `cplat_process_start` と同じ規則で検査し、標準入出力のコールバック指定と 0 より大きい終了の猶予時間は `CPLAT_ERR_INVALID_ARGUMENT` です。

`process.shell_route` は `cplat_process_start` と同じに扱います。  
`argv[0]` がバッチ ファイルの場合は、`CPLAT_PROCESS_SHELL_ROUTE_NON_EXECUTABLE_FILE` のときだけシステム ディレクトリの `cmd.exe` 経由で起動し、拒否する文字を含む引数は `CPLAT_ERR_INVALID_ARGUMENT` です。  
`CPLAT_PROCESS_SHELL_ROUTE_NEVER` のままバッチ ファイルを指定すると、起動せずに `CPLAT_ERR_UNSUPPORTED` を返します。  
これは現行の資格情報による起動の動作 (`prod/libsrc/cplat/runtime/process.c` の `start_with_credential` が呼ぶ `build_launch_command_line`) を変えずに移すものです。

同期の実行に相当する関数と、コマンド文字列をシェルに渡す入口は設けません。  
終了を待つ場合は、返したハンドルを `cplat_process_wait` と `cplat_process_get_exit_code` に渡します。  
継承するハンドルの一覧は渡せません。  
コマンド ラインの上限は、`cmd.exe` 経由の場合も含めて組み立てた後の長さで、終端を除いて 1024 文字です。  
LocalSystem からはこの起動方法を使えません。

## 実装の変更と利用側への影響

### Linux の非対応処理を削除し、Windows の機能を維持する

実装は `prod/libsrc/cplat/` 配下の既存のファイルで変更します。  
Linux で引数の検証後に `CPLAT_ERR_UNSUPPORTED` を返すだけの 3 関数を削除します。  
通常のトークン取得とプロセス起動では、Windows 専用の指定を扱う分岐だけを削除します。

Table: モジュールごとの実装の変更

| ファイル | 変更内容 |
|---|---|
| `account/account_token_linux.c` | `cplat_account_token_logon` を削除。`cplat_account_token_from_id` は現行どおり起動時の特権を検査しない |
| `account/account_token_windows.c` | 専用ヘッダーを読み込み、`LogonUserW` を使う関数を `cplat_account_token_windows_logon` に改名。識別子からの S4U ログオンは共通関数に残す |
| `session/session_linux.c` | `cplat_session_token_logon` と `cplat_session_token_from_id` を削除。通常の取得から昇格引数の検査と昇格時の非対応分岐を削除する。セッションの環境変数をトークンに保持する処理は変えない |
| `session/session_windows.c` | 専用ヘッダーを読み込み、通常の取得と昇格版の取得を分離。`session_windows_select_elevation` の宣言と定義から廃止する型への依存を除く。セッションのログオン SID を加えるパスワードと S4U の両経路を新しい関数名に変更する |
| `session/session_linux.c`、`session/session_windows.c` | `cplat_session_process_start` で新しい `process.identity` 全体がゼロかを検査。Windows の比較用の初期値から廃止する列挙型を除く |
| `runtime/process.c` | `validate_identity` を `token`、`flags`、`pad` の検査に変更し、同期実行にも適用。`start_with_options` から資格情報による起動の分岐を両 OS とも削除する |
| `runtime/process.c` の Windows 部分 | 専用ヘッダーを読み込み、`start_with_credential` の処理を新しい起動関数から使う。資格情報とフラグは専用構造体から取得し、`process` の共通項目を検査する |

Linux でトークンを指定して起動するには、起動時に root、または `CAP_SETUID` と `CAP_SETGID` の両方が必要です。  
子プロセスだけが `setgroups`、`setresgid`、`setresuid` の順に ID を切り替えます。  
切り替えに失敗すると、子は標準エラー出力に診断を書いて終了コード 127 で終了します。  
親の `cplat_process_start` はこの場合も `CPLAT_OK` を返します。

Windows の `cplat_process_start` はトークンを指定すると `CreateProcessAsUserW` を使います。  
`ERROR_PRIVILEGE_NOT_HELD` の場合だけ `CreateProcessWithTokenW` で起動し直します。  
セッション上の起動では、呼び出し元のセッションで起動するのを避けるため、`CreateProcessAsUserW` だけを使います。

### 利用側は新しい構造体で再コンパイルする

`app/` 配下のソースを grep で検索した結果、cplat 以外に `cplat_account_token_*`、`cplat_session_token_*`、`cplat_session_process_start` の呼び出しや、起動ユーザーを明示する箇所はありません。  
`cplat_process_options` を使う別の app は `app/process-orchestration-sample/` だけです。

Table: process-orchestration-sample で現在のユーザーを指定している箇所

| ファイル | 初期化と影響 |
|---|---|
| `prod/src/cmd/orchestrator-parent/main.c` | `memset` で `proc_opts` 全体をゼロにしてから起動するため、ソースの変更は不要 |
| `test/src/integration/orchestrationE2ETest/orchestrationE2ETest.cc` | 3 か所とも `cplat_process_options opts{}` でゼロ初期化するため、ソースの変更は不要 |

cplat 内の `prod/libsrc/cplat/service/service_linux.c` と `prod/src/cmd/bench-tracer/bench-tracer.c` もゼロ初期化を維持します。  
`cplat_process_options` とこれを埋め込む構造体のサイズが変わるため、利用側は新しい公開ヘッダーで再コンパイルします。

## mock_cplat と exportTest を公開 API に合わせる

`test/include/mock_cplat.h` のインクルード、`MOCK_CPLAT_LINK_IMPL`、`delegate_real_*`、`MOCK_METHOD` を公開宣言に合わせます。  
`test/libsrc/mock_cplat/mock_cplat.cc` では `ON_CALL` の引数と委譲先を更新します。  
Windows 専用の 5 関数については、宣言、登録、実装のすべてに `PLATFORM_WINDOWS` の条件を適用します。

Table: test/libsrc/mock_cplat/ 配下の関数別ファイル

| 操作 | 変更前 | 変更後 |
|---|---|---|
| 改名 | `account/mock_cplat_account_token_logon.cc` | `account/mock_cplat_account_token_windows_logon.cc` |
| 改名 | `session/mock_cplat_session_token_logon.cc` | `session/mock_cplat_session_windows_token_logon.cc` |
| 改名 | `session/mock_cplat_session_token_from_id.cc` | `session/mock_cplat_session_windows_token_from_id.cc` |
| 追加 | なし | `session/mock_cplat_session_windows_token_open_elevated.cc` |
| 追加 | なし | `runtime/mock_cplat_process_windows_start_with_logon.cc` |
| 3 引数に変更 | `session/mock_cplat_session_token_open_user.cc` | 同じファイル |

各ファイルの `MOCK_WEAK_IMPL` と実関数への委譲では、引数の型と順序、呼び出し、`resolveSharedSymbolOrExit` に渡すシンボル名を一致させます。  
共通の起動関数のモックは引数の型を維持します。

`test/src/libcplatTest/exportTest/exportTest.cc` では、`CPLAT_EXPORT_TABLE_COMMON` から旧名の 3 関数を削除し、`cplat_session_token_open_user` の関数ポインター型を 3 引数に変更します。  
Windows 側だけで専用ヘッダー 3 個を読み込み、`CPLAT_EXPORT_TABLE_PLATFORM` に専用の 5 関数とその型を登録します。  
Linux 側には対応する登録を追加しません。

## 単体テストの変更と期待結果

`test/src/libcplatTest/` 配下の各テスト ディレクトリで、同名の `.cc` を変更します。  
既存の `TEST_SRCS` の対応を維持し、OS の呼び出しはモックで確認します。  
テスト ディレクトリにビルドが生成するリンクや複製は変更しません。

### アカウントとセッションの取得

- `account/accountTokenLinuxTest` では `logon` の非対応と引数検査のテストを削除します。
    識別子からユーザー情報と補助グループを取得でき、起動の特権を要求しないことを確認します。
- `account/accountTokenWindowsTest` では新しい関数名で、名前の 3 書式、無効な入力、ログオンの失敗、変換したパスワードの消去を検証します。
    `ERROR_LOGON_FAILURE` の期待値は `CPLAT_ERR_PERMISSION_DENIED` です。
- `session/sessionLinuxTest` では削除した 2 関数と昇格指定のテストを削除します。
    3 引数の通常の取得で、対象セッションの環境変数を保持し、ユーザーがいない場合は `CPLAT_ERR_NOT_FOUND` を返すことを確認します。
- `session/sessionWindowsTest` では通常と昇格のテストを関数ごとに分けます。
    パスワードと S4U のテストは新しい関数名で、対象セッションへの関連付けと失敗時のハンドル解放を確認します。

Table: Windows でセッションのユーザーから取得するトークンの期待結果

| OS から得たトークン | 通常の取得 | 昇格版の取得 |
|---|---|---|
| UAC で権限を制限 | 元のトークン | リンク先の昇格版を主トークンに複製 |
| 昇格済み | 元のトークン | 元のトークン |
| 昇格版なし | 元のトークン | `CPLAT_ERR_NOT_FOUND` |

両 OS のセッションのテストでは、廃止した `elevation` の検査を削除し、無効なセッション ID と NULL の出力先の検査を残します。  
Windows の昇格版にもこれらの異常系を追加し、`CPLAT_ERR_INVALID_ARGUMENT` を確認します。  
セッション上の起動では、従来の `identity.kind` の設定を、`process.identity` の各項目を個別に非ゼロにするテストに置き換えます。  
期待値は `CPLAT_ERR_INVALID_ARGUMENT` です。  
対象のセッション向けでないトークンには `CPLAT_ERR_PERMISSION_DENIED` を期待します。

### runtime/processTest の起動経路と入力検査

`StartRejectsInvalidIdentity` から `kind` と各項目の組み合わせの検査を削除し、次の条件を個別に検証します。  
Linux の `CredentialIdentityIsUnsupportedOnLinux` は削除します。

Table: 共通の起動オプションの期待結果

| 入力または状態 | 期待結果 |
|---|---|
| `identity` 全体がゼロ | 現在のユーザーで起動し、ID を切り替えない |
| `token` が NULL で `flags` が非ゼロ、未定義のフラグ、または非ゼロの `pad` | 起動前に `CPLAT_ERR_INVALID_ARGUMENT` |
| `token` を指定し、環境の読み込みを有効化 | 起動先の環境を用意し、`env_overrides` を後から適用 |
| Linux でトークンを指定 | 親の ID は変わらず、子だけが補助グループ、gid、uid の順に切り替えてから `execve` を呼び出す |
| Linux で各切り替え処理が失敗 | 後続の切り替えと `execve` を行わず、標準エラー出力に失敗した関数名と errno を含む診断を書いて 127 で終了 |
| Windows でトークンを指定 | `CreateProcessAsUserW` が特権不足を返した場合だけ `CreateProcessWithTokenW` を呼び出す |

Windows の資格情報による起動の既存テストは `cplat_process_windows_start_with_logon` に移し、専用構造体の検査とエラー詳細の確認を追加します。

Table: Windows 専用の起動関数の期待結果

| 入力または状態 | 期待結果 |
|---|---|
| 正しい名前とパスワード | 名前の書式に応じたユーザー名とドメインを `CreateProcessWithLogonW` へ渡し、成功時はプロセス ハンドルを返す |
| 空文字列のパスワード | 引数検査を通過し、OS に空文字列を渡す |
| プロファイルの指定あり、なし | ログオン フラグはそれぞれ `LOGON_WITH_PROFILE`、0。環境変数の上書きも反映 |
| 必須ポインターが NULL、名前が空、未定義のフラグ、非ゼロの `pad`、または `process.identity` がゼロ以外 | OS の起動関数を呼び出さず `CPLAT_ERR_INVALID_ARGUMENT` |
| 標準入出力のコールバック指定、または 0 より大きい終了の猶予時間 | OS の起動関数を呼び出さず `CPLAT_ERR_INVALID_ARGUMENT` |
| 子孫までの終了を指定 | 起動せず `CPLAT_ERR_UNSUPPORTED` |
| バッチ ファイルで `shell_route` が NEVER | 起動せず `CPLAT_ERR_UNSUPPORTED` |
| バッチ ファイルで `shell_route` が NON_EXECUTABLE_FILE | システム ディレクトリの `cmd.exe` を `CreateProcessWithLogonW` へ渡す。拒否する文字を含む引数は起動せず `CPLAT_ERR_INVALID_ARGUMENT` |
| 組み立てたコマンド ラインが 1024 文字、1025 文字 | 1024 文字では OS に渡し、1025 文字では起動せず `CPLAT_ERR_LIMIT_EXCEEDED` |
| `ERROR_LOGON_FAILURE` | `CPLAT_ERR_PERMISSION_DENIED` と Windows のエラー詳細 |
| UTF-16 のパスワードを確保した後の成功と失敗 | いずれも解放前にパスワードを消去 |

`detail_out` を受け取る関数は、OS の関数の失敗時に、出力引数とスレッドの直前値へ同じ詳細を記録します。  
成功時と、OS の関数の失敗以外の結果 (引数不正、非対応、上限超過など) では、両方をクリアします。  
`detail_out` を NULL にした場合も、スレッドの直前値が更新されることを確認します。

## 永続的な知見を反映する文書とコード コメント

機能仕様では既存の機能要件、要件 ID、UUID を維持します。  
Linux で提供しない機能を明示し、実行時に非対応を返すという説明を削除します。  
関数名や型名は公開ヘッダーと API の逆引きに記載します。

Table: 正本文書と利用例の更新内容

| ファイル | 反映する内容 |
|---|---|
| [docs/functional-spec/account.md](../../functional-spec/account.md) | 名前とパスワードからの取得は Windows 専用。Linux では識別子からの取得と起動時の権限を区別 |
| [docs/functional-spec/session.md](../../functional-spec/session.md) | 通常の資格は両 OS で取得可能。昇格版と、別ユーザーの名前とパスワードまたは識別子からの取得は Windows 専用 |
| [docs/functional-spec/runtime.md](../../functional-spec/runtime.md) | 現在のユーザーと資格による起動は両 OS で提供。名前とパスワードによる起動は Windows だけで提供し、子孫の管理との併用制限を維持 |
| [docs/api-cheatsheet.md](../../api-cheatsheet.md) | プロセス、アカウント、ログイン セッション、昇格の使い分け、公開関数名の補助索引を更新。専用ヘッダーと 5 関数、通常の取得の 3 引数、2 種類の起動指定とフラグ、権限、所有権を記載し、旧名と廃止した列挙型を削除 |
| [docs/account-session-manual-verification.md](../../account-session-manual-verification.md) | 方式の説明、手順、期待する表示と掲載した C コードを同期。`cmd_start` ではトークンを渡す起動と `cred` の専用関数を分け、`--load-env` を各方式のフラグに対応させる。`cmd_sstart` では通常と昇格の関数を分け、ログオンと S4U を新しい関数名に変更。専用ヘッダーと呼び出しを Windows に限定 |

`account_token.h` の `cplat_account_token_from_id` には、Linux で取得時に特権を検査しないことと、起動時に必要な権限を明記します。  
Windows の S4U では取得時に `SeTcbPrivilege` が必要で、ネットワーク資源、DPAPI、EFS へのアクセスに制約があります。  
`account_token_windows.h` には、パスワードによる取得には特別な権限が不要でも、トークンによる起動には特権が必要なことを記載します。  
`prod/include_internal/cplat/account/account_internal.h` と `prod/libsrc/cplat/account/account_lsa_windows.c` の名前の書式を説明するコメントも新しい関数名に直します。  
新設する 3 つのヘッダーの冒頭には、`process_priority_windows.h` と同じく Windows 専用の API であり、呼び出し元は `#if defined(PLATFORM_WINDOWS)` の中でのみ使うことを記載します。  
`prod/include/cplat.h` の「特定プラットフォーム専用の API のみを宣言するため、アンブレラ ヘッダーには含まない」ヘッダーの一覧に、3 つのヘッダーを加えます。

`process.h` と `process_windows.h` には各構造体のゼロ初期化、入力条件、結果コードと起動の制約を記載します。  
`process.h` には Linux の子プロセスの失敗の通知方法と再コンパイルの注意も残します。  
`session.h` には対象のセッション向けのトークンを取得できる関数と、ほかのトークンを拒否する条件を記載します。  
`session.h` と `session_windows.h` には、Windows でセッション向けのトークンを取得する際に `SeTcbPrivilege` が必要なことを記載します。

> [!IMPORTANT]
> `session_windows.h` には、昇格版がない場合の結果と、昇格したトークンで起動すると UAC の確認画面を経ずに管理者権限で GUI が起動することを明記します。
> 対話中のユーザーが自プロセスを昇格する操作とは用途が異なります。

## 作業の順序と受入条件

同じファイルを変更する 4 案件は、次の順に実装します。  
同じファイルを 2 つの案件で同時に変更しません。

Table: 同じファイルを変更する案件の実装の順序

| 順序 | 案件 | 本案件との関係 |
|---|---|---|
| 1 | `261220-cplat-ipc-test-completion` (IPC のテストの補完) | 完了後に、順序 2 の案件へ進む |
| 2 | `261220-cplat-fork-child-contract` (fork の子の契約) | 完了後に本案件の実装を始める |
| 3 | 本案件 | 順序 2 の案件の反映後の内容に重ねて変更する |
| 4 | `261220-cplat-account-of-peer-and-owner-security` (接続相手のアカウントと所有者限定) | 本案件の完了後に実装を始める |

順序 2 の案件は、`prod/include/cplat/runtime/process.h`、`test/src/libcplatTest/runtime/processTest/processTest.cc`、`docs/functional-spec/runtime.md`、`docs/api-cheatsheet.md`、`docs/account-session-manual-verification.md` を本案件と共通に変更します。  
本案件の着手時には、この 5 ファイルを読み直し、反映済みの内容 (中継のシナリオの構成、子プロセスでの振る舞いの記載など) を保ったまま変更します。

1. 公開ヘッダーと両 OS の実装を変更し、対応する Doxygen コメントを更新します。
2. `mock_cplat`、`exportTest`、単体テストを変更します。
    `mock_cplat` の変更は `create-mock-cplat-mock` スキルの手順に従います。  
    機能仕様、API の逆引き、手動検証の文書と掲載コードを更新します。
3. `app/` 配下の利用箇所を再検索します。
    ソース、テスト、更新対象の文書に旧名の 3 関数、廃止した型と列挙値、`identity.kind`、`identity.name`、`identity.password` の参照が残っていないことを確認します。  
    変更した Markdown はファイルごとに `text_style_jp.py --dry-run` の結果を確認してから `--in-place` で整形します。
4. Linux 側で局所ビルドとテストを実施し、Windows 側のセッションに同じ範囲の確認を依頼します。
    下表の各ディレクトリで `make`、`make test` の順に実行します。
5. 両 OS の局所確認後に CI を 1 回実行し、結果を確認します。
    `app/process-orchestration-sample` の再コンパイルの結果は、この CI で確かめます。
6. 対策元 `docs/prompts/current/261130-cplat-account-session-backlog.md` の BL-001 を「対策不要 (共通面に置かないと決定)」へ更新し、最終状態を記録します。  
    Linux で ID の切り替えに失敗した子の errno を親へ返す方式は本案件の範囲外とし、本案件の `backlog.md` に記録します。

Table: OS ごとの局所ビルドとテストの対象

| 順序 | Linux/GCC | Windows/MSVC |
|---|---|---|
| 1 | `prod/libsrc/cplat` | `prod/libsrc/cplat` |
| 2 | `test/libsrc/mock_cplat` | `test/libsrc/mock_cplat` |
| 3 | `test/src/libcplatTest/account/accountTokenLinuxTest` | `test/src/libcplatTest/account/accountTokenWindowsTest` |
| 4 | `test/src/libcplatTest/session/sessionLinuxTest` | `test/src/libcplatTest/session/sessionWindowsTest` |
| 5 | `test/src/libcplatTest/runtime/processTest` | `test/src/libcplatTest/runtime/processTest` |
| 6 | `test/src/libcplatTest/exportTest` | `test/src/libcplatTest/exportTest` |

両 OS でビルドが成功し、各テストが上記の期待結果を満たし、CI が成功した場合に合格とします。  
`exportTest` では公開宣言と関数ポインター型が一致し、共有ライブラリのエクスポートに過不足がないことを確認します。  
旧名の 3 関数は両 OS とも公開せず、新しい 5 関数は Windows だけで公開します。

対象範囲で内容のある `.warn` ファイルを確認し、変更に起因する警告や失敗は修正して影響範囲を再検証します。  
Linux では変更した条件の真偽を gcov で確認し、Windows では行網羅を確認します。  
実機での手動検証は今回の受入条件に含めません。
